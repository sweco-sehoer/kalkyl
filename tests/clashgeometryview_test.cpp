#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "clashGeometryView/clash_geometry_view.h"

using namespace kalkyl::clashgeometryview;

namespace {

int g_failures = 0;

// Räknar ett misslyckande och skriver var det hände.
void report(bool ok, const char* expr, const char* file, int line)
{
    if (ok)
        return;
    ++g_failures;
    std::cerr << file << ":" << line << ": CHECK misslyckades: " << expr << std::endl;
}
#define CHECK(...) report(static_cast<bool>(__VA_ARGS__), #__VA_ARGS__, __FILE__, __LINE__)

// Antalet delar av ett slag i ritningen.
int countSegments(const Drawing& d, Part part)
{
    return static_cast<int>(std::count_if(d.segments.begin(), d.segments.end(),
                                          [&](const Segment& s) { return s.part == part; }));
}
int countDots(const Drawing& d, Part part)
{
    return static_cast<int>(
        std::count_if(d.dots.begin(), d.dots.end(), [&](const Dot& s) { return s.part == part; }));
}
// Sant när ritningen har en punkt av slaget på p, inom en avrundning.
bool hasDot(const Drawing& d, Part part, Point p)
{
    return std::any_of(d.dots.begin(), d.dots.end(), [&](const Dot& s) {
        return s.part == part && std::fabs(s.p.xM - p.xM) < 1e-12 && std::fabs(s.p.zM - p.zM) < 1e-12;
    });
}

// Stolpen B2 som i formuläret: FAS1 och FAS3 ±12, topparna ±6,85 på 5 m, kedjan 4,2 m.
PoleGeometry b2()
{
    PoleGeometry g;
    g.phase1 = Point{-12, 0};
    g.phase3 = Point{12, 0};
    g.top1 = Point{-6.85, 5};
    g.top2 = Point{6.85, 5};
    g.chainLengthM = {4.2, 4.2, 4.2};
    g.holderLengthM = 0.1;
    return g;
}

// Ingen geometri ger en tom ritning, och bara FAS2:s infästning finns kvar.
void testEmpty()
{
    const Drawing d = buildDrawing(PoleGeometry{});
    CHECK(d.empty);
    CHECK(d.labels.size() == 1 && d.labels[0].text == "FAS2");
}

// Simplex med häng: infästningarna utan linjer mellan dem, tre kedjor rakt ned, linorna i kedjornas ände, två
// topplinehållare med topplinorna och gränserna runt allt.
void testSimplex()
{
    const Drawing d = buildDrawing(b2());
    CHECK(!d.empty);
    CHECK(d.segments.size() == 5);
    CHECK(countSegments(d, Part::Chain) == 3);
    CHECK(countSegments(d, Part::Holder) == 2);
    CHECK(countSegments(d, Part::Yoke) == 0);
    CHECK(countDots(d, Part::Attachment) == 5);
    CHECK(countDots(d, Part::Conductor) == 3);
    CHECK(countDots(d, Part::TopWire) == 2);
    CHECK(hasDot(d, Part::Conductor, Point{-12, -4.2}));
    CHECK(hasDot(d, Part::Conductor, Point{0, -4.2}));
    CHECK(hasDot(d, Part::TopWire, Point{6.85, 4.9}));
    CHECK(d.minX == -12 && d.maxX == 12 && d.minZ == -4.2 && d.maxZ == 5);
    CHECK(d.segments[0].part == Part::Chain);
    // Ingen linje mellan fasernas infästningar: varje linje går lodrätt (kedja eller hållare).
    for (const Segment& s : d.segments)
        CHECK(s.a.xM == s.b.xM);
    std::vector<std::string> labels;
    for (const Label& l : d.labels)
        labels.push_back(l.text);
    CHECK((labels == std::vector<std::string>{"FAS1", "FAS2", "FAS3", "TOPP1", "TOPP2"}));
}

// Kedjan per fas: olika längd ger olika ände, och en fas utan längd har linan i infästningen.
void testChainPerPhase()
{
    PoleGeometry g = b2();
    g.chainLengthM = {4.2, std::nullopt, 5.0};
    const Drawing d = buildDrawing(g);
    CHECK(countSegments(d, Part::Chain) == 2);
    CHECK(hasDot(d, Part::Conductor, Point{-12, -4.2}));
    CHECK(hasDot(d, Part::Conductor, Point{0, 0}));
    CHECK(hasDot(d, Part::Conductor, Point{12, -5.0}));
    CHECK(d.minZ == -5.0);
}

// Duplex ±H och triplex med den nedre i änden och de övre ±H och +V, med oket mellan dem.
void testBundles()
{
    PoleGeometry g = b2();
    g.bundleCount = 2;
    g.bundleHorizontalM = 0.225;
    Drawing d = buildDrawing(g);
    CHECK(countDots(d, Part::Conductor) == 6);
    CHECK(countSegments(d, Part::Yoke) == 3);
    CHECK(hasDot(d, Part::Conductor, Point{-12.225, -4.2}) && hasDot(d, Part::Conductor, Point{-11.775, -4.2}));

    g.bundleCount = 3;
    g.bundleHorizontalM = 0.3;
    g.bundleVerticalM = 0.52;
    d = buildDrawing(g);
    CHECK(countDots(d, Part::Conductor) == 9);
    CHECK(countSegments(d, Part::Yoke) == 9);
    CHECK(hasDot(d, Part::Conductor, Point{0, -4.2}));
    CHECK(hasDot(d, Part::Conductor, Point{-0.3, -4.2 + 0.52}));
    CHECK(hasDot(d, Part::Conductor, Point{0.3, -4.2 + 0.52}));
}

// Spänn: inga kedjor och ingen topplinehållare, linorna i infästningarna.
void testTension()
{
    PoleGeometry g = b2();
    g.tension = true;
    const Drawing d = buildDrawing(g);
    CHECK(countSegments(d, Part::Chain) == 0);
    CHECK(countSegments(d, Part::Holder) == 0);
    CHECK(hasDot(d, Part::Conductor, Point{-12, 0}));
    CHECK(hasDot(d, Part::TopWire, Point{-6.85, 5}));
    CHECK(d.minZ == 0);
}

// Bara en topp: en topplina, inga linjer utöver hållaren och ritningen är inte tom.
void testTopOnly()
{
    PoleGeometry g;
    g.top1 = Point{0, 6};
    const Drawing d = buildDrawing(g);
    CHECK(!d.empty);
    CHECK(countSegments(d, Part::Holder) == static_cast<int>(d.segments.size()));
    CHECK(countDots(d, Part::TopWire) == 1);
    CHECK(d.maxZ == 6 && d.minZ == 0);
}

// Testfönstret: ritningen fyller hela ytan.
class TestWindow : public glaze::AppWindow {
public:
    TestWindow() : glaze::AppWindow("Geometri", 520, 340)
    {
        view = add<ClashGeometryView>();
        view->name = "view";
        view->setBorder(true);
        view->dock = glaze::Dock::Fill;
    }
    ClashGeometryView* view = nullptr;
};

// Ritar geometrin i ett dolt fönster och skriver bilden till KALKYL_PROV_DIR/<name>. Kontrollerar
// att något mer än bakgrunden ritades. Utan skärm hoppas bilden över och svaret är false.
bool renderImage(const PoleGeometry& g, const std::string& name, bool sheet = false)
{
    TestWindow w;
    w.view->setGeometry(g);
    CHECK(w.view->geometry() == g);
    if (sheet) {
        w.view->setPalette(Palette::Sheet);
        w.view->setTitle("Stp 379");
        CHECK(w.view->palette() == Palette::Sheet && w.view->title() == "Stp 379");
    }
    w.setOffscreen(true);
    w.show();
    if (!w.isOpen())
        return false;
    w.window().renderFrame();
    std::vector<std::uint8_t> px;
    int pw = 0, ph = 0;
    CHECK(w.window().captureFrame(px, pw, ph) && pw > 0 && ph > 0);
    int differs = 0;
    for (std::size_t i = 0; i + 3 < px.size(); i += 4)
        if (px[i] != px[0] || px[i + 1] != px[1] || px[i + 2] != px[2])
            ++differs;
    CHECK(differs > 500);
    if (sheet) {
        // Utskriftens färger: ljusorange yta, blå FAS-prickar, röda TOPP-prickar och vit rubrikruta.
        const auto count = [&](int r, int gr, int b) {
            int n = 0;
            for (std::size_t i = 0; i + 3 < px.size(); i += 4)
                if (px[i] == r && px[i + 1] == gr && px[i + 2] == b)
                    ++n;
            return n;
        };
        CHECK(count(252, 213, 180) > 20000);
        CHECK(count(0, 0, 255) > 20);
        CHECK(count(255, 0, 0) > 20);
        CHECK(count(255, 255, 255) > 300);
    }
    std::error_code ec;
    std::filesystem::create_directories(KALKYL_PROV_DIR, ec);
    CHECK(gfx::encodePng(std::string(KALKYL_PROV_DIR) + "/" + name, px, pw, ph));
    return true;
}

} // namespace

int main()
{
    testEmpty();
    testSimplex();
    testChainPerPhase();
    testBundles();
    testTension();
    testTopOnly();

    // Bilderna: B2 med triplex och kedjan per fas, och samma stolpe som spännstolpe.
    PoleGeometry triplex = b2();
    triplex.bundleCount = 3;
    triplex.bundleHorizontalM = 0.39;
    triplex.bundleVerticalM = 0.45;
    triplex.chainLengthM = {4.2, 4.2, 5.0};
    if (renderImage(triplex, "geometri.png")) {
        PoleGeometry tension = triplex;
        tension.tension = true;
        renderImage(tension, "geometri_spann.png");
        // Paletten Sheet som i redovisningen: B2 med simplex som i utskriften, bara prickarna.
        renderImage(b2(), "geometri_blad.png", true);
    } else {
        std::cout << "ingen display - bilderna hoppas över" << std::endl;
    }

    if (g_failures != 0) {
        std::cerr << g_failures << " misslyckade kontroller" << std::endl;
        return 1;
    }
    std::cout << "clashgeometryview: alla kontroller gick igenom" << std::endl;
    return 0;
}
