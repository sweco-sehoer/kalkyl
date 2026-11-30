#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kalkyl::tabletext {

// Ett tal ur text som användaren skrivit eller klistrat in. Decimalkomma eller decimalpunkt,
// mellanslag (också hårt mellanslag U+00A0 och smalt U+202F) som tusentalsavgränsare, valfritt
// plus- eller minustecken (också U+2212) och exponent. Tomt, otolkbart, både komma och punkt,
// eller ett tal som inte är ändligt ger tomt svar.
std::optional<double> parseDecimal(std::string_view text);

// Talet i fast form utan exponent. decimals -1 = kortaste form som läses tillbaka exakt,
// annars så många decimaler (avrundat). separator ',' för visning och urklipp, '.' för
// DataGrids kanoniska celltext. -0 skrivs som 0.
std::string formatDecimal(double value, int decimals = -1, char separator = ',');

// Ett tal ur inmatad eller inklistrad text som kanonisk decimaltext: valfritt minustecken,
// heltalssiffror utan inledande nollor och punkt följd av decimalerna exakt som de skrevs.
// Komma eller punkt (högst ett totalt), blanksteg (också U+00A0 och U+202F) som
// tusentalsavgränsare, + och U+2212 tillåtna, ingen exponent. Tomt eller bara blanktecken ger ""
// (tom cell); text som inte är ett tal ger tomt svar.
std::optional<std::string> normalizeDecimal(std::string_view text);

// Kanonisk decimaltext för visning och urklipp: punkten byts mot separator. Med group
// grupperas heltalsdelen i tretal med hårt mellanslag (U+00A0); decimalerna grupperas aldrig.
std::string formatDecimalText(std::string_view canonical, char separator = ',', bool group = false);

// Exakt a − b av två kanoniska decimaltexter (normalizeDecimal), räknat på siffrorna utan väg via
// double. Svaret är kanonisk decimaltext med lika många decimaler som det av talen som har flest
// ("68.133" − "45.123" ger "23.010") och utan minustecken på noll. Tomt svar när något av talen är
// tom text eller inte är kanonisk decimaltext.
std::optional<std::string> subtractDecimalText(std::string_view a, std::string_view b);

// Kanonisk decimaltext gånger 10^power, power >= 0: decimalpunkten flyttas power steg åt höger, och
// nollor fylls på där siffror saknas ("23.0105" och 3 ger "23010.5", "0.5" och 3 ger "500",
// "-0.0004" och 3 ger "-0.4"). Svaret är kanonisk decimaltext. Tom text, power < 0 eller text som
// inte är kanonisk ger tom text.
std::string shiftDecimalText(std::string_view canonical, int power);

// Kanonisk decimaltext avrundad till decimals decimaler (>= 0), halvt bort från noll, exakt på
// siffrorna. Svaret är kanonisk decimaltext med exakt decimals decimaler och utan minustecken på
// noll ("23010.5" och 0 ger "23011", "-0.4" och 0 ger "0", "1.2" och 3 ger "1.200"). Tom text,
// decimals < 0 eller text som inte är kanonisk ger tom text.
std::string roundDecimalText(std::string_view canonical, int decimals);

// Texten utan ASCII-blanktecken (mellanslag, tabb, CR och LF) i början och slutet.
std::string trimmed(std::string_view text);

// Tabbseparerad text till rader och fält. Rader skiljs av LF eller CRLF, fält av tabb.
// En avslutande tom rad tas bort. Ett fält inom citattecken (Excel) får dem borttagna, och
// två citattecken i rad blir ett; där får fältet innehålla tabb och radbrytning.
std::vector<std::vector<std::string>> parseTsv(std::string_view text);

// Rader och fält till tabbseparerad text: tabb mellan fält, LF efter varje rad (som Excel).
// Ett fält med tabb, radbrytning eller citattecken skrivs inom citattecken.
std::string formatTsv(const std::vector<std::vector<std::string>>& rows);

// Var ett inklistrat block hamnar: från ankarcellen åt höger och nedåt. Fält som hamnar i
// kolumn >= columnCount ignoreras. rowsNeeded = anchorRow + antalet rader i blocket.
struct PasteCell { int row = 0; int column = 0; std::string text; };
struct PastePlan { std::vector<PasteCell> cells; int rowsNeeded = 0; };
PastePlan planPaste(int anchorRow, int anchorColumn, int columnCount,
                    const std::vector<std::vector<std::string>>& block);

} // namespace kalkyl::tabletext
