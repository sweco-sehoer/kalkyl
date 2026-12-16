#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kalkyl::poletable {

// Fälten i stolptabellen. 0-7 är Stolptabell före i tabellens ordning, samma ordning som i
// stolptabellerna som klistras in och importeras (kColumnCount fält). Stolptabell efter har
// dessutom Av per fas (kAv är Av Fas1, kAv2 och kAv3 är Fas2 och Fas3) och Koordinat Z FAS2
// (kZFas2), som alltid är tom i före (kFieldCount fält). Fält 1-6 och 8-10 är tal, 0 och 7
// är text. Radera-kolumnen hör till fönstret och räknas inte här.
inline constexpr int kPole = 0;       // Stolpnr
inline constexpr int kNorth = 1;      // Koordinat N
inline constexpr int kEast = 2;       // Koordinat E
inline constexpr int kHeight = 3;     // Koordinat Z mark (markens höjd), coord_h i projektfilen
inline constexpr int kSpan = 4;       // Avstånd föregående (spannlängden)
inline constexpr int kAh = 5;         // Ah
inline constexpr int kAv = 6;         // Av (Av Fas1 i Stolptabell efter)
inline constexpr int kLkl = 7;        // LKL
inline constexpr int kColumnCount = 8;
inline constexpr int kAv2 = 8;        // Av Fas2, bara i Stolptabell efter
inline constexpr int kAv3 = 9;        // Av Fas3, bara i Stolptabell efter
inline constexpr int kZFas2 = 10;     // Koordinat Z FAS2 (kedjeinfästning fas 2), bara i Stolptabell efter
inline constexpr int kFieldCount = 11;
inline constexpr int kBreakAngle = 11;  // Brytvinkel (gon): uträknad kolumn i Stolptabell efter, inget fält
static_assert(kBreakAngle >= kFieldCount, "Brytvinkeln är en uträknad kolumn och inget fält");

// En rad i stolptabellen. Talen är kanonisk decimaltext (tabletext::normalizeDecimal): punkt
// som decimaltecken, inga tusentalsavgränsare och exakt de decimaler användaren skrev.
// Tom text = tom cell. Textfälten är trimmade. av2 och av3 används bara i Stolptabell efter.
// zFas2 är Koordinat Z FAS2 och används, som av2 och av3, bara i Stolptabell efter.
// id är radens id i Stolptabell efter (> 0, unikt i tabellen, 0 = inget id än) och inget fält:
// det syns aldrig i tabellen, urklippet eller jämförelsen med före, och i Stolptabell före är det alltid 0.
struct PoleRow {
    std::string pole;
    std::string av;
    std::string ah;
    std::string spanM;
    std::string north;
    std::string east;
    std::string height;
    std::string lkl;
    std::string av2;
    std::string av3;
    std::string zFas2;
    std::int64_t id = 0;
    // Koordinat Z mark är hämtad från PoleMate (bara i Stolptabell efter). Inget fält: syns aldrig
    // i urklippet, visningen eller jämförelsen med före. En ändring av Koordinat Z mark tar bort den.
    bool zMarkPoleMate = false;
    bool operator==(const PoleRow&) const = default;
};

// Ger varje rad med id <= 0, eller med ett id som redan stått tidigare i listan, nästa lediga id
// (högsta id + 1) i tabellens ordning. Andra rader och alla fält är orörda.
void assignRowIds(std::vector<PoleRow>& rows);

// Fältet i Stolptabell före som ett fält i efter jämförs med och återställs från: Av Fas2 och
// Fas3 jämförs med Av, de andra med sig själva. Koordinat Z FAS2 är alltid tom i före, så ett
// ifyllt värde i efter är en ändring.
int beforeField(int field);

// Kolumnernas fält i tabellens ordning. Före: de åtta fälten 0-7. Efter: Stolpnr, Koordinat N och E,
// Koordinat Z mark, Koordinat Z FAS2, Avstånd föregående, Brytvinkel (kBreakAngle, uträknad och
// utan fält), Ah, Av Fas1, Av Fas2, Av Fas3 och LKL.
const std::vector<int>& beforeColumns();
const std::vector<int>& afterColumns();

// Sant för talfälten 1-6 och 8-10.
bool isNumberColumn(int column);

// Sant för koordinaterna: Koordinat N, E, Z mark och Z FAS2. De visas och kopieras med minst tre
// decimaler (displayText, copyText), medan den lagrade texten har de decimaler som skrevs.
bool isCoordinateColumn(int column);

// Fältets namn i meddelanden, t.ex. "Koordinat N" och "Koordinat Z mark". Av heter "Av", Fas2 och
// Fas3 "Av Fas2" och "Av Fas3", och kZFas2 "Koordinat Z FAS2". Tom text utanför 0-10.
std::string columnName(int column);

// Fältets namn i Stolptabell efter: som columnName, men Av heter "Av Fas1", så att det skiljs från
// Fas2 och Fas3.
std::string afterColumnName(int column);

// Fältet 0-10.
const std::string& field(const PoleRow& row, int column);
std::string& field(PoleRow& row, int column);

// LKL i formen "227/262": delarna skilda med radbrytningar (också tomma rader) eller snedstreck
// trimmas och skrivs med ett snedstreck emellan. "227", "227/262", "227\n262" och "227\n\n262"
// ger "227", "227/262", "227/262" och "227/262".
std::string normalizeLkl(std::string_view text);

// Texten som den lagras: text trimmas (LKL via normalizeLkl), tal blir kanonisk decimaltext
// ("" för tomt). Tomt svar = passar inte: inte ett tal i en talkolumn, eller kolumnen finns inte.
std::optional<std::string> acceptField(int column, std::string_view text);

// Cellens text i tabellen: tal med decimalkomma, de lagrade decimalerna (koordinaterna minst tre)
// och heltalsdelen grupperad när kGroupThousands är på; text som den är.
std::string displayText(const PoleRow& row, int column);

// Cellens text i urklippet: som displayText men alltid utan gruppering, så att Excel läser talet.
std::string copyText(const PoleRow& row, int column);

// Talet i en talkolumn, för beräkningar. Tomt för tom cell, textkolumn eller ogiltig text.
std::optional<double> numberValue(const PoleRow& row, int column);

// Sant när alla elva fält är tomma. Radens id räknas inte.
bool isEmptyRow(const PoleRow& row);

// Första talfältet vars text varken är tom eller kanonisk decimaltext, annars tomt svar.
std::optional<int> firstInvalidColumn(const PoleRow& row);

// En ändrad cell: rad, fält 0-10 och texten som acceptField gav.
struct Edit { int row = 0; int column = 0; std::string text; };

// Skriver ändringarna. En rad bortom slutet ger nya tomma rader (id 0) fram till och med den.
// Radens id i en befintlig rad står kvar.
// Ändringar med negativ rad eller fält utanför 0-10 ignoreras.
void applyEdits(std::vector<PoleRow>& rows, const std::vector<Edit>& edits);

// Tar bort helt tomma rader sist i listan.
void trimTrailingEmptyRows(std::vector<PoleRow>& rows);

// Raderna som sparas: alla rader i ordning, också tomma rader mitt i. Bara helt tomma rader
// sist tas bort. Radernas id följer med.
std::vector<PoleRow> rowsToSave(const std::vector<PoleRow>& rows);

// Kedjeinfästningens höjd över mark i hela millimeter: (Koordinat Z FAS2 − Koordinat Z mark)
// × 1000, räknat exakt på decimaltexten (tabletext::subtractDecimalText, shiftDecimalText och
// roundDecimalText) och avrundat halvt bort från noll, som kanonisk heltalstext ("23010", "-150",
// "0"). Tomt svar när något av fälten är tomt eller inte kanonisk decimaltext.
std::optional<std::string> zFas2AboveGroundMm(const PoleRow& row);

// Tooltipen på en cell i Koordinat Z FAS2: zFas2AboveGroundMm med tusentalsavgränsare som i
// tabellen (formatDecimalText med gruppering, hårt mellanslag) och " mm" efter, t.ex. "23 010 mm".
// Tom text när höjden inte går att räkna.
std::string zFas2AboveGroundText(const PoleRow& row);

} // namespace kalkyl::poletable
