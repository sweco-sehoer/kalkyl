#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "clashCalc/clash_calc.h"
#include "clashCalc/clash_input.h"

namespace kalkyl::clashsceneview {

// En punkt i scenen i meter: x öster, y norr och z upp, med stolpe 1:s FAS2 i origo.
// clashCalc räknar i N, E, Z, och scenen byter plats på de två första.
using ScenePoint = std::array<double, 3>;

// Vad 3D-fliken visar: alla lastfall, linorna i ett av de två minsta avstånden eller ett enda lastfall.
// Valet ger scenen sin lista med linjer, och rutorna i fönstret är ett SceneChoice.
enum class SceneView { AllCases, PhaseTop, PhasePhase, LoadCase };
struct SceneChoice {
    SceneView view = SceneView::AllCases;
    std::optional<clashcalc::Stage> stage;   // tomt = Ei och Ep
    std::optional<clashcalc::Wind> wind;     // tomt = båda vindarna
    int caseNo = 7;                          // bara LoadCase
    bool otherWires = true;                  // viloläget dämpat, inte AllCases
    int samples = 64;
};

// Linjens slag och styrka. Styrkan ger bredd och alfa på skärmen (avsnitt 3 i planen).
enum class SceneRole { Wire, Chain, Pole, Ground, Minimum, Wind };
enum class SceneTone { Strong, Normal, All, Dim };

// En linje i scenen. info är texten när man pekar på den, och tom för stolpar, mark och pil.
// Linbågens punkter är alltid de som clashCalc räknar med (wireCurve), aldrig egna.
struct SceneLine {
    std::vector<ScenePoint> points;
    SceneRole role = SceneRole::Wire;
    SceneTone tone = SceneTone::Normal;
    std::optional<clashcalc::Wire> wire;
    int sub = 0;
    int caseNo = 0;
    std::optional<clashcalc::Stage> stage;
    std::optional<clashcalc::Wind> wind;     // tomt = utan vind
    std::string info;
};
struct SceneMarker { ScenePoint at{}; std::optional<clashcalc::Wire> wire; };
struct SceneLabel { ScenePoint at{}; std::string text; };

// Ett minsta avstånd: de två punkterna som clashCalc ger (Closest::pointA och pointB), avståndet
// och texterna för etiketten och för pekaren.
struct SceneMinimum {
    bool phaseTop = false;
    std::array<ScenePoint, 2> ends{};
    double distanceM = 0;
    std::string text;                        // "Fas–topp 5,234 m"
    std::string info;                        // linor, delledare, lastfall, stadier, vind och Case
};

// Hela scenen för ett spann och ett val, ren data utan fönster: linjerna, markörerna, etiketterna,
// marken, de minsta avstånden, bildtexten och lådan och spannets mått som kameran behöver.
struct Scene {
    std::vector<SceneLine> lines;
    std::vector<SceneMarker> markers;
    std::vector<SceneLabel> labels;
    std::vector<ScenePoint> ground;          // markremsan, tom utan mark
    std::vector<SceneMinimum> minimums;
    std::string caption;                     // raden under vyn
    int wireCount = 0;                       // antalet linbågar utan viloläget
    ScenePoint boundsMin{};
    ScenePoint boundsMax{};
    ScenePoint spanMid{};
    double spanLengthM = 0;
    double spanBearingDeg = 0;               // 0 = norr, medurs
};

// Bygger scenen ur indatat, resultatet och det valda. info får vara nullptr (då saknas marken och
// stolparnas typ). Allt som ritas kommer ur clashCalc: wireCurve, chainPoints och Closest.
Scene buildScene(const clashcalc::SpanInput& in, const clashcalc::SpanResult& result,
                 const clashcalc::SpanInfo* info, const SceneChoice& choice);

// Valet för Ett lastfall: minsta avståndet med minst marginal (avstånd / krav), linan a.
SceneChoice loadCaseChoice(const clashcalc::SpanResult& result);

// Kamerans lägen (avsnitt 6.6) och kameran som ett läge ger. Tomt för PhaseTop och PhasePhase när
// spannet saknar det minsta avståndet.
enum class ScenePreset { Overview, AlongSpan, Side, Top, PhaseTop, PhasePhase };
struct SceneCamera { ScenePoint target{}; double distance = 0; float azimuthDeg = 0; float elevationDeg = 0; };
std::optional<SceneCamera> sceneCamera(const Scene& scene, const clashcalc::SpanResult& result,
                                       const clashcalc::SpanInput& in, ScenePreset preset);

// Färgen (r, g, b, a) enligt avsnitt 3: linans färg, kedjor, stolpar, mark, minsta avstånd och pil,
// med alfa efter styrkan.
std::array<std::uint8_t, 4> sceneColor(SceneRole role, SceneTone tone, std::optional<clashcalc::Wire> wire);

} // namespace kalkyl::clashsceneview
