#include "clashCalc/clash_calc.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

#include "clashCalc/clash_parts.h"

namespace kalkyl::clashcalc {

namespace {

using V3 = std::array<double, 3>;   // N, E, Z

constexpr double kLegacyPi = 3.1415;                 // π som VBA:n hårdkodar (E5)
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
constexpr double kTieM = 1e-3;                       // lika lovart inom 1 mm i läget Ny (S10)

// Lastfallens namn, nr 1-23.
constexpr const char* kCaseNames[kCaseCount] = {
    "101-G",   "102-E",   "103-E8B2", "104-E6B4", "105-E4B6", "106-E2B8", "107-B",    "108-B8A2",
    "109-B6A4", "110-B4A6", "111-B2A8", "112-A",   "201-F",    "202-F8C2", "203-F6C4", "204-F4C6",
    "205-F2C8", "206-C",   "207-C8D2", "208-C6D4", "209-C4D6", "210-C2D8", "211-D"};

// Excels grenar på ett ställe. Varje fält har avvikelsens nummer (rapporten, E1-E31). Läget Ny har alla
// fält falska. Att ta bort läget Excel är att ta bort detta och grenarna som läser fälten.
struct ClashRules {
    bool chainWindZero = false;         // E1: kedjans vindlast är 0
    bool roundStakingMall = false;      // E2: stakningsmallen avrundas till jämnt heltal
    bool roundPhaseAngle = false;       // E4: fasens utslag har två decimaler
    bool legacyPi = false;              // E5: π = 3,1416 (O11) och 3,1415 på olika ställen
    bool quadrantBearing = false;       // E10: kvadrantgrenarna, en bäring utanför [0, 400) ger ingen förskjutning
    bool tripleRadiusSimple = false;    // E8: triplexens övre linor på radien Lk − AG55
    bool yokeAbsValues = false;         // E9: Abs på cos och sin vid duplex
    // E11, E12, E13 och Z3 (S14) hör till samma kodväg, runExcel, som valet sampledDistance väljer.
    bool windwardByReference = false;   // E11: lovart ur referenspunkten och fel lastfall
    bool caseBLastStage = false;        // E12, E13: caseB gäller bara den sista stadiekombinationen
    bool sampledDistance = false;       // Z3 (S14): minsta avståndet mellan 20 × 20 punkter
    bool topAvFromPhase2 = false;       // S15: topplinans utslag räknas med Av Fas2
    bool liftByWholeForce = false;      // S16: kedjan vänds uppåt först när V < 0
};

// Reglerna för ett läge.
ClashRules rulesFor(CalcMode mode) {
    ClashRules r;
    if (mode == CalcMode::Excel) {
        r.chainWindZero = r.roundStakingMall = r.roundPhaseAngle = r.legacyPi = true;
        r.quadrantBearing = r.tripleRadiusSimple = r.yokeAbsValues = true;
        r.windwardByReference = r.caseBLastStage = r.sampledDistance = r.topAvFromPhase2 = true;
        r.liftByWholeForce = true;
    }
    return r;
}

// Rundar halvt bort från noll till ett antal decimaler, som Format i VBA.
double roundHalfAway(double x, int decimals) {
    const double s = std::pow(10.0, decimals);
    return std::round(x * s) / s;
}

// Rundar till jämnt som VBA:s Round och tilldelning till Integer.
double roundEven(double x) { return std::nearbyint(x); }

// Små hjälpmedel för linorna. hypot2 är längden av en vågrät vektor, isTop skiljer topplinorna från
// faserna, phaseIndex är fasens plats 0-2 och bundleCount är antalet delledare per fas.
double hypot2(double a, double b) { return std::sqrt(a * a + b * b); }
bool isTop(Wire w) { return w == Wire::Top1 || w == Wire::Top2; }
int phaseIndex(Wire w) { return static_cast<int>(w); }
int bundleCount(Bundle b) { return b == Bundle::Simplex ? 1 : (b == Bundle::Duplex ? 2 : 3); }

// Stolpe 0 (övre raden i tabellen) eller 1 (undre raden) i spannet. Båda har samma uppbyggnad,
// så alla funktioner tar stolpens plats i stället för att skilja på två kodvägar.
const PoleInput& poleOf(const SpanInput& in, int k) { return k == 0 ? in.pole1 : in.pole2; }

// Linans lastfallstabell, tomt (nullptr) när topplinan saknas.
const LineLoads* loadsOf(const SpanInput& in, Wire w) {
    if (w == Wire::Top1) return in.top1 ? &*in.top1 : nullptr;
    if (w == Wire::Top2) return in.top2 ? &*in.top2 : nullptr;
    return &in.phase;
}

// Linans läge relativt FAS2 på stolpen. FAS2 är origo.
Offset offsetOf(const PoleInput& p, Wire w) {
    switch (w) {
    case Wire::Phase1: return p.phase1;
    case Wire::Phase2: return Offset{};
    case Wire::Phase3: return p.phase3;
    case Wire::Top1: return p.top1.value_or(Offset{});
    case Wire::Top2: return p.top2.value_or(Offset{});
    }
    return Offset{};
}

// Lastfall caseNo (1-23) i stadiet s ur linans tabell. Numret är arkets, så index är caseNo − 1.
const CaseLoad& caseLoadOf(const LineLoads& l, Stage s, int caseNo) {
    return (s == Stage::Ei ? l.ei : l.ep)[static_cast<std::size_t>(caseNo - 1)];
}

// π för arkets O11: 3,1416 i läget Excel och exakt i läget Ny.
double sheetPi(const SpanInput& in, const ClashRules& r) {
    return r.legacyPi ? in.settings.pi : std::numbers::pi;
}

// Bisektrisens riktning vid en stolpe: enhetsvektorn (N, E) för förskjutningar längs den, och
// den rena (cos, sin) som spännstolpens delledare använder. Läget Excel väljer kvadrant ur bäringen
// och räknar med |cos| och |sin| och π = 3,1415 (E5, E10).
struct Dir {
    double uN = 0;
    double uE = 0;
    double plainN = 0;
    double plainE = 0;
};
Dir dirOf(const SpanInput& in, const PoleInput& p) {
    const ClashRules r = rulesFor(in.settings.mode);
    Dir d;
    const double gon = p.bisectorGon;
    const double rad = gon * (r.legacyPi ? kLegacyPi : std::numbers::pi) / 200.0;
    d.plainN = std::cos(rad);
    d.plainE = std::sin(rad);
    if (!r.quadrantBearing) {
        d.uN = d.plainN;
        d.uE = d.plainE;
        return d;
    }
    double sN = 0, sE = 0;
    if (gon >= 0 && gon < 100) { sN = 1; sE = 1; }
    else if (gon >= 100 && gon < 200) { sN = -1; sE = 1; }
    else if (gon >= 200 && gon < 300) { sN = -1; sE = -1; }
    else if (gon >= 300 && gon < 400) { sN = 1; sE = -1; }
    else return d;   // E10: ingen kvadrantgren, förskjutningen blir 0
    d.uN = sN * std::fabs(d.plainN);
    d.uE = sE * std::fabs(d.plainE);
    return d;
}

// Linans fäste i kedjeinfästningen: FAS2 plus x längs bisektrisen och z uppåt.
V3 fixedPoint(const PoleInput& p, const Dir& d, const Offset& off) {
    return {p.northM + off.xM * d.uN, p.eastM + off.xM * d.uE, p.zFas2M + off.zM};
}

// Isolatorutslaget i rad (det beräkningen använder) och som Swing (ark 6).
struct SwingCore {
    Swing swing;
    double usedRad = 0;
};

// Isolatorutslaget enligt redovisaIsolatorutslag (rad 1391-2337). Kedjans längd, vikt och Av är per fas, och
// topplinan använder topplinehållaren. Läget Ny lägger kedjans vindlast W (7.6) i H och drar W/2 i vinkeln.
SwingCore swingCore(const SpanInput& in, int k, Wire wire, Stage stage, int caseNo, Wind wind) {
    const ClashRules r = rulesFor(in.settings.mode);
    const PoleInput& P = poleOf(in, k);
    SwingCore out;
    const LineLoads* ll = loadsOf(in, wire);
    if (P.chain == Chain::Tension || ll == nullptr) return out;   // K18: spännkedjan används inte
    const Settings& S = in.settings;
    const CaseLoad& c = caseLoadOf(*ll, stage, caseNo);
    const bool top = isTop(wire);
    const int j = top ? 1 : phaseIndex(wire);
    const double n = top ? 1.0 : static_cast<double>(bundleCount(S.bundle));
    const double ah = P.ahM;
    const double av = top ? (r.topAvFromPhase2 ? P.avM[1] : P.topAvM) : P.avM[static_cast<std::size_t>(j)];
    const double Lk = top ? P.topHolderLengthM : P.chainLengthM[static_cast<std::size_t>(j)];
    const double Gk = top ? P.topHolderWeightKg : P.chainWeightKg[static_cast<std::size_t>(j)];
    const double Gt = top ? 0.0 : P.extraWeightKg;
    const double teck = wind == Wind::Left ? 1.0 : -1.0;
    const double g = S.gravity;
    const double piG = sheetPi(in, r);
    const double genhet = piG / 200.0;

    double stak = ll->stakingMall;
    if (r.roundStakingMall) stak = roundEven(stak);   // E2
    const double avLf = ah - stak / c.mall * (ah - av);

    double W = 0;
    if (!r.chainWindZero) W = teck * c.windFactor * ll->windPressureNPerM2 * kChainWindWidthM * Lk;   // E1, S13
    const double H = teck * c.windNPerM * ah * n + 2.0 * n * c.forceN * std::sin(P.breakAngleGon * genhet / 2.0) + W;
    const double V = (c.iceNPerM + ll->selfWeightNPerM) * avLf * n + Gk * g + Gt * g;

    const bool same = P.sameSwingAsConductor && P.breakAngleGon == 0;
    double rad;
    if (same) {
        rad = std::atan(teck * c.windNPerM / (c.iceNPerM + ll->selfWeightNPerM));
    } else {
        double x;
        const double down = V - Gk * g / 2.0;
        if (r.chainWindZero) {
            // Excels uttryck med qvind = 0, rad 1639-1641.
            x = ((H - 0.0) * Lk + 0.0) / ((V - Gk * g) * Lk + Gk * g * Lk / 2.0);
        } else {
            x = (H - W / 2.0) / down;
        }
        rad = std::atan(x);
        // Lyft: kedjan pekar uppåt när momentets lodräta del är negativ (S16), i Excel när V < 0.
        if ((r.liftByWholeForce ? V : down) < 0) rad += piG;
    }
    double gon = rad / genhet;
    double used = rad;
    if (r.roundPhaseAngle && !top && !same) {   // E4
        used = roundHalfAway(gon, 2) * genhet;
    }
    out.swing = {H, V, std::sqrt(H * H + V * V), gon, avLf, W};
    out.usedRad = used;
    return out;
}

// Linans utsvängning i rad (ark 7 kolumn Q): atan(QWc / (I + qe)). Läget Excel skriver den i gon med
// 200 / O11 och läser tillbaka med 3,1415 (E5).
double swingRad(const SpanInput& in, Wire wire, Stage stage, int caseNo) {
    const ClashRules r = rulesFor(in.settings.mode);
    const LineLoads* ll = loadsOf(in, wire);
    const CaseLoad& c = caseLoadOf(*ll, stage, caseNo);
    const double a = std::atan(c.windNPerM / (c.iceNPerM + ll->selfWeightNPerM));
    if (!r.legacyPi) return a;
    const double gon = a * (200.0 / in.settings.pi);
    return gon * kLegacyPi / 200.0;
}

// Antalet delledare på linan: topplinorna är alltid simplex, faserna följer faskonfigurationen.
int lineCount(const SpanInput& in, Wire w) { return isTop(w) ? 1 : bundleCount(in.settings.bundle); }

// Kedjans ände (N, E, Z) vid stolpe k när kedjan har vinkeln phi (rad) ur fästet F: längden Lk i
// vinkeln mot lodlinjen, åt bisektrisens riktning d.
V3 chainEndAt(const V3& F, const Dir& d, double Lk, double phi) {
    return {F[0] + Lk * std::sin(phi) * d.uN, F[1] + Lk * std::sin(phi) * d.uE, F[2] - Lk * std::cos(phi)};
}

// Linans ändpunkt (N, E, Z) vid stolpe k (0 eller 1) för delledaren sub: kedjans fäste, utslaget, och
// duplexens och triplexens delledare (calcLindata, rad 7907-8374). Spännstolpen fäster i infästningen.
V3 endPoint(const SpanInput& in, int k, Wire wire, int sub, Stage stage, int caseNo, Wind wind) {
    const ClashRules r = rulesFor(in.settings.mode);
    const PoleInput& P = poleOf(in, k);
    const Dir d = dirOf(in, P);
    const V3 F = fixedPoint(P, d, offsetOf(P, wire));
    const Settings& S = in.settings;
    const bool top = isTop(wire);
    const int count = top ? 1 : bundleCount(S.bundle);
    const double H = S.bundleHorizontalM;
    const double Vv = S.bundleVerticalM;

    if (P.chain == Chain::Tension) {
        // Spännstolpe: ±H längs bisektrisen med ren cos och sin, och triplexens övre linor + V i Z.
        V3 q = F;
        if (count == 2) {
            const double s = sub == 0 ? -1.0 : 1.0;
            q[0] += s * H * d.plainN;
            q[1] += s * H * d.plainE;
        } else if (count == 3 && sub > 0) {
            const double s = sub == 1 ? -1.0 : 1.0;
            q[0] += s * H * d.plainN;
            q[1] += s * H * d.plainE;
            q[2] += Vv;
        }
        return q;
    }

    const double phi = swingCore(in, k, wire, stage, caseNo, wind).usedRad;
    const int j = top ? 1 : phaseIndex(wire);
    const double Lk = top ? P.topHolderLengthM : P.chainLengthM[static_cast<std::size_t>(j)];
    const V3 inf = chainEndAt(F, d, Lk, phi);
    if (count == 1) return inf;

    if (count == 2) {
        const double s = sub == 0 ? -1.0 : 1.0;
        double hc, zs;
        if (r.yokeAbsValues) {   // E9: Abs på cos och sin
            hc = H * std::fabs(std::cos(phi));
            zs = H * std::fabs(std::sin(phi)) * (phi >= 0 ? 1.0 : -1.0);
        } else {
            hc = H * std::cos(phi);
            zs = H * std::sin(phi);
        }
        return {inf[0] + s * hc * d.uN, inf[1] + s * hc * d.uE, inf[2] + s * zs};
    }

    // Triplex: delledare 0 i kedjeänden, 1 och 2 på radien kring fästet.
    if (sub == 0) return inf;
    const double rv = Lk - Vv;
    const double alpha = std::atan(H / rv);
    if (r.tripleRadiusSimple) {   // E8: radien Lk − AG55, vinkeln med Abs och tecken ur φ
        const double sph = phi >= 0 ? 1.0 : -1.0;
        double a;
        if (wind == Wind::Left) a = std::fabs(phi) + (sub == 1 ? -alpha : alpha);
        else a = std::fabs(phi) + (sub == 1 ? alpha : -alpha);
        return {F[0] + sph * rv * std::sin(a) * d.uN, F[1] + sph * rv * std::sin(a) * d.uE, F[2] - rv * std::cos(a)};
    }
    const double R = std::sqrt(rv * rv + H * H);
    const double theta = phi + (sub == 1 ? -alpha : alpha);
    return {F[0] + R * std::sin(theta) * d.uN, F[1] + R * std::sin(theta) * d.uE, F[2] - R * std::cos(theta)};
}

// De 20 punkterna i läget Excel för en delledare, som calcLindata (rad 8895-9176): jämna steg i vågrätt
// led längs kordan, parabeln ur mallen, och utsvängningen vinkelrätt mot kordan (E5, E10).
std::array<V3, kPointCount> excelPoints(const SpanInput& in, Wire wire, int sub, Stage stage, int caseNo, Wind wind) {
    const V3 p1 = endPoint(in, 0, wire, sub, stage, caseNo, wind);
    const V3 p2 = endPoint(in, 1, wire, sub, stage, caseNo, wind);
    const LineLoads& ll = *loadsOf(in, wire);
    const CaseLoad& c = caseLoadOf(ll, stage, caseNo);
    const double mall = (2000.0 / ll.normalSpanM) * (2000.0 / ll.normalSpanM) * c.sagM;
    const double utsv = swingRad(in, wire, stage, caseNo);

    std::array<V3, kPointCount> pts{};
    const double spanL = hypot2(p2[1] - p1[1], p2[0] - p1[0]);
    const double seg = spanL / (kPointCount - 1);
    double dx = p2[0] - p1[0];   // delta_x i VBA:n är skillnaden i N
    double dy = p2[1] - p1[1];   // delta_y är skillnaden i E
    if (dx == 0) dx = 0.01;
    if (dy == 0) dy = 0.01;
    const double alpha = std::atan(dx / dy);
    const double segLen = std::cos(alpha) * seg;
    const double segTrans = std::sin(alpha) * seg;
    const double dh = p1[2] - p2[2];
    const double vx = 5e5 * dh / (spanL * mall) + spanL / 2.0;
    const double vy = mall * vx * vx / 1e6;
    const double piHalf = (dx < 0 && dy < 0) ? in.settings.pi / 2.0 : kLegacyPi / 2.0;   // E5
    const double signE = dy < 0 ? -1.0 : 1.0;
    const double signN = dx < 0 ? -1.0 : 1.0;
    const double ws = wind == Wind::Left ? 1.0 : -1.0;

    pts[0] = p1;
    double eCum = p1[1], nCum = p1[0];
    for (int a = 1; a <= kPointCount - 2; ++a) {
        const double x = seg * a - vx;
        const double sag = vy - x * x * mall / 1e6;
        const double z = p1[2] - sag;
        const double base = sag - dh * ((seg * a) / spanL);
        const double diffX = std::cos(piHalf - alpha) * std::tan(utsv) * base;
        const double diffY = std::sin(piHalf - alpha) * std::tan(utsv) * base;
        eCum += signE * std::fabs(segLen);
        nCum += signN * std::fabs(segTrans);
        pts[static_cast<std::size_t>(a)] = {nCum - ws * signE * std::fabs(diffY), eCum + ws * signN * std::fabs(diffX), z};
    }
    pts[kPointCount - 1] = p2;
    return pts;
}

// Linbågen som parabel P(u) = start + u·chord + u·(1 − u)·bow relativt FAS2 vid stolpe 1 (planen 3.6, 7.7).
Arc arcOf(const SpanInput& in, Wire wire, int sub, Stage stage, int caseNo, Wind wind) {
    const V3 p1 = endPoint(in, 0, wire, sub, stage, caseNo, wind);
    const V3 p2 = endPoint(in, 1, wire, sub, stage, caseNo, wind);
    const V3 origin = {in.pole1.northM, in.pole1.eastM, in.pole1.zFas2M};
    Arc a;
    for (std::size_t i = 0; i < 3; ++i) {
        a.start[i] = p1[i] - origin[i];
        a.chord[i] = p2[i] - p1[i];
    }
    const double L = hypot2(a.chord[0], a.chord[1]);
    const LineLoads& ll = *loadsOf(in, wire);
    const CaseLoad& c = caseLoadOf(ll, stage, caseNo);
    const double mall = (2000.0 / ll.normalSpanM) * (2000.0 / ll.normalSpanM) * c.sagM;
    const double tanU = std::tan(std::atan(c.windNPerM / (c.iceNPerM + ll.selfWeightNPerM)));
    const double s = wind == Wind::Left ? 1.0 : -1.0;
    const double nN = L > 0 ? -a.chord[1] / L : 0.0;
    const double nE = L > 0 ? a.chord[0] / L : 0.0;
    const double k = mall / 1e6 * L * L;
    a.bow = {k * s * tanU * nN, k * s * tanU * nE, -k};
    return a;
}

// Punkten på bågen vid parametern u i absoluta N, E, Z. Bågarna lagras relativt FAS2 vid stolpe 1,
// så origo läggs till här.
V3 arcAbsolute(const SpanInput& in, const Arc& a, double u) {
    const double w = u * (1 - u);
    return {in.pole1.northM + a.start[0] + u * a.chord[0] + w * a.bow[0],
            in.pole1.eastM + a.start[1] + u * a.chord[1] + w * a.bow[1],
            in.pole1.zFas2M + a.start[2] + u * a.chord[2] + w * a.bow[2]};
}

// En linas delledare i ett lastfall, stadium och vindriktning: punkter (läget Excel) eller bågar (läget Ny),
// och punkterna i absoluta N, E, Z i båda lägena.
struct LineData {
    int subs = 0;
    std::array<std::array<V3, kPointCount>, 3> pts{};
    std::array<Arc, 3> arcs{};
};

// Cache över linornas data för ett spann. Allt räknas en gång per (lina, stadium, lastfall, vind).
class Geometry {
public:
    explicit Geometry(const SpanInput& in) : in_(in), rules_(rulesFor(in.settings.mode)), cache_(5 * 2 * kCaseCount * 2) {}

    const SpanInput& input() const { return in_; }
    const ClashRules& rules() const { return rules_; }

    // Linans data. Ska bara anropas för linor som finns.
    const LineData& line(Wire w, Stage s, int caseNo, Wind wind) {
        const std::size_t idx = ((static_cast<std::size_t>(w) * 2 + static_cast<std::size_t>(s)) * kCaseCount +
                                 static_cast<std::size_t>(caseNo - 1)) * 2 + static_cast<std::size_t>(wind);
        if (!cache_[idx]) {
            auto d = std::make_unique<LineData>();
            d->subs = lineCount(in_, w);
            for (int sub = 0; sub < d->subs; ++sub) {
                const auto u = static_cast<std::size_t>(sub);
                if (rules_.sampledDistance) {
                    d->pts[u] = excelPoints(in_, w, sub, s, caseNo, wind);
                } else {
                    d->arcs[u] = arcOf(in_, w, sub, s, caseNo, wind);
                    for (int j = 0; j < kPointCount; ++j)
                        d->pts[u][static_cast<std::size_t>(j)] =
                            arcAbsolute(in_, d->arcs[u], static_cast<double>(j) / (kPointCount - 1));
                }
            }
            cache_[idx] = std::move(d);
        }
        return *cache_[idx];
    }

private:
    const SpanInput& in_;
    ClashRules rules_;
    std::vector<std::unique_ptr<LineData>> cache_;
};

// Ett par av linor och vad som behövs för att köra det.
struct PairCtx {
    Wire a = Wire::Phase1;      // första linan
    Wire b = Wire::Phase2;      // andra linan
    int n1 = 1;                 // antal delledare på första linan
    int n2 = 1;                 // antal delledare på andra linan
    bool phasePhase() const { return !isTop(b); }
    bool phaseTop() const { return !isTop(a) && isTop(b); }
    bool topTop() const { return isTop(a) && isTop(b); }
};

// De minsta avstånden över alla par: fas–fas och fas–topp.
struct Tracker {
    double dPP = 1e6;
    double dPT = 1e6;
    Closest cPP;
    Closest cPT;
    bool setPP = false;
    bool setPT = false;
};

// Lägger in ett avstånd i det globala minsta för paret om det är strikt mindre (som VBA:n).
void offer(Tracker& tr, const PairCtx& c, double d, bool firstHundred, int caseHundred, int caseSeventy, Stage stA,
           Stage stB, Wind wind, int caseNo, const V3& pa, const V3& pb, int subHundred, int subSeventy) {
    if (c.topTop()) return;
    double& best = c.phasePhase() ? tr.dPP : tr.dPT;
    if (!(d < best)) return;
    best = d;
    Closest& cl = c.phasePhase() ? tr.cPP : tr.cPT;
    (c.phasePhase() ? tr.setPP : tr.setPT) = true;
    cl.distanceM = d;
    cl.a = c.a;
    cl.b = c.b;
    cl.caseA = caseName(firstHundred ? caseHundred : caseSeventy);
    cl.caseB = caseName(firstHundred ? caseSeventy : caseHundred);
    cl.caseNo = caseNo;
    cl.wind = wind;
    cl.stageA = stA;
    cl.stageB = stB;
    cl.pointA = pa;
    cl.pointB = pb;
    cl.loadCaseA = firstHundred ? caseHundred : caseSeventy;
    cl.loadCaseB = firstHundred ? caseSeventy : caseHundred;
    cl.subA = firstHundred ? subHundred : subSeventy;
    cl.subB = firstHundred ? subSeventy : subHundred;
}

// Resultattabellens kolumn (FALL 0-7) för stadiekombinationen och rollerna (3.8): fas–topp får det udda
// fallet när toppen har 100 %, och fas–fas och topp–topp när första linan har det.
int fallColumn(const PairCtx& c, int p, int q, bool firstHundred) {
    const int base = (p == 0 && q == 0) ? 0 : ((p == 1 && q == 0) ? 2 : ((p == 0 && q == 1) ? 4 : 6));
    if (c.phaseTop()) return firstHundred ? base + 1 : base;
    return firstHundred ? base : base + 1;
}

// Fas–fas och topp–topp räknas bara i samma stadium (Ei/Ei och Ep/Ep). Fas–topp räknas i alla fyra
// kombinationerna.
bool skipStages(const PairCtx& c, int p, int q) {
    if (c.phasePhase() || c.topTop()) return p != q;
    return false;
}

// Stadiet för platsen 0 (Ei) eller 1 (Ep) i stadieslingorna.
Stage stageOfIndex(int p) { return p == 0 ? Stage::Ei : Stage::Ep; }

// 3D-avståndet mellan två punkter (N, E, Z).
double dist3(const V3& a, const V3& b) {
    const double dn = a[0] - b[0], de = a[1] - b[1], dz = a[2] - b[2];
    return std::sqrt(dn * dn + de * de + dz * dz);
}

// Vinkeln i plan vid ändpunkten 19 mellan sträckan till en punkt och sträckan till ändpunkten 0, som
// ACOS(Round(x, 10)) i VBA:n.
double angleAt(double a, double b, double c) {
    if (a == 0 || c == 0) return 0;
    double x = (a * a + c * c - b * b) / (2 * a * c);
    x = std::nearbyint(x * 1e10) / 1e10;
    x = std::clamp(x, -1.0, 1.0);
    return std::acos(x);
}

// Vinklarna alpha (på 100 %-linan) och beta (på 70 %-linan) i plan för Case 2-villkoret (rad 3294-3408).
// H är 100 %-linans punkter i 107-B och S 70 %-linans punkter i 206-C.
struct CaseBTables {
    std::array<double, kPointCount> alpha{};
    std::array<double, kPointCount> betaAcos{};
};
CaseBTables caseBTables(const std::array<V3, kPointCount>& H, const std::array<V3, kPointCount>& S) {
    CaseBTables t;
    auto d2 = [](const V3& x, const V3& y) { return hypot2(x[0] - y[0], x[1] - y[1]); };
    const double c = d2(H[0], H[kPointCount - 1]);
    for (int j = 0; j < kPointCount; ++j) {
        const auto u = static_cast<std::size_t>(j);
        if (j != 0 && j != kPointCount - 1) {
            const double a1 = d2(H[kPointCount - 1], H[u]);
            const double b1 = d2(H[0], H[u]);
            t.alpha[u] = angleAt(a1, b1, c);
        } else {
            t.alpha[u] = 0;
        }
        if (j != 0 && j != kPointCount - 1) {
            const double a2 = d2(H[kPointCount - 1], S[u]);
            const double b2 = d2(H[0], S[u]);
            t.betaAcos[u] = angleAt(a2, b2, c);
        }
    }
    return t;
}

// beta för (j, m): ACOS-värdet när m ligger inom 1-18 och m > j, annars 3,1415.
double betaOf(const CaseBTables& t, int j, int m) {
    if (m >= 1 && m <= kPointCount - 2 && m > j) return t.betaAcos[static_cast<std::size_t>(m)];
    return kLegacyPi;
}

// Spannets bäring i gon som beraknaFall räknar den (rad 1114-1136), med π = 3,1415 och 0,01 för noll.
double spanBearingExcel(double dN, double dE) {
    if (dN == 0) dN = 0.01;
    if (dE == 0) dE = 0.01;
    const double alpha = std::atan(dN / dE);
    const double k = kLegacyPi;
    double b;
    if (dN < 0 && dE < 0) b = k + k / 2 - std::fabs(alpha);
    else if (dN < 0 && dE > 0) b = k / 2 + std::fabs(alpha);
    else if (dN > 0 && dE > 0) b = k / 2 - std::fabs(alpha);
    else b = k + k / 2 + std::fabs(alpha);
    return b * (200 / k);
}

// Bäringen i gon, normerad till [0, 400).
double norm400(double g) {
    g = std::fmod(g, 400.0);
    if (g < 0) g += 400.0;
    return g;
}

// Sammanslagningens beräkning för ett spann. Håller linornas cache, de minsta avstånden och tabellen.
class SpanSolver {
public:
    explicit SpanSolver(const SpanInput& in) : in_(in), geo_(in), rules_(rulesFor(in.settings.mode)) {}

    SpanCalculation run() {
        SpanCalculation out;
        validate(out);
        if (!out.issues.empty()) return out;

        SpanResult res;
        const double dN = in_.pole2.northM - in_.pole1.northM;
        const double dE = in_.pole2.eastM - in_.pole1.eastM;
        res.spanLengthM = hypot2(dN, dE);
        res.heightDifferenceM = in_.pole2.zFas2M - in_.pole1.zFas2M;
        res.bisectorGon = {in_.pole1.bisectorGon, in_.pole2.bisectorGon};
        spanBearing_ = rules_.legacyPi ? spanBearingExcel(dN, dE) : norm400(std::atan2(dE, dN) * 200.0 / std::numbers::pi);
        nrmN_ = -dE / res.spanLengthM;
        nrmE_ = dN / res.spanLengthM;

        const bool t1 = in_.top1 && in_.pole1.top1 && in_.pole2.top1;
        const bool t2 = in_.top2 && in_.pole1.top2 && in_.pole2.top2;
        // Resultattabellens rader i arkets ordning (rad 7-18).
        std::vector<PairCtx> pairs;
        auto addRow = [&](Wire a, Wire b) {
            PairRow row;
            row.a = a;
            row.b = b;
            res.rows.push_back(row);
        };
        const Wire phases[3] = {Wire::Phase1, Wire::Phase2, Wire::Phase3};
        for (Wire p : phases) {
            if (t1) addRow(p, Wire::Top1);
            if (t2) addRow(p, Wire::Top2);
        }
        addRow(Wire::Phase1, Wire::Phase2);
        addRow(Wire::Phase1, Wire::Phase3);
        addRow(Wire::Phase2, Wire::Phase3);
        if (t1 && t2) addRow(Wire::Top1, Wire::Top2);

        // Ordningen i beraknaFall (rad 1181-1202).
        auto addPair = [&](Wire a, Wire b) {
            PairCtx c;
            c.a = a;
            c.b = b;
            c.n1 = lineCount(in_, a);
            c.n2 = lineCount(in_, b);
            pairs.push_back(c);
        };
        addPair(Wire::Phase1, Wire::Phase2);
        addPair(Wire::Phase1, Wire::Phase3);
        addPair(Wire::Phase2, Wire::Phase3);
        if (t1) for (Wire p : phases) addPair(p, Wire::Top1);
        if (t2) for (Wire p : phases) addPair(p, Wire::Top2);
        if (t1 && t2) addPair(Wire::Top1, Wire::Top2);

        for (const PairCtx& c : pairs) {
            PairRow* row = nullptr;
            for (PairRow& r : res.rows)
                if (r.a == c.a && r.b == c.b) row = &r;
            for (Wind wind : {Wind::Left, Wind::Right}) {
                if (rules_.sampledDistance) runExcel(c, wind, *row);
                else runNew(c, wind, *row);
                if (!error_.empty()) break;
            }
            if (!error_.empty()) break;
        }
        if (!error_.empty()) {
            out.issues.push_back({IssueKind::Error, error_});
            return out;
        }
        if (!tr_.setPP) {
            out.issues.push_back({IssueKind::Error, "Det minsta avståndet gick inte att bestämma."});
            return out;
        }

        res.requiredPhasePhaseM = requiredPhasePhaseM(in_.settings.voltageKv);
        res.requiredPhaseTopM = requiredPhaseTopM(in_.settings.voltageKv);
        res.phasePhase = tr_.cPP;
        res.phasePhaseOk = !(tr_.cPP.distanceM < res.requiredPhasePhaseM);
        res.ok = res.phasePhaseOk;
        if (tr_.setPT) {
            res.phaseTop = tr_.cPT;
            res.phaseTopOk = !(tr_.cPT.distanceM < res.requiredPhaseTopM);
            res.ok = res.ok && *res.phaseTopOk;
        }
        out.result = std::move(res);
        return out;
    }

private:
    // Kontrollerar att allt beräkningen behöver finns. Missing är indata som saknas, Error är fel.
    void validate(SpanCalculation& out) {
        const Settings& S = in_.settings;
        if (!(S.voltageKv > 0)) out.issues.push_back({IssueKind::Missing, "Spänningsnivån saknas."});
        if (S.bundle != Bundle::Simplex && !(S.bundleHorizontalM > 0))
            out.issues.push_back({IssueKind::Missing, "Faskonfigurationens vågräta avstånd saknas."});
        if (S.bundle == Bundle::Triplex && !(S.bundleVerticalM > 0))
            out.issues.push_back({IssueKind::Missing, "Faskonfigurationens lodräta avstånd saknas."});
        const bool t1 = in_.top1 && in_.pole1.top1 && in_.pole2.top1;
        const bool t2 = in_.top2 && in_.pole1.top2 && in_.pole2.top2;
        // Topplinehållaren per stolpe: bara en hängstolpe med topplina behöver den.
        for (const PoleInput* p : {&in_.pole1, &in_.pole2})
            if ((t1 || t2) && p->chain == Chain::Suspension && !(p->topHolderLengthM > 0))
                out.issues.push_back({IssueKind::Missing, p->label + ": Topplinehållarens längd saknas."});
        auto badLoads = [](const LineLoads& l) {
            return !(l.normalSpanM > 0) || !(l.stakingMall > 0) || !(l.ei[0].mall > 0);
        };
        if (badLoads(in_.phase) || (t1 && badLoads(*in_.top1)) || (t2 && badLoads(*in_.top2)))
            out.issues.push_back({IssueKind::Error, "Linans lastfallstabell är ogiltig."});
        if (in_.pole1.northM == in_.pole2.northM && in_.pole1.eastM == in_.pole2.eastM)
            out.issues.push_back({IssueKind::Error, "Stolparna har samma koordinater."});
    }

    // Mittpunkten (punkt 10, delledare 0) för referenspunkten och lovartsvalet i läget Excel.
    // Punkt 10 är mitten av de 20 punkterna, och delledare 0 är den som Excel använder.
    const V3& mid(Wire w, Stage s, int caseNo, Wind wind) { return geo_.line(w, s, caseNo, wind).pts[0][10]; }

    // Referenspunkten 100 m till höger om spannet, ur mittpunkten på paretts andra lina i lastfall 12
    // (rad 3174-3207). Ger false för en bäring som koden inte hanterar.
    bool referencePoint(const PairCtx& c, double& refN, double& refE) {
        const double bg = spanBearing_;
        const V3& m = mid(c.b, Stage::Ei, 12, Wind::Left);
        const double rad = bg * (kLegacyPi / 200.0);
        const double cv = 100 * std::fabs(std::cos(rad));
        const double sv = 100 * std::fabs(std::sin(rad));
        double sE, sN;
        if (bg > 0 && bg < 100) { sE = 1; sN = -1; }
        else if (bg > 100 && bg < 200) { sE = -1; sN = -1; }
        else if (bg > 200 && bg < 300) { sE = -1; sN = 1; }
        else if ((bg > 300 && bg < 400) || (bg < 0 && bg > -100)) { sE = 1; sN = 1; }
        else if (bg == 0 || bg == 400) { sE = 1; sN = 1; }
        else if (bg == 100) { sE = 1; sN = -1; }
        else if (bg == 200) { sE = -1; sN = 1; }
        else if (bg == 300) { sE = 1; sN = 1; }
        else return false;
        refE = m[1] + sE * cv;
        refN = m[0] + sN * sv;
        return true;
    }

    // Vilken lina som får 100 % vind i läget Excel (E11). Vid vänster vind används mittpunkterna i 201-F, vid
    // höger vind ligger N i lastfall i respektive n. Lika avstånd avgörs på höjden i 201-F respektive 112-A.
    // Svaret är true när första linan har 100 %.
    bool excelFirstHundred(const PairCtx& c, Wind wind, int i, int n, double refN, double refE) {
        const bool left = wind == Wind::Left;
        const V3& m2e = mid(c.b, Stage::Ei, 13, Wind::Left);
        const V3& m1e = mid(c.a, Stage::Ei, 13, Wind::Left);
        const double n2 = left ? m2e[0] : mid(c.b, Stage::Ei, n, Wind::Left)[0];
        const double n1 = left ? m1e[0] : mid(c.a, Stage::Ei, i, Wind::Left)[0];
        const double d2 = hypot2(m2e[1] - refE, n2 - refN);
        const double d1 = hypot2(m1e[1] - refE, n1 - refN);
        const bool secondFirstHit = left ? d2 > d1 : d2 < d1;
        const bool firstFirstHit = left ? d2 < d1 : d2 > d1;
        if (secondFirstHit) return false;
        if (firstFirstHit) return true;
        const int hc = left ? 13 : 12;
        const auto& l2 = geo_.line(c.b, Stage::Ei, hc, Wind::Left).pts[0];
        const auto& l1 = geo_.line(c.a, Stage::Ei, hc, Wind::Left).pts[0];
        const double h2 = (l2[0][2] + l2[kPointCount - 1][2]) / 2;
        const double h1 = (l1[0][2] + l1[kPointCount - 1][2]) / 2;
        if (h2 > h1) return false;
        if (h2 < h1) return true;
        error_ = "Linorna ligger på samma ställe och går inte att skilja åt.";
        return true;
    }

    // Läget Excel för ett par och en vindriktning (Smsl_Avstand, rad 3102-5051). Case 1 räknas för alla
    // stadiekombinationer och Case 2 när caseB gäller efter sista kombinationen (E12). Punkt mot punkt.
    void runExcel(const PairCtx& c, Wind wind, PairRow& row) {
        double refN = 0, refE = 0;
        if (!referencePoint(c, refN, refE)) {
            error_ = "Spannets riktning kan inte användas.";
            return;
        }
        // Roller per (i, n): i 7-12 och n 18-23. Vid vänster vind är rollen densamma för alla.
        bool roleTab[6][6];
        for (int i = 7; i <= 12; ++i)
            for (int n = 18; n <= 23; ++n) {
                roleTab[i - 7][n - 18] = excelFirstHundred(c, wind, i, n, refN, refE);
                if (!error_.empty()) return;
            }
        // Rollen i det senast prövade varvet. Den väljer FALL-kolumnen och rollerna i Case 2.
        bool roleFinal = roleTab[5][5];
        bool caseBFinal = false;
        const int w = static_cast<int>(wind);

        for (int p = 0; p <= 1; ++p) {
            for (int q = 0; q <= 1; ++q) {
                bool caseB = false;
                if (skipStages(c, p, q)) {
                    caseBFinal = caseB;
                    continue;
                }
                const Stage sp = stageOfIndex(p), sq = stageOfIndex(q);
                double minW = 1e6;
                // Tabellerna för Case 2-villkoret, per (första har 100 %, e, f).
                std::optional<CaseBTables> tabs[2][3][3];
                // Delledarnas gränser följer rollen i det senaste varvet, och rollen kan växla mitt i slingan.
                // För många f ger då nästa e (line_5 och line_7), och för många e avslutar (line_6 och line_8).
                int emax = 2, fmax = 2;
                enum class Jump { None, NextE, Done };
                const auto onePair = [&](int e, int f) {
                        for (int i = 7; i <= 12; ++i)
                            for (int j = 0; j < kPointCount; ++j)
                                for (int n = 18; n <= 23; ++n) {
                                    const bool hf = roleTab[i - 7][n - 18];
                                    roleFinal = hf;
                                    emax = (hf ? c.n1 : c.n2) - 1;
                                    fmax = (hf ? c.n2 : c.n1) - 1;
                                    if (f > fmax) return Jump::NextE;
                                    if (e > emax) return Jump::Done;
                                    const Wire wh = hf ? c.a : c.b, ws = hf ? c.b : c.a;
                                    const Stage sh = hf ? sp : sq, ss = hf ? sq : sp;
                                    const LineData& dh = geo_.line(wh, sh, i, wind);
                                    const LineData& ds = geo_.line(ws, ss, n, wind);
                                    auto& tab = tabs[hf ? 1 : 0][e][f];
                                    if (!tab)
                                        tab = caseBTables(geo_.line(wh, sh, 7, wind).pts[static_cast<std::size_t>(e)],
                                                          geo_.line(ws, ss, 18, wind).pts[static_cast<std::size_t>(f)]);
                                    const auto& ph = dh.pts[static_cast<std::size_t>(e)];
                                    const auto& ps = ds.pts[static_cast<std::size_t>(f)];
                                    for (int m = 0; m < kPointCount; ++m) {
                                        if (betaOf(*tab, j, m) < tab->alpha[static_cast<std::size_t>(j)]) caseB = true;
                                        const V3& pj = ph[static_cast<std::size_t>(j)];
                                        const V3& pm = ps[static_cast<std::size_t>(m)];
                                        const double d = dist3(pj, pm);
                                        if (d < minW) minW = d;
                                        offer(tr_, c, d, hf, i, n, sp, sq, wind, caseB ? 2 : 1, hf ? pj : pm, hf ? pm : pj, e, f);
                                    }
                                }
                        return Jump::None;
                };
                bool done = false;
                for (int e = 0; e <= emax && !done; ++e)
                    for (int f = 0; f <= fmax; ++f) {
                        const Jump jump = onePair(e, f);
                        done = jump == Jump::Done;
                        if (jump != Jump::None) break;
                    }
                row.cells[static_cast<std::size_t>(w)][static_cast<std::size_t>(fallColumn(c, p, q, roleFinal))].case1 = minW;
                caseBFinal = caseB;
            }
        }
        if (!caseBFinal) return;

        // Case 2 med rollerna från sista varvet (rad 3685-4128).
        const int emax = (roleFinal ? c.n1 : c.n2) - 1;
        const int fmax = (roleFinal ? c.n2 : c.n1) - 1;
        for (int p = 0; p <= 1; ++p) {
            for (int q = 0; q <= 1; ++q) {
                if (skipStages(c, p, q)) continue;
                const Stage sp = stageOfIndex(p), sq = stageOfIndex(q);
                double minB = 1e6;
                const Wire wh = roleFinal ? c.a : c.b, ws = roleFinal ? c.b : c.a;
                const Stage sh = roleFinal ? sp : sq, ss = roleFinal ? sq : sp;
                for (int e = 0; e <= emax; ++e)
                    for (int f = 0; f <= fmax; ++f)
                        for (int i = 1; i <= 7; ++i)
                            for (int j = 0; j < kPointCount; ++j)
                                for (int n = 13; n <= 18; ++n) {
                                    const auto& ph = geo_.line(wh, sh, i, wind).pts[static_cast<std::size_t>(e)];
                                    const auto& ps = geo_.line(ws, ss, n, wind).pts[static_cast<std::size_t>(f)];
                                    for (int m = 0; m < kPointCount; ++m) {
                                        const V3& pj = ph[static_cast<std::size_t>(j)];
                                        const V3& pm = ps[static_cast<std::size_t>(m)];
                                        const double d = dist3(pj, pm);
                                        if (d < minB) minB = d;
                                        offer(tr_, c, d, roleFinal, i, n, sp, sq, wind, 2, roleFinal ? pj : pm,
                                              roleFinal ? pm : pj, e, f);
                                    }
                                }
                row.cells[static_cast<std::size_t>(w)][static_cast<std::size_t>(fallColumn(c, p, q, roleFinal))].case2 = minB;
            }
        }
    }

    // Läget Ny för ett par och en vindriktning: lovart ur mittpunkterna i 201-F (S10), Case 2 per
    // stadiekombination (S11) med minimumets riktiga fall (S12), och exakt minsta avstånd (S14).
    void runNew(const PairCtx& c, Wind wind, PairRow& row) {
        const int w = static_cast<int>(wind);
        for (int p = 0; p <= 1; ++p) {
            for (int q = 0; q <= 1; ++q) {
                if (skipStages(c, p, q)) continue;
                const Stage sp = stageOfIndex(p), sq = stageOfIndex(q);

                // Sidoläget (åt höger om spannet) för linornas mitt i 201-F, medelvärde över delledarna.
                auto side = [&](Wire wire, Stage st) {
                    const LineData& d = geo_.line(wire, st, 13, Wind::Left);
                    double s = 0;
                    for (int sub = 0; sub < d.subs; ++sub) {
                        const V3& m = d.pts[static_cast<std::size_t>(sub)][10];
                        s +=(m[0] - in_.pole1.northM) * nrmN_ + (m[1] - in_.pole1.eastM) * nrmE_;
                    }
                    return s / d.subs;
                };
                const double diff = side(c.a, sp) - side(c.b, sq);
                // Vänster vind: den mest vänstra linan (minst sidoläge) tar vinden först. Höger vind tvärtom.
                std::vector<bool> roles;
                const double signed_ = wind == Wind::Left ? -diff : diff;
                if (signed_ > kTieM) roles = {true};
                else if (signed_ < -kTieM) roles = {false};
                else roles = {true, false};

                for (bool hf : roles) {
                    const Wire wh = hf ? c.a : c.b, ws = hf ? c.b : c.a;
                    const Stage sh = hf ? sp : sq, ss = hf ? sq : sp;
                    const int ne = hf ? c.n1 : c.n2;
                    const int nf = hf ? c.n2 : c.n1;

                    // Case 2-villkoret för stadiekombinationen och rollen.
                    bool caseB = false;
                    for (int e = 0; e < ne && !caseB; ++e)
                        for (int f = 0; f < nf && !caseB; ++f) {
                            const CaseBTables t = caseBTables(geo_.line(wh, sh, 7, wind).pts[static_cast<std::size_t>(e)],
                                                              geo_.line(ws, ss, 18, wind).pts[static_cast<std::size_t>(f)]);
                            for (int j = 0; j < kPointCount && !caseB; ++j)
                                for (int m = 0; m < kPointCount; ++m)
                                    if (betaOf(t, j, m) < t.alpha[static_cast<std::size_t>(j)]) {
                                        caseB = true;
                                        break;
                                    }
                        }

                    auto scan = [&](int iLo, int iHi, int nLo, int nHi, int caseNo) -> std::optional<double> {
                        double best = 1e6;
                        for (int e = 0; e < ne; ++e)
                            for (int f = 0; f < nf; ++f)
                                for (int i = iLo; i <= iHi; ++i)
                                    for (int n = nLo; n <= nHi; ++n) {
                                        const LineData& dh = geo_.line(wh, sh, i, wind);
                                        const LineData& ds = geo_.line(ws, ss, n, wind);
                                        const auto ad = arcDistance(dh.arcs[static_cast<std::size_t>(e)],
                                                                    ds.arcs[static_cast<std::size_t>(f)]);
                                        if (!ad) return std::nullopt;
                                        if (ad->distanceM < best) best = ad->distanceM;
                                        const V3 ph = arcAbsolute(in_, dh.arcs[static_cast<std::size_t>(e)], ad->u);
                                        const V3 ps = arcAbsolute(in_, ds.arcs[static_cast<std::size_t>(f)], ad->v);
                                        offer(tr_, c, ad->distanceM, hf, i, n, sp, sq, wind, caseNo, hf ? ph : ps,
                                              hf ? ps : ph, e, f);
                                    }
                        return best;
                    };
                    const auto m1 = scan(7, 12, 18, 23, 1);
                    if (!m1) {
                        error_ = "Det minsta avståndet gick inte att bestämma.";
                        return;
                    }
                    TableCell& cell = row.cells[static_cast<std::size_t>(w)][static_cast<std::size_t>(fallColumn(c, p, q, hf))];
                    cell.case1 = *m1;
                    if (caseB) {
                        const auto m2 = scan(1, 7, 13, 18, 2);
                        if (!m2) {
                            error_ = "Det minsta avståndet gick inte att bestämma.";
                            return;
                        }
                        cell.case2 = *m2;
                    }
                }
            }
        }
    }

    const SpanInput& in_;
    Geometry geo_;
    ClashRules rules_;
    Tracker tr_;
    std::string error_;
    double spanBearing_ = 0;
    double nrmN_ = 0;
    double nrmE_ = 0;
};

} // namespace

// Kraven, 0.007 * Um och 0.006 * Um som double, som i arket.
double requiredPhasePhaseM(double voltageKv) { return 0.007 * voltageKv; }
double requiredPhaseTopM(double voltageKv) { return 0.006 * voltageKv; }

// Namnet på lastfall 1-23 och linan.
std::string caseName(int caseNo) {
    if (caseNo < 1 || caseNo > kCaseCount) return {};
    return kCaseNames[caseNo - 1];
}
std::string wireName(Wire wire) {
    switch (wire) {
    case Wire::Phase1: return "FAS1";
    case Wire::Phase2: return "FAS2";
    case Wire::Phase3: return "FAS3";
    case Wire::Top1: return "TOPP1";
    case Wire::Top2: return "TOPP2";
    }
    return {};
}

// Sammanslagningen för ett spann: indatakontroll, de tre stegen och domen.
SpanCalculation calculateSpan(const SpanInput& input) {
    SpanSolver solver(input);
    return solver.run();
}

// Isolatorutslaget (ark 6) för linan vid stolpe pole.
Swing chainSwing(const SpanInput& in, int pole, Wire wire, Stage stage, int caseNo, Wind wind) {
    return swingCore(in, pole, wire, stage, caseNo, wind).swing;
}

// Linans utsvängning i gon (ark 7 kolumn Q), TECKEN = +1.
double conductorSwingGon(const SpanInput& in, Wire wire, Stage stage, int caseNo) {
    const ClashRules r = rulesFor(in.settings.mode);
    const LineLoads* ll = loadsOf(in, wire);
    const CaseLoad& c = caseLoadOf(*ll, stage, caseNo);
    return std::atan(c.windNPerM / (c.iceNPerM + ll->selfWeightNPerM)) * (200.0 / sheetPi(in, r));
}

// Punkterna för en delledare i absoluta N, E, Z: läget Excel som arket, läget Ny som bågen i u = j / 19.
std::array<std::array<double, 3>, kPointCount> wirePoints(const SpanInput& in, Wire wire, int sub, Stage stage,
                                                          int caseNo, Wind wind) {
    if (rulesFor(in.settings.mode).sampledDistance) return excelPoints(in, wire, sub, stage, caseNo, wind);
    const Arc a = arcOf(in, wire, sub, stage, caseNo, wind);
    std::array<V3, kPointCount> pts{};
    for (int j = 0; j < kPointCount; ++j)
        pts[static_cast<std::size_t>(j)] = arcAbsolute(in, a, static_cast<double>(j) / (kPointCount - 1));
    return pts;
}

// Linbågen relativt FAS2 vid stolpe 1.
Arc wireArc(const SpanInput& in, Wire wire, int sub, Stage stage, int caseNo, Wind wind) {
    return arcOf(in, wire, sub, stage, caseNo, wind);
}

// Antalet delledare på linan: 1 för topplinorna, faskonfigurationens för faserna.
int subCount(const SpanInput& in, Wire wire) { return lineCount(in, wire); }

// Linan finns när den är en fas, eller en topplina med lastfallstabell och infästning på båda stolparna
// (samma regel som tabellens rader och beräkningen).
bool wireExists(const SpanInput& in, Wire wire) {
    switch (wire) {
    case Wire::Top1: return in.top1 && in.pole1.top1 && in.pole2.top1;
    case Wire::Top2: return in.top2 && in.pole1.top2 && in.pole2.top2;
    default: return true;
    }
}

// Lastfallet har vind för linan när vindfaktorn M inte är 0. En lina som saknas har ingen vind.
bool caseHasWind(const SpanInput& in, Wire wire, Stage stage, int caseNo) {
    const LineLoads* ll = loadsOf(in, wire);
    if (ll == nullptr || caseNo < 1 || caseNo > kCaseCount) return false;
    return caseLoadOf(*ll, stage, caseNo).windFactor != 0;
}

// Kedjan vid stolpe pole: infästningen, kedjans ände efter utslaget och delledarnas fästen. Spänn har
// ingen kedja, så änden är infästningen. En lina som saknas ger tomma punkter.
ChainPoints chainPoints(const SpanInput& in, int pole, Wire wire, Stage stage, int caseNo, Wind wind) {
    ChainPoints out;
    out.subCount = lineCount(in, wire);
    if (loadsOf(in, wire) == nullptr) return out;
    const PoleInput& P = poleOf(in, pole);
    const Dir d = dirOf(in, P);
    const V3 F = fixedPoint(P, d, offsetOf(P, wire));
    out.attachment = F;
    if (P.chain == Chain::Tension) {
        out.end = F;
    } else {
        const bool top = isTop(wire);
        const int j = top ? 1 : phaseIndex(wire);
        const double Lk = top ? P.topHolderLengthM : P.chainLengthM[static_cast<std::size_t>(j)];
        out.end = chainEndAt(F, d, Lk, swingCore(in, pole, wire, stage, caseNo, wind).usedRad);
    }
    for (int sub = 0; sub < out.subCount; ++sub)
        out.subs[static_cast<std::size_t>(sub)] = endPoint(in, pole, wire, sub, stage, caseNo, wind);
    return out;
}

// Linbågen i N, E, Z: arkets 20 punkter i läget Excel, och samples punkter (minst 2) längs bågen i
// läget Ny. Tom för en lina som saknas.
std::vector<std::array<double, 3>> wireCurve(const SpanInput& in, Wire wire, int sub, Stage stage, int caseNo,
                                             Wind wind, int samples) {
    if (loadsOf(in, wire) == nullptr) return {};
    if (rulesFor(in.settings.mode).sampledDistance) {
        const auto pts = excelPoints(in, wire, sub, stage, caseNo, wind);
        return std::vector<V3>(pts.begin(), pts.end());
    }
    const int count = std::max(samples, 2);
    const Arc a = arcOf(in, wire, sub, stage, caseNo, wind);
    std::vector<V3> pts;
    pts.reserve(static_cast<std::size_t>(count));
    for (int j = 0; j < count; ++j) pts.push_back(arcAbsolute(in, a, static_cast<double>(j) / (count - 1)));
    return pts;
}

// Strecket på spannlinjen: vågräta avståndet (N, E) från stolpe 1:s FAS2 till minimumets punkt på
// parets första lina, delat med spannlängden. Inte begränsat till 0-1.
double spanFraction(const SpanInput& in, const Closest& closest) {
    const double length = hypot2(in.pole2.northM - in.pole1.northM, in.pole2.eastM - in.pole1.eastM);
    if (!(length > 0)) return 0.0;
    return hypot2(closest.pointA[0] - in.pole1.northM, closest.pointA[1] - in.pole1.eastM) / length;
}

// Bisektrisens bäring vid stolpe 1 och 2 (gon). Läget Ny: θ + 100 − β₁/2 och θ + 100 + β₂/2 normerat.
// Läget Excel är calcBaring (rad 9773-10110) med π = 3,1415 och kvadrantgrenarna, som kan ge en bäring
// utanför [0, 400) (E10). Ogiltiga koordinater ger NaN.
std::array<double, 2> bisectorBearings(CalcMode mode, double north1, double east1, double beta1Gon, double north2,
                                       double east2, double beta2Gon) {
    if (north1 == north2 && east1 == east2) return {kNaN, kNaN};
    if (mode == CalcMode::New) {
        const double theta = std::atan2(east2 - east1, north2 - north1) * 200.0 / std::numbers::pi;
        return {norm400(theta + 100 - beta1Gon / 2), norm400(theta + 100 + beta2Gon / 2)};
    }
    if (north1 == 0 && east1 == 0 && north2 == 0 && east2 == 0) return {kNaN, kNaN};

    const double k = kLegacyPi;
    const double genhet = k / 200.0;
    const double br1 = std::fabs(beta1Gon * genhet);
    const double br2 = std::fabs(beta2Gon * genhet);
    const double dx = north2 - north1;
    const double dy = east2 - east1;
    auto acosFormat = [&](double alpha, bool snapOne) {
        const double r3 = std::round(alpha * 1000.0) / 1000.0;
        if (r3 == -1.0) return k;
        if (snapOne && r3 == 1.0) return 0.0;
        return std::acos(std::clamp(alpha, -1.0, 1.0));
    };
    auto toGon = [&](double beta) {
        const double g = beta * (200.0 / k);
        if (g < 0 && g > -100) return g + 400;
        if (g >= 400 && g < 500) return g - 400;
        if (g >= 500 && g < 600) return g - 500;
        return g;
    };

    // Stolpe 1: referenspunkt 667,816 m norr om stolpen.
    const double xref1 = north1 + 667.816;
    const double a1 = hypot2(north1 - north2, east1 - east2);
    const double b1 = hypot2(xref1 - north2, east1 - east2);
    const double c1 = hypot2(north1 - xref1, 0.0);
    const double alpha1 = acosFormat((a1 * a1 + c1 * c1 - b1 * b1) / (2 * a1 * c1), true);
    const bool pos1 = beta1Gon >= 0;
    double beta;
    if (dx < 0 && dy < 0) beta = pos1 ? 2 * k - std::fabs(alpha1 - (k / 2 + br1 / 2 - br1)) : 2 * k - (alpha1 - (k / 2 + br1 / 2));
    else if (dx < 0 && dy > 0) beta = pos1 ? alpha1 + (k / 2 + br1 / 2) - br1 : alpha1 + (k / 2 + br1 / 2);
    else if (dx > 0 && dy > 0) beta = pos1 ? k / 2 + br1 / 2 + (alpha1 - br1) : k / 2 + br1 / 2 + alpha1;
    else if (dx > 0 && dy < 0) beta = pos1 ? k - 1.5 * br1 - alpha1 - (k / 2 - br1) : k - (k - 1.5 * br1 + alpha1 - (k / 2 - br1));
    else if (dy > 0 && dx == 0) beta = pos1 ? k / 2 + br1 / 2 + (alpha1 - br1) : k / 2 + br1 / 2 + (alpha1 - br1) + br1;
    else if (dy < 0 && dx == 0) beta = pos1 ? k - 1.5 * br1 - alpha1 - (k / 2 - br1) : k - 1.5 * br1 - alpha1 - (k / 2 - br1) + br1;
    else if (dx > 0 && dy == 0) beta = pos1 ? k - (k / 2 + br1 / 2 + (alpha1 - br1) + br1) : k / 2 + br1 / 2 + (alpha1 - br1);
    else beta = pos1 ? alpha1 + (k / 2 + br1 / 2) - br1 : alpha1 + (k / 2 + br1 / 2);
    const double bearing1 = toGon(beta);

    // Stolpe 2: referenspunkt 667 m söder om stolpen.
    const double xref2 = north2 - 667;
    const double a2 = hypot2(north1 - north2, east1 - east2);
    const double b2 = hypot2(xref2 - north1, east2 - east1);
    const double c2 = hypot2(north2 - xref2, 0.0);
    const double alpha2 = acosFormat((a2 * a2 + c2 * c2 - b2 * b2) / (2 * a2 * c2), false);
    const double h = k / 2 - br2 / 2;
    if (dx < 0 && dy < 0) beta = beta2Gon <= 0 ? 2 * k - (k - (k - alpha2) - h) : 2 * k - (k - (k - alpha2) - br2 - h);
    else if (dx < 0 && dy > 0) beta = beta2Gon <= 0 ? k + alpha2 - h - br2 : k + alpha2 - h;
    else if (dx > 0 && dy > 0) beta = beta2Gon <= 0 ? k - (k - (h + alpha2)) : k - (h - alpha2);
    else if (dx > 0 && dy < 0) beta = beta2Gon < 0 ? k - alpha2 - ((k + br2) / 2) : k - alpha2 - ((k - br2) / 2);
    else if (dy > 0 && dx == 0) beta = beta2Gon > 0 ? k - (h - alpha2) : k - (h - alpha2) - br2;
    else if (dy < 0 && dx == 0) beta = beta2Gon > 0 ? k - alpha2 - ((k - br2) / 2) : k - alpha2 - ((k - br2) / 2) - br2;
    else if (dx > 0 && dy == 0) beta = beta2Gon > 0 ? k - (h - alpha2) : k - (h - alpha2) - br2;
    else beta = beta2Gon < 0 ? k + alpha2 - h - br2 : k + alpha2 - h;
    const double bearing2 = toGon(beta);
    return {bearing1, bearing2};
}

} // namespace kalkyl::clashcalc
