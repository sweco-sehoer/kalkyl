#include "lineCalc/line_calc.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

#include "lineCalc/calc_detail.h"
#include "lineCalc/staged_calc.h"
#include "tableText/table_text.h"

namespace kalkyl::linecalc {

namespace detail {

// Talet med en decimal, för texterna till användaren.
std::string num(double v)
{
    return tabletext::formatDecimal(v, 1);
}

// Lastfallens ID som text, skilda med komma och mellanslag.
std::string joinIds(const std::vector<int>& ids)
{
    std::string s;
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (i > 0)
            s += ", ";
        s += std::to_string(ids[i]);
    }
    return s;
}

// En upplysning med slag, lastfall, fält och text.
LineIssue makeIssue(LineIssueKind kind, int caseId, LineField field, std::string message)
{
    LineIssue issue;
    issue.kind = kind;
    issue.caseId = caseId;
    issue.field = field;
    issue.message = std::move(message);
    return issue;
}

// Sant om upplysningen hindrar ett resultat.
bool blocks(const LineIssue& issue)
{
    return issue.kind != LineIssueKind::Warning;
}

// Kontrollerar ett tal som ska vara ändligt. Svarar true när det är det, annars läggs
// upplysningen "Ogiltigt tal." till.
bool requireFinite(std::vector<LineIssue>& issues, double v, int caseId, LineField field)
{
    if (std::isfinite(v))
        return true;
    issues.push_back(makeIssue(LineIssueKind::Error, caseId, field, "Ogiltigt tal."));
    return false;
}

// Kontrollerar ett tal som ska vara ändligt och 0 eller större.
void requireNonNegative(std::vector<LineIssue>& issues, double v, int caseId, LineField field)
{
    if (!requireFinite(issues, v, caseId, field))
        return;
    if (v < 0)
        issues.push_back(makeIssue(LineIssueKind::Error, caseId, field,
                                   "Värdet måste vara 0 eller större."));
}

// Kontrollerar ett tal som ska vara ändligt och större än 0.
void requirePositive(std::vector<LineIssue>& issues, double v, int caseId, LineField field)
{
    if (!requireFinite(issues, v, caseId, field))
        return;
    if (!(v > 0))
        issues.push_back(makeIssue(LineIssueKind::Error, caseId, field,
                                   "Värdet måste vara större än 0."));
}

} // namespace detail

namespace {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

using detail::blocks;
using detail::makeIssue;
using detail::ModeRules;
using detail::requireFinite;
using detail::requireNonNegative;
using detail::requirePositive;
using detail::rulesFor;

// VBA:s Sgn: 1, 0 eller -1.
double sgn(double v)
{
    return v > 0 ? 1.0 : (v < 0 ? -1.0 : 0.0);
}

// Lastfallets höjd i räkningen: linhöjden, men href om linhöjden är lägre (planen 3.2, punkt 1).
double heightFor(const LineInput& in, const LoadCase& lc)
{
    return in.lineHeightM < lc.refHeightM ? lc.refHeightM : in.lineHeightM;
}

// Radens lastfall i läget Excel när L läses som arkets rad (planen 4.2, D2): rad 22 + L i
// Ei och 23 + L i Ep. Svarar 0 för den tomma raden 30.
int excelRowToId(LineStage stage, int windFrom)
{
    const int row = (stage == LineStage::Ei ? 22 : 23) + windFrom;
    if (row >= 23 && row <= 29)
        return row - 22;
    if (row >= 31 && row <= 38)
        return row - 23;
    return 0;
}

// Vindtrycket R för ett lastfall ur dess egna indata, före faktorerna (planen 3.2, punkt 2).
double rawPressure(const LineInput& in, int id)
{
    const LoadCase& lc = in.cases[static_cast<std::size_t>(id - 1)];
    const double h = heightFor(in, lc);
    return caseCharPressureNPerM2(in, id) + lc.pressureGradientNPerM3 * (h - lc.refHeightM);
}

// Sant om alla tal som behövs för reducerade trycket q i lastfallet är ändliga.
bool pressureInputsFinite(const LineInput& in, int id)
{
    const LoadCase& lc = in.cases[static_cast<std::size_t>(id - 1)];
    const LineConstants& k = in.constants;
    return std::isfinite(in.lineHeightM) && std::isfinite(k.gustFactor) &&
           std::isfinite(k.resonanceFactor) && std::isfinite(k.dragFactor) &&
           std::isfinite(lc.refHeightM) && std::isfinite(lc.pressureGradientNPerM3) &&
           std::isfinite(caseCharPressureNPerM2(in, id));
}

// Lastfallets egna kontroller: temperatur, vindindata, manuell last och L (planen 5.5).
// Källornas globala fält kontrolleras för sig, så de rapporteras inte en gång per lastfall.
void validateCase(const LineInput& in, int id, std::vector<LineIssue>& issues)
{
    const LoadCase& lc = in.cases[static_cast<std::size_t>(id - 1)];
    const bool tempSourcesOk = std::isfinite(in.minTempC) && std::isfinite(in.maxTempC) &&
                               std::isfinite(in.shortCircuitTempC);
    const double temp = caseTempC(in, id);
    if (!std::isfinite(temp) && tempSourcesOk)
        issues.push_back(makeIssue(LineIssueKind::Error, id, LineField::CaseTemp, "Ogiltigt tal."));

    // Ett manuellt lastfall behöver sitt vindindata bara när ett annat lastfall pekar hit med L.
    if (lc.manual) {
        requireNonNegative(issues, lc.manual->iceNPerM, id, LineField::CaseManualIce);
        requireNonNegative(issues, lc.manual->windNPerM, id, LineField::CaseManualWind);
        bool target = false;
        for (const LoadCase& other : in.cases)
            target = target || (other.windFromCase && *other.windFromCase == id);
        if (!target)
            return;
    }

    requireNonNegative(issues, lc.windMagnitudePercent, id, LineField::CaseMagnitude);
    const double pressure = caseCharPressureNPerM2(in, id);
    const bool windGlobalsOk = std::isfinite(in.normalWindNPerM2) && std::isfinite(in.highWindNPerM2) &&
                               in.normalWindNPerM2 >= 0 && in.highWindNPerM2 >= 0;
    if (!std::isfinite(pressure)) {
        if (std::isfinite(in.normalWindNPerM2) && std::isfinite(in.highWindNPerM2))
            issues.push_back(makeIssue(LineIssueKind::Error, id, LineField::CasePressure,
                                       "Ogiltigt tal."));
    } else if (pressure < 0 && windGlobalsOk) {
        issues.push_back(makeIssue(LineIssueKind::Error, id, LineField::CasePressure,
                                   "Värdet måste vara 0 eller större."));
    }
    requireNonNegative(issues, lc.refHeightM, id, LineField::CaseRefHeight);
    requireFinite(issues, lc.pressureGradientNPerM3, id, LineField::CaseGradient);
    requireNonNegative(issues, lc.iceThicknessMm, id, LineField::CaseIce);
    if (lc.windFromCase && (*lc.windFromCase < 1 || *lc.windFromCase > kLoadCaseCount))
        issues.push_back(makeIssue(LineIssueKind::Error, id, LineField::CaseWindFrom,
                                   "Lastfall-ID för vindparametrarna måste vara 1–15."));
}

// Missing och valideringens fel enligt planen 5.5, alla samlade innan något räknas.
// Svarar true när inget Missing eller Error hittades. Varningen om brottlasten ingår.
bool validate(const LineInput& in, std::vector<LineIssue>& issues)
{
    const LineConstants& k = in.constants;
    if (!in.conductor) {
        issues.push_back(makeIssue(LineIssueKind::Missing, 0, LineField::Conductor,
                                   "Lina eller lindata saknas."));
    } else {
        for (const auto& ci : conductor::validateConductor(*in.conductor)) {
            if (ci.field == conductor::ConductorField::Name)
                continue;
            issues.push_back(makeIssue(LineIssueKind::Error, 0, LineField::Conductor,
                                       "Lindata: " + ci.message));
        }
        if (!in.conductor->breakingLoadKn)
            issues.push_back(makeIssue(LineIssueKind::Warning, 0, LineField::Conductor,
                                       "Linan saknar brottlast. Utnyttjandegraden visas som -."));
    }
    if (!in.normalSpanM)
        issues.push_back(makeIssue(LineIssueKind::Missing, 0, LineField::NormalSpan,
                                   "Normalspannet saknas."));
    else if (requireFinite(issues, *in.normalSpanM, 0, LineField::NormalSpan) && !(*in.normalSpanM > 0))
        issues.push_back(makeIssue(LineIssueKind::Error, 0, LineField::NormalSpan,
                                   "Normalspannet måste vara större än 0."));
    if (!in.tensionMpa)
        issues.push_back(makeIssue(LineIssueKind::Missing, 0, LineField::Tension,
                                   "Uppspänningen saknas."));
    else if (requireFinite(issues, *in.tensionMpa, 0, LineField::Tension) && !(*in.tensionMpa > 0))
        issues.push_back(makeIssue(LineIssueKind::Error, 0, LineField::Tension,
                                   "Uppspänningen måste vara större än 0."));

    requireFinite(issues, in.refTempC, 0, LineField::RefTemp);
    requireFinite(issues, in.minTempC, 0, LineField::MinTemp);
    requireFinite(issues, in.maxTempC, 0, LineField::MaxTemp);
    requireFinite(issues, in.shortCircuitTempC, 0, LineField::ShortCircuitTemp);
    requireNonNegative(issues, in.lineHeightM, 0, LineField::LineHeight);
    requireNonNegative(issues, in.normalWindNPerM2, 0, LineField::NormalWind);
    requireNonNegative(issues, in.highWindNPerM2, 0, LineField::HighWind);
    requireNonNegative(issues, k.iceDensityKgM3, 0, LineField::IceDensity);
    if (in.mode == CalcMode::Excel)   // D10: läget New använder inte O10
        requirePositive(issues, k.pi, 0, LineField::Pi);
    requirePositive(issues, k.gravity, 0, LineField::Gravity);
    requireNonNegative(issues, k.gustFactor, 0, LineField::GustFactor);
    requireNonNegative(issues, k.resonanceFactor, 0, LineField::ResonanceFactor);
    requireNonNegative(issues, k.dragFactor, 0, LineField::DragFactor);
    requireNonNegative(issues, k.minIceNPerM, 0, LineField::MinIce);
    requirePositive(issues, k.maxUtilizationPercent, 0, LineField::MaxUtilization);
    if (k.transpositionCase < 1 || k.transpositionCase > kEiCaseCount)
        issues.push_back(makeIssue(LineIssueKind::Error, 0, LineField::TranspositionCase,
                                   "Lastfallet för transponering måste vara ett av lastfallen 1–7."));

    for (int id = 1; id <= kLoadCaseCount; ++id)
        validateCase(in, id, issues);

    // L måste finnas där lastfallet har is utan vind. Kontrolleras när talen är ändliga.
    for (int id = 1; id <= kLoadCaseCount; ++id) {
        const LoadCase& lc = in.cases[static_cast<std::size_t>(id - 1)];
        if (lc.manual || lc.windFromCase || !pressureInputsFinite(in, id))
            continue;
        const double q = rawPressure(in, id) * k.gustFactor * k.resonanceFactor * k.dragFactor;
        if (q == 0 && lc.iceThicknessMm != 0 && std::isfinite(lc.iceThicknessMm))
            issues.push_back(makeIssue(LineIssueKind::Error, id, LineField::CaseWindFrom,
                                       "Lastfallet har is utan vind och behöver ett lastfall-ID för "
                                       "vindparametrarna."));
    }

    return std::none_of(issues.begin(), issues.end(), blocks);
}

// Det lasträkningen lämnar förutom lasterna: kolumnerna som motorn inte räknar (M, R och T).
struct CaseLoadInfo {
    double charPressureNPerM2 = 0;
    std::optional<double> heightM;
    std::optional<double> pressureNPerM2;
    std::optional<double> iceEquivalentMm;
};

// Laster per lastfall (planen 3.2): vindtryck R i ett första varv för alla lastfall och
// sedan vindlast, islast, motsvarande istjocklek och höjd i ett andra varv. Resultatet
// blir som efter Excels andra omräkning, eftersom L får peka framåt. Lasterna läggs i
// loads (lastfall 1-15) och kolumnerna motorn inte räknar i info.
void computeLoads(const LineInput& in, std::vector<LineIssue>& issues,
                  std::array<StageLoad, kLoadCaseCount>& loads,
                  std::array<CaseLoadInfo, kLoadCaseCount>& info)
{
    const ModeRules rules = rulesFor(in.mode);
    const conductor::Conductor& c = *in.conductor;
    const LineConstants& k = in.constants;
    const double dia = c.diameterMm;
    const double qe = c.weightNPerM;
    const double pi = rules.sheetPi ? k.pi : std::numbers::pi;   // D10
    const double grav = k.gravity;
    const double isdens = (k.iceDensityKgM3 / 1000) * k.gravity;

    std::array<double, kLoadCaseCount> temp{};
    std::array<double, kLoadCaseCount> rawR{};
    for (int id = 1; id <= kLoadCaseCount; ++id) {
        const auto i = static_cast<std::size_t>(id - 1);
        temp[i] = caseTempC(in, id);
        rawR[i] = rawPressure(in, id);
    }

    for (int id = 1; id <= kLoadCaseCount; ++id) {
        const auto i = static_cast<std::size_t>(id - 1);
        const LoadCase& lc = in.cases[i];
        loads[i].tempC = temp[i];
        info[i].charPressureNPerM2 = caseCharPressureNPerM2(in, id);

        if (lc.manual) {
            loads[i].iceNPerM = lc.manual->iceNPerM;
            loads[i].windNPerM = lc.manual->windNPerM;
            continue;
        }

        const double h = heightFor(in, lc);
        const double rr = rawR[i];
        const double q = rr * k.gustFactor * k.resonanceFactor * k.dragFactor;
        const double dIce = dia + lc.iceThicknessMm * 2;
        const double windLoad = q * (lc.windMagnitudePercent / 100) * dIce / 1000;
        const double iceWind = isdens * (dIce * dIce - dia * dia) * pi / 4 / 1000;
        const bool calm = q == 0 && lc.iceThicknessMm != 0;

        // Vindtrycket i basen för isen vid vindstilla: R i lastfallet L, annars lastfallets eget.
        double base = rr;
        if (calm) {
            double refR = 0;
            const int windFrom = lc.windFromCase.value_or(1);
            int target = windFrom;
            if (rules.excelWindRows) {
                // D2: Excel läser arkets rad 22 + L (Ei) eller 23 + L (Ep)
                target = excelRowToId(stageOf(id), windFrom);
                if (stageOf(windFrom) != stageOf(id)) {
                    std::string msg = "Lastfall-ID " + std::to_string(windFrom) +
                                      " pekar till det andra stadiet. Excel läser då ";
                    msg += target == 0 ? "en tom rad, och vindtrycket blir 0."
                                       : "lastfall " + std::to_string(target) + ".";
                    issues.push_back(makeIssue(LineIssueKind::Warning, id, LineField::CaseWindFrom, msg));
                }
            }
            if (target != 0) {
                if (rules.manualRefZero && in.cases[static_cast<std::size_t>(target - 1)].manual) {
                    // D3: Excel har tömt R i ett lastfall med manuell last
                    issues.push_back(makeIssue(
                        LineIssueKind::Warning, id, LineField::CaseWindFrom,
                        "Lastfall " + std::to_string(target) +
                            " har manuell last. Excel läser då inget vindtryck, och vindtrycket blir 0."));
                } else {
                    refR = rawR[static_cast<std::size_t>(target - 1)];
                }
            }
            base = refR + lc.pressureGradientNPerM3 * (h - lc.refHeightM);
        }
        const double halfWind = base * k.resonanceFactor * 1 * dIce / 1000;
        double calmIce = std::sqrt(halfWind * halfWind + (qe + iceWind) * (qe + iceWind)) - qe;

        double u = iceWind;
        if (calm) {
            if (calmIce < k.minIceNPerM)
                calmIce = k.minIceNPerM;
            u = calmIce;
        } else if (lc.iceThicknessMm == 0) {
            u = 0;
        }

        // Motsvarande istjocklek vid vindstilla (kolumn T), också på rader med vind och is.
        double tIce = 0;
        if (lc.iceThicknessMm != 0)
            tIce = ((std::sqrt((calmIce / grav) * 4 / (1 * pi * (isdens / grav) * 1000) +
                               (dia / 1000) * (dia / 1000)) * 1000) - dia) / 2;

        loads[i].iceNPerM = u;
        loads[i].windNPerM = windLoad;
        info[i].heightM = lc.windMagnitudePercent == 0 ? 0.0 : in.lineHeightM;
        info[i].pressureNPerM2 = rr;
        info[i].iceEquivalentMm = tIce;
    }
}

// Linberäkningens lastfall som motorns indata: lastfall 1-7 är Ei och 8-15 är Ep.
StagedInput stagedInputFor(const LineInput& in, const std::array<StageLoad, kLoadCaseCount>& loads)
{
    StagedInput s;
    s.mode = in.mode;
    s.conductor = *in.conductor;
    s.normalSpanM = *in.normalSpanM;
    s.tensionMpa = *in.tensionMpa;
    s.refTempC = in.refTempC;
    s.pi = in.constants.pi;
    s.maxUtilizationPercent = in.constants.maxUtilizationPercent;
    s.ei.assign(loads.begin(), loads.begin() + kEiCaseCount);
    s.ep.assign(loads.begin() + kEiCaseCount, loads.end());
    s.transpositionIndex = static_cast<std::size_t>(in.constants.transpositionCase - 1);
    return s;
}

// Motorns svar som Linberäkningens resultat: lastfall id får sitt ID, sina laster och de
// kolumner motorn inte räknar, och mellanvärdena får Linberäkningens namn.
LineResult lineResultFor(const LineInput& in, const StagedResult& sr,
                         const std::array<CaseLoadInfo, kLoadCaseCount>& info)
{
    LineResult out;
    out.mode = in.mode;
    for (int id = 1; id <= kLoadCaseCount; ++id) {
        const auto i = static_cast<std::size_t>(id - 1);
        LoadCaseResult r = id <= kEiCaseCount ? sr.ei[i] : sr.ep[i - kEiCaseCount];
        r.id = id;
        r.stage = stageOf(id);
        r.charPressureNPerM2 = info[i].charPressureNPerM2;
        r.heightM = info[i].heightM;
        r.pressureNPerM2 = info[i].pressureNPerM2;
        r.iceEquivalentMm = info[i].iceEquivalentMm;
        out.cases[i] = r;
    }
    out.k1 = sr.k1;
    out.unloadedTranspositionStressMpa = sr.unloadedTranspositionStressMpa;
    out.transpositionEivCase = sr.transpositionEivIndex + 1;
    out.transpositionModulusMpa = sr.transpositionModulusMpa;
    out.transpositionStressMpa = sr.transpositionStressMpa;
    out.epReferenceStressMpa = sr.epReferenceStressMpa;
    out.epReferenceTempC = sr.epReferenceTempC;
    out.stakingMall = out.cases[kLoadCaseCount - 1].mall;
    return out;
}

} // namespace

// Stadiet för lastfall id: Ei för 1-7, Ep för allt annat.
LineStage stageOf(int id)
{
    return id >= 1 && id <= kEiCaseCount ? LineStage::Ei : LineStage::Ep;
}

// Lastfallets temperatur i input.mode: talet i läget Excel (D7-D9), annars källan.
// Ett ID utanför 1-15 är ett programfel och ger 0.
double caseTempC(const LineInput& input, int id)
{
    if (id < 1 || id > kLoadCaseCount)
        return 0;
    const LoadCase& lc = input.cases[static_cast<std::size_t>(id - 1)];
    if (input.mode == CalcMode::Excel)
        return lc.tempC;
    switch (lc.tempSource) {
    case TempSource::Min:
        return input.minTempC;
    case TempSource::MinPlus20:
        return input.minTempC + 20;
    case TempSource::Max:
        return input.maxTempC;
    case TempSource::ShortCircuit:
        return input.shortCircuitTempC;
    case TempSource::ShortCircuitRise:
        return input.minTempC + (input.shortCircuitTempC - input.maxTempC);
    case TempSource::Fixed:
        break;
    }
    return lc.tempC;
}

// Lastfallets karakteristiska vindtryck i input.mode: talet i läget Excel (D7-D9), annars källan.
// Ett ID utanför 1-15 är ett programfel och ger 0.
double caseCharPressureNPerM2(const LineInput& input, int id)
{
    if (id < 1 || id > kLoadCaseCount)
        return 0;
    const LoadCase& lc = input.cases[static_cast<std::size_t>(id - 1)];
    if (input.mode == CalcMode::Excel)
        return lc.charPressureNPerM2;
    switch (lc.pressureSource) {
    case PressureSource::Normal:
        return input.normalWindNPerM2;
    case PressureSource::High:
        return input.highWindNPerM2;
    case PressureSource::Fixed:
        break;
    }
    return lc.charPressureNPerM2;
}

// VBA:s ACOS med arkets pi. Vid y = 1 och y = -1 skiljer lägena (planen 4.2, D6).
double vbaAcos(double y, double pi, CalcMode mode)
{
    if (y == 1 || y == -1) {
        if (mode == CalcMode::Excel)
            return pi / 2;   // D6: Excel ger pi / 2
        return y == 1 ? 0.0 : pi;
    }
    if (!(std::fabs(y) < 1))
        return kNaN;
    return -std::atan(y / std::sqrt(1 - y * y)) + pi / 2;
}

// Roten till x^3 + c*x^2 - d = 0 som VBA:s TREDJEGRAD: Cardano när z >= 0, annars den
// trigonometriska lösningen med rotvalet närmast sigmaRef. Samma uttryck i samma ordning.
double solveStateCubic(double c, double d, double pi, double sigmaRef, CalcMode mode)
{
    const double p = -c * c / 3;
    const double q = 2 * std::pow(c, 3) / 27 - d;
    const double z = q * q / 4 + std::pow(p, 3) / 27;
    double x = kNaN;
    if (z >= 0) {
        const double sz = std::sqrt(z);
        const double u = std::pow(std::fabs(sz - q / 2), 1.0 / 3.0) * sgn(sz - q / 2);
        const double v = std::pow(std::fabs(-sz - q / 2), 1.0 / 3.0) * sgn(-sz - q / 2);
        x = u + v - c / 3;
    } else {
        const double inner = -p * std::pow(p, 2) / 27;
        const double r = 2 * std::fabs(std::pow(std::sqrt(inner), 1.0 / 3.0)) * sgn(inner);
        const double f = vbaAcos(-q / 2 / std::sqrt(inner), pi, mode);
        double x1 = r * std::cos(f / 3) - c / 3;
        double x2 = r * std::cos(f / 3 + 2.0 / 3.0 * pi) - c / 3;
        double x3 = r * std::cos(f / 3 + 4.0 / 3.0 * pi) - c / 3;
        if (x1 < 0)
            x1 = -1e25;
        if (x2 < 0)
            x2 = -1e25;
        if (x3 < 0)
            x3 = -1e25;
        const double a1 = std::fabs(sigmaRef - x1);
        const double a2 = std::fabs(sigmaRef - x2);
        const double a3 = std::fabs(sigmaRef - x3);
        double d8 = 0;
        if (a1 > a2 && a3 > a2)
            d8 = a2;
        if (a2 > a1 && a3 > a1)
            d8 = a1;
        if (a1 > a3 && a2 > a3)
            d8 = a3;
        if (a1 - d8 < 0.000005)
            x = x1;
        if (a3 - d8 < 0.000005)
            x = x3;
        if (a2 - d8 < 0.000005)
            x = x2;
        if (std::isfinite(x) && x < 0)
            x = kNaN;
    }
    return std::isfinite(x) ? x : kNaN;
}

// Linberäkningen: validerar, räknar lasterna och kör motorn (calculateStaged). Upplysningarna
// sorteras med hela beräkningen först och sedan lastfall 1-15, i den ordning de uppstod.
LineCalculation calculateLine(const LineInput& input)
{
    LineCalculation calc;
    if (validate(input, calc.issues)) {
        std::array<StageLoad, kLoadCaseCount> loads{};
        std::array<CaseLoadInfo, kLoadCaseCount> info{};
        computeLoads(input, calc.issues, loads, info);
        StagedCalculation staged = calculateStaged(stagedInputFor(input, loads));
        calc.issues.insert(calc.issues.end(), staged.issues.begin(), staged.issues.end());
        if (staged.result)
            calc.result = lineResultFor(input, *staged.result, info);
    }
    std::stable_sort(calc.issues.begin(), calc.issues.end(),
                     [](const LineIssue& a, const LineIssue& b) { return a.caseId < b.caseId; });
    return calc;
}

} // namespace kalkyl::linecalc
