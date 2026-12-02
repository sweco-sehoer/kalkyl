#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <set>
#include <string>
#include <vector>

#include "autoMode/auto_mode.h"
#include "clashCalc/clash_input.h"
#include "clashCalc/clash_sheet.h"
#include "clashCalc/svk_geometry.h"
#include "poleView/pole_view.h"

using namespace kalkyl::clashcalc;
using kalkyl::lineheight::SpanHeights;
using kalkyl::lineheight::StoredHeights;
using kalkyl::poletable::PoleRow;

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

// Sant när två tal är lika inom tol.
bool near(double a, double b, double tol = 1e-9)
{
    return std::fabs(a - b) <= tol * std::max(1.0, std::fabs(b));
}

// Sant när texten finns bland orsakerna.
bool has(const std::vector<std::string>& texts, const std::string& text)
{
    return std::find(texts.begin(), texts.end(), text) != texts.end();
}

// En rad i efter med Stolpnr, id och koordinater, och Av 300 i alla faser.
PoleRow row(const std::string& pole, std::int64_t id, const std::string& north, const std::string& east)
{
    PoleRow r;
    r.pole = pole;
    r.id = id;
    r.north = north;
    r.east = east;
    r.ah = "350";
    r.av = "300";
    r.av2 = "300";
    r.av3 = "300";
    r.height = "140";
    return r;
}

// Före-raden för en rad i efter: samma värden utan id och utan det som bara finns i efter.
PoleRow beforeOf(const PoleRow& r)
{
    PoleRow b = r;
    b.id = 0;
    b.av2.clear();
    b.av3.clear();
    b.zFas2.clear();
    return b;
}

// Provtabellen i efter: åtta rader ST1-ST8 med id 1-8 och en sicksackande ledning, så att alla
// brytvinklar går att räkna. ST4 och ST5 (id 4 och 5) har Koordinat Z FAS2 och är de ändrade.
std::vector<PoleRow> afterRows()
{
    std::vector<PoleRow> rows;
    for (int i = 0; i < 8; ++i) {
        PoleRow r = row("ST" + std::to_string(i + 1), i + 1, std::to_string(6500000 + i * 300),
                        std::to_string(150000 + (i % 2) * 40));
        if (i == 3 || i == 4)
            r.zFas2 = "100.5";
        rows.push_back(r);
    }
    rows[3].av2 = "310";
    rows[3].av3 = "320";
    return rows;
}

// Före för tabellen: alla rader som i efter, utan det som bara finns i efter. Av Fas2 och Fas3 i ST4
// skiljer sig från Av, men raden är ändrad ändå.
std::vector<PoleRow> beforeRowsOf(const std::vector<PoleRow>& after)
{
    std::vector<PoleRow> rows;
    for (const PoleRow& r : after)
        rows.push_back(beforeOf(r));
    return rows;
}

// En ifylld hängstolpe: geometri, båda topparna och kedjan 2,5 m och 100 kg i alla faser.
StoredPole filledPole(std::int64_t rowId)
{
    StoredPole p;
    p.rowId = rowId;
    p.phase1X = "-9";
    p.phase1Z = "0";
    p.phase3X = "9";
    p.phase3Z = "0";
    p.top1X = "-4.4";
    p.top1Z = "3.81";
    p.top2X = "4.4";
    p.top2Z = "3.81";
    p.chainLengthM = {"2.5", "2.5", "2.5"};
    p.chainWeightKg = {"100", "100", "100"};
    p.topHolderLengthM = "0.1";
    p.topHolderWeightKg = "1";
    return p;
}

// Linan i provet: 124 mm² (Dotterel) med aₙ 300, σ₀ 50 och max temp 50.
kalkyl::linecalc::LineInput lineInput(double tensionMpa)
{
    kalkyl::linecalc::LineInput in;
    kalkyl::conductor::Conductor c;
    c.name = "Dotterel";
    c.areaMm2 = 124;
    c.diameterMm = 14.9;
    c.eInitialMpa = 89000;
    c.ePermanentMpa = 95000;
    c.eInitialLimitMpa = 180;
    c.eivConstant = 40;
    c.alphaE6PerC = 17.1;
    c.creepTempC = 23.391812865497073;
    c.weightNPerM = 5.34;
    c.breakingLoadKn = 77.7;
    in.conductor = c;
    in.normalSpanM = 300;
    in.tensionMpa = tensionMpa;
    in.refTempC = 0;
    in.maxTempC = 50;
    return in;
}

// Allt som planSpans läser, så att varje test ändrar bara det det prövar.
struct Scene {
    std::vector<PoleRow> after = afterRows();
    std::vector<PoleRow> before = beforeRowsOf(after);
    std::vector<StoredPole> poles = {filledPole(4), filledPole(5)};
    std::vector<StoredSpan> spans;
    StoredSettings settings;
    StoredHeights heights;
    DocLines lines;

    Scene()
    {
        settings.voltageKv = "420";
        lines.phase = lineInput(50);
        lines.top1 = lineInput(90);
        lines.top2 = lines.top1;
        lines.bundle = Bundle::Triplex;
    }
    std::vector<PlannedSpan> plan() const { return planSpans(before, after, poles, spans, settings, heights, lines); }
};

// Spannet ST4-ST5 (nr 2 i listan ST2-ST7).
const std::size_t kSpan = 2;

// Spannets orsaker efter en ändring av provet.
std::vector<std::string> reasonsAfter(const std::function<void(Scene&)>& change)
{
    Scene scene;
    change(scene);
    for (const PlannedSpan& span : scene.plan())
        if (span.rowId1 == 4 && span.rowId2 == 5)
            return span.reasons;
    return {};
}

// En tom post räknas inte, Spänn med FAS1 och FAS3 är ifylld utan kedja, och en saknad kedjevikt eller
// ett halvt toppar nämns vid namn. Stolptyp och tillsatsvikt krävs inte.
void testPoleStatus()
{
    StoredPole empty;
    CHECK(isEmptyPole(empty));
    CHECK(poleStatus(empty).state == PoleState::Empty);
    CHECK(statusText(poleStatus(empty)) == "Tom");

    StoredPole tension;
    tension.chain = Chain::Tension;
    tension.phase1X = "-9";
    tension.phase1Z = "0";
    tension.phase3X = "9";
    tension.phase3Z = "0";
    CHECK(!isEmptyPole(tension));
    CHECK(poleStatus(tension).state == PoleState::Filled);
    CHECK(statusText(poleStatus(tension)) == "Ifylld");

    StoredPole noWeight = filledPole(1);
    noWeight.chainWeightKg[2].clear();
    const PoleStatus s1 = poleStatus(noWeight);
    CHECK(s1.state == PoleState::Incomplete);
    CHECK(s1.missing == std::vector<std::string>{"kedjans vikt FAS3"});
    CHECK(statusText(s1) == "Saknar kedjans vikt FAS3");

    StoredPole halfTop = filledPole(1);
    halfTop.top1Z.clear();
    const PoleStatus s2 = poleStatus(halfTop);
    CHECK(s2.state == PoleState::Incomplete);
    CHECK(s2.missing == std::vector<std::string>{"TOPP1 Z"});

    // Topplinehållaren per stolpe: krävs för Häng med en topp, inte utan topp och inte för Spänn.
    StoredPole noHolder = filledPole(1);
    noHolder.topHolderLengthM.clear();
    noHolder.topHolderWeightKg.clear();
    CHECK(poleStatus(noHolder).missing ==
          (std::vector<std::string>{"topplinehållarens längd", "topplinehållarens vikt"}));
    CHECK(statusText(poleStatus(noHolder)) == "Saknar topplinehållarens längd och topplinehållarens vikt");
    StoredPole noTop = noHolder;
    noTop.top1X = noTop.top1Z = noTop.top2X = noTop.top2Z = "";
    CHECK(poleStatus(noTop).state == PoleState::Filled);
    StoredPole tensionTop = noHolder;
    tensionTop.chain = Chain::Tension;
    CHECK(poleStatus(tensionTop).state == PoleState::Filled);

    // Kryssrutan och topplinehållaren gör posten icke-tom.
    StoredPole onlySame;
    onlySame.sameSwingAsConductor = true;
    CHECK(!isEmptyPole(onlySame));
    StoredPole onlyHolder;
    onlyHolder.topHolderWeightKg = "1";
    CHECK(!isEmptyPole(onlyHolder));

    StoredPole extras = filledPole(1);
    extras.poleType = "B1";
    extras.extraWeightKg = "20";
    CHECK(poleStatus(extras).state == PoleState::Filled);
    StoredPole noType = filledPole(1);
    noType.poleType.clear();
    noType.extraWeightKg.clear();
    CHECK(poleStatus(noType).state == PoleState::Filled);

    StoredPole several;
    several.phase1X = "1";
    const PoleStatus s3 = poleStatus(several);
    CHECK(s3.missing.size() > 3);
    CHECK(s3.missing[0] == "FAS1 Z");
    CHECK(s3.missing[1] == "FAS3 X");
    CHECK(s3.missing[2] == "FAS3 Z");
    CHECK(s3.missing[3] == "kedjans längd FAS1");
    CHECK(statusText(s3).rfind("Saknar FAS1 Z, FAS3 X, FAS3 Z, ", 0) == 0);
    CHECK(statusText(s3).find(" och kedjans vikt FAS3") != std::string::npos);

    StoredPole two;
    two.phase1X = "1";
    two.phase1Z = "1";
    two.phase3X = "1";
    two.chain = Chain::Tension;
    CHECK(statusText(poleStatus(two)) == "Saknar FAS3 Z");
    two.phase1X.clear();
    CHECK(statusText(poleStatus(two)) == "Saknar FAS1 X och FAS3 Z");
}

// Listan är de ändrade raderna ±2 utan tomma rader, i tabellens ordning.
void testPoleList()
{
    std::vector<PoleRow> after;
    for (int i = 0; i < 801; ++i)
        after.push_back(row("S" + std::to_string(i), i + 1, std::to_string(6500000 + i), "150000"));
    std::vector<PoleRow> before = beforeRowsOf(after);
    after[400].north = "1";
    const std::vector<ListPole> list = poleList(before, after, {});
    CHECK(list.size() == 5);
    if (list.size() == 5) {
        CHECK(list.front().row == 398);
        CHECK(list.back().row == 402);
        CHECK(list[0].label == "S398");
        CHECK(list[0].rowId == 399);
        CHECK(list[0].status.state == PoleState::Empty);
    }

    // Utan ändring är listan tom.
    after[400].north = before[400].north;
    CHECK(poleList(before, after, {}).empty());
    CHECK(poleList({}, {}, {}).empty());

    // Tomma rader i området hoppas över, och en rad utan Stolpnr heter "rad n".
    Scene scene;
    scene.after.insert(scene.after.begin() + 4, PoleRow{});
    scene.after[4].id = 9;
    scene.before = beforeRowsOf(scene.after);
    scene.before[3].zFas2.clear();
    const std::vector<ListPole> withEmpty = poleList(scene.before, scene.after, scene.poles);
    for (const ListPole& p : withEmpty)
        CHECK(p.row != 4);
    CHECK(!withEmpty.empty());

    // Statusen kommer ur posten på radens id.
    Scene s2;
    const std::vector<ListPole> l2 = poleList(s2.before, s2.after, s2.poles);
    CHECK(l2.size() == 6);
    if (l2.size() == 6) {
        CHECK(l2.front().row == 1);
        CHECK(l2.back().row == 6);
        CHECK(l2[2].label == "ST4");
        CHECK(l2[2].status.state == PoleState::Filled);
        CHECK(l2[3].status.state == PoleState::Filled);
        CHECK(l2[0].status.state == PoleState::Empty);
    }
    Scene s3;
    s3.after[3].pole.clear();
    s3.before[3].pole.clear();
    const std::vector<ListPole> l3 = poleList(s3.before, s3.after, s3.poles);
    bool found = false;
    for (const ListPole& p : l3)
        if (p.row == 3) {
            found = true;
            CHECK(p.label == "rad 4");
        }
    CHECK(found);
}

// Spannen mellan grannraderna, med texterna i 9.8.2.
void testPlanSpansIncluded()
{
    Scene scene;
    const std::vector<PlannedSpan> spans = scene.plan();
    CHECK(spans.size() == 5);
    if (spans.size() != 5)
        return;
    CHECK(spans[0].label == "ST2–ST3");
    CHECK(spans[4].label == "ST6–ST7");
    CHECK(spans[0].row1 == 1 && spans[0].row2 == 2);
    CHECK(spans[0].rowId1 == 2 && spans[0].rowId2 == 3);
    for (std::size_t i = 0; i < spans.size(); ++i)
        CHECK(spans[i].state == (i == kSpan ? SpanState::Ready : SpanState::NotIncluded));
    CHECK(spans[0].reasons.at(0) == "Inte med: ST2 och ST3 är inte ifyllda.");
    CHECK(spans[1].reasons.at(0) == "Inte med: ST3 är inte ifylld.");
    CHECK(spans[3].reasons.at(0) == "Inte med: ST6 är inte ifylld.");
    CHECK(!spans[0].input && spans[0].signature.empty());

    // En stolpe som saknar något nämns med vad.
    Scene s2;
    s2.poles[1].chainWeightKg[2].clear();
    const std::vector<PlannedSpan> p2 = s2.plan();
    CHECK(p2[kSpan].state == SpanState::NotIncluded);
    CHECK(p2[kSpan].reasons.at(0) == "Inte med: ST5 är inte ifylld.");
    CHECK(has(p2[kSpan].reasons, "ST5: Saknar kedjans vikt FAS3."));

    // Etiketten för en rad utan Stolpnr är "rad n".
    Scene s3;
    s3.after[3].pole.clear();
    s3.before[3].pole.clear();
    const std::vector<PlannedSpan> p3 = s3.plan();
    CHECK(p3[1].label == "ST3–rad 4");
    CHECK(p3[kSpan].label == "rad 4–ST5");
}

// Indatat i ett spann som är med: stolparna, linorna och anmärkningarna.
void testPlanSpansReady()
{
    Scene scene;
    const std::vector<PlannedSpan> spans = scene.plan();
    const PlannedSpan& span = spans.at(kSpan);
    CHECK(span.state == SpanState::Ready);
    CHECK(span.reasons.empty());
    CHECK(span.input.has_value());
    CHECK(!span.signature.empty());
    if (!span.input)
        return;
    const SpanInput& in = *span.input;
    CHECK(in.settings.mode == CalcMode::New);
    CHECK(in.settings.voltageKv == 420);
    CHECK(in.settings.bundle == Bundle::Triplex);
    CHECK(in.pole1.topHolderLengthM == 0.1 && in.pole1.topHolderWeightKg == 1);
    CHECK(in.pole2.topHolderLengthM == 0.1 && in.pole2.topHolderWeightKg == 1);
    CHECK(!in.pole1.sameSwingAsConductor);
    CHECK(near(in.settings.bundleHorizontalM, 0.3) && near(in.settings.bundleVerticalM, 0.52));
    CHECK(in.pole1.label == "ST4" && in.pole2.label == "ST5");
    CHECK(in.pole1.northM == 6500900 && in.pole1.eastM == 150040);
    CHECK(in.pole1.zFas2M == 100.5);
    CHECK(in.pole1.chain == Chain::Suspension);
    CHECK(in.pole1.phase1 == (Offset{-9, 0}) && in.pole1.phase3 == (Offset{9, 0}));
    CHECK(in.pole1.top1 && *in.pole1.top1 == (Offset{-4.4, 3.81}));
    CHECK(in.pole1.top2 && *in.pole1.top2 == (Offset{4.4, 3.81}));
    CHECK(in.pole1.chainLengthM == (std::array<double, 3>{2.5, 2.5, 2.5}));
    CHECK(in.pole1.chainWeightKg == (std::array<double, 3>{100, 100, 100}));
    CHECK(in.top1 && in.top2);

    // Ah, Av Fas1-3 och brytvinkeln som tabellen visar (två decimaler).
    CHECK(in.pole1.ahM == 350);
    CHECK(in.pole1.avM == (std::array<double, 3>{300, 310, 320}));
    CHECK(in.pole2.avM == (std::array<double, 3>{300, 300, 300}));
    const std::vector<std::optional<double>> angles = kalkyl::automode::breakAngles(scene.after);
    CHECK(angles[3].has_value() && angles[4].has_value());
    CHECK(near(in.pole1.breakAngleGon, *angles[3]) && near(in.pole2.breakAngleGon, *angles[4]));
    CHECK(near(in.pole1.breakAngleGon * 100, std::round(in.pole1.breakAngleGon * 100)));

    // Topplinan: ingen Av och ingen linhöjd ger förvalen med anmärkningar, i ordningen i 9.8.4.
    CHECK(in.pole1.topAvM == 310 && in.pole2.topAvM == 300);
    CHECK(span.notes.size() == 4 && span.shortNotes.size() == 4);
    if (span.notes.size() == 4 && span.shortNotes.size() == 4) {
        CHECK(span.notes[0] == "Linhöjd för mittfasen saknas i fliken Linhöjder. Förvalet 25,0 m används.");
        CHECK(span.shortNotes[0] == "Linhöjd fas 25,0 m (förval)");
        CHECK(span.notes[1] == "Linhöjd för topplinan saknas i fliken Linhöjder. Förvalet 25,0 m används.");
        CHECK(span.shortNotes[1] == "Linhöjd topp 25,0 m (förval)");
        CHECK(span.notes[2] == "Topplinans Av saknas för ST4. Av Fas2 används.");
        CHECK(span.shortNotes[2] == "Av topp = Av Fas2 (ST4)");
        CHECK(span.notes[3] == "Topplinans Av saknas för ST5. Av Fas2 används.");
    }
    CHECK(near(in.phase.windPressureNPerM2, 250) && near(in.top1->windPressureNPerM2, 250));

    // Med linhöjderna och topplinans Av ifyllda: rätt del, inga anmärkningar.
    Scene s2;
    s2.heights.spans[kalkyl::lineheight::spanKey(4, 5)] = SpanHeights{"20", "26.5", "28"};
    s2.heights.topAv[4] = "250";
    s2.heights.topAv[5] = "-12.5";
    const PlannedSpan r2 = s2.plan().at(kSpan);
    CHECK(r2.notes.empty() && r2.shortNotes.empty());
    CHECK(r2.input.has_value());
    if (r2.input) {
        CHECK(near(r2.input->phase.windPressureNPerM2, (500 + 6 * 1.5) * 0.5));
        CHECK(near(r2.input->top1->windPressureNPerM2, (500 + 6 * 3.0) * 0.5));
        CHECK(near(r2.input->top2->windPressureNPerM2, (500 + 6 * 3.0) * 0.5));
        CHECK(r2.input->pole1.topAvM == 250 && r2.input->pole2.topAvM == -12.5);
        CHECK(r2.input->pole1.avM[1] == 310);
    }

    // Bara linhöjden för toppen saknas: bara den anmärkningen om linhöjden.
    Scene s3;
    s3.heights.spans[kalkyl::lineheight::spanKey(4, 5)] = SpanHeights{"", "26.5", ""};
    s3.heights.topAv[4] = "250";
    s3.heights.topAv[5] = "250";
    const PlannedSpan r3 = s3.plan().at(kSpan);
    CHECK(r3.notes.size() == 1);
    CHECK(!r3.notes.empty() && r3.notes[0].find("topplinan") != std::string::npos);

    // Läget Excel: Av Fas2 för toppen utan anmärkning, också när topplinans Av finns.
    Scene s4;
    s4.settings.mode = CalcMode::Excel;
    s4.heights.spans[kalkyl::lineheight::spanKey(4, 5)] = SpanHeights{"", "25", "25"};
    s4.heights.topAv[4] = "250";
    const PlannedSpan r4 = s4.plan().at(kSpan);
    CHECK(r4.notes.empty());
    CHECK(r4.input.has_value());
    if (r4.input) {
        CHECK(r4.input->settings.mode == CalcMode::Excel);
        CHECK(r4.input->pole1.topAvM == 310 && r4.input->pole2.topAvM == 300);
    }
    CHECK(r4.signature != span.signature);

    // Topplina vänster för TOPP1 och höger för TOPP2.
    Scene s5;
    s5.lines.top2 = lineInput(70);
    const PlannedSpan r5 = s5.plan().at(kSpan);
    CHECK(r5.input && r5.input->top1 && r5.input->top2);
    if (r5.input && r5.input->top1 && r5.input->top2) {
        CHECK(r5.input->top1->stakingMall != r5.input->top2->stakingMall);
        CHECK(r5.input->top1->windPressureNPerM2 == r5.input->top2->windPressureNPerM2);
    }
    CHECK(in.top1->stakingMall == in.top2->stakingMall);

    // Ingen TOPP på stolparna: ingen topplina, ingen topplinehållare och inga topplinjeanmärkningar.
    Scene s6;
    for (StoredPole& p : s6.poles) {
        p.top1X = p.top1Z = p.top2X = p.top2Z = "";
        p.topHolderLengthM.clear();
    }
    const PlannedSpan r6 = s6.plan().at(kSpan);
    CHECK(r6.input.has_value());
    if (r6.input) {
        CHECK(!r6.input->top1 && !r6.input->top2);
        CHECK(!r6.input->pole1.top1 && !r6.input->pole2.top2);
    }
    CHECK(r6.notes.size() == 1);

    // Bara TOPP1 på båda stolparna: bara topplina vänster.
    Scene s7;
    for (StoredPole& p : s7.poles)
        p.top2X = p.top2Z = "";
    const PlannedSpan r7 = s7.plan().at(kSpan);
    CHECK(r7.input && r7.input->top1 && !r7.input->top2);
    CHECK(r7.input && !r7.input->pole1.top2 && r7.input->pole1.top1);

    // Faskonfigurationens avstånd: eget värde, annars arkets förval för konfigurationen.
    Scene s8;
    s8.settings.bundleHorizontalM = "0.4";
    s8.lines.bundle = Bundle::Duplex;
    const PlannedSpan r8 = s8.plan().at(kSpan);
    CHECK(r8.input && r8.input->settings.bundleHorizontalM == 0.4 && r8.input->settings.bundleVerticalM == 0);
    s8.settings.bundleHorizontalM.clear();
    CHECK(s8.plan().at(kSpan).input->settings.bundleHorizontalM == 0.225);
    s8.lines.bundle = Bundle::Simplex;
    CHECK(s8.plan().at(kSpan).input->settings.bundleHorizontalM == 0);
}

// SpanInfo (9.3): linornas namn och σ₀, linhöjden med sin källa, stolptyp och Koordinat Z mark finns i ett
// spann som kan räknas, och saknas annars. Namn, stolptyp och Z mark ändrar inte signaturen.
void testSpanInfo()
{
    Scene scene;
    scene.poles[0].poleType = "SV2J";
    scene.poles[1].poleType = "B1";
    scene.after[4].height = "152.5";
    const std::vector<PlannedSpan> spans = scene.plan();
    const PlannedSpan& span = spans.at(kSpan);
    CHECK(span.info.has_value());
    if (!span.info)
        return;
    const SpanInfo& info = *span.info;
    CHECK(info.phase.name == "Dotterel" && near(info.phase.tensionMpa, 50));
    CHECK(info.top1 && info.top1->name == "Dotterel" && near(info.top1->tensionMpa, 90));
    CHECK(info.top2 && info.top2->name == "Dotterel" && near(info.top2->tensionMpa, 90));
    CHECK(info.phase.height.text == "25.0" && info.phase.height.source == ValueSource::Default);
    CHECK(info.top1 && info.top1->height.text == "25.0" && info.top1->height.source == ValueSource::Default);
    CHECK(info.poles[0].poleType == "SV2J" && info.poles[1].poleType == "B1");
    CHECK(info.poles[0].groundZM && near(*info.poles[0].groundZM, 140));
    CHECK(info.poles[1].groundZM && near(*info.poles[1].groundZM, 152.5));
    CHECK(info.poles[0].breakAngleGon && near(*info.poles[0].breakAngleGon, span.input->pole1.breakAngleGon));

    // Signaturen är lika med och utan namn, stolptyp och Z mark.
    Scene plain;
    plain.after[3].height.clear();
    const PlannedSpan plainSpan = plain.plan().at(kSpan);
    CHECK(plainSpan.info && !plainSpan.info->poles[0].groundZM && plainSpan.info->poles[0].poleType.empty());
    CHECK(plainSpan.signature == span.signature);
    Scene renamed;
    renamed.lines.phase->conductor->name = "Annat namn";
    renamed.lines.top1->conductor->name = "Topp ett";
    CHECK(renamed.plan().at(kSpan).signature == span.signature);
    CHECK(renamed.plan().at(kSpan).info->phase.name == "Annat namn");
    CHECK(renamed.plan().at(kSpan).info->top1->name == "Topp ett");

    // Linhöjden: Linhöjder ger Linked, eget ger Manual, och toppen följer sin egen höjd.
    Scene linked;
    linked.heights.spans[kalkyl::lineheight::spanKey(4, 5)] = SpanHeights{"20", "26.5", "28"};
    const PlannedSpan l = linked.plan().at(kSpan);
    CHECK(l.info && l.info->phase.height.text == "26.5" && l.info->phase.height.source == ValueSource::Linked);
    CHECK(l.info && l.info->top1 && l.info->top1->height.text == "28" && l.info->top1->height.source == ValueSource::Linked);
    CHECK(l.info && l.info->top2 && l.info->top2->height.text == "28");
    StoredSpan own;
    own.key = kalkyl::lineheight::spanKey(4, 5);
    own.phaseHeightM = "22.5";
    linked.spans.push_back(own);
    const PlannedSpan m = linked.plan().at(kSpan);
    CHECK(m.info && m.info->phase.height.text == "22.5" && m.info->phase.height.source == ValueSource::Manual);
    CHECK(m.info && m.info->top1 && m.info->top1->height.source == ValueSource::Linked);

    // Topplina höger som en annan lina ger sitt eget namn och sin egen σ₀.
    Scene other;
    other.lines.top2 = lineInput(70);
    other.lines.top2->conductor->name = "Curlew";
    const PlannedSpan o = other.plan().at(kSpan);
    CHECK(o.info && o.info->top1 && o.info->top2 && o.info->top1->name == "Dotterel" && o.info->top2->name == "Curlew");
    CHECK(o.info && o.info->top2 && near(o.info->top2->tensionMpa, 70));

    // Utan topp på stolparna, eller bara TOPP1, finns bara de topplinor som räknas.
    Scene none;
    for (StoredPole& p : none.poles) {
        p.top1X = p.top1Z = p.top2X = p.top2Z = "";
        p.topHolderLengthM.clear();
    }
    const PlannedSpan n = none.plan().at(kSpan);
    CHECK(n.info && !n.info->top1 && !n.info->top2);
    Scene one;
    for (StoredPole& p : one.poles)
        p.top2X = p.top2Z = "";
    const PlannedSpan t = one.plan().at(kSpan);
    CHECK(t.info && t.info->top1 && !t.info->top2);

    // Utan indata (inte med eller kan inte räknas) finns ingen info.
    for (const PlannedSpan& s : spans)
        if (s.state != SpanState::Ready)
            CHECK(!s.info.has_value());
    Scene blocked;
    blocked.settings.voltageKv.clear();
    const PlannedSpan b = blocked.plan().at(kSpan);
    CHECK(b.state == SpanState::Blocked && !b.info.has_value() && !b.input.has_value());
}

// De länkade värdena: Av per fas ur Stolptabell efter eller eget, topplinans Av i ordningen
// kryssrutan, eget, Linhöjder och förvalet Av FAS2, linhöjderna eget, Linhöjder och 25,0 m, och hur
// planSpans använder dem (varje fas med sitt eget Av i båda lägena).
void testLinkedValues()
{
    const std::vector<PoleRow> after = afterRows();
    const PoleRow& st4 = after[3];   // Av 300, Av Fas2 310, Av Fas3 320, id 4

    // Av per fas och topplinans Av.
    StoredHeights heights;
    PoleValues v = poleValues(st4, nullptr, heights);
    CHECK(v.av[0] == (ShownValue{"300", ValueSource::Linked}));
    CHECK(v.av[1] == (ShownValue{"310", ValueSource::Linked}));
    CHECK(v.av[2] == (ShownValue{"320", ValueSource::Linked}));
    CHECK(v.topAv == (ShownValue{"310", ValueSource::Default}));
    heights.topAv[4] = "265.9";
    CHECK(poleValues(st4, nullptr, heights).topAv == (ShownValue{"265.9", ValueSource::Linked}));
    StoredPole own;
    own.rowId = 4;
    own.avM[0] = "250";
    own.topAvM = "280";
    v = poleValues(st4, &own, heights);
    CHECK(v.av[0] == (ShownValue{"250", ValueSource::Manual}));
    CHECK(v.av[1] == (ShownValue{"310", ValueSource::Linked}));
    CHECK(v.topAv == (ShownValue{"280", ValueSource::Manual}));
    own.topAvFromFas2 = true;
    own.avM[1] = "333";
    v = poleValues(st4, &own, heights);
    CHECK(v.topAv == (ShownValue{"333", ValueSource::Fas2}));
    PoleRow noAv3 = st4;
    noAv3.av3.clear();
    noAv3.av2.clear();
    v = poleValues(noAv3, nullptr, StoredHeights{});
    CHECK(v.av[2] == (ShownValue{"", ValueSource::Missing}));
    CHECK(v.topAv == (ShownValue{"", ValueSource::Missing}));

    // Linhöjderna.
    const auto key = kalkyl::lineheight::spanKey(4, 5);
    SpanValues h = spanValues(key, {}, StoredHeights{});
    CHECK(h.phaseHeight == (ShownValue{"25.0", ValueSource::Default}));
    CHECK(h.topHeight == (ShownValue{"25.0", ValueSource::Default}));
    StoredHeights linked;
    linked.spans[key] = SpanHeights{"10", "12.3", "22.63"};
    h = spanValues(key, {}, linked);
    CHECK(h.phaseHeight == (ShownValue{"12.3", ValueSource::Linked}));
    CHECK(h.topHeight == (ShownValue{"22.63", ValueSource::Linked}));
    const std::vector<StoredSpan> mine = {StoredSpan{key, "14", ""}};
    h = spanValues(key, mine, linked);
    CHECK(h.phaseHeight == (ShownValue{"14", ValueSource::Manual}));
    CHECK(h.topHeight == (ShownValue{"22.63", ValueSource::Linked}));
    CHECK(spanValues(kalkyl::lineheight::spanKey(5, 6), mine, linked).phaseHeight.source == ValueSource::Default);

    // Egna Av och kryssrutan gör posten icke-tom men stolpen tom i listan.
    StoredPole onlyAv;
    onlyAv.avM[2] = "1";
    CHECK(!isEmptyPole(onlyAv) && poleStatus(onlyAv).state == PoleState::Empty);
    StoredPole onlyFas2;
    onlyFas2.topAvFromFas2 = true;
    CHECK(!isEmptyPole(onlyFas2) && poleStatus(onlyFas2).state == PoleState::Empty);
    StoredSpan emptySpan{key, "", ""};
    CHECK(isEmptySpan(emptySpan) && !isEmptySpan(mine[0]));

    // keptSpans: bara spann mellan grannrader står kvar.
    const std::vector<StoredSpan> stored = {StoredSpan{key, "14", ""}, StoredSpan{kalkyl::lineheight::spanKey(4, 6), "1", ""}};
    CHECK((keptSpans(stored, after) == std::vector<StoredSpan>{stored[0]}));
    std::vector<PoleRow> without5 = after;
    without5.erase(without5.begin() + 4);
    CHECK((keptSpans(stored, without5) == std::vector<StoredSpan>{stored[1]}));

    // planSpans i läget Ny: varje fas sitt Av, egna värden och linhöjder, inga anmärkningar för dem.
    Scene s;
    s.poles[0].avM[0] = "305";
    s.poles[0].topAvM = "290";
    s.spans = {StoredSpan{key, "14", "26"}};
    PlannedSpan r = s.plan().at(kSpan);
    CHECK(r.input.has_value());
    if (r.input) {
        CHECK(r.input->pole1.avM == (std::array<double, 3>{305, 310, 320}));
        CHECK(r.input->pole1.topAvM == 290);
    }
    CHECK(r.notes.size() == 1 && r.notes[0] == "Topplinans Av saknas för ST5. Av Fas2 används.");
    const PlannedSpan linkedSpan = [&] {
        Scene t = s;
        t.spans.clear();
        t.heights.spans[key] = SpanHeights{"", "14", "26"};
        return t.plan().at(kSpan);
    }();
    CHECK(linkedSpan.signature == r.signature);   // samma tal ger samma beräkning, länkat eller eget

    // Kryssrutan Av FAS2: topplinans Av är Av FAS2 utan anmärkning.
    s.poles[0].topAvFromFas2 = true;
    s.poles[1].topAvFromFas2 = true;
    r = s.plan().at(kSpan);
    CHECK(r.input && r.input->pole1.topAvM == 310 && r.input->pole2.topAvM == 300);
    CHECK(r.notes.empty());

    // Läget Excel: varje fas har sitt eget Av, som arkets "per fas".
    s.settings.mode = CalcMode::Excel;
    r = s.plan().at(kSpan);
    CHECK(r.input.has_value());
    if (r.input) {
        CHECK(r.input->pole1.avM == (std::array<double, 3>{305, 310, 320}));
        CHECK(r.input->pole2.avM == (std::array<double, 3>{300, 300, 300}));
    }
    s.poles[0].avM[2] = "100";
    r = s.plan().at(kSpan);
    CHECK(r.input && r.input->pole1.avM == (std::array<double, 3>{305, 310, 100}));
}

// Stolptabellens modell (clash_sheet): raderna, cellernas text, länk och lås, kontrollen av inmatad
// text, skrivningen i posten med länkade Av och kopians text.
void testSheet()
{
    // Raderna i ordning och platsen för ett fält.
    const auto& rows = poleSheetRows();
    CHECK(rows.size() == 33);
    CHECK(rows.front().item == SheetItem::Status && rows.back().item == SheetItem::BreakAngle);
    CHECK(sheetRowOf(SheetItem::Status) == 0 && sheetRowOf(SheetItem::Chain) == 2);
    CHECK(rows[static_cast<std::size_t>(sheetRowOf(SheetItem::GeometryHeading))].kind == SheetKind::Heading);
    CHECK(rows[static_cast<std::size_t>(sheetRowOf(SheetItem::ChainLength2))].field == Field::ChainLength);
    CHECK(rows[static_cast<std::size_t>(sheetRowOf(SheetItem::Av3))].field == Field::Av);

    // Cellerna för en ifylld hängstolpe med Av ur ST4 (300, 310, 320).
    const std::vector<PoleRow> after = afterRows();
    StoredPole pole = filledPole(4);
    pole.chainLengthM[0] = "4.195";
    SheetPoleInfo info;
    info.status = poleStatus(pole);
    info.values = poleValues(after[3], &pole, StoredHeights{});
    info.ahM = 350;
    info.breakAngleGon = -9.8;
    const auto cell = [&](SheetItem item) { return sheetCell(item, pole, info); };
    CHECK(cell(SheetItem::Status).text == "Ifylld" && !cell(SheetItem::Status).enabled);
    CHECK(cell(SheetItem::Chain).text == "Häng");
    CHECK(cell(SheetItem::Phase1X).text == "-9" && cell(SheetItem::Top1Z).text == "3,81");
    CHECK(cell(SheetItem::ChainLength1).text == "4,195" && cell(SheetItem::ChainLength1).enabled);
    CHECK(cell(SheetItem::SameSwing).text == "false");
    CHECK(cell(SheetItem::Av2).text == "310" && cell(SheetItem::Av2).linked && !cell(SheetItem::Av2).dim);
    CHECK(cell(SheetItem::TopAv).text == "310" && !cell(SheetItem::TopAv).linked && cell(SheetItem::TopAv).dim);
    CHECK(cell(SheetItem::Ah).text == "350" && cell(SheetItem::BreakAngle).text == "-9,80");
    CHECK(cell(SheetItem::GeometryHeading).text.empty() && !cell(SheetItem::GeometryHeading).enabled);

    // Saknade fält räknas i statusen, och tooltipen har hela texten.
    StoredPole incomplete = filledPole(4);
    incomplete.chainWeightKg = {"", "", ""};
    info.status = poleStatus(incomplete);
    CHECK(sheetCell(SheetItem::Status, incomplete, info).text == "Saknar 3 fält");
    CHECK(sheetCell(SheetItem::Status, incomplete, info).toolTip ==
          "Saknar kedjans vikt FAS1, kedjans vikt FAS2 och kedjans vikt FAS3.");

    // Kryssrutan Av FAS2 låser topplinans Av och visar Av FAS2 länkat.
    pole.topAvFromFas2 = true;
    info.values = poleValues(after[3], &pole, StoredHeights{});
    CHECK(cell(SheetItem::TopAvFas2).text == "true");
    CHECK(cell(SheetItem::TopAv).text == "310" && cell(SheetItem::TopAv).linked && !cell(SheetItem::TopAv).enabled);

    // Spänn släcker kedjan, tillsatsvikten, hållaren, samma utslag och Av, men inte geometrin.
    pole.chain = Chain::Tension;
    CHECK(cell(SheetItem::Chain).text == "Spänn");
    for (SheetItem item : {SheetItem::ChainLength1, SheetItem::ChainWeight3, SheetItem::ExtraWeight, SheetItem::HolderLength,
                           SheetItem::SameSwing, SheetItem::Av1, SheetItem::TopAv, SheetItem::TopAvFas2})
        CHECK(!cell(item).enabled && !cell(item).linked);
    CHECK(cell(SheetItem::Phase3X).enabled && cell(SheetItem::PoleType).enabled);
    // Häng låser upp dem igen, men inte topplinans Av när kryssrutan Av FAS2 är ikryssad.
    CHECK(opensWithSuspension(SheetItem::ChainLength1, pole) && opensWithSuspension(SheetItem::Av1, pole));
    CHECK(!opensWithSuspension(SheetItem::TopAv, pole) && !opensWithSuspension(SheetItem::Ah, pole));
    CHECK(opensWithSuspension(SheetItem::TopAv, StoredPole{}));

    // Inmatad text för varje slag.
    CHECK(acceptSheetText(SheetItem::Phase1X, "-13,70") == std::optional<std::string>("-13.70"));
    CHECK(acceptSheetText(SheetItem::Phase1X, "") == std::optional<std::string>(""));
    CHECK(!acceptSheetText(SheetItem::Phase1X, "abc"));
    CHECK(!acceptSheetText(SheetItem::ChainLength1, "-1"));
    CHECK(acceptSheetText(SheetItem::Av1, "-1,5") == std::optional<std::string>("-1.5"));
    CHECK(acceptSheetText(SheetItem::PoleType, "  SV2J ") == std::optional<std::string>("SV2J"));
    CHECK(acceptSheetText(SheetItem::Chain, "spänn") == std::optional<std::string>("Spänn"));
    CHECK(acceptSheetText(SheetItem::Chain, "Spann") == std::optional<std::string>("Spänn"));
    CHECK(acceptSheetText(SheetItem::Chain, "") == std::optional<std::string>("Häng"));
    CHECK(!acceptSheetText(SheetItem::Chain, "Portal"));
    CHECK(acceptSheetText(SheetItem::SameSwing, "Ja") == std::optional<std::string>("true"));
    CHECK(acceptSheetText(SheetItem::SameSwing, "x") == std::optional<std::string>("true"));
    CHECK(acceptSheetText(SheetItem::SameSwing, "") == std::optional<std::string>("false"));
    CHECK(!acceptSheetText(SheetItem::SameSwing, "kanske"));
    CHECK(!acceptSheetText(SheetItem::Status, "Ifylld") && !acceptSheetText(SheetItem::GeometryHeading, "1"));

    // Skrivningen i posten: tal, kedja, kryssruta och Av som länkas när talet är det länkade.
    StoredPole target = filledPole(4);
    const PoleValues shown = poleValues(after[3], &target, StoredHeights{});
    CHECK(applySheetValue(target, SheetItem::ChainLength2, "4.085", shown) && target.chainLengthM[1] == "4.085");
    CHECK(!applySheetValue(target, SheetItem::ChainLength2, "4.085", shown));
    CHECK(applySheetValue(target, SheetItem::Chain, "Spänn", shown) && target.chain == Chain::Tension);
    CHECK(applySheetValue(target, SheetItem::SameSwing, "true", shown) && target.sameSwingAsConductor);
    CHECK(!applySheetValue(target, SheetItem::Av2, "310.0", shown) && target.avM[1].empty());
    CHECK(applySheetValue(target, SheetItem::Av2, "305", shown) && target.avM[1] == "305");
    CHECK(!applySheetValue(target, SheetItem::TopAv, "310", shown) && target.topAvM.empty());
    CHECK(applySheetValue(target, SheetItem::TopAv, "290", shown) && target.topAvM == "290");

    // ownValue: tomt, samma tal som länkat, eget och ett eget värde som skrivs om.
    CHECK(ownValue("", ShownValue{"310", ValueSource::Linked}).empty());
    CHECK(ownValue("310.00", ShownValue{"310", ValueSource::Linked}).empty());
    CHECK(ownValue("25", ShownValue{"25.0", ValueSource::Default}).empty());
    CHECK(ownValue("311", ShownValue{"310", ValueSource::Linked}) == "311");
    CHECK(ownValue("310", ShownValue{"310", ValueSource::Manual}) == "310");

    // Kopians text: kryssrutan som Ja eller tom, annars som den visas.
    const SheetRowDef& check = rows[static_cast<std::size_t>(sheetRowOf(SheetItem::SameSwing))];
    const SheetRowDef& number = rows[static_cast<std::size_t>(sheetRowOf(SheetItem::Phase1X))];
    CHECK(sheetCopyText(check, SheetCellView{"true"}) == "Ja" && sheetCopyText(check, SheetCellView{"false"}).empty());
    CHECK(sheetCopyText(number, SheetCellView{"-13,7"}) == "-13,7");
}

// Spänn: ingen kedja, ingen Ah, inget Av och ingen brytvinkel i indatat, och inga krav på dem.
void testPlanSpansTension()
{
    Scene scene;
    scene.poles[1].chain = Chain::Tension;
    scene.poles[1].chainLengthM = {};
    scene.poles[1].chainWeightKg = {};
    scene.poles[1].extraWeightKg = "20";
    scene.after[4].ah.clear();
    scene.after[4].av.clear();
    scene.after[4].av2.clear();
    scene.after[4].av3.clear();
    scene.after[5].north.clear();   // ST5 får ingen brytvinkel
    const PlannedSpan span = scene.plan().at(kSpan);
    CHECK(span.state == SpanState::Ready);
    if (!span.input)
        return;
    const PoleInput& p = span.input->pole2;
    CHECK(p.chain == Chain::Tension);
    CHECK(p.ahM == 0 && p.avM == (std::array<double, 3>{}) && p.breakAngleGon == 0);
    CHECK(p.chainLengthM == (std::array<double, 3>{}) && p.chainWeightKg == (std::array<double, 3>{}));
    CHECK(p.extraWeightKg == 0);
    CHECK(span.input->pole1.chain == Chain::Suspension && span.input->pole1.ahM == 350);
    // Ingen topplinehållare behövs när båda stolparna är Spänn.
    Scene s2;
    for (StoredPole& pole : s2.poles) {
        pole.chain = Chain::Tension;
        pole.chainLengthM = {};
        pole.chainWeightKg = {};
        pole.topHolderLengthM.clear();
        pole.topHolderWeightKg.clear();
    }
    s2.after[3].ah.clear();
    CHECK(s2.plan().at(kSpan).state == SpanState::Ready);
}

// Varje orsak i 9.8.3 en åt gången, och ordningen när flera finns.
void testPlanSpansBlocked()
{
    CHECK(reasonsAfter([](Scene&) {}).empty());
    CHECK(reasonsAfter([](Scene& s) { s.settings.voltageKv.clear(); }) ==
          std::vector<std::string>{"Välj spänningsnivå."});
    CHECK(reasonsAfter([](Scene& s) { s.lines.missing = {"Faslinan saknar aₙ i Dokumentation."}; }) ==
          std::vector<std::string>{"Faslinan saknar aₙ i Dokumentation."});
    CHECK(reasonsAfter([](Scene& s) { s.lines.bundle.reset(); }) ==
          std::vector<std::string>{"Konfiguration i Dokumentation ska vara Singel, Duplex eller Triplex."});
    // Utan N eller E saknas också grannarnas brytvinklar, så orsaken står först.
    const auto n4 = reasonsAfter([](Scene& s) { s.after[3].north.clear(); });
    CHECK(!n4.empty() && n4[0] == "ST4: Koordinat N eller E saknas i Stolptabell efter.");
    CHECK(has(n4, "ST4: Brytvinkel saknas (första eller sista stolpen, eller en granne utan koordinater)."));
    const auto e5 = reasonsAfter([](Scene& s) { s.after[4].east.clear(); });
    CHECK(!e5.empty() && e5[0] == "ST5: Koordinat N eller E saknas i Stolptabell efter.");
    CHECK(reasonsAfter([](Scene& s) { s.after[3].zFas2.clear(); }) ==
          std::vector<std::string>{"ST4: Koordinat Z FAS2 saknas i Stolptabell efter."});
    CHECK(reasonsAfter([](Scene& s) { s.after[4].zFas2.clear(); }) ==
          std::vector<std::string>{"ST5: Koordinat Z FAS2 saknas i Stolptabell efter."});
    CHECK(has(reasonsAfter([](Scene& s) {
                  s.after[4].north = s.after[3].north;
                  s.after[4].east = s.after[3].east;
              }),
              "ST4 och ST5 har samma koordinater."));
    CHECK(reasonsAfter([](Scene& s) { s.poles[1].top1X = s.poles[1].top1Z = ""; }) ==
          std::vector<std::string>{"TOPP1 är ifylld på ST4 men inte på ST5."});
    CHECK(reasonsAfter([](Scene& s) { s.poles[0].top2X = s.poles[0].top2Z = ""; }) ==
          std::vector<std::string>{"TOPP2 är ifylld på ST5 men inte på ST4."});
    CHECK(reasonsAfter([](Scene& s) { s.lines.top1.reset(); }) ==
          std::vector<std::string>{"TOPP1 är ifylld, men Topplina vänster saknas i Dokumentation."});
    CHECK(reasonsAfter([](Scene& s) { s.lines.top2.reset(); }) ==
          std::vector<std::string>{"TOPP2 är ifylld, men topplinan saknas i Dokumentation."});
    CHECK(reasonsAfter([](Scene& s) { s.after[2].north.clear(); }) ==
          std::vector<std::string>{
              "ST4: Brytvinkel saknas (första eller sista stolpen, eller en granne utan koordinater)."});
    CHECK(reasonsAfter([](Scene& s) { s.after[3].ah.clear(); }) ==
          std::vector<std::string>{"ST4: Ah saknas i Stolptabell efter."});
    CHECK(reasonsAfter([](Scene& s) { s.after[4].av.clear(); }) ==
          std::vector<std::string>{"ST5: Av Fas1 saknas i Stolptabell efter."});
    CHECK(reasonsAfter([](Scene& s) { s.after[3].av2.clear(); }) ==
          std::vector<std::string>{"ST4: Av Fas2 saknas i Stolptabell efter."});
    CHECK(reasonsAfter([](Scene& s) { s.after[3].av3.clear(); }) ==
          std::vector<std::string>{"ST4: Av Fas3 saknas i Stolptabell efter."});
    // Topplinehållaren saknas: stolpen är inte ifylld, så spannet är inte med.
    {
        Scene s;
        s.poles[0].topHolderWeightKg.clear();
        const PlannedSpan span = s.plan().at(kSpan);
        CHECK(span.state == SpanState::NotIncluded);
        CHECK(has(span.reasons, "ST4: Saknar topplinehållarens vikt."));
    }

    // Ett fel ur linberäkningen blir orsaken, och inget indata.
    Scene calc;
    calc.lines.phase->conductor.reset();
    const PlannedSpan blocked = calc.plan().at(kSpan);
    CHECK(blocked.state == SpanState::Blocked);
    CHECK(!blocked.reasons.empty() && !blocked.reasons[0].empty());
    CHECK(!blocked.input && blocked.signature.empty());
    CHECK(blocked.notes.empty());

    // Ordningen: spänning, Dokumentation, konfiguration, koordinater, Z, topp, brytvinkel, Ah/Av.
    Scene all;
    all.settings.voltageKv.clear();
    all.lines.missing = {"Dok."};
    all.lines.bundle.reset();
    all.after[3].north.clear();
    all.after[4].zFas2.clear();
    all.poles[1].top1X = all.poles[1].top1Z = "";
    const std::vector<std::string> why = all.plan().at(kSpan).reasons;
    const std::vector<std::string> expected = {
        "Välj spänningsnivå.",
        "Dok.",
        "Konfiguration i Dokumentation ska vara Singel, Duplex eller Triplex.",
        "ST4: Koordinat N eller E saknas i Stolptabell efter.",
        "ST5: Koordinat Z FAS2 saknas i Stolptabell efter.",
        "TOPP1 är ifylld på ST4 men inte på ST5.",
    };
    CHECK(why.size() >= expected.size());
    for (std::size_t i = 0; i < expected.size() && i < why.size(); ++i)
        CHECK(why[i] == expected[i]);

    // Ingen fas i Dokumentation utan egen text ger en egen.
    CHECK(!reasonsAfter([](Scene& s) { s.lines.phase.reset(); }).empty());
}

// Signaturen ändras av varje fält i SpanInput, också av sista decimalen, och är lika för lika indata.
void testSignature()
{
    Scene scene;
    const std::vector<PlannedSpan> spans = scene.plan();
    const SpanInput base = *spans.at(kSpan).input;
    const std::string sig = signatureOf(base);
    CHECK(sig == spans[kSpan].signature);
    CHECK(sig == signatureOf(SpanInput(base)));
    CHECK(scene.plan().at(kSpan).signature == sig);

    std::vector<std::pair<std::string, std::function<void(SpanInput&)>>> changes;
    const auto add = [&](const std::string& name, std::function<void(SpanInput&)> f) {
        changes.emplace_back(name, std::move(f));
    };
    const auto bump = [](double& v) { v = std::nextafter(v, v + 1.0); };

    add("mode", [](SpanInput& s) { s.settings.mode = CalcMode::Excel; });
    add("voltage", [&](SpanInput& s) { bump(s.settings.voltageKv); });
    add("bundle", [](SpanInput& s) { s.settings.bundle = Bundle::Duplex; });
    add("bundleH", [&](SpanInput& s) { bump(s.settings.bundleHorizontalM); });
    add("bundleV", [&](SpanInput& s) { bump(s.settings.bundleVerticalM); });
    add("gravity", [&](SpanInput& s) { bump(s.settings.gravity); });
    add("pi", [&](SpanInput& s) { bump(s.settings.pi); });
    for (int pole = 0; pole < 2; ++pole) {
        const auto sel = [pole](SpanInput& s) -> PoleInput& { return pole == 0 ? s.pole1 : s.pole2; };
        const std::string p = pole == 0 ? "p1." : "p2.";
        add(p + "label", [sel](SpanInput& s) { sel(s).label += "x"; });
        add(p + "north", [=](SpanInput& s) { bump(sel(s).northM); });
        add(p + "east", [=](SpanInput& s) { bump(sel(s).eastM); });
        add(p + "z", [=](SpanInput& s) { bump(sel(s).zFas2M); });
        add(p + "bisector", [=](SpanInput& s) { bump(sel(s).bisectorGon); });
        add(p + "break", [=](SpanInput& s) { bump(sel(s).breakAngleGon); });
        add(p + "ah", [=](SpanInput& s) { bump(sel(s).ahM); });
        add(p + "topAv", [=](SpanInput& s) { bump(sel(s).topAvM); });
        add(p + "chain", [sel](SpanInput& s) { sel(s).chain = Chain::Tension; });
        add(p + "extra", [=](SpanInput& s) { bump(sel(s).extraWeightKg); });
        add(p + "holderLength", [=](SpanInput& s) { bump(sel(s).topHolderLengthM); });
        add(p + "holderWeight", [=](SpanInput& s) { bump(sel(s).topHolderWeightKg); });
        add(p + "same", [sel](SpanInput& s) { sel(s).sameSwingAsConductor = true; });
        for (std::size_t i = 0; i < 3; ++i) {
            add(p + "av" + std::to_string(i), [=](SpanInput& s) { bump(sel(s).avM[i]); });
            add(p + "len" + std::to_string(i), [=](SpanInput& s) { bump(sel(s).chainLengthM[i]); });
            add(p + "wt" + std::to_string(i), [=](SpanInput& s) { bump(sel(s).chainWeightKg[i]); });
        }
        add(p + "p1x", [=](SpanInput& s) { bump(sel(s).phase1.xM); });
        add(p + "p1z", [=](SpanInput& s) { bump(sel(s).phase1.zM); });
        add(p + "p3x", [=](SpanInput& s) { bump(sel(s).phase3.xM); });
        add(p + "p3z", [=](SpanInput& s) { bump(sel(s).phase3.zM); });
        add(p + "t1x", [=](SpanInput& s) { bump(sel(s).top1->xM); });
        add(p + "t1z", [=](SpanInput& s) { bump(sel(s).top1->zM); });
        add(p + "t2x", [=](SpanInput& s) { bump(sel(s).top2->xM); });
        add(p + "t2z", [=](SpanInput& s) { bump(sel(s).top2->zM); });
        add(p + "t1off", [sel](SpanInput& s) { sel(s).top1.reset(); });
        add(p + "t2off", [sel](SpanInput& s) { sel(s).top2.reset(); });
    }
    const auto loadChanges = [&](const std::string& name, std::function<LineLoads*(SpanInput&)> get) {
        add(name + ".qe", [=](SpanInput& s) { bump(get(s)->selfWeightNPerM); });
        add(name + ".an", [=](SpanInput& s) { bump(get(s)->normalSpanM); });
        add(name + ".mall", [=](SpanInput& s) { bump(get(s)->stakingMall); });
        add(name + ".q", [=](SpanInput& s) { bump(get(s)->windPressureNPerM2); });
        for (std::size_t k : {std::size_t{0}, std::size_t{11}, std::size_t{22}}) {
            for (int stage = 0; stage < 2; ++stage) {
                const std::string at = name + (stage == 0 ? ".ei" : ".ep") + std::to_string(k) + ".";
                const auto cell = [=](SpanInput& s) -> CaseLoad& {
                    LineLoads* l = get(s);
                    return stage == 0 ? l->ei[k] : l->ep[k];
                };
                add(at + "ice", [=](SpanInput& s) { bump(cell(s).iceNPerM); });
                add(at + "wind", [=](SpanInput& s) { bump(cell(s).windNPerM); });
                add(at + "factor", [=](SpanInput& s) { cell(s).windFactor += 0.5; });
                add(at + "sag", [=](SpanInput& s) { bump(cell(s).sagM); });
                add(at + "force", [=](SpanInput& s) { bump(cell(s).forceN); });
                add(at + "mall", [=](SpanInput& s) { bump(cell(s).mall); });
            }
        }
    };
    loadChanges("phase", [](SpanInput& s) { return &s.phase; });
    loadChanges("top1", [](SpanInput& s) { return &*s.top1; });
    loadChanges("top2", [](SpanInput& s) { return &*s.top2; });
    add("top1off", [](SpanInput& s) { s.top1.reset(); });
    add("top2off", [](SpanInput& s) { s.top2.reset(); });

    std::set<std::string> seen;
    for (const auto& [name, change] : changes) {
        SpanInput changed = base;
        change(changed);
        const std::string other = signatureOf(changed);
        if (other == sig) {
            ++g_failures;
            std::cerr << "signaturen ändras inte av " << name << std::endl;
        }
        seen.insert(other);
    }
    CHECK(seen.size() > changes.size() / 2);
    CHECK(changes.size() > 150);

    // En etikett som flyttar tecken mellan fälten ger en annan text.
    SpanInput a = base;
    SpanInput b = base;
    a.pole1.label = "A;1";
    b.pole1.label = "A";
    b.pole2.label = "1;" + base.pole2.label;
    a.pole2.label = base.pole2.label;
    CHECK(signatureOf(a) != signatureOf(b));
}

// Tal med fältets regel: negativa bara för geometrin.
void testAcceptValue()
{
    CHECK(acceptValue(Field::PhaseX, "−1,5") == std::optional<std::string>("-1.5"));
    CHECK(acceptValue(Field::TopZ, "3,81") == std::optional<std::string>("3.81"));
    CHECK(!acceptValue(Field::ChainLength, "−1,5").has_value());
    CHECK(!acceptValue(Field::ChainWeight, "-0,1").has_value());
    CHECK(!acceptValue(Field::ExtraWeight, "-1").has_value());
    CHECK(!acceptValue(Field::HolderLength, "-1").has_value());
    CHECK(!acceptValue(Field::HolderWeight, "-1").has_value());
    CHECK(!acceptValue(Field::BundleDistance, "-1").has_value());
    CHECK(acceptValue(Field::ChainLength, "2,50") == std::optional<std::string>("2.50"));
    CHECK(acceptValue(Field::BundleDistance, "0.225") == std::optional<std::string>("0.225"));
    CHECK(!acceptValue(Field::PhaseX, "abc").has_value());
    CHECK(!acceptValue(Field::ChainLength, "1,5 m").has_value());
    CHECK(acceptValue(Field::PhaseX, "") == std::optional<std::string>(""));
    CHECK(acceptValue(Field::ChainLength, "  ") == std::optional<std::string>(""));
}

// Raderna som finns kvar: en raderad rad, en tömd rad och ett nytt Stolpnr (står kvar).
void testKeptPoles()
{
    std::vector<PoleRow> after = {row("A", 1, "1", "1"), PoleRow{}, row("C", 4, "3", "3"), row("D", 5, "4", "4")};
    after[1].id = 2;                 // tömd rad
    after[2].pole = "Nytt namn";     // nytt Stolpnr
    std::vector<StoredPole> stored;
    for (std::int64_t id : {1, 2, 3, 4, 5})
        stored.push_back(filledPole(id));
    const std::vector<StoredPole> kept = keptPoles(stored, after);
    CHECK(kept.size() == 3);
    if (kept.size() == 3) {
        CHECK(kept[0].rowId == 1);
        CHECK(kept[1].rowId == 4);
        CHECK(kept[2].rowId == 5);
    }
    CHECK(keptPoles({}, after).empty());
    CHECK(keptPoles(stored, {}).empty());
}

// SvK-tabellen: 24 typer i rullistans ordning, och B1 och C4R som i arket.
void testSvk()
{
    const std::vector<SvkGeometry>& table = svkGeometries();
    CHECK(table.size() == 24);
    if (table.size() != 24)
        return;
    const std::vector<std::string> names = {"A1", "A1X", "A2", "A3", "AV1", "AV1X", "AV2 H", "AV2 V",
                                            "AV2X H", "AV2X V", "B1", "B2", "B3", "BV2 H", "BV2 V",
                                            "HV3 H", "HV3 V", "BV4 H", "BV4 V", "HV5-1", "HV5-2", "SEKT",
                                            "STUBBE", "C4R"};
    for (std::size_t i = 0; i < 24; ++i)
        CHECK(table[i].name == names[i]);
    CHECK(table[10].phase1 == (Offset{-9, 0}) && table[10].phase3 == (Offset{9, 0}));
    CHECK(table[10].top1 == (Offset{-4.4, 3.81}) && table[10].top2 == (Offset{4.4, 3.81}));
    const SvkGeometry& c4r = table[23];
    CHECK(c4r.phase1 == (Offset{-10.7, 4.47}) && c4r.phase3 == (Offset{0, 9}));
    CHECK(c4r.top1 == (Offset{-7.5, 13.51}) && c4r.top2 == (Offset{0.5, 13.51}));
    const SvkGeometry& hv3 = table[15];
    CHECK(hv3.phase1 == (Offset{-10.7, 0}) && hv3.top2 == (Offset{10.1, 6.4}));
    // Varje typ ger en ifylld stolpe när den skrivs in i formuläret.
    for (const SvkGeometry& g : table) {
        CHECK(!g.name.empty());
        CHECK(g.phase1.zM >= 0 && g.top1.zM > 0 && g.top2.zM > 0);
    }
}

} // namespace

int main()
{
    testPoleStatus();
    testPoleList();
    testPlanSpansIncluded();
    testPlanSpansReady();
    testSpanInfo();
    testLinkedValues();
    testSheet();
    testPlanSpansTension();
    testPlanSpansBlocked();
    testSignature();
    testAcceptValue();
    testKeptPoles();
    testSvk();
    if (g_failures != 0) {
        std::cerr << g_failures << " misslyckade kontroller" << std::endl;
        return 1;
    }
    std::cout << "clash_input: alla tester gick igenom" << std::endl;
    return 0;
}
