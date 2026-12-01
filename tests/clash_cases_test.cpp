// Tester för sammanslagningens lastfall (libs/lineCalc/clash_cases.*) och motorn (staged_calc.*):
// tabellen över lastfallen, facit ur ref/Sammanslagning.xlsm i läget Excel, lasterna, vindtrycket,
// läget Ny mot Linberäkningen, stakningstemperaturen och att motorn ger samma svar som calculateLine.
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <optional>
#include <string>

#include "clash_cases_facit.h"
#include "lineCalc/clash_cases.h"
#include "lineCalc/line_calc.h"
#include "lineCalc/load_cases.h"
#include "lineCalc/staged_calc.h"

using namespace kalkyl::linecalc;
namespace cf = clash_facit;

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
#define CHECK(cond) report(static_cast<bool>(cond), #cond, __FILE__, __LINE__)

// Två tal är lika inom den relativa toleransen tol (mot b, men minst 1e-300 för nollor).
bool relNear(double a, double b, double tol)
{
    if (a == b)
        return true;
    return std::fabs(a - b) <= tol * std::fabs(b);
}

// Två tal är lika inom den absoluta toleransen tol.
bool near(double a, double b, double tol)
{
    return std::fabs(a - b) <= tol;
}

// Linan i facit som lindata.
kalkyl::conductor::Conductor conductorOf(const cf::FacitConductor& f, const std::string& name)
{
    kalkyl::conductor::Conductor c;
    c.name = name;
    c.areaMm2 = f.areaMm2;
    c.diameterMm = f.diameterMm;
    c.eInitialMpa = f.eInitialMpa;
    c.ePermanentMpa = f.ePermanentMpa;
    c.eInitialLimitMpa = f.eInitialLimitMpa;
    c.eivConstant = f.eivConstant;
    c.alphaE6PerC = f.alphaE6PerC;
    c.creepTempC = f.creepTempC;
    c.weightNPerM = f.weightNPerM;
    c.breakingLoadKn = f.breakingLoadKn;
    return c;
}

// Indata som bladets J2-J19 och O3-O17 för Dotterel (lina 1) eller CURLEW (lina 2), med förvalen.
ClashLineInput sheetInput(bool dotterel, CalcMode mode)
{
    ClashLineInput in;
    in.mode = mode;
    in.conductor = dotterel ? conductorOf(cf::kDotterel, "Dotterel") : conductorOf(cf::kCurlew, "CURLEW");
    in.normalSpanM = dotterel ? cf::kDotterelSpanM : cf::kCurlewSpanM;
    in.tensionMpa = dotterel ? cf::kDotterelTensionMpa : cf::kCurlewTensionMpa;
    return in;
}

// Jämför ett stadiums 23 rader med facit, kolumn för kolumn, och räknar avvikelserna.
int compareStage(const std::array<LoadCaseResult, kClashCaseCount>& got, const cf::FacitRow* want,
                 const char* label, double tol)
{
    int bad = 0;
    for (int i = 0; i < kClashCaseCount; ++i) {
        const LoadCaseResult& g = got[static_cast<std::size_t>(i)];
        const cf::FacitRow& w = want[i];
        const bool ok = relNear(g.iceNPerM, w.ice, tol) && near(g.windNPerM, w.wind, tol * 10) &&
                        relNear(g.sagM, w.sag, tol) && relNear(g.stressMpa, w.stress, tol) &&
                        relNear(g.forceN, w.force, tol) && relNear(g.mall, w.mall, tol) &&
                        g.utilizationPercent && relNear(*g.utilizationPercent, w.util, tol);
        if (!ok) {
            ++bad;
            std::cerr << label << " lastfall " << i + 1 << " stämmer inte med facit: spänning " << g.stressMpa
                      << " mot " << w.stress << ", b " << g.sagM << " mot " << w.sag << std::endl;
        }
    }
    return bad;
}

// Tabellen: 23 lastfall med namn och faktorer ur kolumn L och M.
void testCaseTable()
{
    const auto& t = clashCases();
    CHECK(t.size() == 23);
    CHECK(t[0].name == "101-G" && t[0].windFactor == 0);
    CHECK(t[6].name == "107-B" && t[6].iceFactor == 1 && t[6].windFactor == 1);
    CHECK(t[7].name == "108-B8A2" && t[7].iceFactor == 0.8 && t[7].windFactor == 1);
    CHECK(t[11].name == "112-A" && t[11].iceFactor == 0 && t[11].windFactor == 1);
    CHECK(t[12].name == "201-F" && t[12].iceFactor == 0 && t[12].windFactor == 0);
    CHECK(t[17].name == "206-C" && t[17].iceFactor == 0 && t[17].windFactor == 0.7);
    CHECK(t[18].name == "207-C8D2" && t[18].iceFactor == 0.2 && t[18].windFactor == 0.7);
    CHECK(t[22].name == "211-D" && t[22].iceFactor == 1 && t[22].windFactor == 0.7);
    CHECK(t[2].windFactor == 0.2 && t[5].windFactor == 0.8);
    CHECK(t[13].windFactor == 0.14 && t[16].windFactor == 0.56);
}

// F1-tabellen: alla 46 rader × 7 kolumner och J7/V7 i läget Excel, för båda linorna.
void testSheetFacit()
{
    constexpr double kTol = 1e-12;
    const ClashLineCalculation d = calculateClashLine(sheetInput(true, CalcMode::Excel));
    CHECK(d.result.has_value());
    if (d.result) {
        CHECK(compareStage(d.result->ei, cf::kDotterelEi, "Dotterel Ei", kTol) == 0);
        CHECK(compareStage(d.result->ep, cf::kDotterelEp, "Dotterel Ep", kTol) == 0);
        CHECK(relNear(d.result->stakingMall, cf::kDotterelStakingMall, kTol));
    }
    const ClashLineCalculation c = calculateClashLine(sheetInput(false, CalcMode::Excel));
    CHECK(c.result.has_value());
    if (c.result) {
        CHECK(compareStage(c.result->ei, cf::kCurlewEi, "CURLEW Ei", kTol) == 0);
        CHECK(compareStage(c.result->ep, cf::kCurlewEp, "CURLEW Ep", kTol) == 0);
        CHECK(relNear(c.result->stakingMall, cf::kCurlewStakingMall, kTol));
    }
}

// Lasterna i läget Excel: 101-G, 108-B8A2 och lastfallens ID och stadium.
void testLoads()
{
    const ClashLineCalculation d = calculateClashLine(sheetInput(true, CalcMode::Excel));
    CHECK(d.result.has_value());
    if (!d.result)
        return;
    const ClashLineResult& r = *d.result;
    CHECK(relNear(r.ei[0].iceNPerM, 20.147407460770967, 1e-12));
    CHECK(r.ei[0].windNPerM == 0);
    CHECK(relNear(r.ei[7].iceNPerM, 11.929129243815169, 1e-12));
    CHECK(near(r.ei[7].windNPerM, 10.925, 1e-12));
    CHECK(r.ei[0].id == 1 && r.ei[22].id == 23 && r.ep[4].id == 5);
    CHECK(r.ei[3].stage == LineStage::Ei && r.ep[3].stage == LineStage::Ep);
    CHECK(r.ei[5].tempC == 0 && r.ep[5].tempC == 0);
}

// Vindtrycket: 500 · 0,5 = 250 med förvalen, och (500 + 6·(32 − 25)) · 0,5 = 271 vid linhöjden 32 m.
void testWindPressure()
{
    ClashLineInput in = sheetInput(true, CalcMode::Excel);
    const ClashLineCalculation a = calculateClashLine(in);
    CHECK(a.result && near(a.result->windPressureNPerM2, 250, 1e-12));
    in.lineHeightM = 32;
    const ClashLineCalculation b = calculateClashLine(in);
    CHECK(b.result && near(b.result->windPressureNPerM2, 271, 1e-12));
    // Linhöjden under referenshöjden räknas som referenshöjden
    in.lineHeightM = 10;
    const ClashLineCalculation c = calculateClashLine(in);
    CHECK(c.result && near(c.result->windPressureNPerM2, 250, 1e-12));
}

// Läget Ny mot Linberäkningen i läget Ny (T1: Dotterel med min -50 och max 50 °C): samma σ i 107-B
// i Ep och samma stakningsmall. Mot T1 i läget Excel (planen 3.4: σ 238,06864262048742 och mallen
// 353,71610854541211, som räknar med π = 3,1416) skiljer Ny bara genom exakt π, högst 2·10⁻⁶.
void testNewMatchesLineCalc()
{
    const ClashLineCalculation d = calculateClashLine(sheetInput(true, CalcMode::New));
    CHECK(d.result.has_value());
    if (!d.result)
        return;

    LineInput line = newLineInput(CalcMode::New);
    line.conductor = conductorOf(cf::kDotterel, "Dotterel");
    resetToStandard(line);
    line.normalSpanM = cf::kDotterelSpanM;
    line.tensionMpa = cf::kDotterelTensionMpa;
    line.minTempC = -50;
    applyInputChange(line, InputChange::MinTemp);
    line.maxTempC = 50;
    applyInputChange(line, InputChange::MaxTemp);
    const LineCalculation lc = calculateLine(line);
    CHECK(lc.result.has_value());
    if (!lc.result)
        return;
    CHECK(relNear(d.result->ep[6].stressMpa, lc.result->cases[7].stressMpa, 1e-12));
    CHECK(relNear(d.result->ep[0].stressMpa, lc.result->cases[8].stressMpa, 1e-12));
    CHECK(relNear(d.result->stakingMall, lc.result->stakingMall, 1e-12));

    CHECK(relNear(d.result->ep[6].stressMpa, 238.06864262048742, 2e-6));
    CHECK(relNear(d.result->stakingMall, 353.71610854541211, 2e-6));
    CHECK(d.result->ep[6].stressMpa != 238.06864262048742);
}

// CURLEW har ingen Eiv, så Excel och Ny skiljer bara genom π (relativt högst 4·10⁻⁶).
void testCurlewModesDifferByPi()
{
    const ClashLineCalculation e = calculateClashLine(sheetInput(false, CalcMode::Excel));
    const ClashLineCalculation n = calculateClashLine(sheetInput(false, CalcMode::New));
    CHECK(e.result && n.result);
    if (!e.result || !n.result)
        return;
    bool same = true;
    for (std::size_t i = 0; i < kClashCaseCount; ++i) {
        same = same && relNear(e.result->ei[i].stressMpa, n.result->ei[i].stressMpa, 4e-6);
        same = same && relNear(e.result->ep[i].stressMpa, n.result->ep[i].stressMpa, 4e-6);
        same = same && relNear(e.result->ei[i].iceNPerM, n.result->ei[i].iceNPerM, 4e-6);
    }
    CHECK(same);
    CHECK(relNear(e.result->stakingMall, n.result->stakingMall, 4e-6));
}

// Stakningstemperaturen: 50,5 avrundas till 50 och 51,5 till 52 (jämnt) i läget Excel, och räknas
// oavrundad i läget Ny.
void testStakingTemperature()
{
    const auto mall = [](double t, CalcMode mode) {
        ClashLineInput in = sheetInput(false, mode);
        in.stakingTempC = t;
        const ClashLineCalculation c = calculateClashLine(in);
        return c.result ? c.result->stakingMall : -1.0;
    };
    CHECK(mall(50.5, CalcMode::Excel) == mall(50, CalcMode::Excel));
    CHECK(mall(51.5, CalcMode::Excel) == mall(52, CalcMode::Excel));
    CHECK(mall(51.5, CalcMode::Excel) != mall(51, CalcMode::Excel));
    CHECK(mall(50.5, CalcMode::New) != mall(50, CalcMode::New));
    CHECK(mall(50.5, CalcMode::New) > mall(50, CalcMode::New));
    CHECK(mall(50.5, CalcMode::New) < mall(51, CalcMode::New));
}

// Fel och saknade uppgifter ger upplysningar och inget resultat.
void testIssues()
{
    ClashLineInput in = sheetInput(true, CalcMode::New);
    in.conductor.reset();
    ClashLineCalculation c = calculateClashLine(in);
    CHECK(!c.result);
    CHECK(!c.issues.empty() && c.issues[0].kind == LineIssueKind::Missing &&
          c.issues[0].field == LineField::Conductor);

    in = sheetInput(true, CalcMode::New);
    in.normalSpanM.reset();
    in.tensionMpa.reset();
    c = calculateClashLine(in);
    CHECK(!c.result && c.issues.size() == 2);

    in = sheetInput(true, CalcMode::New);
    in.transpositionCase = 24;
    c = calculateClashLine(in);
    CHECK(!c.result && !c.issues.empty() && c.issues[0].field == LineField::TranspositionCase);

    in = sheetInput(true, CalcMode::New);
    in.conductor->breakingLoadKn.reset();
    c = calculateClashLine(in);
    CHECK(c.result.has_value());
    CHECK(c.result && !c.result->ei[0].utilizationPercent);
    CHECK(std::any_of(c.issues.begin(), c.issues.end(),
                      [](const LineIssue& i) { return i.kind == LineIssueKind::Warning; }));
}

// calculateStaged ger samma svar som calculateLine när den får Linberäkningens laster (T1).
void testStagedMatchesCalculateLine()
{
    for (const CalcMode mode : {CalcMode::Excel, CalcMode::New}) {
        LineInput line = newLineInput(mode);
        line.conductor = conductorOf(cf::kDotterel, "Dotterel");
        resetToStandard(line);
        line.normalSpanM = cf::kDotterelSpanM;
        line.tensionMpa = cf::kDotterelTensionMpa;
        const LineCalculation lc = calculateLine(line);
        CHECK(lc.result.has_value());
        if (!lc.result)
            continue;

        StagedInput s;
        s.mode = mode;
        s.conductor = *line.conductor;
        s.normalSpanM = *line.normalSpanM;
        s.tensionMpa = *line.tensionMpa;
        s.refTempC = line.refTempC;
        s.pi = line.constants.pi;
        s.maxUtilizationPercent = line.constants.maxUtilizationPercent;
        s.transpositionIndex = static_cast<std::size_t>(line.constants.transpositionCase - 1);
        for (int id = 1; id <= kLoadCaseCount; ++id) {
            const LoadCaseResult& r = lc.result->cases[static_cast<std::size_t>(id - 1)];
            const StageLoad load{r.tempC, r.iceNPerM, r.windNPerM};
            (id <= kEiCaseCount ? s.ei : s.ep).push_back(load);
        }
        const StagedCalculation sc = calculateStaged(s);
        CHECK(sc.result.has_value());
        if (!sc.result)
            continue;
        CHECK(sc.result->ei.size() == 7 && sc.result->ep.size() == 8);
        bool same = true;
        for (int id = 1; id <= kLoadCaseCount; ++id) {
            const LoadCaseResult& want = lc.result->cases[static_cast<std::size_t>(id - 1)];
            const LoadCaseResult& got = id <= kEiCaseCount ? sc.result->ei[static_cast<std::size_t>(id - 1)]
                                                           : sc.result->ep[static_cast<std::size_t>(id - 8)];
            same = same && got.stressMpa == want.stressMpa && got.sagM == want.sagM &&
                   got.mall == want.mall && got.forceN == want.forceN && got.modulusMpa == want.modulusMpa &&
                   got.inclinedMall == want.inclinedMall && got.swingAngleDeg == want.swingAngleDeg;
            same = same && got.stage == (id <= kEiCaseCount ? LineStage::Ei : LineStage::Ep);
        }
        CHECK(same);
        CHECK(sc.result->k1 == lc.result->k1);
        CHECK(sc.result->epReferenceStressMpa == lc.result->epReferenceStressMpa);
        CHECK(sc.result->epReferenceTempC == lc.result->epReferenceTempC);
        CHECK(sc.result->transpositionModulusMpa == lc.result->transpositionModulusMpa);
        CHECK(sc.result->transpositionEivIndex + 1 == lc.result->transpositionEivCase);
        CHECK(sc.result->ei[0].id == 1 && sc.result->ep[0].id == 1);
    }
}

// Motorn kastar inte och ger Error för ogiltig indata.
void testStagedRejectsBadInput()
{
    StagedInput s;
    s.conductor = conductorOf(cf::kDotterel, "Dotterel");
    s.normalSpanM = 300;
    s.tensionMpa = 90;
    StagedCalculation c = calculateStaged(s);   // tomma lastlistor
    CHECK(!c.result && !c.issues.empty() && c.issues[0].kind == LineIssueKind::Error);
    s.ei.assign(3, StageLoad{});
    s.ep.assign(2, StageLoad{});
    s.transpositionIndex = 3;
    c = calculateStaged(s);
    CHECK(!c.result);
    s.transpositionIndex = 1;
    c = calculateStaged(s);
    CHECK(c.result.has_value());
    CHECK(c.result && c.result->ei.size() == 3 && c.result->ep.size() == 2);
}

} // namespace

int main()
{
    testCaseTable();
    testSheetFacit();
    testLoads();
    testWindPressure();
    testNewMatchesLineCalc();
    testCurlewModesDifferByPi();
    testStakingTemperature();
    testIssues();
    testStagedMatchesCalculateLine();
    testStagedRejectsBadInput();
    if (g_failures > 0) {
        std::cerr << g_failures << " testfall misslyckades." << std::endl;
        return 1;
    }
    std::cout << "Alla tester gick igenom." << std::endl;
    return 0;
}
