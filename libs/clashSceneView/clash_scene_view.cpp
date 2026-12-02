#include "clashSceneView/clash_scene_view.h"

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace kalkyl::clashsceneview {

// Registreringen med det okvalificerade klassnamnet, inne i namnrymden. Typen heter som medlemsraden
// i .glazeui skriver den, så att glaze-render och GlazeBuilder hittar widgeten i registret.
GLAZE_REGISTER_WIDGET("clashsceneview", ClashSceneView)

namespace {

// Lagrens platser i ordning, underst först. Etiketterna ligger överst och axlarna bara i del-vyn.
enum Layer { LGround, LPoles, LAllWires, LLines, LMinimums, LPicked, LLabels, LAxes, LayerCount };

constexpr gfx::Color kBackground{28, 30, 34, 255};
constexpr gfx::Color kText{235, 235, 235, 255};
constexpr gfx::Color kTextHalo{20, 22, 26, 255};
constexpr gfx::Color kPicked{255, 255, 255, 255};
constexpr double kBoxPadPx = 24.0;       // luften runt spannet vid inramning
constexpr float kMinElevationDeg = -30.0f;
constexpr float kMaxElevationDeg = 89.0f;
constexpr double kMinDistanceM = 1.0;
constexpr double kMaxDistanceM = 5000.0;
constexpr double kPickTolerancePx = 4.0;

// Linjens bredd i px för en styrka: Strong 3, Normal 2, All 1 och Dim 1,5.
float toneWidth(SceneTone tone) {
    switch (tone) {
    case SceneTone::Strong: return 3.0f;
    case SceneTone::Normal: return 2.0f;
    case SceneTone::All: return 1.0f;
    case SceneTone::Dim: return 1.5f;
    }
    return 1.0f;
}

// Scenens färg som GlazeUI-färg.
gfx::Color colorOf(SceneRole role, SceneTone tone, const std::optional<clashcalc::Wire>& wire) {
    const auto c = sceneColor(role, tone, wire);
    return gfx::Color{c[0], c[1], c[2], c[3]};
}

// Scenpunkten som GlazeUI-punkt.
glaze::Point3 toPoint3(const ScenePoint& p) { return glaze::Point3{p[0], p[1], p[2]}; }

// Linjens lager: linbågar och kedjor med styrkan All eller Dim i Alla linbågar, med Strong och
// Normal i Linor. De minsta avstånden, stolparna, marken och pilen har egna lager.
int layerOfLine(const SceneLine& line) {
    switch (line.role) {
    case SceneRole::Ground: return LGround;
    case SceneRole::Pole:
    case SceneRole::Wind: return LPoles;
    case SceneRole::Minimum: return LMinimums;
    case SceneRole::Wire:
    case SceneRole::Chain:
        return line.tone == SceneTone::All || line.tone == SceneTone::Dim ? LAllWires : LLines;
    }
    return LLines;
}

// Linjens form i rymden med färg och bredd efter roll och styrka.
glaze::Shape lineShape(const SceneLine& line, bool picked) {
    glaze::Stroke stroke;
    stroke.paint = picked ? kPicked : colorOf(line.role, line.tone, line.wire);
    stroke.width = glaze::px(picked ? std::max(3.0f, toneWidth(line.tone)) : toneWidth(line.tone));
    stroke.cap = glaze::LineCap::Round;
    std::vector<glaze::Point3> pts;
    pts.reserve(line.points.size());
    for (const ScenePoint& p : line.points) pts.push_back(toPoint3(p));
    return glaze::Shape::polyline3(std::move(pts), stroke);
}

} // namespace

// Rityta med mörk bakgrund, de åtta lagren, orbit-gesterna med elevation från -30 till 89 grader och
// avstånd från 1 till 5000 m, och axlarna i en liten del-vy uppe till höger.
ClashSceneView::ClashSceneView() {
    setBackground(kBackground);
    setLayers({"Mark", "Stolpar", "Alla linbågar", "Linor", "Minsta avstånd", "Pekad", "Etiketter", "Axlar"});
    // Mark och Alla linbågar skriver inte djup, så att de tunna linjerna och den halvgenomskinliga
    // marken aldrig döljer det som ligger bakom.
    setLayerRenderState(LGround, glaze::RenderState{.depthWrite = false});
    setLayerRenderState(LAllWires, glaze::RenderState{.depthWrite = false});
    setLayerRenderState(LPicked, glaze::RenderState{.depthWrite = false});
    // Etiketterna ligger överst, utan djuptest.
    setLayerPlacement(LLabels, glaze::LayerPlacement::Ground);

    setCamera(glaze::Camera3D{.target = {0, 0, 0}, .distance = 200, .azimuth = 35, .elevation = 20});
    setRotatable(true);
    setPitchable(true);
    setPannable(true);
    setZoomable(true);
    setElevationRange(kMinElevationDeg, kMaxElevationDeg);
    setDistanceRange(kMinDistanceM, kMaxDistanceM);
    setMultisample(4);

    // Axlarna Ö, N och Z i en del-vy som följer huvudvyns vridning.
    const int view = addView(glaze::View{.anchor = gfx::TextAnchor::TopRight,
                                         .offset = {-8, 8},
                                         .width = 96,
                                         .height = 96,
                                         .camera = glaze::Camera3D{.distance = 6, .projection = glaze::Projection::Orthographic},
                                         .followRotation = true});
    if (view > 0) setLayerViews(LAxes, {view});
    const std::array<std::pair<const char*, gfx::Color>, 3> axes = {{{"Ö", gfx::Color{255, 110, 110, 255}},
                                                                    {"N", gfx::Color{120, 220, 120, 255}},
                                                                    {"Z", gfx::Color{120, 170, 255, 255}}}};
    for (int i = 0; i < 3; ++i) {
        glaze::Point3 tip{}, labelAt{};
        (i == 0 ? tip.x : i == 1 ? tip.y : tip.z) = 1.6;
        (i == 0 ? labelAt.x : i == 1 ? labelAt.y : labelAt.z) = 2.1;
        glaze::Stroke stroke;
        stroke.paint = axes[static_cast<std::size_t>(i)].second;
        stroke.width = glaze::px(2.0f);
        addShape(LAxes, glaze::Shape::line3({0, 0, 0}, tip, stroke));
        glaze::TextStyle ts;
        ts.color = axes[static_cast<std::size_t>(i)].second;
        ts.halo = kTextHalo;
        ts.collide = false;
        addShape(LAxes, glaze::Shape::text3(labelAt, axes[static_cast<std::size_t>(i)].first, ts));
    }
}

// Byter scenen: fyller lagren ur linjerna, markörerna, etiketterna och marken, och ramar in hela
// spannet i riktningen "Hela spannet" om kameran inte ska stå kvar.
void ClashSceneView::setScene(Scene scene, bool keepCamera) {
    scene_ = std::move(scene);
    picked_ = -1;
    std::array<std::vector<glaze::Shape>, LayerCount> shapes;
    for (auto& v : shapeLine_) v.clear();

    for (std::size_t i = 0; i < scene_.lines.size(); ++i) {
        const SceneLine& line = scene_.lines[i];
        const int layer = layerOfLine(line);
        shapeLine_[static_cast<std::size_t>(layer)].push_back(static_cast<int>(i));
        shapes[static_cast<std::size_t>(layer)].push_back(lineShape(line, false));
    }

    // Marken: remsan som yta och linjen mellan stolparna ligger redan som linje i LGround.
    if (scene_.ground.size() >= 3) {
        std::vector<glaze::Point3> outer;
        for (const ScenePoint& p : scene_.ground) outer.push_back(toPoint3(p));
        const auto c = sceneColor(SceneRole::Ground, SceneTone::Dim, std::nullopt);
        shapeLine_[LGround].push_back(-1);
        shapes[LGround].push_back(glaze::Shape::polygon3(std::move(outer), gfx::Color{c[0], c[1], c[2], c[3]}));
    }

    // Infästningarna är små kvadrater i linans färg.
    for (const SceneMarker& m : scene_.markers) {
        glaze::MarkerStyle ms;
        ms.shape = gfx::MarkerShape::Square;
        ms.size = glaze::px(6.0f);
        ms.fill = colorOf(SceneRole::Wire, SceneTone::Normal, m.wire);
        shapes[LPoles].push_back(glaze::Shape::marker3(toPoint3(m.at), ms));
        shapeLine_[LPoles].push_back(-1);
    }

    // De minsta avstånden har prickar i ändarna.
    for (const SceneMinimum& m : scene_.minimums) {
        for (const ScenePoint& e : m.ends) {
            glaze::MarkerStyle ms;
            ms.shape = gfx::MarkerShape::Circle;
            ms.size = glaze::px(8.0f);
            ms.fill = colorOf(SceneRole::Minimum, SceneTone::Strong, std::nullopt);
            ms.outline = kTextHalo;
            shapes[LMinimums].push_back(glaze::Shape::marker3(toPoint3(e), ms));
            shapeLine_[LMinimums].push_back(-1);
        }
    }

    // Etiketterna: ljus text med mörk kant, alltid synliga.
    for (const SceneLabel& l : scene_.labels) {
        glaze::TextStyle ts;
        ts.color = kText;
        ts.halo = kTextHalo;
        ts.collide = false;
        ts.anchor = gfx::TextAnchor::Bottom;
        shapes[LLabels].push_back(glaze::Shape::text3(toPoint3(l.at), l.text, ts));
        shapeLine_[LLabels].push_back(-1);
    }

    for (int layer = LGround; layer <= LLabels; ++layer)
        setShapes(layer, std::move(shapes[static_cast<std::size_t>(layer)]));

    if (!keepCamera) {
        glaze::Camera3D c = camera3D();
        c.target = glaze::Point3{(scene_.boundsMin[0] + scene_.boundsMax[0]) / 2,
                                 (scene_.boundsMin[1] + scene_.boundsMax[1]) / 2,
                                 (scene_.boundsMin[2] + scene_.boundsMax[2]) / 2};
        c.azimuth = static_cast<float>(scene_.spanBearingDeg) + 35.0f;
        c.elevation = 20.0f;
        setCamera(c);
        showAll();
    }
    invalidate();
}

const Scene& ClashSceneView::scene() const { return scene_; }

// Glider kameran till läget på ms millisekunder och behåller projektionen och synfältet.
void ClashSceneView::showCamera(const SceneCamera& camera, int ms) {
    glaze::Camera3D c = camera3D();
    c.target = toPoint3(camera.target);
    c.distance = camera.distance;
    c.azimuth = camera.azimuthDeg;
    c.elevation = camera.elevationDeg;
    easeTo(c, ms);
}

// Ramar in lådan runt scenen med 24 px luft, utan att röra riktningen.
void ClashSceneView::showAll() {
    zoomToBox(glaze::Box3{toPoint3(scene_.boundsMin), toPoint3(scene_.boundsMax)}, glaze::px(static_cast<float>(kBoxPadPx)));
}

// Byter mellan perspektiv och ortografisk projektion, utan att röra målet, avståndet eller riktningen.
void ClashSceneView::setOrthographic(bool on) {
    glaze::Camera3D c = camera3D();
    c.projection = on ? glaze::Projection::Orthographic : glaze::Projection::Perspective;
    setCamera(c);
}

// Scenens linje under punkten (ritytans lokala px), den närmaste längs strålen med en text. Stolpar,
// mark, pil och ytor har ingen text och räknas inte. -1 när ingen linje ligger under punkten.
int ClashSceneView::lineAt(glaze::Point local) const {
    glaze::HitOptions options;
    options.tolerance = glaze::px(static_cast<float>(kPickTolerancePx));
    for (const glaze::HitResult& hit : hitTest(local, options)) {
        if (hit.layer < 0 || hit.layer >= LayerCount) continue;
        const auto& map = shapeLine_[static_cast<std::size_t>(hit.layer)];
        if (hit.index < 0 || hit.index >= static_cast<int>(map.size())) continue;
        const int line = map[static_cast<std::size_t>(hit.index)];
        if (line < 0 || scene_.lines[static_cast<std::size_t>(line)].info.empty()) continue;
        return line;
    }
    return -1;
}

// Texten för linbågen, kedjan eller det minsta avståndet under punkten, annars tom.
std::string ClashSceneView::infoAt(glaze::Point local) const {
    const int line = lineAt(local);
    return line < 0 ? std::string() : scene_.lines[static_cast<std::size_t>(line)].info;
}

// Gör linan under punkten vit, och tar bort den förra. Rör inget när samma lina redan är vald.
void ClashSceneView::highlightAt(glaze::Point local) {
    const int line = lineAt(local);
    if (line == picked_) return;
    picked_ = line;
    std::vector<glaze::Shape> shapes;
    if (line >= 0) shapes.push_back(lineShape(scene_.lines[static_cast<std::size_t>(line)], true));
    setShapes(LPicked, std::move(shapes));
    invalidate();
}

// Tooltipen är texten under pekaren. Fysiska fönsterpx räknas om till ritytans lokala logiska px.
glaze::TrText ClashSceneView::toolTipAt(const glaze::Ctx& c, float x, float y) const {
    const gfx::Rectf base = resolve(c);
    const glaze::Point local{glaze::Draw::localX(c, base, x), glaze::Draw::localY(c, base, y)};
    const std::string text = infoAt(local);
    if (!text.empty()) return glaze::TrText(text);
    return glaze::Widget::toolTipAt(c, x, y);
}

} // namespace kalkyl::clashsceneview
