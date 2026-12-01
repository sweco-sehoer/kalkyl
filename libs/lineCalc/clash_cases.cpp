#include "lineCalc/clash_cases.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "lineCalc/calc_detail.h"
#include "lineCalc/staged_calc.h"

namespace kalkyl::linecalc {

namespace {

using detail::makeIssue;
using detail::requireFinite;
using detail::requireNonNegative;
using detail::requirePositive;

// Stakningsfallet kommer efter de 23 lastfallen (nr 24 i makrot).
constexpr std::size_t kStakingIndex = kClashCaseCount;
// Makrot räknar 48 lastfall i båda stadierna (ANTLASTFALL_160421 = 48).
constexpr std::size_t kExcelCaseCount = 48;

// Lastfallsnamnen och faktorerna i kolumn L och M på bladet Sammanslagning (rad 23-48).
const std::array<ClashCase, kClashCaseCount> kCases{{
    {"101-G", 1, 0},       {"102-E", 1, 0},       {"103-E8B2", 1, 0.2},  {"104-E6B4", 1, 0.4},
    {"105-E4B6", 1, 0.6},  {"106-E2B8", 1, 0.8},  {"107-B", 1, 1},      {"108-B8A2", 0.8, 1},
    {"109-B6A4", 0.6, 1},  {"110-B4A6", 0.4, 1},  {"111-B2A8", 0.2, 1},  {"112-A", 0, 1},
    {"201-F", 0, 0},       {"202-F8C2", 0, 0.14}, {"203-F6C4", 0, 0.28}, {"204-F4C6", 0, 0.42},
    {"205-F2C8", 0, 0.56}, {"206-C", 0, 0.7},     {"207-C8D2", 0.2, 0.7}, {"208-C6D4", 0.4, 0.7},
    {"209-C4D6", 0.6, 0.7}, {"210-C2D8", 0.8, 0.7}, {"211-D", 1, 0.7},
}};

// Kontrollerar indata enligt Linberäkningens regler (Missing för saknade uppgifter, Error för
// ogiltiga tal) och samlar alla upplysningar. Svarar true när inget Missing eller Error finns.
bool validateClash(const ClashLineInput& in, std::vector<LineIssue>& issues)
{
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
    requireFinite(issues, in.stakingTempC, 0, LineField::None);
    requireNonNegative(issues, in.lineHeightM, 0, LineField::LineHeight);
    requireNonNegative(issues, in.normalWindNPerM2, 0, LineField::NormalWind);
    requireNonNegative(issues, in.refHeightM, 0, LineField::CaseRefHeight);
    requireFinite(issues, in.pressureGradientNPerM3, 0, LineField::CaseGradient);
    requirePositive(issues, in.maxUtilizationPercent, 0, LineField::MaxUtilization);
    requireNonNegative(issues, in.iceThicknessMm, 0, LineField::CaseIce);
    requireNonNegative(issues, in.iceDensityKgM3, 0, LineField::IceDensity);
    if (in.mode == CalcMode::Excel)   // D10: läget Ny använder inte O11
        requirePositive(issues, in.pi, 0, LineField::Pi);
    requirePositive(issues, in.gravity, 0, LineField::Gravity);
    requireNonNegative(issues, in.gustFactor, 0, LineField::GustFactor);
    requireNonNegative(issues, in.resonanceFactor, 0, LineField::ResonanceFactor);
    requireNonNegative(issues, in.dragFactor, 0, LineField::DragFactor);
    requireNonNegative(issues, in.minIceNPerM, 0, LineField::MinIce);
    if (in.transpositionCase < 1 || in.transpositionCase > kClashCaseCount)
        issues.push_back(makeIssue(LineIssueKind::Error, 0, LineField::TranspositionCase,
                                   "Lastfallet för transponering måste vara ett av lastfallen 1–23."));
    return std::none_of(issues.begin(), issues.end(), detail::blocks);
}

// Lasterna för en lina (Modul2 lastfallsamman_160421) i ordningen: de 23 lastfallen, stakningsfallet
// och, när padTo är större, tomma lastfall vid 0 °C. Vindtrycket qvind ges i windPressure.
std::vector<StageLoad> clashLoads(const ClashLineInput& in, double pi, double stakingTempC,
                                  std::size_t padTo, double& windPressure)
{
    const conductor::Conductor& c = *in.conductor;
    const double dia = c.diameterMm;
    const double qe = c.weightNPerM;
    const double isdens = (in.iceDensityKgM3 / 1000) * in.gravity;
    const double href = in.refHeightM;

    // Vindtrycket vid linhöjden, reducerat med Gc, Gq och Cc i makrots ordning
    double height = in.lineHeightM;
    if (height < href)
        height = href;
    double qvind = in.normalWindNPerM2 + in.pressureGradientNPerM3 * (height - href);
    qvind = qvind * in.resonanceFactor * in.gustFactor * in.dragFactor;
    windPressure = qvind;

    std::vector<StageLoad> loads(std::max<std::size_t>(padTo, kStakingIndex + 1));
    for (int n = 1; n <= kClashCaseCount; ++n) {
        const ClashCase& cc = kCases[static_cast<std::size_t>(n - 1)];
        StageLoad& l = loads[static_cast<std::size_t>(n - 1)];
        const double dIce = dia + in.iceThicknessMm * cc.iceFactor * 2;
        const bool noIce = n >= 13 && n <= 18;   // 201-F till 206-C har ingen islast
        l.windNPerM = (qvind * cc.windFactor) * (noIce ? dia : dIce) / 1000;
        l.iceNPerM = noIce ? 0.0
                           : isdens * pi / 4 * ((dia + 2 * in.iceThicknessMm * cc.iceFactor) *
                                                    (dia + 2 * in.iceThicknessMm * cc.iceFactor) -
                                                dia * dia) / 1000;
    }

    // 101-G: lasten i 107-B lagd lodrätt, men minst minsta islasten
    const StageLoad& b = loads[6];
    const double wind7 = (b.windNPerM * 10) / 10;
    const double ice7 = (b.iceNPerM * 10) / 10;
    loads[0].windNPerM = 0;
    loads[0].iceNPerM = std::sqrt(wind7 * wind7 + (qe + ice7) * (qe + ice7)) - qe;
    if (loads[0].iceNPerM < in.minIceNPerM)
        loads[0].iceNPerM = in.minIceNPerM;

    loads[kStakingIndex].tempC = stakingTempC;
    return loads;
}

// Ett stadiums lastfall (de 23) ur motorns svar, med lastfallets nummer och stadium.
void copyStage(const std::vector<LoadCaseResult>& from, LineStage stage, double normalWind,
               std::array<LoadCaseResult, kClashCaseCount>& to)
{
    for (std::size_t i = 0; i < to.size(); ++i) {
        to[i] = from[i];
        to[i].id = static_cast<int>(i) + 1;
        to[i].stage = stage;
        to[i].charPressureNPerM2 = i == 0 ? 0.0 : normalWind;
    }
}

} // namespace

// Lastfallstabellen: namn, islastfaktor och vindlastfaktor för de 23 lastfallen.
const std::array<ClashCase, kClashCaseCount>& clashCases()
{
    return kCases;
}

// Sammanslagningens linberäkning: validerar, räknar lasterna som lastfallsamman_160421 och kör
// motorn. Läget Excel ger 48 laster per stadium och avrundar stakningstemperaturen (E3).
ClashLineCalculation calculateClashLine(const ClashLineInput& input)
{
    ClashLineCalculation calc;
    if (!validateClash(input, calc.issues))
        return calc;

    const bool excel = input.mode == CalcMode::Excel;
    const double pi = excel ? input.pi : std::numbers::pi;
    const double stakingTemp = excel ? std::nearbyint(input.stakingTempC) : input.stakingTempC;

    StagedInput staged;
    staged.mode = input.mode;
    staged.conductor = *input.conductor;
    staged.normalSpanM = *input.normalSpanM;
    staged.tensionMpa = *input.tensionMpa;
    staged.refTempC = input.refTempC;
    staged.pi = input.pi;
    staged.maxUtilizationPercent = input.maxUtilizationPercent;
    staged.transpositionIndex = static_cast<std::size_t>(input.transpositionCase - 1);

    double windPressure = 0;
    const std::vector<StageLoad> all =
        clashLoads(input, pi, stakingTemp, excel ? kExcelCaseCount : kStakingIndex + 1, windPressure);
    if (excel) {
        staged.ei = all;   // D1, D4: Ei räknas på alla 48
        staged.ep = all;
    } else {
        staged.ei.assign(all.begin(), all.begin() + kClashCaseCount);
        staged.ep.assign(all.begin(), all.begin() + kStakingIndex + 1);
    }

    StagedCalculation sc = calculateStaged(staged);
    calc.issues.insert(calc.issues.end(), sc.issues.begin(), sc.issues.end());
    if (!sc.result)
        return calc;

    ClashLineResult r;
    copyStage(sc.result->ei, LineStage::Ei, input.normalWindNPerM2, r.ei);
    copyStage(sc.result->ep, LineStage::Ep, input.normalWindNPerM2, r.ep);
    r.stakingMall = sc.result->ep[kStakingIndex].mall;
    r.windPressureNPerM2 = windPressure;
    calc.result = r;
    return calc;
}

} // namespace kalkyl::linecalc
