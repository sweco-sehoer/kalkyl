#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "clashCalc/clash_calc.h"
#include "clashCalc/clash_input.h"

namespace kalkyl::clashreportsheet {

// Rubriken över ett FALL 1-8 i resultattabellen: stadiet och vindandelen för topplinan (lina 1)
// och faslinan (lina 2), som "Ei 1,0" och "Ep 0,7".
struct FallHeader {
    clashcalc::Stage topStage;
    double topShare;
    clashcalc::Stage phaseStage;
    double phaseShare;
};
FallHeader fallHeader(int fall);                         // FALL 1-8

// Talet avrundat som Excel (halvt bort från noll, räknat på decimaltexten) med decimalkomma.
std::string excelNumber(double value, int decimals);
// Stolpens namn i redovisningen: "STP 379" när etiketten börjar med en siffra (prefix "STP " eller
// "Stp "), annars etiketten som den är, till exempel "ST0379".
std::string poleTag(const std::string& label, const char* prefix);

// Case 1 och Case 2 med en decimal, och vilken del som är grå (den större när båda finns).
struct CellText {
    std::string case1, case2;
    bool case1Dim = false, case2Dim = false;
};
CellText cellText(const clashcalc::TableCell& cell);
// Sant när cellen visar minimum med en decimal i någon av sina delar.
bool isMinimumCell(const clashcalc::TableCell& cell, double minimumM);

// Cellernas stilar i redovisningen och deras utseende (reportLook).
enum class ReportStyle {
    Title, TitleRight, Subtitle, Band, BlockHeader, Label, SubLabel, Value, ValueBold, Note, Legend,
    ResultTitle, ResultRef, LeftWind, RightWind, FallHeader, StageLabel, StageValue,
    PairLabel, CellPeach, CellWhite, CellGrey, CellMinimum, Spacer,
    SummaryLabel, SummaryValue, SummaryText, SummaryCase, SpanLine, Ok, NotOk, Empty
};
struct Rgb {
    std::uint8_t r = 0, g = 0, b = 0;
};
enum class Align { Left, Center, Right };
enum class Frame { None, Thin, Thick };
struct ReportLook {
    bool filled = false;
    Rgb fill;
    Rgb text;
    bool bold = false, italic = false;
    float size = 1.0f;
    Align align = Align::Left;
    Frame frame = Frame::Thin;
};
ReportLook reportLook(ReportStyle style);

// En cell i bladet: rutan (rad, kolumn och hur många den täcker), stilen, slaget och innehållet.
enum class ReportKind { Text, SpanLine, Bundle };
struct ReportRun {
    std::string text;
    bool dim = false;
};
struct ReportCell {
    int row = 0, column = 0, rows = 1, columns = 1;
    ReportStyle style = ReportStyle::Value;
    ReportKind kind = ReportKind::Text;
    std::vector<ReportRun> runs;
    std::string toolTip;
    double fraction = 0;                        // SpanLine
    std::string leftLabel, rightLabel;          // SpanLine
    std::vector<std::array<double, 2>> dots;    // Bundle, meter
};
struct Report {
    std::vector<float> columnChars;
    std::vector<float> rowPoints;
    std::vector<ReportCell> cells;
};

// Bladen: indatat (R1-R8) och resultatet (R9-R12) för ett spann. Ren och utan fönster.
Report buildInputReport(const clashcalc::PlannedSpan& span, const clashcalc::SpanResult& result,
                        const std::string& projectName);                       // R1-R8
Report buildResultReport(const clashcalc::PlannedSpan& span, const clashcalc::SpanResult& result);   // R9-R12
// Index i cells för cellen som täcker rutan (row, column), eller -1.
int cellAt(const Report& report, int row, int column);
}
