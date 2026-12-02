// Redovisningens rena funktioner (libs/clashReportSheet/clash_report) utan fönster: rubrikerna för FALL 1-8,
// Excel-avrundningen, grå delar och mörkorange celler, provet i läget Excel mot PDF:ens celler, sammanfattningsraderna,
// raderna Lindata och rubrikraden samt att ingen ruta täcks av två celler. Bara syntetiska data och provet ur ref/
// (clashcalc_sample.h).

#include <algorithm>
#include <iostream>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "clashReportSheet/clash_report.h"
#include "clashcalc_sample.h"

using namespace kalkyl::clashreportsheet;
namespace cc = kalkyl::clashcalc;

namespace {

int g_failures = 0;

// Räknar ett misslyckande och skriver var det hände.
void report(bool ok, const char* expr, const char* file, int line)
{
    if (ok)
        return;
    ++g_failures;
    std::cerr << file << ":" << line << ": CHECK misslyckades: " << expr << std::endl;
}
#define CHECK(...) report(static_cast<bool>(__VA_ARGS__), #__VA_ARGS__, __FILE__, __LINE__)

// Cellens text, delarna hopskarvade.
std::string textOf(const ReportCell& cell)
{
    std::string s;
    for (const ReportRun& run : cell.runs)
        s += run.text;
    return s;
}

// Texten i rutan, eller "?" när ingen cell täcker den.
std::string textAt(const Report& r, int row, int column)
{
    const int i = cellAt(r, row, column);
    return i < 0 ? std::string("?") : textOf(r.cells[static_cast<std::size_t>(i)]);
}

// Sant när någon cell har exakt texten.
bool hasText(const Report& r, const std::string& text)
{
    return std::any_of(r.cells.begin(), r.cells.end(), [&](const ReportCell& c) { return textOf(c) == text; });
}

// Sant när någon cell i stilen har exakt texten.
bool hasStyleText(const Report& r, ReportStyle style, const std::string& text)
{
    return std::any_of(r.cells.begin(), r.cells.end(),
                       [&](const ReportCell& c) { return c.style == style && textOf(c) == text; });
}

// Antalet celler som har exakt texten.
int countText(const Report& r, const std::string& text)
{
    return static_cast<int>(
        std::count_if(r.cells.begin(), r.cells.end(), [&](const ReportCell& c) { return textOf(c) == text; }));
}

// Raden för etiketten (PairLabel-cellen längst till vänster eller höger), eller -1.
int rowOfPair(const Report& r, const std::string& label, int labelColumn)
{
    for (const ReportCell& c : r.cells)
        if (c.style == ReportStyle::PairLabel && c.column == labelColumn && textOf(c) == label)
            return c.row;
    return -1;
}

// Provet i läget mode: det färdiga spannet och dess beräkning. Linornas uppspänning är som i PDF:en (topplinan 90, faslinan 50).
// Raden för uppspänning och linhöjd under rubriken title (Band), "90 / 25" eller "?" när rubriken saknas.
std::string sigmaUnder(const Report& r, const std::string& title)
{
    for (const ReportCell& c : r.cells)
        if (c.style == ReportStyle::Band && textOf(c) == title)
            return textAt(r, c.row + 3, 2);
    return "?";
}
// Namnet på linan under rubriken title.
std::string nameUnder(const Report& r, const std::string& title)
{
    for (const ReportCell& c : r.cells)
        if (c.style == ReportStyle::Band && textOf(c) == title)
            return textAt(r, c.row + 1, 0);
    return "?";
}
struct Sample {
    cc::PlannedSpan span;
    cc::SpanResult result;
};
Sample makeSample(cc::CalcMode mode)
{
    Sample s;
    s.span = cc::samplePlanned(mode);
    const cc::SpanCalculation calc = cc::calculateSpan(*s.span.input);
    CHECK(calc.result.has_value());
    if (calc.result)
        s.result = *calc.result;
    return s;
}

// Ingen ruta i bladet täcks av två celler, och ingen cell sticker ut ur bladet.
void checkNoOverlap(const Report& r)
{
    std::set<std::pair<int, int>> used;
    bool overlap = false, outside = false;
    for (const ReportCell& c : r.cells) {
        if (c.row < 0 || c.column < 0 || c.row + c.rows > static_cast<int>(r.rowPoints.size()) ||
            c.column + c.columns > static_cast<int>(r.columnChars.size()))
            outside = true;
        for (int y = c.row; y < c.row + c.rows; ++y)
            for (int x = c.column; x < c.column + c.columns; ++x)
                if (!used.insert({y, x}).second)
                    overlap = true;
    }
    CHECK(!overlap);
    CHECK(!outside);
}

// FALL 1-8 som i PDF:en, Excel-avrundningen och namnet på stolpen.
void testBasics()
{
    const FallHeader f1 = fallHeader(1), f2 = fallHeader(2), f3 = fallHeader(3), f5 = fallHeader(5), f8 = fallHeader(8);
    CHECK(f1.topStage == cc::Stage::Ei && f1.topShare == 1.0 && f1.phaseStage == cc::Stage::Ei && f1.phaseShare == 0.7);
    CHECK(f2.topStage == cc::Stage::Ei && f2.topShare == 0.7 && f2.phaseStage == cc::Stage::Ei && f2.phaseShare == 1.0);
    CHECK(f3.topStage == cc::Stage::Ei && f3.topShare == 1.0 && f3.phaseStage == cc::Stage::Ep && f3.phaseShare == 0.7);
    CHECK(f5.topStage == cc::Stage::Ep && f5.topShare == 1.0 && f5.phaseStage == cc::Stage::Ei && f5.phaseShare == 0.7);
    CHECK(f8.topStage == cc::Stage::Ep && f8.topShare == 0.7 && f8.phaseStage == cc::Stage::Ep && f8.phaseShare == 1.0);

    CHECK(excelNumber(4.195, 2) == "4,20");
    CHECK(excelNumber(4.085, 2) == "4,09");
    CHECK(excelNumber(6.0147, 1) == "6,0");
    CHECK(excelNumber(-9.8, 3) == "-9,800");
    CHECK(excelNumber(-0.0004, 3) == "0,000");
    CHECK(excelNumber(23010.5, 0) == "23011");

    CHECK(poleTag("379", "STP ") == "STP 379");
    CHECK(poleTag("379", "Stp ") == "Stp 379");
    CHECK(poleTag("ST0379", "STP ") == "ST0379");
    CHECK(poleTag("379", "STP") == "STP 379");
}

// Grå del i en cell med både Case 1 och Case 2, och mörkorange bara när hela talet med en decimal är minimum.
void testCells()
{
    cc::TableCell a;
    a.case1 = 6.8;
    a.case2 = 5.8;
    CellText t = cellText(a);
    CHECK(t.case1 == "6,8" && t.case2 == "5,8" && t.case1Dim && !t.case2Dim);
    cc::TableCell b;
    b.case1 = 6.5;
    b.case2 = 7.0;
    t = cellText(b);
    CHECK(t.case1 == "6,5" && t.case2 == "7,0" && !t.case1Dim && t.case2Dim);
    cc::TableCell one;
    one.case1 = 6.0;
    t = cellText(one);
    CHECK(t.case1 == "6,0" && t.case2.empty() && !t.case1Dim && !t.case2Dim);

    cc::TableCell big;
    big.case1 = 15.2;
    CHECK(!isMinimumCell(big, 5.2));
    cc::TableCell low;
    low.case1 = 6.5;
    low.case2 = 5.2;
    CHECK(isMinimumCell(low, 5.2));
    CHECK(isMinimumCell(low, 5.19));
    CHECK(!isMinimumCell(cc::TableCell{}, 5.2));

    // Utseendet: orange, grå och gröna färger ur utskriften.
    CHECK(reportLook(ReportStyle::CellMinimum).fill.r == 0xE2 && reportLook(ReportStyle::CellMinimum).fill.g == 0x6B &&
          reportLook(ReportStyle::CellMinimum).fill.b == 0x0A);
    CHECK(reportLook(ReportStyle::Ok).fill.g == 0xD0 && reportLook(ReportStyle::NotOk).fill.r == 0xFF &&
          reportLook(ReportStyle::NotOk).fill.g == 0);
    CHECK(reportLook(ReportStyle::BlockHeader).fill.r == 0xA6 && reportLook(ReportStyle::LeftWind).fill.r == 0xE6 &&
          reportLook(ReportStyle::RightWind).fill.r == 0xD7);
}

// Cellerna i provet i läget Excel som i PDF:en: vänster och höger vind, alla tio paren och FALL 1-8.
void testSampleCells()
{
    const Sample s = makeSample(cc::CalcMode::Excel);
    const Report r = buildResultReport(s.span, s.result);
    checkNoOverlap(r);

    struct Row {
        const char* label;
        std::vector<std::string> left, right;
    };
    const std::string d = "–";
    const std::vector<Row> rows = {
        {"FAS1 ↔ TOPP1", {"6,9", d, "7,2", d, "6,5", d, "7,2", d}, {d, "7,7", d, "7,8", d, "7,6", d, "7,8"}},
        {"FAS1 ↔ TOPP2", {"12,0", d, "12,0", d, "12,0", d, "12,0", d}, {d, "13,8", d, "13,8", d, "13,8", d, "13,8"}},
        {"FAS2 ↔ TOPP1", {d, "8,5", d, "8,9", d, "8,3", d, "8,8"}, {"6,2", d, "7,4", d, "5,7", d, "6,9", d}},
        {"FAS2 ↔ TOPP2", {"7,0", d, "7,8", d, "6,5", d, "7,5", d}, {d, "8,9", d, "8,9", d, "8,8", d, "8,9"}},
        {"FAS3 ↔ TOPP1", {d, "13,7", d, "13,7", d, "13,7", d, "13,7"}, {"10,9", d, "11,7", d, "10,5", d, "11,3", d}},
        {"FAS3 ↔ TOPP2", {d, "7,3", d, "7,8", d, "7,0", d, "7,7"},
         {"6,8 | 5,8", d, "7,2 | 6,9", d, "6,5 | 5,2", d, "7,1 | 6,4", d}},
        {"FAS1 ↔ FAS2", {d, "6,0", "", "", "", "", d, "6,0"}, {"6,0", d, "", "", "", "", "6,0", d}},
        {"FAS1 ↔ FAS3", {d, "12,5", "", "", "", "", d, "12,5"}, {"12,5", d, "", "", "", "", "12,5", d}},
        {"FAS2 ↔ FAS3", {d, "6,0", "", "", "", "", d, "6,0"}, {"6,0", d, "", "", "", "", "6,0", d}},
        {"TOPP1 ↔ TOPP2", {d, "8,4", "", "", "", "", d, "8,4"}, {"8,4", d, "", "", "", "", "8,4", d}},
    };
    for (const Row& row : rows) {
        const int left = rowOfPair(r, row.label, 0);
        const int right = rowOfPair(r, row.label, 10);
        CHECK(left >= 0 && left == right);
        if (left < 0)
            continue;
        for (int f = 0; f < 8; ++f) {
            const std::string got = textAt(r, left, 1 + f), want = row.left[static_cast<std::size_t>(f)];
            if (got != want)
                std::cerr << row.label << " vänster FALL " << f + 1 << ": '" << got << "' väntat '" << want << "'" << std::endl;
            CHECK(got == want);
            const std::string gotR = textAt(r, right, 11 + f), wantR = row.right[static_cast<std::size_t>(f)];
            if (gotR != wantR)
                std::cerr << row.label << " höger FALL " << f + 1 << ": '" << gotR << "' väntat '" << wantR << "'" << std::endl;
            CHECK(gotR == wantR);
        }
    }

    // Mörkorange exakt här: vänster FAS1 ↔ FAS2 och FAS2 ↔ FAS3 i FALL 2 och 8, höger samma par i FALL 1 och 7 och FAS3 ↔ TOPP2 i FALL 5.
    std::set<std::pair<int, int>> orange, wanted;
    for (const ReportCell& c : r.cells)
        if (c.style == ReportStyle::CellMinimum)
            orange.insert({c.row, c.column});
    for (const char* pair : {"FAS1 ↔ FAS2", "FAS2 ↔ FAS3"}) {
        const int row = rowOfPair(r, pair, 0);
        wanted.insert({row, 2});
        wanted.insert({row, 8});
        wanted.insert({row, 11});
        wanted.insert({row, 17});
    }
    wanted.insert({rowOfPair(r, "FAS3 ↔ TOPP2", 0), 15});
    CHECK(orange == wanted);

    // Grå cell: 6,8 grått i FAS3 ↔ TOPP2 höger FALL 1, och Case 2 grått i fall 5 inte (6,5 > 5,2 ger Case 1 grått).
    const int fas3top2 = rowOfPair(r, "FAS3 ↔ TOPP2", 10);
    const ReportCell& c1 = r.cells[static_cast<std::size_t>(cellAt(r, fas3top2, 11))];
    CHECK(c1.runs.size() == 3 && c1.runs[0].dim && !c1.runs[2].dim);
    CHECK(!c1.toolTip.empty());

    // De ljusgrå FALL 3-6 på fas–fas och topp–topp (även den tomma raden) och ljusorange varannan rad.
    int grey = 0;
    for (const ReportCell& c : r.cells)
        if (c.style == ReportStyle::CellGrey)
            ++grey;
    CHECK(grey == 2 * 5 * 4);
    const int peachRow = rowOfPair(r, "FAS1 ↔ TOPP1", 0);
    CHECK(r.cells[static_cast<std::size_t>(cellAt(r, peachRow, 2))].style == ReportStyle::CellPeach ||
          r.cells[static_cast<std::size_t>(cellAt(r, peachRow, 2))].style == ReportStyle::CellMinimum);
    CHECK(r.cells[static_cast<std::size_t>(cellAt(r, peachRow + 1, 2))].style == ReportStyle::CellWhite);

    // Rubrikerna: FALL, Lina 1 och 2 med stadium och vindandel.
    CHECK(hasText(r, "FALL 8"));
    CHECK(countText(r, "Ei 1,0") == 2 * 4 && countText(r, "Ep 0,7") == 2 * 4);
    CHECK(hasStyleText(r, ReportStyle::LeftWind, "VÄNSTER VIND →"));
    CHECK(hasStyleText(r, ReportStyle::RightWind, "HÖGER VIND ←"));
    CHECK(hasText(r, "Kombinationer"));
    CHECK(hasStyleText(r, ReportStyle::BlockHeader, "Stolpgeometri"));
    CHECK(hasText(r, "Lina 1 (topp)") && hasText(r, "Lina 2 (fas)"));
}

// Sammanfattningsraderna i provet: avstånden, lastfallen, Case, jämförelsen mot kravet och domen.
void testSummary()
{
    const Sample s = makeSample(cc::CalcMode::Excel);
    const Report r = buildResultReport(s.span, s.result);
    CHECK(hasText(r, "FAS ↔ TOPP") && hasText(r, "FAS ↔ FAS"));
    CHECK(hasStyleText(r, ReportStyle::SummaryValue, "5,2 m"));
    CHECK(hasStyleText(r, ReportStyle::SummaryText, "Lastfall topp: 104-E6B4"));
    CHECK(hasStyleText(r, ReportStyle::SummaryText, "Lastfall fas: 206-C"));
    CHECK(hasStyleText(r, ReportStyle::SummaryCase, "(Case 2)"));
    CHECK(hasStyleText(r, ReportStyle::SummaryValue, "5,2 m > 2,52 m"));
    CHECK(hasStyleText(r, ReportStyle::SummaryValue, "6,0 m"));
    CHECK(hasStyleText(r, ReportStyle::SummaryText, "Lastfall fas: 107-B"));
    CHECK(hasStyleText(r, ReportStyle::SummaryText, "Lastfall fas: 208-C6D4"));
    CHECK(hasStyleText(r, ReportStyle::SummaryCase, "(Case 1)"));
    CHECK(hasStyleText(r, ReportStyle::SummaryValue, "6,0 m > 2,94 m"));
    CHECK(countText(r, "OK") == 2);
    CHECK(countText(r, "EJ OK") == 0);

    // Tooltipen på minimum: tre decimaler, linorna, lastfallen, stadierna, vinden och avståndet från stolpe 1.
    for (const ReportCell& c : r.cells)
        if (c.style == ReportStyle::SummaryValue && textOf(c) == "5,2 m") {
            CHECK(c.toolTip.find("Minsta avstånd fas–topp: 5,") != std::string::npos);
            CHECK(c.toolTip.find("TOPP") != std::string::npos && c.toolTip.find("lastfall 104-E6B4") != std::string::npos);
            CHECK(c.toolTip.find("lastfall 206-C") != std::string::npos && c.toolTip.find("Case 2") != std::string::npos);
            CHECK(c.toolTip.find("från ST9001") != std::string::npos);
        }

    // Spannlinjerna: strecket för fas–topp ligger kring mitten och för fas–fas i högra änden (PDF:en).
    std::vector<double> fractions;
    for (const ReportCell& c : r.cells)
        if (c.kind == ReportKind::SpanLine && c.style == ReportStyle::SpanLine && !c.leftLabel.empty()) {
            fractions.push_back(c.fraction);
            CHECK(c.leftLabel == "ST9001" && c.rightLabel == "ST9002");
        }
    CHECK(fractions.size() == 2);
    if (fractions.size() == 2) {
        CHECK(fractions[0] > 0.46 && fractions[0] < 0.56);
        CHECK(fractions[1] > 0.95 && fractions[1] < 1.05);
    }
}

// Utan topplina står "–" och ingen dom. Ett för litet avstånd ger "<" och EJ OK i rött.
void testNoTopAndTooSmall()
{
    cc::PlannedSpan span = cc::samplePlanned(cc::CalcMode::New);
    span.input->top1.reset();
    span.input->top2.reset();
    span.input->pole1.top1.reset();
    span.input->pole1.top2.reset();
    span.input->pole2.top1.reset();
    span.input->pole2.top2.reset();
    span.info->top1.reset();
    span.info->top2.reset();
    const cc::SpanCalculation calc = cc::calculateSpan(*span.input);
    CHECK(calc.result.has_value());
    if (!calc.result)
        return;
    const Report r = buildResultReport(span, *calc.result);
    checkNoOverlap(r);
    CHECK(hasStyleText(r, ReportStyle::SummaryValue, "–"));
    CHECK(countText(r, "OK") == 1 && countText(r, "EJ OK") == 0);
    const int row = rowOfPair(r, "FAS1 ↔ TOPP1", 0);
    CHECK(row >= 0 && textAt(r, row, 1) == "–" && textAt(r, row, 2) == "–");
    CHECK(rowOfPair(r, "TOPP1 ↔ TOPP2", 0) >= 0);
    const Report in = buildInputReport(span, *calc.result, "");
    CHECK(hasText(in, "Ingen topplina"));
    CHECK(hasText(in, "Topplinehållare, längd (m)"));

    // Ett för högt krav: spänningen 1500 kV ger kraven 10,5 och 9 m, och båda avstånden blir för små.
    cc::PlannedSpan full = cc::samplePlanned(cc::CalcMode::Excel);
    full.input->settings.voltageKv = 1500;
    const cc::SpanCalculation big = cc::calculateSpan(*full.input);
    CHECK(big.result.has_value());
    if (!big.result)
        return;
    const Report r2 = buildResultReport(full, *big.result);
    CHECK(countText(r2, "EJ OK") == 2 && countText(r2, "OK") == 0);
    bool less = false, red = false;
    for (const ReportCell& c : r2.cells) {
        const std::string t = textOf(c);
        if (c.style == ReportStyle::SummaryValue && t.find(" < ") != std::string::npos)
            less = true;
        if (c.style == ReportStyle::NotOk && reportLook(c.style).fill.r == 255 && reportLook(c.style).fill.g == 0)
            red = true;
    }
    CHECK(less && red);
}

// Rubrikraden med och utan Projektnamn, rubrikraderna, topplinornas grupper och förvalet för linhöjden.
void testInputReport()
{
    const Sample s = makeSample(cc::CalcMode::Excel);
    Report r = buildInputReport(s.span, s.result, "CL4 S1-3");
    checkNoOverlap(r);
    CHECK(hasStyleText(r, ReportStyle::Subtitle, "CL4 S1-3 ST9001–ST9002"));
    CHECK(hasStyleText(r, ReportStyle::Title, "REDOVISNING SAMMANSLAGNING"));
    CHECK(hasStyleText(r, ReportStyle::TitleRight, "SS-EN 50341-2-18"));
    for (const char* header : {"Lindata", "Faskonfiguration", "Övrigt", "Koordinater", "Geometri (m)", "Stolpe ST9001", "Stolpe ST9002"})
        CHECK(hasStyleText(r, ReportStyle::BlockHeader, header));

    Report empty = buildInputReport(s.span, s.result, "");
    CHECK(hasStyleText(empty, ReportStyle::Subtitle, "Spann ST9001–ST9002"));
    bool tip = false;
    for (const ReportCell& c : empty.cells)
        if (c.style == ReportStyle::Subtitle && c.toolTip == "Fyll i Projektnamn i Dokumentation så visas det här.")
            tip = true;
    CHECK(tip);

    // Lindata: samma topplina i båda ger två grupper, med uppspänning och linhöjd som i PDF:en.
    CHECK(hasStyleText(r, ReportStyle::Band, "LINA 1 (TOPPLINA):"));
    CHECK(hasStyleText(r, ReportStyle::Band, "LINA 2 (FASLINA):"));
    CHECK(!hasStyleText(r, ReportStyle::Band, "LINA 3 (TOPPLINA HÖGER, TOPP2):"));
    CHECK(sigmaUnder(r, "LINA 1 (TOPPLINA):") == "90 / 25");
    CHECK(sigmaUnder(r, "LINA 2 (FASLINA):") == "50 / 25");
    CHECK(nameUnder(r, "LINA 1 (TOPPLINA):") == "Dotterel");
    CHECK(nameUnder(r, "LINA 2 (FASLINA):") == "CURLEW");
    CHECK(hasText(r, "Normalspann, aₙ (m)") && hasText(r, "Uppspänning, σ₀ (MPa) / Linhöjd (m)"));

    // Olika topplinor ger tre grupper, och ett förval får "(förval)".
    cc::PlannedSpan different = s.span;
    different.info->top2->name = "Annan";
    different.input->top2->normalSpanM += 10;
    const Report three = buildInputReport(different, s.result, "");
    CHECK(hasStyleText(three, ReportStyle::Band, "LINA 1 (TOPPLINA VÄNSTER, TOPP1):"));
    CHECK(hasStyleText(three, ReportStyle::Band, "LINA 2 (FASLINA):"));
    CHECK(hasStyleText(three, ReportStyle::Band, "LINA 3 (TOPPLINA HÖGER, TOPP2):"));
    checkNoOverlap(three);
    cc::PlannedSpan preset = s.span;
    preset.info->phase.height.source = cc::ValueSource::Default;
    const Report presetReport = buildInputReport(preset, s.result, "");
    CHECK(sigmaUnder(presetReport, "LINA 2 (FASLINA):") == "50 / 25 (förval)");
    CHECK(sigmaUnder(presetReport, "LINA 1 (TOPPLINA):") == "90 / 25");
    // Tre grupper: topplina höger under sin rubrik, med sin egen uppspänning.
    different.info->top2->tensionMpa = 70;
    const Report threeSigma = buildInputReport(different, s.result, "");
    CHECK(sigmaUnder(threeSigma, "LINA 1 (TOPPLINA VÄNSTER, TOPP1):") == "90 / 25");
    CHECK(sigmaUnder(threeSigma, "LINA 3 (TOPPLINA HÖGER, TOPP2):") == "70 / 25");
    CHECK(sigmaUnder(threeSigma, "LINA 2 (FASLINA):") == "50 / 25");

    // Stolparna: stolptyp, kedjan, ah och geometrin med tre decimaler, och strecken för det som Spänn inte använder.
    CHECK(hasText(r, "SV2J") && hasText(r, "B1"));
    CHECK(hasText(r, "4,20") && hasText(r, "4,09"));
    CHECK(hasText(r, "354,24") && hasText(r, "-9,800") && hasText(r, "-0,200"));
    CHECK(hasText(r, "Häng") && !hasText(r, "Spänn"));
    CHECK(hasText(r, "Hängkedjan har samma utslag som linan") && hasText(r, "Nej"));
    CHECK(hasText(r, "-13,700") && hasText(r, "6,850") && hasText(r, "3,810"));
    CHECK(hasText(r, "Stakningslinje") && hasText(r, "Kedjeinfästning, FAS2"));
    CHECK(hasText(r, "Bäring (bisektris) (gon)") && hasText(r, "Brytningsvinkel, stakningslinje (gon)"));
    CHECK(hasText(r, "Bäring = Stolpens bisektris mot höger"));
    CHECK(hasText(r, "Beräkningsläge") && hasText(r, "Excel"));
    CHECK(hasText(r, "Topplinehållare, längd (m)") && hasText(r, "Topplinans av (m)"));

    // Faskonfigurationen: triplex med figuren av tre delledare.
    CHECK(hasText(r, "3") && hasText(r, "0,39") && hasText(r, "0,45"));
    int bundles = 0;
    for (const ReportCell& c : r.cells)
        if (c.kind == ReportKind::Bundle) {
            ++bundles;
            CHECK(c.dots.size() == 3);
        }
    CHECK(bundles == 1);

    // Spänn: allt som inte används står som streck.
    cc::PlannedSpan tension = s.span;
    tension.input->pole1.chain = cc::Chain::Tension;
    tension.input->pole1.breakAngleGon = 0;
    tension.info->poles[0].breakAngleGon = 30;
    const Report t = buildInputReport(tension, s.result, "");
    checkNoOverlap(t);
    CHECK(hasText(t, "Spänn") && hasText(t, "Häng"));
    // Spännstolpens egen brytvinkel visas, och ett streck när den saknas.
    CHECK(hasText(t, "30,000") && !hasText(t, "-9,800"));
    tension.info->poles[0].breakAngleGon.reset();
    CHECK(!hasText(buildInputReport(tension, s.result, ""), "30,000"));

    // Utan indata finns bara titeln och rubrikraden.
    cc::PlannedSpan none;
    none.label = "ST1–ST2";
    const Report n = buildInputReport(none, s.result, "");
    CHECK(hasStyleText(n, ReportStyle::Subtitle, "Spann ST1–ST2"));
    CHECK(n.cells.size() == 3);
}

} // namespace

int main()
{
    testBasics();
    testCells();
    testSampleCells();
    testSummary();
    testNoTopAndTooSmall();
    testInputReport();
    if (g_failures != 0) {
        std::cerr << g_failures << " misslyckade kontroller" << std::endl;
        return 1;
    }
    std::cout << "clash_report: alla kontroller gick igenom" << std::endl;
    return 0;
}
