#pragma once
#include <array>
#include <optional>

#include "clashCalc/clash_calc.h"

namespace kalkyl::clashcalc {

// Bisektrisens bäring vid stolpe 1 och 2 i gon. Ny: θ + 100 − β₁/2 och θ + 100 + β₂/2, normerat till
// [0, 400). Excel: calcBaring (rad 9773-10110) med π = 3,1415, kvadrantgrenarna och arkets omräkning.
std::array<double, 2> bisectorBearings(CalcMode mode, double north1, double east1, double beta1Gon,
                                       double north2, double east2, double beta2Gon);

// Isolatorutslaget (ark 6) för linan wire vid stolpe pole (0 eller 1) i ett lastfall: H, V, kedjans
// kraft, vinkeln i gon, av för lastfallet och kedjans vindlast W (0 i läget Excel, 7.6).
struct Swing {
    double horizontalN = 0;
    double verticalN = 0;
    double chainForceN = 0;
    double angleGon = 0;
    double avM = 0;
    double chainWindN = 0;
};
Swing chainSwing(const SpanInput& in, int pole, Wire wire, Stage stage, int caseNo, Wind wind);

// Linans utsvängning i gon (ark 7 kolumn Q) och punkterna för delledaren sub (0-2) i läget Excel.
double conductorSwingGon(const SpanInput& in, Wire wire, Stage stage, int caseNo);
std::array<std::array<double, 3>, kPointCount> wirePoints(const SpanInput& in, Wire wire, int sub,
                                                          Stage stage, int caseNo, Wind wind);

// En linbåge: P(u) = start + u·chord + u·(1 − u)·bow för u i [0, 1], i N, E, Z relativt origin.
struct Arc {
    std::array<double, 3> start{};
    std::array<double, 3> chord{};
    std::array<double, 3> bow{};
};
Arc wireArc(const SpanInput& in, Wire wire, int sub, Stage stage, int caseNo, Wind wind);

// Minsta avståndet mellan två bågar med gren och gräns (7.7): svaret ligger i [sant, sant + tolerans],
// med parametrarna för de närmaste punkterna. Tomt svar när taket på rutor nås.
struct ArcDistance {
    double distanceM = 0;
    double u = 0;
    double v = 0;
};
std::optional<ArcDistance> arcDistance(const Arc& a, const Arc& b, double toleranceM = kExactToleranceM);

// Minsta avståndet mellan två sträckor i 3D (också parallella), med parametrarna i [0, 1].
ArcDistance segmentDistance(const std::array<double, 3>& p0, const std::array<double, 3>& p1,
                            const std::array<double, 3>& q0, const std::array<double, 3>& q1);

} // namespace kalkyl::clashcalc
