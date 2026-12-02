// Widgeten ClashSceneView (libs/clashSceneView/clash_scene_view.h) med syntetiska data (provet i
// clashcalc_sample.h med flyttade koordinater): antalet former per lager, kameran, träffprovet (infoAt
// och highlightAt) och två bilder i ett dolt fönster, scen_alla.png och scen_langs.png i KALKYL_PROV_DIR.
// Testet skriver också hur lång tid det tar att sätta scenen och rita den, och att vyn går att vrida.
// Utan skärm hoppas bilder och träff över (77).

#include <glaze/glaze.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "clashCalc/clash_parts.h"
#include "clashSceneView/clash_scene_view.h"
#include "clashcalc_sample.h"

#ifndef KALKYL_PROV_DIR
#define KALKYL_PROV_DIR "."
#endif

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

// Lagrens platser i widgeten, i ordning.
enum { LGround, LPoles, LAllWires, LLines, LMinimums, LPicked, LLabels, LAxes };

// Provspannet i läget Ny, stolpe 2 length meter från stolpe 1 i riktningen bearingDeg.
cc::SpanInput spanAt(double bearingDeg, double length = 300.0) {
    cc::SpanInput in = cc::sampleInput(cc::CalcMode::New);
    const double rad = bearingDeg * 3.14159265358979323846 / 180.0;
    in.pole1.northM = 1000;
    in.pole1.eastM = 1000;
    in.pole2.northM = 1000 + length * std::cos(rad);
    in.pole2.eastM = 1000 + length * std::sin(rad);
    in.pole1.breakAngleGon = 0;
    in.pole2.breakAngleGon = 0;
    const auto b = cc::bisectorBearings(cc::CalcMode::New, in.pole1.northM, in.pole1.eastM, 0, in.pole2.northM,
                                        in.pole2.eastM, 0);
    in.pole1.bisectorGon = b[0];
    in.pole2.bisectorGon = b[1];
    return in;
}

// Räknar spannet. Stoppar testet om det inte går.
cc::SpanResult calc(const cc::SpanInput& in) {
    const cc::SpanCalculation c = cc::calculateSpan(in);
    if (!c.result) {
        std::printf("FEL spannet gick inte att räkna\n");
        std::exit(1);
    }
    return *c.result;
}

// Testfönstret: vyn fyller hela ytan.
class TestWindow : public glaze::AppWindow {
public:
    TestWindow() : glaze::AppWindow("Spannet i 3D", 1100, 700) {
        view = add<ClashSceneView>();
        view->name = "scen";
        view->dock = glaze::Dock::Fill;
    }
    ClashSceneView* view = nullptr;
};

// Antalet bildpunkter nära färgen (högst dist i varje kanal) i en RGBA-bild.
int countNear(const std::vector<std::uint8_t>& px, int r, int g, int b, int dist) {
    int n = 0;
    for (std::size_t i = 0; i + 3 < px.size(); i += 4)
        if (std::abs(px[i] - r) <= dist && std::abs(px[i + 1] - g) <= dist && std::abs(px[i + 2] - b) <= dist) ++n;
    return n;
}

// Antalet linjer i scenen som hamnar i lagret: linbågar och kedjor med All eller Dim i Alla linbågar,
// Strong och Normal i Linor.
int expectedLines(const Scene& s, bool allLayer) {
    int n = 0;
    for (const SceneLine& l : s.lines) {
        if (l.role != SceneRole::Wire && l.role != SceneRole::Chain) continue;
        const bool all = l.tone == SceneTone::All || l.tone == SceneTone::Dim;
        if (all == allLayer) ++n;
    }
    return n;
}

// Formerna per lager efter setScene, utan fönster.
void testLayers(const cc::SpanInput& in, const cc::SpanResult& r) {
    ClashSceneView view;
    CHECK(view.layerCount() == 8);
    cc::PlannedSpan planned = cc::samplePlanned(cc::CalcMode::New);
    cc::SpanInfo info = *planned.info;
    info.poles[0].groundZM = in.pole1.zFas2M - 20;
    info.poles[1].groundZM = in.pole2.zFas2M - 18;

    const Scene s = buildScene(in, r, &info, SceneChoice{});
    view.setScene(s, false);
    CHECK(view.scene().lines.size() == s.lines.size());
    CHECK(view.shapeCount(LAllWires) == expectedLines(s, true) && expectedLines(s, true) > 946);
    CHECK(view.shapeCount(LLines) == 0);
    // Mark: linjen och remsan.
    CHECK(view.shapeCount(LGround) == 2);
    // Stolpar: två linjer och infästningarna (5 linor på två stolpar).
    CHECK(view.shapeCount(LPoles) == 2 + 10);
    // Minsta avstånd: två linjer med två prickar var.
    CHECK(view.shapeCount(LMinimums) == 2 + 4);
    // Etiketter: två stolpnamn och två minsta avstånd.
    CHECK(view.shapeCount(LLabels) == 4);
    CHECK(view.shapeCount(LPicked) == 0);
    CHECK(view.shapeCount(LAxes) == 6);

    // Ett lastfall: linorna Normal i Linor, och vilan Dim med sina kedjor i Alla linbågar.
    SceneChoice c = loadCaseChoice(r);
    c.stage = cc::Stage::Ep;
    c.wind = cc::Wind::Right;
    const Scene one = buildScene(in, r, &info, c);
    view.setScene(one, true);
    CHECK(view.shapeCount(LLines) == expectedLines(one, false) && expectedLines(one, false) > 11);
    CHECK(view.shapeCount(LAllWires) == expectedLines(one, true) && expectedLines(one, true) > 11);
    // Utan mark försvinner marken.
    view.setScene(buildScene(in, r, nullptr, c), true);
    CHECK(view.shapeCount(LGround) == 0);
}

// Fönstret: bilder, träffprov, kamera och tider.
int testWindow(const cc::SpanInput& in, const cc::SpanResult& r) {
    using Clock = std::chrono::steady_clock;
    auto ms = [](Clock::time_point t0) { return std::chrono::duration<double, std::milli>(Clock::now() - t0).count(); };

    TestWindow w;
    cc::PlannedSpan planned = cc::samplePlanned(cc::CalcMode::New);
    cc::SpanInfo info = *planned.info;
    info.poles[0].groundZM = in.pole1.zFas2M - 20;
    info.poles[1].groundZM = in.pole2.zFas2M - 18;

    auto t0 = Clock::now();
    const Scene all = buildScene(in, r, &info, SceneChoice{});
    const double buildMs = ms(t0);
    t0 = Clock::now();
    w.view->setScene(all, false);
    const double setMs = ms(t0);
    std::printf("   TID bygga scenen (946 linbågar, %zu linjer): %.1f ms, setScene: %.1f ms\n", all.lines.size(), buildMs, setMs);
    CHECK(std::fabs(w.view->camera3D().azimuth - (static_cast<float>(all.spanBearingDeg) + 35.0f)) < 1e-3f);
    CHECK(w.view->camera3D().elevation == 20.0f);

    w.setOffscreen(true);
    w.show();
    if (!w.isOpen()) {
        std::puts("ingen display - bild och träff hoppas över");
        return 77;
    }
    t0 = Clock::now();
    w.window().renderFrame();
    std::printf("   TID första bilden: %.1f ms\n", ms(t0));

    std::vector<std::uint8_t> px;
    int pw = 0, ph = 0;
    CHECK(w.window().captureFrame(px, pw, ph) && pw > 0 && ph > 0);
    std::error_code ec;
    std::filesystem::create_directories(KALKYL_PROV_DIR, ec);
    CHECK(gfx::encodePng(std::string(KALKYL_PROV_DIR) + "/scen_alla.png", px, pw, ph));

    // Färgerna i bilden: bakgrunden täcker mest, och de minsta avstånden är gula.
    const int bg = countNear(px, 28, 30, 34, 2);
    const int yellow = countNear(px, 255, 230, 0, 30);
    const int ground = countNear(px, 90, 115, 70, 40);
    const int white = countNear(px, 235, 235, 235, 12);
    std::printf("   bild %dx%d: bakgrund %d, gult %d, mark %d, text %d bildpunkter\n", pw, ph, bg, yellow, ground, white);
    CHECK(bg > pw * ph / 3);
    CHECK(yellow >= 20);
    CHECK(white >= 50);

    // Hela spannet ryms i bilden (zoomToBox): lådans åtta hörn projiceras inom vyn.
    const glaze::Camera3D cam = w.view->camera3D();
    std::printf("   kamera efter inramning: avstånd %.1f m, azimut %.1f, elevation %.1f\n", cam.distance, cam.azimuth, cam.elevation);
    bool inside = true;
    for (int i = 0; i < 8; ++i) {
        const glaze::Point3 p{(i & 1) ? all.boundsMax[0] : all.boundsMin[0], (i & 2) ? all.boundsMax[1] : all.boundsMin[1],
                              (i & 4) ? all.boundsMax[2] : all.boundsMin[2]};
        const auto q = w.view->project(p);
        if (!q || q->x < 0 || q->y < 0 || q->x > w.view->actualSize().w || q->y > w.view->actualSize().h) inside = false;
    }
    CHECK(inside);

    // Tiden för ett träffprov med alla 946 linbågar, som körs vid varje musrörelse över vyn.
    {
        const int hits = 40;
        const auto th = Clock::now();
        std::size_t found = 0;
        for (int i = 0; i < hits; ++i)
            found += w.view->infoAt(glaze::Point{static_cast<float>(500 + 7 * i), static_cast<float>(400 + 3 * i)}).size();
        std::printf("   TID träffprov med alla linbågar: %.2f ms per musrörelse (%zu tecken text)\n", ms(th) / hits, found);
    }

    // Ett nytt val med kameran kvar rör inte kameran.
    {
        const glaze::Camera3D before = w.view->camera3D();
        w.view->setScene(all, true);
        const glaze::Camera3D after = w.view->camera3D();
        CHECK(before.azimuth == after.azimuth && before.elevation == after.elevation && before.distance == after.distance);
    }

    // Träffprovet: ett lastfall utan dämpad vila, så att linorna är få. Topp 1 ligger för sig själv.
    SceneChoice c;
    c.view = SceneView::LoadCase;
    c.caseNo = std::max(1, loadCaseChoice(r).caseNo);
    c.stage = cc::Stage::Ep;
    c.wind = cc::Wind::Right;
    c.otherWires = false;
    const Scene one = buildScene(in, r, &info, c);
    w.view->setScene(one, false);
    w.window().renderFrame();
    const SceneLine* top = nullptr;
    for (const SceneLine& l : one.lines)
        if (l.role == SceneRole::Wire && l.wire == cc::Wire::Top1) top = &l;
    CHECK(top != nullptr);
    if (top) {
        const ScenePoint m = top->points[top->points.size() / 2];
        const auto q = w.view->project(glaze::Point3{m[0], m[1], m[2]});
        CHECK(q.has_value());
        if (q) {
            const std::string text = w.view->infoAt(*q);
            std::printf("   infoAt mitt på TOPP1: \"%s\"\n", text.c_str());
            CHECK(text == top->info);
            w.view->highlightAt(*q);
            CHECK(w.view->shapeCount(LPicked) == 1);
            w.window().renderFrame();
            std::vector<std::uint8_t> px2;
            int w2 = 0, h2 = 0;
            CHECK(w.window().captureFrame(px2, w2, h2));
            const int pickedPx = countNear(px2, 255, 255, 255, 3);
            std::printf("   vita bildpunkter med linan vald: %d\n", pickedPx);
            CHECK(pickedPx >= 30);
            gfx::encodePng(std::string(KALKYL_PROV_DIR) + "/scen_pekad.png", px2, w2, h2);
            w.view->highlightAt(glaze::Point{1, 1});
            CHECK(w.view->shapeCount(LPicked) == 0);
        }
    }
    // Det minsta avståndets linje träffas mitt på.
    if (!one.minimums.empty()) {
        const SceneMinimum& mn = one.minimums[0];
        const glaze::Point3 mid{(mn.ends[0][0] + mn.ends[1][0]) / 2, (mn.ends[0][1] + mn.ends[1][1]) / 2,
                                (mn.ends[0][2] + mn.ends[1][2]) / 2};
        const auto q = w.view->project(mid);
        if (q) CHECK(w.view->infoAt(*q) == mn.info);
    }
    // Utanför allt: ingen text.
    CHECK(w.view->infoAt(glaze::Point{2, 2}).empty());

    // Alla lastfall igen, och bilden längs spannet.
    w.view->setScene(all, true);
    SceneCamera along;
    {
        const auto cam2 = sceneCamera(all, r, in, ScenePreset::AlongSpan);
        CHECK(cam2.has_value());
        if (cam2) along = *cam2;
    }
    w.view->showCamera(along, 0);
    w.window().renderFrame();
    CHECK(std::fabs(w.view->camera3D().azimuth - along.azimuthDeg) < 1e-3f);
    std::vector<std::uint8_t> px3;
    int w3 = 0, h3 = 0;
    CHECK(w.window().captureFrame(px3, w3, h3));
    gfx::encodePng(std::string(KALKYL_PROV_DIR) + "/scen_langs.png", px3, w3, h3);

    // Minsta avstånd fas–topp: parets linor kraftiga och övriga dämpade, kameran mot minsta avståndet.
    {
        SceneChoice pc;
        pc.view = SceneView::PhaseTop;
        const Scene pair = buildScene(in, r, &info, pc);
        w.view->setScene(pair, true);
        const auto cam3 = sceneCamera(pair, r, in, ScenePreset::PhaseTop);
        CHECK(cam3.has_value());
        if (cam3) w.view->showCamera(*cam3, 0);
        w.window().renderFrame();
        std::vector<std::uint8_t> px4;
        int w4 = 0, h4 = 0;
        CHECK(w.window().captureFrame(px4, w4, h4));
        gfx::encodePng(std::string(KALKYL_PROV_DIR) + "/scen_fastopp.png", px4, w4, h4);
    }

    // Ortografiskt och tillbaka.
    w.view->setOrthographic(true);
    CHECK(w.view->camera3D().projection == glaze::Projection::Orthographic);
    w.window().renderFrame();
    w.view->setOrthographic(false);
    CHECK(w.view->camera3D().projection == glaze::Projection::Perspective);

    // Vridning: 60 bilder med alla 946 linbågar medan kameran vrids. Tiden per bild skrivs ut.
    w.view->setScene(all, false);
    w.window().renderFrame();
    double worst = 0, sum = 0;
    const int frames = 60;
    for (int i = 0; i < frames; ++i) {
        const auto tf = Clock::now();
        w.view->orbitBy(3.0f, 0.0f);
        w.window().renderFrame();
        const double d = ms(tf);
        worst = std::max(worst, d);
        sum += d;
    }
    std::printf("   TID vridning, alla 946 linbågar: %.1f ms per bild i snitt, %.1f ms som mest (%d bilder)\n",
                sum / frames, worst, frames);
    return 0;
}

} // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const cc::SpanInput in = spanAt(200);
    const cc::SpanResult r = calc(in);
    testLayers(in, r);
    const int window = testWindow(in, r);
    std::printf("%s\n", g_failures ? "FEL i clashsceneview" : "OK clashsceneview");
    if (g_failures) return 1;
    return window;
}
