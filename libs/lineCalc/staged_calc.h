#pragma once
#include <cstddef>
#include <optional>
#include <vector>

#include "lineCalc/line_calc.h"

namespace kalkyl::linecalc {

// En last i ett stadium: temperaturen och tilläggslasterna, färdigräknade av anroparen
// (Linberäkningens laster eller sammanslagningens).
struct StageLoad {
    double tempC = 0;
    double iceNPerM = 0;    // I
    double windNPerM = 0;   // Qwc
};

// Motorn i arket Linberäkning (planen 2026-11-25_Linberakning avsnitt 3): Ei-stadiet med Eiv,
// transponeringen och Ep-stadiet för en lina, i mode med ModeRules (D1, D4-D6, D10). ei och ep räknas
// i listornas ordning. I läget Excel räknas D1 och D4 på listorna som de är: D4:s tomma lastfall är
// platsen efter den sista i ei (0 °C, ingen tilläggslast).
struct StagedInput {
    CalcMode mode = CalcMode::New;
    conductor::Conductor conductor;
    double normalSpanM = 0;
    double tensionMpa = 0;                 // sigma0 vid refTempC utan tilläggslast
    double refTempC = 0;
    double pi = 3.1416;                    // bara läget Excel (D10)
    double maxUtilizationPercent = 55;
    std::vector<StageLoad> ei;
    std::size_t transpositionIndex = 0;    // plats i ei
    std::vector<StageLoad> ep;
};

// Svaret: ett LoadCaseResult per last (id = plats + 1, stage satt; heightM, pressureNPerM2 och
// iceEquivalentMm tomma) och transponeringens mellanvärden.
struct StagedResult {
    std::vector<LoadCaseResult> ei;
    std::vector<LoadCaseResult> ep;
    double k1 = 0;
    double unloadedTranspositionStressMpa = 0;
    int transpositionEivIndex = -1;        // platsen i ei som gav E4; -1 = Ei eller D4
    double transpositionModulusMpa = 0;
    double transpositionStressMpa = 0;
    double epReferenceStressMpa = 0;
    double epReferenceTempC = 0;
};

// Upplysningarnas caseId: 0 för hela beräkningen, plats + 1 i ei, och ei.size() + plats + 1 i ep.
struct StagedCalculation {
    std::optional<StagedResult> result;
    std::vector<LineIssue> issues;
};

// Räknar motorn. Ren och kastar inte. calculateLine är lasterna följda av calculateStaged.
StagedCalculation calculateStaged(const StagedInput& input);

} // namespace kalkyl::linecalc
