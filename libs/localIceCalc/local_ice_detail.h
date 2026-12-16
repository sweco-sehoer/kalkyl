// Detaljerna i beräkningen som testerna använder: VBA:s heltal, längdändringen, linkraften i ett
// tillstånd och linkraften med fasta ändar.
#pragma once
#include "localIceCalc/local_ice_calc.h"

namespace kalkyl::localicecalc::detail {

// VBA:s tilldelning till Integer: halvvägs till jämnt. Tomt svar utanför -32768..32767.
std::optional<int> vbaInteger(double value);
// Spannets längdändring x0 från (h0N, q0) till (hN, q) för ett spann spanM m (planen 3.5 och 5.5).
// Beräkningen anropar den med q0 = qe.
double slackChange(double spanM, double q0NPerM, double qNPerM, double h0N, double hN, double eaN);
// Linkraften i Ep vid tempC med lasten q, från (sigma_p0, T_tr) som rad 151-153 och TREDJEGRAD.
// Excel använder basis.pi, Ny exakt pi. Läget Excel använder den för YMax; testerna för H0 i S5 och S10.
double stateTensionN(const LineBasis& basis, double tempC, double qNPerM, CalcMode mode);
// Linkraften i isspannet med fasta ändar (slackChange = 0), övre gränsen i läget Ny (I3).
double fixedEndTensionN(double spanM, double q0NPerM, double q1NPerM, double h0N, double eaN);

}  // namespace kalkyl::localicecalc::detail
