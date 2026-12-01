#pragma once
#include <string>
#include <vector>

#include "lineCalc/line_calc.h"

// Intern header för libs/lineCalc: det som line_calc.cpp, staged_calc.cpp och clash_cases.cpp delar.
// Den ingår inte i bibliotekets API och inkluderas inte utanför katalogen.
namespace kalkyl::linecalc::detail {

// Excels egenheter som flaggor, en per avvikelse i planen 4.2. rulesFor(CalcMode::New)
// ger alla false. När läget Excel tas bort försvinner strukturen och grenarna den styr.
struct ModeRules {
    bool excelWindRows = false;          // D2: L läses som arkets rad
    bool manualRefZero = false;          // D3: L till manuell last ger R = 0
    bool lastEivModulus = false;         // D1: E4 från sista Ei-lastfallet med Eiv
    bool emptyTranspositionEiv = false;  // D4: Eiv med temperatur 0 och last 0
    bool eivWhenEpEqualsEi = false;      // D5: Eiv också i Ep när Ep == Ei
    bool sheetPi = false;                // D10: arkets pi (O10) i stället för exakt pi
};

// Reglerna för ett läge. Läget New har inga av Excels egenheter.
inline ModeRules rulesFor(CalcMode mode)
{
    ModeRules r;
    if (mode == CalcMode::Excel) {
        r.excelWindRows = true;
        r.manualRefZero = true;
        r.lastEivModulus = true;
        r.emptyTranspositionEiv = true;
        r.eivWhenEpEqualsEi = true;
        r.sheetPi = true;
    }
    return r;
}

// Talet med en decimal, för texterna till användaren.
std::string num(double v);

// Lastfallens ID som text, skilda med komma och mellanslag.
std::string joinIds(const std::vector<int>& ids);

// En upplysning med slag, lastfall, fält och text.
LineIssue makeIssue(LineIssueKind kind, int caseId, LineField field, std::string message);

// Sant om upplysningen hindrar ett resultat (Missing eller Error).
bool blocks(const LineIssue& issue);

// Kontrollerar ett tal som ska vara ändligt. Svarar true när det är det, annars läggs
// upplysningen "Ogiltigt tal." till.
bool requireFinite(std::vector<LineIssue>& issues, double v, int caseId, LineField field);

// Kontrollerar ett tal som ska vara ändligt och 0 eller större.
void requireNonNegative(std::vector<LineIssue>& issues, double v, int caseId, LineField field);

// Kontrollerar ett tal som ska vara ändligt och större än 0.
void requirePositive(std::vector<LineIssue>& issues, double v, int caseId, LineField field);

} // namespace kalkyl::linecalc::detail
