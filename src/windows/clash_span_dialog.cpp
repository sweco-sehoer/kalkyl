#include "clash_span_dialog.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "clashCalc/clash_calc.h"
#include "clashCalc/clash_input.h"
#include "tableText/table_text.h"

namespace {

using kalkyl::clashcalc::CalcMode;
using kalkyl::clashcalc::Chain;
using kalkyl::clashcalc::Closest;
using kalkyl::clashcalc::LineLoads;
using kalkyl::clashcalc::PoleInput;
using kalkyl::clashcalc::Stage;
using kalkyl::clashcalc::Wire;

const gfx::Color kOkText{60, 170, 90, 255};
const gfx::Color kNotOkText{220, 60, 60, 255};

// Tal med decimalkomma och det antal decimaler som visas.
std::string num(double value, int decimals)
{
    return kalkyl::tabletext::formatDecimal(value, decimals);
}

// Tal i kortaste form som läses tillbaka exakt, med decimalkomma (för indata som användaren skrivit).
std::string shortNum(double value)
{
    return kalkyl::tabletext::formatDecimal(value);
}

// Stadiets namn i tabellerna.
const char* stageName(Stage stage)
{
    return stage == Stage::Ei ? "Ei" : "Ep";
}

// Spänningsnivån som den visas: 72,5 och heltal utan decimaler.
std::string voltageText(double kv)
{
    return shortNum(kv) + " kV";
}

// En lina på en rad: aₙ, mallen vid stakningstemperaturen, egentyngden och vindtrycket. Linhöjden
// följer av vindtrycket (konstanterna är fasta), och under referenshöjden gäller förvalet.
std::string lineText(const std::string& name, const LineLoads& line)
{
    std::string text = name + ": aₙ " + num(line.normalSpanM, 1) + " m, mall " + num(line.stakingMall, 2)
        + ", egentyngd " + num(line.selfWeightNPerM, 3) + " N/m, vindtryck " + num(line.windPressureNPerM2, 1)
        + " N/m²";
    constexpr double kBasePressure = 500.0 * 0.5;      // 500 N/m² gånger Gq, Gc och Cc
    constexpr double kGradientPressure = 6.0 * 0.5;    // 6 N/m³ gånger Gq, Gc och Cc
    constexpr double kReferenceHeightM = 25.0;
    if (line.windPressureNPerM2 > kBasePressure + 1e-9) {
        double height = kReferenceHeightM + (line.windPressureNPerM2 - kBasePressure) / kGradientPressure;
        text += ", linhöjd " + num(height, 1) + " m";
    } else {
        text += ", linhöjd högst 25,0 m";
    }
    return text;
}

// Samma lina på båda topplinorna (Topplina höger är Samma): jämför lasterna.
bool sameLine(const LineLoads& a, const LineLoads& b)
{
    return a.selfWeightNPerM == b.selfWeightNPerM && a.normalSpanM == b.normalSpanM && a.stakingMall == b.stakingMall
        && a.windPressureNPerM2 == b.windPressureNPerM2;
}

// En stolpe på en rad: kedjan, ah, av per fas, brytvinkeln och tillsatsvikten. Vid spänn används
// inget av dem.
std::string poleText(const PoleInput& pole)
{
    if (pole.chain == Chain::Tension)
        return pole.label + ": spänn (linan fäster i kedjeinfästningen)";
    std::string text = pole.label + ": häng, ah " + num(pole.ahM, 2) + " m, av " + num(pole.avM[0], 2) + " / "
        + num(pole.avM[1], 2) + " / " + num(pole.avM[2], 2) + " m, brytvinkel " + num(pole.breakAngleGon, 2) + " gon";
    bool same = pole.chainLengthM[0] == pole.chainLengthM[1] && pole.chainLengthM[1] == pole.chainLengthM[2]
        && pole.chainWeightKg[0] == pole.chainWeightKg[1] && pole.chainWeightKg[1] == pole.chainWeightKg[2];
    if (same) {
        text += ", kedja " + shortNum(pole.chainLengthM[0]) + " m och " + shortNum(pole.chainWeightKg[0]) + " kg";
    } else {
        for (std::size_t i = 0; i < 3; ++i) {
            text += std::string(i == 0 ? ", kedja " : "; ") + "FAS" + std::to_string(i + 1) + " "
                + shortNum(pole.chainLengthM[i]) + " m och " + shortNum(pole.chainWeightKg[i]) + " kg";
        }
    }
    if (pole.extraWeightKg != 0)
        text += ", tillsatsvikt " + shortNum(pole.extraWeightKg) + " kg";
    return text;
}

// En cell i resultattabellen: Case 1 med en decimal, Case 2 efter " | " när den räknades, och
// ett streck för det som inte räknas.
std::string cellText(const kalkyl::clashcalc::TableCell& cell)
{
    std::string text = cell.case1 ? num(*cell.case1, 1) : std::string("–");
    if (cell.case2)
        text += " | " + num(*cell.case2, 1);
    return text;
}

// Parets namn, till exempel "FAS1–TOPP1" (tankstreck mellan linorna).
std::string pairName(Wire a, Wire b)
{
    return kalkyl::clashcalc::wireName(a) + "–" + kalkyl::clashcalc::wireName(b);
}

// Raderna för en vindriktning: paret och de åtta fallen.
std::vector<std::vector<std::string>> windRows(const kalkyl::clashcalc::SpanResult& result, std::size_t wind)
{
    std::vector<std::vector<std::string>> rows;
    for (const auto& row : result.rows) {
        std::vector<std::string> cells{pairName(row.a, row.b)};
        for (const auto& cell : row.cells[wind])
            cells.push_back(cellText(cell));
        rows.push_back(std::move(cells));
    }
    return rows;
}

// Linan i ett minsta avstånd som lastfall, namn och stadium: "104-E6B4 (TOPP1, Ei)".
std::string closestLine(const std::string& caseName, Wire wire, Stage stage)
{
    return caseName + " (" + kalkyl::clashcalc::wireName(wire) + ", " + stageName(stage) + ")";
}

// Sammanfattningsraden för fas-topp eller fas-fas: minsta avståndet, lastfallen, fallet och kravet.
// För fas-topp är a fasen och b toppen, eller tvärtom; raden skriver topp och fas rätt åt.
std::string summaryText(const std::string& title, const Closest& closest, double required, bool ok, bool phaseTop)
{
    std::string text = title + ": minsta avstånd " + num(closest.distanceM, 3) + " m. ";
    if (phaseTop) {
        bool aIsTop = closest.a == Wire::Top1 || closest.a == Wire::Top2;
        std::string top = aIsTop ? closestLine(closest.caseA, closest.a, closest.stageA)
                                 : closestLine(closest.caseB, closest.b, closest.stageB);
        std::string phase = aIsTop ? closestLine(closest.caseB, closest.b, closest.stageB)
                                   : closestLine(closest.caseA, closest.a, closest.stageA);
        text += "Lastfall topp: " + top + ", lastfall fas: " + phase;
    } else {
        text += "Lastfall " + kalkyl::clashcalc::wireName(closest.a) + ": "
            + closestLine(closest.caseA, closest.a, closest.stageA) + ", lastfall "
            + kalkyl::clashcalc::wireName(closest.b) + ": " + closestLine(closest.caseB, closest.b, closest.stageB);
    }
    text += " (Case " + std::to_string(closest.caseNo) + "). Krav " + num(required, 2) + " m: "
        + (ok ? "OK" : "EJ OK");
    return text;
}

} // namespace

// Bygger fönstrets texter och tabellrader ur spannet och dess beräkning. Det som visas kopieras
// hit, så att anroparen inte behöver låta spannet leva kvar. Utan resultat visas orsakerna.
void ClashSpanDialog::setSpan(const kalkyl::clashcalc::PlannedSpan& span, const kalkyl::clashcalc::SpanCalculation& calc)
{
    title_ = "Spann " + span.label;
    mode_.clear();
    input_.clear();
    info_.clear();
    phaseTop_ = {};
    phasePhase_ = {};
    leftRows_.clear();
    rightRows_.clear();

    if (!calc.result || !span.input) {
        input_ = "Spannet har inget resultat.";
        for (const auto& issue : calc.issues)
            input_ += std::string(1, char{10}) + issue.message;
        for (const auto& reason : span.reasons)
            input_ += std::string(1, char{10}) + reason;
        return;
    }

    const auto& in = *span.input;
    const auto& result = *calc.result;
    const bool excel = in.settings.mode == CalcMode::Excel;
    const std::string nl(1, char{10});

    mode_ = excel ? "Läge Excel: räknar som arket." : "Läge Ny: rättar felen i Excel-arket.";

    // Indatat i korthet, en rad per sak.
    input_ = "Spannlängd " + num(result.spanLengthM, 2) + " m, höjdskillnad " + num(result.heightDifferenceM, 3)
        + " m (Z FAS2 i " + in.pole2.label + " minus " + in.pole1.label + ").";
    input_ += nl + "Bäring vid " + in.pole1.label + " " + num(result.bisectorGon[0], 2) + " gon, vid "
        + in.pole2.label + " " + num(result.bisectorGon[1], 2) + " gon.";
    input_ += nl + lineText("Faslina", in.phase);
    if (in.top1)
        input_ += nl + lineText("Topplina vänster (TOPP1)", *in.top1);
    if (in.top2) {
        if (in.top1 && sameLine(*in.top1, *in.top2))
            input_ += nl + "Topplina höger (TOPP2): som vänster.";
        else
            input_ += nl + lineText("Topplina höger (TOPP2)", *in.top2);
    }
    input_ += nl + poleText(in.pole1);
    input_ += nl + poleText(in.pole2);
    input_ += nl + "Krav enligt " + voltageText(in.settings.voltageKv) + ": fas–fas " + num(result.requiredPhasePhaseM, 2)
        + " m, fas–topp " + num(result.requiredPhaseTopM, 2) + " m.";
    input_ += nl + "Konstanter: vindtryck 500 N/m² vid referenshöjden 25 m och 6 N/m³ över den, istjocklek 18 mm,"
        " isdensitet 917,4 kg/m³, g " + num(in.settings.gravity, 2) + " m/s², Gq 1, Gc 0,5, Cc 1, minsta islast 20 N/m,"
        " transponeringslastfall 101-G, π " + (excel ? num(in.settings.pi, 4) : std::string("exakt")) + ".";
    if (!excel) {
        input_ += nl + "Kedjans vindbredd " + num(kalkyl::clashcalc::kChainWindWidthM, 2) + " m. Toleransen för minsta avståndet "
            + num(kalkyl::clashcalc::kExactToleranceM * 1000.0, 3) + " mm.";
    }
    for (const auto& note : span.notes)
        input_ += nl + "Anmärkning: " + note;

    leftRows_ = windRows(result, 0);
    rightRows_ = windRows(result, 1);

    if (result.phaseTop) {
        phaseTop_.text = summaryText("Fas–topp", *result.phaseTop, result.requiredPhaseTopM, result.phaseTopOk.value_or(false), true);
        phaseTop_.verdict = result.phaseTopOk.value_or(false) ? Verdict::Ok : Verdict::NotOk;
    } else {
        phaseTop_.text = "Fas–topp: ingen topplina.";
    }
    phasePhase_.text = summaryText("Fas–fas", result.phasePhase, result.requiredPhasePhaseM, result.phasePhaseOk, false);
    phasePhase_.verdict = result.phasePhaseOk ? Verdict::Ok : Verdict::NotOk;

    if (excel) {
        info_ = "Spannen är uppdelade i 20 punkter som tillämpas för att mäta minsta avstånd mellan två linbågar."
                " I vissa fall kan det verkliga minsta avståndet mellan linbågarna vara mindre än vad som redovisas här.";
    } else {
        info_ = "Minsta avståndet är exakt mellan linbågarna, inom 0,001 mm.";
    }
    info_ += nl + "I tabellerna står Case 1 först och Case 2 efter | när det räknades. För fas–fas och topp–topp är"
                  " rubrikens topp och fas parets första och andra lina.";
}

// Startlogik, körs när fönstret laddas (aldrig i konstruktorn): rubrik, texter och tabellrader.
void ClashSpanDialog::onLoad(glaze::Widget*, glaze::EventArgs&)
{
    setTitle(title_.empty() ? std::string("Spann") : title_);
    titleLbl.setText(title_);
    modeLbl.setText(mode_);
    inputLbl.setText(input_);
    infoLbl.setText(info_);
    paintSummary(phaseTopLbl, phaseTop_);
    paintSummary(phasePhaseLbl, phasePhase_);

    std::vector<glaze::Table::Row> left;
    for (const auto& cells : leftRows_)
        left.push_back({.cells = cells});
    leftList.setRows(std::move(left));

    std::vector<glaze::Table::Row> right;
    for (const auto& cells : rightRows_)
        right.push_back({.cells = cells});
    rightList.setRows(std::move(right));
}

// Lägger in en sammanfattningsrad och färgar den efter domen: grön för OK, röd för EJ OK och
// annars vanlig text.
void ClashSpanDialog::paintSummary(glaze::Label& label, const SummaryLine& line)
{
    label.setText(line.text);
    if (line.verdict == Verdict::Ok)
        label.setColor(kOkText);
    else if (line.verdict == Verdict::NotOk)
        label.setColor(kNotOkText);
    else
        label.setRole(glaze::Label::Role::Text);
}
