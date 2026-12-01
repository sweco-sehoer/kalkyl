#pragma once
#include <array>
#include <optional>
#include <string_view>
#include <vector>

#include "conductor/conductor.h"
#include "lineCalc/line_calc.h"

namespace kalkyl::linecalc {

inline constexpr int kClashCaseCount = 23;

// Ett av sammanslagningens lastfall (Modul2 lastfallsamman_160421): namnet, islastfaktorn (L, som
// skalar istjockleken) och vindlastfaktorn (M). Nr 1, 101-G, har lasten i 107-B lagd lodrätt.
struct ClashCase {
    std::string_view name;
    double iceFactor = 0;
    double windFactor = 0;
};
const std::array<ClashCase, kClashCaseCount>& clashCases();

// Indata för en lina i sammanslagningen: arkets J2-J19 och O3-O17 för lina 1 (V och AA för lina 2).
struct ClashLineInput {
    CalcMode mode = CalcMode::New;
    std::optional<conductor::Conductor> conductor;   // J2, J9-J19
    std::optional<double> normalSpanM;               // J3
    std::optional<double> tensionMpa;                // J4
    double refTempC = 0;                             // J5
    double stakingTempC = 50;                        // J6, Excel avrundar till heltal (E3)
    double lineHeightM = 25;                         // O3
    double normalWindNPerM2 = 500;                   // O4
    double refHeightM = 25;                          // O5
    double pressureGradientNPerM3 = 6;               // O6
    double maxUtilizationPercent = 55;               // O7
    double iceThicknessMm = 18;                      // O9
    double iceDensityKgM3 = 917.4;                   // O10
    double pi = 3.1416;                              // O11, bara läget Excel
    double gravity = 9.81;                           // O12
    double gustFactor = 1;                           // O13, Gq
    double resonanceFactor = 0.5;                    // O14, Gc
    double minIceNPerM = 20;                         // O15
    double dragFactor = 1;                           // O16, Cc
    int transpositionCase = 1;                       // O17, lastfall 1-23
};

// Svaret: de 23 lastfallen i Ei och Ep (arkets N-T respektive U-AA), mallen vid
// stakningstemperaturen (J7) och vindtrycket q = (O4 + O6·(max(O3, O5) − O5))·Gq·Gc·Cc.
struct ClashLineResult {
    std::array<LoadCaseResult, kClashCaseCount> ei{};
    std::array<LoadCaseResult, kClashCaseCount> ep{};
    double stakingMall = 0;
    double windPressureNPerM2 = 0;
};
struct ClashLineCalculation {
    std::optional<ClashLineResult> result;
    std::vector<LineIssue> issues;
};

// Räknar en lina i sammanslagningen (3.4). Läget Excel räknar som makrot: 48 lastfall i Ei och Ep
// (de 23, stakningstemperaturen som nr 24 och 24 tomma vid 0 °C), stakningstemperaturen avrundad
// till heltal och π ur input. Läget Ny: de 23 och stakningsfallet, exakt π, D1-D6 rättade.
ClashLineCalculation calculateClashLine(const ClashLineInput& input);

} // namespace kalkyl::linecalc
