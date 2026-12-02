#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>

#include "lineCalc/line_calc.h"

namespace kalkyl::clashcalc {

using linecalc::CalcMode;

inline constexpr int kCaseCount = 23;                 // lastfall per stadium
inline constexpr int kPointCount = 20;                // punkter per lina och spann i läget Excel
inline constexpr double kChainWindWidthM = 0.32;      // kedjans bredd för vindlasten i läget Ny (7.6)
inline constexpr double kExactToleranceM = 1e-6;      // toleransen för det exakta avståndet i läget Ny (7.7)
inline constexpr double kDefaultLineHeightM = 25.0;   // linhöjden när Linhöjder saknar värdet

enum class Chain { Suspension, Tension };                 // Häng, Spänn
enum class Bundle { Simplex, Duplex, Triplex };           // Dokumentationens Singel, Duplex, Triplex
enum class Wire { Phase1, Phase2, Phase3, Top1, Top2 };   // arkets linaID 1-5
enum class Wind { Left, Right };                          // Left = "Vänster vind (→)", TECKEN +1
enum class Stage { Ei, Ep };

// Ett läge relativt FAS2:s kedjeinfästning: x längs bisektrisen, plus åt höger i tabellens
// riktning, och z uppåt, i meter.
struct Offset {
    double xM = 0;
    double zM = 0;
    bool operator==(const Offset&) const = default;
};

// En stolpe i spannet, med allt som beräkningen läser.
struct PoleInput {
    std::string label;                  // Stolpnr som det står, eller "rad n"
    double northM = 0;                  // Koordinat N (FAS2)
    double eastM = 0;                   // Koordinat E (FAS2)
    double zFas2M = 0;                  // Koordinat Z FAS2
    double bisectorGon = 0;             // bisektrisens bäring, gon, 0 = norr, medurs
    double breakAngleGon = 0;           // Brytvinkel, plus = höger
    double ahM = 0;
    std::array<double, 3> avM{};        // Av Fas1-3, viktspannet vid max temp
    double topAvM = 0;                  // av för topplinorna: Excel Av Fas2, Ny topplinans Av eller Av Fas2
    Chain chain = Chain::Suspension;
    std::array<double, 3> chainLengthM{};
    std::array<double, 3> chainWeightKg{};
    double extraWeightKg = 0;           // tillsatsvikt, bara faserna
    double topHolderLengthM = 0;        // topplinehållarens längd (arkets AD47), per stolpe
    double topHolderWeightKg = 0;       // topplinehållarens vikt (arkets AD50), per stolpe
    bool sameSwingAsConductor = false;  // hängkedjan har linans utslag (raklinjestolpe), per stolpe
    Offset phase1;
    Offset phase3;
    std::optional<Offset> top1;
    std::optional<Offset> top2;
};

// Det beräkningen läser ur linberäkningen för ett lastfall.
struct CaseLoad {
    double iceNPerM = 0;     // I
    double windNPerM = 0;    // QWc
    double windFactor = 0;   // M, lastfallets vindlastfaktor
    double sagM = 0;         // b, nedhäng vertikal projektion vid aₙ
    double forceN = 0;       // F
    double mall = 0;
};

// En linas lastfallstabell i Ei och Ep, egentyngden, aₙ, mallen vid stakningstemperaturen och
// spannets vindtryck q (för kedjans vindlast i läget Ny).
struct LineLoads {
    double selfWeightNPerM = 0;     // qe
    double normalSpanM = 0;         // aₙ
    double stakingMall = 0;         // J7/V7
    double windPressureNPerM2 = 0;  // q
    std::array<CaseLoad, kCaseCount> ei{};
    std::array<CaseLoad, kCaseCount> ep{};
};

// Det gemensamma indatat.
struct Settings {
    CalcMode mode = CalcMode::New;
    double voltageKv = 0;               // Um
    Bundle bundle = Bundle::Simplex;
    double bundleHorizontalM = 0;       // AG51
    double bundleVerticalM = 0;         // AG55
    double gravity = 9.81;              // O12
    double pi = 3.1416;                 // O11, bara läget Excel
};

// Ett spann: stolpe 1 är den övre raden i tabellen. top1 (topplina vänster) och top2 (topplina
// höger, eller samma tabell som top1 när höger är Samma) är tomma utan topplina.
struct SpanInput {
    Settings settings;
    PoleInput pole1;
    PoleInput pole2;
    LineLoads phase;
    std::optional<LineLoads> top1;
    std::optional<LineLoads> top2;
};

// Kraven, 0.007 * Um och 0.006 * Um som i arket.
double requiredPhasePhaseM(double voltageKv);
double requiredPhaseTopM(double voltageKv);

// Ett minsta avstånd: värdet, linorna, lastfallens namn och nummer för a och b, delledarna, fallet,
// vinden, stadierna och punkterna (N, E, Z). caseA är caseName(loadCaseA), likadant för b.
struct Closest {
    double distanceM = 0;
    Wire a = Wire::Phase1;
    Wire b = Wire::Phase2;
    std::string caseA;
    std::string caseB;
    int caseNo = 1;
    Wind wind = Wind::Left;
    Stage stageA = Stage::Ei;
    Stage stageB = Stage::Ei;
    std::array<double, 3> pointA{};
    std::array<double, 3> pointB{};
    int loadCaseA = 1;   // lastfall nr 1-23 för linan a (caseA == caseName(loadCaseA))
    int loadCaseB = 1;   // lastfall nr 1-23 för linan b
    int subA = 0;        // delledaren på a (0-2)
    int subB = 0;        // delledaren på b
};

// En cell i resultattabellen: Case 1 och, när det räknades, Case 2.
struct TableCell {
    std::optional<double> case1;
    std::optional<double> case2;
};

// En rad i resultattabellen (arkets rad 7-18): paret och cellerna, [vind][FALL 1-8].
struct PairRow {
    Wire a = Wire::Phase1;
    Wire b = Wire::Top1;
    std::array<std::array<TableCell, 8>, 2> cells{};
};

struct SpanResult {
    double spanLengthM = 0;             // vågrätt mellan FAS2:s kedjeinfästningar
    double heightDifferenceM = 0;       // Z FAS2 stolpe 2 − stolpe 1
    std::array<double, 2> bisectorGon{};
    std::vector<PairRow> rows;          // arkets ordning; par med en topplina som saknas utelämnas
    Closest phasePhase;
    std::optional<Closest> phaseTop;    // tom utan topplina
    double requiredPhasePhaseM = 0;
    double requiredPhaseTopM = 0;
    bool phasePhaseOk = false;
    std::optional<bool> phaseTopOk;
    bool ok = false;                    // phasePhaseOk och phaseTopOk när den finns
};

enum class IssueKind { Missing, Error };
struct Issue {
    IssueKind kind = IssueKind::Error;
    std::string message;
};
struct SpanCalculation {
    std::optional<SpanResult> result;
    std::vector<Issue> issues;
};

// Sammanslagningen för ett spann (avsnitt 3.5-3.7) i settings.mode med avstegen och modellerna i 7.
// Ren och kastar inte. Missing och Error ger inget resultat.
SpanCalculation calculateSpan(const SpanInput& input);

// Namnet på lastfall nr 1-23 ("101-G" … "211-D") och linans namn ("FAS1" … "TOPP2").
std::string caseName(int caseNo);
std::string wireName(Wire wire);

} // namespace kalkyl::clashcalc
