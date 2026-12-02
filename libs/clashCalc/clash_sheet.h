#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "clashCalc/clash_input.h"

namespace kalkyl::clashcalc {

// Raderna i stolptabellen i fliken Sammanslagning, i tabellens ordning. Tabellen har en spalt per
// stolpe i listan och en rad per fält, som arket med två stolpar bredvid varandra.
enum class SheetItem {
    Status, PoleType, Chain,
    GeometryHeading, Phase1X, Phase1Z, Phase3X, Phase3Z, Top1X, Top1Z, Top2X, Top2Z,
    ChainHeading, ChainLength1, ChainLength2, ChainLength3, ChainWeight1, ChainWeight2, ChainWeight3, ExtraWeight,
    HolderHeading, HolderLength, HolderWeight, SameSwing,
    AvHeading, Av1, Av2, Av3, TopAv, TopAvFas2,
    TableHeading, Ah, BreakAngle,
};

// Hur en rad visas och redigeras: rubrikrad, låst uppgift, fri text, tal, rullista (Häng eller
// Spänn) eller kryssruta.
enum class SheetKind { Heading, Info, Text, Number, Choice, Check };

// En rad: vad den är, texten i första spalten, slaget, talets regel (för Number) och radens tooltip.
struct SheetRowDef {
    SheetItem item;
    const char* label;
    SheetKind kind;
    Field field;
    const char* toolTip;
};

// Raderna i tabellens ordning, och radens plats för ett fält.
const std::vector<SheetRowDef>& poleSheetRows();
int sheetRowOf(SheetItem item);

// Rullistans två val för raden Kedja.
inline constexpr const char* kSheetSuspension = "Häng";
inline constexpr const char* kSheetTension = "Spänn";

// Det som stolptabellen läser för en stolpe utöver posten: statusen, Av och topplinans Av
// (poleValues) och Ah och brytvinkeln ur Stolptabell efter.
struct SheetPoleInfo {
    PoleStatus status;
    PoleValues values;
    std::optional<double> ahM;
    std::optional<double> breakAngleGon;
};

// En stolpes cell: texten som den visas (decimalkomma, kryssrutan "true" eller "false"), om den går
// att ändra (Spänn släcker kedjan, tillsatsvikten, hållaren, samma utslag och Av), länksymbolen,
// dämpad text (förval eller saknas) och tooltipen.
struct SheetCellView {
    std::string text;
    bool enabled = true;
    bool linked = false;
    bool dim = false;
    std::string toolTip;
    bool operator==(const SheetCellView&) const = default;
};
SheetCellView sheetCell(SheetItem item, const StoredPole& pole, const SheetPoleInfo& info);

// Låses cellen upp när stolpens kedja blir Häng? Används när en inklistring byter kedjan.
bool opensWithSuspension(SheetItem item, const StoredPole& pole);

// Texten i en cell som radens värde: kanonisk decimaltext för ett tal (tom text ger ""), stolptypen
// trimmad, kedjan "Häng" eller "Spänn" (tom text ger Häng) och kryssrutan "true" eller "false" (ja,
// x, 1 och true är ikryssad, nej, 0, false och tom text inte). Tomt svar = passar inte raden.
std::optional<std::string> acceptSheetText(SheetItem item, std::string_view text);

// Skriver ett värde ur acceptSheetText i posten. Av och topplinans Av går genom ownValue, så att tom
// text eller samma tal som det länkade lämnar fältet länkat. Svarar om posten ändrades.
bool applySheetValue(StoredPole& pole, SheetItem item, const std::string& accepted, const PoleValues& shown);

// Det egna värdet för ett länkat fält: tomt (länkat) när texten är tom eller samma tal som ett
// värde som inte är eget, annars texten.
std::string ownValue(const std::string& accepted, const ShownValue& shown);

// Kopians text för en cell (Ctrl+C): som den visas, men kryssrutan som "Ja" eller tom.
std::string sheetCopyText(const SheetRowDef& row, const SheetCellView& cell);

} // namespace kalkyl::clashcalc
