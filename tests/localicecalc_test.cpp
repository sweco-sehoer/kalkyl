// Tester för Lokal islast (libs/localIceCalc): arkets 13 sparade rader i läget Excel, läget Ny mot
// prototypen, ett testfall per avvikelse I1 och I3-I13 (I2 i S5), valideringen, källorna med ByggPM,
// kedjan och detaljerna. Utan fönster och utan projektfiler.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

#include "localIceCalc/local_ice_calc.h"
#include "localIceCalc/local_ice_detail.h"
#include "lineCalc/line_calc.h"
#include "lineCalc/load_cases.h"
#include "localicecalc_facit.h"

using namespace kalkyl::localicecalc;
namespace fx = kalkyl::localicecalc::facit;
using kalkyl::linecalc::CalcMode;

namespace {

// Antalet kontroller och antalet som inte stämde. Programmet svarar 1 om något inte stämde.
int g_checks = 0;
int g_failures = 0;

// En villkorskontroll. what säger vad som provas och skrivs bara när villkoret inte håller.
void check(bool ok, const std::string& what)
{
    ++g_checks;
    if (!ok) {
        ++g_failures;
        std::cerr << "  FEL: " << what << std::endl;
    }
}

// Talet med 17 siffror för utskriften av fel.
std::string num(double v)
{
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.17g", v);
    return buf;
}

// Två tal inom absolut tolerans. Skriver båda talen och skillnaden vid fel.
void near(const std::string& what, double actual, double expected, double tol)
{
    ++g_checks;
    if (!(std::fabs(actual - expected) <= tol)) {
        ++g_failures;
        std::cerr << "  FEL: " << what << ": Kalkyl = " << num(actual) << ", facit = " << num(expected)
                  << ", skillnad = " << num(actual - expected) << " (tolerans " << num(tol) << ")" << std::endl;
    }
}

// Två tal med relativ tolerans mot max(1, |facit|).
void rel(const std::string& what, double actual, double expected, double tol)
{
    near(what, actual, expected, tol * std::max(1.0, std::fabs(expected)));
}

// Två texter lika.
void eq(const std::string& what, const std::string& actual, const std::string& expected)
{
    ++g_checks;
    if (actual != expected) {
        ++g_failures;
        std::cerr << "  FEL: " << what << ": Kalkyl = \"" << actual << "\", väntat = \"" << expected << "\"" << std::endl;
    }
}

// ---- Provunderlaget: 241 mm² FeAl ATLE med standardmallen (planen 12.1) ----

// Indata som i planen 12.1: standardmallen, aₙ 265, σ₀ 90, T₀ 0, min -50, max 50, linhöjd 25, O4 500 och O5 800.
kalkyl::linecalc::LineInput atleInput(CalcMode mode)
{
    using namespace kalkyl::linecalc;
    LineInput in = newLineInput(mode);
    kalkyl::conductor::Conductor c;
    c.name = "241 mm² FeAl ATLE";
    c.areaMm2 = 241;
    c.diameterMm = 20.1;
    c.eInitialMpa = 91000;
    c.ePermanentMpa = 105000;
    c.eInitialLimitMpa = 170;
    c.eivConstant = 75;
    c.alphaE6PerC = 15;
    c.creepStrainPermille = 0.2;
    c.creepTempC = 13;
    c.weightNPerM = 11;
    c.breakingLoadKn = 123;
    in.conductor = c;
    resetToStandard(in);
    in.normalSpanM = 265;
    in.tensionMpa = 90;
    in.refTempC = 0;
    in.minTempC = -50;
    in.maxTempC = 50;
    applyInputChange(in, InputChange::MinTemp);
    applyInputChange(in, InputChange::MaxTemp);
    in.normalWindNPerM2 = 500;
    applyInputChange(in, InputChange::NormalWind);
    in.highWindNPerM2 = 800;
    applyInputChange(in, InputChange::HighWind);
    in.lineHeightM = 25;
    in.constants.transpositionCase = 5;
    return in;
}

// Linberäkningen räknad i läget mode och talen som arket läser ur den.
struct Sample {
    kalkyl::linecalc::LineInput input;
    kalkyl::linecalc::LineResult result;
    LineBasis basis;
};

Sample makeSample(CalcMode mode)
{
    Sample s;
    s.input = atleInput(mode);
    const auto calc = kalkyl::linecalc::calculateLine(s.input);
    if (!calc.result) {
        std::cerr << "linecalc gav inget resultat för provlinan" << std::endl;
        std::exit(2);
    }
    s.result = *calc.result;
    s.basis = basisOf(s.input, s.result);
    return s;
}

// Arkets G3-G9 som text. Ett tomt fält ger ett tomt värde.
InputText mk(const std::string& chain, const std::string& mass, const std::string& minSpan,
             const std::string& maxSpan, const std::string& step, const std::string& ice,
             const std::string& count)
{
    InputText t;
    t.chainLengthM = chain;
    t.chainMassKg = mass;
    t.minSpanM = minSpan;
    t.maxSpanM = maxSpan;
    t.stepM = step;
    t.iceNPerM = ice;
    t.spanCount = count;
    return t;
}

// Arkets indata 3,6 / 50 / 165 / 225 / 5 / 20 / 11.
InputText sheetInput() { return mk("3.6", "50", "165", "225", "5", "20", "11"); }

// Ett enda isspann L med kedjan lk (längd, vikt 50), islasten 20 och N spann.
InputText oneSpan(double spanM, const std::string& chain = "3.6", const std::string& count = "11")
{
    const std::string l = num(spanM);
    return mk(chain, "50", l, l, "5", "20", count);
}

// Sant när beräkningen har en upplysning av slaget kind på raden row med exakt texten.
bool hasIssue(const Calculation& calc, IssueKind kind, int row, const std::string& message)
{
    return std::any_of(calc.issues.begin(), calc.issues.end(), [&](const Issue& i) {
        return i.kind == kind && i.row == row && i.message == message;
    });
}

// Sant när någon upplysning av slaget kind har exakt texten (på valfri rad).
bool hasText(const std::vector<Issue>& issues, IssueKind kind, const std::string& message)
{
    return std::any_of(issues.begin(), issues.end(),
                       [&](const Issue& i) { return i.kind == kind && i.message == message; });
}

// Antalet upplysningar av slaget kind.
int countKind(const Calculation& calc, IssueKind kind)
{
    return static_cast<int>(std::count_if(calc.issues.begin(), calc.issues.end(),
                                          [&](const Issue& i) { return i.kind == kind; }));
}

// Alla upplysningar som text, för utskrift när ett resultat saknas.
std::string describe(const Calculation& calc)
{
    std::string out;
    for (const Issue& i : calc.issues)
        out += "[" + std::to_string(static_cast<int>(i.kind)) + "/" + std::to_string(i.row) + "] " + i.message + " ";
    return out;
}

// Räknar och kräver ett resultat. Utan resultat registreras ett fel med upplysningarna.
Calculation run(const LineBasis& basis, const InputText& text, CalcMode mode, const std::string& what)
{
    Calculation calc = calculateLocalIce(basis, text, mode);
    check(calc.result.has_value(), what + ": inget resultat " + describe(calc));
    return calc;
}

// Första raden i ett resultat, eller en tom rad när resultatet saknas.
const Row& first(const Calculation& calc)
{
    static const Row empty;
    return calc.result && !calc.result->rows.empty() ? calc.result->rows.front() : empty;
}

// Linberäkningens läge Excel är underlaget för alla facit i 12.1-12.3 (paket 1 och planen 12.2).
const Sample& excelSample()
{
    static const Sample s = makeSample(CalcMode::Excel);
    return s;
}

// ---- Facit A: arkets 13 rader (planen 12.1) ----

// Linberäkningens värden, och arkets 13 rader i läget Excel med visade texter exakt och de oavrundade
// talen relativt 1e-12. Ingen rad har någon upplysning.
void testFacitSheet()
{
    const Sample& s = excelSample();
    rel("H0 (lastfall 11)", s.basis.case11ForceN, fx::kH0, 1e-12);
    eq("lastfall 11, namn", s.basis.case11Name, "Vindstilla");
    near("lastfall 11, temperatur", s.basis.case11TempC, 0, 0);
    near("lastfall 11, islast", s.basis.case11IceNPerM, 0, 0);
    rel("sigma_p0", s.basis.epRefStressMpa, fx::kSigmaP0, 1e-12);
    near("T_tr", s.basis.epRefTempC, 0, 0);
    rel("Y29", s.result.cases[6].forceN, fx::kY29, 1e-12);
    rel("W29", s.result.cases[6].sagM, fx::kW29, 1e-12);
    rel("Z29", s.result.cases[6].mall, fx::kZ29, 1e-12);
    rel("E4", s.result.transpositionModulusMpa, fx::kTransModulus, 1e-12);
    rel("YMax", detail::stateTensionN(s.basis, 0, 31, CalcMode::Excel), fx::kYMax, 1e-12);

    const Calculation calc = run(s.basis, sheetInput(), CalcMode::Excel, "facit A");
    check(calc.issues.empty(), "facit A: inga upplysningar " + describe(calc));
    if (!calc.result)
        return;
    rel("result.h0N", calc.result->h0N, fx::kH0, 1e-12);
    rel("result.upperN (YMax)", calc.result->upperN, fx::kYMax, 1e-12);
    check(calc.result->rows.size() == std::size(fx::kSheetRows), "facit A: 13 rader");
    for (std::size_t i = 0; i < calc.result->rows.size() && i < std::size(fx::kSheetRows); ++i) {
        const Row& r = calc.result->rows[i];
        const fx::SheetRow& f = fx::kSheetRows[i];
        const std::string L = "L " + num(f.spanM) + ": ";
        check(r.computed, L + "räknad");
        near(L + "spannlängd", r.spanM, f.spanM, 0);
        eq(L + "F visat", forceText(r, CalcMode::Excel), f.forceText);
        eq(L + "b visat", sagText(r, CalcMode::Excel), f.sagText);
        eq(L + "mall visat", mallText(r, CalcMode::Excel), f.mallText);
        rel(L + "deltay0", r.forceN, f.deltay0, 1e-12);
        rel(L + "ymedel", r.tensionN, f.ymedel, 1e-12);
        rel(L + "b oavrundad", r.sagM, f.sagRaw, 1e-12);
        rel(L + "mall oavrundad", r.mall, f.mallRaw, 1e-12);
        near(L + "forceLeftN = forceN", r.forceLeftN, r.forceN, 0);
        near(L + "forceRightN = forceN", r.forceRightN, r.forceN, 0);
        check(std::fabs(r.excelEndGapM) < kExcelTolerance, L + "slutglapp under 0,0005");
    }
}

// ---- Läget Ny mot prototypen (planen 12.2) ----

// Läget Ny med samma underlag: F inom 0,01 N, b inom 1e-5 m och mall inom 1e-3, H och H med fasta
// ändar inom 1e-3 och de visade texterna vid L 165 och L 225.
void testNewMode()
{
    const Sample& s = excelSample();
    const Calculation calc = run(s.basis, sheetInput(), CalcMode::New, "läget Ny");
    if (!calc.result)
        return;
    check(calc.issues.empty(), "läget Ny: inga upplysningar " + describe(calc));
    near("Ny result.h0N", calc.result->h0N, fx::kH0, 0);
    check(calc.result->rows.size() == std::size(fx::kNewRows), "Ny: 13 rader");
    for (std::size_t i = 0; i < calc.result->rows.size() && i < std::size(fx::kNewRows); ++i) {
        const Row& r = calc.result->rows[i];
        const fx::NewRow& f = fx::kNewRows[i];
        const std::string L = "Ny L " + num(f.spanM) + ": ";
        check(r.computed, L + "räknad");
        near(L + "F", r.forceN, f.forceN, 0.01);
        near(L + "b", r.sagM, f.sagM, 1e-5);
        near(L + "mall", r.mall, f.mall, 1e-3);
        near(L + "forceN = max(vänster, höger)", r.forceN, std::max(r.forceLeftN, r.forceRightN), 0);
        near(L + "udda N: sidorna lika", r.forceLeftN, r.forceRightN, 1e-6);
    }
    for (const fx::NewTension& t : fx::kNewTensions) {
        const Calculation c = run(s.basis, oneSpan(t.spanM), CalcMode::New, "Ny H");
        near("Ny H vid L " + num(t.spanM), first(c).tensionN, t.tensionN, 1e-3);
        const double ea = s.basis.ePermanentMpa * s.basis.areaMm2;
        near("H_fix vid L " + num(t.spanM),
             detail::fixedEndTensionN(t.spanM, s.basis.weightNPerM, s.basis.weightNPerM + 20, s.basis.case11ForceN, ea),
             t.fixedEndN, 1e-3);
    }
    const Calculation a = run(s.basis, oneSpan(165), CalcMode::New, "Ny text 165");
    eq("Ny L 165 F", forceText(first(a), CalcMode::New), "214");
    eq("Ny L 165 b", sagText(first(a), CalcMode::New), "5,17");
    eq("Ny L 165 mall", mallText(first(a), CalcMode::New), "760");
    const Calculation b = run(s.basis, oneSpan(225), CalcMode::New, "Ny text 225");
    eq("Ny L 225 F", forceText(first(b), CalcMode::New), "540");
    eq("Ny L 225 b", sagText(first(b), CalcMode::New), "8,87");
    eq("Ny L 225 mall", mallText(first(b), CalcMode::New), "701");
}

// ---- I1: ingen delad variabel ----

// Beräkningen är en ren funktion av underlaget: en körning med en annan lina emellan ger samma svar
// som förut, och ändras underlaget ändras svaret direkt.
void testI1()
{
    const Sample& s = excelSample();
    const Calculation before = run(s.basis, oneSpan(200), CalcMode::Excel, "I1 före");
    LineBasis other = s.basis;
    other.weightNPerM = 15;
    other.case11ForceN = 15000;
    const Calculation different = run(other, oneSpan(200), CalcMode::Excel, "I1 annan lina");
    const Calculation after = run(s.basis, oneSpan(200), CalcMode::Excel, "I1 efter");
    check(first(different).forceN != first(before).forceN, "I1: en annan lina ger ett annat svar");
    near("I1: samma svar efter en annan körning (F)", first(after).forceN, first(before).forceN, 0);
    near("I1: samma svar efter en annan körning (H)", first(after).tensionN, first(before).tensionN, 0);
    const Calculation newBefore = run(s.basis, oneSpan(200), CalcMode::New, "I1 Ny före");
    run(other, oneSpan(200), CalcMode::New, "I1 Ny annan");
    const Calculation newAfter = run(s.basis, oneSpan(200), CalcMode::New, "I1 Ny efter");
    near("I1 Ny: samma svar", first(newAfter).forceN, first(newBefore).forceN, 0);
}

// ---- I3: övre gränsen för linkraften (S2) ----

// Isspann längre än normalspannet med N 3: Excel fastnar på YMax med en anmärkning, Ny ger rätt svar.
// Med N 11 räknar lägena nästan lika och Excel varnar inte.
void testI3()
{
    const Sample& s = excelSample();
    for (const fx::LongSpanRow& r : fx::kLongSpans) {
        const std::string L = "L " + num(r.spanM) + " N 3: ";
        const Calculation e = run(s.basis, oneSpan(r.spanM, "3.6", "3"), CalcMode::Excel, "I3 Excel");
        eq(L + "Excel F", forceText(first(e), CalcMode::Excel), std::to_string(r.excelForce));
        const Calculation n = run(s.basis, oneSpan(r.spanM, "3.6", "3"), CalcMode::New, "I3 Ny");
        near(L + "Ny F", first(n).forceN, r.newForce, 0.01);
        check(countKind(n, IssueKind::Warning) == 0, L + "Ny utan Warning");
        if (r.spanM >= 500) {
            check(hasIssue(e, IssueKind::Warning, 0, "Felaktigt värde: arket når inte 0,0005 m."),
                  L + "Excel har Warning på raden");
            check(e.result && e.result->rows.size() == 1 && std::fabs(first(e).tensionN - fx::kYMax) < 1.0,
                  L + "Excel: H fastnar på YMax (inom 1 N), H = " + num(first(e).tensionN));
        }
    }
    const Calculation n500 = run(s.basis, oneSpan(500, "3.6", "3"), CalcMode::New, "I3 Ny 500");
    near("Ny L 500 N 3: H", first(n500).tensionN, 40779.77, 0.01);

    const int excelN11[] = {1153, 2216, 3442, 4739};
    const double spans[] = {300, 400, 500, 600};
    for (int i = 0; i < 4; ++i) {
        const Calculation e = run(s.basis, oneSpan(spans[i]), CalcMode::Excel, "I3 N 11 Excel");
        const Calculation n = run(s.basis, oneSpan(spans[i]), CalcMode::New, "I3 N 11 Ny");
        const std::string L = "L " + num(spans[i]) + " N 11: ";
        eq(L + "Excel F", forceText(first(e), CalcMode::Excel), std::to_string(excelN11[i]));
        check(countKind(e, IssueKind::Warning) == 0, L + "Excel utan Warning");
        near(L + "Ny inom 2 N från Excel", first(n).forceN, excelN11[i], 2.0);
    }
}

// ---- I4: slingan som fastnar (S4) ----

// Fyra par (L, kedja) där arket räknar utan slut ger Error på raden i Excel med de andra raderna
// räknade, och Ny räknar alla. Paret (300; 0,05) fastnar inte.
void testI4()
{
    const Sample& s = excelSample();
    const std::array<std::pair<double, const char*>, 4> stuck = {{{600, "0.2"}, {600, "1.0"}, {500, "0.3"}, {400, "0.1"}}};
    for (const auto& [spanM, chain] : stuck) {
        const std::string L = "(" + num(spanM) + "; " + chain + "): ";
        const Calculation e = run(s.basis, oneSpan(spanM, chain), CalcMode::Excel, "I4 Excel");
        check(e.result && !first(e).computed, L + "Excel: raden har Error och inga tal");
        check(hasIssue(e, IssueKind::Error, 0, "Arket fastnar här och räknar utan slut."), L + "Excel: texten på raden");
        const Calculation n = run(s.basis, oneSpan(spanM, chain), CalcMode::New, "I4 Ny");
        check(n.result && first(n).computed, L + "Ny räknar raden");
        check(countKind(n, IssueKind::Error) == 0, L + "Ny utan Error");
    }
    const Calculation ok = run(s.basis, oneSpan(300, "0.05"), CalcMode::Excel, "I4 (300; 0,05)");
    check(ok.result && first(ok).computed && countKind(ok, IssueKind::Error) == 0, "(300; 0,05) ger ingen Error i Excel");

    // Två rader med chain 0,1: den som fastnar ger Error och den andra räknas.
    const Calculation two = run(s.basis, mk("0.1", "50", "300", "400", "100", "20", "11"), CalcMode::Excel, "I4 två rader");
    check(two.result && two.result->rows.size() == 2, "I4: två rader");
    if (two.result && two.result->rows.size() == 2) {
        check(two.result->rows[0].computed, "I4: första raden räknas");
        check(!two.result->rows[1].computed, "I4: andra raden har Error");
        check(hasIssue(two, IssueKind::Error, 1, "Arket fastnar här och räknar utan slut."), "I4: texten på rad 1");
    }
}

// ---- I5: ungefärlig jämvikt (S3) ----

// Kort kedja vid L 225 och N 11: Excel visar arkets tal och varnar när slingan inte når 0,0005 m,
// och Ny är exakt. Excel-anmärkningen är Warning med texten i planen 7.7.
void testI5()
{
    const Sample& s = excelSample();
    for (const fx::ShortChainRow& r : fx::kShortChains) {
        const std::string L = "l_k " + num(r.chainM) + ": ";
        const std::string chain = num(r.chainM);
        const Calculation e = run(s.basis, oneSpan(225, chain), CalcMode::Excel, "I5 Excel");
        eq(L + "Excel F", forceText(first(e), CalcMode::Excel), std::to_string(r.excelForce));
        check(hasIssue(e, IssueKind::Warning, 0, "Felaktigt värde: arket når inte 0,0005 m.") == r.excelWarns,
              L + "Excel Warning = " + (r.excelWarns ? "ja" : "nej"));
        const Calculation n = run(s.basis, oneSpan(225, chain), CalcMode::New, "I5 Ny");
        near(L + "Ny F", first(n).forceN, r.newForce, 0.01);
        check(countKind(n, IssueKind::Warning) == 0, L + "Ny utan Warning");
    }
    const Calculation n400 = run(s.basis, oneSpan(400, "3.6", "3"), CalcMode::New, "I5 N 3 L 400");
    near("I5: Ny N 3 L 400", first(n400).forceN, 803.457, 0.01);
    const Calculation e400 = run(s.basis, oneSpan(400, "3.6", "3"), CalcMode::Excel, "I5 Excel N 3 L 400");
    eq("I5: Excel N 3 L 400", forceText(first(e400), CalcMode::Excel), "802");
}

// ---- I6: avhuggna tal ----

// Excel huggar av med Int, Ny avrundar: F 213 mot 214 och mall 759 mot 760 vid L 165, och b 8,86 mot
// 8,87 vid L 225. Ny sparar oavrundade tal.
void testI6()
{
    const Sample& s = excelSample();
    const Calculation e = run(s.basis, oneSpan(165), CalcMode::Excel, "I6 Excel 165");
    const Calculation n = run(s.basis, oneSpan(165), CalcMode::New, "I6 Ny 165");
    eq("I6: Excel F", forceText(first(e), CalcMode::Excel), "213");
    eq("I6: Ny F", forceText(first(n), CalcMode::New), "214");
    eq("I6: Excel mall", mallText(first(e), CalcMode::Excel), "759");
    eq("I6: Ny mall", mallText(first(n), CalcMode::New), "760");
    const Calculation e2 = run(s.basis, oneSpan(225), CalcMode::Excel, "I6 Excel 225");
    const Calculation n2 = run(s.basis, oneSpan(225), CalcMode::New, "I6 Ny 225");
    eq("I6: Excel b", sagText(first(e2), CalcMode::Excel), "8,86");
    eq("I6: Ny b", sagText(first(n2), CalcMode::New), "8,87");
    check(first(n).forceN != std::round(first(n).forceN), "I6: Ny sparar F oavrundat");
    // Avrundningen bort från noll i läget Ny och golv i läget Excel.
    Row r;
    r.computed = true;
    r.forceN = 213.5;
    r.sagM = 5.175;
    r.mall = 759.5;
    eq("I6: Ny F halvt bort från noll", forceText(r, CalcMode::New), "214");
    eq("I6: Excel F golv", forceText(r, CalcMode::Excel), "213");
    eq("I6: Ny mall halvt", mallText(r, CalcMode::New), "760");
    eq("I6: Excel b golv", sagText(r, CalcMode::Excel), "5,17");
    eq("I6: Ny b avrundad", sagText(r, CalcMode::New), "5,18");
}

// ---- I7: heltalen (S6) ----

// vbaInteger avrundar halvvägs till jämnt och ger tomt svar utanför Integer. Excel räknar isspann och
// intervall som heltal med Warning och Error, och Ny behåller decimalerna.
void testI7()
{
    check(detail::vbaInteger(166.5) == 166, "vbaInteger(166,5) = 166");
    check(detail::vbaInteger(167.5) == 168, "vbaInteger(167,5) = 168");
    check(detail::vbaInteger(2.5) == 2, "vbaInteger(2,5) = 2");
    check(detail::vbaInteger(-2.5) == -2, "vbaInteger(-2,5) = -2");
    check(detail::vbaInteger(32767.4) == 32767, "vbaInteger(32767,4) = 32767");
    check(!detail::vbaInteger(32767.5).has_value(), "vbaInteger(32767,5) ger tomt svar");
    check(!detail::vbaInteger(-32768.6).has_value(), "vbaInteger(-32768,6) ger tomt svar");

    const Sample& s = excelSample();
    const Calculation a = run(s.basis, mk("3.6", "50", "165.4", "175.6", "5", "20", "11"), CalcMode::Excel, "I7 Excel decimaler");
    check(a.result && a.result->rows.size() == 3, "I7: Excel ger 3 rader");
    if (a.result && a.result->rows.size() == 3) {
        near("I7: rad 0", a.result->rows[0].spanM, 165, 0);
        near("I7: rad 1", a.result->rows[1].spanM, 170, 0);
        near("I7: rad 2", a.result->rows[2].spanM, 175, 0);
    }
    check(hasIssue(a, IssueKind::Warning, -1, "Arket avrundar ”Minsta isspann (m)” till 165."), "I7: Warning för min");
    check(hasIssue(a, IssueKind::Warning, -1, "Arket avrundar ”Största isspann (m)” till 176."), "I7: Warning för max");

    const Calculation step = calculateLocalIce(s.basis, mk("3.6", "50", "165", "225", "0.4", "20", "11"), CalcMode::Excel);
    check(!step.result && hasText(step.issues, IssueKind::Error, "Intervallet blir 0 när arket avrundar det till heltal."),
          "I7: steg 0,4 ger Error i Excel " + describe(step));
    const Calculation big = calculateLocalIce(s.basis, mk("3.6", "50", "165", "40000", "5", "20", "11"), CalcMode::Excel);
    check(!big.result && hasText(big.issues, IssueKind::Error,
                                 "Arket räknar isspann och intervall som heltal upp till 32767. ”Största isspann (m)” är för stort."),
          "I7: max 40000 ger Error i Excel " + describe(big));
    const Calculation same = run(s.basis, mk("3.6", "50", "187.3", "187.3", "5", "20", "11"), CalcMode::Excel, "I7 187,3 Excel");
    check(same.result && same.result->rows.size() == 1, "I7: min = max ger en rad i Excel");
    near("I7: Excel avrundar 187,3 till 187", first(same).spanM, 187, 0);
    check(hasIssue(same, IssueKind::Warning, -1, "Arket avrundar ”Minsta isspann (m)” till 187."), "I7: Warning för 187,3");

    const Calculation n = run(s.basis, mk("3.6", "50", "167.5", "172.5", "2.5", "20", "11"), CalcMode::New, "I7 Ny");
    check(n.result && n.result->rows.size() == 3, "I7: Ny ger 3 rader med decimaler");
    if (n.result && n.result->rows.size() == 3) {
        near("I7 Ny: rad 0", n.result->rows[0].spanM, 167.5, 0);
        near("I7 Ny: rad 1", n.result->rows[1].spanM, 170, 0);
        near("I7 Ny: rad 2", n.result->rows[2].spanM, 172.5, 0);
    }
    const Calculation exact = run(s.basis, oneSpan(187.3), CalcMode::New, "I7 Ny 187,3");
    check(exact.result && exact.result->rows.size() == 1, "I7 Ny: 187,3 ger en rad");
    near("I7 Ny: spannlängden räknas exakt", first(exact).spanM, 187.3, 1e-12);
    eq("I7 Ny: spanText", spanText(187.3), "187,3");
    eq("I7: spanText heltal", spanText(165), "165");
}

// ---- I8 och I9: antal spann (S1) ----

// Jämnt N tappar ett isfritt spann i Excel, och Ny räknar sidorna var för sig. N 1 ger F exakt 0 i Ny.
void testI8I9()
{
    const Sample& s = excelSample();
    for (const fx::SpanCountRow& r : fx::kSpanCounts) {
        const std::string N = "N " + std::to_string(r.spanCount) + ": ";
        const std::string count = std::to_string(r.spanCount);
        const Calculation e = run(s.basis, oneSpan(200, "3.6", count), CalcMode::Excel, "I8 Excel");
        const Calculation n = run(s.basis, oneSpan(200, "3.6", count), CalcMode::New, "I8 Ny");
        eq(N + "Excel F", forceText(first(e), CalcMode::Excel), std::to_string(r.excelForce));
        near(N + "Ny F", first(n).forceN, r.newForce, 0.01);
    }
    const Calculation n4 = run(s.basis, oneSpan(200, "3.6", "4"), CalcMode::New, "I8 N 4");
    near("I8: N 4 forceLeftN", first(n4).forceLeftN, 188.751, 0.01);
    near("I8: N 4 forceRightN", first(n4).forceRightN, 362.798, 0.01);

    // I9: N 1.
    const Calculation e1 = run(s.basis, oneSpan(200, "3.6", "1"), CalcMode::Excel, "I9 Excel");
    const Calculation n1 = run(s.basis, oneSpan(200, "3.6", "1"), CalcMode::New, "I9 Ny");
    eq("I9: Excel b", sagText(first(e1), CalcMode::Excel), "4,29");
    eq("I9: Ny b", sagText(first(n1), CalcMode::New), "4,30");
    near("I9: Ny b oavrundad", first(n1).sagM, 4.2996, 1e-4);
    near("I9: Ny F exakt 0", first(n1).forceN, 0, 0);
    const double ea = s.basis.ePermanentMpa * s.basis.areaMm2;
    const double hFix = detail::fixedEndTensionN(200, s.basis.weightNPerM, s.basis.weightNPerM + 20, s.basis.case11ForceN, ea);
    near("I9: Ny H = H_fix", first(n1).tensionN, hFix, 1e-6 * hFix);
}

// ---- I10: valideringen (S7) ----

// Tomma fält ger Missing i ordningen G3-G9, och varje regel i planen 7.7 ger sin text. 1000 rader går,
// 1001 inte. Islast 0 ger F = 0. acceptField och fieldLabel.
void testI10()
{
    const Sample& s = excelSample();
    const Calculation empty = calculateLocalIce(s.basis, InputText{}, CalcMode::New);
    check(!empty.result, "I10: tomma fält ger inget resultat");
    const std::array<Field, 7> order = kInputFields;
    check(empty.issues.size() == 7, "I10: sju Missing " + describe(empty));
    for (std::size_t i = 0; i < empty.issues.size() && i < 7; ++i) {
        check(empty.issues[i].kind == IssueKind::Missing && empty.issues[i].field == order[i],
              "I10: Missing " + std::to_string(i) + " gäller fältet i ordningen");
        eq("I10: Missing-text " + std::to_string(i), empty.issues[i].message,
           "Fyll i ”" + std::string(fieldLabel(order[i])) + "”.");
    }
    struct Case {
        InputText text;
        std::string message;
        Field field;
    };
    const std::vector<Case> errors = {
        {mk("0", "50", "165", "225", "5", "20", "11"), "Isolatorkedjans längd måste vara större än 0.", Field::ChainLength},
        {mk("3.6", "50", "0", "225", "5", "20", "11"), "Minsta isspann måste vara större än 0.", Field::MinSpan},
        {mk("3.6", "50", "225", "165", "5", "20", "11"), "Största isspann får inte vara mindre än minsta isspann.", Field::MaxSpan},
        {mk("3.6", "50", "165", "225", "0", "20", "11"), "Intervallet måste vara större än 0.", Field::Step},
        {mk("3.6", "50", "165", "225", "5", "20", "0"), "Antal spann mellan spännstolpar måste vara ett heltal, minst 1.", Field::SpanCount},
        {mk("3.6", "50", "165", "225", "5", "20", "2.5"), "Antal spann mellan spännstolpar måste vara ett heltal, minst 1.", Field::SpanCount},
    };
    for (const Case& c : errors) {
        for (CalcMode mode : {CalcMode::Excel, CalcMode::New}) {
            const Calculation calc = calculateLocalIce(s.basis, c.text, mode);
            check(!calc.result && hasText(calc.issues, IssueKind::Error, c.message),
                  "I10: " + c.message + " " + describe(calc));
            check(std::any_of(calc.issues.begin(), calc.issues.end(),
                              [&](const Issue& i) { return i.message == c.message && i.field == c.field; }),
                  "I10: rätt fält för " + c.message);
        }
    }

    const Calculation thousand = calculateLocalIce(s.basis, mk("3.6", "50", "1", "1000", "1", "20", "11"), CalcMode::New);
    check(thousand.result && thousand.result->rows.size() == 1000, "I10: 1000 rader går " + describe(thousand));
    const Calculation tooMany = calculateLocalIce(s.basis, mk("3.6", "50", "1", "1001", "1", "20", "11"), CalcMode::New);
    check(!tooMany.result && hasText(tooMany.issues, IssueKind::Error,
                                     "Det blir 1001 spannlängder. Högst 1000 går att räkna, öka intervallet."),
          "I10: 1001 rader ger Error " + describe(tooMany));
    check(std::any_of(tooMany.issues.begin(), tooMany.issues.end(), [](const Issue& i) { return i.field == Field::Step; }),
          "I10: radantalet gäller Intervall");
    const Calculation tooManyExcel = calculateLocalIce(s.basis, mk("3.6", "50", "1", "1001", "1", "20", "11"), CalcMode::Excel);
    check(!tooManyExcel.result, "I10: 1001 rader ger inget resultat i Excel");

    for (CalcMode mode : {CalcMode::Excel, CalcMode::New}) {
        const Calculation zero = run(s.basis, mk("3.6", "50", "200", "200", "5", "0", "11"), mode, "I10 islast 0");
        near("I10: islast 0 ger F = 0", first(zero).forceN, 0, 1e-9);
    }

    eq("acceptField 3,6", acceptField(Field::ChainLength, "3,6").value_or("tomt svar"), "3.6");
    check(!acceptField(Field::ChainLength, "-1").has_value(), "acceptField(-1) passar inte");
    eq("acceptField 11,0 i SpanCount", acceptField(Field::SpanCount, "11,0").value_or("tomt svar"), "11");
    check(!acceptField(Field::SpanCount, "11,5").has_value(), "acceptField(11,5) i SpanCount passar inte");
    check(!acceptField(Field::Ice, "abc").has_value(), "acceptField(abc) passar inte");
    eq("acceptField tom text", acceptField(Field::Ice, "").value_or("tomt svar"), "");
    eq("fieldLabel G3", std::string(fieldLabel(Field::ChainLength)), "Isolatorkedjans längd (m)");
    eq("fieldLabel G4", std::string(fieldLabel(Field::ChainMass)), "Isolatorkedjans vikt (kg)");
    eq("fieldLabel G5", std::string(fieldLabel(Field::MinSpan)), "Minsta isspann (m)");
    eq("fieldLabel G6", std::string(fieldLabel(Field::MaxSpan)), "Största isspann (m)");
    eq("fieldLabel G7", std::string(fieldLabel(Field::Step)), "Intervall, spann (m)");
    eq("fieldLabel G8", std::string(fieldLabel(Field::Ice)), "Lokal islast per lina (N/m)");
    eq("fieldLabel G9", std::string(fieldLabel(Field::SpanCount)), "Antal spann mellan spännstolpar (st)");
    eq("fieldLabel Line", std::string(fieldLabel(Field::Line)), "Linberäkning");
    eq("fieldLabel NormalSpan", std::string(fieldLabel(Field::NormalSpan)), "Normalspann");
}

// ---- I11: utgångsläget i Underlag (S10) ----

// Underlag visar lastfall 11 (namn, temperatur och islast) och H0, aldrig lastfall 7 i Ei (21690) som
// utskriften. Manuellt 10 rader och automatiskt 13.
void testI11()
{
    const Sample& s = excelSample();
    const std::vector<InfoRow> manual = infoRows(s.input, s.basis, nullptr);
    check(manual.size() == 10, "I11: manuellt 10 rader, fick " + std::to_string(manual.size()));
    Linked linked;
    linked.spanLabel = "ST0102–ST0103";
    linked.spanM = 187.3;
    linked.normalSpanLabel = "ST0100–ST0112";
    linked.normalSpanCount = 11;
    const std::vector<InfoRow> automatic = infoRows(s.input, s.basis, &linked);
    check(automatic.size() == 13, "I11: automatiskt 13 rader, fick " + std::to_string(automatic.size()));
    const auto valueOf = [](const std::vector<InfoRow>& rows, const std::string& label) {
        for (const InfoRow& r : rows)
            if (r.label == label)
                return r.value;
        return std::string("saknas");
    };
    for (const auto* rows : {&manual, &automatic}) {
        eq("I11: Utgångsläge", valueOf(*rows, "Utgångsläge"), "Lastfall 11 i Ep: Vindstilla, 0 °C, islast 0,00 N/m");
        eq("I11: H0", valueOf(*rows, "Linkraft i lastfall 11, H₀ (N)"), "19000");
        check(valueOf(*rows, "Linkraft i lastfall 11, H₀ (N)") != "21690", "I11: inte lastfall 7 i Ei");
    }
    eq("I11: Spann", valueOf(automatic, "Spann"), "ST0102–ST0103");
    eq("I11: Spannlängd", valueOf(automatic, "Spannlängd (m)"), "187,30");
    eq("I11: Lina", valueOf(manual, "Lina"), "241 mm² FeAl ATLE");
}

// ---- I12: anmärkning i stället för ruta (S3) ----

// "Felaktigt värde" blir en Warning på raden med texten i planen 7.7 och syns i remarkText. Ny har ingen
// anmärkning. Raden skrivs ändå med sina tal.
void testI12()
{
    const Sample& s = excelSample();
    const Calculation e = run(s.basis, oneSpan(225, "0.05"), CalcMode::Excel, "I12 Excel");
    check(hasIssue(e, IssueKind::Warning, 0, "Felaktigt värde: arket når inte 0,0005 m."), "I12: Warning på raden");
    eq("I12: remarkText", remarkText(e, 0), "Felaktigt värde: arket når inte 0,0005 m.");
    check(first(e).computed && first(e).forceN > 0, "I12: raden räknas ändå");
    check(std::fabs(first(e).excelEndGapM) > kExcelTolerance, "I12: slutglappet över 0,0005 m");
    const Calculation n = run(s.basis, oneSpan(225, "0.05"), CalcMode::New, "I12 Ny");
    eq("I12 Ny: ingen anmärkning", remarkText(n, 0), "");
    check(remarkText(e, 5).empty(), "I12: remarkText för en rad utan upplysning är tom");
}

// ---- I13: värdet på π (S5, S10) ----

// Den trigonometriska grenen räknar med arkets π i Excel och exakt π i Ny: vid 100 °C skiljer
// linkraften 0,013 N, medan Cardanos gren vid -40 °C och 0 °C är lika. Läget Excel räknar YMax.
void testI13()
{
    const Sample& s = excelSample();
    rel("I13: 100 °C Excel", detail::stateTensionN(s.basis, 100, 11, CalcMode::Excel), 12605.750458566168, 1e-9);
    rel("I13: 100 °C Ny", detail::stateTensionN(s.basis, 100, 11, CalcMode::New), 12605.763414974399, 1e-9);
    check(std::fabs(detail::stateTensionN(s.basis, 100, 11, CalcMode::New) -
                    detail::stateTensionN(s.basis, 100, 11, CalcMode::Excel)) > 1e-3,
          "I13: lägena skiljer vid 100 °C");
    rel("I13: -40 °C Excel", detail::stateTensionN(s.basis, -40, 11, CalcMode::Excel), 24406.08729025079, 1e-9);
    rel("I13: -40 °C Ny", detail::stateTensionN(s.basis, -40, 11, CalcMode::New), 24406.08729025079, 1e-9);
    rel("I13: 0 °C Excel = H0", detail::stateTensionN(s.basis, 0, 11, CalcMode::Excel), s.basis.case11ForceN, 1e-9);
    rel("I13: 0 °C Ny = H0", detail::stateTensionN(s.basis, 0, 11, CalcMode::New), s.basis.case11ForceN, 1e-9);
    rel("I13: YMax Excel", detail::stateTensionN(s.basis, 0, 31, CalcMode::Excel), fx::kYMax, 1e-12);
}

// ---- S5: lastfall 11 med annan temperatur (I2) ----

// Båda lägena följer case11ForceN med lasten qₑ, och ingen upplysning ges. Lastfall 11 utan namn eller
// med H0 = 0 ger Error i båda lägena.
void testS5()
{
    for (const fx::OtherTemp& t : fx::kOtherTemps) {
        LineBasis excel = excelSample().basis;
        excel.case11TempC = t.tempC;
        excel.case11ForceN = detail::stateTensionN(excel, t.tempC, 11, CalcMode::Excel);
        rel("S5: H0 Excel", excel.case11ForceN, t.h0Excel, 1e-12);
        LineBasis fresh = excelSample().basis;
        fresh.case11TempC = t.tempC;
        fresh.case11ForceN = detail::stateTensionN(fresh, t.tempC, 11, CalcMode::New);
        rel("S5: H0 Ny", fresh.case11ForceN, t.h0New, 1e-12);

        const double spans[3] = {165, 200, 225};
        for (int i = 0; i < 3; ++i) {
            const std::string L = std::to_string(static_cast<int>(t.tempC)) + " °C L " + num(spans[i]) + ": ";
            const Calculation e = run(excel, oneSpan(spans[i]), CalcMode::Excel, "S5 Excel");
            eq(L + "Excel F", forceText(first(e), CalcMode::Excel), std::to_string(static_cast<int>(t.excelForce[i])));
            eq(L + "Excel b", sagText(first(e), CalcMode::Excel), t.excelSag[i]);
            eq(L + "Excel mall", mallText(first(e), CalcMode::Excel), std::to_string(t.excelMall[i]));
            check(e.issues.empty(), L + "Excel utan upplysning " + describe(e));
            near(L + "Excel upperN oförändrad (YMax)", e.result ? e.result->upperN : 0, fx::kYMax, 1e-6);
            const Calculation n = run(fresh, oneSpan(spans[i]), CalcMode::New, "S5 Ny");
            near(L + "Ny F", first(n).forceN, t.newForce[i], 0.01);
            near(L + "Ny b", first(n).sagM, t.newSag[i], 1e-5);
            near(L + "Ny mall", first(n).mall, t.newMall[i], 1e-3);
            near(L + "Ny H", first(n).tensionN, t.newTension[i], 1e-3);
            check(n.issues.empty(), L + "Ny utan upplysning " + describe(n));
        }
    }
    for (CalcMode mode : {CalcMode::Excel, CalcMode::New}) {
        LineBasis unnamed = excelSample().basis;
        unnamed.case11Name.clear();
        const Calculation a = calculateLocalIce(unnamed, sheetInput(), mode);
        check(!a.result && hasText(a.issues, IssueKind::Error,
                                   "Lastfall 11 används inte i linberäkningen. Arket räknar från linkraften där."),
              "S5: lastfall 11 utan namn ger Error " + describe(a));
        LineBasis zero = excelSample().basis;
        zero.case11ForceN = 0;
        const Calculation b = calculateLocalIce(zero, sheetInput(), mode);
        check(!b.result && hasText(b.issues, IssueKind::Error,
                                   "Lastfall 11 används inte i linberäkningen. Arket räknar från linkraften där."),
              "S5: H0 = 0 ger Error " + describe(b));
    }
}

// ---- S8: källorna (planen 6.3) ----

// Platsen för ett fält i Effective::fields.
const FieldValue& fieldOf(const Effective& e, Field f)
{
    for (std::size_t i = 0; i < kInputFields.size(); ++i)
        if (kInputFields[i] == f)
            return e.fields[i];
    static const FieldValue none;
    return none;
}

// Ett spann med kedjan 3,6 m / 50 kg, längden 187,3 m och normalspannet med 9 spann.
Linked sampleLinked()
{
    Linked l;
    l.spanLabel = "ST0102–ST0103";
    l.spanM = 187.3;
    l.chain.lengthM = 3.6;
    l.chain.massKg = 50;
    l.chain.minLengthM = l.chain.maxLengthM = 3.6;
    l.normalSpanCount = 9;
    l.normalSpanLabel = "ST0100–ST0108";
    return l;
}

// En automatisk beräkning på två grannrader.
StoredCalc autoCalc()
{
    StoredCalc c;
    c.kind = Kind::Automatic;
    c.rowA = 1;
    c.rowB = 2;
    return c;
}

// effectiveInput utan egna värden, med och utan ByggPM, manuell, ogiltigt ByggPM-värde och upplysningarna.
void testS8Effective()
{
    // Automatisk utan ByggPM.
    {
        const Linked linked = sampleLinked();
        const Effective e = effectiveInput(autoCalc(), linked);
        eq("S8: kedjans längd", fieldOf(e, Field::ChainLength).text, "3.6");
        check(fieldOf(e, Field::ChainLength).source == Source::Clash, "S8: kedjans källa Sammanslagningen");
        eq("S8: kedjans vikt", fieldOf(e, Field::ChainMass).text, "50");
        eq("S8: min", fieldOf(e, Field::MinSpan).text, "187.3");
        check(fieldOf(e, Field::MinSpan).source == Source::Span, "S8: min Spannet");
        eq("S8: max", fieldOf(e, Field::MaxSpan).text, "187.3");
        check(fieldOf(e, Field::MaxSpan).source == Source::Span, "S8: max Spannet");
        eq("S8: steg", fieldOf(e, Field::Step).text, "5");
        check(fieldOf(e, Field::Step).source == Source::Default, "S8: steg Default");
        eq("S8: islast", fieldOf(e, Field::Ice).text, "10");
        check(fieldOf(e, Field::Ice).source == Source::Default, "S8: islast Default");
        eq("S8: antal spann", fieldOf(e, Field::SpanCount).text, "11");
        check(fieldOf(e, Field::SpanCount).source == Source::Default, "S8: antal spann Default");
        check(e.issues.empty(), "S8: inga upplysningar " + std::to_string(e.issues.size()));
        check(!hasByggPmIce(Kind::Automatic, linked), "S8: hasByggPmIce utan text är falsk");

        StoredCalc n = autoCalc();
        n.spanCountFromNormalSpan = true;
        const Effective en = effectiveInput(n, linked);
        eq("S8: Normalspannet", fieldOf(en, Field::SpanCount).text, "9");
        check(fieldOf(en, Field::SpanCount).source == Source::NormalSpan, "S8: antal spann Normalspannet");
    }
    // Automatisk med ByggPM.
    {
        Linked linked = sampleLinked();
        linked.byggPmIceText = "30";
        const Effective e = effectiveInput(autoCalc(), linked);
        eq("S8: ByggPM 30", fieldOf(e, Field::Ice).text, "30");
        check(fieldOf(e, Field::Ice).source == Source::ByggPm, "S8: islastens källa ByggPM");
        check(hasByggPmIce(Kind::Automatic, linked), "S8: hasByggPmIce är sann");
        linked.byggPmIceText = "25.5";
        eq("S8: ByggPM 25.5", fieldOf(effectiveInput(autoCalc(), linked), Field::Ice).text, "25.5");
        linked.byggPmIceText = "0";
        eq("S8: ByggPM 0", fieldOf(effectiveInput(autoCalc(), linked), Field::Ice).text, "0");
    }
    // Manuell: aldrig ByggPM.
    {
        Linked linked = sampleLinked();
        linked.byggPmIceText = "30";
        StoredCalc m;
        m.kind = Kind::Manual;
        const Effective e = effectiveInput(m, linked);
        eq("S8: manuell kedja", fieldOf(e, Field::ChainLength).text, "");
        eq("S8: manuell vikt", fieldOf(e, Field::ChainMass).text, "");
        eq("S8: manuell min", fieldOf(e, Field::MinSpan).text, "");
        eq("S8: manuell max", fieldOf(e, Field::MaxSpan).text, "");
        eq("S8: manuell steg", fieldOf(e, Field::Step).text, "5");
        eq("S8: manuell islast", fieldOf(e, Field::Ice).text, "10");
        check(fieldOf(e, Field::Ice).source == Source::Default, "S8: manuell islast Default trots ByggPM 30");
        eq("S8: manuell antal spann", fieldOf(e, Field::SpanCount).text, "11");
        check(!hasByggPmIce(Kind::Manual, linked), "S8: hasByggPmIce är falsk för manuell");
        check(sourceChoices(Field::Ice, Kind::Manual, hasByggPmIce(Kind::Manual, linked)).size() == 4,
              "S8: manuell utan ByggPM bland valen");
    }
    // Ogiltigt ByggPM-värde.
    for (const char* bad : {"-5", "abc"}) {
        Linked linked = sampleLinked();
        linked.byggPmIceText = bad;
        const Effective e = effectiveInput(autoCalc(), linked);
        eq(std::string("S8: ogiltigt ByggPM ") + bad + ", text", fieldOf(e, Field::Ice).text, "");
        check(fieldOf(e, Field::Ice).source == Source::ByggPm, std::string("S8: ogiltigt ByggPM ") + bad + ", källa");
        check(hasText(e.issues, IssueKind::Missing,
                      "Lokal islast i Dokumentation är inget giltigt tal. Rätta värdet där eller välj en islast här."),
              std::string("S8: Missing för ByggPM ") + bad);
        StoredCalc own = autoCalc();
        own.own.iceNPerM = "20";
        const Effective eo = effectiveInput(own, linked);
        check(eo.issues.empty(), std::string("S8: egen islast döljer ogiltigt ByggPM ") + bad);
        eq("S8: egen islast 20", fieldOf(eo, Field::Ice).text, "20");
    }
    // Utan spannlängd, normalspannet, spann utanför normalspannet, kedjan som saknas.
    {
        Linked linked = sampleLinked();
        linked.spanM.reset();
        const Effective e = effectiveInput(autoCalc(), linked);
        check(hasText(e.issues, IssueKind::Missing,
                      "Spannet saknar spannlängd i Stolptabell efter."),
              "S8: Missing för spannlängden");
    }
    {
        Linked linked = sampleLinked();
        linked.normalSpanCount.reset();
        linked.normalSpanIssue = "Dokumentation visar inget normalspann för faslinan efter ombyggnad.";
        StoredCalc n = autoCalc();
        n.spanCountFromNormalSpan = true;
        const Effective e = effectiveInput(n, linked);
        check(hasText(e.issues, IssueKind::Missing, linked.normalSpanIssue), "S8: normalSpanIssue visas");
        eq("S8: antal spann utan normalspann", fieldOf(e, Field::SpanCount).text, "");
    }
    {
        Linked linked = sampleLinked();
        linked.spanInNormalSpan = false;
        const Effective e = effectiveInput(autoCalc(), linked);
        check(hasText(e.issues, IssueKind::Warning, "Spannet ligger inte i faslinans normalspann (ST0100–ST0108)."),
              "S8: Warning för spann utanför normalspannet");
    }
    {
        Linked linked = sampleLinked();
        linked.chain = ChainChoice{};
        const Effective e = effectiveInput(autoCalc(), linked);
        check(hasText(e.issues, IssueKind::Missing, "Fyll i ”Isolatorkedjans längd (m)” här eller i Sammanslagningen."),
              "S8: Missing för kedjans längd");
        check(hasText(e.issues, IssueKind::Missing, "Fyll i ”Isolatorkedjans vikt (kg)” här eller i Sammanslagningen."),
              "S8: Missing för kedjans vikt");
    }
    // Varningarna för kedjan, ur chainFromPoles.
    {
        PoleChains a;
        a.pole = "ST0102";
        a.lengthM = {"3.6", "3.6", "3.6"};
        a.massKg = {"50", "50", "50"};
        PoleChains b;
        b.pole = "ST0103";
        b.lengthM = {"4.0", "4.0", "4.0"};
        b.massKg = {"60", "60", "60"};
        Linked linked = sampleLinked();
        linked.chain = chainFromPoles({a, b});
        const Effective e = effectiveInput(autoCalc(), linked);
        check(hasText(e.issues, IssueKind::Warning,
                      "Kedjorna i Sammanslagningen skiljer sig (3,6–4 m). Beräkningen använder den kortaste, 3,6 m och 50 kg."),
              "S8: Warning för olika kedjor");
        PoleChains t;
        t.pole = "ST0103";
        t.suspension = false;
        linked.chain = chainFromPoles({a, t});
        const Effective et = effectiveInput(autoCalc(), linked);
        check(hasText(et.issues, IssueKind::Warning,
                      "ST0103 är en spännstolpe i Sammanslagningen. Arket antar hängkedjor på båda sidor om isspannet."),
              "S8: Warning för spännstolpe");
    }
    // textOf(Effective).
    {
        const Linked linked = sampleLinked();
        const InputText t = textOf(effectiveInput(autoCalc(), linked));
        check(t == mk("3.6", "50", "187.3", "187.3", "5", "10", "11"), "S8: textOf(Effective)");
    }
}

// Valen i kolumnen Källa för islasten, utan och med ByggPM, och de andra fälten. Skriver värdena,
// återställningen med Delete och kopian.
void testS8Choices()
{
    const auto choices = [](Field f, Kind k, bool b) { return sourceChoices(f, k, b); };
    using V = std::vector<std::string>;
    check(choices(Field::Ice, Kind::Automatic, true) == V{"ByggPM", "10 N/m (förval)", "20 N/m", "30 N/m", "Eget"},
          "S8: valen för islast med ByggPM");
    check(choices(Field::Ice, Kind::Automatic, false) == V{"10 N/m (förval)", "20 N/m", "30 N/m", "Eget"},
          "S8: valen för islast utan ByggPM");
    check(choices(Field::Ice, Kind::Manual, false) == V{"10 N/m (förval)", "20 N/m", "30 N/m", "Eget"},
          "S8: valen för islast, manuell");
    check(choices(Field::ChainLength, Kind::Automatic, false) == V{"Sammanslagningen", "Eget"}, "S8: valen för kedjan, auto");
    check(choices(Field::ChainLength, Kind::Manual, false) == V{"Eget"}, "S8: valen för kedjan, manuell");
    check(choices(Field::ChainMass, Kind::Automatic, false) == V{"Sammanslagningen", "Eget"}, "S8: valen för vikten, auto");
    check(choices(Field::MinSpan, Kind::Automatic, false) == V{"Spannet"}, "S8: valen för min, auto");
    check(choices(Field::MaxSpan, Kind::Manual, false) == V{"Eget"}, "S8: valen för max, manuell");
    check(choices(Field::Step, Kind::Automatic, false) == V{"5 m (förval)"}, "S8: valen för steget");
    check(choices(Field::Step, Kind::Manual, false) == V{"5 m (förval)", "Eget"}, "S8: valen för steget, manuell");
    check(choices(Field::SpanCount, Kind::Automatic, false) == V{"11 (förval)", "Normalspannet", "Eget"},
          "S8: valen för antal spann, auto");
    check(choices(Field::SpanCount, Kind::Manual, false) == V{"11 (förval)", "Eget"}, "S8: valen för antal spann, manuell");

    // Utan ByggPM.
    {
        const Linked linked = sampleLinked();
        StoredCalc c = autoCalc();
        const auto eff = [&] { return effectiveInput(c, linked); };
        chooseSource(c, Field::Ice, 1, fieldOf(eff(), Field::Ice), false);
        eq("S8: 20 N/m skriver 20", c.own.iceNPerM, "20");
        check(sourceIndex(c, Field::Ice, false) == 1, "S8: sourceIndex 20 N/m");
        chooseSource(c, Field::Ice, 2, fieldOf(eff(), Field::Ice), false);
        eq("S8: 30 N/m skriver 30", c.own.iceNPerM, "30");
        check(sourceIndex(c, Field::Ice, false) == 2, "S8: sourceIndex 30 N/m");
        chooseSource(c, Field::Ice, 0, fieldOf(eff(), Field::Ice), false);
        eq("S8: förvalet tömmer", c.own.iceNPerM, "");
        eq("S8: förvalet ger 10", fieldOf(eff(), Field::Ice).text, "10");
        check(fieldOf(eff(), Field::Ice).source == Source::Default, "S8: förvalet har källan Default");
        check(sourceIndex(c, Field::Ice, false) == 0, "S8: sourceIndex förval");
        check(setOwn(c, Field::Ice, "10"), "S8: setOwn(10)");
        check(sourceIndex(c, Field::Ice, false) == 0, "S8: egen text 10 ger sourceIndex 0");
        check(fieldOf(eff(), Field::Ice).source == Source::Preset, "S8: egen text 10 är Preset");
        check(setOwn(c, Field::Ice, "15"), "S8: setOwn(15)");
        check(sourceIndex(c, Field::Ice, false) == 3, "S8: egen text 15 ger sourceIndex Eget");
        check(fieldOf(eff(), Field::Ice).source == Source::Own, "S8: egen text 15 är Own");
        check(setOwn(c, Field::Ice, ""), "S8: Delete");
        eq("S8: Delete ger 10", fieldOf(eff(), Field::Ice).text, "10");
        check(fieldOf(eff(), Field::Ice).source == Source::Default, "S8: Delete ger Default");
        check(!setOwn(c, Field::Ice, "abc"), "S8: setOwn(abc) passar inte");
        eq("S8: sourceText förval", sourceText(Field::Ice, fieldOf(eff(), Field::Ice)), "10 N/m (förval)");
    }
    // Med ByggPM 30.
    {
        Linked linked = sampleLinked();
        linked.byggPmIceText = "30";
        StoredCalc c = autoCalc();
        const auto eff = [&] { return effectiveInput(c, linked); };
        chooseSource(c, Field::Ice, 1, fieldOf(eff(), Field::Ice), true);
        eq("S8 ByggPM: 10 N/m skriver 10", c.own.iceNPerM, "10");
        check(fieldOf(eff(), Field::Ice).source == Source::Preset, "S8 ByggPM: 10 är Preset");
        check(sourceIndex(c, Field::Ice, true) == 1, "S8 ByggPM: sourceIndex 1");
        chooseSource(c, Field::Ice, 2, fieldOf(eff(), Field::Ice), true);
        eq("S8 ByggPM: 20 N/m", c.own.iceNPerM, "20");
        check(sourceIndex(c, Field::Ice, true) == 2, "S8 ByggPM: sourceIndex 2");
        chooseSource(c, Field::Ice, 3, fieldOf(eff(), Field::Ice), true);
        eq("S8 ByggPM: 30 N/m", c.own.iceNPerM, "30");
        check(sourceIndex(c, Field::Ice, true) == 3, "S8 ByggPM: sourceIndex 3");
        check(fieldOf(eff(), Field::Ice).source == Source::Preset, "S8 ByggPM: egen 30 är Preset, inte ByggPM");
        check(setOwn(c, Field::Ice, "15"), "S8 ByggPM: setOwn(15)");
        check(fieldOf(eff(), Field::Ice).source == Source::Own, "S8 ByggPM: 15 är Own");
        check(sourceIndex(c, Field::Ice, true) == 4, "S8 ByggPM: sourceIndex Eget");
        check(setOwn(c, Field::Ice, ""), "S8 ByggPM: Delete");
        eq("S8 ByggPM: Delete ger 30", fieldOf(eff(), Field::Ice).text, "30");
        check(fieldOf(eff(), Field::Ice).source == Source::ByggPm, "S8 ByggPM: Delete ger ByggPM");
        check(sourceIndex(c, Field::Ice, true) == 0, "S8 ByggPM: Delete ger sourceIndex 0");
        eq("S8 ByggPM: sourceText", sourceText(Field::Ice, fieldOf(eff(), Field::Ice)), "ByggPM");
        setOwn(c, Field::Ice, "15");
        chooseSource(c, Field::Ice, 0, fieldOf(eff(), Field::Ice), true);
        eq("S8 ByggPM: valet ByggPM tömmer", c.own.iceNPerM, "");
        eq("S8 ByggPM: valet ByggPM ger 30", fieldOf(eff(), Field::Ice).text, "30");
        // Eget kopierar det som gäller, också ByggPM-värdet.
        chooseSource(c, Field::Ice, 4, fieldOf(eff(), Field::Ice), true);
        eq("S8 ByggPM: Eget skriver 30", c.own.iceNPerM, "30");
        eq("S8: sourceText 20 N/m", sourceText(Field::Ice, FieldValue{"20", Source::Preset}), "20 N/m");
        eq("S8: sourceText Preset 10", sourceText(Field::Ice, FieldValue{"10", Source::Preset}), "10 N/m (förval)");
    }
    // Normalspannet, Eget i övriga fält och sourceText.
    {
        const Linked linked = sampleLinked();
        StoredCalc c = autoCalc();
        const auto eff = [&] { return effectiveInput(c, linked); };
        chooseSource(c, Field::SpanCount, 1, fieldOf(eff(), Field::SpanCount), false);
        check(c.spanCountFromNormalSpan, "S8: Normalspannet sätter flaggan");
        eq("S8: Normalspannet tömmer texten", c.own.spanCount, "");
        check(sourceIndex(c, Field::SpanCount, false) == 1, "S8: sourceIndex Normalspannet");
        eq("S8: antal spann ur normalspannet", fieldOf(eff(), Field::SpanCount).text, "9");
        eq("S8: sourceText Normalspannet", sourceText(Field::SpanCount, fieldOf(eff(), Field::SpanCount)), "Normalspannet");
        check(setOwn(c, Field::SpanCount, "7"), "S8: setOwn antal spann");
        check(!c.spanCountFromNormalSpan, "S8: setOwn släpper Normalspannet");
        eq("S8: eget antal spann", c.own.spanCount, "7");
        chooseSource(c, Field::ChainLength, 1, fieldOf(eff(), Field::ChainLength), false);
        eq("S8: Eget kopierar kedjan", c.own.chainLengthM, "3.6");
        eq("S8: sourceText Eget", sourceText(Field::ChainLength, fieldOf(eff(), Field::ChainLength)), "Eget");
        chooseSource(c, Field::ChainLength, 0, fieldOf(eff(), Field::ChainLength), false);
        eq("S8: Sammanslagningen tömmer", c.own.chainLengthM, "");
        eq("S8: sourceText Sammanslagningen", sourceText(Field::ChainLength, fieldOf(eff(), Field::ChainLength)), "Sammanslagningen");
        eq("S8: sourceText Spannet", sourceText(Field::MinSpan, fieldOf(eff(), Field::MinSpan)), "Spannet");
        eq("S8: sourceText steg", sourceText(Field::Step, fieldOf(eff(), Field::Step)), "5 m (förval)");
        eq("S8: sourceText antal spann", sourceText(Field::SpanCount, FieldValue{"11", Source::Default}), "11 (förval)");
    }
    // Kopian.
    {
        Linked linked = sampleLinked();
        linked.byggPmIceText = "30";
        StoredCalc c = autoCalc();
        c.mode = CalcMode::Excel;
        c.spanCountFromNormalSpan = true;
        const Effective e = effectiveInput(c, linked);
        const StoredCalc copy = copyOf(c, e, 42, linked);
        check(copy.kind == Kind::Manual, "S8: kopian är manuell");
        check(copy.mode == CalcMode::Excel, "S8: kopian har samma läge");
        check(copy.lineCalcId == std::optional<std::int64_t>(42), "S8: kopian har linberäkningen");
        eq("S8: kopians anteckning", copy.note, "Kopia av ST0102–ST0103");
        check(!copy.spanCountFromNormalSpan, "S8: kopians flagga är släckt");
        check(copy.own == mk("3.6", "50", "187.3", "187.3", "5", "30", "9"), "S8: kopians egna värden, också ByggPM och N");
        check(copy.id == 0, "S8: kopian är ny");

        StoredCalc manual;
        manual.kind = Kind::Manual;
        manual.note = "Min beräkning";
        manual.own = mk("3.6", "50", "165", "225", "5", "20", "11");
        const StoredCalc mc = copyOf(manual, effectiveInput(manual, Linked{}), 7, Linked{});
        eq("S8: kopia av manuell, anteckning", mc.note, "Min beräkning (kopia)");
        check(mc.own == manual.own, "S8: kopia av manuell, värden");
        manual.note.clear();
        eq("S8: kopia utan anteckning", copyOf(manual, effectiveInput(manual, Linked{}), 7, Linked{}).note, "(kopia)");
    }
}

// ---- S9: kedjan (planen 6.4) ----

// chainFromPoles: lika par, olika par (den kortaste), ofullständigt par, spännstolpe och inga par.
void testS9()
{
    PoleChains a;
    a.pole = "ST0102";
    a.lengthM = {"3.6", "3.6", "3.6"};
    a.massKg = {"50", "50", "50"};
    PoleChains b = a;
    b.pole = "ST0103";
    {
        const ChainChoice c = chainFromPoles({a, b});
        check(c.lengthM && *c.lengthM == 3.6 && c.massKg && *c.massKg == 50, "S9: sex lika par ger paret");
        check(!c.differ, "S9: lika par skiljer inte");
        check(!c.detail.empty(), "S9: verktygstipset är ifyllt");
        check(c.tensionPoles.empty(), "S9: inga spännstolpar");
    }
    {
        PoleChains d = b;
        d.lengthM = {"4.0", "4.0", "4.0"};
        d.massKg = {"60", "60", "60"};
        const ChainChoice c = chainFromPoles({a, d});
        check(c.lengthM && *c.lengthM == 3.6 && c.massKg && *c.massKg == 50, "S9: 3,6/50 och 4,0/60 ger 3,6/50");
        check(c.differ, "S9: differ");
        near("S9: minLengthM", c.minLengthM, 3.6, 0);
        near("S9: maxLengthM", c.maxLengthM, 4.0, 0);
        check(c.detail.find("ST0102") != std::string::npos && c.detail.find("ST0103") != std::string::npos,
              "S9: verktygstipset nämner stolparna");
    }
    {
        PoleChains d = b;
        d.massKg = {"", "", ""};
        const ChainChoice c = chainFromPoles({a, d});
        check(c.lengthM && *c.lengthM == 3.6 && !c.differ, "S9: ett par med bara längd räknas inte");
    }
    {
        PoleChains t = b;
        t.suspension = false;
        const ChainChoice c = chainFromPoles({a, t});
        check(c.tensionPoles == std::vector<std::string>{"ST0103"}, "S9: Spänn-stolpen står i tensionPoles");
        check(c.lengthM && *c.lengthM == 3.6, "S9: Spänn-stolpen räknas inte");
    }
    {
        PoleChains none;
        none.pole = "ST0104";
        const ChainChoice c = chainFromPoles({none});
        check(!c.lengthM && !c.massKg && !c.differ, "S9: inga par ger tomt");
        const ChainChoice c0 = chainFromPoles({});
        check(!c0.lengthM && !c0.massKg, "S9: ingen stolpe ger tomt");
    }
}

// ---- S10: detaljerna ----

// slackChange, stateTensionN, fixedEndTensionN och texterna för listan: spanLengths, remarkText,
// maxForceText och mallRangeText.
void testS10()
{
    const Sample& s = excelSample();
    const double ea = s.basis.ePermanentMpa * s.basis.areaMm2;
    near("S10: slackChange i utgångsläget", detail::slackChange(200, 11, 11, s.basis.case11ForceN, s.basis.case11ForceN, ea), 0, 1e-12);
    check(detail::slackChange(200, 11, 31, s.basis.case11ForceN, s.basis.case11ForceN, ea) != 0,
          "S10: slackChange med mer last är inte 0");
    near("S10: fixedEndTensionN ger slackChange 0",
         detail::slackChange(200, 11, 31, s.basis.case11ForceN,
                             detail::fixedEndTensionN(200, 11, 31, s.basis.case11ForceN, ea), ea),
         0, 1e-9);

    LocalIceInput in;
    in.chainLengthM = 3.6;
    in.chainMassKg = 50;
    in.minSpanM = 165;
    in.maxSpanM = 225;
    in.stepM = 5;
    in.iceNPerM = 20;
    in.spanCount = 11;
    const std::vector<double> ex = spanLengths(in, CalcMode::Excel);
    check(ex.size() == 13 && ex.front() == 165 && ex.back() == 225, "S10: spanLengths Excel 165 till 225");
    in.minSpanM = 167.5;
    in.maxSpanM = 172.5;
    in.stepM = 2.5;
    const std::vector<double> nw = spanLengths(in, CalcMode::New);
    check(nw.size() == 3 && nw[0] == 167.5 && nw[1] == 170 && nw[2] == 172.5, "S10: spanLengths Ny med decimaler");
    in.minSpanM = 187.3;
    in.maxSpanM = 187.3;
    check(spanLengths(in, CalcMode::New).size() == 1, "S10: spanLengths Ny, ett spann");

    const Calculation e = run(s.basis, sheetInput(), CalcMode::Excel, "S10 Excel");
    eq("S10: maxForceText Excel", maxForceText(e), "539");
    eq("S10: mallRangeText Excel", mallRangeText(e), "700–759");
    const Calculation n = run(s.basis, sheetInput(), CalcMode::New, "S10 Ny");
    eq("S10: maxForceText Ny", maxForceText(n), "540");
    eq("S10: mallRangeText Ny", mallRangeText(n), "701–760");
    const Calculation one = run(s.basis, oneSpan(165), CalcMode::New, "S10 en rad");
    eq("S10: mallRangeText en rad", mallRangeText(one), "760");
    eq("S10: maxForceText utan resultat", maxForceText(Calculation{}), "");
    eq("S10: mallRangeText utan resultat", mallRangeText(Calculation{}), "");
    eq("S10: remarkText utan upplysning", remarkText(e, 0), "");
}

// Tiden för 1000 rader i läget Ny. Ingen gräns krävs, bara att alla raderna räknas.
void testTiming()
{
    const Sample& s = excelSample();
    const auto start = std::chrono::steady_clock::now();
    const Calculation calc = run(s.basis, mk("3.6", "50", "1", "1000", "1", "20", "11"), CalcMode::New, "tid");
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    std::cout << "1000 rader i läget Ny: " << ms << " ms" << std::endl;
    check(calc.result && calc.result->rows.size() == 1000, "tid: 1000 rader");
}

// Kör ett testfall och skriver om det gick igenom.
void runTest(const char* name, const std::function<void()>& fn)
{
    const int before = g_failures;
    fn();
    std::cout << name << ": " << (g_failures == before ? "ok" : "FEL (" + std::to_string(g_failures - before) + ")") << std::endl;
}

}  // namespace

// Kör alla testfall och svarar 1 om något inte stämde.
int main()
{
    runTest("Facit A, arkets 13 rader (läget Excel)", testFacitSheet);
    runTest("Läget Ny mot prototypen", testNewMode);
    runTest("I1 ingen delad variabel", testI1);
    runTest("I3 övre gräns (S2)", testI3);
    runTest("I4 slingan som fastnar (S4)", testI4);
    runTest("I5 ungefärlig jämvikt (S3)", testI5);
    runTest("I6 avhuggna tal", testI6);
    runTest("I7 heltalen (S6)", testI7);
    runTest("I8 och I9 antal spann (S1)", testI8I9);
    runTest("I10 valideringen (S7)", testI10);
    runTest("I11 utgångsläget i Underlag", testI11);
    runTest("I12 anmärkning (S3)", testI12);
    runTest("I13 värdet på pi", testI13);
    runTest("S5 lastfall 11 med annan temperatur (I2)", testS5);
    runTest("S8 källorna", testS8Effective);
    runTest("S8 valen, Delete och kopian", testS8Choices);
    runTest("S9 kedjan", testS9);
    runTest("S10 detaljerna", testS10);
    runTest("Tid för 1000 rader", testTiming);
    std::cout << "localicecalc: " << g_checks << " kontroller, " << g_failures << " fel" << std::endl;
    return g_failures == 0 ? 0 : 1;
}
