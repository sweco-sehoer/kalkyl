#include "clashSceneView/clash_scene.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "clashCalc/clash_parts.h"

namespace kalkyl::clashsceneview {

namespace cc = kalkyl::clashcalc;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kGroundHalfWidthM = 20.0;   // markremsan är 40 m bred
constexpr double kFov = 45.0;                // GlazeUI:s förvalda synfält, grader
constexpr double kFitAspect = 1.6;           // bredd genom höjd som kamerorna räknar med

const std::array<cc::Wire, 5> kWires = {cc::Wire::Phase1, cc::Wire::Phase2, cc::Wire::Phase3, cc::Wire::Top1,
                                        cc::Wire::Top2};

// Projektets N, E och Z för stolpe 1:s FAS2, scenens origo.
struct Origin {
    double n = 0, e = 0, z = 0;
};

// Byter ordning från clashCalcs N, E, Z till scenens x (öster), y (norr) och z (upp) och flyttar origo.
ScenePoint toScene(const std::array<double, 3>& p, const Origin& o) {
    return {p[1] - o.e, p[0] - o.n, p[2] - o.z};
}

// Tal med decimalkomma och given noggrannhet, oberoende av språkinställningen.
std::string num(double value, int decimals) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", decimals, value);
    std::string s = buf;
    std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

// Lastfallets nummer för en vila: 201-F.
int restCaseNo() {
    static const int no = [] {
        for (int i = 1; i <= cc::kCaseCount; ++i)
            if (cc::caseName(i) == "201-F") return i;
        return 1;
    }();
    return no;
}

// Texterna för stadium och vind.
std::string stageText(cc::Stage s) { return s == cc::Stage::Ei ? "Ei" : "Ep"; }
std::string windText(const std::optional<cc::Wind>& w) {
    if (!w) return "utan vind";
    return *w == cc::Wind::Left ? "vänster vind" : "höger vind";
}

// Stolpens namn i scenen: börjar Stolpnr med en siffra skrivs "STP 379", annars Stolpnr som det är.
std::string poleName(const std::string& label) {
    if (!label.empty() && label[0] >= '0' && label[0] <= '9') return "STP " + label;
    return label;
}

// Avståndet mellan två punkter.
double dist(const ScenePoint& a, const ScenePoint& b) {
    return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
}

// Bygger en scen: håller indatat, valet och scenen som fylls, med en funktion per slag av innehåll.
class Builder {
public:
    Builder(const cc::SpanInput& in, const cc::SpanResult& result, const cc::SpanInfo* info,
            const SceneChoice& choice)
        : in_(in), result_(result), info_(info), choice_(choice) {
        origin_ = Origin{in.pole1.northM, in.pole1.eastM, in.pole1.zFas2M};
    }

    // Hela bygget i ordning: spannets mått, linorna för vyn, stolparna, marken, de minsta avstånden,
    // lådan, vindpilen och bildtexten.
    Scene build() {
        setSpanMeasures();
        addView();
        addPoles();
        addGround();
        addMinimums();
        computeBounds();
        addWindArrow();
        scene_.caption = caption();
        return std::move(scene_);
    }

private:
    const cc::SpanInput& in_;
    const cc::SpanResult& result_;
    const cc::SpanInfo* info_;
    const SceneChoice& choice_;
    Origin origin_;
    Scene scene_;
    bool groundShown_ = false;
    std::optional<cc::Wind> shownWind_;   // vinden pilen visar, när bara en vind visas

    // Stadierna och vindarna som valet släpper in.
    std::vector<cc::Stage> stages() const {
        if (choice_.stage) return {*choice_.stage};
        return {cc::Stage::Ei, cc::Stage::Ep};
    }
    std::vector<cc::Wind> winds() const {
        if (choice_.wind) return {*choice_.wind};
        return {cc::Wind::Left, cc::Wind::Right};
    }

    // Vinden en linbåge ritas med: ett lastfall utan vind ritas en gång och har ingen vind.
    std::optional<cc::Wind> windFor(cc::Wire wire, cc::Stage stage, int caseNo, cc::Wind wind) const {
        if (!cc::caseHasWind(in_, wire, stage, caseNo)) return std::nullopt;
        return wind;
    }

    // Spannets längd, riktning och mitt. Stolpe 2 står vid (E2 - E1, N2 - N1, Z2 - Z1).
    void setSpanMeasures() {
        const double dx = in_.pole2.eastM - in_.pole1.eastM;
        const double dy = in_.pole2.northM - in_.pole1.northM;
        double bearing = std::atan2(dx, dy) * 180.0 / kPi;
        if (bearing < 0) bearing += 360.0;
        scene_.spanBearingDeg = bearing;
        scene_.spanLengthM = result_.spanLengthM;
        scene_.spanMid = {dx / 2.0, dy / 2.0, (in_.pole2.zFas2M - in_.pole1.zFas2M) / 2.0};
    }

    // Linbågens info: lina, delledare (bara när linan har flera), lastfall, stadium och vind.
    std::string arcInfo(cc::Wire wire, int sub, int caseNo, cc::Stage stage, const std::optional<cc::Wind>& wind) const {
        std::string s = cc::wireName(wire);
        if (cc::subCount(in_, wire) > 1) s += " · delledare " + std::to_string(sub + 1);
        s += " · " + cc::caseName(caseNo) + " · " + stageText(stage) + " · " + windText(wind);
        return s;
    }

    // En linbåge per delledare ur wireCurve, och kedjorna vid båda stolparna.
    // Allt är beräkningens punkter.
    void addGroup(cc::Wire wire, int caseNo, cc::Stage stage, const std::optional<cc::Wind>& wind, SceneTone tone) {
        const cc::Wind w = wind.value_or(cc::Wind::Left);
        const int n = cc::subCount(in_, wire);
        for (int sub = 0; sub < n; ++sub) {
            SceneLine line;
            for (const auto& p : cc::wireCurve(in_, wire, sub, stage, caseNo, w, choice_.samples))
                line.points.push_back(toScene(p, origin_));
            line.role = SceneRole::Wire;
            line.tone = tone;
            line.wire = wire;
            line.sub = sub;
            line.caseNo = caseNo;
            line.stage = stage;
            line.wind = wind;
            line.info = arcInfo(wire, sub, caseNo, stage, wind);
            scene_.lines.push_back(std::move(line));
            if (tone != SceneTone::Dim) ++scene_.wireCount;
        }
        addChains(wire, caseNo, stage, wind, tone);
    }

    // Kedjan vid varje stolpe: en linje från infästningen till kedjans ände efter utslaget och ett
    // ok från änden till varje delledares fäste. Spänn har ingen kedja.
    void addChains(cc::Wire wire, int caseNo, cc::Stage stage, const std::optional<cc::Wind>& wind, SceneTone tone) {
        const cc::Wind w = wind.value_or(cc::Wind::Left);
        for (int pole = 0; pole < 2; ++pole) {
            const cc::PoleInput& p = pole == 0 ? in_.pole1 : in_.pole2;
            if (p.chain == cc::Chain::Tension) continue;
            const cc::ChainPoints cp = cc::chainPoints(in_, pole, wire, stage, caseNo, w);
            std::string info = cc::wireName(wire) + " · " + cc::caseName(caseNo) + " · " + stageText(stage) + " · " +
                               windText(wind) + " · kedja vid " + poleName(p.label);
            const ScenePoint att = toScene(cp.attachment, origin_);
            const ScenePoint end = toScene(cp.end, origin_);
            if (dist(att, end) > 1e-9) pushChain({att, end}, wire, caseNo, stage, wind, tone, info);
            for (int i = 0; i < cp.subCount && i < 3; ++i) {
                const ScenePoint sub = toScene(cp.subs[static_cast<std::size_t>(i)], origin_);
                if (dist(end, sub) > 1e-9) pushChain({end, sub}, wire, caseNo, stage, wind, tone, info);
            }
        }
    }

    // Lägger en kedjelinje i scenen.
    void pushChain(std::vector<ScenePoint> pts, cc::Wire wire, int caseNo, cc::Stage stage,
                   const std::optional<cc::Wind>& wind, SceneTone tone, const std::string& info) {
        SceneLine line;
        line.points = std::move(pts);
        line.role = SceneRole::Chain;
        line.tone = tone;
        line.wire = wire;
        line.caseNo = caseNo;
        line.stage = stage;
        line.wind = wind;
        line.info = info;
        scene_.lines.push_back(std::move(line));
    }

    // Alla lastfall för en lina i de valda stadierna och vindarna. Lastfall utan vind ritas en gång.
    void addAllCases(cc::Wire wire, SceneTone tone) {
        for (cc::Stage stage : stages()) {
            for (int c = 1; c <= cc::kCaseCount; ++c) {
                if (!cc::caseHasWind(in_, wire, stage, c)) {
                    addGroup(wire, c, stage, std::nullopt, tone);
                    continue;
                }
                for (cc::Wind w : winds()) addGroup(wire, c, stage, w, tone);
            }
        }
    }

    // Linans viloläge, lastfall 201-F i Ep, dämpat och med kedjorna i viloläget.
    // Utan kedjor skulle linan sluta i luften under sin infästning.
    void addRest(cc::Wire wire) {
        addGroup(wire, restCaseNo(), cc::Stage::Ep, std::nullopt, SceneTone::Dim);
    }

    // Linorna för vyn enligt avsnitt 6.3.
    void addView() {
        std::vector<cc::Wire> wires;
        for (cc::Wire w : kWires)
            if (cc::wireExists(in_, w)) wires.push_back(w);

        if (choice_.view == SceneView::AllCases) {
            shownWind_ = choice_.wind;
            for (cc::Wire w : wires) addAllCases(w, SceneTone::All);
            return;
        }
        if (choice_.view == SceneView::LoadCase) {
            shownWind_ = choice_.wind;
            for (cc::Wire w : wires) {
                for (cc::Stage stage : stages()) {
                    if (!cc::caseHasWind(in_, w, stage, choice_.caseNo)) {
                        addGroup(w, choice_.caseNo, stage, std::nullopt, SceneTone::Normal);
                        continue;
                    }
                    for (cc::Wind wind : winds()) addGroup(w, choice_.caseNo, stage, wind, SceneTone::Normal);
                }
            }
            if (choice_.otherWires && !restIsDrawn())
                for (cc::Wire w : wires) addRest(w);
            if (shownWind_ && !cc::caseHasWind(in_, cc::Wire::Phase2, cc::Stage::Ep, choice_.caseNo))
                shownWind_.reset();
            return;
        }
        const std::optional<cc::Closest> closest =
            choice_.view == SceneView::PhaseTop ? result_.phaseTop : std::optional<cc::Closest>(result_.phasePhase);
        if (!closest) return;
        shownWind_ = closest->wind;
        addGroup(closest->a, closest->loadCaseA, closest->stageA,
                 windFor(closest->a, closest->stageA, closest->loadCaseA, closest->wind), SceneTone::Strong);
        addGroup(closest->b, closest->loadCaseB, closest->stageB,
                 windFor(closest->b, closest->stageB, closest->loadCaseB, closest->wind), SceneTone::Strong);
        if (choice_.otherWires)
            for (cc::Wire w : wires)
                if (w != closest->a && w != closest->b) addRest(w);
    }

    // Ritar vyn Ett lastfall redan viloläget som en vanlig linbåge?
    bool restIsDrawn() const {
        if (choice_.caseNo != restCaseNo()) return false;
        return !choice_.stage || *choice_.stage == cc::Stage::Ep;
    }

    // En lodrät linje genom FAS2 per stolpe, från marken (annars lägsta kedjeänden) till högsta
    // infästningen, med stolpens namn, och infästningarna som markörer i linornas färger.
    void addPoles() {
        for (int pole = 0; pole < 2; ++pole) {
            const cc::PoleInput& p = pole == 0 ? in_.pole1 : in_.pole2;
            const double x = p.eastM - in_.pole1.eastM;
            const double y = p.northM - in_.pole1.northM;
            double top = -1e300, low = 1e300;
            for (cc::Wire w : kWires) {
                if (!cc::wireExists(in_, w)) continue;
                const cc::ChainPoints cp = cc::chainPoints(in_, pole, w, cc::Stage::Ep, restCaseNo(), cc::Wind::Left);
                const ScenePoint att = toScene(cp.attachment, origin_);
                scene_.markers.push_back(SceneMarker{att, w});
                top = std::max(top, att[2]);
                low = std::min(low, att[2]);
                low = std::min(low, toScene(cp.end, origin_)[2]);
                for (int i = 0; i < cp.subCount && i < 3; ++i)
                    low = std::min(low, toScene(cp.subs[static_cast<std::size_t>(i)], origin_)[2]);
            }
            if (top < low) top = low = p.zFas2M - origin_.z;
            double bottom = low;
            if (info_ && info_->poles[static_cast<std::size_t>(pole)].groundZM)
                bottom = *info_->poles[static_cast<std::size_t>(pole)].groundZM - origin_.z;
            if (bottom > top) bottom = top;
            SceneLine line;
            line.points = {{x, y, bottom}, {x, y, top}};
            line.role = SceneRole::Pole;
            line.tone = SceneTone::Normal;
            scene_.lines.push_back(std::move(line));
            scene_.labels.push_back(SceneLabel{{x, y, top + std::max(1.0, 0.012 * scene_.spanLengthM)}, poleName(p.label)});
        }
    }

    // Marken: en linje och en 40 m bred remsa mellan stolparnas Koordinat Z mark. Saknas någon ritas ingen.
    void addGround() {
        if (!info_ || !info_->poles[0].groundZM || !info_->poles[1].groundZM) return;
        const double z1 = *info_->poles[0].groundZM - origin_.z;
        const double z2 = *info_->poles[1].groundZM - origin_.z;
        const double x2 = in_.pole2.eastM - in_.pole1.eastM;
        const double y2 = in_.pole2.northM - in_.pole1.northM;
        const double len = std::sqrt(x2 * x2 + y2 * y2);
        if (len <= 0) return;
        const double rx = y2 / len;    // spannets högra normal i planet
        const double ry = -x2 / len;
        SceneLine line;
        line.points = {{0, 0, z1}, {x2, y2, z2}};
        line.role = SceneRole::Ground;
        line.tone = SceneTone::Normal;
        scene_.lines.push_back(std::move(line));
        scene_.ground = {{rx * kGroundHalfWidthM, ry * kGroundHalfWidthM, z1},
                         {x2 + rx * kGroundHalfWidthM, y2 + ry * kGroundHalfWidthM, z2},
                         {x2 - rx * kGroundHalfWidthM, y2 - ry * kGroundHalfWidthM, z2},
                         {-rx * kGroundHalfWidthM, -ry * kGroundHalfWidthM, z1}};
        groundShown_ = true;
    }

    // Visas minsta avståndet i den här vyn? Stadierna och vinden ska vara med i valet, och i Ett
    // lastfall ska båda linornas lastfall vara det valda.
    bool minimumVisible(const cc::Closest& cl, bool phaseTop) const {
        switch (choice_.view) {
        case SceneView::PhaseTop:
            return phaseTop;
        case SceneView::PhasePhase:
            return !phaseTop;
        default:
            break;
        }
        if (choice_.stage && *choice_.stage != cl.stageA) return false;
        if (choice_.stage && *choice_.stage != cl.stageB) return false;
        const bool windless = !cc::caseHasWind(in_, cl.a, cl.stageA, cl.loadCaseA) &&
                              !cc::caseHasWind(in_, cl.b, cl.stageB, cl.loadCaseB);
        if (choice_.wind && *choice_.wind != cl.wind && !windless) return false;
        if (choice_.view == SceneView::LoadCase)
            return cl.loadCaseA == choice_.caseNo && cl.loadCaseB == choice_.caseNo;
        return true;
    }

    // Ett minsta avstånd: linjen mellan Closests två punkter, texten och infotexten.
    void addMinimum(const cc::Closest& cl, bool phaseTop) {
        if (!minimumVisible(cl, phaseTop)) return;
        SceneMinimum m;
        m.phaseTop = phaseTop;
        m.ends = {toScene(cl.pointA, origin_), toScene(cl.pointB, origin_)};
        m.distanceM = cl.distanceM;
        m.text = std::string(phaseTop ? "Fas–topp " : "Fas–fas ") + num(cl.distanceM, 3) + " m";
        const std::optional<cc::Wind> windA = windFor(cl.a, cl.stageA, cl.loadCaseA, cl.wind);
        const std::optional<cc::Wind> windB = windFor(cl.b, cl.stageB, cl.loadCaseB, cl.wind);
        const double fromPole1 = std::sqrt(m.ends[0][0] * m.ends[0][0] + m.ends[0][1] * m.ends[0][1]);
        m.info = m.text + ": " + arcInfo(cl.a, cl.subA, cl.loadCaseA, cl.stageA, windA) + " mot " +
                 arcInfo(cl.b, cl.subB, cl.loadCaseB, cl.stageB, windB) + " · Case " + std::to_string(cl.caseNo) +
                 " · " + num(fromPole1, 1) + " m från stolpe 1";
        SceneLine line;
        line.points = {m.ends[0], m.ends[1]};
        line.role = SceneRole::Minimum;
        line.tone = SceneTone::Strong;
        line.info = m.info;
        scene_.lines.push_back(std::move(line));
        scene_.labels.push_back(SceneLabel{{(m.ends[0][0] + m.ends[1][0]) / 2, (m.ends[0][1] + m.ends[1][1]) / 2,
                                            (m.ends[0][2] + m.ends[1][2]) / 2},
                                           m.text});
        scene_.minimums.push_back(std::move(m));
    }
    void addMinimums() {
        if (result_.phaseTop) addMinimum(*result_.phaseTop, true);
        addMinimum(result_.phasePhase, false);
    }

    // Lådan runt alla punkter i linjerna, utan markremsan.
    void computeBounds() {
        bool first = true;
        for (const SceneLine& l : scene_.lines) {
            for (const ScenePoint& p : l.points) {
                if (first) {
                    scene_.boundsMin = scene_.boundsMax = p;
                    first = false;
                    continue;
                }
                for (std::size_t i = 0; i < 3; ++i) {
                    scene_.boundsMin[i] = std::min(scene_.boundsMin[i], p[i]);
                    scene_.boundsMax[i] = std::max(scene_.boundsMax[i], p[i]);
                }
            }
        }
    }

    // Vindpilen mitt över spannet, när bara en vind visas. Vänster vind blåser åt höger sett från
    // stolpe 1 mot stolpe 2 (spannets riktning + 90 grader), höger vind åt vänster.
    void addWindArrow() {
        if (!shownWind_) return;
        const double b = scene_.spanBearingDeg * kPi / 180.0 + (*shownWind_ == cc::Wind::Left ? kPi / 2 : -kPi / 2);
        const double dx = std::sin(b), dy = std::cos(b);
        const double len = std::clamp(0.12 * scene_.spanLengthM, 5.0, 40.0);
        const double z = scene_.boundsMax[2] + std::max(1.0, 0.02 * scene_.spanLengthM);
        const ScenePoint tail{scene_.spanMid[0] - dx * len / 2, scene_.spanMid[1] - dy * len / 2, z};
        const ScenePoint tip{scene_.spanMid[0] + dx * len / 2, scene_.spanMid[1] + dy * len / 2, z};
        // Pilhuvudets två skänklar: tillbaka från spetsen, vridna 25 grader åt varje håll.
        auto leg = [&](double sign) {
            const double a = std::atan2(dy, dx) + kPi + sign * 25.0 * kPi / 180.0;
            return ScenePoint{tip[0] + std::cos(a) * len * 0.25, tip[1] + std::sin(a) * len * 0.25, z};
        };
        SceneLine line;
        line.points = {tail, tip, leg(1), tip, leg(-1)};
        line.role = SceneRole::Wind;
        line.tone = SceneTone::Normal;
        line.wind = shownWind_;
        scene_.lines.push_back(std::move(line));
        scene_.labels.push_back(SceneLabel{{scene_.spanMid[0], scene_.spanMid[1], z + std::max(1.0, 0.012 * scene_.spanLengthM)},
                                           *shownWind_ == cc::Wind::Left ? "Vänster vind" : "Höger vind"});
        for (std::size_t i = 0; i < 3; ++i) {
            scene_.boundsMin[i] = std::min(scene_.boundsMin[i], tail[i]);
            scene_.boundsMax[i] = std::max(scene_.boundsMax[i], tail[i]);
        }
    }

    // Bildtexten under vyn: vad som visas, antalet linbågar, de minsta avstånden, marken och läget.
    std::string caption() const {
        std::string s;
        const std::string stageS = choice_.stage ? stageText(*choice_.stage) : "Ei och Ep";
        const std::string windS = choice_.wind ? windText(choice_.wind) : "vänster och höger vind";
        const std::string count = std::to_string(scene_.wireCount) + " linbågar";
        switch (choice_.view) {
        case SceneView::AllCases:
            s = "Alla " + std::to_string(cc::kCaseCount) + " lastfall i " + stageS + ", " + windS + ", " + count +
                ". Lastfall utan vind ritas en gång.";
            break;
        case SceneView::LoadCase:
            s = "Lastfall " + cc::caseName(choice_.caseNo) + " i " + stageS + ", " + windS + ", " + count + ".";
            break;
        case SceneView::PhaseTop:
        case SceneView::PhasePhase: {
            const bool pt = choice_.view == SceneView::PhaseTop;
            const std::optional<cc::Closest> cl = pt ? result_.phaseTop : std::optional<cc::Closest>(result_.phasePhase);
            if (!cl) {
                s = "Spannet saknar topplina, så det finns inget minsta avstånd fas–topp.";
                break;
            }
            s = std::string("Minsta avstånd ") + (pt ? "fas–topp " : "fas–fas ") + num(cl->distanceM, 3) + " m: " +
                cc::wireName(cl->a) + " i " + cc::caseName(cl->loadCaseA) + " " + stageText(cl->stageA) + " mot " +
                cc::wireName(cl->b) + " i " + cc::caseName(cl->loadCaseB) + " " + stageText(cl->stageB) + ", " +
                windText(cl->wind) + ", Case " + std::to_string(cl->caseNo) + ". " + count + ".";
            break;
        }
        }
        if (!scene_.minimums.empty() && choice_.view == SceneView::AllCases) {
            s += " Minsta avstånd:";
            for (std::size_t i = 0; i < scene_.minimums.size(); ++i)
                s += (i ? ", " : " ") + scene_.minimums[i].text;
            s += ".";
        }
        if (!groundShown_) s += " Ingen mark ritas: Koordinat Z mark saknas.";
        if (in_.settings.mode == cc::CalcMode::Excel)
            s += " Läget Excel: linorna är arkets " + std::to_string(cc::kPointCount) + " punkter.";
        else
            s += " Läget Ny: linorna ritas med " + std::to_string(choice_.samples) + " punkter.";
        return s;
    }
};

// Kamerans avstånd så att lådan ryms med lite luft sedd från azimut och elevation (grader), för
// ett synfält på 45 grader och en vy som är 1,6 gånger så bred som hög.
double fitDistance(const Scene& scene, double azDeg, double elDeg) {
    const double az = azDeg * kPi / 180.0, el = elDeg * kPi / 180.0;
    const double hx = (scene.boundsMax[0] - scene.boundsMin[0]) / 2;
    const double hy = (scene.boundsMax[1] - scene.boundsMin[1]) / 2;
    const double hz = (scene.boundsMax[2] - scene.boundsMin[2]) / 2;
    const double rx = std::cos(az), ry = std::sin(az);
    const double ux = std::sin(az) * std::sin(el), uy = std::cos(az) * std::sin(el), uz = std::cos(el);
    const double fx = std::sin(az) * std::cos(el), fy = std::cos(az) * std::cos(el), fz = std::sin(el);
    const double halfW = hx * std::fabs(rx) + hy * std::fabs(ry);
    const double halfH = hx * std::fabs(ux) + hy * std::fabs(uy) + hz * std::fabs(uz);
    const double halfD = hx * std::fabs(fx) + hy * std::fabs(fy) + hz * std::fabs(fz);
    const double t = std::tan(kFov / 2 * kPi / 180.0);
    return std::max(10.0, std::max(halfH / t, halfW / (t * kFitAspect)) * 1.1 + halfD);
}

// Lådans mitt.
ScenePoint boundsCenter(const Scene& s) {
    return {(s.boundsMin[0] + s.boundsMax[0]) / 2, (s.boundsMin[1] + s.boundsMax[1]) / 2,
            (s.boundsMin[2] + s.boundsMax[2]) / 2};
}

} // namespace

// Bygger scenen med Builder. Allt som ritas kommer ur clashCalc.
Scene buildScene(const cc::SpanInput& in, const cc::SpanResult& result, const cc::SpanInfo* info,
                 const SceneChoice& choice) {
    return Builder(in, result, info, choice).build();
}

// Minsta avståndet med minst marginal mot sitt krav. Valet är det lastfall som linan a har där.
SceneChoice loadCaseChoice(const cc::SpanResult& result) {
    const cc::Closest* best = &result.phasePhase;
    double bestMargin = result.phasePhase.distanceM / std::max(result.requiredPhasePhaseM, 1e-9);
    if (result.phaseTop) {
        const double margin = result.phaseTop->distanceM / std::max(result.requiredPhaseTopM, 1e-9);
        if (margin < bestMargin) {
            best = &*result.phaseTop;
            bestMargin = margin;
        }
    }
    SceneChoice choice;
    choice.view = SceneView::LoadCase;
    choice.caseNo = best->loadCaseA;
    return choice;
}

// Kameran för ett läge enligt avsnitt 6.6. Målet är lådans mitt, utom för minsta avstånden som
// har sin egen mitt. Avståndet för vyerna som ska rymma allt räknas ur lådan.
std::optional<SceneCamera> sceneCamera(const Scene& scene, const cc::SpanResult& result, const cc::SpanInput& in,
                                       ScenePreset preset) {
    SceneCamera cam;
    cam.target = boundsCenter(scene);
    const float bearing = static_cast<float>(scene.spanBearingDeg);
    switch (preset) {
    case ScenePreset::Overview:
        cam.azimuthDeg = bearing + 35.0f;
        cam.elevationDeg = 20.0f;
        cam.distance = fitDistance(scene, cam.azimuthDeg, cam.elevationDeg);
        break;
    case ScenePreset::AlongSpan:
        cam.azimuthDeg = bearing;
        cam.elevationDeg = 8.0f;
        cam.distance = 0.75 * scene.spanLengthM;
        break;
    case ScenePreset::Side:
        cam.azimuthDeg = bearing - 90.0f;
        cam.elevationDeg = 5.0f;
        cam.distance = fitDistance(scene, cam.azimuthDeg, cam.elevationDeg);
        break;
    case ScenePreset::Top:
        cam.azimuthDeg = bearing;
        cam.elevationDeg = 89.0f;
        cam.distance = fitDistance(scene, cam.azimuthDeg, cam.elevationDeg);
        break;
    case ScenePreset::PhaseTop:
    case ScenePreset::PhasePhase: {
        const std::optional<cc::Closest> cl =
            preset == ScenePreset::PhaseTop ? result.phaseTop : std::optional<cc::Closest>(result.phasePhase);
        if (!cl) return std::nullopt;
        const Origin o{in.pole1.northM, in.pole1.eastM, in.pole1.zFas2M};
        const ScenePoint a = toScene(cl->pointA, o), b = toScene(cl->pointB, o);
        cam.target = {(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2};
        cam.azimuthDeg = bearing;
        cam.elevationDeg = 5.0f;
        cam.distance = std::max(20.0, 6.0 * cl->distanceM);
        break;
    }
    }
    return cam;
}

// Färgerna i avsnitt 3. Alfa följer styrkan: All 130 och Dim 90, annars 255. Dämpade kedjor har
// 170, så att de korta strecken syns. Marken har linjens
// färg, och ytans färg (med alfa 110) får man med tonen Dim.
std::array<std::uint8_t, 4> sceneColor(SceneRole role, SceneTone tone, std::optional<cc::Wire> wire) {
    const std::uint8_t alpha = tone == SceneTone::All ? 130 : tone == SceneTone::Dim ? 90 : 255;
    switch (role) {
    case SceneRole::Wire:
        if (wire) {
            switch (*wire) {
            case cc::Wire::Phase1: return {80, 160, 255, alpha};
            case cc::Wire::Phase2: return {70, 215, 170, alpha};
            case cc::Wire::Phase3: return {175, 130, 255, alpha};
            case cc::Wire::Top1: return {255, 95, 85, alpha};
            case cc::Wire::Top2: return {255, 120, 200, alpha};
            }
        }
        return {200, 200, 200, alpha};
    case SceneRole::Chain: return {200, 200, 200, tone == SceneTone::Dim ? std::uint8_t{170} : alpha};
    case SceneRole::Pole: return {150, 150, 150, 255};
    case SceneRole::Ground:
        if (tone == SceneTone::Dim) return {60, 80, 50, 110};
        return {90, 115, 70, 255};
    case SceneRole::Minimum: return {255, 230, 0, 255};
    case SceneRole::Wind: return {230, 230, 230, 255};
    }
    return {255, 255, 255, 255};
}

} // namespace kalkyl::clashsceneview
