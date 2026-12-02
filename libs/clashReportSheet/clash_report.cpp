#include "clashReportSheet/clash_report.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "clashCalc/clash_parts.h"
#include "tableText/table_text.h"

namespace kalkyl::clashreportsheet {

namespace cc = kalkyl::clashcalc;
namespace tt = kalkyl::tabletext;

namespace {

// Strecket som står för ett värde som saknas eller inte används.
const char* const kDash = "–";

// Radbrytningen i en tooltip.
const char kNl = char{10};

// Talet utan avrundning, kortaste form med decimalkomma ("90", "0,39"). Tomt svar blir strecket.
std::string shortest(double value) {
    if (!std::isfinite(value)) return kDash;
    return tt::formatDecimal(value, -1, ',');
}

// Ett tal som kan saknas, med decimaler, annars strecket.
std::string optNumber(const std::optional<double>& v, int decimals) {
    return v ? excelNumber(*v, decimals) : std::string(kDash);
}

// Stadiet som text.
const char* stageName(cc::Stage stage) { return stage == cc::Stage::Ei ? "Ei" : "Ep"; }

// En cell med ren text och inga sammanslagningar utöver rutan.
ReportCell makeText(int row, int col, int rows, int cols, ReportStyle style, std::string text, std::string tip) {
    ReportCell cell;
    cell.row = row;
    cell.column = col;
    cell.rows = rows;
    cell.columns = cols;
    cell.style = style;
    cell.runs.push_back(ReportRun{std::move(text), false});
    cell.toolTip = std::move(tip);
    return cell;
}

// Bygger en Report: lägger cellerna och håller radhöjderna (punkter, 15 som förval) i takt med dem.
class Builder {
public:
    explicit Builder(std::vector<float> columns) { report_.columnChars = std::move(columns); }

    // Lägger en textcell och väljer radantalet som behövs.
    void text(int row, int col, int rows, int cols, ReportStyle style, std::string text, std::string tip = {}) {
        report_.cells.push_back(makeText(row, col, rows, cols, style, std::move(text), std::move(tip)));
        grow(row + rows);
    }

    // Lägger en färdig cell.
    void add(ReportCell cell) {
        grow(cell.row + cell.rows);
        report_.cells.push_back(std::move(cell));
    }

    // Sätter en rads höjd i punkter.
    void height(int row, float points) {
        grow(row + 1);
        report_.rowPoints[static_cast<std::size_t>(row)] = points;
    }

    // Antalet rader hittills.
    int rows() const { return static_cast<int>(report_.rowPoints.size()); }

    Report take() { return std::move(report_); }

private:
    // Utökar raderna så att radnumret rows - 1 finns, med förvalet 15 punkter.
    void grow(int rowsNeeded) {
        if (static_cast<int>(report_.rowPoints.size()) < rowsNeeded)
            report_.rowPoints.resize(static_cast<std::size_t>(rowsNeeded), 15.0f);
    }

    Report report_;
};

// Stolpen har topplina 1 eller 2 i spannet.
bool hasTopLine(const cc::SpanInput& in, int which) {
    return which == 1 ? (in.top1 && in.pole1.top1 && in.pole2.top1) : (in.top2 && in.pole1.top2 && in.pole2.top2);
}

// Värdets ursprung som tooltip för linhöjden.
std::string heightSource(cc::ValueSource source) {
    switch (source) {
    case cc::ValueSource::Linked: return "Linhöjden är länkad ur fliken Linhöjder.";
    case cc::ValueSource::Manual: return "Linhöjden är spannets egen.";
    case cc::ValueSource::Default: return "Linhöjden är förvalet 25 m, eftersom fliken Linhöjder saknar värde.";
    default: return {};
    }
}

// En lina i Lindata: rubriken, namnet och de tre värdena.
struct LineGroup {
    std::string title;
    std::string name = kDash;
    std::string normalSpan = kDash;
    std::string sigmaHeight = kDash;
    std::string tip;
};

// Gruppen för en lina ur spannets info och lastfallstabell. Båda får saknas.
LineGroup makeGroup(const std::string& title, const cc::LineInfo* info, const cc::LineLoads* loads) {
    LineGroup g;
    g.title = title;
    if (loads) g.normalSpan = excelNumber(loads->normalSpanM, 1);
    if (info) {
        if (!info->name.empty()) g.name = info->name;
        std::string height = kDash;
        if (const std::optional<double> h = tt::parseDecimal(info->height.text)) height = shortest(*h);
        if (info->height.source == cc::ValueSource::Default) height += " (förval)";
        g.sigmaHeight = shortest(info->tensionMpa) + " / " + height;
        g.tip = heightSource(info->height.source);
    }
    return g;
}

// Topplina 1 och 2 är olika linor: namn, uppspänning, linhöjd eller lastfallstabell skiljer.
bool topLinesDiffer(const cc::SpanInput& in, const cc::SpanInfo* info) {
    if (!in.top1 || !in.top2) return false;
    if (in.top1->normalSpanM != in.top2->normalSpanM || in.top1->selfWeightNPerM != in.top2->selfWeightNPerM) return true;
    if (!info || !info->top1 || !info->top2) return false;
    return info->top1->name != info->top2->name || info->top1->tensionMpa != info->top2->tensionMpa ||
           info->top1->height.text != info->top2->height.text;
}

// Delledarnas lägen i faskonfigurationen i meter (x åt höger, z uppåt), som i beräkningen: duplex ±H och
// triplex den nedre i mitten och de två övre ±H och +V.
std::vector<std::array<double, 2>> bundleDots(const cc::Settings& s) {
    const double h = s.bundleHorizontalM;
    const double v = s.bundleVerticalM;
    if (s.bundle == cc::Bundle::Duplex) return {{-h, 0.0}, {h, 0.0}};
    if (s.bundle == cc::Bundle::Triplex) return {{0.0, 0.0}, {-h, v}, {h, v}};
    return {{0.0, 0.0}};
}

// Kolumnerna i indatabladet: vänster block (3), mellanrum, Koordinater (3), mellanrum och två stolpblock (3 vardera).
enum InputColumn {
    kL0 = 0, kL1, kL2, kGap1, kM0, kM1, kM2, kGap2, kP10, kP11, kP12, kGap3, kP20, kP21, kP22, kInputColumns
};

} // namespace

// Rubrikerna för FALL 1-8: toppen har 100 % i de udda fallen, topplinans stadium byter efter FALL 4 och faslinans
// vartannat par.
FallHeader fallHeader(int fall) {
    const int f = std::clamp(fall, 1, 8) - 1;
    const bool odd = (f % 2) == 0;
    FallHeader h;
    h.topStage = f < 4 ? cc::Stage::Ei : cc::Stage::Ep;
    h.topShare = odd ? 1.0 : 0.7;
    h.phaseStage = ((f / 2) % 2 == 0) ? cc::Stage::Ei : cc::Stage::Ep;
    h.phaseShare = odd ? 0.7 : 1.0;
    return h;
}

// Talet avrundat som Excel: exakt på decimaltexten (kortaste texten som läses tillbaka), halvt bort från noll.
std::string excelNumber(double value, int decimals) {
    if (!std::isfinite(value)) return kDash;
    const std::string rounded = tt::roundDecimalText(tt::formatDecimal(value, -1, '.'), std::max(decimals, 0));
    if (rounded.empty()) return kDash;
    return tt::formatDecimalText(rounded, ',');
}

// "STP 379" för en etikett som börjar med en siffra, annars etiketten som den är. Prefixet får sakna
// avslutande blanksteg.
std::string poleTag(const std::string& label, const char* prefix) {
    if (label.empty() || label[0] < '0' || label[0] > '9') return label;
    std::string p = prefix ? prefix : "";
    if (!p.empty() && p.back() != ' ') p += ' ';
    return p + label;
}

// Case 1 och Case 2 med en decimal. Är båda med blir den större delen grå, och vid lika Case 2.
CellText cellText(const cc::TableCell& cell) {
    CellText t;
    if (cell.case1) t.case1 = excelNumber(*cell.case1, 1);
    if (cell.case2) t.case2 = excelNumber(*cell.case2, 1);
    if (cell.case1 && cell.case2) {
        if (*cell.case1 > *cell.case2) t.case1Dim = true;
        else t.case2Dim = true;
    }
    return t;
}

// Cellen visar minimum när någon av delarna har samma tal med en decimal.
bool isMinimumCell(const cc::TableCell& cell, double minimumM) {
    const std::string minimum = excelNumber(minimumM, 1);
    if (cell.case1 && excelNumber(*cell.case1, 1) == minimum) return true;
    return cell.case2 && excelNumber(*cell.case2, 1) == minimum;
}

// Utseendet per stil: färgerna ur utskriften (avsnitt 2.2 i planen), fet och kursiv stil, storlek, justering och ram.
ReportLook reportLook(ReportStyle style) {
    constexpr Rgb white{255, 255, 255}, black{0, 0, 0}, light{217, 217, 217}, dark{166, 166, 166};
    ReportLook l;
    l.text = black;
    l.frame = Frame::Thin;
    const auto fill = [&](Rgb color) {
        l.filled = true;
        l.fill = color;
    };
    switch (style) {
    case ReportStyle::Title: fill(light); l.bold = true; l.size = 1.25f; break;
    case ReportStyle::TitleRight: fill(light); l.size = 0.85f; l.align = Align::Right; break;
    case ReportStyle::Subtitle: fill(light); break;
    case ReportStyle::Band: fill(dark); l.bold = true; l.size = 0.9f; break;
    case ReportStyle::BlockHeader: fill(dark); l.bold = true; l.align = Align::Center; break;
    case ReportStyle::Label: fill(light); l.size = 0.9f; break;
    case ReportStyle::SubLabel: fill(light); l.size = 0.9f; l.align = Align::Center; break;
    case ReportStyle::Value: fill(white); l.size = 0.9f; break;
    case ReportStyle::ValueBold: fill(white); l.bold = true; l.size = 0.9f; break;
    case ReportStyle::Note: fill(white); l.italic = true; l.size = 0.8f; l.align = Align::Center; break;
    case ReportStyle::Legend: fill(light); l.size = 0.85f; break;
    case ReportStyle::ResultTitle: fill(light); l.size = 0.9f; break;
    case ReportStyle::ResultRef: fill(light); l.size = 0.75f; l.align = Align::Center; break;
    case ReportStyle::LeftWind: fill(Rgb{230, 184, 183}); l.bold = true; l.align = Align::Center; break;
    case ReportStyle::RightWind: fill(Rgb{215, 228, 188}); l.bold = true; l.align = Align::Center; break;
    case ReportStyle::FallHeader: fill(light); l.size = 0.85f; l.align = Align::Center; break;
    case ReportStyle::StageLabel: fill(white); l.size = 0.85f; break;
    case ReportStyle::StageValue: fill(white); l.size = 0.85f; l.align = Align::Center; break;
    case ReportStyle::PairLabel: fill(light); l.size = 0.85f; break;
    case ReportStyle::CellPeach: fill(Rgb{252, 213, 180}); l.size = 0.85f; l.align = Align::Center; break;
    case ReportStyle::CellWhite: fill(white); l.size = 0.85f; l.align = Align::Center; break;
    case ReportStyle::CellGrey: fill(light); l.size = 0.85f; l.align = Align::Center; break;
    case ReportStyle::CellMinimum: fill(Rgb{226, 107, 10}); l.size = 0.85f; l.align = Align::Center; break;
    case ReportStyle::Spacer: l.frame = Frame::None; break;
    case ReportStyle::SummaryLabel: fill(light); l.size = 1.1f; l.align = Align::Center; break;
    case ReportStyle::SummaryValue: fill(light); l.size = 1.1f; l.align = Align::Center; break;
    case ReportStyle::SummaryText: fill(light); l.bold = true; l.size = 0.75f; l.align = Align::Left; break;
    case ReportStyle::SummaryCase: fill(light); l.bold = true; l.italic = true; l.size = 0.75f; l.align = Align::Center; break;
    case ReportStyle::SpanLine: fill(white); l.size = 0.7f; break;
    case ReportStyle::Ok: fill(Rgb{146, 208, 80}); l.bold = true; l.size = 1.2f; l.align = Align::Center; break;
    case ReportStyle::NotOk: fill(Rgb{255, 0, 0}); l.text = white; l.bold = true; l.size = 1.2f; l.align = Align::Center; break;
    case ReportStyle::Empty: l.frame = Frame::None; break;
    }
    return l;
}

// Indatabladet R1-R8: titeln, rubrikraden, Lindata, Faskonfiguration och Övrigt till vänster, Koordinater i mitten
// och de två stolparnas block med Geometri till höger. Utan indata bara titeln och rubrikraden.
Report buildInputReport(const cc::PlannedSpan& span, const cc::SpanResult& result, const std::string& projectName) {
    Builder b({24, 19, 10, 1.5f, 26, 5, 13, 1.5f, 29, 6, 11, 1.5f, 29, 6, 11});
    b.height(0, 28);
    b.height(1, 6);
    b.height(2, 18);
    b.height(3, 6);
    b.text(0, kL0, 1, kP12 - kL0 + 1, ReportStyle::Title, "REDOVISNING SAMMANSLAGNING");
    b.text(0, kGap3, 1, kInputColumns - kGap3, ReportStyle::TitleRight, "SS-EN 50341-2-18");

    const std::string names = span.input ? span.input->pole1.label + "–" + span.input->pole2.label : span.label;
    const bool named = !tt::trimmed(projectName).empty();
    b.text(2, kL0, 1, kInputColumns, ReportStyle::Subtitle, (named ? projectName : std::string("Spann")) + " " + names,
           named ? std::string() : "Fyll i Projektnamn i Dokumentation så visas det här.");
    if (!span.input) return b.take();
    const cc::SpanInput& in = *span.input;
    const cc::SpanInfo* info = span.info ? &*span.info : nullptr;
    constexpr int kFirst = 4;

    // Vänster block: Lindata.
    int r = kFirst;
    b.text(r++, kL0, 1, 3, ReportStyle::BlockHeader, "Lindata");
    const bool top1 = hasTopLine(in, 1), top2 = hasTopLine(in, 2);
    std::vector<LineGroup> groups;
    const cc::LineInfo* topInfo1 = info && info->top1 ? &*info->top1 : nullptr;
    const cc::LineInfo* topInfo2 = info && info->top2 ? &*info->top2 : nullptr;
    const cc::LineLoads* topLoads1 = in.top1 ? &*in.top1 : nullptr;
    const cc::LineLoads* topLoads2 = in.top2 ? &*in.top2 : nullptr;
    const LineGroup phase = makeGroup("LINA 2 (FASLINA):", info ? &info->phase : nullptr, &in.phase);
    if (top1 && top2 && topLinesDiffer(in, info)) {
        groups.push_back(makeGroup("LINA 1 (TOPPLINA VÄNSTER, TOPP1):", topInfo1, topLoads1));
        groups.push_back(phase);
        groups.push_back(makeGroup("LINA 3 (TOPPLINA HÖGER, TOPP2):", topInfo2, topLoads2));
    } else if (top1 || top2) {
        groups.push_back(top1 ? makeGroup("LINA 1 (TOPPLINA):", topInfo1, topLoads1)
                              : makeGroup("LINA 1 (TOPPLINA):", topInfo2, topLoads2));
        groups.push_back(phase);
    } else {
        LineGroup none;
        none.title = "LINA 1 (TOPPLINA):";
        none.name = "Ingen topplina";
        groups.push_back(none);
        groups.push_back(phase);
    }
    for (const LineGroup& g : groups) {
        b.text(r++, kL0, 1, 3, ReportStyle::Band, g.title);
        b.text(r++, kL0, 1, 3, ReportStyle::Value, g.name);
        b.text(r, kL0, 1, 2, ReportStyle::Label, "Normalspann, aₙ (m)");
        b.text(r++, kL2, 1, 1, ReportStyle::Value, g.normalSpan);
        b.text(r, kL0, 1, 2, ReportStyle::Label, "Uppspänning, σ₀ (MPa) / Linhöjd (m)");
        b.text(r++, kL2, 1, 1, ReportStyle::Value, g.sigmaHeight, g.tip);
    }
    std::string noteText, noteTip;
    for (const std::string& n : span.shortNotes) noteText += (noteText.empty() ? "" : " ") + n;
    for (const std::string& n : span.notes) noteTip += (noteTip.empty() ? "" : std::string(1, kNl)) + n;
    if (noteText.empty()) noteText = "Linhöjden är spannets i fliken Linhöjder.";
    b.text(r, kL0, 2, 3, ReportStyle::Note, noteText, noteTip);
    r += 3;

    // Faskonfigurationen med figuren av delledarna.
    const cc::Settings& s = in.settings;
    b.text(r++, kL0, 1, 3, ReportStyle::BlockHeader, "Faskonfiguration");
    const int count = s.bundle == cc::Bundle::Triplex ? 3 : (s.bundle == cc::Bundle::Duplex ? 2 : 1);
    b.text(r, kL0, 1, 2, ReportStyle::Label, "Antal linor per fas");
    b.text(r++, kL2, 1, 1, ReportStyle::Value, std::to_string(count));
    b.text(r, kL0, 1, 2, ReportStyle::Label, "Horisontellt avstånd, kedjecentrum till linhållare (m)");
    b.text(r++, kL2, 1, 1, ReportStyle::Value,
           s.bundle == cc::Bundle::Simplex ? std::string(kDash) : excelNumber(s.bundleHorizontalM, 2));
    b.text(r, kL0, 1, 2, ReportStyle::Label, "Vertikalt avstånd, nedre lina till övre lina (m)");
    b.text(r++, kL2, 1, 1, ReportStyle::Value,
           s.bundle == cc::Bundle::Triplex ? excelNumber(s.bundleVerticalM, 2) : std::string(kDash));
    ReportCell figure = makeText(r, kL0, 4, 3, ReportStyle::Value, "", "Delledarna i en fas, i skala.");
    figure.kind = ReportKind::Bundle;
    figure.dots = bundleDots(s);
    b.add(std::move(figure));
    r += 5;

    // Övrigt. Blocken till höger och i mitten får sina rader av samma Builder, så ingen slutrad behövs.
    b.text(r++, kL0, 1, 3, ReportStyle::BlockHeader, "Övrigt");
    const auto other = [&](const char* label, std::string value, std::string tip = {}) {
        b.text(r, kL0, 1, 2, ReportStyle::Label, label);
        b.text(r++, kL2, 1, 1, ReportStyle::Value, std::move(value), std::move(tip));
    };
    other("Spannlängd (m)", excelNumber(result.spanLengthM, 2), "Vågrätt mellan FAS2:s kedjeinfästningar.");
    other("Höjdskillnad, Z FAS2 (m)", excelNumber(result.heightDifferenceM, 3), "Z FAS2 vid stolpe 2 minus stolpe 1.");
    other("Spänning Uₖ (kV)", shortest(s.voltageKv));
    other("Krav minsta avstånd fas-fas (m)", excelNumber(result.requiredPhasePhaseM, 2));
    other("Krav minsta avstånd fas-topp (m)", excelNumber(result.requiredPhaseTopM, 2));
    other("Beräkningsläge", s.mode == cc::CalcMode::Excel ? "Excel" : "Ny");

    // Mitten: Koordinater, en grupp per stolpe och förklaringsrutan.
    int m = kFirst;
    b.text(m++, kM0, 1, 3, ReportStyle::BlockHeader, "Koordinater");
    const std::array<const cc::PoleInput*, 2> poles = {&in.pole1, &in.pole2};
    for (const cc::PoleInput* p : poles) {
        b.text(m++, kM0, 1, 3, ReportStyle::BlockHeader, "Stolpe " + p->label);
        b.text(m, kM0, 2, 1, ReportStyle::Label, "Stakningslinje", "Stakningslinjen är alltid kedjeinfästning FAS2 i Kalkyl (PM A10).");
        b.text(m, kM1, 1, 1, ReportStyle::SubLabel, "X");
        b.text(m++, kM2, 1, 1, ReportStyle::Value, excelNumber(p->northM, 3));
        b.text(m, kM1, 1, 1, ReportStyle::SubLabel, "Y");
        b.text(m++, kM2, 1, 1, ReportStyle::Value, excelNumber(p->eastM, 3));
        b.text(m, kM0, 3, 1, ReportStyle::Label, "Kedjeinfästning, FAS2");
        b.text(m, kM1, 1, 1, ReportStyle::SubLabel, "X");
        b.text(m++, kM2, 1, 1, ReportStyle::Value, excelNumber(p->northM, 3));
        b.text(m, kM1, 1, 1, ReportStyle::SubLabel, "Y");
        b.text(m++, kM2, 1, 1, ReportStyle::Value, excelNumber(p->eastM, 3));
        b.text(m, kM1, 1, 1, ReportStyle::SubLabel, "Z");
        b.text(m++, kM2, 1, 1, ReportStyle::Value, excelNumber(p->zFas2M, 3));
        b.text(m, kM0, 1, 2, ReportStyle::Label, "Bäring (bisektris) (gon)");
        b.text(m++, kM2, 1, 1, ReportStyle::Value, excelNumber(p->bisectorGon, 3));
        b.text(m, kM0, 1, 2, ReportStyle::Label, "Brytningsvinkel, stakningslinje (gon)");
        // Vid Spänn har indatat 0, och då visas stolpens egen brytvinkel.
        std::string angle = excelNumber(p->breakAngleGon, 3);
        if (p->chain == cc::Chain::Tension) {
            const std::optional<double> own =
                info ? info->poles[p == &in.pole1 ? 0 : 1].breakAngleGon : std::optional<double>{};
            angle = own ? excelNumber(*own, 3) : std::string(kDash);
        }
        b.text(m++, kM2, 1, 1, ReportStyle::Value, std::move(angle));
    }
    m++;
    b.text(m++, kM0, 1, 3, ReportStyle::Legend, "X = Nord-Syd");
    b.text(m++, kM0, 1, 3, ReportStyle::Legend, "Y = Väst-Öst");
    b.text(m++, kM0, 1, 3, ReportStyle::Legend, "Bäring = Stolpens bisektris mot höger");

    // Höger: ett block per stolpe med kedja, ah, av och geometri.
    const bool anyTop = top1 || top2;
    for (int k = 0; k < 2; ++k) {
        const cc::PoleInput& p = *poles[static_cast<std::size_t>(k)];
        const int c0 = k == 0 ? kP10 : kP20;
        const bool tension = p.chain == cc::Chain::Tension;
        int q = kFirst;
        const auto field = [&](const char* label, std::string value, std::string tip = {}) {
            b.text(q, c0, 1, 2, ReportStyle::Label, label, std::move(tip));
            b.text(q++, c0 + 2, 1, 1, ReportStyle::Value, std::move(value));
        };
        // Ett fält per fas: etiketten över tre rader, FAS1-3 och ett värde var.
        const auto perPhase = [&](const char* label, const std::array<double, 3>& values, int decimals) {
            b.text(q, c0, 3, 1, ReportStyle::Label, label);
            for (int i = 0; i < 3; ++i) {
                b.text(q, c0 + 1, 1, 1, ReportStyle::SubLabel, "FAS" + std::to_string(i + 1) + ":");
                b.text(q++, c0 + 2, 1, 1, ReportStyle::Value,
                       tension ? std::string(kDash) : excelNumber(values[static_cast<std::size_t>(i)], decimals));
            }
        };
        b.text(q++, c0, 1, 3, ReportStyle::BlockHeader, "Stolpe " + p.label);
        const std::string type = info && !info->poles[static_cast<std::size_t>(k)].poleType.empty()
                                     ? info->poles[static_cast<std::size_t>(k)].poleType
                                     : std::string(kDash);
        field("Stolptyp", type);
        perPhase("Isolatorkedjans längd (m)", p.chainLengthM, 2);
        perPhase("Isolatorkedjans vikt (kg)", p.chainWeightKg, 2);
        field("Kedjetyp (häng/spänn)", tension ? "Spänn" : "Häng");
        perPhase("ah (m)", {p.ahM, p.ahM, p.ahM}, 2);
        perPhase("av maxtemp (m)", p.avM, 2);
        perPhase("Brytningsvinkel (gon)", {p.breakAngleGon, p.breakAngleGon, p.breakAngleGon}, 3);
        field("Tillsatsvikt (kg)", tension ? std::string(kDash) : shortest(p.extraWeightKg));
        const bool holder = anyTop && !tension;
        field("Topplinehållare, längd (m)", holder ? excelNumber(p.topHolderLengthM, 2) : std::string(kDash),
              "Gäller bara hängstolpar.");
        field("Topplinehållare, vikt (kg)", holder ? excelNumber(p.topHolderWeightKg, 2) : std::string(kDash),
              "Gäller bara hängstolpar.");
        field("Topplinans av (m)", holder ? excelNumber(p.topAvM, 2) : std::string(kDash));
        field("Hängkedjan har samma utslag som linan", tension ? std::string(kDash) : (p.sameSwingAsConductor ? "Ja" : "Nej"));
        q++;
        b.text(q++, c0, 1, 3, ReportStyle::BlockHeader, "Geometri (m)");
        const auto geo = [&](const char* label, const std::optional<double>& v) { field(label, optNumber(v, 3)); };
        const auto opt = [](const std::optional<cc::Offset>& o, bool z) {
            return o ? std::optional<double>(z ? o->zM : o->xM) : std::nullopt;
        };
        geo("FAS1 kedjeinfästning, X", p.phase1.xM);
        geo("FAS1 kedjeinfästning, Z", p.phase1.zM);
        geo("FAS3 kedjeinfästning, X", p.phase3.xM);
        geo("FAS3 kedjeinfästning, Z", p.phase3.zM);
        geo("TOPP1 infästning, X", opt(p.top1, false));
        geo("TOPP1 infästning, Z", opt(p.top1, true));
        geo("TOPP2 infästning, X", opt(p.top2, false));
        geo("TOPP2 infästning, Z", opt(p.top2, true));
    }
    return b.take();
}

namespace {

// Kolumnerna i resultatbladet: etikett och åtta FALL för vänster vind, ett mellanrum och samma för höger vind.
constexpr int kLeftLabel = 0;
constexpr int kLeftFall = 1;
constexpr int kResultGap = 9;
constexpr int kRightLabel = 10;
constexpr int kRightFall = 11;
constexpr int kResultColumns = 19;

// Parens namn som "FAS1 ↔ TOPP1".
std::string pairName(cc::Wire a, cc::Wire b) { return cc::wireName(a) + " ↔ " + cc::wireName(b); }

// Raden i resultattabellen för ett par, eller nullptr när paret inte finns (topplinan saknas).
const cc::PairRow* findRow(const cc::SpanResult& result, cc::Wire a, cc::Wire b) {
    for (const cc::PairRow& row : result.rows)
        if (row.a == a && row.b == b) return &row;
    return nullptr;
}

// Beskriver en lina i tooltipen: namn, delledare (när fler än en), lastfall och stadium.
std::string describeWire(const cc::SpanInput& in, cc::Wire wire, int sub, const std::string& caseText, cc::Stage stage) {
    std::string s = cc::wireName(wire) + " (";
    if (cc::subCount(in, wire) > 1) s += "delledare " + std::to_string(sub + 1) + ", ";
    return s + "lastfall " + caseText + ", " + stageName(stage) + ")";
}

// Sammanfattningsraden R11 eller R12, två rader hög: etikett, minsta avståndet, lastfallen, Case, spannlinjen, jämförelsen
// mot kravet och domen. closest tom (topplinan saknas) ger streck och ingen dom.
void addSummary(Builder& b, int row, const cc::SpanInput& in, const cc::SpanResult& result, bool phaseTop) {
    const cc::Closest* c = phaseTop ? (result.phaseTop ? &*result.phaseTop : nullptr) : &result.phasePhase;
    b.text(row, kLeftLabel, 2, 1, ReportStyle::SummaryLabel, phaseTop ? "FAS ↔ TOPP" : "FAS ↔ FAS");
    if (!c) {
        b.text(row, 1, 2, 2, ReportStyle::SummaryValue, kDash);
        b.text(row, 3, 2, 4, ReportStyle::SummaryText, "");
        b.text(row, 7, 2, 1, ReportStyle::SummaryCase, "");
        b.text(row, 8, 2, 7, ReportStyle::SpanLine, "");
        b.text(row, 15, 2, 2, ReportStyle::SummaryValue, kDash);
        b.text(row, 17, 2, 2, ReportStyle::Empty, "");
        return;
    }
    const double required = phaseTop ? result.requiredPhaseTopM : result.requiredPhasePhaseM;
    const bool ok = phaseTop ? result.phaseTopOk.value_or(false) : result.phasePhaseOk;
    const double fraction = cc::spanFraction(in, *c);

    // Tooltipen: tre decimaler, linorna, delledarna, lastfallen, stadierna, vinden och avståndet från stolpe 1.
    std::string tip = std::string(phaseTop ? "Minsta avstånd fas–topp: " : "Minsta avstånd fas–fas: ") +
                      excelNumber(c->distanceM, 3) + " m" + kNl +
                      describeWire(in, c->a, c->subA, c->caseA, c->stageA) + kNl + "mot " +
                      describeWire(in, c->b, c->subB, c->caseB, c->stageB) + kNl +
                      (c->wind == cc::Wind::Left ? "Vänster vind" : "Höger vind") + ", Case " + std::to_string(c->caseNo) + kNl +
                      "Ligger " + excelNumber(fraction * result.spanLengthM, 1) + " m från " + in.pole1.label + " (" +
                      excelNumber(fraction * 100.0, 0) + " % av spannet).";
    b.text(row, 1, 2, 2, ReportStyle::SummaryValue, excelNumber(c->distanceM, 1) + " m", tip);

    // Lastfallen: fas–topp med topplinans först, fas–fas med parets första lina överst.
    std::string first, second;
    if (phaseTop) {
        const bool aTop = c->a == cc::Wire::Top1 || c->a == cc::Wire::Top2;
        first = "Lastfall topp: " + (aTop ? c->caseA : c->caseB);
        second = "Lastfall fas: " + (aTop ? c->caseB : c->caseA);
    } else {
        first = "Lastfall fas: " + c->caseA;
        second = "Lastfall fas: " + c->caseB;
    }
    b.text(row, 3, 1, 4, ReportStyle::SummaryText, first);
    b.text(row + 1, 3, 1, 4, ReportStyle::SummaryText, second);
    b.text(row, 7, 2, 1, ReportStyle::SummaryCase, "(Case " + std::to_string(c->caseNo) + ")");

    // Spannlinjen: strecket ritas inom ändarna, och tooltipen har det verkliga läget.
    ReportCell line = makeText(row, 8, 2, 7, ReportStyle::SpanLine, "",
                               "Strecket ligger " + excelNumber(fraction * 100.0, 1) + " % av spannet från " + in.pole1.label + ".");
    line.kind = ReportKind::SpanLine;
    line.fraction = fraction;
    line.leftLabel = poleTag(in.pole1.label, "STP ");
    line.rightLabel = poleTag(in.pole2.label, "STP ");
    b.add(std::move(line));
    b.text(row, 15, 2, 2, ReportStyle::SummaryValue,
           excelNumber(c->distanceM, 1) + " m " + (ok ? ">" : "<") + " " + excelNumber(required, 2) + " m");
    b.text(row, 17, 2, 2, ok ? ReportStyle::Ok : ReportStyle::NotOk, ok ? "OK" : "EJ OK");
}

} // namespace

// Resultatbladet R9-R12: de två resultattabellerna sida vid sida, sammanfattningsraderna för fas–topp och fas–fas och
// rubrikraden Stolpgeometri. Raderna växlar ljusorange och vitt, FALL 3-6 är grå för fas–fas och topp–topp och
// minimum är mörkorange.
Report buildResultReport(const cc::PlannedSpan& span, const cc::SpanResult& result) {
    Builder b({17, 8.5f, 8.5f, 8.5f, 8.5f, 8.5f, 8.5f, 8.5f, 8.5f, 1.5f, 17, 8.5f, 8.5f, 8.5f, 8.5f, 8.5f, 8.5f, 8.5f, 8.5f});

    // Rubrikraderna för en tabell: titel, referens och vindriktning, FALL 1-8 och stadierna för lina 1 och 2.
    for (int side = 0; side < 2; ++side) {
        const int c0 = side == 0 ? kLeftLabel : kRightLabel;
        b.text(0, c0, 1, 3, ReportStyle::ResultTitle, "RESULTAT SAMMANSLAGNING");
        b.text(0, c0 + 3, 1, 3, ReportStyle::ResultRef, "(5.4.3/SE.3)");
        b.text(0, c0 + 6, 1, 3, side == 0 ? ReportStyle::LeftWind : ReportStyle::RightWind,
               side == 0 ? "VÄNSTER VIND →" : "HÖGER VIND ←");
        b.text(1, c0, 1, 1, ReportStyle::FallHeader, "Kombinationer");
        b.text(2, c0, 1, 1, ReportStyle::StageLabel, "Lina 1 (topp)");
        b.text(3, c0, 1, 1, ReportStyle::StageLabel, "Lina 2 (fas)");
        for (int f = 1; f <= 8; ++f) {
            const FallHeader h = fallHeader(f);
            b.text(1, c0 + f, 1, 1, ReportStyle::FallHeader, "FALL " + std::to_string(f));
            b.text(2, c0 + f, 1, 1, ReportStyle::StageValue, std::string(stageName(h.topStage)) + " " + excelNumber(h.topShare, 1));
            b.text(3, c0 + f, 1, 1, ReportStyle::StageValue, std::string(stageName(h.phaseStage)) + " " + excelNumber(h.phaseShare, 1));
        }
    }

    // Parraderna i utskriftens ordning: sex fas–topp, tom rad, tre fas–fas, tom rad och topp–topp.
    struct Slot {
        std::optional<std::pair<cc::Wire, cc::Wire>> pair;
        bool grey = false;
    };
    using W = cc::Wire;
    const std::vector<Slot> slots = {
        {std::pair{W::Phase1, W::Top1}, false}, {std::pair{W::Phase1, W::Top2}, false},
        {std::pair{W::Phase2, W::Top1}, false}, {std::pair{W::Phase2, W::Top2}, false},
        {std::pair{W::Phase3, W::Top1}, false}, {std::pair{W::Phase3, W::Top2}, false},
        {std::nullopt, false},
        {std::pair{W::Phase1, W::Phase2}, true}, {std::pair{W::Phase1, W::Phase3}, true},
        {std::pair{W::Phase2, W::Phase3}, true}, {std::nullopt, true},
        {std::pair{W::Top1, W::Top2}, true}};
    constexpr int kFirstPair = 5;
    // Rad 4 är den tomma raden före första paret (vit), därefter växlar raderna med ljusorange först.
    for (int side = 0; side < 2; ++side) {
        const int c0 = side == 0 ? kLeftLabel : kRightLabel;
        b.text(4, c0, 1, 9, ReportStyle::CellWhite, "");
    }
    for (std::size_t i = 0; i < slots.size(); ++i) {
        const int row = kFirstPair + static_cast<int>(i);
        const bool peach = (i % 2) == 0;
        const Slot& slot = slots[i];
        const cc::PairRow* data = slot.pair ? findRow(result, slot.pair->first, slot.pair->second) : nullptr;
        const auto isTop = [](W w) { return w == W::Top1 || w == W::Top2; };
        const bool phaseTop = slot.pair && isTop(slot.pair->second) && !isTop(slot.pair->first);
        const bool topTop = slot.pair && isTop(slot.pair->first);
        for (int side = 0; side < 2; ++side) {
            const int c0 = side == 0 ? kLeftLabel : kRightLabel;
            b.text(row, c0, 1, 1, ReportStyle::PairLabel, slot.pair ? pairName(slot.pair->first, slot.pair->second) : "");
            for (int f = 0; f < 8; ++f) {
                const bool greyCell = slot.grey && f >= 2 && f <= 5;
                ReportStyle style = peach ? ReportStyle::CellPeach : ReportStyle::CellWhite;
                if (greyCell) style = ReportStyle::CellGrey;
                std::string tip;
                ReportCell cell = makeText(row, c0 + 1 + f, 1, 1, style, "", "");
                cell.runs.clear();
                if (slot.pair && !greyCell) {
                    if (!data) {
                        cell.runs.push_back(ReportRun{kDash, false});
                    } else {
                        const cc::TableCell& tc = data->cells[static_cast<std::size_t>(side)][static_cast<std::size_t>(f)];
                        const CellText t = cellText(tc);
                        if (!tc.case1 && !tc.case2) {
                            cell.runs.push_back(ReportRun{kDash, false});
                        } else if (tc.case1 && tc.case2) {
                            cell.runs.push_back(ReportRun{t.case1, t.case1Dim});
                            cell.runs.push_back(ReportRun{" | ", false});
                            cell.runs.push_back(ReportRun{t.case2, t.case2Dim});
                            tip = "Case 1: " + excelNumber(*tc.case1, 3) + " m" + kNl + "Case 2: " + excelNumber(*tc.case2, 3) + " m";
                        } else {
                            cell.runs.push_back(ReportRun{tc.case1 ? t.case1 : t.case2, false});
                            tip = std::string(tc.case1 ? "Case 1: " : "Case 2: ") + excelNumber(tc.case1 ? *tc.case1 : *tc.case2, 3) + " m";
                        }
                        const cc::Closest* min = phaseTop ? (result.phaseTop ? &*result.phaseTop : nullptr)
                                                          : (topTop ? nullptr : &result.phasePhase);
                        if (min && isMinimumCell(tc, min->distanceM)) cell.style = ReportStyle::CellMinimum;
                    }
                }
                cell.toolTip = tip;
                b.add(std::move(cell));
            }
        }
    }

    // Sammanfattningarna och rubrikraden Stolpgeometri.
    const int summary1 = kFirstPair + static_cast<int>(slots.size()) + 1;
    b.height(summary1 - 1, 8);
    if (span.input) {
        addSummary(b, summary1, *span.input, result, true);
        b.height(summary1 + 2, 8);
        addSummary(b, summary1 + 3, *span.input, result, false);
    }
    const int geo = summary1 + 6;
    b.height(geo - 1, 8);
    b.text(geo, 0, 1, kResultColumns, ReportStyle::BlockHeader, "Stolpgeometri");
    return b.take();
}

// Index i cells för cellen som täcker rutan, eller -1. Sista cellen som täcker rutan vinner.
int cellAt(const Report& report, int row, int column) {
    for (int i = static_cast<int>(report.cells.size()) - 1; i >= 0; --i) {
        const ReportCell& c = report.cells[static_cast<std::size_t>(i)];
        if (row >= c.row && row < c.row + c.rows && column >= c.column && column < c.column + c.columns) return i;
    }
    return -1;
}

} // namespace kalkyl::clashreportsheet
