// Texterna, valideringen av indata, talen ur linberäkningen (basisOf), spannlängderna och blocket
// Underlag. Själva beräkningen ligger i local_ice_solve.cpp och källorna i local_ice_source.cpp.
#include "localIceCalc/local_ice_calc.h"

#include "localIceCalc/local_ice_detail.h"
#include "tableText/table_text.h"

#include <algorithm>
#include <cmath>

namespace kalkyl::localicecalc {

namespace {

using tabletext::formatDecimal;

constexpr double kVbaIntegerMax = 32767;

// Talet med decimalkomma, decimals -1 = kortaste form.
std::string fmt(double value, int decimals = -1)
{
    return formatDecimal(value, decimals, ',');
}

// Rubriken inom citattecken som i texterna i planen 7.7.
std::string quoted(Field field)
{
    return "”" + std::string(fieldLabel(field)) + "”";
}

// Sant om talet är ett heltal.
bool isWhole(double v)
{
    return std::isfinite(v) && v == std::floor(v);
}

// Antalet spannlängder, utan tak: Excel heltalsstegen, Ny min + k * steg inom max + 1e-9 * max.
double countSpans(const LocalIceInput& in, CalcMode mode)
{
    double min = in.minSpanM;
    double max = in.maxSpanM;
    double step = in.stepM;
    if (mode == CalcMode::Excel) {
        const auto a = detail::vbaInteger(min);
        const auto b = detail::vbaInteger(max);
        const auto c = detail::vbaInteger(step);
        if (!a || !b || !c)
            return 0;
        min = *a;
        max = *b;
        step = *c;
    }
    if (!(step > 0) || !(max >= min))
        return 0;
    const double limit = mode == CalcMode::Excel ? max : max + 1e-9 * max;
    double n = std::floor((limit - min) / step) + 1;
    while (min + n * step <= limit)
        ++n;
    while (n > 0 && min + (n - 1) * step > limit)
        --n;
    return std::max(n, 0.0);
}

}  // namespace

// Arkets rubrik för fältet, ordagrant ur C3-C9.
std::string_view fieldLabel(Field field)
{
    switch (field) {
    case Field::Line: return "Linberäkning";
    case Field::NormalSpan: return "Normalspann";
    case Field::ChainLength: return "Isolatorkedjans längd (m)";
    case Field::ChainMass: return "Isolatorkedjans vikt (kg)";
    case Field::MinSpan: return "Minsta isspann (m)";
    case Field::MaxSpan: return "Största isspann (m)";
    case Field::Step: return "Intervall, spann (m)";
    case Field::Ice: return "Lokal islast per lina (N/m)";
    case Field::SpanCount: return "Antal spann mellan spännstolpar (st)";
    case Field::None: break;
    }
    return {};
}

// Texten för ett indatafält. Ett fält utanför de sju ger en tom reservsträng.
std::string& textOf(InputText& in, Field field)
{
    switch (field) {
    case Field::ChainLength: return in.chainLengthM;
    case Field::ChainMass: return in.chainMassKg;
    case Field::MinSpan: return in.minSpanM;
    case Field::MaxSpan: return in.maxSpanM;
    case Field::Step: return in.stepM;
    case Field::Ice: return in.iceNPerM;
    case Field::SpanCount: return in.spanCount;
    default: break;
    }
    static std::string fallback;
    fallback.clear();
    return fallback;
}

const std::string& textOf(const InputText& in, Field field)
{
    return textOf(const_cast<InputText&>(in), field);
}

// Texten användaren skrev som kanonisk decimaltext. Negativt tal, inget tal och, för antalet spann,
// ett tal med decimaler ger tomt svar. Tom text ger "".
std::optional<std::string> acceptField(Field field, std::string_view text)
{
    const auto normalized = tabletext::normalizeDecimal(text);
    if (!normalized)
        return std::nullopt;
    if (normalized->empty())
        return std::string();
    const auto value = tabletext::parseDecimal(*normalized);
    if (!value || !std::isfinite(*value) || *value < 0)
        return std::nullopt;
    std::string canonical = *normalized;
    if (!canonical.empty() && canonical.front() == '-')
        canonical.erase(0, 1);   // -0 blir 0
    if (field == Field::SpanCount) {
        const auto dot = canonical.find('.');
        if (dot != std::string::npos) {
            if (canonical.find_first_not_of('0', dot + 1) != std::string::npos)
                return std::nullopt;
            canonical.erase(dot);
        }
    }
    return canonical;
}

// Talen som arket läser ur VBA-globalerna, med samma uttryck som lineCalc, och lastfall 11.
LineBasis basisOf(const linecalc::LineInput& input, const linecalc::LineResult& result)
{
    LineBasis b;
    if (input.conductor) {
        const conductor::Conductor& c = *input.conductor;
        b.weightNPerM = c.weightNPerM;
        b.areaMm2 = c.areaMm2;
        b.ePermanentMpa = c.ePermanentMpa;
        b.alphaPerC = c.alphaE6PerC * std::pow(10.0, -6);
    }
    b.normalSpanM = input.normalSpanM.value_or(0);
    b.epRefStressMpa = result.epReferenceStressMpa;
    b.epRefTempC = result.epReferenceTempC;
    b.pi = input.constants.pi;
    b.gravity = input.constants.gravity;
    const auto index = static_cast<std::size_t>(kBaseCaseId - 1);
    b.case11Name = input.cases[index].name;
    b.case11TempC = result.cases[index].tempC;
    b.case11IceNPerM = result.cases[index].iceNPerM;
    b.case11ForceN = result.cases[index].forceN;
    return b;
}

// Indata som tal efter reglerna i planen 7.7. Upplysningarna står i fältens ordning, med
// varningarna sist. I läget Excel räknas minsta, största och intervall som VBA:s Integer (I7).
ParsedInput parseInput(const InputText& text, CalcMode mode)
{
    ParsedInput out;
    std::vector<Issue> warnings;
    const auto add = [&](IssueKind kind, Field field, std::string message) {
        Issue issue;
        issue.kind = kind;
        issue.field = field;
        issue.message = std::move(message);
        (kind == IssueKind::Warning ? warnings : out.issues).push_back(std::move(issue));
    };
    const bool excel = mode == CalcMode::Excel;

    std::array<std::optional<double>, 7> v;
    for (std::size_t i = 0; i < kInputFields.size(); ++i) {
        const std::string& s = textOf(text, kInputFields[i]);
        if (s.empty()) {
            add(IssueKind::Missing, kInputFields[i], "Fyll i " + quoted(kInputFields[i]) + ".");
        } else if (const auto d = tabletext::parseDecimal(s); d && std::isfinite(*d)) {
            v[i] = *d;
        } else {
            add(IssueKind::Error, kInputFields[i], "Ogiltigt tal i " + quoted(kInputFields[i]) + ".");
        }
    }
    auto& chain = v[0];
    auto& mass = v[1];
    auto& minS = v[2];
    auto& maxS = v[3];
    auto& step = v[4];
    auto& ice = v[5];
    auto& count = v[6];

    if (chain && !(*chain > 0))
        add(IssueKind::Error, Field::ChainLength, "Isolatorkedjans längd måste vara större än 0.");
    if (mass && *mass < 0)
        add(IssueKind::Error, Field::ChainMass, "Isolatorkedjans vikt får inte vara negativ.");
    if (minS && !(*minS > 0))
        add(IssueKind::Error, Field::MinSpan, "Minsta isspann måste vara större än 0.");
    if (ice && *ice < 0)
        add(IssueKind::Error, Field::Ice, "Lokal islast får inte vara negativ.");

    // I7: arkets Integer. Heltalen ersätter talen i läget Excel.
    const auto tooBig = [&](Field f) {
        add(IssueKind::Error, f,
            "Arket räknar isspann och intervall som heltal upp till 32767. " + quoted(f) +
                " är för stort.");
    };
    std::optional<double> minUse = minS;
    std::optional<double> maxUse = maxS;
    std::optional<double> stepUse = step;
    if (excel) {
        const auto convert = [&](std::optional<double>& value, Field f, bool alreadyBad) {
            if (!value || alreadyBad)
                return;
            const auto r = detail::vbaInteger(*value);
            if (!r) {
                tooBig(f);
                value.reset();
                return;
            }
            if (static_cast<double>(*r) != *value)
                add(IssueKind::Warning, f,
                    "Arket avrundar " + quoted(f) + " till " + std::to_string(*r) + ".");
            value = static_cast<double>(*r);
        };
        convert(minUse, Field::MinSpan, minS && !(*minS > 0));
        convert(maxUse, Field::MaxSpan, false);
        convert(stepUse, Field::Step, step && !(*step > 0));
        if (minUse && *minUse == 0 && minS && *minS > 0)
            add(IssueKind::Error, Field::MinSpan, "Minsta isspann måste vara större än 0.");
        if (stepUse && *stepUse == 0 && step && *step > 0)
            add(IssueKind::Error, Field::Step, "Intervallet blir 0 när arket avrundar det till heltal.");
        if (maxUse && stepUse && *stepUse > 0 && *maxUse + *stepUse > kVbaIntegerMax)
            tooBig(Field::MaxSpan);
    }
    if (minUse && maxUse && *maxUse < *minUse)
        add(IssueKind::Error, Field::MaxSpan, "Största isspann får inte vara mindre än minsta isspann.");
    if (step && !(*step > 0))
        add(IssueKind::Error, Field::Step, "Intervallet måste vara större än 0.");

    if (count && !(isWhole(*count) && *count >= 1 && *count <= 1e9))
        add(IssueKind::Error, Field::SpanCount,
            "Antal spann mellan spännstolpar måste vara ett heltal, minst 1.");

    const bool anyBlocking = std::any_of(out.issues.begin(), out.issues.end(), [](const Issue& i) {
        return i.kind != IssueKind::Warning;
    });
    LocalIceInput in;
    if (!anyBlocking) {
        in.chainLengthM = *chain;
        in.chainMassKg = *mass;
        in.minSpanM = *minUse;
        in.maxSpanM = *maxUse;
        in.stepM = *stepUse;
        in.iceNPerM = *ice;
        in.spanCount = static_cast<int>(*count);
        const double rows = countSpans(in, mode);
        if (rows > kMaxRows)
            add(IssueKind::Error, Field::Step,
                "Det blir " + fmt(rows, 0) + " spannlängder. Högst " + std::to_string(kMaxRows) +
                    " går att räkna, öka intervallet.");   // I10
        else
            out.input = in;
    }
    out.issues.insert(out.issues.end(), warnings.begin(), warnings.end());
    return out;
}

// Spannlängderna: Excel heltalsstegen i For-slingan, Ny min + k * steg inom max + 1e-9 * max.
// Högst kMaxRows + 1 längder, så att ett för stort antal syns men inte fyller minnet.
std::vector<double> spanLengths(const LocalIceInput& in, CalcMode mode)
{
    std::vector<double> out;
    const double n = std::min(countSpans(in, mode), static_cast<double>(kMaxRows) + 1);
    double min = in.minSpanM;
    double step = in.stepM;
    if (mode == CalcMode::Excel) {
        const auto a = detail::vbaInteger(min);
        const auto c = detail::vbaInteger(step);
        if (!a || !c)
            return out;
        min = *a;
        step = *c;
    }
    for (int k = 0; k < static_cast<int>(n); ++k)
        out.push_back(min + k * step);
    return out;
}

// parseInput och sedan beräkningen. Indatats varningar står före beräkningens upplysningar.
Calculation calculateLocalIce(const LineBasis& basis, const InputText& text, CalcMode mode)
{
    const ParsedInput parsed = parseInput(text, mode);
    if (!parsed.input) {
        Calculation calc;
        calc.issues = parsed.issues;
        return calc;
    }
    Calculation calc = calculateLocalIce(basis, *parsed.input, mode);
    calc.issues.insert(calc.issues.begin(), parsed.issues.begin(), parsed.issues.end());
    return calc;
}

// Spannlängden som den visas: decimalkomma, kortaste form, avrundad mot flyttalsbrus.
std::string spanText(double spanM)
{
    return fmt(std::round(spanM * 1e9) / 1e9);
}

// F: Excel Int (golv), Ny vanlig avrundning (I6).
std::string forceText(const Row& row, CalcMode mode)
{
    if (!row.computed)
        return {};
    return fmt(mode == CalcMode::Excel ? std::floor(row.forceN) : std::round(row.forceN), 0);
}

// b med två decimaler: Excel Int(b * 100) / 100, Ny avrundad bort från noll.
std::string sagText(const Row& row, CalcMode mode)
{
    if (!row.computed)
        return {};
    const double scaled = row.sagM * 100;
    return fmt((mode == CalcMode::Excel ? std::floor(scaled) : std::round(scaled)) / 100, 2);
}

// Mallnumret: Excel Int (golv), Ny vanlig avrundning.
std::string mallText(const Row& row, CalcMode mode)
{
    if (!row.computed)
        return {};
    return fmt(mode == CalcMode::Excel ? std::floor(row.mall) : std::round(row.mall), 0);
}

// Radens upplysningar med semikolon emellan.
std::string remarkText(const Calculation& calc, int row)
{
    std::string out;
    for (const Issue& issue : calc.issues) {
        if (issue.row != row)
            continue;
        if (!out.empty())
            out += "; ";
        out += issue.message;
    }
    return out;
}

// Största F bland de räknade raderna, som den visas.
std::string maxForceText(const Calculation& calc)
{
    if (!calc.result)
        return {};
    const Row* best = nullptr;
    for (const Row& row : calc.result->rows)
        if (row.computed && (!best || row.forceN > best->forceN))
            best = &row;
    return best ? forceText(*best, calc.result->mode) : std::string();
}

// Mallnumren som ett nummer eller "minsta–största" (tankstreck).
std::string mallRangeText(const Calculation& calc)
{
    if (!calc.result)
        return {};
    const Row* lo = nullptr;
    const Row* hi = nullptr;
    for (const Row& row : calc.result->rows) {
        if (!row.computed)
            continue;
        if (!lo || row.mall < lo->mall)
            lo = &row;
        if (!hi || row.mall > hi->mall)
            hi = &row;
    }
    if (!lo)
        return {};
    const std::string a = mallText(*lo, calc.result->mode);
    const std::string b = mallText(*hi, calc.result->mode);
    return a == b ? a : a + "–" + b;
}

// Raderna i blocket Underlag: spannet och normalspannet (automatisk), linan och dess tal, och
// utgångsläget i lastfall 11 med H0 utan decimaler.
std::vector<InfoRow> infoRows(const linecalc::LineInput& input, const LineBasis& basis, const Linked* linked)
{
    std::vector<InfoRow> rows;
    if (linked) {
        rows.push_back({"Spann", linked->spanLabel});
        rows.push_back({"Spannlängd (m)", linked->spanM ? fmt(*linked->spanM, 2) : std::string()});
        std::string normal = linked->normalSpanLabel;
        if (linked->normalSpanCount)
            normal += (normal.empty() ? "" : " (") + std::to_string(*linked->normalSpanCount) + " spann" +
                      (normal.empty() ? "" : ")");
        rows.push_back({"Normalspann", normal});
    }
    const std::string alpha = input.conductor ? fmt(input.conductor->alphaE6PerC) : std::string();
    rows.push_back({"Lina", input.conductor ? input.conductor->name : std::string()});
    rows.push_back({"Normalspann aₙ (m)", fmt(basis.normalSpanM)});
    rows.push_back({"Uppspänning σ₀ (MPa)", input.tensionMpa ? fmt(*input.tensionMpa) : std::string()});
    rows.push_back({"Referenstemperatur T₀ (°C)", fmt(input.refTempC)});
    rows.push_back({"Linans egentyngd qₑ (N/m)", fmt(basis.weightNPerM, 2)});
    rows.push_back({"Area (mm²)", fmt(basis.areaMm2)});
    rows.push_back({"E-modul Eₚ (MPa)", fmt(basis.ePermanentMpa)});
    rows.push_back({"Längdutvidgning α (10⁻⁶/°C)", alpha});
    rows.push_back({"Utgångsläge", "Lastfall 11 i Ep: " + basis.case11Name + ", " + fmt(basis.case11TempC) +
                                       " °C, islast " + fmt(basis.case11IceNPerM, 2) + " N/m"});
    rows.push_back({"Linkraft i lastfall 11, H₀ (N)", fmt(basis.case11ForceN, 0)});
    return rows;
}

}  // namespace kalkyl::localicecalc
