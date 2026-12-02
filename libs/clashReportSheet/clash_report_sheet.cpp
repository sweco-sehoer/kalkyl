#include "clashReportSheet/clash_report_sheet.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace kalkyl::clashreportsheet {

// Registreringen med det okvalificerade klassnamnet, inne i namnrymden. Typen heter som medlemsraden
// i .glazeui skriver den, så att glaze-render och GlazeBuilder hittar widgeten i registret.
GLAZE_REGISTER_WIDGET("clashreportsheet", ClashReportSheet)

namespace {

// Luften runt bladet och cellens luft i sidled, i logiska px.
constexpr float kMargin = 8.0f;
constexpr float kPadX = 6.0f;
constexpr float kPointsPerRow = 15.0f;

// Bladets mått i logiska px: kolumnernas vänsterkanter och radernas överkanter (båda med bladets
// storlek sist). Kolumnbredden är teckenantalet gånger siffrans bredd plus luften, och en rad på
// 15 punkter är en vanlig gridrad.
struct Metrics {
    std::vector<float> colX;
    std::vector<float> rowY;
};

// Räknar måtten ur UI-fonten och stilen i Ctx:t.
Metrics measureReport(const glaze::Ctx& c, const Report& report) {
    Metrics m;
    const float digit = glaze::Draw::measure(c, std::string("0")).w;
    const float rowUnit = c.style->gridRowH / kPointsPerRow;
    float x = 0.0f;
    for (const float chars : report.columnChars) {
        m.colX.push_back(x);
        x += chars * digit + kPadX;
    }
    m.colX.push_back(x);
    float y = 0.0f;
    for (const float points : report.rowPoints) {
        m.rowY.push_back(y);
        y += points * rowUnit;
    }
    m.rowY.push_back(y);
    return m;
}

// Cellens ruta i bladets rum (utan luften och rullningen).
gfx::Rectf cellRect(const Metrics& m, const ReportCell& cell) {
    const std::size_t c0 = static_cast<std::size_t>(cell.column);
    const std::size_t c1 = std::min(static_cast<std::size_t>(cell.column + cell.columns), m.colX.size() - 1);
    const std::size_t r0 = static_cast<std::size_t>(cell.row);
    const std::size_t r1 = std::min(static_cast<std::size_t>(cell.row + cell.rows), m.rowY.size() - 1);
    return gfx::Rectf{m.colX[c0], m.rowY[r0], m.colX[c1] - m.colX[c0], m.rowY[r1] - m.rowY[r0]};
}

// Modellens färg som GlazeUI-färg.
gfx::Color toColor(const Rgb& rgb) { return gfx::Color{rgb.r, rgb.g, rgb.b, 255}; }

constexpr gfx::Color kBlack{0, 0, 0, 255};
constexpr gfx::Color kDimText{128, 128, 128, 255};
constexpr gfx::Color kSpanLine{31, 73, 125, 255};

// Fonten för stilen: fet och kursiv som stilen säger, och storleken som en andel av UI-textens.
glaze::Ctx fontFor(const glaze::Ctx& c, const ReportLook& look) {
    gfx::FontStyle style = gfx::FontStyle::Regular;
    if (look.bold && look.italic) style = gfx::FontStyle::BoldItalic;
    else if (look.bold) style = gfx::FontStyle::Bold;
    else if (look.italic) style = gfx::FontStyle::Italic;
    if (style == gfx::FontStyle::Regular && look.size == 1.0f) return c;
    const glaze::Length size = look.size == 1.0f ? glaze::Length{} : glaze::Length{c.style->uiFontSize * look.size};
    return glaze::Draw::withFont(c, gfx::FontFamily::UI, style, size);
}

// Justeringen som GlazeUI-justering.
glaze::Align toAlign(Align a) {
    if (a == Align::Center) return glaze::Align::Center;
    if (a == Align::Right) return glaze::Align::Right;
    return glaze::Align::Left;
}

// Texten i cellen: en eller flera delar efter varandra (en del kan vara grå), justerade som stilen säger.
// En enda del som inte ryms kortas med "…", och anmärkningar bryts över raderna.
void drawRuns(const glaze::Ctx& f, const ReportCell& cell, const ReportLook& look, const gfx::Rectf& r, gfx::Color color) {
    const gfx::Rectf inner{r.x + 4.0f, r.y, std::max(0.0f, r.w - 8.0f), r.h};
    if (cell.runs.empty()) return;
    if (cell.style == ReportStyle::Note) {
        glaze::Draw::textWrapped(f, inner, cell.runs.front().text, color, toAlign(look.align));
        return;
    }
    if (cell.runs.size() == 1) {
        if (!cell.runs.front().text.empty())
            glaze::Draw::textElided(f, inner, cell.runs.front().text, color, toAlign(look.align));
        return;
    }
    float total = 0.0f;
    std::vector<float> widths;
    for (const ReportRun& run : cell.runs) {
        widths.push_back(glaze::Draw::measure(f, run.text).w);
        total += widths.back();
    }
    float x = inner.x;
    if (look.align == Align::Center) x = inner.x + (inner.w - total) / 2.0f;
    else if (look.align == Align::Right) x = inner.x + inner.w - total;
    for (std::size_t i = 0; i < cell.runs.size(); ++i) {
        glaze::Draw::text(f, gfx::Rectf{x, inner.y, widths[i] + 1.0f, inner.h}, cell.runs[i].text,
                          cell.runs[i].dim ? kDimText : color);
        x += widths[i];
    }
}

// Spannlinjen: stolparnas namn i ändarna, en kraftig mörkblå linje mellan dem och ett tvärstreck där minimum ligger
// (andelen av spannet, inom linjens ändar).
void drawSpanLine(const glaze::Ctx& f, const ReportCell& cell, const gfx::Rectf& r) {
    const float wl = glaze::Draw::measure(f, cell.leftLabel).w;
    const float wr = glaze::Draw::measure(f, cell.rightLabel).w;
    glaze::Draw::text(f, gfx::Rectf{r.x + 4.0f, r.y, wl + 1.0f, r.h}, cell.leftLabel, kDimText);
    glaze::Draw::text(f, gfx::Rectf{r.x + r.w - 4.0f - wr, r.y, wr + 1.0f, r.h}, cell.rightLabel, kDimText);
    const float x0 = r.x + 4.0f + wl + 6.0f;
    const float x1 = r.x + r.w - 4.0f - wr - 6.0f;
    if (x1 <= x0) return;
    const float y = r.y + r.h / 2.0f;
    glaze::Draw::line(f, x0, y, x1, y, glaze::Pen{kSpanLine, 3.0f});
    const float t = static_cast<float>(std::clamp(cell.fraction, 0.0, 1.0));
    const float xt = x0 + t * (x1 - x0);
    glaze::Draw::line(f, xt, y - 9.0f, xt, y + 9.0f, glaze::Pen{kSpanLine, 2.0f});
}

// Delledarna i faskonfigurationen som prickar i skala (meter, z uppåt), mitt i cellen. En enda prick ritas utan skala.
void drawBundle(const glaze::Ctx& f, const ReportCell& cell, const gfx::Rectf& r) {
    if (cell.dots.empty()) return;
    double minX = cell.dots[0][0], maxX = minX, minZ = cell.dots[0][1], maxZ = minZ;
    for (const auto& d : cell.dots) {
        minX = std::min(minX, d[0]);
        maxX = std::max(maxX, d[0]);
        minZ = std::min(minZ, d[1]);
        maxZ = std::max(maxZ, d[1]);
    }
    const double spanX = maxX - minX, spanZ = maxZ - minZ;
    double scale = 120.0;   // px per meter, högst
    if (spanX > 1e-9) scale = std::min(scale, (r.w - 40.0f) / spanX);
    if (spanZ > 1e-9) scale = std::min(scale, (r.h - 24.0f) / spanZ);
    const double midX = (minX + maxX) / 2.0, midZ = (minZ + maxZ) / 2.0;
    const float cx = r.x + r.w / 2.0f, cz = r.y + r.h / 2.0f;
    for (const auto& d : cell.dots) {
        const float x = cx + static_cast<float>((d[0] - midX) * scale);
        const float z = cz - static_cast<float>((d[1] - midZ) * scale);
        glaze::Draw::circle(f, gfx::Rectf{x - 4.0f, z - 4.0f, 8.0f, 8.0f}, kBlack);
    }
}

// Ritar en cell: fyllning, innehåll efter slaget och ram.
void drawCell(const glaze::Ctx& c, const ReportCell& cell, const gfx::Rectf& r) {
    const ReportLook look = reportLook(cell.style);
    if (look.filled) glaze::Draw::rect(c, r, 0.0f, toColor(look.fill));
    const glaze::Ctx f = fontFor(c, look);
    const gfx::Color color = toColor(look.text);
    if (cell.kind == ReportKind::SpanLine) drawSpanLine(f, cell, r);
    else if (cell.kind == ReportKind::Bundle) drawBundle(f, cell, r);
    else drawRuns(f, cell, look, r, color);
    if (look.frame != Frame::None) {
        const float width = look.frame == Frame::Thick ? 2.0f : 1.0f;
        glaze::Draw::frame(c, r, 0.0f, glaze::Pen{kBlack, width});
    }
}

} // namespace

// Bladet är en Panel som klipper och rullar.
ClashReportSheet::ClashReportSheet() { setClip(true); }

// Byter innehållet och ritar om. Bladets storlek hämtas vid nästa layout.
void ClashReportSheet::setReport(Report report) {
    report_ = std::move(report);
    invalidate();
}

const Report& ClashReportSheet::report() const { return report_; }

// Tooltipen för cellen under punkten (fysiska px), annars widgetens egen. Träffen räknas i samma
// logiska rum som ritningen, med rullningen avdragen.
glaze::TrText ClashReportSheet::toolTipAt(const glaze::Ctx& c, float x, float y) const {
    if (!report_.cells.empty()) {
        const Metrics m = measureReport(c, report_);
        const gfx::Rectf base = resolve(c);
        const float lx = glaze::Draw::localX(c, base, x);
        const float ly = glaze::Draw::localY(c, base, y);
        const gfx::Rectf in = innerBounds(c);
        const gfx::Sizef range = scrollRange(c);
        const float sx = std::clamp(scrollX(), 0.0f, range.w);
        const float sy = std::clamp(scrollY(), 0.0f, range.h);
        const float cx = lx - (in.x + kMargin - sx);
        const float cy = ly - (in.y + kMargin - sy);
        if (lx >= in.x && ly >= in.y && lx < in.x + in.w && ly < in.y + in.h && cx >= 0.0f && cy >= 0.0f &&
            cx < m.colX.back() && cy < m.rowY.back()) {
            const auto colIt = std::upper_bound(m.colX.begin(), m.colX.end(), cx);
            const auto rowIt = std::upper_bound(m.rowY.begin(), m.rowY.end(), cy);
            const int column = static_cast<int>(colIt - m.colX.begin()) - 1;
            const int row = static_cast<int>(rowIt - m.rowY.begin()) - 1;
            const int index = cellAt(report_, row, column);
            if (index >= 0 && !report_.cells[static_cast<std::size_t>(index)].toolTip.empty())
                return glaze::TrText(report_.cells[static_cast<std::size_t>(index)].toolTip);
        }
    }
    return glaze::Widget::toolTipAt(c, x, y);
}

// Bladets naturliga storlek i logiska px: cellernas bredd och höjd plus luften. En satt bredd eller
// höjd vinner.
gfx::Sizef ClashReportSheet::contentSize(const glaze::Ctx& c) const {
    gfx::Sizef s{width, height};
    if (report_.cells.empty()) return s;
    const Metrics m = measureReport(c, report_);
    if (s.w <= 0.0f) s.w = 2.0f * kMargin + m.colX.back();
    if (s.h <= 0.0f) s.h = 2.0f * kMargin + m.rowY.back();
    return s;
}

// Samma storlek i fysiska px, så att rullningen täcker allt.
gfx::Sizef ClashReportSheet::contentExtent(const glaze::Ctx& c) const {
    const gfx::Sizef base = glaze::Panel::contentExtent(c);
    if (report_.cells.empty()) return base;
    const Metrics m = measureReport(c, report_);
    const float w = (2.0f * kMargin + m.colX.back()) * c.scale;
    const float h = (2.0f * kMargin + m.rowY.back()) * c.scale;
    return gfx::Sizef{std::max(base.w, w), std::max(base.h, h)};
}

// Ritar pappret (vitt också i mörkt läge) och bara de celler som syns, med rullningen avdragen.
void ClashReportSheet::draw(const glaze::Ctx& c) {
    glaze::Panel::draw(c);
    const gfx::Rectf in = innerBounds(c);
    glaze::Draw::clip(c, in, innerRadius(c));
    glaze::Draw::rect(c, in, 0.0f, gfx::Color{255, 255, 255, 255});
    if (!report_.cells.empty()) {
        const Metrics m = measureReport(c, report_);
        const gfx::Sizef range = scrollRange(c);
        const float sx = std::clamp(scrollX(), 0.0f, range.w);
        const float sy = std::clamp(scrollY(), 0.0f, range.h);
        const float ox = in.x + kMargin - sx;
        const float oy = in.y + kMargin - sy;
        for (const ReportCell& cell : report_.cells) {
            gfx::Rectf r = cellRect(m, cell);
            r.x += ox;
            r.y += oy;
            if (r.x + r.w < in.x || r.x > in.x + in.w || r.y + r.h < in.y || r.y > in.y + in.h) continue;
            drawCell(c, cell, r);
        }
    }
    glaze::Draw::endClip(c);
}

} // namespace kalkyl::clashreportsheet
