// Tester för sammanslagningens beräkning (libs/clashCalc/clash_calc.h och clash_parts.h): kraven,
// bäringen, isolatorutslaget och linutsvängningen mot ark 6 och 7 i Sammanslagning.xlsm, kedjans vindlast,
// det exakta avståndet, syntetiska fall i läget Ny och provets slutavstånd (clashcalc_sample).
// Programmet körs utan argument (alla tester utom provet och facit), med "sample" eller med "facit".
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <numbers>
#include <random>
#include <string>
#include <vector>

#include "clash_cases_facit.h"
#include "clashCalc/clash_calc.h"
#include "clashCalc/clash_parts.h"
#include "clashcalc_facit.h"
#include "clashcalc_sample.h"
#include "clashcalc_sheet_facit.h"

using namespace kalkyl::clashcalc;

namespace {

int gFailures = 0;

void check(bool ok, const std::string& what) {
    if (!ok) {
        ++gFailures;
        std::printf("FEL: %s\n", what.c_str());
    }
}

// Jämför två tal med relativ och absolut tolerans.
void checkNear(double got, double want, double tol, const std::string& what) {
    const bool ok = std::fabs(got - want) <= tol * std::max(1.0, std::fabs(want));
    if (!ok) {
        ++gFailures;
        std::printf("FEL: %s: fick %.17g, väntade %.17g\n", what.c_str(), got, want);
    }
}

// Lastfallens vindlastfaktor M (planen 3.4), från provets header.
using detail::kWindFactor;

// Ett enkelt spann för syntetiska fall: två lika stolpar 300 m isär i norr, hängkedja och raka stolpar.
// Linorna är en enkel egengjord tabell så att det går att räkna för hand: vinden är wind·M, och nedhänget
// är sagBase + sagStep·lastfallsnummer, så att två lastfall aldrig har samma båge.
LineLoads simpleLoads(double wind, double sagBase, double sagStep) {
    LineLoads l;
    l.selfWeightNPerM = 15;
    l.normalSpanM = 300;
    l.stakingMall = 400;
    l.windPressureNPerM2 = wind > 0 ? 250 : 0;
    for (int i = 0; i < kCaseCount; ++i) {
        CaseLoad c;
        c.windFactor = kWindFactor[i];
        c.windNPerM = wind * kWindFactor[i];
        c.iceNPerM = 0;
        c.sagM = sagBase + sagStep * (i + 1);
        c.forceN = 20000;
        c.mall = 400;
        l.ei[static_cast<std::size_t>(i)] = c;
        l.ep[static_cast<std::size_t>(i)] = c;
    }
    return l;
}

SpanInput simpleInput(CalcMode mode, Bundle bundle, double wind) {
    SpanInput in;
    in.settings.mode = mode;
    in.settings.voltageKv = 145;
    in.settings.bundle = bundle;
    in.settings.bundleHorizontalM = 0.3;
    in.settings.bundleVerticalM = 0.5;
    for (int k = 0; k < 2; ++k) {
        PoleInput& p = k == 0 ? in.pole1 : in.pole2;
        p.topHolderLengthM = 0.25;
        p.topHolderWeightKg = 20;
        p.northM = k == 0 ? 0 : 300;
        p.eastM = 0;
        p.zFas2M = 100;
        p.bisectorGon = 100;   // rakt norrut, X åt höger = åt öster
        p.breakAngleGon = 0;
        p.ahM = 300;
        p.avM = {300, 300, 300};
        p.topAvM = 300;
        p.chainLengthM = {3, 3, 3};
        p.chainWeightKg = {200, 200, 200};
        p.phase1 = {-6, 0};
        p.phase3 = {6, 0};
        p.top1 = Offset{-3, 5};
        p.top2 = Offset{3, 5};
    }
    in.phase = simpleLoads(wind, 6, 0.1);
    in.top1 = simpleLoads(wind, 5, 0.02);
    in.top2 = simpleLoads(wind, 5, 0.02);
    return in;
}

// Provets AI-koordinater förskjutna med (-7 201 000, -539 000) och brytvinklarna ger bäringarna i AE27/AE38.
void testBearing() {
    const auto ex = bisectorBearings(CalcMode::Excel, 72.88, 155.45, -9.8, 411.68, 138.84, -0.2);
    checkNear(ex[0], 101.78131454121885, 1e-9, "bäring stolpe 1 Excel");
    checkNear(ex[1], 96.78131454121899, 1e-9, "bäring stolpe 2 Excel");
    const auto nw = bisectorBearings(CalcMode::New, 72.88, 155.45, -9.8, 411.68, 138.84, -0.2);
    checkNear(nw[0], 101.78131454121885, 1e-3, "bäring stolpe 1 Ny");
    checkNear(nw[1], 96.78131454121899, 1e-3, "bäring stolpe 2 Ny");

    // Rak linje norrut: bisektrisen är 100 gon åt höger.
    const auto north = bisectorBearings(CalcMode::New, 0, 0, 0, 100, 0, 0);
    checkNear(north[0], 100, 1e-9, "norrut b1");
    checkNear(north[1], 100, 1e-9, "norrut b2");
    // Högersväng 10 gon vid stolpe 1: b1 = 95.
    const auto right = bisectorBearings(CalcMode::New, 0, 0, 10, 100, 0, 0);
    checkNear(right[0], 95, 1e-9, "högersväng b1");
    // En linje mot 399,99 gon normeras till [0, 400).
    const double th = 399.99 * std::numbers::pi / 200.0;
    const auto wrap = bisectorBearings(CalcMode::New, 0, 0, 0, 100 * std::cos(th), 100 * std::sin(th), 0);
    check(wrap[0] >= 0 && wrap[0] < 400, "normerad bäring");
    checkNear(wrap[0], 99.99, 1e-9, "399,99 gon ger 99,99");
    // Samma koordinater ger inget svar.
    check(std::isnan(bisectorBearings(CalcMode::New, 5, 5, 0, 5, 5, 0)[0]), "samma koordinater");
    check(std::isnan(bisectorBearings(CalcMode::Excel, 5, 5, 0, 5, 5, 0)[0]), "samma koordinater Excel");
}

void testRequired() {
    checkNear(requiredPhasePhaseM(72.5), 0.5075, 1e-12, "krav fas-fas 72,5 kV");
    checkNear(requiredPhaseTopM(72.5), 0.435, 1e-12, "krav fas-topp 72,5 kV");
    checkNear(requiredPhasePhaseM(420), 2.94, 1e-12, "krav fas-fas 420 kV");
    checkNear(requiredPhaseTopM(420), 2.52, 1e-12, "krav fas-topp 420 kV");
    check(caseName(1) == "101-G" && caseName(23) == "211-D" && caseName(7) == "107-B", "lastfallens namn");
    check(wireName(Wire::Phase2) == "FAS2" && wireName(Wire::Top2) == "TOPP2", "linans namn");
}

// Isolatorutslaget i läget Excel mot ark 6: toppens värden med full precision, fasens som Format avrundar dem.
void testSwingSheet() {
    const SpanInput in = sampleInput(CalcMode::Excel);
    for (const auto& f : kalkyl::testfacit::kSwingFacit) {
        const int pole = f.block < 2 ? 0 : 1;
        const Wind wind = (f.block % 2 == 0) ? Wind::Left : Wind::Right;
        const Stage stage = f.stage == 0 ? Stage::Ei : Stage::Ep;
        const std::string tag = "ark 6 block " + std::to_string(f.block) + " stadium " + std::to_string(f.stage) +
                                " lastfall " + std::to_string(f.caseNo);
        const Swing top = chainSwing(in, pole, Wire::Top1, stage, f.caseNo, wind);
        checkNear(top.horizontalN, f.topH, 1e-9, tag + " topp H");
        checkNear(top.verticalN, f.topV, 1e-9, tag + " topp V");
        checkNear(top.chainForceN, f.topForce, 1e-9, tag + " topp kraft");
        checkNear(top.angleGon, f.topAngle, 1e-9, tag + " topp vinkel");
        check(static_cast<int>(std::floor(top.avM + 0.5)) == f.topAv, tag + " topp av");
        check(top.chainWindN == 0, tag + " topp kedjevind är 0 i Excel");

        const Swing ph = chainSwing(in, pole, Wire::Phase1, stage, f.caseNo, wind);
        check(static_cast<int>(std::round(ph.horizontalN)) == f.phaseH, tag + " fas H");
        check(static_cast<int>(std::round(ph.verticalN)) == f.phaseV, tag + " fas V");
        check(static_cast<int>(std::round(ph.chainForceN)) == f.phaseForce, tag + " fas kraft");
        checkNear(std::round(ph.angleGon * 100) / 100, f.phaseAngle, 1e-9, tag + " fas vinkel");
        check(static_cast<int>(std::floor(ph.avM + 0.5)) == f.phaseAv, tag + " fas av");
    }
}

// Linutsvängningen (ark 7 kolumn Q) och spannlängden Z8.
void testSwingSheet7() {
    const SpanInput in = sampleInput(CalcMode::Excel);
    for (int s = 0; s < 2; ++s)
        for (int c = 0; c < 9; ++c) {
            const int caseNo = kalkyl::testfacit::kSwingFacitCases[c];
            const Stage st = s == 0 ? Stage::Ei : Stage::Ep;
            checkNear(conductorSwingGon(in, Wire::Top1, st, caseNo), kalkyl::testfacit::kTopSwingGon[s * 9 + c], 1e-12,
                      "ark 7 topp lastfall " + std::to_string(caseNo));
            checkNear(conductorSwingGon(in, Wire::Phase1, st, caseNo), kalkyl::testfacit::kPhaseSwingGon[s * 9 + c],
                      1e-12, "ark 7 fas lastfall " + std::to_string(caseNo));
        }
    const SpanCalculation calc = calculateSpan(in);
    check(calc.result.has_value(), "provet räknas");
    if (calc.result) checkNear(calc.result->spanLengthM, 332.24695526357056, 1e-12, "spannlängden Z8");
}

int checkSample(const SpanResult& r);

bool isTopWire(Wire w) { return w == Wire::Top1 || w == Wire::Top2; }

// Provets slutavstånd i läget Excel (preliminärt, grindar inte). Skriver utfallet.
int runSample() {
    const SpanInput in = sampleInput(CalcMode::Excel);
    const SpanCalculation calc = calculateSpan(in);
    if (!calc.result) {
        std::printf("Provet kunde inte räknas.\n");
        for (const auto& i : calc.issues) std::printf("  %s\n", i.message.c_str());
        return 1;
    }
    const SpanResult& r = *calc.result;
    std::printf("fas-fas: %.16g (väntat 6.0147373298908544) %s / %s Case %d\n", r.phasePhase.distanceM,
                r.phasePhase.caseA.c_str(), r.phasePhase.caseB.c_str(), r.phasePhase.caseNo);
    if (r.phaseTop)
        std::printf("fas-topp: %.16g (väntat 5.234268102558354) topp %s fas %s Case %d\n", r.phaseTop->distanceM,
                    r.phaseTop->caseB.c_str(), r.phaseTop->caseA.c_str(), r.phaseTop->caseNo);
    std::printf("fas-fas %s, fas-topp %s\n", r.phasePhaseOk ? "OK" : "EJ OK",
                r.phaseTopOk ? (*r.phaseTopOk ? "OK" : "EJ OK") : "-");
    for (const PairRow& row : r.rows) {
        std::printf("%s-%s:", wireName(row.a).c_str(), wireName(row.b).c_str());
        for (int w = 0; w < 2; ++w) {
            std::printf(" |");
            for (int f = 0; f < 8; ++f) {
                const TableCell& c = row.cells[static_cast<std::size_t>(w)][static_cast<std::size_t>(f)];
                if (!c.case1) std::printf("    -   ");
                else if (c.case2) std::printf(" %4.1f|%4.1f", *c.case1, *c.case2);
                else std::printf(" %5.1f  ", *c.case1);
            }
        }
        std::printf("\n");
    }
    return checkSample(r);
}

// Hjälp för att jämföra tabellens celler med en decimal.
std::string oneDecimal(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.1f", std::round(v * 10) / 10);
    return buf;
}

} // namespace

namespace {

// Provets tabell i ark 2 (planen 12.3), per rad: vänster vind (D-K) och höger vind (Q-X), FALL 1-8.
struct SampleRow {
    Wire a, b;
    const char* cells[2][8];
};
const SampleRow kSampleRows[] = {
    {Wire::Phase1, Wire::Top1, {{"6.9", "-", "7.2", "-", "6.5", "-", "7.2", "-"}, {"-", "7.7", "-", "7.8", "-", "7.6", "-", "7.8"}}},
    {Wire::Phase1, Wire::Top2, {{"12.0", "-", "12.0", "-", "12.0", "-", "12.0", "-"}, {"-", "13.8", "-", "13.8", "-", "13.8", "-", "13.8"}}},
    {Wire::Phase2, Wire::Top1, {{"-", "8.5", "-", "8.9", "-", "8.3", "-", "8.8"}, {"6.2", "-", "7.4", "-", "5.7", "-", "6.9", "-"}}},
    {Wire::Phase2, Wire::Top2, {{"7.0", "-", "7.8", "-", "6.5", "-", "7.5", "-"}, {"-", "8.9", "-", "8.9", "-", "8.8", "-", "8.9"}}},
    {Wire::Phase3, Wire::Top1, {{"-", "13.7", "-", "13.7", "-", "13.7", "-", "13.7"}, {"10.9", "-", "11.7", "-", "10.5", "-", "11.3", "-"}}},
    {Wire::Phase3, Wire::Top2, {{"-", "7.3", "-", "7.8", "-", "7.0", "-", "7.7"}, {"6.8|5.8", "-", "7.2|6.9", "-", "6.5|5.2", "-", "7.1|6.4", "-"}}},
    {Wire::Phase1, Wire::Phase2, {{"-", "6.0", "-", "-", "-", "-", "-", "6.0"}, {"6.0", "-", "-", "-", "-", "-", "6.0", "-"}}},
    {Wire::Phase1, Wire::Phase3, {{"-", "12.5", "-", "-", "-", "-", "-", "12.5"}, {"12.5", "-", "-", "-", "-", "-", "12.5", "-"}}},
    {Wire::Phase2, Wire::Phase3, {{"-", "6.0", "-", "-", "-", "-", "-", "6.0"}, {"6.0", "-", "-", "-", "-", "-", "6.0", "-"}}},
    {Wire::Top1, Wire::Top2, {{"-", "8.4", "-", "-", "-", "-", "-", "8.4"}, {"8.4", "-", "-", "-", "-", "-", "8.4", "-"}}},
};

// Jämför provets resultat med arkets sparade (preliminärt). Ger 0 när allt stämmer.
int checkSample(const SpanResult& r) {
    const int before = gFailures;
    checkNear(r.phasePhase.distanceM, 6.0147373298908544, 1e-8, "fas-fas");
    check(r.phasePhase.caseA == "107-B" && r.phasePhase.caseB == "208-C6D4" && r.phasePhase.caseNo == 1,
          "fas-fas lastfall och Case");
    check(r.phaseTop.has_value(), "fas-topp finns");
    if (r.phaseTop) {
        checkNear(r.phaseTop->distanceM, 5.234268102558354, 1e-8, "fas-topp");
        check(r.phaseTop->caseB == "104-E6B4" && r.phaseTop->caseA == "206-C" && r.phaseTop->caseNo == 2,
              "fas-topp lastfall och Case");
    }
    check(r.phasePhaseOk && r.phaseTopOk && *r.phaseTopOk && r.ok, "provet är OK");
    check(r.rows.size() == 10, "tio rader");
    for (const SampleRow& want : kSampleRows) {
        const PairRow* row = nullptr;
        for (const PairRow& pr : r.rows)
            if (pr.a == want.a && pr.b == want.b) row = &pr;
        check(row != nullptr, "raden finns");
        if (!row) continue;
        for (int w = 0; w < 2; ++w)
            for (int f = 0; f < 8; ++f) {
                const TableCell& c = row->cells[static_cast<std::size_t>(w)][static_cast<std::size_t>(f)];
                std::string got = "-";
                if (c.case1) {
                    got = oneDecimal(*c.case1);
                    if (c.case2) got += "|" + oneDecimal(*c.case2);
                }
                check(got == want.cells[w][f], "tabellen " + wireName(want.a) + "-" + wireName(want.b) + " vind " +
                                                   std::to_string(w) + " fall " + std::to_string(f + 1) + ": fick " +
                                                   got + ", väntade " + want.cells[w][f]);
            }
    }
    return gFailures == before ? 0 : 1;
}

// Provet i läget Ny räknas och ger ett svar. Fallen i Closest hör ihop med Case 1 respektive 2.
void testSampleNew() {
    const SpanCalculation calc = calculateSpan(sampleInput(CalcMode::New));
    check(calc.result.has_value(), "provet i läget Ny räknas");
    if (!calc.result) return;
    const SpanResult& r = *calc.result;
    auto caseIndex = [](const std::string& name) {
        for (int i = 1; i <= kCaseCount; ++i)
            if (caseName(i) == name) return i;
        return 0;
    };
    auto consistent = [&](const Closest& c, const char* what) {
        const int a = caseIndex(c.caseA), b = caseIndex(c.caseB);
        if (c.caseNo == 1) {
            const bool windward = (a >= 7 && a <= 12) || (b >= 7 && b <= 12);
            const bool lee = (a >= 18 && a <= 23) || (b >= 18 && b <= 23);
            check(windward && lee, std::string(what) + " Case 1 har lastfall 107-112 och 206-211");
        } else {
            const bool windward = (a >= 1 && a <= 7) || (b >= 1 && b <= 7);
            const bool lee = (a >= 13 && a <= 18) || (b >= 13 && b <= 18);
            check(windward && lee, std::string(what) + " Case 2 har lastfall 101-107 och 201-206");
        }
    };
    consistent(r.phasePhase, "fas-fas");
    if (r.phaseTop) consistent(*r.phaseTop, "fas-topp");
    check(r.phasePhase.distanceM > 4.0 && r.phasePhase.distanceM < 8.0, "fas-fas i rimligt intervall");
}

// Kedjans vindlast i läget Ny (planen 7.6): W = TECKEN·M·q·D·Lk, och vinkeln tan φ = (H − W/2)/(V − Gk·g/2).
void testChainWind() {
    SpanInput in = simpleInput(CalcMode::New, Bundle::Simplex, 100);
    in.pole1.chainLengthM = {3, 4, 5};
    const double g = 9.81;
    const double pi = std::numbers::pi;

    // Handräknat: q = 250, M = 1, D = 0,32 och Lk = 4 ger W = 320 N.
    const Swing s = chainSwing(in, 0, Wire::Phase2, Stage::Ei, 7, Wind::Left);
    checkNear(s.chainWindN, 320, 1e-12, "W = 320 N");
    const double H = 100 * 300 + 320;
    const double V = 15 * 300 + 200 * g;
    checkNear(s.horizontalN, H, 1e-12, "H med W");
    checkNear(s.verticalN, V, 1e-12, "V");
    checkNear(s.angleGon, std::atan((H - 160) / (V - 200 * g / 2)) * 200 / pi, 1e-12, "vinkeln med W");

    // Tecknet följer vinden.
    const Swing r = chainSwing(in, 0, Wire::Phase2, Stage::Ei, 7, Wind::Right);
    checkNear(r.chainWindN, -320, 1e-12, "W i höger vind");
    checkNear(r.horizontalN, -H, 1e-12, "H i höger vind");
    check(r.angleGon < 0 && s.angleGon > 0, "utslaget byter tecken med vinden");

    // Lastfall utan vind (M = 0): ingen vindlast.
    check(chainSwing(in, 0, Wire::Phase2, Stage::Ei, 13, Wind::Left).chainWindN == 0, "W = 0 vid M = 0");
    check(chainSwing(in, 0, Wire::Phase2, Stage::Ei, 1, Wind::Left).chainWindN == 0, "W = 0 i 101-G");

    // Läget Excel räknar W = 0.
    SpanInput ex = in;
    ex.settings.mode = CalcMode::Excel;
    check(chainSwing(ex, 0, Wire::Phase2, Stage::Ei, 7, Wind::Left).chainWindN == 0, "W = 0 i läget Excel");

    // Kedjan per fas: olika längd ger olika W och utslag.
    const Swing f1 = chainSwing(in, 0, Wire::Phase1, Stage::Ei, 7, Wind::Left);
    const Swing f3 = chainSwing(in, 0, Wire::Phase3, Stage::Ei, 7, Wind::Left);
    checkNear(f1.chainWindN, 240, 1e-12, "W för 3 m");
    checkNear(f3.chainWindN, 400, 1e-12, "W för 5 m");
    check(std::fabs(f1.angleGon - f3.angleGon) > 1e-6, "olika kedjelängd ger olika utslag");
    // Lika längder ger samma svar som en kedja för alla.
    in.pole1.chainLengthM = {4, 4, 4};
    checkNear(chainSwing(in, 0, Wire::Phase1, Stage::Ei, 7, Wind::Left).angleGon,
              chainSwing(in, 0, Wire::Phase3, Stage::Ei, 7, Wind::Left).angleGon, 1e-12, "lika kedjor lika utslag");

    // Topplinan: topplinehållarens längd och vikt, och bredden 0,32 m.
    const Swing t = chainSwing(in, 0, Wire::Top1, Stage::Ei, 7, Wind::Left);
    checkNear(t.chainWindN, 250 * 0.32 * 0.25, 1e-12, "W för topplinehållaren");

    // Samma utslag som linan: bara vid brytvinkeln 0, och utan kedjans krafter.
    SpanInput same = in;
    same.pole1.sameSwingAsConductor = true;
    const double ice = same.phase.ei[6].iceNPerM, qwc = same.phase.ei[6].windNPerM;
    checkNear(chainSwing(same, 0, Wire::Phase1, Stage::Ei, 7, Wind::Left).angleGon,
              std::atan(qwc / (ice + same.phase.selfWeightNPerM)) * 200 / pi, 1e-12, "samma utslag som linan");
    same.pole1.breakAngleGon = 5;
    const Swing notSame = chainSwing(same, 0, Wire::Phase1, Stage::Ei, 7, Wind::Left);
    check(std::fabs(notSame.angleGon - std::atan(qwc / (ice + same.phase.selfWeightNPerM)) * 200 / pi) > 1e-6,
          "med brytvinkel används kedjans krafter");

    // Spänn: ingen kedja och inget utslag.
    SpanInput tension = in;
    tension.pole1.chain = Chain::Tension;
    const Swing ts = chainSwing(tension, 0, Wire::Phase1, Stage::Ei, 7, Wind::Left);
    check(ts.angleGon == 0 && ts.chainWindN == 0, "Spänn har inget kedjeutslag");
}

// Avstegen S3, S4, S6 och S15: Excels värde och Nys värde.
void testRuleDeviations() {
    const double pi = std::numbers::pi;

    // S3: π = 3,1416 i läget Excel och exakt i läget Ny (samma utslag som linan, ren atan).
    SpanInput ex = simpleInput(CalcMode::Excel, Bundle::Simplex, 100);
    SpanInput nw = simpleInput(CalcMode::New, Bundle::Simplex, 100);
    ex.pole1.sameSwingAsConductor = nw.pole1.sameSwingAsConductor = true;
    const double ge = chainSwing(ex, 0, Wire::Phase2, Stage::Ei, 7, Wind::Left).angleGon;
    const double gn = chainSwing(nw, 0, Wire::Phase2, Stage::Ei, 7, Wind::Left).angleGon;
    checkNear(ge * 3.1416, gn * pi, 1e-12, "S3: gon med π = 3,1416 mot exakt");
    check(ge != gn, "S3: Excel och Ny skiljer");

    // S4: stakningsmallen avrundas till jämnt heltal i läget Excel (400,4 blir 400, 401,5 blir 402).
    for (auto* in : {&ex, &nw}) {
        in->pole1.sameSwingAsConductor = false;
        in->phase.stakingMall = 400.4;
        for (auto& c : in->phase.ei) c.mall = 420;
        in->pole1.avM = {250, 250, 250};
    }
    checkNear(chainSwing(ex, 0, Wire::Phase2, Stage::Ei, 7, Wind::Left).avM, 300 - 400.0 / 420 * 50, 1e-12,
              "S4: Excel avrundar 400,4 till 400");
    checkNear(chainSwing(nw, 0, Wire::Phase2, Stage::Ei, 7, Wind::Left).avM, 300 - 400.4 / 420 * 50, 1e-12,
              "S4: Ny räknar 400,4");
    ex.phase.stakingMall = 401.5;
    checkNear(chainSwing(ex, 0, Wire::Phase2, Stage::Ei, 7, Wind::Left).avM, 300 - 402.0 / 420 * 50, 1e-12,
              "S4: 401,5 avrundas till jämnt, 402");
    ex.phase.stakingMall = 400.4;

    // S6: fasens utslag avrundas till två decimaler gon i läget Excel (kedjans fäste ligger då på ett avrundat φ).
    const double angle = chainSwing(ex, 0, Wire::Phase1, Stage::Ei, 7, Wind::Left).angleGon;
    const double rounded = std::round(angle * 100) / 100;
    const double phi = rounded * 3.1416 / 200;
    const auto pe = wirePoints(ex, Wire::Phase1, 0, Stage::Ei, 7, Wind::Left);
    checkNear(pe[0][2], 100 - 3 * std::cos(phi), 1e-12, "S6: Excel avrundar fasens utslag, Z");
    const double phiExact = angle * 3.1416 / 200;
    check(std::fabs(std::cos(phi) - std::cos(phiExact)) > 0 || angle == rounded, "S6: avrundningen ändrar φ");
    const auto pn = wirePoints(nw, Wire::Phase1, 0, Stage::Ei, 7, Wind::Left);
    const double phiN = chainSwing(nw, 0, Wire::Phase1, Stage::Ei, 7, Wind::Left).angleGon * pi / 200;
    checkNear(pn[0][2], 100 - 3 * std::cos(phiN), 1e-12, "S6: Ny har full precision, Z");

    // S15: topplinans Av. Excel använder Av Fas2 och Ny topplinans Av.
    ex.pole1.avM = {300, 300, 300};
    nw.pole1.avM = {300, 300, 300};
    ex.pole1.topAvM = nw.pole1.topAvM = 250;
    ex.phase.stakingMall = nw.phase.stakingMall = 400;
    ex.top1->stakingMall = nw.top1->stakingMall = 400;
    for (auto& c : ex.top1->ei) c.mall = 420;
    for (auto& c : nw.top1->ei) c.mall = 420;
    checkNear(chainSwing(ex, 0, Wire::Top1, Stage::Ei, 7, Wind::Left).avM, 300, 1e-12, "S15: Excel använder Av Fas2");
    checkNear(chainSwing(nw, 0, Wire::Top1, Stage::Ei, 7, Wind::Left).avM, 300 - 400.0 / 420 * 50, 1e-12,
              "S15: Ny använder topplinans Av");
}

// Triplexens och duplexens delledare, och spännstolpen (S8, S9).
void testBundles() {
    // S8: triplex med hängkedja, φ = 0 i 201-F. Ny: radien √((Lk − V)² + H²) ger exakt ±H sidledes och Lk − V lodrätt.
    SpanInput nw = simpleInput(CalcMode::New, Bundle::Triplex, 100);
    SpanInput ex = simpleInput(CalcMode::Excel, Bundle::Triplex, 100);
    const double H = 0.3, V = 0.5, L = 3;
    const auto n1 = wirePoints(nw, Wire::Phase1, 1, Stage::Ei, 13, Wind::Left);
    const auto n2 = wirePoints(nw, Wire::Phase1, 2, Stage::Ei, 13, Wind::Left);
    const auto n0 = wirePoints(nw, Wire::Phase1, 0, Stage::Ei, 13, Wind::Left);
    checkNear(n0[0][1], -6, 1e-9, "triplex delledare 0 E");
    checkNear(n0[0][2], 100 - L, 1e-9, "triplex delledare 0 Z");
    checkNear(n1[0][1], -6 - H, 1e-9, "S8: Ny delledare 1 sidled");
    checkNear(n2[0][1], -6 + H, 1e-9, "S8: Ny delledare 2 sidled");
    checkNear(n1[0][2], 100 - (L - V), 1e-9, "S8: Ny delledare 1 höjd");
    const auto e1 = wirePoints(ex, Wire::Phase1, 1, Stage::Ei, 13, Wind::Left);
    const double alpha = std::atan(H / (L - V));
    checkNear(e1[0][1], -6 - (L - V) * std::sin(alpha), 1e-4, "S8: Excel delledare 1 sidled (radien Lk − V)");
    checkNear(e1[0][2], 100 - (L - V) * std::cos(alpha), 1e-9, "S8: Excel delledare 1 höjd");
    check(std::fabs(e1[0][1] - n1[0][1]) > 1e-3, "S8: Excel och Ny skiljer");

    // S9: duplex vid lyft (V < 0). Ny vrider oket med φ, Excel använder Abs och spegelvänder det.
    for (auto* in : {&nw, &ex}) {
        in->settings.bundle = Bundle::Duplex;
        in->pole1.avM = {-300, -300, -300};
    }
    const auto d0n = wirePoints(nw, Wire::Phase1, 0, Stage::Ei, 13, Wind::Left);
    const auto d0e = wirePoints(ex, Wire::Phase1, 0, Stage::Ei, 13, Wind::Left);
    checkNear(d0n[0][2], 100 + L, 1e-9, "S9: lyft, kedjan pekar uppåt (Ny)");
    checkNear(d0n[0][1], -6 + H, 1e-6, "S9: Ny, delledare 0 hamnar åt höger vid lyft");
    checkNear(d0e[0][1], -6 - H, 1e-3, "S9: Excel, delledare 0 hamnar åt vänster");

    // S16: 0 < V < Gk·g/2. Ny vänder kedjan uppåt åt vindens håll, Excel ger fel tecken. Utslaget är detsamma
    // som momentjämvikten kring infästningen, med riktningen ur atan2 av kraftens två delar.
    for (Wind wind : {Wind::Left, Wind::Right}) {
        SpanInput lift = simpleInput(CalcMode::New, Bundle::Simplex, 100);
        lift.pole1.chainWeightKg = {400, 400, 400};
        const double g = lift.settings.gravity, gk = 400 * g;
        // Av som ger V = Gk·g/4: av = ah + (av_lf - ah) · mall / stakningsmall, med av_lf ur V.
        const CaseLoad load = lift.phase.ei[6];
        const double avLf = (gk / 4 - gk) / (load.iceNPerM + lift.phase.selfWeightNPerM);
        lift.pole1.avM.fill(300 + (avLf - 300) * load.mall / lift.phase.stakingMall);
        const Swing s = chainSwing(lift, 0, Wire::Phase2, Stage::Ei, 7, wind);
        checkNear(s.verticalN, gk / 4, 1e-6, "S16: V = Gk·g/4");
        const double want = std::atan2(s.horizontalN - s.chainWindN / 2, s.verticalN - gk / 2);
        checkNear(std::sin(s.angleGon * std::numbers::pi / 200), std::sin(want), 1e-9, "S16: Ny, sidled");
        checkNear(std::cos(s.angleGon * std::numbers::pi / 200), std::cos(want), 1e-9, "S16: Ny, höjdled");
        check((std::sin(want) > 0) == (wind == Wind::Left), "S16: kedjan går med vinden");
        lift.settings.mode = CalcMode::Excel;
        const Swing e = chainSwing(lift, 0, Wire::Phase2, Stage::Ei, 7, wind);
        check((e.angleGon < 0) == (wind == Wind::Left), "S16: Excel, fel tecken som arket");
    }

    // Spännstolpe: linan fäster i kedjeinfästningen oavsett Ah, Av och kedja. Duplexens delledare ±H.
    for (auto* in : {&nw, &ex}) {
        in->pole1.chain = Chain::Tension;
        in->settings.bundle = Bundle::Simplex;
    }
    SpanInput other = nw;
    other.pole1.ahM = 123;
    other.pole1.avM = {7, 8, 9};
    other.pole1.chainLengthM = {9, 9, 9};
    other.pole1.breakAngleGon = 33;
    const auto s1 = wirePoints(nw, Wire::Phase1, 0, Stage::Ei, 7, Wind::Left);
    const auto s2 = wirePoints(other, Wire::Phase1, 0, Stage::Ei, 7, Wind::Left);
    checkNear(s1[0][1], -6, 1e-9, "Spänn: fäste E");
    checkNear(s1[0][2], 100, 1e-9, "Spänn: fäste Z");
    check(s1[0] == s2[0], "Spänn: Ah, Av, kedja och brytvinkel används inte");
    nw.settings.bundle = Bundle::Duplex;
    const auto sd0 = wirePoints(nw, Wire::Phase1, 0, Stage::Ei, 7, Wind::Left);
    const auto sd1 = wirePoints(nw, Wire::Phase1, 1, Stage::Ei, 7, Wind::Left);
    checkNear(sd0[0][1], -6 - H, 1e-9, "Spänn duplex delledare 0");
    checkNear(sd1[0][1], -6 + H, 1e-9, "Spänn duplex delledare 1");
    nw.settings.bundle = Bundle::Triplex;
    const auto st2 = wirePoints(nw, Wire::Phase1, 2, Stage::Ei, 7, Wind::Left);
    checkNear(st2[0][2], 100 + V, 1e-9, "Spänn triplex övre lina ligger V högre");
}

// Bågen och punkterna (planen 12.3).
void testArcs() {
    SpanInput in = simpleInput(CalcMode::New, Bundle::Simplex, 0);
    in.pole1.chainLengthM = {3, 3, 3};
    // Vindstilla och rak linje: φ = 0, kedjeänden rakt under fästet och FAS1-FAS2 på |x|.
    const auto p = wirePoints(in, Wire::Phase1, 0, Stage::Ei, 13, Wind::Left);
    checkNear(p[0][0], 0, 1e-9, "start N");
    checkNear(p[0][1], -6, 1e-9, "start E");
    checkNear(p[0][2], 97, 1e-9, "start Z = z − Lk");
    checkNear(p[19][0], 300, 1e-9, "slut N");
    const Arc a1 = wireArc(in, Wire::Phase1, 0, Stage::Ei, 13, Wind::Left);
    const Arc a2 = wireArc(in, Wire::Phase2, 0, Stage::Ei, 13, Wind::Left);
    const auto d = arcDistance(a1, a2);
    check(d.has_value(), "avstånd mellan FAS1 och FAS2");
    if (d) checkNear(d->distanceM, 6, 1e-9, "FAS1-FAS2 i 201-F är |x|");

    // Δh = 0: lägsta punkten mitt i spannet med nedhänget (L/aₙ)²·b, här b = 6 + 0,1·13 = 7,3 m.
    checkNear(a1.start[2] + 0.5 * a1.chord[2] + 0.25 * a1.bow[2], -3 - 7.3, 1e-9, "nedhänget i mitten");
    // Δh ≠ 0: lägsta punkten flyttas enligt Vertex_X.
    SpanInput tilt = in;
    tilt.pole2.zFas2M = 110;
    const Arc at = wireArc(tilt, Wire::Phase1, 0, Stage::Ei, 13, Wind::Left);
    const double L = 300, an = 300, b = 7.3;
    const double mall = (2000 / an) * (2000 / an) * b;
    const double dh = -(10.0);   // z1 − z2
    const double vx = 5e5 * dh / (L * mall) + L / 2;
    auto z = [&](double u) { return at.start[2] + u * at.chord[2] + u * (1 - u) * at.bow[2]; };
    const double us = vx / L;
    check(z(us) <= z(us - 1e-3) && z(us) <= z(us + 1e-3), "lägsta punkten ligger i Vertex_X");
    // wireArc och wirePoints ger samma punkter för u = j / 19.
    const auto pts = wirePoints(tilt, Wire::Phase1, 0, Stage::Ei, 13, Wind::Left);
    for (int j = 0; j < 20; ++j) {
        const double u = j / 19.0;
        checkNear(pts[static_cast<std::size_t>(j)][2], tilt.pole1.zFas2M + z(u), 1e-12, "wirePoints = wireArc, Z");
        checkNear(pts[static_cast<std::size_t>(j)][0],
                  tilt.pole1.northM + at.start[0] + u * at.chord[0] + u * (1 - u) * at.bow[0], 1e-12, "N");
    }

    // Utsvängningen flyttar mitten vinkelrätt mot kordan (åt höger för vänster vind).
    SpanInput wind = simpleInput(CalcMode::New, Bundle::Simplex, 100);
    const Arc aw = wireArc(wind, Wire::Phase2, 0, Stage::Ei, 7, Wind::Left);
    const Arc ar = wireArc(wind, Wire::Phase2, 0, Stage::Ei, 7, Wind::Right);
    check(aw.bow[1] > 0 && ar.bow[1] < 0 && std::fabs(aw.bow[0]) < 1e-9, "vänster vind blåser åt öster (höger om norr)");
}

// Hjälp för det exakta avståndet.
using V3 = std::array<double, 3>;
V3 pointOf(const Arc& a, double u) {
    const double w = u * (1 - u);
    return {a.start[0] + u * a.chord[0] + w * a.bow[0], a.start[1] + u * a.chord[1] + w * a.bow[1],
            a.start[2] + u * a.chord[2] + w * a.bow[2]};
}
double distOf(const V3& a, const V3& b) {
    return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
}
double sampledMin(const Arc& a, const Arc& b) {
    double best = 1e18;
    for (int j = 0; j < 20; ++j)
        for (int m = 0; m < 20; ++m) best = std::min(best, distOf(pointOf(a, j / 19.0), pointOf(b, m / 19.0)));
    return best;
}

// Oberoende referens: tät sampling 1001 x 1001 följd av en nästlad gyllene snittsökning kring bästa rutan.
double referenceDistance(const Arc& a, const Arc& b) {
    constexpr int N = 1001;
    std::vector<double> ax(N), ay(N), az(N), bx(N), by(N), bz(N);
    for (int i = 0; i < N; ++i) {
        const V3 p = pointOf(a, i / 1000.0), q = pointOf(b, i / 1000.0);
        const auto u = static_cast<std::size_t>(i);
        ax[u] = p[0], ay[u] = p[1], az[u] = p[2];
        bx[u] = q[0], by[u] = q[1], bz[u] = q[2];
    }
    double best2 = 1e300;
    int bi = 0, bj = 0;
    for (int i = 0; i < N; ++i) {
        const double px = ax[static_cast<std::size_t>(i)], py = ay[static_cast<std::size_t>(i)],
                     pz = az[static_cast<std::size_t>(i)];
        for (int j = 0; j < N; ++j) {
            const auto v = static_cast<std::size_t>(j);
            const double dx = px - bx[v], dy = py - by[v], dz = pz - bz[v];
            const double d2 = dx * dx + dy * dy + dz * dz;
            if (d2 < best2) {
                best2 = d2;
                bi = i;
                bj = j;
            }
        }
    }
    const double best = std::sqrt(best2);
    const double gr = (std::sqrt(5.0) - 1) / 2;
    auto golden = [&](auto f, double lo, double hi) {
        double c = hi - gr * (hi - lo), d = lo + gr * (hi - lo);
        double fc = f(c), fd = f(d);
        for (int it = 0; it < 80; ++it) {
            if (fc < fd) {
                hi = d;
                d = c;
                fd = fc;
                c = hi - gr * (hi - lo);
                fc = f(c);
            } else {
                lo = c;
                c = d;
                fc = fd;
                d = lo + gr * (hi - lo);
                fd = f(d);
            }
        }
        return std::min(fc, fd);
    };
    const double u0 = std::max(0.0, bi / 1000.0 - 0.002), u1 = std::min(1.0, bi / 1000.0 + 0.002);
    const double v0 = std::max(0.0, bj / 1000.0 - 0.002), v1 = std::min(1.0, bj / 1000.0 + 0.002);
    auto inner = [&](double u) {
        const V3 pu = pointOf(a, u);
        return golden([&](double v) { return distOf(pu, pointOf(b, v)); }, v0, v1);
    };
    return std::min(best, golden(inner, u0, u1));
}

// Det exakta minsta avståndet (planen 7.7), testerna 1-6.
void testExactDistance() {
    // 1. Två parallella raka bågar på avståndet d.
    Arc pa;
    pa.chord = {100, 0, 0};
    Arc pb;
    pb.start = {0, 0, 5};
    pb.chord = {100, 0, 0};
    const auto d1 = arcDistance(pa, pb);
    check(d1.has_value(), "parallella bågar");
    if (d1) checkNear(d1->distanceM, 5, 1e-12, "1: parallella bågar");

    // 2. Snedställda raka sträckor med närmaste punkten mellan rutnätets punkter (u = 0,50123).
    Arc sa;
    sa.chord = {100, 0, 0};
    Arc sb;
    sb.start = {50.123, -10, 7};
    sb.chord = {0, 20, 0};
    const auto d2 = arcDistance(sa, sb);
    check(d2.has_value(), "snedställda sträckor");
    if (d2) {
        checkNear(d2->distanceM, 7, 1e-9, "2: snedställda sträckor");
        checkNear(d2->u, 0.50123, 1e-6, "2: u");
        checkNear(d2->v, 0.5, 1e-6, "2: v");
    }
    check(sampledMin(sa, sb) > 7 + 1e-4, "2: 20 punkter ger mer");

    // 3. En parabel med nedhänget 10 m över en vågrät rak linje 25 m under startpunkten: avståndet 15 m vid u = 0,5.
    Arc pc;
    pc.chord = {100, 0, 0};
    pc.bow = {0, 0, -40};
    Arc pd;
    pd.start = {0, 0, -25};
    pd.chord = {100, 0, 0};
    const auto d3 = arcDistance(pc, pd);
    check(d3.has_value(), "parabel mot rak linje");
    if (d3) {
        check(d3->distanceM >= 15 - 1e-12 && d3->distanceM <= 15 + 1e-6, "3: parabeln ger 15 m inom 1e-6");
        checkNear(d3->u, 0.5, 1e-3, "3: u = 0,5");
    }
    check(sampledMin(pc, pd) > 15 + 1e-3, "3: 20 punkter har ingen punkt vid u = 0,5");

    // 4. Minsta avståndet i en bågs ände.
    Arc ea;
    ea.chord = {100, 0, 0};
    Arc eb;
    eb.start = {-3, 4, 0};
    eb.chord = {0, 16, 0};
    const auto d4 = arcDistance(ea, eb);
    check(d4.has_value(), "ände mot ände");
    if (d4) {
        checkNear(d4->distanceM, 5, 1e-6, "4: avstånd i änden");
        check(d4->u < 1e-3 && d4->v < 1e-3, "4: u = 0 och v = 0");
    }

    // 5. 200 slumpade bågpar med fast frö mot den täta referensen, och aldrig större än 20 x 20 punkter.
    std::mt19937 rng(12345);
    std::uniform_real_distribution<double> uni(-1.0, 1.0);
    auto randVec = [&](double scale) { return V3{uni(rng) * scale, uni(rng) * scale, uni(rng) * scale}; };
    int tight = 0;
    for (int k = 0; k < 200; ++k) {
        Arc a;
        a.start = randVec(50);
        a.chord = randVec(150);
        a.bow = randVec(20);
        Arc b;
        const V3 anchor = pointOf(a, 0.5 + 0.5 * uni(rng));
        const V3 off = randVec(12);
        b.start = {anchor[0] + off[0], anchor[1] + off[1], anchor[2] + off[2]};
        b.chord = randVec(150);
        b.bow = randVec(20);
        const auto ad = arcDistance(a, b);
        check(ad.has_value(), "slumpat bågpar ger svar");
        if (!ad) continue;
        const double ref = referenceDistance(a, b);
        if (std::fabs(ad->distanceM - ref) > 2e-6) {
            ++tight;
            std::printf("FEL: slumpat par %d: arcDistance %.12g, referens %.12g\n", k, ad->distanceM, ref);
        }
        check(ad->distanceM <= sampledMin(a, b) + 1e-12, "5: aldrig större än 20 x 20 punkter");
    }
    check(tight == 0, "5: alla slumpade par inom 2e-6 från referensen");

    // 6. Toleransen 1e-3 och 1e-9 ger svar som skiljer högst 1e-3.
    Arc x;
    x.start = {0, 0, 0};
    x.chord = {120, 30, 4};
    x.bow = {3, -5, -18};
    Arc y;
    y.start = {10, 14, -6};
    y.chord = {110, -20, 3};
    y.bow = {-2, 6, -12};
    const auto t1 = arcDistance(x, y, 1e-3);
    const auto t2 = arcDistance(x, y, 1e-9);
    check(t1.has_value() && t2.has_value(), "toleranserna ger svar");
    if (t1 && t2) {
        check(std::fabs(t1->distanceM - t2->distanceM) <= 1e-3 + 1e-12, "6: toleranserna skiljer högst 1e-3");
        check(t1->distanceM >= t2->distanceM - 1e-12, "6: grov tolerans ger aldrig mindre");
    }

    // Sträcka mot sträcka: parallella överlappande och korsande sneda sträckor.
    const auto sp = segmentDistance({0, 0, 0}, {10, 0, 0}, {5, 3, 0}, {20, 3, 0});
    checkNear(sp.distanceM, 3, 1e-12, "parallella sträckor");
    const auto sk = segmentDistance({0, 0, 0}, {10, 0, 0}, {5, -5, 2}, {5, 5, 2});
    checkNear(sk.distanceM, 2, 1e-12, "korsande sträckor");
    checkNear(sk.u, 0.5, 1e-12, "korsande sträckor u");
    const auto se = segmentDistance({0, 0, 0}, {1, 0, 0}, {4, 4, 0}, {4, 0, 0});
    checkNear(se.distanceM, 3, 1e-12, "ände mot sträcka");

    // I ett helt spann är Ny-avståndet aldrig större än 20-punktsavståndet på samma bågar.
    const SpanInput in = sampleInput(CalcMode::New);
    for (int i : {7, 9, 12})
        for (int n : {18, 20, 23}) {
            const Arc fa = wireArc(in, Wire::Phase1, 1, Stage::Ei, i, Wind::Left);
            const Arc fb = wireArc(in, Wire::Phase2, 2, Stage::Ep, n, Wind::Left);
            const auto ad = arcDistance(fa, fb);
            if (!ad) {
                check(false, "arcDistance i spannet");
                continue;
            }
            const auto pa1 = wirePoints(in, Wire::Phase1, 1, Stage::Ei, i, Wind::Left);
            const auto pb1 = wirePoints(in, Wire::Phase2, 2, Stage::Ep, n, Wind::Left);
            double best = 1e18;
            for (int j = 0; j < 20; ++j)
                for (int m = 0; m < 20; ++m)
                    best = std::min(best, distOf(pa1[static_cast<std::size_t>(j)], pb1[static_cast<std::size_t>(m)]));
            check(ad->distanceM <= best + 1e-9, "Ny-avståndet är aldrig större än 20-punktsavståndet");
        }
}

// Syntetiska spann i läget Ny och Excel: raka linor utan vind (planen 12.3), kraven, topplinorna och lovart.
void testSyntheticSpans() {
    for (CalcMode mode : {CalcMode::New, CalcMode::Excel}) {
        const char* tag = mode == CalcMode::New ? "Ny" : "Excel";
        SpanInput in = simpleInput(mode, Bundle::Simplex, 0);
        const SpanCalculation calc = calculateSpan(in);
        check(calc.result.has_value(), std::string("vindstilla spann räknas, ") + tag);
        if (!calc.result) continue;
        const SpanResult& r = *calc.result;
        checkNear(r.phasePhase.distanceM, 6, 1e-6, std::string("fas-fas 6 m, ") + tag);
        check(r.phaseTop.has_value(), "fas-topp finns");
        if (r.phaseTop) {
            // Ändpunkterna ger sqrt(3² + 7,75²). Läget Excel mäter bara i punkterna och får det. Läget Ny
            // hittar en punkt på toppens båge nära stödet som ligger något närmare.
            const double ends = std::sqrt(9 + 7.75 * 7.75);
            if (mode == CalcMode::Excel) checkNear(r.phaseTop->distanceM, ends, 1e-6, "fas-topp, Excel");
            else check(r.phaseTop->distanceM <= ends + 1e-9 && r.phaseTop->distanceM > 8.2, "fas-topp, Ny");
        }
        checkNear(r.requiredPhasePhaseM, 0.007 * 145, 1e-12, "krav fas-fas");
        checkNear(r.requiredPhaseTopM, 0.006 * 145, 1e-12, "krav fas-topp");
        check(r.phasePhaseOk && r.ok, "OK");
        checkNear(r.spanLengthM, 300, 1e-12, "spannlängden");
        checkNear(r.heightDifferenceM, 0, 1e-12, "höjdskillnaden");
        check(r.rows.size() == 10, "tio rader");

        // Exakt lika med kravet är godkänt, och strax under är EJ OK.
        SpanInput edge = in;
        const double dmin = r.phasePhase.distanceM;
        double volt = dmin / 0.007;
        for (int it = 0; it < 8 && requiredPhasePhaseM(volt) > dmin; ++it) volt = std::nextafter(volt, 0.0);
        for (int it = 0; it < 8 && requiredPhasePhaseM(volt) < dmin; ++it) volt = std::nextafter(volt, 1e9);
        check(requiredPhasePhaseM(volt) == dmin, "spänningen ger kravet exakt lika med avståndet");
        edge.settings.voltageKv = volt;
        const auto er = calculateSpan(edge);
        check(er.result && er.result->phasePhaseOk, "exakt lika med kravet är godkänt");
        edge.settings.voltageKv = std::nextafter(volt, 1e9);
        const auto er2 = calculateSpan(edge);
        check(er2.result && !er2.result->phasePhaseOk && !er2.result->ok, "strax under kravet är EJ OK");

        // Utan topplina: ingen phaseTop och inga rader för toppen. Med bara TOPP1: inga TOPP2 och inget topp-topp.
        SpanInput none = in;
        none.top1.reset();
        none.top2.reset();
        const auto nr = calculateSpan(none);
        check(nr.result && !nr.result->phaseTop && nr.result->rows.size() == 3, "utan topplina");
        SpanInput one = in;
        one.top2.reset();
        const auto orr = calculateSpan(one);
        bool hasTop2 = false, hasTopTop = false;
        if (orr.result)
            for (const PairRow& row : orr.result->rows) {
                if (row.b == Wire::Top2) hasTop2 = true;
                if (row.a == Wire::Top1 && row.b == Wire::Top2) hasTopTop = true;
            }
        check(orr.result && orr.result->rows.size() == 6 && !hasTop2 && !hasTopTop, "bara TOPP1");
    }

    // Saknade indata ger Missing och Error, och inget resultat.
    SpanInput bad = simpleInput(CalcMode::New, Bundle::Duplex, 0);
    bad.settings.voltageKv = 0;
    bad.settings.bundleHorizontalM = 0;
    const auto br = calculateSpan(bad);
    check(!br.result && br.issues.size() == 2 && br.issues[0].kind == IssueKind::Missing, "Missing utan resultat");
    SpanInput same = simpleInput(CalcMode::New, Bundle::Simplex, 0);
    same.pole2.northM = same.pole1.northM;
    same.pole2.eastM = same.pole1.eastM;
    const auto sr = calculateSpan(same);
    check(!sr.result && !sr.issues.empty() && sr.issues.back().kind == IssueKind::Error, "samma koordinater är Error");

    // S10: i läget Ny har den mest vänstra linan 100 % vid vänster vind och den mest högra vid höger vind.
    SpanInput wind = simpleInput(CalcMode::New, Bundle::Simplex, 100);
    const auto wr = calculateSpan(wind);
    check(wr.result.has_value(), "spann med vind");
    if (wr.result) {
        for (const PairRow& row : wr.result->rows) {
            if (isTopWire(row.a) || isTopWire(row.b)) continue;
            // Första linan ligger till vänster om den andra (FAS1 < FAS2 < FAS3 i sidled).
            check(row.cells[0][0].case1.has_value() && !row.cells[0][1].case1.has_value(),
                  "S10: vänster vind, första linan har 100 %");
            check(!row.cells[1][0].case1.has_value() && row.cells[1][1].case1.has_value(),
                  "S10: höger vind, andra linan har 100 %");
        }
    }
}

// Avståndet från punkten p till linjen genom punkterna pts (sträcka för sträcka), i meter.
double distanceToPolyline(const std::vector<V3>& pts, const V3& p) {
    double best = 1e18;
    for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
        const V3& a = pts[i];
        const V3& b = pts[i + 1];
        const V3 ab = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        const V3 ap = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
        const double len2 = ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2];
        double t = len2 > 0 ? (ap[0] * ab[0] + ap[1] * ab[1] + ap[2] * ab[2]) / len2 : 0.0;
        t = std::clamp(t, 0.0, 1.0);
        const V3 q = {a[0] + t * ab[0], a[1] + t * ab[1], a[2] + t * ab[2]};
        best = std::min(best, distOf(q, p));
    }
    return best;
}

// Närmaste punkt i listan, i meter.
double distanceToNearest(const std::vector<V3>& pts, const V3& p) {
    double best = 1e18;
    for (const V3& q : pts) best = std::min(best, distOf(q, p));
    return best;
}

// Lastfallsnumret ligger i intervallet.
bool inRange(int value, int lo, int hi) { return value >= lo && value <= hi; }

// Closest ger lastfallens nummer och delledarna (9.1): numret hör ihop med namnet, paret har lastfallen som
// Case 1 (7-12 och 18-23) eller Case 2 (1-7 och 13-18) kräver, delledarna finns, och punkterna ligger på
// linornas bågar i sina lastfall (exakt på en punkt i läget Excel, inom 1 mm på 4001 punkter i läget Ny).
void checkClosest(const SpanInput& in, const Closest& c, const char* what) {
    const std::string tag = what;
    check(caseName(c.loadCaseA) == c.caseA, tag + ": caseName(loadCaseA) == caseA");
    check(caseName(c.loadCaseB) == c.caseB, tag + ": caseName(loadCaseB) == caseB");
    const int a = c.loadCaseA, b = c.loadCaseB;
    const bool pairOk = c.caseNo == 1 ? (inRange(a, 7, 12) && inRange(b, 18, 23)) || (inRange(b, 7, 12) && inRange(a, 18, 23))
                                      : (inRange(a, 1, 7) && inRange(b, 13, 18)) || (inRange(b, 1, 7) && inRange(a, 13, 18));
    check(pairOk, tag + ": lastfallen hör till Case " + std::to_string(c.caseNo));
    check(c.subA >= 0 && c.subA < subCount(in, c.a), tag + ": delledare a finns");
    check(c.subB >= 0 && c.subB < subCount(in, c.b), tag + ": delledare b finns");
    const bool excel = in.settings.mode == CalcMode::Excel;
    const int samples = excel ? 20 : 4001;
    const auto curveA = wireCurve(in, c.a, c.subA, c.stageA, c.loadCaseA, c.wind, samples);
    const auto curveB = wireCurve(in, c.b, c.subB, c.stageB, c.loadCaseB, c.wind, samples);
    if (excel) {
        check(distanceToNearest(curveA, c.pointA) < 1e-9, tag + ": pointA är en av linan a:s 20 punkter");
        check(distanceToNearest(curveB, c.pointB) < 1e-9, tag + ": pointB är en av linan b:s 20 punkter");
    } else {
        check(distanceToPolyline(curveA, c.pointA) < 1e-3, tag + ": pointA ligger på linan a:s båge");
        check(distanceToPolyline(curveB, c.pointB) < 1e-3, tag + ": pointB ligger på linan b:s båge");
    }
}

// Closest (9.1) i provet, och i syntetiska spann med duplex och triplex i båda lägena.
void testClosestFields() {
    for (CalcMode mode : {CalcMode::Excel, CalcMode::New}) {
        const char* tag = mode == CalcMode::Excel ? "prov Excel" : "prov Ny";
        const SpanInput in = sampleInput(mode);
        const SpanCalculation calc = calculateSpan(in);
        check(calc.result.has_value(), std::string(tag) + " räknas");
        if (!calc.result) continue;
        checkClosest(in, calc.result->phasePhase, (std::string(tag) + " fas-fas").c_str());
        if (calc.result->phaseTop) checkClosest(in, *calc.result->phaseTop, (std::string(tag) + " fas-topp").c_str());
    }
    for (CalcMode mode : {CalcMode::Excel, CalcMode::New})
        for (Bundle bundle : {Bundle::Duplex, Bundle::Triplex}) {
            const std::string tag = std::string(mode == CalcMode::Excel ? "syntetiskt Excel " : "syntetiskt Ny ") +
                                    (bundle == Bundle::Duplex ? "duplex" : "triplex");
            SpanInput in = simpleInput(mode, bundle, 100);
            in.pole2.eastM = 40;   // snett spann, så att linorna inte ligger lika
            in.pole2.bisectorGon = 100;
            const SpanCalculation calc = calculateSpan(in);
            check(calc.result.has_value(), tag + " räknas");
            if (!calc.result) continue;
            checkClosest(in, calc.result->phasePhase, (tag + " fas-fas").c_str());
            if (calc.result->phaseTop) checkClosest(in, *calc.result->phaseTop, (tag + " fas-topp").c_str());
        }
}

// subCount, wireExists och caseHasWind (9.2): topplinorna är simplex, faserna följer konfigurationen, en
// topplina utan tabell eller infästning finns inte, och 101-G, 102-E och 201-F är utan vind.
void testWireQueries() {
    SpanInput in = simpleInput(CalcMode::New, Bundle::Triplex, 100);
    check(subCount(in, Wire::Phase1) == 3 && subCount(in, Wire::Phase2) == 3 && subCount(in, Wire::Phase3) == 3,
          "triplex ger tre delledare per fas");
    check(subCount(in, Wire::Top1) == 1 && subCount(in, Wire::Top2) == 1, "topplinorna har en delledare");
    in.settings.bundle = Bundle::Duplex;
    check(subCount(in, Wire::Phase2) == 2, "duplex ger två");
    in.settings.bundle = Bundle::Simplex;
    check(subCount(in, Wire::Phase2) == 1, "simplex ger en");

    check(wireExists(in, Wire::Phase1) && wireExists(in, Wire::Phase2) && wireExists(in, Wire::Phase3), "faserna finns");
    check(wireExists(in, Wire::Top1) && wireExists(in, Wire::Top2), "båda topplinorna finns");
    SpanInput noTable = in;
    noTable.top2.reset();
    check(wireExists(noTable, Wire::Top1) && !wireExists(noTable, Wire::Top2), "TOPP2 utan tabell finns inte");
    SpanInput oneSide = in;
    oneSide.pole2.top1.reset();
    check(!wireExists(oneSide, Wire::Top1) && wireExists(oneSide, Wire::Top2), "TOPP1 utan infästning på stolpe 2 finns inte");
    check(!caseHasWind(noTable, Wire::Top2, Stage::Ei, 7), "en lina som saknas har ingen vind");

    for (Stage stage : {Stage::Ei, Stage::Ep})
        for (Wire wire : {Wire::Phase1, Wire::Phase2, Wire::Phase3, Wire::Top1, Wire::Top2})
            for (int caseNo = 1; caseNo <= kCaseCount; ++caseNo) {
                const bool calm = caseNo == 1 || caseNo == 2 || caseNo == 13;
                check(caseHasWind(in, wire, stage, caseNo) == !calm,
                      "caseHasWind " + caseName(caseNo) + (calm ? " är falskt" : " är sant"));
            }
    const SpanInput sample = sampleInput(CalcMode::Excel);
    check(!caseHasWind(sample, Wire::Phase1, Stage::Ep, 13) && caseHasWind(sample, Wire::Phase1, Stage::Ep, 14),
          "caseHasWind i provet: 201-F utan vind, 202-F8C2 med");
}

// wireCurve (9.2): arkets 20 punkter i läget Excel (som wirePoints), och bågen i läget Ny med samples
// punkter (som wireArc, och som wirePoints vid 20). Utan vind ger vänster och höger vind samma linbågar.
void testWireCurve() {
    const SpanInput excel = sampleInput(CalcMode::Excel);
    const auto pts = wirePoints(excel, Wire::Phase1, 1, Stage::Ep, 8, Wind::Right);
    const auto curve = wireCurve(excel, Wire::Phase1, 1, Stage::Ep, 8, Wind::Right);
    check(curve.size() == 20, "läget Excel ger 20 punkter");
    check(wireCurve(excel, Wire::Phase1, 1, Stage::Ep, 8, Wind::Right, 5).size() == 20, "läget Excel ignorerar samples");
    for (std::size_t j = 0; j < curve.size() && j < pts.size(); ++j)
        check(curve[j] == V3(pts[j]), "wireCurve är wirePoints i läget Excel");

    SpanInput nw = sampleInput(CalcMode::New);
    nw.pole2.zFas2M += 3;
    const auto c64 = wireCurve(nw, Wire::Top2, 0, Stage::Ei, 10, Wind::Left);
    check(c64.size() == 64, "läget Ny ger 64 punkter som förval");
    const Arc arc = wireArc(nw, Wire::Top2, 0, Stage::Ei, 10, Wind::Left);
    for (std::size_t j = 0; j < c64.size(); ++j) {
        const double u = static_cast<double>(j) / 63.0;
        const double w = u * (1 - u);
        for (std::size_t k = 0; k < 3; ++k) {
            const double origin = k == 0 ? nw.pole1.northM : (k == 1 ? nw.pole1.eastM : nw.pole1.zFas2M);
            checkNear(c64[j][k], origin + arc.start[k] + u * arc.chord[k] + w * arc.bow[k], 1e-12, "wireCurve är bågen i läget Ny");
        }
    }
    const auto c20 = wireCurve(nw, Wire::Top2, 0, Stage::Ei, 10, Wind::Left, 20);
    const auto p20 = wirePoints(nw, Wire::Top2, 0, Stage::Ei, 10, Wind::Left);
    check(c20.size() == 20, "samples 20 ger 20 punkter");
    for (std::size_t j = 0; j < c20.size(); ++j) check(distOf(c20[j], p20[j]) < 1e-12, "wireCurve(20) är wirePoints i läget Ny");
    check(wireCurve(nw, Wire::Top2, 0, Stage::Ei, 10, Wind::Left, 1).size() == 2, "samples klampas till 2");

    // Utan vind (101-G, 102-E, 201-F) är linbågarna lika vid båda vindriktningarna. Excels triplex kan byta
    // plats på delledare 2 och 3 (E8), så fasens bågar jämförs som mängd.
    for (CalcMode mode : {CalcMode::Excel, CalcMode::New})
        for (Stage stage : {Stage::Ei, Stage::Ep})
            for (int caseNo : {1, 2, 13})
                for (Wire wire : {Wire::Phase1, Wire::Phase2, Wire::Phase3, Wire::Top1}) {
                    const SpanInput in = sampleInput(mode);
                    const int subs = subCount(in, wire);
                    for (int s = 0; s < subs; ++s) {
                        const auto left = wireCurve(in, wire, s, stage, caseNo, Wind::Left);
                        bool found = false;
                        for (int t = 0; t < subs && !found; ++t) {
                            const auto right = wireCurve(in, wire, t, stage, caseNo, Wind::Right);
                            double worst = 0;
                            for (std::size_t j = 0; j < left.size(); ++j) worst = std::max(worst, distOf(left[j], right[j]));
                            found = worst < 1e-9;
                        }
                        check(found, "utan vind: samma linbåge vid båda vindarna, " + caseName(caseNo) + " " + wireName(wire));
                    }
                }
    // Med vind skiljer sig riktningarna åt.
    const SpanInput in = sampleInput(CalcMode::New);
    const auto l7 = wireCurve(in, Wire::Phase2, 0, Stage::Ei, 7, Wind::Left);
    const auto r7 = wireCurve(in, Wire::Phase2, 0, Stage::Ei, 7, Wind::Right);
    check(distOf(l7[32], r7[32]) > 1.0, "med vind skiljer sig linbågarna åt");
}

// chainPoints (9.2): längden är kedjans (topplinehållarens för topplinorna), vinkeln är chainSwing inom
// 0,01 gon, Spänn har änden i infästningen, och delledarnas fästen är wireCurves ändpunkter.
void testChainPoints() {
    const double pi = std::numbers::pi;
    for (CalcMode mode : {CalcMode::Excel, CalcMode::New}) {
        const SpanInput in = sampleInput(mode);
        for (int pole = 0; pole < 2; ++pole)
            for (Wire wire : {Wire::Phase1, Wire::Phase2, Wire::Phase3, Wire::Top1, Wire::Top2})
                for (Wind wind : {Wind::Left, Wind::Right})
                    for (int caseNo : {7, 18, 13}) {
                        const ChainPoints cp = chainPoints(in, pole, wire, Stage::Ep, caseNo, wind);
                        const PoleInput& P = pole == 0 ? in.pole1 : in.pole2;
                        const bool top = wire == Wire::Top1 || wire == Wire::Top2;
                        const double length = top ? P.topHolderLengthM : P.chainLengthM[static_cast<std::size_t>(wire)];
                        const std::string tag = std::string("kedja ") + (mode == CalcMode::Excel ? "Excel " : "Ny ") +
                                                wireName(wire) + " stolpe " + std::to_string(pole + 1);
                        checkNear(distOf(cp.attachment, cp.end), length, 1e-9, tag + ": längden");
                        const double horizontal = std::hypot(cp.end[0] - cp.attachment[0], cp.end[1] - cp.attachment[1]);
                        const double angleGon = std::atan2(horizontal, cp.attachment[2] - cp.end[2]) * 200.0 / pi;
                        const Swing s = chainSwing(in, pole, wire, Stage::Ep, caseNo, wind);
                        check(std::fabs(angleGon - std::fabs(s.angleGon)) < 0.01, tag + ": vinkeln är chainSwing");
                        check(cp.subCount == subCount(in, wire), tag + ": subCount");
                        for (int sub = 0; sub < cp.subCount; ++sub) {
                            const auto curve = wireCurve(in, wire, sub, Stage::Ep, caseNo, wind);
                            const V3& end = pole == 0 ? curve.front() : curve.back();
                            check(distOf(cp.subs[static_cast<std::size_t>(sub)], end) < 1e-9, tag + ": delledarens fäste är bågens ände");
                        }
                    }
    }
    // Spänn: ingen kedja, så änden är infästningen, och delledarna ligger vid infästningen.
    SpanInput tension = simpleInput(CalcMode::New, Bundle::Duplex, 100);
    tension.pole1.chain = Chain::Tension;
    const ChainPoints tp = chainPoints(tension, 0, Wire::Phase1, Stage::Ei, 7, Wind::Left);
    check(tp.end == tp.attachment, "Spänn har änden i infästningen");
    check(tp.subCount == 2 && distOf(tp.subs[0], tp.attachment) > 0.2 && distOf(tp.subs[0], tp.subs[1]) > 0.5,
          "Spänn: delledarna sitter på sidorna om infästningen");
    // Hängkedja i ett lastfall med vind svänger bort från lodlinjen.
    const SpanInput hang = simpleInput(CalcMode::New, Bundle::Simplex, 100);
    const ChainPoints hp = chainPoints(hang, 0, Wire::Phase2, Stage::Ei, 7, Wind::Left);
    check(hp.end[1] > hp.attachment[1] + 0.1 && hp.end[2] < hp.attachment[2], "kedjan svänger åt öster i vänster vind");
}

// spanFraction (9.2): spann 300 m norrut med pointA 120 m bort ger 0,4, och provet ger strecken i PDF:en.
void testSpanFraction() {
    const SpanInput in = simpleInput(CalcMode::New, Bundle::Simplex, 0);
    Closest c;
    c.pointA = {120, 7, 80};
    checkNear(spanFraction(in, c), std::hypot(120.0, 7.0) / 300.0, 1e-12, "vågrätt avstånd delat med spannlängden");
    c.pointA = {120, 0, 80};
    checkNear(spanFraction(in, c), 0.4, 1e-12, "120 m av 300 m ger 0,4");
    c.pointA = {-30, 0, 80};
    check(spanFraction(in, c) > 0.099 && spanFraction(in, c) < 0.101, "inte begränsat till 0-1");
    c.pointA = {450, 0, 80};
    checkNear(spanFraction(in, c), 1.5, 1e-12, "bortom stolpe 2 ger över 1");

    const SpanInput sample = sampleInput(CalcMode::Excel);
    const SpanCalculation calc = calculateSpan(sample);
    check(calc.result && calc.result->phaseTop.has_value(), "provet har fas-topp");
    if (!calc.result || !calc.result->phaseTop) return;
    const double top = spanFraction(sample, *calc.result->phaseTop);
    const double phase = spanFraction(sample, calc.result->phasePhase);
    check(top >= 0.46 && top <= 0.56, "fas-topp i provet ligger vid 0,46-0,56: " + std::to_string(top));
    check(phase >= 0.95 && phase <= 1.05, "fas-fas i provet ligger vid 0,95-1,05: " + std::to_string(phase));
}

} // namespace

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "facit") {
        if (kalkyl::testfacit::kClashFacitCount == 0) {
            std::printf("Facit F1-F6 saknas, testet hoppas över.\n");
            return 77;
        }
        return 77;
    }
    if (mode == "sample") return runSample();

    // Kör ett test och skriver hur lång tid det tog.
    auto run = [](const char* name, void (*fn)()) {
        const auto t0 = std::chrono::steady_clock::now();
        fn();
        const std::chrono::duration<double> dt = std::chrono::steady_clock::now() - t0;
        std::printf("%-22s %.2f s\n", name, dt.count());
    };
    run("testRequired", testRequired);
    run("testBearing", testBearing);
    run("testSwingSheet", testSwingSheet);
    run("testSwingSheet7", testSwingSheet7);
    run("testChainWind", testChainWind);
    run("testRuleDeviations", testRuleDeviations);
    run("testBundles", testBundles);
    run("testArcs", testArcs);
    run("testExactDistance", testExactDistance);
    run("testSyntheticSpans", testSyntheticSpans);
    run("testSampleNew", testSampleNew);
    run("testClosestFields", testClosestFields);
    run("testWireQueries", testWireQueries);
    run("testWireCurve", testWireCurve);
    run("testChainPoints", testChainPoints);
    run("testSpanFraction", testSpanFraction);
    if (gFailures == 0) std::printf("clashcalc: alla tester gick igenom\n");
    return gFailures == 0 ? 0 : 1;
}
