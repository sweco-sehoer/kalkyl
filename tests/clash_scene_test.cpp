// Scenen i 3D (libs/clashSceneView/clash_scene.h) utan fönster, med syntetiska data: provet i
// clashcalc_sample.h med flyttade koordinater. Testet prövar att allt som ritas är beräkningens egna
// punkter (wireCurve, chainPoints och Closest), antalet linbågar, texterna, marken, vindpilen,
// kamerorna och färgerna, och skriver hur lång tid det tar att bygga alla 946 linbågar.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "clashCalc/clash_parts.h"
#include "clashSceneView/clash_scene.h"
#include "clashcalc_sample.h"

using namespace kalkyl::clashsceneview;
namespace cc = kalkyl::clashcalc;

namespace {

int g_failures = 0;

// Räknar ett misslyckande och skriver var det hände.
void report(bool ok, const char* expr, const char* file, int line) {
    if (ok) return;
    ++g_failures;
    std::printf("FEL %s:%d: %s\n", file, line, expr);
}
#define CHECK(...) report(static_cast<bool>(__VA_ARGS__), #__VA_ARGS__, __FILE__, __LINE__)

// Provspannet i läget mode med stolparna flyttade: stolpe 1 i (1000, 1000) och stolpe 2 length meter bort
// i riktningen bearingDeg. Brytvinklarna är 0, så bisektrisen är spannets högra normal.
cc::SpanInput spanAt(cc::CalcMode mode, double bearingDeg, double length = 300.0) {
    cc::SpanInput in = cc::sampleInput(mode);
    const double rad = bearingDeg * 3.14159265358979323846 / 180.0;
    in.pole1.northM = 1000;
    in.pole1.eastM = 1000;
    in.pole2.northM = 1000 + length * std::cos(rad);
    in.pole2.eastM = 1000 + length * std::sin(rad);
    in.pole1.breakAngleGon = 0;
    in.pole2.breakAngleGon = 0;
    const auto b = cc::bisectorBearings(mode, in.pole1.northM, in.pole1.eastM, 0, in.pole2.northM, in.pole2.eastM, 0);
    in.pole1.bisectorGon = b[0];
    in.pole2.bisectorGon = b[1];
    return in;
}

// Räknar spannet och ger resultatet. Stoppar testet om det inte går att räkna.
cc::SpanResult calc(const cc::SpanInput& in) {
    const cc::SpanCalculation c = cc::calculateSpan(in);
    if (!c.result) {
        std::printf("FEL spannet gick inte att räkna\n");
        for (const auto& i : c.issues) std::printf("   %s\n", i.message.c_str());
        std::exit(1);
    }
    return *c.result;
}

// Lastfallets nummer ur namnet.
int caseNo(const char* name) {
    for (int i = 1; i <= cc::kCaseCount; ++i)
        if (cc::caseName(i) == name) return i;
    return 0;
}

// Scenens punkt ur clashCalcs N, E, Z: x = E - E1, y = N - N1, z = Z - Z1.
ScenePoint expected(const cc::SpanInput& in, const std::array<double, 3>& p) {
    return {p[1] - in.pole1.eastM, p[0] - in.pole1.northM, p[2] - in.pole1.zFas2M};
}

// Är två scenpunkter lika inom tol?
bool same(const ScenePoint& a, const ScenePoint& b, double tol = 1e-9) {
    return std::fabs(a[0] - b[0]) <= tol && std::fabs(a[1] - b[1]) <= tol && std::fabs(a[2] - b[2]) <= tol;
}

// Linbågen i scenen för lina, delledare, lastfall, stadium och vind (tomt = utan vind), eller nullptr.
const SceneLine* findArc(const Scene& s, cc::Wire w, int sub, int c, cc::Stage st, std::optional<cc::Wind> wind) {
    for (const SceneLine& l : s.lines)
        if (l.role == SceneRole::Wire && l.wire == w && l.sub == sub && l.caseNo == c && l.stage == st && l.wind == wind)
            return &l;
    return nullptr;
}

// Antalet linjer med rollen och styrkan.
int countLines(const Scene& s, SceneRole role) {
    return static_cast<int>(std::count_if(s.lines.begin(), s.lines.end(), [&](const SceneLine& l) { return l.role == role; }));
}
int countTone(const Scene& s, SceneRole role, SceneTone tone) {
    return static_cast<int>(std::count_if(s.lines.begin(), s.lines.end(),
                                          [&](const SceneLine& l) { return l.role == role && l.tone == tone; }));
}

// Kortaste avståndet från punkten p till linjen genom punkterna (sträcka för sträcka).
double distanceToPolyline(const ScenePoint& p, const std::vector<ScenePoint>& pts) {
    double best = 1e300;
    for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
        double ab[3], ap[3];
        double len2 = 0, dot = 0;
        for (int k = 0; k < 3; ++k) {
            ab[k] = pts[i + 1][static_cast<std::size_t>(k)] - pts[i][static_cast<std::size_t>(k)];
            ap[k] = p[static_cast<std::size_t>(k)] - pts[i][static_cast<std::size_t>(k)];
            len2 += ab[k] * ab[k];
            dot += ab[k] * ap[k];
        }
        const double t = len2 > 0 ? std::clamp(dot / len2, 0.0, 1.0) : 0.0;
        double d2 = 0;
        for (int k = 0; k < 3; ++k) {
            const double diff = ap[k] - t * ab[k];
            d2 += diff * diff;
        }
        best = std::min(best, std::sqrt(d2));
    }
    return best;
}

// Spannet norrut ger stolpe 2 på x = 0 och y > 0 med riktningen 0, österut ger 90 grader. Stolparna
// är linjerna med rollen Pole, och scenens x, y och z räknas från stolpe 1:s FAS2.
void testOrientation() {
    for (cc::CalcMode mode : {cc::CalcMode::New, cc::CalcMode::Excel}) {
        const cc::SpanInput north = spanAt(mode, 0);
        const Scene sn = buildScene(north, calc(north), nullptr, SceneChoice{});
        std::vector<const SceneLine*> poles;
        for (const SceneLine& l : sn.lines)
            if (l.role == SceneRole::Pole) poles.push_back(&l);
        CHECK(poles.size() == 2);
        if (poles.size() == 2) {
            CHECK(std::fabs(poles[0]->points[0][0]) < 1e-9 && std::fabs(poles[0]->points[0][1]) < 1e-9);
            CHECK(std::fabs(poles[1]->points[0][0]) < 1e-6 && poles[1]->points[0][1] > 299.9);
        }
        CHECK(std::fabs(sn.spanBearingDeg) < 1e-6 || std::fabs(sn.spanBearingDeg - 360) < 1e-6);
        CHECK(std::fabs(sn.spanLengthM - 300) < 1e-6);

        const cc::SpanInput east = spanAt(mode, 90);
        const Scene se = buildScene(east, calc(east), nullptr, SceneChoice{});
        CHECK(std::fabs(se.spanBearingDeg - 90) < 1e-6);
        std::vector<const SceneLine*> poles2;
        for (const SceneLine& l : se.lines)
            if (l.role == SceneRole::Pole) poles2.push_back(&l);
        CHECK(poles2.size() == 2 && poles2[1]->points[0][0] > 299.9 && std::fabs(poles2[1]->points[0][1]) < 1e-6);
        CHECK(poles2.size() == 2 && std::fabs(poles2[1]->points[1][2] - poles2[1]->points[0][2]) > 0);
    }
}

// Alla lastfall: 946 linbågar för triplex med två topplinor, var och en med en egen kombination av
// lina, delledare, lastfall, stadium och vind. Med bara Ep och höger vind 11 gånger 23.
void testAllCases(const cc::SpanInput& in, const cc::SpanResult& r) {
    const Scene s = buildScene(in, r, nullptr, SceneChoice{});
    CHECK(s.wireCount == 946);
    std::set<std::tuple<int, int, int, int, int>> seen;
    int arcs = 0;
    for (const SceneLine& l : s.lines) {
        if (l.role != SceneRole::Wire) continue;
        ++arcs;
        seen.insert({static_cast<int>(*l.wire), l.sub, l.caseNo, static_cast<int>(*l.stage), l.wind ? static_cast<int>(*l.wind) : -1});
    }
    CHECK(arcs == 946 && seen.size() == 946);
    CHECK(countTone(s, SceneRole::Wire, SceneTone::All) == 946);

    SceneChoice c;
    c.stage = cc::Stage::Ep;
    c.wind = cc::Wind::Right;
    const Scene one = buildScene(in, r, nullptr, c);
    CHECK(one.wireCount == 253);
    for (const SceneLine& l : one.lines)
        if (l.role == SceneRole::Wire) CHECK(*l.stage == cc::Stage::Ep && (!l.wind || *l.wind == cc::Wind::Right));
}

// Båda minsta avstånden finns i Alla lastfall, och deras ändar är Closests punkter minus origo.
void testMinimums(const cc::SpanInput& in, const cc::SpanResult& r) {
    const Scene s = buildScene(in, r, nullptr, SceneChoice{});
    CHECK(s.minimums.size() == 2 && r.phaseTop);
    if (s.minimums.size() != 2 || !r.phaseTop) return;
    CHECK(s.minimums[0].phaseTop && !s.minimums[1].phaseTop);
    CHECK(same(s.minimums[0].ends[0], expected(in, r.phaseTop->pointA)));
    CHECK(same(s.minimums[0].ends[1], expected(in, r.phaseTop->pointB)));
    CHECK(same(s.minimums[1].ends[0], expected(in, r.phasePhase.pointA)));
    CHECK(same(s.minimums[1].ends[1], expected(in, r.phasePhase.pointB)));
    CHECK(countLines(s, SceneRole::Minimum) == 2);
    CHECK(s.minimums[0].text.rfind("Fas–topp ", 0) == 0 && s.minimums[1].text.rfind("Fas–fas ", 0) == 0);
    CHECK(s.minimums[0].text.size() > 9 && s.minimums[0].text.find(',') != std::string::npos);
}

// Varje linbågs punkter är wireCurve för samma lina, delledare, lastfall, stadium och vind, och de minsta
// avståndens ändar ligger på linbågarna som ritas: exakt i läget Excel och inom 2 cm i läget Ny.
void testWireIsCalculation(const cc::SpanInput& in, const cc::SpanResult& r, double endTolerance) {
    SceneChoice choice;
    const Scene s = buildScene(in, r, nullptr, choice);
    int checked = 0;
    for (const SceneLine& l : s.lines) {
        if (l.role != SceneRole::Wire) continue;
        const auto curve = cc::wireCurve(in, *l.wire, l.sub, *l.stage, l.caseNo, l.wind.value_or(cc::Wind::Left), choice.samples);
        CHECK(curve.size() == l.points.size());
        for (std::size_t i = 0; i < curve.size() && i < l.points.size(); ++i) CHECK(same(l.points[i], expected(in, curve[i])));
        ++checked;
    }
    CHECK(checked == 946);

    // Minimumets punkt A och B ligger på linbågen som beräkningen pekar ut.
    auto check = [&](const cc::Closest& cl) {
        const auto windFor = [&](cc::Wire w, cc::Stage st, int c) {
            return cc::caseHasWind(in, w, st, c) ? std::optional<cc::Wind>(cl.wind) : std::nullopt;
        };
        const SceneLine* a = findArc(s, cl.a, cl.subA, cl.loadCaseA, cl.stageA, windFor(cl.a, cl.stageA, cl.loadCaseA));
        const SceneLine* b = findArc(s, cl.b, cl.subB, cl.loadCaseB, cl.stageB, windFor(cl.b, cl.stageB, cl.loadCaseB));
        CHECK(a != nullptr && b != nullptr);
        if (!a || !b) return;
        const double da = distanceToPolyline(expected(in, cl.pointA), a->points);
        const double db = distanceToPolyline(expected(in, cl.pointB), b->points);
        std::printf("   minsta avstånd %s: punkt A %.2e m och punkt B %.2e m från den ritade linan\n",
                    cc::wireName(cl.a).c_str(), da, db);
        CHECK(da <= endTolerance && db <= endTolerance);
    };
    if (r.phaseTop) check(*r.phaseTop);
    check(r.phasePhase);
}

// Minsta avstånd: parets linor är Strong i sina lastfall, övriga linor är Dim i 201-F Ep och borta när
// rutan är av.
void testPairViews(const cc::SpanInput& in, const cc::SpanResult& r) {
    for (SceneView v : {SceneView::PhaseTop, SceneView::PhasePhase}) {
        const cc::Closest cl = v == SceneView::PhaseTop ? *r.phaseTop : r.phasePhase;
        SceneChoice c;
        c.view = v;
        const Scene s = buildScene(in, r, nullptr, c);
        CHECK(s.minimums.size() == 1);
        // Parets linor med alla delledare.
        const int subsA = cc::subCount(in, cl.a), subsB = cc::subCount(in, cl.b);
        CHECK(countTone(s, SceneRole::Wire, SceneTone::Strong) == subsA + subsB);
        for (int sub = 0; sub < subsA; ++sub) {
            const SceneLine* l = findArc(s, cl.a, sub, cl.loadCaseA, cl.stageA,
                                         cc::caseHasWind(in, cl.a, cl.stageA, cl.loadCaseA) ? std::optional<cc::Wind>(cl.wind) : std::nullopt);
            CHECK(l != nullptr && l->tone == SceneTone::Strong);
        }
        // Övriga linor i viloläget, dämpade: 201-F, Ep, utan vind.
        const int rest = caseNo("201-F");
        int dim = 0;
        for (const SceneLine& l : s.lines) {
            if (l.role != SceneRole::Wire || l.tone != SceneTone::Dim) continue;
            ++dim;
            CHECK(l.caseNo == rest && *l.stage == cc::Stage::Ep && !l.wind && *l.wire != cl.a && *l.wire != cl.b);
        }
        // 11 delledare minus parets.
        CHECK(dim == 11 - subsA - subsB);
        CHECK(s.wireCount == subsA + subsB);
        // Varje fas utanför paret har en dämpad kedja i viloläget vid båda stolparna.
        for (cc::Wire w : {cc::Wire::Phase1, cc::Wire::Phase2, cc::Wire::Phase3}) {
            if (w == cl.a || w == cl.b) continue;
            for (int pole = 0; pole < 2; ++pole) {
                const cc::ChainPoints cp = cc::chainPoints(in, pole, w, cc::Stage::Ep, rest, cc::Wind::Left);
                const ScenePoint att = expected(in, cp.attachment), end = expected(in, cp.end);
                int chains = 0;
                for (const SceneLine& l : s.lines)
                    if (l.role == SceneRole::Chain && l.tone == SceneTone::Dim && l.wire == w && l.points.size() == 2 &&
                        same(l.points[0], att) && same(l.points[1], end))
                        ++chains;
                CHECK(chains == 1);
            }
        }

        c.otherWires = false;
        const Scene off = buildScene(in, r, nullptr, c);
        CHECK(countTone(off, SceneRole::Wire, SceneTone::Dim) == 0);
        CHECK(countTone(off, SceneRole::Wire, SceneTone::Strong) == subsA + subsB);
    }
}

// Ett lastfall: alla linor i rätt lastfall, stadium och vind, och loadCaseChoice väljer minsta avståndet
// med minst marginal mot sitt krav.
void testLoadCase(const cc::SpanInput& in, const cc::SpanResult& r) {
    SceneChoice c;
    c.view = SceneView::LoadCase;
    c.caseNo = caseNo("107-B");
    c.stage = cc::Stage::Ep;
    c.wind = cc::Wind::Right;
    const Scene s = buildScene(in, r, nullptr, c);
    CHECK(countTone(s, SceneRole::Wire, SceneTone::Normal) == 11);
    for (const SceneLine& l : s.lines) {
        if (l.role != SceneRole::Wire) continue;
        if (l.tone == SceneTone::Normal) CHECK(l.caseNo == c.caseNo && *l.stage == cc::Stage::Ep && l.wind == cc::Wind::Right);
        else CHECK(l.tone == SceneTone::Dim && l.caseNo == caseNo("201-F"));
    }
    CHECK(countTone(s, SceneRole::Wire, SceneTone::Dim) == 11);

    // 201-F: texten säger utan vind, och vilan ritas bara en gång (ingen dämpad dubblett).
    c.caseNo = caseNo("201-F");
    const Scene rest = buildScene(in, r, nullptr, c);
    CHECK(countTone(rest, SceneRole::Wire, SceneTone::Normal) == 11 && countTone(rest, SceneRole::Wire, SceneTone::Dim) == 0);
    for (const SceneLine& l : rest.lines)
        if (l.role == SceneRole::Wire) CHECK(!l.wind && l.info.find("utan vind") != std::string::npos);

    // Båda stadierna och båda vindarna: 20 lastfall med vind ger två linbågar per stadium.
    SceneChoice both;
    both.view = SceneView::LoadCase;
    both.caseNo = caseNo("107-B");
    const Scene all = buildScene(in, r, nullptr, both);
    CHECK(countTone(all, SceneRole::Wire, SceneTone::Normal) == 11 * 4);

    // loadCaseChoice: minst marginal (avstånd / krav), linan a.
    cc::SpanResult tight = r;
    tight.phaseTop->distanceM = tight.requiredPhaseTopM * 1.01;
    tight.phasePhase.distanceM = tight.requiredPhasePhaseM * 3;
    CHECK(loadCaseChoice(tight).view == SceneView::LoadCase);
    CHECK(loadCaseChoice(tight).caseNo == tight.phaseTop->loadCaseA);
    tight.phaseTop->distanceM = tight.requiredPhaseTopM * 5;
    tight.phasePhase.distanceM = tight.requiredPhasePhaseM * 1.01;
    CHECK(loadCaseChoice(tight).caseNo == tight.phasePhase.loadCaseA);
    cc::SpanResult noTop = r;
    noTop.phaseTop.reset();
    CHECK(loadCaseChoice(noTop).caseNo == noTop.phasePhase.loadCaseA);
}

// Texten vid pekaren: lina, delledare, lastfall, stadium och vind. Simplex skriver ingen delledare.
void testInfoText(const cc::SpanInput& in, const cc::SpanResult& r) {
    const Scene s = buildScene(in, r, nullptr, SceneChoice{});
    const SceneLine* l = findArc(s, cc::Wire::Phase3, 1, caseNo("206-C"), cc::Stage::Ep, cc::Wind::Right);
    CHECK(l != nullptr && l->info == "FAS3 · delledare 2 · 206-C · Ep · höger vind");
    const SceneLine* v = findArc(s, cc::Wire::Phase3, 1, caseNo("201-F"), cc::Stage::Ep, std::nullopt);
    CHECK(v != nullptr && v->info == "FAS3 · delledare 2 · 201-F · Ep · utan vind");
    const SceneLine* t = findArc(s, cc::Wire::Top2, 0, caseNo("104-E6B4"), cc::Stage::Ei, cc::Wind::Left);
    CHECK(t != nullptr && t->info == "TOPP2 · 104-E6B4 · Ei · vänster vind");

    cc::SpanInput simplex = in;
    simplex.settings.bundle = cc::Bundle::Simplex;
    const Scene sx = buildScene(simplex, calc(simplex), nullptr, SceneChoice{});
    const SceneLine* p = findArc(sx, cc::Wire::Phase3, 0, caseNo("206-C"), cc::Stage::Ep, cc::Wind::Right);
    CHECK(p != nullptr && p->info == "FAS3 · 206-C · Ep · höger vind");
    CHECK(sx.wireCount == 5 * 86);
}

// Kedjorna slutar i chainPoints, med ok till delledarnas fästen. Spänn har inga kedjor.
void testChains(const cc::SpanInput& in, const cc::SpanResult& r) {
    SceneChoice c;
    c.view = SceneView::LoadCase;
    c.caseNo = caseNo("206-C");
    c.stage = cc::Stage::Ep;
    c.wind = cc::Wind::Right;
    c.otherWires = false;
    const Scene s = buildScene(in, r, nullptr, c);
    int found = 0;
    for (int pole = 0; pole < 2; ++pole) {
        const cc::ChainPoints cp = cc::chainPoints(in, pole, cc::Wire::Phase3, cc::Stage::Ep, c.caseNo, cc::Wind::Right);
        const ScenePoint att = expected(in, cp.attachment), end = expected(in, cp.end);
        bool chain = false;
        int yokes = 0, wanted = 0;
        for (int i = 0; i < cp.subCount; ++i) {
            const ScenePoint sub = expected(in, cp.subs[static_cast<std::size_t>(i)]);
            // Ett fäste i kedjans ände behöver inget ok.
            if (!same(sub, end, 1e-9)) ++wanted;
        }
        for (const SceneLine& l : s.lines) {
            if (l.role != SceneRole::Chain || l.wire != cc::Wire::Phase3 || l.points.size() != 2) continue;
            if (same(l.points[0], att) && same(l.points[1], end)) chain = true;
            for (int i = 0; i < cp.subCount; ++i)
                if (same(l.points[0], end) && same(l.points[1], expected(in, cp.subs[static_cast<std::size_t>(i)]))) ++yokes;
        }
        CHECK(chain);
        CHECK(yokes == wanted && wanted >= 2);
        if (chain) ++found;
    }
    CHECK(found == 2);
    // Delledarnas fästen är linbågens ändpunkter.
    for (int sub = 0; sub < 3; ++sub) {
        const cc::ChainPoints cp0 = cc::chainPoints(in, 0, cc::Wire::Phase3, cc::Stage::Ep, c.caseNo, cc::Wind::Right);
        const SceneLine* arc = findArc(s, cc::Wire::Phase3, sub, c.caseNo, cc::Stage::Ep, cc::Wind::Right);
        CHECK(arc != nullptr && same(arc->points.front(), expected(in, cp0.subs[static_cast<std::size_t>(sub)]), 1e-6));
    }
    // Kedjan har ett utslag i höger vind: änden ligger inte rakt under infästningen.
    const cc::ChainPoints cp = cc::chainPoints(in, 0, cc::Wire::Phase3, cc::Stage::Ep, c.caseNo, cc::Wind::Right);
    CHECK(std::fabs(cp.end[0] - cp.attachment[0]) + std::fabs(cp.end[1] - cp.attachment[1]) > 1e-3);

    // Spänn vid stolpe 1: inga kedjor där, kedjor kvar vid stolpe 2.
    cc::SpanInput tension = in;
    tension.pole1.chain = cc::Chain::Tension;
    const Scene st = buildScene(tension, calc(tension), nullptr, c);
    int at1 = 0, at2 = 0;
    for (const SceneLine& l : st.lines) {
        if (l.role != SceneRole::Chain) continue;
        if (l.info.find("kedja vid ST9001") != std::string::npos) ++at1;
        if (l.info.find("ST9002") != std::string::npos) ++at2;
    }
    CHECK(at1 == 0 && at2 > 0);
}

// Marken med och utan Koordinat Z mark, vindpilens riktning och läget Excels 20 punkter.
void testGroundAndWind() {
    const cc::SpanInput in = spanAt(cc::CalcMode::New, 0);
    const cc::SpanResult r = calc(in);
    cc::PlannedSpan planned = cc::samplePlanned(cc::CalcMode::New);
    cc::SpanInfo info = *planned.info;
    info.poles[0].groundZM = in.pole1.zFas2M - 20;
    info.poles[1].groundZM = in.pole2.zFas2M - 18;

    const Scene with = buildScene(in, r, &info, SceneChoice{});
    CHECK(with.ground.size() == 4 && countLines(with, SceneRole::Ground) == 1);
    CHECK(with.caption.find("Ingen mark") == std::string::npos);
    // Remsan är 40 m bred: två hörn 40 m från varandra vid varje stolpe, och marken ligger på Z mark.
    CHECK(std::fabs(std::hypot(with.ground[0][0] - with.ground[3][0], with.ground[0][1] - with.ground[3][1]) - 40) < 1e-9);
    CHECK(std::fabs(with.ground[0][2] - (-20)) < 1e-9 && std::fabs(with.ground[1][2] - (in.pole2.zFas2M - in.pole1.zFas2M - 18)) < 1e-9);
    for (const SceneLine& l : with.lines)
        if (l.role == SceneRole::Pole) CHECK(l.points[0][2] < l.points[1][2]);
    // Stolpen börjar vid marken när Z mark finns.
    for (const SceneLine& l : with.lines)
        if (l.role == SceneRole::Pole && std::fabs(l.points[0][1]) < 1e-9) CHECK(std::fabs(l.points[0][2] + 20) < 1e-9);

    info.poles[1].groundZM.reset();
    const Scene half = buildScene(in, r, &info, SceneChoice{});
    CHECK(half.ground.empty() && countLines(half, SceneRole::Ground) == 0);
    CHECK(half.caption.find("Ingen mark") != std::string::npos);
    const Scene none = buildScene(in, r, nullptr, SceneChoice{});
    CHECK(none.ground.empty() && none.caption.find("Ingen mark") != std::string::npos);

    // Vindpilen: spann rakt norrut, vänster vind åt öster och höger vind åt väster. Ingen pil med båda.
    CHECK(countLines(none, SceneRole::Wind) == 0);
    for (cc::Wind w : {cc::Wind::Left, cc::Wind::Right}) {
        SceneChoice c;
        c.wind = w;
        const Scene s = buildScene(in, r, nullptr, c);
        const SceneLine* arrow = nullptr;
        for (const SceneLine& l : s.lines)
            if (l.role == SceneRole::Wind) arrow = &l;
        CHECK(arrow != nullptr);
        if (!arrow) continue;
        const double dx = arrow->points[1][0] - arrow->points[0][0];
        const double dy = arrow->points[1][1] - arrow->points[0][1];
        CHECK(std::fabs(dy) < 1e-9);
        CHECK(w == cc::Wind::Left ? dx > 0 : dx < 0);
    }

    // Läget Excel ritar arkets 20 punkter, och bildtexten säger det.
    const cc::SpanInput ex = spanAt(cc::CalcMode::Excel, 0);
    const Scene se = buildScene(ex, calc(ex), nullptr, SceneChoice{});
    CHECK(se.wireCount == 946);
    for (const SceneLine& l : se.lines)
        if (l.role == SceneRole::Wire) CHECK(l.points.size() == 20);
    CHECK(se.caption.find("Läget Excel") != std::string::npos && se.caption.find("20 punkter") != std::string::npos);
    CHECK(none.caption.find("Läget Ny") != std::string::npos);
}

// Lådan innehåller alla punkter, och kamerorna i avsnitt 6.6 har rätt riktning och mål.
void testCameras() {
    const cc::SpanInput in = spanAt(cc::CalcMode::New, 30, 280);
    const cc::SpanResult r = calc(in);
    const Scene s = buildScene(in, r, nullptr, SceneChoice{});
    for (const SceneLine& l : s.lines) {
        for (const ScenePoint& p : l.points) {
            for (std::size_t i = 0; i < 3; ++i) CHECK(p[i] >= s.boundsMin[i] - 1e-9 && p[i] <= s.boundsMax[i] + 1e-9);
        }
    }
    const ScenePoint center{(s.boundsMin[0] + s.boundsMax[0]) / 2, (s.boundsMin[1] + s.boundsMax[1]) / 2,
                            (s.boundsMin[2] + s.boundsMax[2]) / 2};
    const float bearing = static_cast<float>(s.spanBearingDeg);
    CHECK(std::fabs(bearing - 30.0f) < 1e-3f);

    const auto overview = sceneCamera(s, r, in, ScenePreset::Overview);
    CHECK(overview && std::fabs(overview->azimuthDeg - (bearing + 35)) < 1e-3f && overview->elevationDeg == 20.0f);
    CHECK(overview && same(overview->target, center) && overview->distance > s.spanLengthM * 0.5);
    const auto along = sceneCamera(s, r, in, ScenePreset::AlongSpan);
    CHECK(along && std::fabs(along->azimuthDeg - bearing) < 1e-3f && along->elevationDeg == 8.0f);
    CHECK(along && std::fabs(along->distance - 0.75 * s.spanLengthM) < 1e-9);
    const auto side = sceneCamera(s, r, in, ScenePreset::Side);
    CHECK(side && std::fabs(side->azimuthDeg - (bearing - 90)) < 1e-3f && side->elevationDeg == 5.0f);
    const auto top = sceneCamera(s, r, in, ScenePreset::Top);
    CHECK(top && std::fabs(top->azimuthDeg - bearing) < 1e-3f && top->elevationDeg == 89.0f);
    for (const auto& c : {side, top}) CHECK(c && same(c->target, center) && c->distance > 0);

    const auto pt = sceneCamera(s, r, in, ScenePreset::PhaseTop);
    const auto pp = sceneCamera(s, r, in, ScenePreset::PhasePhase);
    CHECK(pt && pp);
    if (pt && r.phaseTop) {
        const ScenePoint a = expected(in, r.phaseTop->pointA), b = expected(in, r.phaseTop->pointB);
        CHECK(same(pt->target, {(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2}));
        CHECK(std::fabs(pt->azimuthDeg - bearing) < 1e-3f && pt->elevationDeg == 5.0f);
        CHECK(std::fabs(pt->distance - std::max(20.0, 6 * r.phaseTop->distanceM)) < 1e-9);
    }
    if (pp) CHECK(std::fabs(pp->distance - std::max(20.0, 6 * r.phasePhase.distanceM)) < 1e-9);

    // Utan topplina finns inget minsta avstånd fas–topp.
    cc::SpanInput notop = in;
    notop.top1.reset();
    notop.top2.reset();
    notop.pole1.top1.reset();
    notop.pole1.top2.reset();
    notop.pole2.top1.reset();
    notop.pole2.top2.reset();
    const cc::SpanResult rn = calc(notop);
    const Scene sn = buildScene(notop, rn, nullptr, SceneChoice{});
    CHECK(!rn.phaseTop && sn.minimums.size() == 1 && sn.wireCount == 9 * 86);
    CHECK(!sceneCamera(sn, rn, notop, ScenePreset::PhaseTop).has_value());
    CHECK(sceneCamera(sn, rn, notop, ScenePreset::PhasePhase).has_value());
    SceneChoice pc;
    pc.view = SceneView::PhaseTop;
    const Scene snt = buildScene(notop, rn, nullptr, pc);
    CHECK(snt.minimums.empty() && snt.wireCount == 0 && !snt.caption.empty());
}

// Färgerna enligt avsnitt 3.
void testColors() {
    using Wire = cc::Wire;
    using Arr = std::array<std::uint8_t, 4>;
    CHECK((sceneColor(SceneRole::Wire, SceneTone::Strong, Wire::Phase1) == Arr{80, 160, 255, 255}));
    CHECK((sceneColor(SceneRole::Wire, SceneTone::Normal, Wire::Phase2) == Arr{70, 215, 170, 255}));
    CHECK((sceneColor(SceneRole::Wire, SceneTone::Strong, Wire::Phase3) == Arr{175, 130, 255, 255}));
    CHECK((sceneColor(SceneRole::Wire, SceneTone::Strong, Wire::Top1) == Arr{255, 95, 85, 255}));
    CHECK((sceneColor(SceneRole::Wire, SceneTone::Strong, Wire::Top2) == Arr{255, 120, 200, 255}));
    CHECK((sceneColor(SceneRole::Wire, SceneTone::All, Wire::Phase1) == Arr{80, 160, 255, 130}));
    CHECK((sceneColor(SceneRole::Wire, SceneTone::Dim, Wire::Phase1) == Arr{80, 160, 255, 90}));
    CHECK((sceneColor(SceneRole::Minimum, SceneTone::Strong, std::nullopt) == Arr{255, 230, 0, 255}));
    CHECK((sceneColor(SceneRole::Chain, SceneTone::Normal, Wire::Phase1) == Arr{200, 200, 200, 255}));
    CHECK((sceneColor(SceneRole::Pole, SceneTone::Normal, std::nullopt) == Arr{150, 150, 150, 255}));
    CHECK((sceneColor(SceneRole::Ground, SceneTone::Normal, std::nullopt) == Arr{90, 115, 70, 255}));
    CHECK((sceneColor(SceneRole::Ground, SceneTone::Dim, std::nullopt) == Arr{60, 80, 50, 110}));
    CHECK((sceneColor(SceneRole::Wind, SceneTone::Normal, std::nullopt) == Arr{230, 230, 230, 255}));
}

// Tiden att bygga alla 946 linbågar med kedjor, i båda lägena.
void timeBuild(const char* name, const cc::SpanInput& in, const cc::SpanResult& r) {
    using Clock = std::chrono::steady_clock;
    double best = 1e300;
    std::size_t lines = 0;
    for (int i = 0; i < 3; ++i) {
        const auto t0 = Clock::now();
        const Scene s = buildScene(in, r, nullptr, SceneChoice{});
        const double ms = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
        best = std::min(best, ms);
        lines = s.lines.size();
    }
    std::printf("   TID buildScene Alla lastfall, %s: %.1f ms (%zu linjer, 946 linbågar)\n", name, best, lines);
}

} // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testOrientation();

    const cc::SpanInput in = spanAt(cc::CalcMode::New, 200);
    const cc::SpanResult r = calc(in);
    testAllCases(in, r);
    testMinimums(in, r);
    testWireIsCalculation(in, r, 0.02);
    testPairViews(in, r);
    testLoadCase(in, r);
    testInfoText(in, r);
    testChains(in, r);

    const cc::SpanInput ex = spanAt(cc::CalcMode::Excel, 200);
    const cc::SpanResult rex = calc(ex);
    testAllCases(ex, rex);
    testWireIsCalculation(ex, rex, 1e-6);
    testPairViews(ex, rex);

    testGroundAndWind();
    testCameras();
    testColors();
    timeBuild("läget Ny", in, r);
    timeBuild("läget Excel", ex, rex);

    std::printf("%s\n", g_failures ? "FEL i clash_scene" : "OK clash_scene");
    return g_failures ? 1 : 0;
}
