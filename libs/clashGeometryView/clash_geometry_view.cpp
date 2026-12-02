#include "clashGeometryView/clash_geometry_view.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace kalkyl::clashgeometryview {

// Registreringen med det okvalificerade klassnamnet, inne i namnrymden. Typen heter som medlemsraden
// i .glazeui skriver den, så att glaze-render och GlazeBuilder hittar widgeten i registret.
GLAZE_REGISTER_WIDGET("clashgeometryview", ClashGeometryView)

namespace {

// Luften runt ritningen, etikettens avstånd från punkten och markeringarnas storlek, i logiska px.
constexpr float kMargin = 28.0f;
constexpr float kLabelGap = 6.0f;
constexpr float kConductorSide = 9.0f;
constexpr float kAttachmentSide = 7.0f;

// Ett tal som är ifyllt och större än noll.
bool positive(const std::optional<double>& v) { return v && *v > 0; }

// Lägger till en punkt i ritningens gränser.
void grow(Drawing& d, const Point& p, bool& first) {
    if (first) {
        d.minX = d.maxX = p.xM;
        d.minZ = d.maxZ = p.zM;
        first = false;
        return;
    }
    d.minX = std::min(d.minX, p.xM);
    d.maxX = std::max(d.maxX, p.xM);
    d.minZ = std::min(d.minZ, p.zM);
    d.maxZ = std::max(d.maxZ, p.zM);
}

// Delledarna runt kedjans ände som i beräkningen: simplex i änden, duplex ±H och triplex den nedre
// i änden och de två övre ±H och +V.
std::vector<Point> conductorsAt(const Point& end, const PoleGeometry& g) {
    const double h = g.bundleHorizontalM;
    const double v = g.bundleVerticalM;
    if (g.bundleCount == 2) return {{end.xM - h, end.zM}, {end.xM + h, end.zM}};
    if (g.bundleCount == 3) return {end, {end.xM - h, end.zM + v}, {end.xM + h, end.zM + v}};
    return {end};
}

// En "snygg" längd för skalstocken (1, 2 eller 5 gånger en tiopotens) nära target meter.
double niceLength(double target) {
    if (!(target > 0)) return 1.0;
    const double p = std::pow(10.0, std::floor(std::log10(target)));
    for (double f : {1.0, 2.0, 5.0, 10.0})
        if (f * p >= target) return f * p;
    return 10.0 * p;
}

// Talet med decimalkomma och utan onödiga decimaler, för skalstocken.
std::string meterText(double m) {
    std::string s = std::to_string(m);
    s.erase(s.find_last_not_of('0') + 1);
    if (!s.empty() && s.back() == '.') s.pop_back();
    std::replace(s.begin(), s.end(), '.', ',');
    return s + " m";
}

} // namespace

// Fasernas infästningar (FAS2 i origo) utan linjer mellan dem, kedjorna och linorna, och topparna
// med topplinehållare och topplina. Gränserna täcker alla punkter.
Drawing buildDrawing(const PoleGeometry& g) {
    Drawing d;
    d.empty = !g.phase1 && !g.phase3 && !g.top1 && !g.top2;
    bool first = true;

    const std::array<std::optional<Point>, 3> phases = {g.phase1, Point{}, g.phase3};
    for (std::size_t i = 0; i < 3; ++i) {
        if (!phases[i]) continue;
        const Point a = *phases[i];
        d.dots.push_back({a, Part::Attachment});
        grow(d, a, first);
        Point end = a;
        if (!g.tension && positive(g.chainLengthM[i])) {
            end = {a.xM, a.zM - *g.chainLengthM[i]};
            d.segments.push_back({a, end, Part::Chain});
        }
        const std::vector<Point> wires = conductorsAt(end, g);
        // Etiketten står ovanför fasens högsta punkt, så att den inte skymmer delledarna.
        double labelZ = a.zM;
        for (const Point& w : wires) labelZ = std::max(labelZ, w.zM);
        d.labels.push_back({{a.xM, labelZ}, "FAS" + std::to_string(i + 1)});
        for (std::size_t k = 0; k < wires.size(); ++k) {
            d.dots.push_back({wires[k], Part::Conductor});
            grow(d, wires[k], first);
            if (k > 0) d.segments.push_back({wires[k - 1], wires[k], Part::Yoke});
        }
        if (wires.size() == 3) d.segments.push_back({wires[2], wires[0], Part::Yoke});
    }

    const std::array<std::pair<const std::optional<Point>*, const char*>, 2> tops = {
        std::pair{&g.top1, "TOPP1"}, std::pair{&g.top2, "TOPP2"}};
    for (const auto& [top, name] : tops) {
        if (!*top) continue;
        const Point t = **top;
        d.dots.push_back({t, Part::Attachment});
        d.labels.push_back({t, name});
        grow(d, t, first);
        Point wire = t;
        if (!g.tension && positive(g.holderLengthM)) {
            wire = {t.xM, t.zM - *g.holderLengthM};
            d.segments.push_back({t, wire, Part::Holder});
        }
        d.dots.push_back({wire, Part::TopWire});
        grow(d, wire, first);
    }
    return d;
}

// Panelen klipper ritningen mot sin innehållsyta.
ClashGeometryView::ClashGeometryView() { setClip(true); }

void ClashGeometryView::setGeometry(PoleGeometry geometry) {
    if (geometry == geometry_) return;
    geometry_ = std::move(geometry);
    invalidate();
}

const PoleGeometry& ClashGeometryView::geometry() const { return geometry_; }

// Byter paletten och ritar om.
void ClashGeometryView::setPalette(Palette palette) {
    if (palette == palette_) return;
    palette_ = palette;
    invalidate();
}

ClashGeometryView::Palette ClashGeometryView::palette() const { return palette_; }

// Byter rubriken i den vita rutan och ritar om.
void ClashGeometryView::setTitle(std::string title) {
    if (title == title_) return;
    title_ = std::move(title);
    invalidate();
}

const std::string& ClashGeometryView::title() const { return title_; }

// Ritar ytan, rubrikraden, axlarna genom FAS2, delarna i en gemensam skala (z uppåt, minst 2 m i
// varje led så att en smal stolpe inte blåses upp), etiketterna och skalstocken. Utan geometri
// står en upplysning mitt i ytan.
void ClashGeometryView::draw(const glaze::Ctx& c) {
    glaze::Panel::draw(c);
    const gfx::Rectf in = innerBounds(c);
    const bool sheet = palette_ == Palette::Sheet;
    // Paletten: temats färger, eller utskriftens (ljusorange yta, svart text, blå FAS, röd TOPP).
    gfx::Color text = c.theme->colors.text;
    gfx::Color dim = c.theme->colors.textDim;
    gfx::Color accent = c.theme->colors.accent;
    gfx::Color axis = c.theme->colors.border;
    gfx::Color phaseColor = text;
    gfx::Color topColor = text;
    gfx::Color topFill = c.theme->colors.windowBg;
    if (sheet) {
        text = gfx::Color{0, 0, 0, 255};
        dim = gfx::Color{89, 89, 89, 255};
        accent = text;
        axis = gfx::Color{166, 166, 166, 255};
        phaseColor = gfx::Color{0, 0, 255, 255};
        topColor = gfx::Color{255, 0, 0, 255};
        topFill = gfx::Color{255, 0, 0, 255};
    }
    const float lineH = glaze::Draw::lineHeight(c);

    glaze::Draw::clip(c, in, innerRadius(c));
    float headerH = 4.0f + lineH;
    if (sheet) glaze::Draw::rect(c, in, 0.0f, gfx::Color{252, 213, 180, 255});
    if (!title_.empty()) {
        // Rubriken i en vit ruta uppe till vänster, som Stp 379 i utskriften.
        const glaze::Ctx bold = glaze::Draw::withFont(c, gfx::FontFamily::UI, gfx::FontStyle::Bold);
        const float tw = glaze::Draw::measure(bold, title_).w;
        const gfx::Rectf box{in.x + 8.0f, in.y + 8.0f, tw + 40.0f, lineH + 12.0f};
        glaze::Draw::rect(c, box, 0.0f, gfx::Color{255, 255, 255, 255}, glaze::Pen{text, 1.0f});
        glaze::Draw::text(bold, gfx::Rectf{box.x + 12.0f, box.y, box.w - 12.0f, box.h}, title_, text);
        headerH = 8.0f + box.h;
    } else {
        glaze::Draw::text(c, gfx::Rectf{in.x + 8.0f, in.y + 4.0f, in.w - 16.0f, lineH},
                          "Sett i Stolptabell efters riktning · X åt höger, Z uppåt", dim);
    }

    const Drawing d = buildDrawing(geometry_);
    if (d.empty) {
        glaze::Draw::text(c, in, "Geometrin ritas när FAS1, FAS3 eller topparna är ifyllda.", dim,
                          glaze::Align::Center);
        glaze::Draw::endClip(c);
        return;
    }

    // Skalan: hela ritningen ryms med luft, och etiketterna får plats ovanför.
    const double spanX = std::max(d.maxX - d.minX, 2.0);
    const double spanZ = std::max(d.maxZ - d.minZ, 2.0);
    const float top = in.y + headerH + kMargin;
    const float bottom = in.y + in.h - kMargin - lineH;
    const float left = in.x + kMargin;
    const float right = in.x + in.w - kMargin;
    if (right <= left || bottom <= top) {
        glaze::Draw::endClip(c);
        return;
    }
    const double scale = std::min((right - left) / spanX, (bottom - top) / spanZ);
    const double midX = (d.minX + d.maxX) / 2.0;
    const double midZ = (d.minZ + d.maxZ) / 2.0;
    const float cx = (left + right) / 2.0f;
    const float cz = (top + bottom) / 2.0f;
    const auto sx = [&](double x) { return cx + static_cast<float>((x - midX) * scale); };
    const auto sz = [&](double z) { return cz - static_cast<float>((z - midZ) * scale); };

    // Axlarna genom FAS2.
    glaze::Draw::line(c, in.x, sz(0), in.x + in.w, sz(0), glaze::Pen{axis, 1.0f});
    glaze::Draw::line(c, sx(0), in.y + headerH + 4.0f, sx(0), in.y + in.h, glaze::Pen{axis, 1.0f});

    for (const Segment& s : d.segments) {
        gfx::Color color = text;
        float width = 2.0f;
        if (s.part == Part::Chain || s.part == Part::Holder) color = accent;
        if (s.part == Part::Yoke) width = 1.0f;
        glaze::Draw::line(c, sx(s.a.xM), sz(s.a.zM), sx(s.b.xM), sz(s.b.zM), glaze::Pen{color, width});
    }
    for (const Dot& dot : d.dots) {
        const float x = sx(dot.p.xM);
        const float z = sz(dot.p.zM);
        if (dot.part == Part::Attachment) {
            const float h = kAttachmentSide / 2.0f;
            glaze::Draw::rect(c, gfx::Rectf{x - h, z - h, kAttachmentSide, kAttachmentSide}, 0.0f, text);
        } else {
            const float h = kConductorSide / 2.0f;
            const gfx::Rectf box{x - h, z - h, kConductorSide, kConductorSide};
            if (dot.part == Part::TopWire)
                glaze::Draw::circle(c, box, topFill, glaze::Pen{topColor, 2.0f});
            else
                glaze::Draw::circle(c, box, phaseColor);
        }
    }
    for (const Label& label : d.labels) {
        const float w = glaze::Draw::measure(c, label.text).w;
        const gfx::Rectf r{sx(label.p.xM) - w / 2.0f, sz(label.p.zM) - kLabelGap - lineH, w, lineH};
        glaze::Draw::text(c, r, label.text, text, glaze::Align::Center);
    }

    // Skalstocken nere till höger, ungefär en femtedel av bredden.
    const double meters = niceLength((right - left) / 5.0 / scale);
    const float barW = static_cast<float>(meters * scale);
    const float barY = in.y + in.h - 10.0f;
    const float barX = in.x + in.w - 12.0f - barW;
    glaze::Draw::line(c, barX, barY, barX + barW, barY, glaze::Pen{dim, 2.0f});
    glaze::Draw::line(c, barX, barY - 4.0f, barX, barY + 1.0f, glaze::Pen{dim, 1.0f});
    glaze::Draw::line(c, barX + barW, barY - 4.0f, barX + barW, barY + 1.0f, glaze::Pen{dim, 1.0f});
    const std::string scaleText = meterText(meters);
    const float tw = glaze::Draw::measure(c, scaleText).w;
    glaze::Draw::text(c, gfx::Rectf{barX - tw - 8.0f, barY - lineH / 2.0f, tw, lineH}, scaleText, dim);
    glaze::Draw::endClip(c);
}

} // namespace kalkyl::clashgeometryview
