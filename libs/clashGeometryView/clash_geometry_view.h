#pragma once
#include <glaze/glaze.h>

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace kalkyl::clashgeometryview {

// En punkt i stolpens plan relativt FAS2:s kedjeinfästning: x åt höger i Stolptabell efters
// riktning och z uppåt, i meter.
struct Point {
    double xM = 0;
    double zM = 0;
    bool operator==(const Point&) const = default;
};

// Det som ritas för en stolpe, ur formuläret i fliken Sammanslagning. Ett fält som inte är ifyllt
// är tomt och ritas inte. FAS2 är alltid origo.
struct PoleGeometry {
    std::optional<Point> phase1;
    std::optional<Point> phase3;
    std::optional<Point> top1;
    std::optional<Point> top2;
    bool tension = false;                                // Spänn: linan fäster i infästningen
    std::array<std::optional<double>, 3> chainLengthM;   // hängkedjans längd per fas
    std::optional<double> holderLengthM;                 // topplinehållarens längd
    int bundleCount = 1;                                 // delledare: 1, 2 eller 3
    double bundleHorizontalM = 0;                        // kedjecentrum till linhållare
    double bundleVerticalM = 0;                          // nedre lina till övre lina (triplex)
    bool operator==(const PoleGeometry&) const = default;
};

// Ritningens delar i meter: kedjorna och topplinehållarna, oket mellan delledarna,
// infästningarna, linorna och etiketterna. Fasernas infästningar binds inte ihop med linjer.
enum class Part { Chain, Holder, Yoke, Attachment, Conductor, TopWire };
struct Segment {
    Point a;
    Point b;
    Part part = Part::Chain;
    bool operator==(const Segment&) const = default;
};
struct Dot {
    Point p;
    Part part = Part::Attachment;
    bool operator==(const Dot&) const = default;
};
struct Label {
    Point p;
    std::string text;
    bool operator==(const Label&) const = default;
};
struct Drawing {
    bool empty = true;              // inget utom FAS2 är ifyllt
    std::vector<Segment> segments;
    std::vector<Dot> dots;
    std::vector<Label> labels;
    double minX = 0, maxX = 0, minZ = 0, maxZ = 0;   // alla punkter, också linorna
};

// Bygger ritningen ur geometrin, ren och utan fönster. Hängkedjan hänger rakt ned sin längd från
// infästningen och delledarna sitter vid kedjans ände som i beräkningen (duplex ±H, triplex den
// nedre i mitten och de övre ±H och +V). Spänn och en kedja utan längd ger linan i infästningen.
Drawing buildDrawing(const PoleGeometry& geometry);

// Geometrin för den valda stolpen i fliken Sammanslagning, ritad i skala sedd i Stolptabell
// efters riktning: infästningarna, kedjorna, topplinehållarna, linorna med delledare, etiketter,
// axlarna genom FAS2 och en skalstock. Widgeten sparar inget och tar inga inmatningar.
class ClashGeometryView : public glaze::Panel {
public:
    ClashGeometryView();

    // Byter geometrin och ritar om.
    void setGeometry(PoleGeometry geometry);
    const PoleGeometry& geometry() const;

protected:
    void draw(const glaze::Ctx& c) override;

private:
    PoleGeometry geometry_;
};

} // namespace kalkyl::clashgeometryview
