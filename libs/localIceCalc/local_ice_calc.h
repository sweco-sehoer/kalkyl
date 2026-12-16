// Lokal islast: skillnadskraften på hängkedjan intill ett isbelagt spann (arket Lokal islast i
// Linberäkning.xlsm). Rena funktioner för indata, källor, validering, beräkning i lägena Excel och Ny
// och de visade texterna. Biblioteket har inget fönster och ingen databas.
#pragma once
#include "lineCalc/line_calc.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kalkyl::localicecalc {

using linecalc::CalcMode;
using IssueKind = linecalc::LineIssueKind;

inline constexpr int    kMaxRows        = 1000;     // I10, båda lägena
inline constexpr double kExcelTolerance = 0.0005;   // avbrott i arket, m
inline constexpr int    kExcelPassLimit = 100000;   // I4: varv genom gwd innan Error
inline constexpr int    kBaseCaseId     = 11;       // linkraft(2, 4): utgångsläget i båda lägena (I2)
inline constexpr std::string_view kDefaultStep = "5";        // m (planen 6.3)
inline constexpr std::string_view kDefaultIce = "10";        // N/m, standardens allmänna värde (planen 1.3)
inline constexpr std::array<std::string_view, 2> kPresetIce = {"20", "30"};  // N/m, valen utöver förvalet
inline constexpr std::string_view kDefaultSpanCount = "11";

// Indatafälten G3-G9, den valda linberäkningen (Line) och normalspannet (NormalSpan).
enum class Field { None, Line, NormalSpan, ChainLength, ChainMass, MinSpan, MaxSpan, Step, Ice, SpanCount };
inline constexpr std::array<Field, 7> kInputFields = {Field::ChainLength, Field::ChainMass,
    Field::MinSpan, Field::MaxSpan, Field::Step, Field::Ice, Field::SpanCount};

// Arkets rubrik för fältet, ordagrant ur C3-C9, t.ex. "Isolatorkedjans längd (m)".
// Line ger "Linberäkning" och NormalSpan "Normalspann".
std::string_view fieldLabel(Field field);

// En upplysning. row -1 gäller hela beräkningen, annars index i Result::rows. Texterna i planen 7.7.
struct Issue {
    IssueKind kind = IssueKind::Error;
    Field field = Field::None;
    int row = -1;
    std::string message;
};

// Sju texter i kInputFields-ordning: kanonisk decimaltext med punkt, tom = inte ifyllt.
struct InputText {
    std::string chainLengthM;   // G3
    std::string chainMassKg;    // G4
    std::string minSpanM;       // G5
    std::string maxSpanM;       // G6
    std::string stepM;          // G7
    std::string iceNPerM;       // G8
    std::string spanCount;      // G9
    bool operator==(const InputText&) const = default;
};
std::string& textOf(InputText& in, Field field);
const std::string& textOf(const InputText& in, Field field);

// Texten användaren skrev (decimalkomma eller punkt) som kanonisk text; tom text ger "" (töm).
// Tomt svar = passar inte: inget tal, negativt, eller inget heltal i SpanCount.
std::optional<std::string> acceptField(Field field, std::string_view text);

// Slaget av beräkning (planen 6.1).
enum class Kind { Automatic, Manual };

// En beräkning som den lagras (planen 10.1). own är användarens egna värden; tom text = källan
// eller förvalet i planen 6.3 gäller.
struct StoredCalc {
    std::int64_t id = 0;                       // 0 = ny, inte sparad
    Kind kind = Kind::Automatic;
    std::int64_t rowA = 0;                     // automatisk: spannets rader (row_id), rowA < rowB
    std::int64_t rowB = 0;
    std::optional<std::int64_t> lineCalcId;    // manuell: vald linberäkning
    CalcMode mode = CalcMode::New;
    std::string note;
    InputText own;
    bool spanCountFromNormalSpan = false;      // bara automatisk
    std::string createdUtc;                    // sätts vid sparning
    std::string modifiedUtc;
    bool operator==(const StoredCalc&) const = default;
};

// Linans och linberäkningens tal som arket läser ur VBA-globalerna (planen 3.4), och lastfall 11,
// som är utgångsläget i båda lägena (planen 5.7).
struct LineBasis {
    double weightNPerM = 0;     // qe, J17
    double areaMm2 = 0;         // linarea, J9
    double ePermanentMpa = 0;   // ep, J12
    double alphaPerC = 0;       // alfa, J15 räknad som lineCalc gör
    double normalSpanM = 0;     // an, J3
    double epRefStressMpa = 0;  // SIGMA099 = sigma_p0
    double epRefTempC = 0;      // t099 = T_tr
    double pi = 3.1416;         // O10, bara läget Excel (I13)
    double gravity = 9.81;      // O11
    std::string case11Name;     // H i lastfall 11; tom = används inte
    double case11TempC = 0;     // G som räkningen använde
    double case11IceNPerM = 0;  // U
    double case11ForceN = 0;    // Y = linkraft(2, 4) = H0 i båda lägena (I2)
};
// Talen ur en räknad linberäkning (input efter resolveLineInput). Samma uttryck som lineCalc,
// så att H0 och YMax blir bitlika med arket. Lastfall 11 ur input.cases[10] och result.cases[10].
LineBasis basisOf(const linecalc::LineInput& input, const linecalc::LineResult& result);

// En stolpes hängkedjor i Sammanslagningen (clash_pole), som text ur posten.
struct PoleChains {
    std::string pole;                          // Stolpnr
    bool suspension = true;                    // Kedja = Häng
    std::array<std::string, 3> lengthM;        // FAS1-FAS3
    std::array<std::string, 3> massKg;
};

// Kedjan ur Sammanslagningen enligt planen 6.4.
struct ChainChoice {
    std::optional<double> lengthM;             // tomt = inga par
    std::optional<double> massKg;
    bool differ = false;                       // paren skiljer sig; den kortaste är vald
    double minLengthM = 0;
    double maxLengthM = 0;
    std::vector<std::string> tensionPoles;     // spannets stolpar med Kedja = Spänn
    std::string detail;                        // verktygstipset i kolumnen Källa
};
ChainChoice chainFromPoles(const std::vector<PoleChains>& poles);

// Det en automatisk beräkning hämtar (planen 6.2). projectdb fyller den; en manuell får en tom.
struct Linked {
    std::string spanLabel;                     // "ST0102–ST0103"
    std::optional<double> spanM;               // spannets längd ur Stolptabell efter
    ChainChoice chain;
    std::optional<int> normalSpanCount;        // antal spann i faslinans normalspann
    std::string normalSpanLabel;               // "ST0100–ST0112"
    std::string normalSpanIssue;               // varför normalSpanCount saknas (texterna i 7.7)
    bool spanInNormalSpan = true;
    std::string byggPmIceText;                 // Lokal islast i Dokumentation som den står; tom = inte ifylld
};

// Varifrån ett fälts värde kommer (planen 6.3). ByggPm = Lokal islast i Dokumentation.
// Preset = 10, 20 eller 30 N/m som egen text.
enum class Source { Own, Span, Clash, NormalSpan, ByggPm, Default, Preset, None };
struct FieldValue {
    std::string text;                          // kanonisk; tom = saknas
    Source source = Source::None;
};

// Sant när islasten har källan ByggPM att välja: en automatisk beräkning och en ifylld
// linked.byggPmIceText. En manuell beräkning har den aldrig (planen 6.3).
bool hasByggPmIce(Kind kind, const Linked& linked);

// Värdena som gäller för varje fält, och upplysningarna om källorna (kedjan, spannet, normalspannet,
// ByggPM). Islasten: egen text, annars ByggPM-värdet (hasByggPmIce, kontrollerat med acceptField),
// annars kDefaultIce.
struct Effective {
    std::array<FieldValue, 7> fields;          // kInputFields-ordning
    std::vector<Issue> issues;
};
Effective effectiveInput(const StoredCalc& calc, const Linked& linked);
InputText textOf(const Effective& effective);

// Valen i kolumnen Källa för fältet och slaget, i ordningen i planen 6.3, och det val som gäller.
// byggPmIce är hasByggPmIce(kind, linked) och påverkar bara Ice.
std::vector<std::string> sourceChoices(Field field, Kind kind, bool byggPmIce);
int sourceIndex(const StoredCalc& calc, Field field, bool byggPmIce);
// Ett val i kolumnen Källa (planen 6.3). Ett annat val än Eget tömmer det egna värdet, utom att
// "20 N/m" och "30 N/m" skriver "20" och "30", "10 N/m (förval)" skriver "10" när byggPmIce är sann
// (så att 10 går före ByggPM), och Normalspannet sätter flaggan. Eget skriver det värde som gäller
// (current) som eget.
void chooseSource(StoredCalc& calc, Field field, int index, const FieldValue& current, bool byggPmIce);
// Fälten i Indata för slaget, i kInputFields-ordning. En automatisk beräkning räknar bara spannets
// längd: den har inte isspannen och intervallet, och egna värden där gäller inte.
std::vector<Field> inputFields(Kind kind);
// Ett skrivet värde: acceptField, och det blir eget (Normalspannet släpps). false = passar inte,
// eller fältet finns inte i inputFields(calc.kind).
bool setOwn(StoredCalc& calc, Field field, std::string_view typed);
// Kolumnen Källa som text: "Eget", "Spannet", "Sammanslagningen", "Normalspannet", "ByggPM",
// "5 m (förval)", "10 N/m (förval)", "20 N/m" ... Preset "10" ger "10 N/m (förval)".
std::string sourceText(Field field, const FieldValue& value);
// Kopian enligt planen 6.7: alltid manuell, med samma läge. Värdena som gäller, också ByggPM-värdet,
// blir egna.
StoredCalc copyOf(const StoredCalc& calc, const Effective& effective, std::optional<std::int64_t> lineCalcId,
                  const Linked& linked);

// Indata som tal i beräkningens läge (Excel: min, max och steg som heltal enligt arket, I7).
struct LocalIceInput {
    double chainLengthM = 0;
    double chainMassKg = 0;
    double minSpanM = 0;
    double maxSpanM = 0;
    double stepM = 0;
    double iceNPerM = 0;
    int spanCount = 0;
};

// Indata efter reglerna i planen 7.7. input är tomt när någon upplysning är Missing eller Error.
struct ParsedInput {
    std::optional<LocalIceInput> input;
    std::vector<Issue> issues;
};
ParsedInput parseInput(const InputText& text, CalcMode mode);

// Spannlängderna: Excel heltalsstegen i For-slingan, Ny min + k * steg <= max (planen 5.3, 9).
std::vector<double> spanLengths(const LocalIceInput& in, CalcMode mode);

// En rad i resultatet. Talen är oavrundade; texterna nedan avrundar enligt läget.
struct Row {
    double spanM = 0;          // kolumn C, isspann
    bool computed = false;     // false = raden har Error och inga tal
    double forceN = 0;         // kolumn D, Excel deltay0, Ny max(forceLeftN, forceRightN)
    double forceLeftN = 0;     // Ny: sidan med floor((N-1)/2) isfria spann; Excel = forceN
    double forceRightN = 0;    // Ny: den andra sidan; Excel = forceN
    double tensionN = 0;       // H i isspannet (ymedel)
    double swingLeftM = 0;     // kedjans utslag vid isspannet, vänster och höger
    double swingRightM = 0;
    double sagM = 0;           // kolumn E, b
    double mall = 0;           // kolumn F
    double excelEndGapM = 0;   // Excel: u0 när slingan slutade (I12); Ny 0
};

struct Result {
    CalcMode mode = CalcMode::New;
    double h0N = 0;            // linkraften i lastfall 11 (basis.case11ForceN), båda lägena
    double upperN = 0;         // Excel: YMax; Ny: 0, varje rad har sin H_fix
    std::vector<Row> rows;
};

// result saknas vid Missing eller Error för hela beräkningen. Radernas upplysningar har row >= 0.
struct Calculation {
    std::optional<Result> result;
    std::vector<Issue> issues;
};

// Båda lägena utgår från lastfall 11 med lasten qe (planen 5.5 och 9). Lastfall 11 utan namn
// eller med case11ForceN <= 0 ger Error (planen 7.7).
Calculation calculateLocalIce(const LineBasis& basis, const LocalIceInput& in, CalcMode mode);
// parseInput och sedan beräkningen ovan.
Calculation calculateLocalIce(const LineBasis& basis, const InputText& text, CalcMode mode);

// Visade texter med decimalkomma och utan tusentalsavgränsare (planen 5.3 och 9).
std::string spanText(double spanM);                         // "165", "187,3"
std::string forceText(const Row& row, CalcMode mode);        // Excel "213", Ny "214"
std::string sagText(const Row& row, CalcMode mode);          // "5,17"
std::string mallText(const Row& row, CalcMode mode);         // Excel "759", Ny "760"
std::string remarkText(const Calculation& calc, int row);   // radens upplysningar, "; " emellan
std::string maxForceText(const Calculation& calc);          // största F som forceText, tom utan rader
std::string mallRangeText(const Calculation& calc);         // "760" eller "701–760", tom utan rader

// Raderna i blocket Underlag (planen 7.3), i ordning: (automatisk: Spann, Spannlängd (m), Normalspann),
// Lina, Normalspann aₙ (m), Uppspänning σ₀ (MPa), Referenstemperatur T₀ (°C), Linans egentyngd qₑ (N/m),
// Area (mm²), E-modul Eₚ (MPa), Längdutvidgning α (10⁻⁶/°C), Utgångsläge ("Lastfall 11 i Ep: Vindstilla,
// 0 °C, islast 0,00 N/m") och Linkraft i lastfall 11, H₀ (N). Manuell 10 rader, automatisk 13.
// H₀ utan decimaler, laster med två.
struct InfoRow { std::string label; std::string value; };
std::vector<InfoRow> infoRows(const linecalc::LineInput& input, const LineBasis& basis, const Linked* linked);

}  // namespace kalkyl::localicecalc
