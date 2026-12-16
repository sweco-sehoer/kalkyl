#include "poleTable/pole_table.h"

#include <algorithm>
#include <cstddef>
#include <set>

#include "tableText/table_text.h"

namespace kalkyl::poletable {

namespace {

// Om talen i tabellen visas med heltalsdelen grupperad i tretal. Urklippet grupperas aldrig.
constexpr bool kGroupThousands = true;

// Minsta antalet decimaler som koordinaterna (N, E, Z mark och Z FAS2) visas med.
constexpr int kCoordinateDecimals = 3;

// Kanonisk decimaltext med minst decimals decimaler: färre fylls ut med nollor, fler står kvar.
// Text som inte är kanonisk decimaltext returneras som den är.
std::string withMinDecimals(const std::string& canonical, int decimals)
{
    const std::size_t dot = canonical.find('.');
    const int has = dot == std::string::npos ? 0 : static_cast<int>(canonical.size() - dot - 1);
    if (has >= decimals)
        return canonical;
    const std::string padded = tabletext::roundDecimalText(canonical, decimals);
    return padded.empty() ? canonical : padded;
}

// Cellens text för visning eller urklipp. Textkolumner returneras som de är, och koordinaterna
// visas med minst tre decimaler.
std::string shownText(const PoleRow& row, int column, bool group)
{
    const std::string& value = field(row, column);
    if (!isNumberColumn(column))
        return value;
    if (isCoordinateColumn(column) && !value.empty())
        return tabletext::formatDecimalText(withMinDecimals(value, kCoordinateDecimals), ',', group);
    return tabletext::formatDecimalText(value, ',', group);
}

// Fält som aldrig nås (fält utanför 0-10) pekar hit.
const std::string kNoField;

} // namespace

// Av Fas2 och Fas3 har Av som motsvarighet i före, och de andra fälten har sig själva. Koordinat
// Z FAS2 är alltid tom i före, så ett ifyllt värde i efter är en ändring.
int beforeField(int field)
{
    return (field == kAv2 || field == kAv3) ? kAv : field;
}

// Före: fälten i ordning. Efter: Koordinat Z FAS2 efter Koordinat Z mark, den uträknade
// Brytvinkeln efter Avstånd föregående och Av per fas före LKL.
const std::vector<int>& beforeColumns()
{
    static const std::vector<int> columns = {kPole, kNorth, kEast, kHeight, kSpan, kAh, kAv, kLkl};
    return columns;
}

const std::vector<int>& afterColumns()
{
    static const std::vector<int> columns = {kPole, kNorth, kEast, kHeight, kZFas2, kSpan, kBreakAngle, kAh, kAv, kAv2, kAv3, kLkl};
    return columns;
}

// Sant för talfälten: alla utom Stolpnr och LKL.
bool isNumberColumn(int column)
{
    return (column > kPole && column < kLkl) || column == kAv2 || column == kAv3 || column == kZFas2;
}

// Sant för koordinaterna N, E, Z mark och Z FAS2.
bool isCoordinateColumn(int column)
{
    return column == kNorth || column == kEast || column == kHeight || column == kZFas2;
}

// Fältets namn i meddelanden. Tom text utanför 0-10.
std::string columnName(int column)
{
    switch (column) {
    case kPole: return "Stolpnr";
    case kNorth: return "Koordinat N";
    case kEast: return "Koordinat E";
    case kHeight: return "Koordinat Z mark";
    case kSpan: return "Avstånd föregående";
    case kAh: return "Ah";
    case kAv: return "Av";
    case kLkl: return "LKL";
    case kAv2: return "Av Fas2";
    case kAv3: return "Av Fas3";
    case kZFas2: return "Koordinat Z FAS2";
    default: return std::string();
    }
}

// I efter har Av en fas, och de andra fälten heter som i columnName.
std::string afterColumnName(int column)
{
    return column == kAv ? std::string("Av Fas1") : columnName(column);
}

// LKL: delarna mellan radbrytningar och snedstreck, trimmade och utan tomma, med "/" emellan.
std::string normalizeLkl(std::string_view text)
{
    std::string out;
    std::string part;
    const auto flush = [&out, &part] {
        const std::string t = tabletext::trimmed(part);
        if (!t.empty()) {
            if (!out.empty())
                out += '/';
            out += t;
        }
        part.clear();
    };
    for (const char ch : text) {
        if (ch == char{10} || ch == char{13} || ch == '/')
            flush();
        else
            part += ch;
    }
    flush();
    return out;
}

// Fältet 0-10, för läsning. Utanför 0-10 ges ett tomt fält.
const std::string& field(const PoleRow& row, int column)
{
    switch (column) {
    case kPole: return row.pole;
    case kAv: return row.av;
    case kAh: return row.ah;
    case kSpan: return row.spanM;
    case kNorth: return row.north;
    case kEast: return row.east;
    case kHeight: return row.height;
    case kLkl: return row.lkl;
    case kAv2: return row.av2;
    case kAv3: return row.av3;
    case kZFas2: return row.zFas2;
    default: return kNoField;
    }
}

// Fältet 0-10, för skrivning. Anroparen ska ha kontrollerat fältet; utanför 0-10 ges Stolpnr.
std::string& field(PoleRow& row, int column)
{
    switch (column) {
    case kAv: return row.av;
    case kAh: return row.ah;
    case kSpan: return row.spanM;
    case kNorth: return row.north;
    case kEast: return row.east;
    case kHeight: return row.height;
    case kLkl: return row.lkl;
    case kAv2: return row.av2;
    case kAv3: return row.av3;
    case kZFas2: return row.zFas2;
    default: return row.pole;
    }
}

// Texten som den lagras: text trimmas och tal blir kanonisk decimaltext.
std::optional<std::string> acceptField(int column, std::string_view text)
{
    if (column < kPole || column >= kFieldCount)
        return std::nullopt;
    if (isNumberColumn(column))
        return tabletext::normalizeDecimal(text);
    if (column == kLkl)
        return normalizeLkl(text);
    return tabletext::trimmed(text);
}

// Cellens text i tabellen, med gruppering när kGroupThousands är på.
std::string displayText(const PoleRow& row, int column)
{
    return shownText(row, column, kGroupThousands);
}

// Cellens text i urklippet, alltid utan gruppering.
std::string copyText(const PoleRow& row, int column)
{
    return shownText(row, column, false);
}

// Talet för beräkningar. Tomt för tom cell, textkolumn eller ogiltig text.
std::optional<double> numberValue(const PoleRow& row, int column)
{
    if (!isNumberColumn(column))
        return std::nullopt;
    return tabletext::parseDecimal(field(row, column));
}

// Sant när alla elva fält är tomma. Radens id är inget fält och räknas inte.
bool isEmptyRow(const PoleRow& row)
{
    for (int c = 0; c < kFieldCount; ++c)
        if (!field(row, c).empty())
            return false;
    return true;
}

// Första talfältet vars text inte är tom eller kanonisk decimaltext.
std::optional<int> firstInvalidColumn(const PoleRow& row)
{
    for (int c = kPole + 1; c < kFieldCount; ++c) {
        if (!isNumberColumn(c))
            continue;
        const std::string& value = field(row, c);
        if (value.empty())
            continue;
        const auto canonical = tabletext::normalizeDecimal(value);
        if (!canonical || *canonical != value)
            return c;
    }
    return std::nullopt;
}

// Skriver ändringarna i ordning. Rader bortom slutet läggs till som tomma rader med id 0, och
// id:t i en befintlig rad står kvar. En ändring av Koordinat Z mark gör värdet manuellt, så
// markeringen att det hämtats från PoleMate tas bort.
void applyEdits(std::vector<PoleRow>& rows, const std::vector<Edit>& edits)
{
    for (const Edit& edit : edits) {
        if (edit.row < 0 || edit.column < kPole || edit.column >= kFieldCount)
            continue;
        if (static_cast<std::size_t>(edit.row) >= rows.size())
            rows.resize(static_cast<std::size_t>(edit.row) + 1);
        PoleRow& row = rows[static_cast<std::size_t>(edit.row)];
        field(row, edit.column) = edit.text;
        if (edit.column == kHeight)
            row.zMarkPoleMate = false;
    }
}

// Tar bort helt tomma rader sist i listan.
void trimTrailingEmptyRows(std::vector<PoleRow>& rows)
{
    while (!rows.empty() && isEmptyRow(rows.back()))
        rows.pop_back();
}

// Raderna som sparas: tomma rader mitt i behålls, tomma rader sist tas bort. Id:na följer med.
std::vector<PoleRow> rowsToSave(const std::vector<PoleRow>& rows)
{
    std::vector<PoleRow> out = rows;
    trimTrailingEmptyRows(out);
    return out;
}

// Höjden över mark i mm: skillnaden Z FAS2 − Z mark flyttas tre steg (m till mm) och rundas
// till hela mm, allt exakt på decimaltexten.
std::optional<std::string> zFas2AboveGroundMm(const PoleRow& row)
{
    const auto difference = tabletext::subtractDecimalText(row.zFas2, row.height);
    if (!difference)
        return std::nullopt;
    std::string mm = tabletext::roundDecimalText(tabletext::shiftDecimalText(*difference, 3), 0);
    if (mm.empty())
        return std::nullopt;
    return mm;
}

// Tooltipen: höjden i mm med hårt mellanslag mellan tretalen och " mm" efter, tom när höjden saknas.
std::string zFas2AboveGroundText(const PoleRow& row)
{
    const auto mm = zFas2AboveGroundMm(row);
    if (!mm)
        return std::string();
    return tabletext::formatDecimalText(*mm, ',', true) + " mm";
}

// Ger rader utan id (<= 0) och senare dubbletter nästa lediga id, högsta id + 1, i tabellens
// ordning. Rader med ett giltigt och unikt id lämnas orörda.
void assignRowIds(std::vector<PoleRow>& rows)
{
    std::int64_t highest = 0;
    for (const PoleRow& row : rows)
        highest = std::max(highest, row.id);
    std::set<std::int64_t> seen;
    for (PoleRow& row : rows) {
        if (row.id <= 0 || !seen.insert(row.id).second) {
            row.id = ++highest;
            seen.insert(row.id);
        }
    }
}

} // namespace kalkyl::poletable
