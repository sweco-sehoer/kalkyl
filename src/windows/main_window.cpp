#include "main_window.h"

#include "about_dialog.h"
#include "clash_span_dialog.h"
#include "conductor_dialog.h"
#include "line_calc_dialog.h"
#include "line_calc_info_dialog.h"
#include "normal_span_dialog.h"
#include "pole_import_dialog.h"

#include "appearance/appearance.h"
#include "clashCalc/svk_geometry.h"
#include "res/lokal_islast_excel.h"
#include "res/lokal_islast_karta.h"
#include "res/sammanslagning_excel.h"
#include "lineCalc/line_calc.h"
#include "lineCalc/load_cases.h"
#include "tableText/table_text.h"
#include "platform/files.h"
#include "platform/system.h"
#include "poleMateSync/bodies.h"
#include "version/version.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace {

using kalkyl::projectdb::Stage;
using kalkyl::projectdb::Wire;

// Raderna i Dokumentation som väljer lina: Faslina, Topplina vänster och Topplina höger.
// Indexet är platsen i kConductorKeys. Raden Konfiguration har en fast rullista. Radernas
// plats i tabellen och i kByggPmRows hittas på nyckeln (defIndexForKey, shownRowOfKey).
constexpr std::string_view kConductorKeys[] = {kalkyl::projectdb::kPhaseConductorKey,
                                               kalkyl::projectdb::kTopLeftConductorKey,
                                               kalkyl::projectdb::kTopRightConductorKey};
// Nyckeln för raden Konfiguration.
constexpr const char* kConfigurationKey = "configuration";
// Platsen för Topplina höger i kConductorKeys. Den har valet "Samma" överst i rullistan:
// samma lina som Topplina vänster.
constexpr std::size_t kRightTopIndex = 2;
constexpr const char* kSameText = "Samma";
// Kolumnen Värde, där linans namn och värdena står. Referens står i kolumnen efter.
constexpr int kValueColumn = 1;
// Tooltipen på en normalspannsrad utan kopplad beräkning.
constexpr const char* kNsRowHint = "Högerklicka för att lägga till eller koppla en normalspannsberäkning";
// Tooltipen på en linberäkningsrad utan kopplad beräkning.
constexpr const char* kLcRowHint = "Högerklicka för att lägga till eller koppla en linberäkning";
// Kolumnen Mall och Högsta utnyttjandegrad i listan Linberäkning, där Fel och över gränsen är röda.
constexpr int kLcMallColumn = 7;
constexpr int kLcUtilColumn = 8;

// Radbrytning i texter. Skrivs som tecken så att ingen escape-sekvens behövs i källan.
const std::string kNl(1, char{10});

// Gruppernas bakgrundsfärger i Dokumentation, halvgenomskinliga så att de fungerar i ljust och mörkt läge.
const gfx::Color kTeal{30, 175, 165, 56};
const gfx::Color kBlue{60, 130, 210, 56};
const gfx::Color kGreen{70, 170, 90, 56};
const gfx::Color kAmber{220, 160, 40, 56};
const gfx::Color kPurple{150, 100, 210, 56};
const gfx::Color kRose{210, 90, 140, 56};

// Var en rad i Dokumentation visas. Both: alltid. Left: alltid, med sameLabel när topplinorna är samma.
// Right: bara när Topplina höger är en egen lina.
enum class Side { Both, Left, Right };

// Hur Värde matas in. Choice: rullista (linorna och konfigurationen, satta separat). Text: en
// vanlig textcell. Övriga är talfält där användaren bara skriver talet, och enheten visas efter
// talet (MPa, m, °C, N/m, Mall). Antalet decimaler följer det användaren skrivit.
enum class Unit { Choice, Text, Mpa, Meter, Celsius, NPerM, Mall };

// Lina och skede för de sex normalspannsraderna.
using Ns = std::pair<Wire, Stage>;

// En rad i Dokumentation: texten (och texten när topplinorna är samma), färgen, när den visas,
// hur värdet matas in, nyckeln i projektet (tom för beräkningsraderna, vars nyckel kommer ur
// ns eller lc), förvalet för Värde, lina och skede för normalspannsraderna (ns) och för
// linberäkningsraderna (lc). Raderna med Side::Both visas alltid.
struct ByggPmRowDef {
    const char* label;
    const char* sameLabel;
    const gfx::Color* color;
    Side side;
    Unit unit;
    const char* key;
    const char* value;
    std::optional<Ns> ns;
    std::optional<Ns> lc;
};

const ByggPmRowDef kByggPmRows[] = {
    {"Projektnamn", nullptr, &kTeal, Side::Both, Unit::Text, "project_name", "", std::nullopt, std::nullopt},
    {"Projektnummer", nullptr, &kTeal, Side::Both, Unit::Text, "project_number", "", std::nullopt, std::nullopt},
    {"Faslina", nullptr, &kBlue, Side::Both, Unit::Choice, "phase_conductor", "", std::nullopt, std::nullopt},
    {"Konfiguration", nullptr, &kBlue, Side::Both, Unit::Choice, "configuration", "Singel", std::nullopt, std::nullopt},
    {"Topplina vänster", nullptr, &kBlue, Side::Both, Unit::Choice, "top_conductor_left", "", std::nullopt, std::nullopt},
    {"Topplina höger", nullptr, &kBlue, Side::Both, Unit::Choice, "top_conductor_right", "Samma", std::nullopt, std::nullopt},
    {"Uppspänning fas", nullptr, &kGreen, Side::Both, Unit::Mpa, "tension_phase", "", std::nullopt, std::nullopt},
    {"Uppspänning topp vänster", "Uppspänning topp", &kGreen, Side::Left, Unit::Mpa, "tension_top_left", "", std::nullopt, std::nullopt},
    {"Uppspänning topp höger", nullptr, &kGreen, Side::Right, Unit::Mpa, "tension_top_right", "", std::nullopt, std::nullopt},
    {"Normalspann faslina", nullptr, &kGreen, Side::Both, Unit::Meter, "normal_span_phase", "", std::nullopt, std::nullopt},
    {"Normalspann topplina vänster", "Normalspann topplina", &kGreen, Side::Left, Unit::Meter, "normal_span_top_left", "", std::nullopt, std::nullopt},
    {"Normalspann topplina höger", nullptr, &kGreen, Side::Right, Unit::Meter, "normal_span_top_right", "", std::nullopt, std::nullopt},
    {"Max temp", nullptr, &kAmber, Side::Both, Unit::Celsius, "temp_max", "", std::nullopt, std::nullopt},
    {"Min temp", nullptr, &kAmber, Side::Both, Unit::Celsius, "temp_min", "", std::nullopt, std::nullopt},
    // Nyckeln är samma text som kalkyl::projectdb::kLocalIceDocKey. Tom som förval, också i ett nytt projekt.
    {"Lokal islast", nullptr, &kAmber, Side::Both, Unit::NPerM, "local_ice", "", std::nullopt, std::nullopt},
    // Beräkningarna: normalspannsberäkning och linberäkning i par. Först alla före ombyggnad
    // (lila), sedan alla efter ombyggnad (rosa). I varje del kommer faslinan först och sedan
    // topplinorna; med egen topplina höger kommer vänster-paret före höger-paret.
    {"Faslina normalspannsberäkning före ombyggnad", nullptr, &kPurple, Side::Both, Unit::Meter, nullptr, "", Ns{Wire::Phase, Stage::Before}, std::nullopt},
    {"Faslina linberäkning före ombyggnad", nullptr, &kPurple, Side::Both, Unit::Mall, nullptr, "", std::nullopt, Ns{Wire::Phase, Stage::Before}},
    {"Topplina vänster normalspannsberäkning före ombyggnad", "Topplinor normalspannsberäkning före ombyggnad", &kPurple, Side::Left, Unit::Meter, nullptr, "", Ns{Wire::TopLeft, Stage::Before}, std::nullopt},
    {"Topplina vänster linberäkning före ombyggnad", "Topplinor linberäkning före ombyggnad", &kPurple, Side::Left, Unit::Mall, nullptr, "", std::nullopt, Ns{Wire::TopLeft, Stage::Before}},
    {"Topplina höger normalspannsberäkning före ombyggnad", nullptr, &kPurple, Side::Right, Unit::Meter, nullptr, "", Ns{Wire::TopRight, Stage::Before}, std::nullopt},
    {"Topplina höger linberäkning före ombyggnad", nullptr, &kPurple, Side::Right, Unit::Mall, nullptr, "", std::nullopt, Ns{Wire::TopRight, Stage::Before}},
    {"Faslina normalspannsberäkning efter ombyggnad", nullptr, &kRose, Side::Both, Unit::Meter, nullptr, "", Ns{Wire::Phase, Stage::After}, std::nullopt},
    {"Faslina linberäkning efter ombyggnad", nullptr, &kRose, Side::Both, Unit::Mall, nullptr, "", std::nullopt, Ns{Wire::Phase, Stage::After}},
    {"Topplina vänster normalspannsberäkning efter ombyggnad", "Topplinor normalspannsberäkning efter ombyggnad", &kRose, Side::Left, Unit::Meter, nullptr, "", Ns{Wire::TopLeft, Stage::After}, std::nullopt},
    {"Topplina vänster linberäkning efter ombyggnad", "Topplinor linberäkning efter ombyggnad", &kRose, Side::Left, Unit::Mall, nullptr, "", std::nullopt, Ns{Wire::TopLeft, Stage::After}},
    {"Topplina höger normalspannsberäkning efter ombyggnad", nullptr, &kRose, Side::Right, Unit::Meter, nullptr, "", Ns{Wire::TopRight, Stage::After}, std::nullopt},
    {"Topplina höger linberäkning efter ombyggnad", nullptr, &kRose, Side::Right, Unit::Mall, nullptr, "", std::nullopt, Ns{Wire::TopRight, Stage::After}},
};

constexpr std::size_t kRowCount = std::size(kByggPmRows);

// Dokumentationens förval i ett nytt projekt: nyckel, värde och om värdet är en lina ur
// linregistret. Topplina höger står kvar på förvalet Samma, så topplinan har en rad per uppgift.
struct NewProjectDefault {
    const char* key;
    const char* value;
    bool conductor;
};

constexpr NewProjectDefault kNewProjectDefaults[] = {
    {"phase_conductor", "593 mm² FeAl CURLEW", true},
    {"configuration", "Triplex", false},
    {"top_conductor_left", "241 mm² FeAl ATLE", true},
    {"tension_phase", "60", false},
    {"tension_top_left", "90", false},
    {"temp_max", "50", false},
    {"temp_min", "-50", false},
};

// Radens nyckel i projektet: den fasta nyckeln, eller normalspanns- eller linberäkningsnyckeln
// ur lina och skede.
std::string rowKey(const ByggPmRowDef& d)
{
    if (d.ns)
        return kalkyl::projectdb::normalSpanDocKey(d.ns->first, d.ns->second);
    if (d.lc)
        return kalkyl::projectdb::lineCalcDocKey(d.lc->first, d.lc->second);
    return d.key;
}

// Platsen i kByggPmRows för nyckeln key, eller kRowCount när ingen rad har den.
std::size_t defIndexForKey(const std::string& key)
{
    for (std::size_t i = 0; i < kRowCount; ++i)
        if (rowKey(kByggPmRows[i]) == key)
            return i;
    return kRowCount;
}

// Platsen i kByggPmRows för Topplina höger. Dess värde avgör läget.
std::size_t rightTopDef()
{
    return defIndexForKey(std::string(kConductorKeys[kRightTopIndex]));
}

// Radens plats i tabellen för nyckeln key, när den visas, annars -1. shown är tabellens rader
// som platser i kByggPmRows.
int shownRowOfKey(const std::vector<std::size_t>& shown, const std::string& key)
{
    const std::size_t def = defIndexForKey(key);
    for (std::size_t r = 0; r < shown.size(); ++r)
        if (shown[r] == def)
            return static_cast<int>(r);
    return -1;
}

// Textcellen för en enhet av typen Text: vanlig text, tomt tillåtet. readOnly låser cellen.
glaze::DataGrid::EditorSpec textEditor(bool readOnly)
{
    glaze::DataGrid::EditorSpec spec;
    spec.editor = glaze::DataGrid::Editor::Text;
    spec.readOnly = readOnly;
    return spec;
}

// Talfältet för en enhet: enheten som suffix efter talet, tomt tillåtet och decimalerna i den
// kortaste formen (100 visas som 100, 100,123 som 100,123). dash ger "-" för ett tomt värde.
// readOnly låser cellen men ritar den som ett talfält.
glaze::DataGrid::EditorSpec numberEditor(Unit unit, bool dash, bool readOnly)
{
    glaze::DataGrid::EditorSpec spec;
    spec.editor = glaze::DataGrid::Editor::Number;
    spec.allowEmpty = true;
    spec.readOnly = readOnly;
    if (dash)
        spec.emptyText = "-";
    switch (unit) {
    case Unit::Mpa:     spec.suffix = " MPa"; break;
    case Unit::Meter:   spec.suffix = " m"; break;
    case Unit::Celsius: spec.suffix = " °C"; break;
    case Unit::NPerM:   spec.suffix = " N/m"; break;
    case Unit::Mall:   spec.suffix = " Mall"; break;
    default:            break;
    }
    return spec;
}

// Kopian i listan med samma namn (utan hänsyn till ASCII-versaler), eller nullptr.
const kalkyl::conductor::Conductor* findConductor(const std::vector<kalkyl::conductor::Conductor>& list,
                                                  const std::string& name)
{
    for (const auto& c : list)
        if (kalkyl::conductor::sameConductorName(c.name, name))
            return &c;
    return nullptr;
}

// Klockslaget nu som hh:mm, för texterna i sparpanelen.
std::string clockText()
{
    const std::time_t now = std::time(nullptr);
    const std::tm* local = std::localtime(&now);
    char buffer[16] = {};
    if (local)
        std::snprintf(buffer, sizeof buffer, "%02d:%02d", local->tm_hour, local->tm_min);
    return buffer;
}

// Texten för en stolpe i en rubrik: "–" när den är tom.
std::string poleText(const std::string& pole)
{
    return pole.empty() ? std::string("–") : pole;
}

// Första och sista stolpens Stpnr, ur resultatet när det finns. Saknas resultatet för en
// automatisk beräkning är det sträckans Stolpplatser, annars stolparnas.
std::pair<std::string, std::string> polesOf(const kalkyl::projectdb::NormalSpan& ns,
                                            const kalkyl::ancalc::SpanCalculation& calc)
{
    if (calc.result)
        return {calc.result->fromPole, calc.result->toPole};
    if (ns.automatic)
        return {ns.automatic->range.fromPole, ns.automatic->range.toPole};
    std::string from, to;
    for (const auto& p : ns.poles) {
        if (p.pole.empty())
            continue;
        if (from.empty())
            from = p.pole;
        to = p.pole;
    }
    return {from, to};
}

// "ST0252 – ST0532", med "–" för en tom stolpe.
std::string rangeText(const kalkyl::projectdb::NormalSpan& ns, const kalkyl::ancalc::SpanCalculation& calc)
{
    const auto poles = polesOf(ns, calc);
    return poleText(poles.first) + " – " + poleText(poles.second);
}

// Det första felet i beräkningen (med rad när den finns), eller tomt när den saknar fel.
std::string firstError(const kalkyl::ancalc::SpanCalculation& calc)
{
    for (const auto& issue : calc.issues) {
        if (issue.kind != kalkyl::ancalc::IssueKind::Error)
            continue;
        if (issue.poleIndex >= 0)
            return "rad " + std::to_string(issue.poleIndex + 1) + ", " + issue.message;
        return issue.message;
    }
    return {};
}

// Det första felet i en automatisk beräkning: "ST0105: Spannlängd saknas.", eller "rad 3: …"
// när stolpen saknar Stpnr. Ett fel utan stolpe (sträckans eget) visas som det är.
std::string autoErrorText(const kalkyl::projectdb::NormalSpan& ns, const kalkyl::ancalc::SpanCalculation& calc)
{
    for (const auto& issue : calc.issues) {
        if (issue.kind != kalkyl::ancalc::IssueKind::Error)
            continue;
        if (issue.poleIndex < 0)
            return issue.message;
        const auto index = static_cast<std::size_t>(issue.poleIndex);
        if (index < ns.poles.size() && !ns.poles[index].pole.empty())
            return ns.poles[index].pole + ": " + issue.message;
        return "rad " + std::to_string(issue.poleIndex + 1) + ": " + issue.message;
    }
    return {};
}

// Radens ton: färgen med alfa 64 på jämna och 52 på udda rader, så att raderna är lätta att följa.
// Används av Dokumentation och listorna i flikarna Normalspann och Linberäkning.
gfx::Color rowTone(gfx::Color color, std::size_t index)
{
    color.a = (index % 2 == 0) ? 64 : 52;
    return color;
}

// Tonen på en rad i flikarna Normalspann och Linberäkning: gul för en vanlig beräkning, och för en
// automatisk skedets färg, lila för före och rosa för efter.
gfx::Color calcTone(const std::optional<kalkyl::projectdb::AutoOrigin>& automatic, std::size_t index)
{
    if (!automatic)
        return rowTone(kAmber, index);
    return rowTone(automatic->stage == kalkyl::projectdb::Stage::Before ? kPurple : kRose, index);
}

// Upplysningens text, med lastfallet först när den gäller ett lastfall ("Lastfall 4: ...").
std::string issueText(const kalkyl::linecalc::LineIssue& issue)
{
    if (issue.caseId > 0)
        return "Lastfall " + std::to_string(issue.caseId) + ": " + issue.message;
    return issue.message;
}

// Första upplysningen av slaget kind, med " (och n till)" när fler av samma slag finns.
// Tomt svar när ingen finns.
std::string firstIssueOf(const kalkyl::linecalc::LineCalculation& calc, kalkyl::linecalc::LineIssueKind kind)
{
    std::string first;
    int count = 0;
    for (const auto& issue : calc.issues) {
        if (issue.kind != kind)
            continue;
        if (count == 0)
            first = issueText(issue);
        ++count;
    }
    if (count > 1)
        first += " (och " + std::to_string(count - 1) + " till)";
    return first;
}

// Sant när beräkningen saknar resultat på grund av ett fel (inte bara saknade indata).
bool hasLineError(const kalkyl::linecalc::LineCalculation& calc)
{
    return !calc.result && !firstIssueOf(calc, kalkyl::linecalc::LineIssueKind::Error).empty();
}

// Stakningsmallen som heltal, eller "–" utan resultat.
std::string mallText(const kalkyl::linecalc::LineCalculation& calc)
{
    if (!calc.result)
        return "–";
    return kalkyl::tabletext::formatDecimal(std::round(calc.result->stakingMall), 0, '.');
}

// Talet i kortaste form med decimalkomma och riktigt minustecken, t.ex. "−50".
std::string shortNumber(double v)
{
    std::string text = kalkyl::tabletext::formatDecimal(v, -1, ',');
    if (!text.empty() && text[0] == '-')
        text.replace(0, 1, "−");
    return text;
}

// Lastfallen vars utnyttjandegrad är över gränsen, t.ex. "4, 5". Tomt när inget är över.
std::string overCases(const kalkyl::linecalc::LineResult& r)
{
    std::string text;
    for (const auto& c : r.cases) {
        if (!c.overUtilization)
            continue;
        if (!text.empty())
            text += ", ";
        text += std::to_string(c.id);
    }
    return text;
}

// Högsta utnyttjandegraden som heltal och lastfallen som visar samma värde, t.ex. "40 (4, 5)".
// "–" utan resultat eller utan brottlast.
std::string utilizationText(const kalkyl::linecalc::LineCalculation& calc)
{
    if (!calc.result)
        return "–";
    double best = 0;
    bool any = false;
    for (const auto& c : calc.result->cases) {
        if (c.utilizationPercent && (!any || *c.utilizationPercent > best)) {
            best = *c.utilizationPercent;
            any = true;
        }
    }
    if (!any)
        return "–";
    const double shown = std::round(best);
    std::string ids;
    for (const auto& c : calc.result->cases) {
        if (c.utilizationPercent && std::round(*c.utilizationPercent) == shown)
            ids += (ids.empty() ? "" : ", ") + std::to_string(c.id);
    }
    return kalkyl::tabletext::formatDecimal(shown, 0, '.') + " (" + ids + ")";
}

// Linans namn i listor och tooltips: "(utan namn)" för lindata utan lina, "–" utan lindata.
std::string conductorText(const kalkyl::linecalc::LineInput& input)
{
    if (!input.conductor)
        return "–";
    return input.conductor->name.empty() ? std::string("(utan namn)") : input.conductor->name;
}

// aₙ i en decimal, eller "–" när det saknas.
std::string spanText(const kalkyl::linecalc::LineInput& input)
{
    return input.normalSpanM ? kalkyl::tabletext::formatDecimal(*input.normalSpanM, 1, ',') : std::string("–");
}

// σ₀ i kortaste form, eller "–" när det saknas.
std::string tensionText(const kalkyl::linecalc::LineInput& input)
{
    return input.tensionMpa ? shortNumber(*input.tensionMpa) : std::string("–");
}

// Filtret i vyn ur systemdatabasens val. Rullistans post 0 är Förändrade ±2 och post 1 är Alla.
kalkyl::poleview::Filter viewFilterOf(kalkyl::systemdb::AfterFilter filter)
{
    return filter == kalkyl::systemdb::AfterFilter::All ? kalkyl::poleview::Filter::All
                                                        : kalkyl::poleview::Filter::Changed;
}

// Systemdatabasens val ur filtret i vyn.
kalkyl::systemdb::AfterFilter sysFilterOf(kalkyl::poleview::Filter filter)
{
    return filter == kalkyl::poleview::Filter::All ? kalkyl::systemdb::AfterFilter::All
                                                   : kalkyl::systemdb::AfterFilter::Changed;
}

// Filtrets post i rullistan efterFilterDrop: 0 är Förändrade ±2 och 1 är Alla.
int dropIndexOf(kalkyl::poleview::Filter filter)
{
    return filter == kalkyl::poleview::Filter::All ? 1 : 0;
}

// Filtret för en post i rullistan efterFilterDrop.
kalkyl::poleview::Filter filterOfDropIndex(int index)
{
    return index == 1 ? kalkyl::poleview::Filter::All : kalkyl::poleview::Filter::Changed;
}

} // namespace

// Anger systemdatabasen och projektet som fönstret visar.
// Objekten ägs av main och måste leva längre än fönstret.
void MainWindow::setContext(kalkyl::systemdb::SystemDb& sys, kalkyl::projectdb::ProjectDb& project)
{
    sys_ = &sys;
    project_ = &project;
}

// Svarar hur fönstret stängdes, så att main vet om väljaren ska visas igen.
// Krysset ger Exit, eftersom outcome_ då aldrig ändrats.
MainWindow::Outcome MainWindow::outcome() const
{
    return outcome_;
}

// Sant när projektet är öppnat skrivskyddat. Då är alla ändringar spärrade.
bool MainWindow::readOnly() const
{
    return project_->access() == kalkyl::projectdb::Access::ReadOnly;
}

// Startlogik, körs när fönstret laddas (aldrig i konstruktorn).
// Sätter utseendet, statusraden och menyerna, läser projektets uppgifter och startar den
// automatiska sparningen.
void MainWindow::onLoad(glaze::Widget*, glaze::EventArgs&)
{
    kalkyl::appearance::apply(*this, *sys_);
    kalkyl::appearance::syncButton(themeBtn, themeMode());

    statusBar.setPanelText(0, project_->path());
    statusBar.addPanel("");
    savePanel_ = statusBar.panelCount() - 1;
    statusBar.addPanel("");
    gridStatusPanel_ = statusBar.panelCount() - 1;
    if (readOnly()) {
        const auto& lock = project_->lockedBy();
        statusBar.addPanel(lock ? "Skrivskyddat – öppnat av " + lock->user + " på " + lock->computer
                                : std::string("Skrivskyddat"));
    }
    if (!sys_->isPersistent())
        statusBar.addPanel("Inställningar sparas inte");

    menuBar.setHandler({"Arkiv", "Spara"}, [this] { saveClicked(); });
    menuBar.setHandler({"Arkiv", "Stäng projekt"}, [this] { closeProjectClicked(); });
    menuBar.setHandler({"Arkiv", "Avsluta"}, [this] { exitClicked(); });
    menuBar.setHandler({"Inställningar", "Lindata…"}, [this] { lindataClicked(); });
    menuBar.setHandler({"Hjälp", "Om Kalkyl"}, [this] { aboutClicked(); });
    if (readOnly())
        menuBar.setItemEnabled({"Arkiv", "Spara"}, false);

    // Valen i Automatisk sparning, i samma ordning som kAutosaveChoices.
    static constexpr const char* kAutosaveLabels[] = {"Av", "1 minut", "5 minuter", "10 minuter",
                                                      "15 minuter", "30 minuter"};
    static_assert(std::size(kAutosaveLabels) == std::size(kalkyl::systemdb::kAutosaveChoices));
    autosaveMinutes_ = sys_->autosaveMinutes();
    for (std::size_t i = 0; i < std::size(kAutosaveLabels); ++i) {
        const int minutes = kalkyl::systemdb::kAutosaveChoices[i];
        menuBar.setHandler({"Inställningar", "Automatisk sparning", kAutosaveLabels[i]},
                           [this, minutes] { autosaveChosen(minutes); });
        menuBar.setItemChecked({"Inställningar", "Automatisk sparning", kAutosaveLabels[i]},
                               minutes == autosaveMinutes_);
    }

    // Ett nytt projekt får förvalen och sparas direkt, så att filen har dem från början.
    const bool defaults = project_->created() && !readOnly();
    if (defaults)
        applyNewProjectDefaults();

    loadProjectData();
    rebuildByggPm();

    // Stolptabellerna, med PoleGrid och en värd för varje, och pekarna till panelerna.
    beforeHost_ = std::make_unique<PoleHost>(*this, Stage::Before);
    afterHost_ = std::make_unique<PoleHost>(*this, Stage::After);
    beforeGrid_ = std::make_unique<kalkyl::polegrid::PoleGrid>(
        *this, stolpGrid, *beforeHost_, std::string(kalkyl::projectdb::poleTableName(Stage::Before)));
    afterGrid_ = std::make_unique<kalkyl::polegrid::PoleGrid>(
        *this, efterGrid, *afterHost_, std::string(kalkyl::projectdb::poleTableName(Stage::After)),
        kalkyl::poletable::afterColumns());
    beforePanel_.check = &stolpAutoChk;
    beforePanel_.names = {&stolpFasLbl, &stolpToppVLbl, &stolpToppHLbl};
    beforePanel_.drops = {&stolpFasFran, &stolpFasTill, &stolpToppVFran, &stolpToppVTill, &stolpToppHFran, &stolpToppHTill};
    beforePanel_.status = {&stolpFasStatus, &stolpToppVStatus, &stolpToppHStatus};
    afterPanel_.check = &efterAutoChk;
    afterPanel_.names = {&efterFasLbl, &efterToppVLbl, &efterToppHLbl};
    afterPanel_.drops = {&efterFasFran, &efterFasTill, &efterToppVFran, &efterToppVTill, &efterToppHFran, &efterToppHTill};
    afterPanel_.status = {&efterFasStatus, &efterToppVStatus, &efterToppHStatus};

    // Stolptabell efter jämförs med före, och filtret är det sparade valet. Rullistan och
    // knappen släcks inte skrivskyddat, eftersom de bara ändrar visningen.
    afterGrid_->setComparesWithBefore(true);
    afterGrid_->setRowIds(true);
    applyAfterFilter(viewFilterOf(sys_->afterFilter()), false, false);

    // Skrivskyddat: rutorna, rullistorna och knapparna släcks, och tabellerna låses.
    if (readOnly()) {
        beforeGrid_->setReadOnly(true);
        afterGrid_->setReadOnly(true);
        linBlad.setReadOnly(true);
        for (AutoPanel* panel : {&beforePanel_, &afterPanel_}) {
            panel->check->disable();
            for (glaze::Dropdown* drop : panel->drops)
                drop->disable();
        }
        stolpImportBtn.disable();
        efterKopieraBtn.disable();
        efterSomForeBtn.disable();
    }

    loadPoleTables();
    refreshAutomatic();
    updateTitle();
    restartAutosave();
    if (defaults && project_->isModified())
        startSave(SaveKind::Auto);
    startPoleMate();
}

// Skriver förvalen i ett nytt projekt. Linorna kopieras ur linregistret med setDocConductor,
// övriga värden skrivs med setDocValue. Saknas en lina i registret hoppas den över.
void MainWindow::applyNewProjectDefaults()
{
    const auto registry = sys_->conductors();
    if (!registry)
        gfx::log("Linregistret kunde inte läsas för förvalen: %s", registry.error().detail.c_str());
    for (const auto& d : kNewProjectDefaults) {
        kalkyl::core::Result<void> saved;
        if (d.conductor) {
            const auto* chosen = registry ? findConductor(registry.value(), d.value) : nullptr;
            if (!chosen) {
                gfx::log("Förvalet %s finns inte i linregistret.", d.value);
                continue;
            }
            saved = kalkyl::projectdb::setDocConductor(*project_, d.key, *chosen);
        } else {
            saved = kalkyl::projectdb::setDocValue(*project_, {d.key, d.value, ""});
        }
        if (!saved)
            gfx::log("Förvalet %s kunde inte sparas: %s", d.key, saved.error().detail.c_str());
    }
}

// Läser båda stolptabellerna och inställningarna för automatiskt läge ur projektet. Ett fel
// loggas och ger en meddelanderuta, och tabellen blir tom med automatiskt läge av.
void MainWindow::loadPoleTables()
{
    for (const Stage stage : {Stage::Before, Stage::After}) {
        const std::string table(kalkyl::projectdb::poleTableName(stage));
        auto rows = kalkyl::projectdb::poles(*project_, stage);
        auto settings = kalkyl::projectdb::autoSettings(*project_, stage);
        if (!rows || !settings) {
            const auto& error = !rows ? rows.error() : settings.error();
            gfx::log("%s kunde inte läsas: %s", table.c_str(), error.detail.c_str());
            glaze::messageBox(*this, table + " kunde inte läsas." + kNl + error.message, "Kalkyl",
                              glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
            poleGridOf(stage).setRows({});
            settingsOf(stage) = {};
            continue;
        }
        poleGridOf(stage).setRows(std::move(rows.value()));
        settingsOf(stage) = settings.value();
    }
}

// Sparar hela tabellen för skedet i projektets arbetskopia. Vid fel loggas det och en ruta
// visas. Svarar om det lyckades.
bool MainWindow::savePoles(Stage stage, const std::vector<kalkyl::poletable::PoleRow>& rows)
{
    const auto saved = kalkyl::projectdb::setPoles(*project_, stage, rows);
    if (!saved) {
        const std::string table(kalkyl::projectdb::poleTableName(stage));
        gfx::log("%s kunde inte sparas: %s", table.c_str(), saved.error().detail.c_str());
        glaze::messageBox(*this, table + " kunde inte sparas." + kNl + saved.error().message, "Kalkyl",
                          glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
        return false;
    }
    updateTitle();
    notifyPoleMate();
    return true;
}

// Tabellens rader som de står i projektet. Vid fel loggas det och listan är tom.
std::vector<kalkyl::poletable::PoleRow> MainWindow::reloadPoles(Stage stage)
{
    auto rows = kalkyl::projectdb::poles(*project_, stage);
    if (!rows) {
        gfx::log("%s kunde inte läsas: %s", std::string(kalkyl::projectdb::poleTableName(stage)).c_str(),
                 rows.error().detail.c_str());
        return {};
    }
    return std::move(rows.value());
}

// Stolptabellernas händelser går vidare till PoleGrid, som äger redigeringen, Excel-markeringen,
// papperskorgen och snabbmenyn. Stolptabell före först: en cell sparades.
void MainWindow::stolpGridCommitted(glaze::Widget*, glaze::CellChangeArgs& e)
{
    if (beforeGrid_)
        beforeGrid_->committed(e);
}

// Stolptabell före: ett klick i en cell, till exempel på papperskorgen, går till PoleGrid.
// Före onLoad finns ingen PoleGrid, och då händer ingenting.
void MainWindow::stolpGridCellClicked(glaze::Widget*, glaze::CellClickArgs& e)
{
    if (beforeGrid_)
        beforeGrid_->cellClicked(e);
}

// Stolptabell före: tangenterna för Excel-markeringen och urklippet (Shift, Ctrl+C, X, V, A och
// Delete) går till PoleGrid.
void MainWindow::stolpGridKeyDown(glaze::Widget*, glaze::KeyArgs& e)
{
    if (beforeGrid_)
        beforeGrid_->keyDown(e);
}

// Stolptabell före: Shift+klick utökar markeringen i PoleGrid.
// Musknappen släpps efter klicket, så att tabellen redan har flyttat den aktuella cellen.
void MainWindow::stolpGridMouseUp(glaze::Widget*, glaze::MouseArgs& e)
{
    if (beforeGrid_)
        beforeGrid_->mouseUp(e);
}

// Stolptabell före: snabbmenyn med urklipp, Infoga rad ovanför, Radera rader… och undermenyn
// Sträcka byggs av PoleGrid och värden.
void MainWindow::stolpGridContextMenu(glaze::Widget*, glaze::ContextMenuArgs& e)
{
    if (beforeGrid_)
        beforeGrid_->contextMenu(e);
}

// Stolptabell efter: samma händelser som i före, till sin egen PoleGrid. En cell sparades.
// Före onLoad finns ingen PoleGrid, och då händer ingenting.
void MainWindow::efterGridCommitted(glaze::Widget*, glaze::CellChangeArgs& e)
{
    if (afterGrid_)
        afterGrid_->committed(e);
}

// Stolptabell efter: ett klick i en cell, till exempel på papperskorgen, går till PoleGrid.
// Före onLoad finns ingen PoleGrid, och då händer ingenting.
void MainWindow::efterGridCellClicked(glaze::Widget*, glaze::CellClickArgs& e)
{
    if (afterGrid_)
        afterGrid_->cellClicked(e);
}

// Stolptabell efter: tangenterna för Excel-markeringen och urklippet (Shift, Ctrl+C, X, V, A och
// Delete) går till PoleGrid.
void MainWindow::efterGridKeyDown(glaze::Widget*, glaze::KeyArgs& e)
{
    if (afterGrid_)
        afterGrid_->keyDown(e);
}

// Stolptabell efter: Shift+klick utökar markeringen i PoleGrid.
// Musknappen släpps efter klicket, så att tabellen redan har flyttat den aktuella cellen.
void MainWindow::efterGridMouseUp(glaze::Widget*, glaze::MouseArgs& e)
{
    if (afterGrid_)
        afterGrid_->mouseUp(e);
}

// Stolptabell efter: snabbmenyn med urklipp, Infoga rad ovanför, Radera rader… och undermenyn
// Sträcka byggs av PoleGrid och värden.
void MainWindow::efterGridContextMenu(glaze::Widget*, glaze::ContextMenuArgs& e)
{
    if (afterGrid_)
        afterGrid_->contextMenu(e);
}

// Värden till PoleGrid: sparar tabellen i projektet. Ett fel har visats av savePoles, och
// tabellen läses då om av PoleGrid.
bool MainWindow::PoleHost::savePoles(const std::vector<kalkyl::poletable::PoleRow>& rows)
{
    return window_.savePoles(stage_, rows);
}

// Värden till PoleGrid: raderna som de står i projektet.
std::vector<kalkyl::poletable::PoleRow> MainWindow::PoleHost::reloadPoles()
{
    return window_.reloadPoles(stage_);
}

// Värden till PoleGrid: tabellen är sparad med en ändring, så beräkningarna räknas om.
void MainWindow::PoleHost::polesChanged()
{
    window_.refreshAutomatic();
}

// Värden till PoleGrid: en Stolpplats döptes om, så sträckorna följer med.
void MainWindow::PoleHost::poleRenamed(const std::string& from, const std::string& to)
{
    window_.renameInRanges(stage_, from, to);
}

// Värden till PoleGrid: undermenyn Sträcka sist i snabbmenyn, och i Stolptabell efter Hämta från PoleMate.
void MainWindow::PoleHost::addMenuItems(glaze::Menu& menu, int row)
{
    window_.addRangeMenuItems(stage_, menu, row);
    if (stage_ == Stage::After)
        window_.addGroundMenuItem(menu, row);
}

// Värden till PoleGrid: noten om sträckor i frågan Radera.
std::string MainWindow::PoleHost::removeNote(int first, int last) const
{
    return window_.rangeNote(stage_, first, last);
}

// Värden till PoleGrid: en kort text i statusraden.
void MainWindow::PoleHost::showStatus(const std::string& text)
{
    window_.setPoleStatus(text);
}

// Värden till PoleGrid: filtret byttes i tabellen (Visa alla rader, eller en dold stolpe som
// visas). Valet sparas och rullistan följer.
void MainWindow::PoleHost::filterChanged(kalkyl::poleview::Filter filter)
{
    window_.applyAfterFilter(filter, true, false);
}

// Tabellen för skedet.
kalkyl::polegrid::PoleGrid& MainWindow::poleGridOf(Stage stage) const
{
    return stage == Stage::Before ? *beforeGrid_ : *afterGrid_;
}

// Inställningen för skedet.
kalkyl::projectdb::AutoSettings& MainWindow::settingsOf(Stage stage)
{
    return stage == Stage::Before ? autoBefore_ : autoAfter_;
}

const kalkyl::projectdb::AutoSettings& MainWindow::settingsOf(Stage stage) const
{
    return stage == Stage::Before ? autoBefore_ : autoAfter_;
}

// Panelen Automatiskt läge för skedet.
MainWindow::AutoPanel& MainWindow::panelOf(Stage stage)
{
    return stage == Stage::Before ? beforePanel_ : afterPanel_;
}

// De linor som är automatiska: faslinan och topplina vänster (Topplinor när topplinorna är
// samma), och topplina höger när den är en egen lina.
std::vector<Wire> MainWindow::activeWires() const
{
    std::vector<Wire> wires = {Wire::Phase, Wire::TopLeft};
    if (byggPmSplit_)
        wires.push_back(Wire::TopRight);
    return wires;
}

// Skedets sträckor med linornas ord för de aktiva linorna. Ordet börjar med en liten bokstav och
// får versal först i en mening (tableMarks).
std::vector<kalkyl::automode::NamedRange> MainWindow::namedRanges(Stage stage) const
{
    std::vector<kalkyl::automode::NamedRange> named;
    for (const Wire wire : activeWires())
        named.push_back({kalkyl::projectdb::autoLineWord(wire, !byggPmSplit_),
                         settingsOf(stage).ranges[static_cast<std::size_t>(wire)]});
    return named;
}

// Läser om de automatiska beräkningarna ur projektet och uppdaterar allt som visar dem:
// Dokumentation och flikarna Normalspann och Linberäkning, panelerna, tabellernas färger och
// fliken Linhöjder.
void MainWindow::refreshAutomatic()
{
    refreshNormalSpans();
    refreshLineCalcs();
    updateAutoPanels();
    updatePoleLooks();
    refreshLineHeights();
    refreshClash();
    if (localIceTabShown())
        refreshLocalIce();
}

// Bygger fliken Linhöjder: blocken för det ändrade området ur stolptabellerna och de sparade
// linhöjderna, områdestexten och bladet. Utan block döljs bladet och bara texten visas.
void MainWindow::refreshLineHeights()
{
    kalkyl::lineheight::StoredHeights stored;
    if (auto read = kalkyl::projectdb::lineHeights(*project_)) {
        stored = std::move(read).value();
    } else {
        gfx::log("Linhöjderna kunde inte läsas: %s", read.error().detail.c_str());
        setPoleStatus("Linhöjderna kunde inte läsas: " + read.error().message);
    }
    const auto& before = beforeGrid_->rows();
    const auto& after = afterGrid_->rows();
    const auto blocks = kalkyl::lineheight::buildBlocks(before, after, stored);
    linOmrade.setText(kalkyl::lineheight::areaText(before, after, blocks));
    linBlad.setSheet(kalkyl::lineheight::buildSheet(blocks));
    if (blocks.empty())
        linBlad.hide();
    else
        linBlad.show();
}

// Linhöjdsbladet sparade en cell. Texten kontrolleras och skrivs i projektet som en del av ett
// spann eller som topplinans Av, och bladet räknas om. Ogiltig text och ett spann eller en rad som
// hunnit försvinna visas i statusraden, andra fel i en ruta.
void MainWindow::linBladCommitted(glaze::Widget*, glaze::ChangeArgs&)
{
    if (readOnly())
        return;
    namespace lh = kalkyl::lineheight;
    const auto commit = linBlad.lastCommit();
    const bool topAv = commit.input.kind == lh::InputRef::Kind::TopAv;
    if (!topAv && commit.input.kind != lh::InputRef::Kind::Span)
        return;

    const auto value = topAv ? lh::acceptAv(commit.text) : lh::acceptHeight(commit.text);
    if (!value) {
        setPoleStatus(topAv ? "Topplinans Av måste vara ett tal, till exempel 265,9. Värdet ändrades inte."
                            : "Linhöjden måste vara ett tal som är 0 eller större, till exempel 12,3. Värdet ändrades inte.");
        refreshLineHeights();
        return;
    }

    const auto saved = topAv ? kalkyl::projectdb::setTopAv(*project_, commit.input.row, *value)
                             : kalkyl::projectdb::setSpanHeight(*project_, commit.input.span, commit.input.part, *value);
    if (!saved) {
        if (saved.error().code == kalkyl::core::ErrorCode::NotFound) {
            setPoleStatus(saved.error().message);
        } else {
            gfx::log("Linhöjden kunde inte sparas: %s", saved.error().detail.c_str());
            glaze::messageBox(*this, "Linhöjden kunde inte sparas." + kNl + saved.error().message, "Kalkyl",
                              glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
        }
        refreshLineHeights();
        return;
    }
    updateTitle();
    refreshLineHeights();
    refreshClash();
}

// Fyller panelen Automatiskt läge för båda skedena.
void MainWindow::updateAutoPanels()
{
    fillAutoPanel(Stage::Before);
    fillAutoPanel(Stage::After);
}

// Fyller panelen för skedet. Rullistorna byggs bara om när tabellens Stolpplatser ändrats,
// eftersom en omfyllning stänger en öppen lista. Statustexten visas också när läget är av.
void MainWindow::fillAutoPanel(Stage stage)
{
    AutoPanel& panel = panelOf(stage);
    const auto& settings = settingsOf(stage);
    const auto& rows = poleGridOf(stage).rows();
    const std::string table(kalkyl::projectdb::poleTableName(stage));
    panel.check->setChecked(settings.enabled);

    // Stolpplatserna i tabellens ordning, en gång var.
    std::vector<std::string> poles;
    for (const auto& row : rows) {
        const std::string pole = kalkyl::tabletext::trimmed(row.pole);
        if (!pole.empty() && std::find(poles.begin(), poles.end(), pole) == poles.end())
            poles.push_back(pole);
    }

    const bool split = byggPmSplit_;
    for (std::size_t w = 0; w < 3; ++w) {
        const bool shown = w < 2 || split;
        const Wire wire = static_cast<Wire>(w);
        panel.names[w]->setText(kalkyl::projectdb::autoLineLabel(wire, !split));
        if (shown) {
            panel.names[w]->show();
            panel.status[w]->show();
        } else {
            panel.names[w]->hide();
            panel.status[w]->hide();
        }

        // En rullista per ände: "–" och Stolpplatserna, med en sparad Stolpplats som saknas sist.
        for (std::size_t end = 0; end < 2; ++end) {
            const std::size_t i = w * 2 + end;
            glaze::Dropdown& drop = *panel.drops[i];
            if (shown)
                drop.show();
            else
                drop.hide();
            const std::string& saved = end == 0 ? settings.ranges[w].fromPole : settings.ranges[w].toPole;

            std::vector<std::string> itemPoles = {std::string()};
            std::vector<std::string> itemTexts = {"–"};
            int selected = 0;
            for (const auto& pole : poles) {
                if (pole == saved)
                    selected = static_cast<int>(itemPoles.size());
                itemPoles.push_back(pole);
                itemTexts.push_back(pole);
            }
            if (!saved.empty() && selected == 0) {
                selected = static_cast<int>(itemPoles.size());
                itemPoles.push_back(saved);
                itemTexts.push_back(saved + " (finns inte)");
            }
            if (itemTexts != panel.itemTexts[i]) {
                drop.setItems(itemTexts);
                panel.itemPoles[i] = std::move(itemPoles);
                panel.itemTexts[i] = std::move(itemTexts);
            }
            drop.setSelectedIndex(selected);
        }

        // Statustexten ur samma beräkning som de automatiska beräkningarna bygger på.
        if (shown) {
            const auto span = kalkyl::automode::rangeSpan(rows, settings.ranges[w],
                                                          kalkyl::projectdb::autoLineWord(wire, !split), table);
            const auto status = kalkyl::automode::rangeStatus(span, rows);
            panel.status[w]->setText(status.text);
            if (status.ok)
                panel.status[w]->setRole(glaze::Label::Role::Dim);
            else
                panel.status[w]->setColor(gfx::Color{200, 0, 0});
        }
    }
}

// Räknar om markeringarna i båda tabellerna och jämförelsen mellan efter och före. Markeringarna
// av sträckorna visas bara när automatiskt läge är på för skedet.
void MainWindow::updatePoleLooks()
{
    const auto& before = beforeGrid_->rows();
    const auto& after = afterGrid_->rows();

    kalkyl::polegrid::PoleLooks beforeLooks;
    beforeLooks.marks = kalkyl::automode::tableMarks(
        before, autoBefore_.enabled ? namedRanges(Stage::Before) : std::vector<kalkyl::automode::NamedRange>{},
        kalkyl::projectdb::poleTableName(Stage::Before));
    beforeGrid_->setLooks(std::move(beforeLooks));

    kalkyl::polegrid::PoleLooks afterLooks;
    afterLooks.compare = kalkyl::automode::compareAfter(before, after);
    afterLooks.before = before;
    afterLooks.marks = kalkyl::automode::tableMarks(
        after, autoAfter_.enabled ? namedRanges(Stage::After) : std::vector<kalkyl::automode::NamedRange>{},
        kalkyl::projectdb::poleTableName(Stage::After));
    afterGrid_->setLooks(std::move(afterLooks));
    updateAfterFilterInfo();
}

// Infotexten bredvid Visa förändrade ur poleview::summarize, och knappen är tänd när minst en
// rad är förändrad eller har en borttagen stolpe bredvid sig.
void MainWindow::updateAfterFilterInfo()
{
    const auto summary = kalkyl::poleview::summarize(beforeGrid_->rows(), afterGrid_->rows(), afterFilter_);
    efterFilterInfo.setText(kalkyl::poleview::summaryText(summary, afterFilter_));
    if (summary.marked > 0)
        efterVisaBtn.enable();
    else
        efterVisaBtn.disable();
}

// Sätter filtret i Stolptabell efter: rullistan, PoleGrid och, med save, systemdatabasen. Ett fel
// vid sparningen loggas och visas i statusraden, och valet gäller ändå under sessionen. center
// rullar tabellen till de förändrade stolparna.
void MainWindow::applyAfterFilter(kalkyl::poleview::Filter filter, bool save, bool center)
{
    commitEdits();
    afterFilter_ = filter;
    efterFilterDrop.setSelectedIndex(dropIndexOf(filter));
    afterGrid_->setFilter(filter);
    if (save) {
        const auto saved = sys_->setAfterFilter(sysFilterOf(filter));
        if (!saved) {
            gfx::log("Filtret kunde inte sparas: %s", saved.error().detail.c_str());
            setPoleStatus("Filtret kunde inte sparas: " + saved.error().message);
        }
    }
    if (center)
        afterGrid_->showChanged();
    updateAfterFilterInfo();
}

// Sparar inställningen för skedet. Vid fel loggas det och en ruta visas, och inställningen läses
// om så att panelen visar det som gäller. Annars räknas allt om.
void MainWindow::saveAutoSettings(Stage stage, const kalkyl::projectdb::AutoSettings& settings)
{
    const auto saved = kalkyl::projectdb::setAutoSettings(*project_, stage, settings);
    if (!saved) {
        gfx::log("Inställningen kunde inte sparas: %s", saved.error().detail.c_str());
        glaze::messageBox(*this, "Inställningen för automatiskt läge kunde inte sparas." + kNl + saved.error().message,
                          "Kalkyl", glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
        if (auto current = kalkyl::projectdb::autoSettings(*project_, stage))
            settingsOf(stage) = current.value();
        updateAutoPanels();
        return;
    }
    settingsOf(stage) = settings;
    updateTitle();
    refreshAutomatic();
}

// Rutan Automatiskt läge i Stolptabell före.
void MainWindow::stolpAutoChkChanged(glaze::Widget*, glaze::ChangeArgs&)
{
    auto settings = autoBefore_;
    settings.enabled = stolpAutoChk.isChecked();
    saveAutoSettings(Stage::Before, settings);
    if (autoBefore_.enabled == settings.enabled)
        setPoleStatus(settings.enabled
                          ? "Automatiskt läge är på för Stolptabell före. Raderna före ombyggnad i Dokumentation visar de automatiska beräkningarna."
                          : "Automatiskt läge är av för Stolptabell före. Raderna i Dokumentation visar det de visade innan.");
}

// Rutan Automatiskt läge i Stolptabell efter.
void MainWindow::efterAutoChkChanged(glaze::Widget*, glaze::ChangeArgs&)
{
    auto settings = autoAfter_;
    settings.enabled = efterAutoChk.isChecked();
    saveAutoSettings(Stage::After, settings);
    if (autoAfter_.enabled == settings.enabled)
        setPoleStatus(settings.enabled
                          ? "Automatiskt läge är på för Stolptabell efter. Raderna efter ombyggnad i Dokumentation visar de automatiska beräkningarna."
                          : "Automatiskt läge är av för Stolptabell efter. Raderna i Dokumentation visar det de visade innan.");
}

// En rullista Från eller Till ändrades. Avsändaren hittas bland panelernas rullistor, och postens
// Stolpplats skrivs i sträckan. En post "(finns inte)" har den sparade texten, så den ändrar inget.
void MainWindow::rangeChanged(glaze::Widget* sender, glaze::ChangeArgs&)
{
    for (const Stage stage : {Stage::Before, Stage::After}) {
        AutoPanel& panel = panelOf(stage);
        for (std::size_t i = 0; i < panel.drops.size(); ++i) {
            if (sender != panel.drops[i])
                continue;
            const int chosen = panel.drops[i]->selectedIndex();
            if (chosen < 0 || static_cast<std::size_t>(chosen) >= panel.itemPoles[i].size())
                return;
            auto settings = settingsOf(stage);
            auto& range = settings.ranges[i / 2];
            (i % 2 == 0 ? range.fromPole : range.toPole) = panel.itemPoles[i][static_cast<std::size_t>(chosen)];
            if (settings != settingsOf(stage))
                saveAutoSettings(stage, settings);
            return;
        }
    }
}

// Undermenyn Sträcka i tabellens snabbmeny: en post för start och en för slut per aktiv lina.
// Posterna är aktiva när projektet är skrivbart och raden har en Stolpplats.
void MainWindow::addRangeMenuItems(Stage stage, glaze::Menu& menu, int row)
{
    const auto& rows = poleGridOf(stage).rows();
    std::string pole;
    if (row >= 0 && static_cast<std::size_t>(row) < rows.size())
        pole = kalkyl::tabletext::trimmed(rows[static_cast<std::size_t>(row)].pole);
    const bool enabled = !readOnly() && !pole.empty();

    glaze::MenuItem& submenu = menu.addSubmenu("Sträcka");
    for (const Wire wire : activeWires()) {
        const std::string word = kalkyl::automode::capitalized(kalkyl::projectdb::autoLineWord(wire, !byggPmSplit_));
        for (const bool start : {true, false}) {
            glaze::MenuItem entry;
            entry.text = word + (start ? " börjar här" : " slutar här");
            entry.enabled = enabled;
            entry.onClick = [this, stage, wire, start, pole] {
                auto settings = settingsOf(stage);
                auto& range = settings.ranges[static_cast<std::size_t>(wire)];
                (start ? range.fromPole : range.toPole) = pole;
                saveAutoSettings(stage, settings);
            };
            submenu.submenu.push_back(std::move(entry));
        }
    }

    // Lokal islast för spannet från raden till nästa rad (bara i Stolptabell efter).
    if (stage != Stage::After || row < 0 || static_cast<std::size_t>(row) >= rows.size())
        return;
    const std::int64_t id = rows[static_cast<std::size_t>(row)].id;
    for (const auto& key : kalkyl::lineheight::afterSpans(rows)) {
        if (key.a != id && key.b != id)
            continue;
        const std::int64_t other = key.a == id ? key.b : key.a;
        std::string otherPole;
        bool ahead = false;
        for (std::size_t i = static_cast<std::size_t>(row) + 1; i < rows.size(); ++i)
            if (rows[i].id == other) {
                ahead = true;
                otherPole = kalkyl::tabletext::trimmed(rows[i].pole);
            }
        if (!ahead)
            continue;
        glaze::MenuItem& entry = menu.addItem("Lokal islast för spannet " + pole + "–" + otherPole);
        entry.enabled = !readOnly();
        entry.onClick = [this, key] { showLocalIceFor(key); };
        break;
    }
}

// En Stolpplats döptes om från from till to: varje sträcka i skedet som börjar eller slutar på
// den gamla får den nya, och inställningen sparas.
void MainWindow::renameInRanges(Stage stage, const std::string& from, const std::string& to)
{
    const std::string oldName = kalkyl::tabletext::trimmed(from);
    const std::string newName = kalkyl::tabletext::trimmed(to);
    auto settings = settingsOf(stage);
    for (auto& range : settings.ranges) {
        if (range.fromPole == oldName)
            range.fromPole = newName;
        if (range.toPole == oldName)
            range.toPole = newName;
    }
    if (settings != settingsOf(stage))
        saveAutoSettings(stage, settings);
}

// Noten i frågan Radera: en rad för varje sträcka (aktiv lina) som börjar eller slutar på en
// Stolpplats bland raderna first till last.
std::string MainWindow::rangeNote(Stage stage, int first, int last) const
{
    const auto& rows = poleGridOf(stage).rows();
    std::string note;
    for (int r = std::max(first, 0); r <= last && static_cast<std::size_t>(r) < rows.size(); ++r) {
        const std::string pole = kalkyl::tabletext::trimmed(rows[static_cast<std::size_t>(r)].pole);
        if (pole.empty())
            continue;
        for (const Wire wire : activeWires()) {
            const auto& range = settingsOf(stage).ranges[static_cast<std::size_t>(wire)];
            const std::string word = kalkyl::projectdb::autoLineWord(wire, !byggPmSplit_);
            for (const bool start : {true, false}) {
                if ((start ? range.fromPole : range.toPole) != pole)
                    continue;
                if (!note.empty())
                    note += kNl;
                note += pole + " är " + (start ? "start" : "slut") + " för " + word + " och behöver väljas om efteråt.";
            }
        }
    }

    // Lokal islast för spann som tar någon av raderna tas också bort.
    if (stage == Stage::After && project_ && first <= last) {
        std::vector<std::int64_t> ids;
        for (int r = std::max(first, 0); r <= last && static_cast<std::size_t>(r) < rows.size(); ++r)
            ids.push_back(rows[static_cast<std::size_t>(r)].id);
        if (const auto calcs = kalkyl::projectdb::localIceCalcs(*project_)) {
            std::size_t count = 0;
            for (const auto& calc : calcs.value()) {
                if (calc.kind != kalkyl::localicecalc::Kind::Automatic)
                    continue;
                if (std::find(ids.begin(), ids.end(), calc.rowA) != ids.end() ||
                    std::find(ids.begin(), ids.end(), calc.rowB) != ids.end())
                    ++count;
            }
            if (count > 0) {
                if (!note.empty())
                    note += kNl;
                note += "Lokal islast för " + std::to_string(count) + " spann tas också bort.";
            }
        }
    }
    return note;
}

// Kopiera från Stolptabell före…: är före tom visas en ruta. Har efter rader frågas först, med
// antalen ändrade och nya rader, linhöjderna som tas bort och antalet rader som har Koordinat Z
// FAS2 (som töms). Vid Ja eller en tom efter ersätts efter, och inställningen och tabellen läses om.
void MainWindow::copyBeforeToAfterAsked()
{
    commitEdits();
    const auto& before = beforeGrid_->rows();
    const auto& after = afterGrid_->rows();
    const auto beforeCount = kalkyl::poletable::rowsToSave(before).size();
    if (beforeCount == 0) {
        glaze::messageBox(*this, "Stolptabell före är tom. Det finns inget att kopiera.", "Kopiera från Stolptabell före",
                          glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Information);
        return;
    }

    if (!kalkyl::poletable::rowsToSave(after).empty()) {
        std::size_t changed = 0;
        std::size_t added = 0;
        for (const auto& c : kalkyl::automode::compareAfter(before, after)) {
            if (c.state == kalkyl::automode::RowState::Changed)
                ++changed;
            else if (c.state == kalkyl::automode::RowState::New)
                ++added;
        }
        // Finns linhöjder tas de bort av kopieringen, och frågan säger det.
        bool hasHeights = false;
        if (const auto heights = kalkyl::projectdb::lineHeights(*project_))
            hasHeights = !heights.value().spans.empty() || !heights.value().topAv.empty();
        else
            gfx::log("Linhöjderna kunde inte läsas: %s", heights.error().detail.c_str());
        // Sammanslagningens indata per stolpe tas också bort av kopieringen, och frågan säger det.
        bool hasClash = false;
        if (const auto poles = kalkyl::projectdb::clashPoles(*project_))
            hasClash = !poles.value().empty();
        else
            gfx::log("Sammanslagningens stolpar kunde inte läsas: %s", poles.error().detail.c_str());
        // Koordinat Z FAS2 finns bara i efter och tömmer kopieringen, så frågan räknar raderna med värde.
        const auto zFas2Rows = static_cast<std::size_t>(
            std::count_if(after.begin(), after.end(), [](const kalkyl::poletable::PoleRow& row) { return !row.zFas2.empty(); }));
        std::string zFas2Note;
        if (zFas2Rows == 1)
            zFas2Note = " Koordinat Z FAS2 töms på 1 rad, eftersom Stolptabell före inte har den.";
        else if (zFas2Rows > 1)
            zFas2Note = " Koordinat Z FAS2 töms på " + std::to_string(zFas2Rows) +
                        " rader, eftersom Stolptabell före inte har den.";
        const std::string text =
            "Ersätta Stolptabell efter med en kopia av Stolptabell före?" + kNl + kNl + "Stolptabell efter har " +
            std::to_string(after.size()) + " rader, varav " + std::to_string(changed) + " ändrade och " +
            std::to_string(added) + " nya jämfört med före. De ersätts av före-tabellens " +
            std::to_string(before.size()) + " rader, och start och slut och automatiskt läge blir som i före." +
            (hasHeights ? " Linhöjderna i fliken Linhöjder tas bort." : "") +
            (hasClash ? " Sammanslagningens indata per stolpe tas bort." : "") + zFas2Note;
        if (glaze::messageBox(*this, text, "Kopiera från Stolptabell före", glaze::MessageBoxButtons::YesNo,
                              glaze::MessageBoxType::Warning) != glaze::DialogResult::Yes)
            return;
    }

    const auto copied = kalkyl::projectdb::copyBeforeToAfter(*project_);
    if (!copied) {
        gfx::log("Stolptabell efter kunde inte kopieras: %s", copied.error().detail.c_str());
        glaze::messageBox(*this, "Stolptabell efter kunde inte kopieras." + kNl + copied.error().message, "Kalkyl",
                          glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
        return;
    }
    updateTitle();
    afterGrid_->setRows(reloadPoles(Stage::After));
    if (auto settings = kalkyl::projectdb::autoSettings(*project_, Stage::After))
        autoAfter_ = settings.value();
    refreshAutomatic();
    notifyPoleMate();
    setPoleStatus("Kopierade " + std::to_string(before.size()) + " rader från Stolptabell före.");
}

// Importera stolptabell…: filväljaren öppnar i senaste importmappen, annars projektfilens mapp och
// annars Dokument. Sedan visas PoleImportDialog med filen, och vid OK byts bara raderna i Stolptabell
// före (projectdb::importPolesBefore). Läget, sträckorna, efter och Dokumentation rörs inte, men
// refreshAutomatic visar de omräknade automatiska beräkningarna. Ett fel visas i en ruta.
void MainWindow::importPolesAsked()
{
    commitEdits();
    std::string folder = sys_->lastImportFolder();
    if (folder.empty())
        folder = kalkyl::platform::parentDir(project_->path());
    if (folder.empty())
        folder = kalkyl::platform::documentsDir();

    importFileDlg_.setTitle("Importera stolptabell");
    importFileDlg_.setFilters({{"Excel-filer", "*.xlsx;*.xlsm"}, {glaze::tr(glaze::str::FileAllFiles), "*.*"}});
    importFileDlg_.setFolder(folder);
    if (importFileDlg_.run(*this) != glaze::DialogResult::OK)
        return;
    const std::string path = importFileDlg_.path();

    // Mappen sparas av dialogen först när importen har lyckats.
    PoleImportDialog dlg;
    dlg.setSystemDb(*sys_);
    dlg.setFile(path);
    dlg.setCurrentTable(beforeGrid_->rows(), namedRanges(Stage::Before));
    if (dlg.run(*this) != glaze::DialogResult::OK)
        return;

    const auto imported = kalkyl::projectdb::importPolesBefore(*project_, dlg.importedRows(), dlg.importRecord());
    if (!imported) {
        gfx::log("Stolptabellen kunde inte importeras: %s", imported.error().detail.c_str());
        glaze::messageBox(*this, "Stolptabellen kunde inte importeras." + kNl + imported.error().message, "Kalkyl",
                          glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
        return;
    }
    updateTitle();
    beforeGrid_->setRows(reloadPoles(Stage::Before));
    refreshAutomatic();
    notifyPoleMate();

    const std::size_t count = dlg.importedRows().size();
    std::string status = "Importerade " + (count == 1 ? std::string("1 stolpe") : std::to_string(count) + " stolpar") +
                         " från " + dlg.importRecord().fileName + " till Stolptabell före.";
    if (dlg.invalidCount() == 1)
        status += " 1 ogiltigt tal lämnades tomt.";
    else if (dlg.invalidCount() > 1)
        status += " " + std::to_string(dlg.invalidCount()) + " ogiltiga tal lämnades tomma.";
    setPoleStatus(status);
}

// Väljer fliken för skedet och gör raden aktuell i tabellen när row inte är negativ.
void MainWindow::showPoleTab(Stage stage, int row)
{
    flikar.setSelectedIndex(flikar.pageIndex(stage == Stage::Before ? stolpSida : efterSida));
    if (row >= 0)
        poleGridOf(stage).showRow(row);
}

// Importera stolptabell…
void MainWindow::stolpImportBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    importPolesAsked();
}

// Kopiera från Stolptabell före…
void MainWindow::efterKopieraBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    copyBeforeToAfterAsked();
}

// Sträckorna som i före: start och slut hämtas ur före, men raderna och läget i efter rörs inte.
void MainWindow::efterSomForeBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    auto settings = autoAfter_;
    settings.ranges = autoBefore_.ranges;
    saveAutoSettings(Stage::After, settings);
    if (autoAfter_ == settings)
        setPoleStatus("Start och slut är nu som i Stolptabell före.");
}

// Filtret i Stolptabell efter byttes i rullistan. Är valet nytt sparas det, och Förändrade ±2
// rullar till de förändrade stolparna.
void MainWindow::efterFilterDropChanged(glaze::Widget*, glaze::ChangeArgs&)
{
    const auto filter = filterOfDropIndex(efterFilterDrop.selectedIndex());
    if (filter == afterFilter_)
        return;
    applyAfterFilter(filter, true, filter == kalkyl::poleview::Filter::Changed);
}

// Visa förändrade: rullar Stolptabell efter till de förändrade stolparna. Finns inga visas en text.
void MainWindow::efterVisaBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    commitEdits();
    if (!afterGrid_->showChanged())
        setPoleStatus("Stolptabell efter har inga förändringar mot Stolptabell före.");
}

// Skriver en kort text i statusradens panel för tabellens meddelanden.
void MainWindow::setPoleStatus(const std::string& text)
{
    if (gridStatusPanel_ >= 0)
        statusBar.setPanelText(gridStatusPanel_, text);
}

// Läser projektets uppgifter: Dokumentationens värden och referenser och linkopiorna. Det som
// saknas får förvalet. Ett fel ger en meddelanderuta, och fönstret fortsätter med förvalen.
void MainWindow::loadProjectData()
{
    byggPmValues_.assign(kRowCount, {});
    for (std::size_t i = 0; i < kRowCount; ++i)
        byggPmValues_[i] = {kByggPmRows[i].value, ""};

    auto docs = kalkyl::projectdb::docValues(*project_);
    if (!docs) {
        gfx::log("Projektets uppgifter kunde inte läsas: %s", docs.error().detail.c_str());
        glaze::messageBox(*this, "Projektets uppgifter kunde inte läsas." + kNl + docs.error().message,
                          "Kalkyl", glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
    } else {
        for (const auto& v : docs.value()) {
            const std::size_t i = defIndexForKey(v.key);
            if (i == kRowCount)
                continue;
            // Ett tomt värde med en referens lämnar förvalet (Singel, Samma) orört.
            if (!v.value.empty())
                byggPmValues_[i][0] = v.value;
            byggPmValues_[i][1] = v.reference;
        }
    }

    projectConductors_.clear();
    auto copies = kalkyl::projectdb::projectConductors(*project_);
    if (copies)
        projectConductors_ = std::move(copies.value());
    else
        gfx::log("Projektets linor kunde inte läsas: %s", copies.error().detail.c_str());
}

// Inställningar > Lindata…: visar linregistret modalt över huvudfönstret.
// Rullistorna och varningarna läses om efteråt. Projektets kopior ändras aldrig av Lindata.
void MainWindow::lindataClicked()
{
    commitEdits();
    ConductorDialog dlg;
    dlg.setSystemDb(*sys_);
    dlg.run(*this);
    fillConductorChoices();
}

// Läser linregistret och ger varje linrad en rullista med registrets linor och de av projektets
// linor som saknas i registret. Tooltip och bild per rad visar om projektets kopia avviker från
// registret eller om linan bara finns i projektet.
void MainWindow::fillConductorChoices()
{
    conductors_.clear();
    auto result = sys_->conductors();
    if (result)
        conductors_ = std::move(result.value());
    else
        gfx::log("Linregistret kunde inte läsas: %s", result.error().detail.c_str());

    std::vector<std::string> names;
    names.reserve(conductors_.size() + projectConductors_.size());
    for (const auto& c : conductors_)
        names.push_back(c.name);
    for (const auto& c : projectConductors_)
        if (!findConductor(conductors_, c.name))
            names.push_back(c.name);
    // Rullistan står efter namn, fallande: största arean först, som kolumnen Namn i Lindata.
    std::stable_sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) {
        return kalkyl::conductor::compareNames(a, b) > 0;
    });

    // Topplina höger har "Samma" först, före linorna.
    std::vector<std::string> rightNames;
    rightNames.reserve(names.size() + 1);
    rightNames.push_back(kSameText);
    rightNames.insert(rightNames.end(), names.begin(), names.end());

    for (std::size_t i = 0; i < std::size(kConductorKeys); ++i) {
        const std::string key(kConductorKeys[i]);
        const int row = shownRowOfKey(byggPmShown_, key);
        if (row < 0)
            continue;
        const bool right = (i == kRightTopIndex);
        const std::string text = byggPmValues_[defIndexForKey(key)][0];

        glaze::DataGrid::EditorSpec spec;
        if (names.empty() && !right) {
            spec.editor = glaze::DataGrid::Editor::None;
        } else {
            spec.editor = glaze::DataGrid::Editor::Choice;
            spec.choices = right ? rightNames : names;
        }
        spec.readOnly = readOnly();
        byggPmGrid.setCellEditor(row, kValueColumn, spec);
        byggPmGrid.setCell(row, kValueColumn, text);

        std::string tip;
        glaze::ImageSource image;
        if (right && text == kSameText) {
            tip = "Samma lina som Topplina vänster";
        } else if (text.empty()) {
            if (names.empty())
                tip = "Linregistret är tomt";
        } else {
            const auto* registry = findConductor(conductors_, text);
            const auto* copy = findConductor(projectConductors_, text);
            if (!registry) {
                tip = "Linan finns inte i ditt linregister. Projektets kopia används.";
            } else if (copy && !kalkyl::conductor::sameConductorData(*copy, *registry)) {
                tip = "Projektets kopia skiljer sig från ditt linregister. Högerklicka för att uppdatera.";
                image = glaze::stockIcon(glaze::StockIcon::Warning);
            }
        }
        byggPmGrid.setCellToolTip(row, kValueColumn, tip);
        byggPmGrid.setCellImage(row, kValueColumn, image);
    }
}

// Bygger raderna i Dokumentation efter läget: är Topplina höger "Samma" visas inga höger-rader
// och vänster-raderna heter som en topplina; annars visas vänster och höger var för sig.
// Värdena läses ur byggPmValues_, som är sanningen om vad projektet innehåller.
void MainWindow::rebuildByggPm()
{
    byggPmSplit_ = byggPmValues_[rightTopDef()][0] != kSameText;

    // Raderna som syns i det här läget, med rätt text.
    std::vector<glaze::DataGrid::Row> rows;
    byggPmShown_.clear();
    for (std::size_t i = 0; i < kRowCount; ++i) {
        const ByggPmRowDef& d = kByggPmRows[i];
        if (d.side == Side::Right && !byggPmSplit_)
            continue;
        const char* label = (d.side == Side::Left && !byggPmSplit_) ? d.sameLabel : d.label;
        glaze::DataGrid::Row row;
        row.cells = {label, byggPmValues_[i][0], byggPmValues_[i][1]};
        rows.push_back(std::move(row));
        byggPmShown_.push_back(i);
    }
    byggPmGrid.setRows(std::move(rows));

    // setRows nollar cellernas färger och redigerare, så de sätts om. Inom varje färggrupp
    // växlar raderna mellan starkare och svagare ton, så att en rad är lätt att följa.
    const gfx::Color* previous = nullptr;
    int inGroup = 0;
    for (std::size_t r = 0; r < byggPmShown_.size(); ++r) {
        const gfx::Color* color = kByggPmRows[byggPmShown_[r]].color;
        inGroup = (color == previous) ? inGroup + 1 : 0;
        previous = color;
        const gfx::Color tone = rowTone(*color, static_cast<std::size_t>(inGroup));
        for (int col = 0; col < 3; ++col)
            byggPmGrid.setCellColor(static_cast<int>(r), col, tone, std::nullopt);
    }

    glaze::DataGrid::EditorSpec configuration;
    configuration.editor = glaze::DataGrid::Editor::Choice;
    configuration.choices = {"Singel", "Duplex", "Triplex"};
    configuration.readOnly = readOnly();
    if (const int configurationRow = shownRowOfKey(byggPmShown_, kConfigurationKey); configurationRow >= 0)
        byggPmGrid.setCellEditor(configurationRow, kValueColumn, configuration);

    for (std::size_t r = 0; r < byggPmShown_.size(); ++r) {
        const int row = static_cast<int>(r);
        const Unit unit = kByggPmRows[byggPmShown_[r]].unit;
        if (unit == Unit::Text)
            byggPmGrid.setCellEditor(row, kValueColumn, textEditor(readOnly()));
        else if (unit != Unit::Choice)
            byggPmGrid.setCellEditor(row, kValueColumn, numberEditor(unit, false, readOnly()));
        if (readOnly())
            byggPmGrid.setCellEditor(row, kValueColumn + 1, {glaze::DataGrid::Editor::None});
        // Referensen som tooltip, så att en lång text går att läsa när musen står över cellen.
        byggPmGrid.setCellToolTip(row, kValueColumn + 1, byggPmGrid.cell(row, kValueColumn + 1));
    }
    fillConductorChoices();
    showNormalSpanRows();
    showLineCalcRows();
}

// En cell i Dokumentation sparades. Linval går via chooseConductor, "Samma" och alla andra celler
// sparas som text i projektet. Vid fel visas en ruta och cellen får tillbaka sitt värde.
// Byter Topplina höger läge byggs raderna om, efter den här händelsen.
void MainWindow::byggPmGridCommitted(glaze::Widget*, glaze::CellChangeArgs& e)
{
    if (e.row < 0 || static_cast<std::size_t>(e.row) >= byggPmShown_.size())
        return;
    if (e.column != kValueColumn && e.column != kValueColumn + 1)
        return;
    const std::size_t def = byggPmShown_[static_cast<std::size_t>(e.row)];

    if (e.column == kValueColumn + 1)   // Referens: tooltipen följer texten, tom text ger ingen
        byggPmGrid.setCellToolTip(e.row, e.column, byggPmGrid.cell(e.row, e.column));

    bool ok = true;
    bool conductorRow = false;
    for (std::size_t i = 0; i < std::size(kConductorKeys); ++i) {
        if (e.row != shownRowOfKey(byggPmShown_, std::string(kConductorKeys[i])) || e.column != kValueColumn)
            continue;
        conductorRow = true;
        const std::string text = byggPmGrid.cell(e.row, kValueColumn);
        if (i == kRightTopIndex && text == kSameText) {
            ok = saveDocValue(def, kValueColumn);
            // "Samma" kan ha rensat bort högerlinan ur projektet: läs om kopiorna.
            if (auto copies = kalkyl::projectdb::projectConductors(*project_); ok && copies)
                projectConductors_ = std::move(copies.value());
        } else {
            ok = chooseConductor(i, text);
        }
        if (ok && i == kRightTopIndex && (text != kSameText) != byggPmSplit_) {
            // Läget byts i pump-svansen, så att tabellen inte byggs om mitt i sin egen händelse.
            // De automatiska beräkningarna beror på läget, och listorna i flikarna visar radernas
            // korta namn, som följer läget. Allt läses därför om.
            glaze::app().post([this] {
                rebuildByggPm();
                refreshAutomatic();
            });
        }
    }
    if (!conductorRow)
        ok = saveDocValue(def, e.column);

    if (!ok)
        byggPmGrid.setCell(e.row, e.column, byggPmValues_[def][static_cast<std::size_t>(e.column - 1)]);
    updateTitle();
    fillConductorChoices();
    // En ändrad uppgift kan ändra linberäkningarna: raderna och listan räknas om direkt.
    if (ok) {
        refreshLineCalcs();
        refreshClash();
        if (rowKey(kByggPmRows[def]) == kalkyl::projectdb::kProjectNameKey)
            notifyPoleMate();
    }
}

// Sparar den ändrade cellen (kolumn 1 eller 2) för raden def i projektet. Bara den ändrade
// kolumnen byts, så ett manuellt värde under en kopplad beräkning inte skrivs över av aₙ.
// Vid fel visas en meddelanderuta och false svaras.
bool MainWindow::saveDocValue(std::size_t def, int column)
{
    int row = -1;
    for (std::size_t r = 0; r < byggPmShown_.size(); ++r)
        if (byggPmShown_[r] == def)
            row = static_cast<int>(r);
    if (row < 0)
        return false;

    auto next = byggPmValues_[def];
    next[static_cast<std::size_t>(column - 1)] = byggPmGrid.cell(row, column);
    const kalkyl::projectdb::DocValue value{rowKey(kByggPmRows[def]), next[0], next[1]};
    auto saved = kalkyl::projectdb::setDocValue(*project_, value);
    if (!saved) {
        gfx::log("Cellen kunde inte sparas: %s", saved.error().detail.c_str());
        glaze::messageBox(*this, saved.error().message, "Kalkyl", glaze::MessageBoxButtons::OK,
                          glaze::MessageBoxType::Error);
        return false;
    }
    byggPmValues_[def] = next;
    return true;
}

// Väljer linan name på linraden conductorRow. Finns namnet bland projektets kopior används den
// kopian, annars kopieras registrets lina in. Därefter läses projektets uppgifter om, så att
// kopior och värden är som i projektet.
bool MainWindow::chooseConductor(std::size_t conductorRow, const std::string& name)
{
    const auto* chosen = findConductor(projectConductors_, name);
    if (!chosen)
        chosen = findConductor(conductors_, name);
    if (!chosen) {
        glaze::messageBox(*this, "Linan " + name + " finns inte i linregistret.", "Kalkyl",
                          glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
        return false;
    }
    const std::string key(kConductorKeys[conductorRow]);
    auto saved = kalkyl::projectdb::setDocConductor(*project_, key, *chosen);
    if (!saved) {
        gfx::log("Linan kunde inte sparas: %s", saved.error().detail.c_str());
        glaze::messageBox(*this, saved.error().message, "Kalkyl", glaze::MessageBoxButtons::OK,
                          glaze::MessageBoxType::Error);
        return false;
    }
    loadProjectData();
    return true;
}

// Läser om projektets uppgifter och beräkningar efter en ändring och uppdaterar rullistorna,
// raderna med beräkningar och titeln.
void MainWindow::reloadAfterChange()
{
    loadProjectData();
    refreshNormalSpans();
    refreshLineCalcs();
    fillConductorChoices();
    updateTitle();
    refreshClash();
    if (localIceTabShown())
        refreshLocalIce();
}

// Radens hela text i Dokumentation, med läget (Samma eller egna topplinor) beaktat.
std::string MainWindow::fullDocLabel(const std::string& key) const
{
    const std::size_t i = defIndexForKey(key);
    if (i == kRowCount)
        return key;
    const ByggPmRowDef& d = kByggPmRows[i];
    const char* label = (d.side == Side::Left && !byggPmSplit_ && d.sameLabel) ? d.sameLabel : d.label;
    return label;
}

// Radens korta namn: Fas före, Topp efter, Topp v. före, Topp h. efter. En dold rad (topplina
// höger när topplinorna är samma) får "(dold)".
std::string MainWindow::shortDocLabel(const std::string& key) const
{
    const std::size_t i = defIndexForKey(key);
    if (i == kRowCount || (!kByggPmRows[i].ns && !kByggPmRows[i].lc))
        return key;
    const Ns ns = kByggPmRows[i].ns ? *kByggPmRows[i].ns : *kByggPmRows[i].lc;
    const std::string stage = ns.second == Stage::Before ? "före" : "efter";
    switch (ns.first) {
    case Wire::Phase:    return "Fas " + stage;
    case Wire::TopLeft:  return (byggPmSplit_ ? "Topp v. " : "Topp ") + stage;
    case Wire::TopRight: return "Topp h. " + stage + (byggPmSplit_ ? "" : " (dold)");
    }
    return key;
}

// De kopplade radernas korta namn, i radordning och skilda med komma.
std::string MainWindow::shortRowsText(const kalkyl::projectdb::NormalSpan& ns) const
{
    std::string text;
    for (const auto& d : kByggPmRows) {
        if (!d.ns)
            continue;
        const std::string key = rowKey(d);
        if (std::find(ns.docKeys.begin(), ns.docKeys.end(), key) == ns.docKeys.end())
            continue;
        if (!text.empty())
            text += ", ";
        text += shortDocLabel(key);
    }
    return text.empty() ? std::string("–") : text;
}

// De kopplade radernas korta namn för en linberäkning, i radordning och skilda med komma.
// Utan rader blir svaret "–".
std::string MainWindow::shortRowsText(const kalkyl::projectdb::LineCalc& lc) const
{
    std::string text;
    for (const auto& d : kByggPmRows) {
        if (!d.lc)
            continue;
        const std::string key = rowKey(d);
        if (std::find(lc.docKeys.begin(), lc.docKeys.end(), key) == lc.docKeys.end())
            continue;
        if (!text.empty())
            text += ", ";
        text += shortDocLabel(key);
    }
    return text.empty() ? std::string("–") : text;
}

// Nyckel och radtext för de sex normalspannsraderna, i radordning.
std::vector<std::pair<std::string, std::string>> MainWindow::docRowLabels() const
{
    std::vector<std::pair<std::string, std::string>> labels;
    for (const auto& d : kByggPmRows) {
        if (!d.ns)
            continue;
        const std::string key = rowKey(d);
        labels.emplace_back(key, fullDocLabel(key));
    }
    return labels;
}

// Nyckel och radtext för de sex linberäkningsraderna, i radordning, till formuläret.
std::vector<std::pair<std::string, std::string>> MainWindow::lineCalcRowLabels() const
{
    std::vector<std::pair<std::string, std::string>> labels;
    for (const auto& d : kByggPmRows) {
        if (!d.lc)
            continue;
        const std::string key = rowKey(d);
        labels.emplace_back(key, fullDocLabel(key));
    }
    return labels;
}

// Platsen i lineCalcs_ för beräkningen som linberäkningsraden key visar, eller -1.
int MainWindow::linkedLineCalcIndex(const std::string& key) const
{
    for (std::size_t i = 0; i < lineCalcs_.size(); ++i) {
        const auto& keys = lineCalcs_[i].docKeys;
        if (std::find(keys.begin(), keys.end(), key) != keys.end())
            return static_cast<int>(i);
    }
    return -1;
}

// Texten i undermenyn Koppla befintlig: lina, aₙ, σ₀, mall och raderna beräkningen visas på.
// Exempel: "CURLEW · aₙ 314,6 m · σ₀ 90 MPa · Mall 354 · Fas före".
std::string MainWindow::lineCalcSummary(std::size_t index) const
{
    const auto& lc = lineCalcs_[index];
    const auto& input = lcResolved_[index].input;
    std::string text = conductorText(input) + " · aₙ " + spanText(input) + " m · σ₀ " + tensionText(input) +
                       " MPa · Mall " + mallText(lcCalcs_[index]) + " · ";
    text += lc.docKeys.empty() ? std::string("ej kopplad") : shortRowsText(lc);
    return text;
}

// Platsen i normalSpans_ för beräkningen som raden key visar, eller -1.
int MainWindow::linkedSpanIndex(const std::string& key) const
{
    for (std::size_t i = 0; i < normalSpans_.size(); ++i) {
        const auto& keys = normalSpans_[i].docKeys;
        if (std::find(keys.begin(), keys.end(), key) != keys.end())
            return static_cast<int>(i);
    }
    return -1;
}

// Läser om alla beräkningar ur projektet och räknar dem. Raderna i Dokumentation och listan
// i fliken Normalspann uppdateras efteråt.
void MainWindow::refreshNormalSpans()
{
    normalSpans_.clear();
    nsCalcs_.clear();
    auto spans = kalkyl::projectdb::normalSpans(*project_);
    if (!spans) {
        gfx::log("Normalspannsberäkningarna kunde inte läsas: %s", spans.error().detail.c_str());
        glaze::messageBox(*this, "Normalspannsberäkningarna kunde inte läsas." + kNl + spans.error().message,
                          "Kalkyl", glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
    } else {
        normalSpans_ = std::move(spans.value());
        for (const auto& ns : normalSpans_)
            nsCalcs_.push_back(kalkyl::projectdb::calculateSpan(ns));
    }
    showNormalSpanRows();
    fillNormalSpanList();
}

// Värde-cellen på normalspannsraderna. Kopplad beräkning: aₙ i en låst cell med Σ-bild. Kopplad
// men med fel: tom cell och felet som tooltip. Ingen koppling: det manuella värdet, eller "-".
void MainWindow::showNormalSpanRows()
{
    for (std::size_t r = 0; r < byggPmShown_.size(); ++r) {
        const std::size_t def = byggPmShown_[r];
        const ByggPmRowDef& d = kByggPmRows[def];
        if (!d.ns)
            continue;
        const int row = static_cast<int>(r);
        const int index = linkedSpanIndex(rowKey(d));

        if (index >= 0) {
            const auto& ns = normalSpans_[static_cast<std::size_t>(index)];
            const auto& calc = nsCalcs_[static_cast<std::size_t>(index)];
            byggPmGrid.setCellEditor(row, kValueColumn, numberEditor(Unit::Meter, true, true));
            if (ns.automatic) {
                // Den automatiska beräkningen: Sync-bild, och sträckan eller felet i tooltipen.
                const std::string table(kalkyl::projectdb::poleTableName(ns.automatic->stage));
                if (calc.result) {
                    byggPmGrid.setCell(row, kValueColumn, kalkyl::tabletext::formatDecimal(calc.result->an, -1, '.'));
                    byggPmGrid.setCellImage(row, kValueColumn, glaze::stockIcon(glaze::StockIcon::Sync));
                    byggPmGrid.setCellToolTip(row, kValueColumn,
                                              "Automatisk ur " + table + ": " + ns.automatic->range.fromPole + " – " +
                                                  ns.automatic->range.toPole + ", " +
                                                  std::to_string(calc.result->spanCount) + " spann. Den ändras i " +
                                                  table + ".");
                } else {
                    byggPmGrid.setCell(row, kValueColumn, "");
                    byggPmGrid.setCellImage(row, kValueColumn, {});
                    byggPmGrid.setCellToolTip(row, kValueColumn, "Automatisk ur " + table + ": " + autoErrorText(ns, calc));
                }
            } else if (calc.result) {
                byggPmGrid.setCell(row, kValueColumn, kalkyl::tabletext::formatDecimal(calc.result->an, -1, '.'));
                byggPmGrid.setCellImage(row, kValueColumn, glaze::stockIcon(glaze::StockIcon::Sum));
                byggPmGrid.setCellToolTip(row, kValueColumn,
                                          "Beräknad " + rangeText(ns, calc) + ", " +
                                              std::to_string(calc.result->spanCount) +
                                              " spann. Högerklicka för att ändra.");
            } else {
                byggPmGrid.setCell(row, kValueColumn, "");
                byggPmGrid.setCellImage(row, kValueColumn, {});
                byggPmGrid.setCellToolTip(row, kValueColumn, "Beräkningen har fel: " + firstError(calc));
            }
        } else {
            byggPmGrid.setCellEditor(row, kValueColumn, numberEditor(Unit::Meter, true, readOnly()));
            byggPmGrid.setCell(row, kValueColumn, byggPmValues_[def][0]);
            byggPmGrid.setCellImage(row, kValueColumn, {});
            byggPmGrid.setCellToolTip(row, kValueColumn, readOnly() ? "" : kNsRowHint);
        }
    }
}

// Högerklick i Dokumentation. Linrader med en lina får "Uppdatera från linregistret".
// Normalspannsrader får Lägg till, Koppla befintlig och Manuellt värde, eller Ändra, Koppla bort
// och Ta bort när en beräkning är kopplad. Skrivskyddat finns bara Visa. Övriga rader har ingen meny.
void MainWindow::byggPmGridContextMenu(glaze::Widget*, glaze::ContextMenuArgs& e)
{
    const auto p = byggPmGrid.fromWindow({e.x, e.y});
    if (!p)
        return;
    const int row = byggPmGrid.rowAt(p->x, p->y);
    if (row < 0 || static_cast<std::size_t>(row) >= byggPmShown_.size())
        return;
    const std::size_t def = byggPmShown_[static_cast<std::size_t>(row)];
    const ByggPmRowDef& d = kByggPmRows[def];

    int conductorIndex = -1;
    for (std::size_t i = 0; i < std::size(kConductorKeys); ++i)
        if (shownRowOfKey(byggPmShown_, std::string(kConductorKeys[i])) == row)
            conductorIndex = static_cast<int>(i);
    if (conductorIndex < 0 && !d.ns && !d.lc)
        return;

    commitEdits();
    byggPmGrid.setCurrentCell(row, kValueColumn);
    byggPmMenu_.items.clear();

    if (conductorIndex >= 0) {
        // Linraden: bara när en egen lina är vald och projektet inte är skrivskyddat.
        const std::string name = byggPmValues_[def][0];
        if (readOnly() || name.empty() || name == kSameText)
            return;
        const auto* registry = findConductor(conductors_, name);
        const auto* copy = findConductor(projectConductors_, name);
        const bool differs = registry && copy && !kalkyl::conductor::sameConductorData(*copy, *registry);
        glaze::MenuItem& item = byggPmMenu_.addItem("Uppdatera från linregistret");
        item.enabled = differs;
        if (registry) {
            const kalkyl::conductor::Conductor fresh = *registry;
            item.onClick = [this, fresh] {
                auto done = kalkyl::projectdb::refreshProjectConductor(*project_, fresh);
                if (!done) {
                    glaze::messageBox(*this, done.error().message, "Kalkyl", glaze::MessageBoxButtons::OK,
                                      glaze::MessageBoxType::Error);
                    return;
                }
                reloadAfterChange();
                statusBar.setPanelText(savePanel_, "Linan " + fresh.name + " uppdaterad från linregistret.");
            };
        }
        byggPmMenu_.popupAt(byggPmGrid, e.x, e.y);
        return;
    }

    // Linberäkningsraden: Lägg till (kopplad, utan formulär), Lägg till manuell…, Koppla befintlig och Manuellt värde, eller
    // Ändra…, Koppla bort och Ta bort… när en beräkning visas. Skrivskyddat finns bara Visa….
    if (d.lc) {
        const std::string lcKey = rowKey(d);
        const int lcIndex = linkedLineCalcIndex(lcKey);
        if (lcIndex >= 0) {
            const auto& linked = lineCalcs_[static_cast<std::size_t>(lcIndex)];
            const std::int64_t id = linked.id;
            const bool wasDocSource = !linked.docSource.empty();
            if (linked.automatic) {
                // Den automatiska beräkningen går bara att visa, och tabellen den kommer ur att gå till.
                const Stage stage = linked.automatic->stage;
                const int firstRow = linked.automatic->firstRow;
                byggPmMenu_.addItem("Visa…").onClick = [this, id] { openLineCalcDialog(LcOpen::Existing, id, ""); };
                byggPmMenu_.addItem("Gå till " + std::string(kalkyl::projectdb::poleTableName(stage))).onClick =
                    [this, stage, firstRow] { showPoleTab(stage, firstRow); };
            } else if (readOnly()) {
                byggPmMenu_.addItem("Visa…").onClick = [this, id] {
                    openLineCalcDialog(LcOpen::Existing, id, "");
                };
            } else {
                byggPmMenu_.addItem("Ändra…").onClick = [this, id] {
                    openLineCalcDialog(LcOpen::Existing, id, "");
                };
                byggPmMenu_.addItem("Koppla bort").onClick = [this, lcKey, wasDocSource] {
                    auto done = kalkyl::projectdb::unlinkDocRow(*project_, lcKey);
                    if (!done) {
                        glaze::messageBox(*this, done.error().message, "Kalkyl", glaze::MessageBoxButtons::OK,
                                          glaze::MessageBoxType::Error);
                        return;
                    }
                    reloadAfterChange();
                    if (wasDocSource)
                        statusBar.setPanelText(savePanel_,
                                               "Linberäkningen är bortkopplad och har nu egna indata. "
                                               "Den finns kvar i fliken Linberäkning.");
                };
                byggPmMenu_.addSeparator();
                byggPmMenu_.addItem("Ta bort…").onClick = [this, id] { removeLineCalcAsked(id); };
            }
        } else {
            if (readOnly())
                return;
            byggPmMenu_.addItem("Lägg till").onClick = [this, lcKey] { addLinkedLineCalc(lcKey); };
            byggPmMenu_.addItem("Lägg till manuell…").onClick = [this, lcKey] {
                openLineCalcDialog(LcOpen::NewManualForRow, 0, lcKey);
            };

            // Undermenyn har en post per manuell beräkning. En kopplad beräkning hör till sin rad.
            glaze::MenuItem& link = byggPmMenu_.addSubmenu("Koppla befintlig");
            bool anyManual = false;
            for (std::size_t i = 0; i < lineCalcs_.size(); ++i) {
                if (!lineCalcs_[i].docSource.empty())
                    continue;
                anyManual = true;
                glaze::MenuItem entry;
                entry.text = lineCalcSummary(i);
                const std::int64_t id = lineCalcs_[i].id;
                entry.onClick = [this, id, lcKey] {
                    auto done = kalkyl::projectdb::linkLineCalc(*project_, id, lcKey);
                    if (!done)
                        glaze::messageBox(*this, done.error().message, "Kalkyl", glaze::MessageBoxButtons::OK,
                                          glaze::MessageBoxType::Error);
                    reloadAfterChange();
                };
                link.submenu.push_back(std::move(entry));
            }
            link.enabled = anyManual;

            byggPmMenu_.addSeparator();
            byggPmMenu_.addItem("Manuellt värde").onClick = [this, row] {
                byggPmGrid.setCurrentCell(row, kValueColumn);
                byggPmGrid.beginEdit();
            };
        }
        byggPmMenu_.popupAt(byggPmGrid, e.x, e.y);
        return;
    }

    // Normalspannsraden.
    const std::string key = rowKey(d);
    const int index = linkedSpanIndex(key);
    if (index >= 0) {
        const auto& shown = normalSpans_[static_cast<std::size_t>(index)];
        const std::int64_t id = shown.id;
        if (shown.automatic) {
            // Den automatiska beräkningen går bara att visa, och tabellen den kommer ur att gå till.
            const Stage stage = shown.automatic->stage;
            const int firstRow = shown.automatic->firstRow;
            byggPmMenu_.addItem("Visa…").onClick = [this, id] { openNormalSpanDialog(NsOpen::Existing, id, ""); };
            byggPmMenu_.addItem("Gå till " + std::string(kalkyl::projectdb::poleTableName(stage))).onClick =
                [this, stage, firstRow] { showPoleTab(stage, firstRow); };
        } else if (readOnly()) {
            byggPmMenu_.addItem("Visa…").onClick = [this, id] {
                openNormalSpanDialog(NsOpen::Existing, id, "");
            };
        } else {
            byggPmMenu_.addItem("Ändra…").onClick = [this, id] {
                openNormalSpanDialog(NsOpen::Existing, id, "");
            };
            byggPmMenu_.addItem("Koppla bort").onClick = [this, key] {
                auto done = kalkyl::projectdb::unlinkDocRow(*project_, key);
                if (!done)
                    glaze::messageBox(*this, done.error().message, "Kalkyl", glaze::MessageBoxButtons::OK,
                                      glaze::MessageBoxType::Error);
                reloadAfterChange();
            };
            byggPmMenu_.addSeparator();
            byggPmMenu_.addItem("Ta bort…").onClick = [this, id] { removeNormalSpanAsked(id); };
        }
    } else {
        if (readOnly())
            return;
        byggPmMenu_.addItem("Lägg till…").onClick = [this, key] {
            openNormalSpanDialog(NsOpen::New, 0, key);
        };

        // Undermenyn har en post per beräkning, också de som redan visas på andra rader. De
        // automatiska beräkningarna går inte att koppla om och visas inte.
        glaze::MenuItem& link = byggPmMenu_.addSubmenu("Koppla befintlig");
        link.enabled = std::any_of(normalSpans_.begin(), normalSpans_.end(),
                                   [](const auto& ns) { return !ns.automatic; });
        for (std::size_t i = 0; i < normalSpans_.size(); ++i) {
            const auto& ns = normalSpans_[i];
            if (ns.automatic)
                continue;
            const auto& calc = nsCalcs_[i];
            std::string text = rangeText(ns, calc) + " · ";
            text += calc.result ? kalkyl::tabletext::formatDecimal(calc.result->an, 1) + " m" : std::string("fel");
            text += " · " + (ns.docKeys.empty() ? std::string("ej kopplad") : shortRowsText(ns));
            glaze::MenuItem entry;
            entry.text = text;
            const std::int64_t id = ns.id;
            entry.onClick = [this, id, key] {
                auto done = kalkyl::projectdb::linkNormalSpan(*project_, id, key);
                if (!done)
                    glaze::messageBox(*this, done.error().message, "Kalkyl", glaze::MessageBoxButtons::OK,
                                      glaze::MessageBoxType::Error);
                reloadAfterChange();
            };
            link.submenu.push_back(std::move(entry));
        }

        byggPmMenu_.addSeparator();
        byggPmMenu_.addItem("Manuellt värde").onClick = [this, row] {
            byggPmGrid.setCurrentCell(row, kValueColumn);
            byggPmGrid.beginEdit();
        };
    }
    byggPmMenu_.popupAt(byggPmGrid, e.x, e.y);
}

// Öppnar formuläret modalt. En ny beräkning kopplas till raden rowKey när användaren trycker OK.
// Efteråt läses uppgifterna och beräkningarna om, eftersom en koppling tömmer radens manuella
// värde, och en sparad beräkning väljs i listan.
void MainWindow::openNormalSpanDialog(NsOpen mode, std::int64_t id, const std::string& rowKey)
{
    commitEdits();
    NormalSpanDialog dlg;
    dlg.setProject(*project_);
    switch (mode) {
    case NsOpen::New:      dlg.setNew(rowKey); break;
    case NsOpen::Existing: dlg.setExisting(id); break;
    case NsOpen::Copy:     dlg.setCopyOf(id); break;
    }
    dlg.setDocRowLabels(docRowLabels());
    dlg.setReadOnly(readOnly());
    dlg.run(*this);
    const auto saved = dlg.savedId();

    reloadAfterChange();
    if (saved) {
        const auto it = std::find(nsListIds_.begin(), nsListIds_.end(), *saved);
        if (it != nsListIds_.end()) {
            const int row = static_cast<int>(it - nsListIds_.begin());
            nsLista.setSelectedIndex(row);
            nsLista.ensureVisible(row);
            updateNsButtons();
        }
    }
}

// Frågar Ja/Nej och tar bort beräkningen. Frågan säger hur många rader i Dokumentation som visar
// den och att de visar - efteråt.
void MainWindow::removeNormalSpanAsked(std::int64_t id)
{
    std::size_t index = normalSpans_.size();
    for (std::size_t i = 0; i < normalSpans_.size(); ++i)
        if (normalSpans_[i].id == id)
            index = i;
    if (index == normalSpans_.size())
        return;
    const auto& ns = normalSpans_[index];
    const auto& calc = nsCalcs_[index];
    if (ns.automatic)
        return;

    std::string text = "Ta bort normalspannsberäkningen " + rangeText(ns, calc) + " (";
    if (calc.result)
        text += std::to_string(calc.result->spanCount) + " spann, aₙ " +
                kalkyl::tabletext::formatDecimal(calc.result->an, 1) + " m";
    else
        text += "beräkningen har fel";
    text += ") ur projektet?" + kNl + kNl;

    std::vector<std::string> rows;
    for (const auto& d : kByggPmRows) {
        if (!d.ns)
            continue;
        const std::string key = rowKey(d);
        if (std::find(ns.docKeys.begin(), ns.docKeys.end(), key) != ns.docKeys.end())
            rows.push_back(fullDocLabel(key));
    }
    if (rows.empty()) {
        text += "Den visas inte i Dokumentation.";
    } else if (rows.size() == 1) {
        text += "Den visas på raden " + rows[0] + ", som visar - efteråt.";
    } else {
        text += "Den visas på " + std::to_string(rows.size()) + " rader i Dokumentation, som visar - efteråt.";
        for (const auto& r : rows)
            text += kNl + r;
    }

    if (glaze::messageBox(*this, text, "Ta bort beräkning", glaze::MessageBoxButtons::YesNo,
                          glaze::MessageBoxType::Warning) != glaze::DialogResult::Yes)
        return;
    auto done = kalkyl::projectdb::removeNormalSpan(*project_, id);
    if (!done)
        glaze::messageBox(*this, done.error().message, "Kalkyl", glaze::MessageBoxButtons::OK,
                          glaze::MessageBoxType::Error);
    reloadAfterChange();
}

// Bygger listan i fliken Normalspann: en rad per beräkning med de tio kolumnerna, gul växlande
// radton (lila eller rosa med Sync-bild för en automatisk beräkning) och sorteringsnycklar för
// talkolumnerna. Den tidigare valda beräkningen väljs igen.
void MainWindow::fillNormalSpanList()
{
    std::optional<std::int64_t> previous;
    const int selected = nsLista.selectedIndex();
    if (selected >= 0 && static_cast<std::size_t>(selected) < nsListIds_.size())
        previous = nsListIds_[static_cast<std::size_t>(selected)];

    std::vector<glaze::ListView::Row> rows;
    nsListIds_.clear();
    for (std::size_t i = 0; i < normalSpans_.size(); ++i) {
        const auto& ns = normalSpans_[i];
        const auto& calc = nsCalcs_[i];
        const auto poles = polesOf(ns, calc);
        glaze::ListView::Row row;
        if (ns.automatic)
            row.img = glaze::stockIcon(glaze::StockIcon::Sync);
        row.cells = {ns.automatic ? std::string("Automatisk") : std::string("Manuell"),
                     poleText(poles.first),
                     poleText(poles.second),
                     calc.result ? std::to_string(calc.result->spanCount) : std::string("–"),
                     calc.result ? kalkyl::tabletext::formatDecimal(calc.result->totalM, 1) : std::string("–"),
                     calc.result ? kalkyl::tabletext::formatDecimal(calc.result->an, 1) : std::string("–"),
                     calc.result && calc.result->anDeltaH ? kalkyl::tabletext::formatDecimal(*calc.result->anDeltaH, 1)
                                                          : std::string("–"),
                     calc.result ? std::to_string(kalkyl::automode::deviationCount(*calc.result)) : std::string("Fel"),
                     shortRowsText(ns),
                     ns.note};
        rows.push_back(std::move(row));
        nsListIds_.push_back(ns.id);
    }
    nsLista.setRows(std::move(rows));

    for (std::size_t i = 0; i < normalSpans_.size(); ++i) {
        const int row = static_cast<int>(i);
        const auto& calc = nsCalcs_[i];
        if (calc.result) {
            nsLista.setSortKey(row, 3, calc.result->spanCount);
            nsLista.setSortKey(row, 4, calc.result->totalM);
            nsLista.setSortKey(row, 5, calc.result->an);
            nsLista.setSortKey(row, 6, calc.result->anDeltaH.value_or(0));
            nsLista.setSortKey(row, 7, kalkyl::automode::deviationCount(*calc.result));
        }
        const gfx::Color tone = calcTone(normalSpans_[i].automatic, i);
        for (int col = 0; col < nsLista.columnCount(); ++col)
            nsLista.setCellColor(row, col, tone, std::nullopt);
    }

    if (previous) {
        const auto it = std::find(nsListIds_.begin(), nsListIds_.end(), *previous);
        if (it != nsListIds_.end())
            nsLista.setSelectedIndex(static_cast<int>(it - nsListIds_.begin()));
    }
    updateNsButtons();
}

// Aktiverar knapparna efter valet och skrivskyddat läge. Ändra heter Visa… skrivskyddat. Listan
// får en tooltip om den valda beräkningen: avvikelser per kontroll och raderna den visas på.
void MainWindow::updateNsButtons()
{
    const int selected = nsLista.selectedIndex();
    const bool has = selected >= 0 && static_cast<std::size_t>(selected) < normalSpans_.size();
    const bool write = !readOnly();

    const auto set = [](glaze::Button& b, bool on) {
        if (on)
            b.enable();
        else
            b.disable();
    };
    const bool automatic = has && normalSpans_[static_cast<std::size_t>(selected)].automatic;
    set(nsNyBtn, write);
    set(nsAndraBtn, has);
    set(nsKopieraBtn, has && write);
    set(nsTaBortBtn, has && write && !automatic);
    nsAndraBtn.setText(write && !automatic ? "Ändra…" : "Visa…");

    std::string tip;
    if (has) {
        const auto& ns = normalSpans_[static_cast<std::size_t>(selected)];
        const auto& calc = nsCalcs_[static_cast<std::size_t>(selected)];
        if (ns.automatic)
            tip = ns.note + kNl;
        if (calc.result) {
            const auto& r = *calc.result;
            tip += "Avvikelser, 1: " + std::to_string(r.tooLongCount) + " · 2: " + std::to_string(r.tooShortCount) +
                   " · 3: " + std::to_string(r.adjacentCount) + " · 4: " + std::to_string(r.localLowCount) +
                   " · 5: " + std::to_string(r.localHighCount);
        } else {
            tip += "Beräkningen har fel: " + (ns.automatic ? autoErrorText(ns, calc) : firstError(calc));
        }
        tip += kNl;
        std::string rows;
        for (const auto& d : kByggPmRows) {
            if (!d.ns)
                continue;
            const std::string key = rowKey(d);
            if (std::find(ns.docKeys.begin(), ns.docKeys.end(), key) == ns.docKeys.end())
                continue;
            rows += kNl + fullDocLabel(key);
        }
        tip += rows.empty() ? std::string("Visas inte i Dokumentation.") : "Visas i Dokumentation på" + rows;
        if (ns.automatic)
            tip += kNl + "Automatisk: den ändras i " + std::string(kalkyl::projectdb::poleTableName(ns.automatic->stage)) +
                   " och kan inte tas bort.";
    }
    nsLista.setToolTip(tip);
}

// Ny beräkning…: en lös beräkning. Den kopplas till en rad i Dokumentation med högerklick där.
void MainWindow::nsNyBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    openNormalSpanDialog(NsOpen::New, 0, "");
}

// Ändra… (Visa…): den valda beräkningen.
void MainWindow::nsAndraBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    const int selected = nsLista.selectedIndex();
    if (selected >= 0 && static_cast<std::size_t>(selected) < nsListIds_.size())
        openNormalSpanDialog(NsOpen::Existing, nsListIds_[static_cast<std::size_t>(selected)], "");
}

// Kopiera…: en ny, lös beräkning med samma stolpar och gränser som den valda.
void MainWindow::nsKopieraBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    const int selected = nsLista.selectedIndex();
    if (selected >= 0 && static_cast<std::size_t>(selected) < nsListIds_.size())
        openNormalSpanDialog(NsOpen::Copy, nsListIds_[static_cast<std::size_t>(selected)], "");
}

// Ta bort: frågan och borttagningen görs av removeNormalSpanAsked.
void MainWindow::nsTaBortBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    const int selected = nsLista.selectedIndex();
    if (selected >= 0 && static_cast<std::size_t>(selected) < nsListIds_.size())
        removeNormalSpanAsked(nsListIds_[static_cast<std::size_t>(selected)]);
}

// Dubbelklick och Enter i listan öppnar den valda beräkningen.
void MainWindow::nsListaActivated(glaze::Widget*, glaze::ActivateArgs&)
{
    const int current = nsLista.currentRow();
    if (current >= 0 && static_cast<std::size_t>(current) < nsListIds_.size())
        openNormalSpanDialog(NsOpen::Existing, nsListIds_[static_cast<std::size_t>(current)], "");
}

// Valet i listan ändrades: knapparna och tooltipen följer det.
void MainWindow::nsListaChanged(glaze::Widget*, glaze::ChangeArgs&)
{
    updateNsButtons();
}

// Högerklick i listan. Högertrycket har redan valt raden, så den ges av contextRow().
// Skrivskyddat finns bara Visa…. Det finns ingen kopplingspost här.
void MainWindow::nsListaContextMenu(glaze::Widget*, glaze::ContextMenuArgs& e)
{
    const int row = nsLista.contextRow();
    if (row < 0 || static_cast<std::size_t>(row) >= nsListIds_.size())
        return;
    const std::int64_t id = nsListIds_[static_cast<std::size_t>(row)];
    nsMenu_.items.clear();
    if (const auto& origin = normalSpans_[static_cast<std::size_t>(row)].automatic) {
        // Den automatiska beräkningen: Visa…, Kopiera… och en väg till tabellen den kommer ur.
        const Stage stage = origin->stage;
        const int firstRow = origin->firstRow;
        nsMenu_.addItem("Visa…").onClick = [this, id] { openNormalSpanDialog(NsOpen::Existing, id, ""); };
        glaze::MenuItem& copy = nsMenu_.addItem("Kopiera…");
        copy.enabled = !readOnly();
        copy.onClick = [this, id] { openNormalSpanDialog(NsOpen::Copy, id, ""); };
        nsMenu_.addSeparator();
        nsMenu_.addItem("Gå till " + std::string(kalkyl::projectdb::poleTableName(stage))).onClick =
            [this, stage, firstRow] { showPoleTab(stage, firstRow); };
    } else if (readOnly()) {
        nsMenu_.addItem("Visa…").onClick = [this, id] { openNormalSpanDialog(NsOpen::Existing, id, ""); };
    } else {
        nsMenu_.addItem("Ändra…").onClick = [this, id] { openNormalSpanDialog(NsOpen::Existing, id, ""); };
        nsMenu_.addItem("Kopiera…").onClick = [this, id] { openNormalSpanDialog(NsOpen::Copy, id, ""); };
        nsMenu_.addSeparator();
        nsMenu_.addItem("Ta bort…").onClick = [this, id] { removeNormalSpanAsked(id); };
    }
    nsMenu_.popupAt(nsLista, e.x, e.y);
}

// Läser om alla linberäkningar och Dokumentationens uppgifter, löser upp varje beräkning mot
// dem och räknar den. Kopplade beräkningar får alltså alltid Dokumentationens aktuella värden.
// Raderna i Dokumentation och listan i fliken Linberäkning uppdateras efteråt.
void MainWindow::refreshLineCalcs()
{
    lineCalcs_.clear();
    lcResolved_.clear();
    lcCalcs_.clear();

    auto calcs = kalkyl::projectdb::lineCalcs(*project_);
    if (!calcs) {
        gfx::log("Linberäkningarna kunde inte läsas: %s", calcs.error().detail.c_str());
        glaze::messageBox(*this, "Linberäkningarna kunde inte läsas." + kNl + calcs.error().message, "Kalkyl",
                          glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
    } else {
        kalkyl::projectdb::DocLineSources sources;
        auto docs = kalkyl::projectdb::docLineSources(*project_);
        if (docs) {
            sources = std::move(docs.value());
        } else {
            gfx::log("Dokumentationens uppgifter kunde inte läsas: %s", docs.error().detail.c_str());
            glaze::messageBox(*this, "Dokumentationens uppgifter kunde inte läsas." + kNl + docs.error().message,
                              "Kalkyl", glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
        }
        lineCalcs_ = std::move(calcs.value());
        for (const auto& lc : lineCalcs_) {
            lcResolved_.push_back(kalkyl::projectdb::resolveLineInput(lc.input, lc.docSource, sources));
            lcCalcs_.push_back(kalkyl::projectdb::calculateResolved(lcResolved_.back()));
        }
    }
    showLineCalcRows();
    fillLineCalcList();
}

// Värde-cellen på linberäkningsraderna. Kopplad beräkning med resultat: stakningsmallen i en låst
// cell med Σ-bild (varningsbild när utnyttjandegraden är för hög). Utan resultat: tom cell och
// orsaken som tooltip. Ingen koppling: det manuella värdet, eller "-".
void MainWindow::showLineCalcRows()
{
    for (std::size_t r = 0; r < byggPmShown_.size(); ++r) {
        const std::size_t def = byggPmShown_[r];
        const ByggPmRowDef& d = kByggPmRows[def];
        if (!d.lc)
            continue;
        const int row = static_cast<int>(r);
        const int index = linkedLineCalcIndex(rowKey(d));

        if (index < 0) {
            byggPmGrid.setCellEditor(row, kValueColumn, numberEditor(Unit::Mall, true, readOnly()));
            byggPmGrid.setCell(row, kValueColumn, byggPmValues_[def][0]);
            byggPmGrid.setCellImage(row, kValueColumn, {});
            byggPmGrid.setCellToolTip(row, kValueColumn, readOnly() ? "" : kLcRowHint);
            continue;
        }

        const std::size_t i = static_cast<std::size_t>(index);
        const auto& lc = lineCalcs_[i];
        const auto& input = lcResolved_[i].input;
        const auto& calc = lcCalcs_[i];
        byggPmGrid.setCellEditor(row, kValueColumn, numberEditor(Unit::Mall, true, true));
        if (calc.result) {
            const std::string over = overCases(*calc.result);
            std::string tip;
            if (lc.automatic) {
                const std::string table(kalkyl::projectdb::poleTableName(lc.automatic->stage));
                tip = "Stakningsmall (lastfall 15, maxtemperatur) ur den automatiska linberäkningen: " +
                      conductorText(input) + ", aₙ " + spanText(input) + " m ur " + table + ", σ₀ " +
                      tensionText(input) + " MPa. Den ändras i " + table + " och Dokumentation.";
            } else {
                tip = std::string("Stakningsmall (lastfall 15, maxtemperatur) ur en ") +
                      (lc.docSource.empty() ? "manuell linberäkning: " : "linberäkning med indata ur Dokumentation: ") +
                      conductorText(input) + ", aₙ " + spanText(input) + " m, σ₀ " + tensionText(input) +
                      " MPa. Högerklicka för att ändra.";
            }
            if (!over.empty())
                tip += " Utnyttjandegraden är över " + shortNumber(input.constants.maxUtilizationPercent) +
                       " % i lastfall " + over + ".";
            byggPmGrid.setCell(row, kValueColumn, mallText(calc));
            const auto okIcon = lc.automatic ? glaze::StockIcon::Sync : glaze::StockIcon::Sum;
            byggPmGrid.setCellImage(row, kValueColumn,
                                    glaze::stockIcon(over.empty() ? okIcon : glaze::StockIcon::Warning));
            byggPmGrid.setCellToolTip(row, kValueColumn, tip);
        } else {
            const std::string error = firstIssueOf(calc, kalkyl::linecalc::LineIssueKind::Error);
            byggPmGrid.setCell(row, kValueColumn, "");
            byggPmGrid.setCellImage(row, kValueColumn, {});
            byggPmGrid.setCellToolTip(
                row, kValueColumn,
                !error.empty() ? "Linberäkningen har fel: " + error
                               : "Linberäkningen saknar indata: " +
                                     firstIssueOf(calc, kalkyl::linecalc::LineIssueKind::Missing));
        }
    }
}

// Bygger listan i fliken Linberäkning: en rad per beräkning med de elva kolumnerna, gul växlande
// radton och sorteringsnycklar för talkolumnerna. Kolumnerna visar de upplösta värdena, alltså
// dem som räkningen använde. Den tidigare valda beräkningen väljs igen.
void MainWindow::fillLineCalcList()
{
    std::optional<std::int64_t> previous;
    const int selected = lcLista.selectedIndex();
    if (selected >= 0 && static_cast<std::size_t>(selected) < lcListIds_.size())
        previous = lcListIds_[static_cast<std::size_t>(selected)];

    std::vector<glaze::ListView::Row> rows;
    lcListIds_.clear();
    for (std::size_t i = 0; i < lineCalcs_.size(); ++i) {
        const auto& lc = lineCalcs_[i];
        const auto& input = lcResolved_[i].input;
        const auto& calc = lcCalcs_[i];
        glaze::ListView::Row row;
        if (lc.automatic)
            row.img = glaze::stockIcon(glaze::StockIcon::Sync);
        row.cells = {conductorText(input),
                     lc.automatic ? std::string("Automatisk")
                                  : lc.docSource.empty() ? std::string("Manuell") : std::string("Dokumentation"),
                     input.mode == kalkyl::linecalc::CalcMode::New ? std::string("Ny") : std::string("Excel"),
                     spanText(input),
                     tensionText(input),
                     shortNumber(input.refTempC),
                     shortNumber(input.minTempC) + " / " + shortNumber(input.maxTempC),
                     hasLineError(calc) ? std::string("Fel") : mallText(calc),
                     utilizationText(calc),
                     shortRowsText(lc),
                     lc.note};
        rows.push_back(std::move(row));
        lcListIds_.push_back(lc.id);
    }
    lcLista.setRows(std::move(rows));

    const gfx::Color red{200, 0, 0, 255};
    for (std::size_t i = 0; i < lineCalcs_.size(); ++i) {
        const int row = static_cast<int>(i);
        const auto& input = lcResolved_[i].input;
        const auto& calc = lcCalcs_[i];
        if (input.normalSpanM)
            lcLista.setSortKey(row, 3, *input.normalSpanM);
        if (input.tensionMpa)
            lcLista.setSortKey(row, 4, *input.tensionMpa);
        lcLista.setSortKey(row, 5, input.refTempC);
        lcLista.setSortKey(row, 6, input.minTempC);
        bool over = false;
        if (calc.result) {
            lcLista.setSortKey(row, kLcMallColumn, std::round(calc.result->stakingMall));
            double best = 0;
            for (const auto& c : calc.result->cases) {
                if (c.utilizationPercent)
                    best = std::max(best, *c.utilizationPercent);
                over = over || c.overUtilization;
            }
            lcLista.setSortKey(row, kLcUtilColumn, best);
        }

        const gfx::Color tone = calcTone(lineCalcs_[i].automatic, i);
        for (int col = 0; col < lcLista.columnCount(); ++col) {
            std::optional<gfx::Color> text;
            if ((col == kLcUtilColumn && over) || (col == kLcMallColumn && hasLineError(calc)))
                text = red;
            lcLista.setCellColor(row, col, tone, text);
        }
    }

    if (previous) {
        const auto it = std::find(lcListIds_.begin(), lcListIds_.end(), *previous);
        if (it != lcListIds_.end())
            lcLista.setSelectedIndex(static_cast<int>(it - lcListIds_.begin()));
    }
    updateLcButtons();
}

// Aktiverar knapparna efter valet och skrivskyddat läge. Ändra heter Visa… skrivskyddat. Listan
// får en tooltip om den valda beräkningen: första upplysningen eller mallen, och raderna den visas på.
void MainWindow::updateLcButtons()
{
    const int selected = lcLista.selectedIndex();
    const bool has = selected >= 0 && static_cast<std::size_t>(selected) < lineCalcs_.size();
    const bool write = !readOnly();

    const auto set = [](glaze::Button& b, bool on) {
        if (on)
            b.enable();
        else
            b.disable();
    };
    const bool automatic = has && lineCalcs_[static_cast<std::size_t>(selected)].automatic;
    set(lcNyBtn, write);
    set(lcAndraBtn, has);
    set(lcKopieraBtn, has && write);
    set(lcTaBortBtn, has && write && !automatic);
    lcAndraBtn.setText(write && !automatic ? "Ändra…" : "Visa…");

    std::string tip;
    if (has) {
        const std::size_t i = static_cast<std::size_t>(selected);
        const auto& calc = lcCalcs_[i];
        const std::string error = firstIssueOf(calc, kalkyl::linecalc::LineIssueKind::Error);
        const std::string missing = firstIssueOf(calc, kalkyl::linecalc::LineIssueKind::Missing);
        const std::string warning = firstIssueOf(calc, kalkyl::linecalc::LineIssueKind::Warning);
        if (automatic)
            tip = lineCalcs_[i].note + kNl;
        if (!error.empty()) {
            tip += "Linberäkningen har fel: " + error;
        } else if (!missing.empty()) {
            tip += "Linberäkningen saknar indata: " + missing;
        } else if (calc.result) {
            tip += "Stakningsmall " + mallText(calc) + " · Högsta utnyttjandegrad " + utilizationText(calc);
            if (!warning.empty())
                tip += kNl + warning;
        }
        tip += kNl;
        std::string rows;
        for (const auto& d : kByggPmRows) {
            if (!d.lc)
                continue;
            const std::string key = rowKey(d);
            const auto& keys = lineCalcs_[i].docKeys;
            if (std::find(keys.begin(), keys.end(), key) == keys.end())
                continue;
            rows += kNl + fullDocLabel(key);
        }
        tip += rows.empty() ? std::string("Visas inte i Dokumentation.") : "Visas i Dokumentation på" + rows;
        if (automatic)
            tip += kNl + "Automatisk: den ändras i " +
                   std::string(kalkyl::projectdb::poleTableName(lineCalcs_[i].automatic->stage)) +
                   " och kan inte tas bort.";
    }
    lcLista.setToolTip(tip);
}

// Öppnar formuläret modalt. rowKey kopplar en ny beräkning till en rad i Dokumentation när
// användaren trycker OK. Läser om allt efteråt och väljer en ny sparad beräkning i listan.
void MainWindow::openLineCalcDialog(LcOpen mode, std::int64_t id, const std::string& rowKey)
{
    commitEdits();
    LineCalcDialog dlg;
    dlg.setProject(*project_);
    dlg.setSystemDb(*sys_);
    switch (mode) {
    case LcOpen::New:             dlg.setNew("", false); break;
    case LcOpen::NewManualForRow: dlg.setNew(rowKey, false); break;
    case LcOpen::Existing:        dlg.setExisting(id); break;
    case LcOpen::Copy:            dlg.setCopyOf(id); break;
    }
    dlg.setDocRowLabels(lineCalcRowLabels());
    dlg.setReadOnly(readOnly());
    dlg.run(*this);
    const auto saved = dlg.savedId();

    reloadAfterChange();
    if (saved) {
        const auto it = std::find(lcListIds_.begin(), lcListIds_.end(), *saved);
        if (it != lcListIds_.end()) {
            const int row = static_cast<int>(it - lcListIds_.begin());
            lcLista.setSelectedIndex(row);
            lcLista.ensureVisible(row);
            updateLcButtons();
        }
    }
}

// Skapar en kopplad linberäkning för raden rowKey: förvalen för en ny beräkning, och linan, aₙ,
// σ₀ och temperaturerna ur Dokumentation. Raden visar mallen direkt, eller "-" med orsaken när
// något saknas i Dokumentation. Beräkningen väljs i fliken Linberäkning.
void MainWindow::addLinkedLineCalc(const std::string& rowKey)
{
    commitEdits();
    kalkyl::projectdb::LineCalc lc;
    lc.input = kalkyl::linecalc::newLineInput();
    lc.docSource = rowKey;
    const auto saved = kalkyl::projectdb::saveLineCalc(*project_, lc, rowKey);
    if (!saved) {
        gfx::log("Linberäkningen kunde inte sparas: %s", saved.error().detail.c_str());
        glaze::messageBox(*this, saved.error().message, "Kalkyl", glaze::MessageBoxButtons::OK,
                          glaze::MessageBoxType::Error);
        return;
    }
    reloadAfterChange();
    const auto it = std::find(lcListIds_.begin(), lcListIds_.end(), saved.value());
    if (it != lcListIds_.end()) {
        lcLista.setSelectedIndex(static_cast<int>(it - lcListIds_.begin()));
        updateLcButtons();
    }
}

// Frågar Ja/Nej och tar bort beräkningen. Frågan säger vilka rader i Dokumentation som visar den
// och att de visar - efteråt.
void MainWindow::removeLineCalcAsked(std::int64_t id)
{
    std::size_t index = lineCalcs_.size();
    for (std::size_t i = 0; i < lineCalcs_.size(); ++i)
        if (lineCalcs_[i].id == id)
            index = i;
    if (index == lineCalcs_.size())
        return;
    const auto& lc = lineCalcs_[index];
    const auto& calc = lcCalcs_[index];
    if (lc.automatic)
        return;

    std::string text = "Ta bort linberäkningen " + conductorText(lcResolved_[index].input) + " (" +
                       (lc.docSource.empty() ? "Manuell" : "Indata ur Dokumentation") + ", ";
    if (calc.result)
        text += "Mall " + mallText(calc);
    else
        text += hasLineError(calc) ? "beräkningen har fel" : "beräkningen saknar indata";
    text += ") ur projektet?" + kNl + kNl;

    std::vector<std::string> rows;
    for (const auto& d : kByggPmRows) {
        if (!d.lc)
            continue;
        const std::string key = rowKey(d);
        if (std::find(lc.docKeys.begin(), lc.docKeys.end(), key) != lc.docKeys.end())
            rows.push_back(fullDocLabel(key));
    }
    if (rows.empty()) {
        text += "Den visas inte i Dokumentation.";
    } else if (rows.size() == 1) {
        text += "Den visas på raden " + rows[0] + ", som visar - efteråt.";
    } else {
        text += "Den visas på " + std::to_string(rows.size()) + " rader i Dokumentation, som visar - efteråt:";
        for (const auto& r : rows)
            text += kNl + r;
    }

    if (glaze::messageBox(*this, text, "Ta bort beräkning", glaze::MessageBoxButtons::YesNo,
                          glaze::MessageBoxType::Warning) != glaze::DialogResult::Yes)
        return;
    auto done = kalkyl::projectdb::removeLineCalc(*project_, id);
    if (!done)
        glaze::messageBox(*this, done.error().message, "Kalkyl", glaze::MessageBoxButtons::OK,
                          glaze::MessageBoxType::Error);
    reloadAfterChange();
}

// Ny beräkning…: en lös, manuell beräkning. Den kopplas till en rad i Dokumentation med högerklick där.
void MainWindow::lcNyBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    openLineCalcDialog(LcOpen::New, 0, "");
}

// Ändra… (Visa…): den valda beräkningen.
void MainWindow::lcAndraBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    const int selected = lcLista.selectedIndex();
    if (selected >= 0 && static_cast<std::size_t>(selected) < lcListIds_.size())
        openLineCalcDialog(LcOpen::Existing, lcListIds_[static_cast<std::size_t>(selected)], "");
}

// Kopiera…: en ny, lös och manuell beräkning med samma värden som den valda.
void MainWindow::lcKopieraBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    const int selected = lcLista.selectedIndex();
    if (selected >= 0 && static_cast<std::size_t>(selected) < lcListIds_.size())
        openLineCalcDialog(LcOpen::Copy, lcListIds_[static_cast<std::size_t>(selected)], "");
}

// Ta bort: frågan och borttagningen görs av removeLineCalcAsked.
void MainWindow::lcTaBortBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    const int selected = lcLista.selectedIndex();
    if (selected >= 0 && static_cast<std::size_t>(selected) < lcListIds_.size())
        removeLineCalcAsked(lcListIds_[static_cast<std::size_t>(selected)]);
}

// Dubbelklick och Enter i listan öppnar den valda beräkningen.
void MainWindow::lcListaActivated(glaze::Widget*, glaze::ActivateArgs&)
{
    const int current = lcLista.currentRow();
    if (current >= 0 && static_cast<std::size_t>(current) < lcListIds_.size())
        openLineCalcDialog(LcOpen::Existing, lcListIds_[static_cast<std::size_t>(current)], "");
}

// Valet i listan ändrades: knapparna och tooltipen följer det.
void MainWindow::lcListaChanged(glaze::Widget*, glaze::ChangeArgs&)
{
    updateLcButtons();
}

// Högerklick i listan. Högertrycket har redan valt raden, så den ges av contextRow().
// Skrivskyddat finns bara Visa…. Det finns ingen kopplingspost här.
void MainWindow::lcListaContextMenu(glaze::Widget*, glaze::ContextMenuArgs& e)
{
    const int row = lcLista.contextRow();
    if (row < 0 || static_cast<std::size_t>(row) >= lcListIds_.size())
        return;
    const std::int64_t id = lcListIds_[static_cast<std::size_t>(row)];
    lcMenu_.items.clear();
    if (const auto& origin = lineCalcs_[static_cast<std::size_t>(row)].automatic) {
        // Den automatiska beräkningen: Visa…, Kopiera… och en väg till tabellen den kommer ur.
        const Stage stage = origin->stage;
        const int firstRow = origin->firstRow;
        lcMenu_.addItem("Visa…").onClick = [this, id] { openLineCalcDialog(LcOpen::Existing, id, ""); };
        glaze::MenuItem& copy = lcMenu_.addItem("Kopiera…");
        copy.enabled = !readOnly();
        copy.onClick = [this, id] { openLineCalcDialog(LcOpen::Copy, id, ""); };
        lcMenu_.addSeparator();
        lcMenu_.addItem("Gå till " + std::string(kalkyl::projectdb::poleTableName(stage))).onClick =
            [this, stage, firstRow] { showPoleTab(stage, firstRow); };
    } else if (readOnly()) {
        lcMenu_.addItem("Visa…").onClick = [this, id] { openLineCalcDialog(LcOpen::Existing, id, ""); };
    } else {
        lcMenu_.addItem("Ändra…").onClick = [this, id] { openLineCalcDialog(LcOpen::Existing, id, ""); };
        lcMenu_.addItem("Kopiera…").onClick = [this, id] { openLineCalcDialog(LcOpen::Copy, id, ""); };
        lcMenu_.addSeparator();
        lcMenu_.addItem("Ta bort…").onClick = [this, id] { removeLineCalcAsked(id); };
    }
    lcMenu_.popupAt(lcLista, e.x, e.y);
}

// Arkiv > Spara (Ctrl+S). Gör inget skrivskyddat. En pågående sparning och ett oförändrat
// projekt ger en rad i sparpanelen. Annars sparas det som redigeras först och sedan publiceras.
void MainWindow::saveClicked()
{
    if (readOnly())
        return;
    if (saving_) {
        statusBar.setPanelText(savePanel_, "Sparning pågår…");
        return;
    }
    commitEdits();
    if (!project_->isModified()) {
        statusBar.setPanelText(savePanel_, "Inget att spara.");
        return;
    }
    startSave(SaveKind::Manual);
}

// Tick från den automatiska sparningen. Hoppar över skrivskyddat, pågående sparning, avstängning
// efter konflikt och ett oförändrat projekt. Rör inte det som redigeras: bara arbetskopian sparas.
void MainWindow::autosaveTimerTick(glaze::Timer*, glaze::TimerArgs&)
{
    if (readOnly() || saving_ || autosaveBlocked_ || !project_->isModified())
        return;
    startSave(SaveKind::Auto);
}

// Inställningar > Automatisk sparning. Valet sparas per användare i systemdatabasen. Ett fel
// visas i statusraden, och valet gäller ändå under sessionen. Timern startas om.
void MainWindow::autosaveChosen(int minutes)
{
    autosaveMinutes_ = minutes;
    auto saved = sys_->setAutosaveMinutes(minutes);
    if (!saved) {
        gfx::log("Inställningen kunde inte sparas: %s", saved.error().detail.c_str());
        statusBar.setPanelText(savePanel_, "Inställningen kunde inte sparas. " + saved.error().message);
    }
    restartAutosave();
}

// Stoppar timern och startar den igen med inställningens intervall, om den automatiska sparningen
// är på, projektet inte är skrivskyddat och ingen konflikt har stängt av den.
void MainWindow::restartAutosave()
{
    autosaveTimer.stop();
    if (autosaveMinutes_ <= 0 || readOnly() || autosaveBlocked_)
        return;
    autosaveTimer.setInterval(autosaveMinutes_ * 60000);
    autosaveTimer.start();
}

// Titeln visar projektnamnet, en stjärna när projektet är ändrat, versionen och skrivskyddat.
// Sparpanelen visar "Ej sparat" när projektet är ändrat och senaste utfallet inte var ett fel,
// och annars senaste utfallet. Under en sparning visar den "Sparar…" och lämnas orörd.
void MainWindow::updateTitle()
{
    const bool modified = project_->isModified();
    setTitle(project_->info().name + (modified ? " *" : "") + " – Kalkyl " + KALKYL_VERSION +
             (readOnly() ? " (skrivskyddat)" : ""));
    if (saving_ || savePanel_ < 0)
        return;
    statusBar.setPanelText(savePanel_, (modified && !saveStatusIsError_) ? std::string("Ej sparat") : saveStatus_);
}

// Publicerar projektet. Bilden tas på UI-tråden och publiceras i en Worker. Utfallet tas emot
// på UI-tråden: lyckat ger ny bas och en rad i sparpanelen, fel ger en ruta (Ctrl+S och stängning)
// eller bara en rad i statusraden (automatiskt). En konflikt stänger av den automatiska sparningen.
// Pågår redan en sparning görs inget: dess utfall gäller, också för en väntande stängning.
void MainWindow::startSave(SaveKind kind)
{
    if (saving_)
        return;
    auto snap = project_->snapshot();
    if (!snap) {
        gfx::log("Bilden kunde inte tas: %s", snap.error().detail.c_str());
        if (kind == SaveKind::Auto) {
            saveStatus_ = "Automatisk sparning misslyckades " + clockText() + ": " + snap.error().message;
            saveStatusIsError_ = true;
            updateTitle();
        } else {
            closeAfterSave_ = false;
            if (kind == SaveKind::Closing) {
                outcome_ = Outcome::Exit;
                restartAutosave();
            }
            glaze::messageBox(*this, "Projektet kunde inte sparas." + kNl + snap.error().message, "Kalkyl",
                              glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
        }
        return;
    }

    saving_ = true;
    statusBar.setPanelText(savePanel_, "Sparar…");
    menuBar.setItemEnabled({"Arkiv", "Spara"}, false);

    const kalkyl::projectdb::Snapshot image = snap.value();
    saveWorker_.run(
        [image](std::stop_token stop) { return kalkyl::projectdb::ProjectDb::publish(image, stop); },
        [this, image, kind](glaze::threads::Result<kalkyl::core::Result<kalkyl::platform::FileStamp>>& r) {
            saving_ = false;
            if (!readOnly())
                menuBar.setItemEnabled({"Arkiv", "Spara"}, true);
            if (r.cancelled())
                return;

            // Lyckat: den nya basen och en rad i sparpanelen. Stängs fönstret efter sparningen
            // bekräftas stängningen bara om inget ändrats under tiden.
            if (r && *r) {
                project_->published(image, (*r).value());
                saveStatus_ = (kind == SaveKind::Auto ? "Sparat automatiskt " : "Sparat ") + clockText();
                saveStatusIsError_ = false;
                updateTitle();
                if (closeAfterSave_) {
                    closeAfterSave_ = false;
                    if (!project_->isModified())
                        closingConfirmed_ = true;
                    close();
                }
                return;
            }

            // Fel: bilden tas bort och felet visas efter hur sparningen startades.
            static_cast<void>(kalkyl::platform::removeFile(image.localFile));
            const bool conflict = r && (*r).error().code == kalkyl::core::ErrorCode::Conflict;
            const std::string message = !r ? "Oväntat fel: " + r.error() : (*r).error().message;
            if (kind == SaveKind::Auto) {
                saveStatus_ = "Automatisk sparning misslyckades " + clockText() + ": " + message;
                saveStatusIsError_ = true;
                if (conflict) {
                    autosaveBlocked_ = true;
                    autosaveTimer.stop();
                    saveStatus_ = "Automatisk sparning avstängd. Projektfilen har ändrats av någon annan. "
                                  "Spara med Ctrl+S för mer information.";
                }
                updateTitle();
                if (closeAfterSave_) {
                    closeAfterSave_ = false;
                    close();
                }
                return;
            }
            closeAfterSave_ = false;
            outcome_ = Outcome::Exit;
            if (kind == SaveKind::Closing)
                restartAutosave();
            saveStatus_ = "Sparningen misslyckades " + clockText();
            saveStatusIsError_ = true;
            updateTitle();
            glaze::messageBox(*this, "Projektet kunde inte sparas." + kNl + message, "Kalkyl",
                              glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
        });
}

// Fönstret stängs. Oförändrat, skrivskyddat eller bekräftat ger ingen fråga. Under en sparning
// väntas den in. Annars frågas Ja (spara och stäng), Nej (kasta ändringarna) eller Avbryt.
// Avbryt gör att ett senare kryss avslutar programmet i stället för att gå till väljaren.
// Timern står still medan frågan visas, så att ingen automatisk sparning startar under den.
void MainWindow::onClosing(glaze::Widget*, glaze::CloseArgs& e)
{
    if (closingConfirmed_) {
        autosaveTimer.stop();
        stopPoleMate();
        return;
    }
    commitEdits();
    if (readOnly() || !project_->isModified()) {
        autosaveTimer.stop();
        stopPoleMate();
        return;
    }
    if (saving_) {
        e.cancel = true;
        closeAfterSave_ = true;
        statusBar.setPanelText(savePanel_, "Stänger när sparningen är klar…");
        return;
    }

    autosaveTimer.stop();
    const auto answer = glaze::messageBox(
        *this, "Projektet har ändringar som inte är sparade. Vill du spara dem innan projektet stängs?",
        "Spara projektet", glaze::MessageBoxButtons::YesNoCancel, glaze::MessageBoxType::Warning);
    if (answer == glaze::DialogResult::Yes) {
        e.cancel = true;
        closeAfterSave_ = true;
        startSave(SaveKind::Closing);
    } else if (answer != glaze::DialogResult::No) {
        e.cancel = true;
        outcome_ = Outcome::Exit;
        restartAutosave();
    } else {
        stopPoleMate();
    }
}

// Namnlistens lägesknapp: System -> Mörkt -> Ljust -> System.
// Logiken delas med väljaren via kalkyl::appearance.
void MainWindow::themeBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    kalkyl::appearance::cycle(*this, themeBtn, *sys_);
}

// Arkiv > Stäng projekt: main stänger projektet och visar väljaren igen.
// close() verkställs uppskjutet av GlazeUI, och onClosing frågar om osparade ändringar.
void MainWindow::closeProjectClicked()
{
    outcome_ = Outcome::CloseProject;
    close();
}

// Arkiv > Avsluta: stänger fönstret och därmed programmet.
// Samma resultat som krysset.
void MainWindow::exitClicked()
{
    outcome_ = Outcome::Exit;
    close();
}

// Hjälp > Om Kalkyl: öppnar AboutDialog med ikonen, versionen, underlaget och copyright.
void MainWindow::aboutClicked()
{
    AboutDialog dlg;
    dlg.run(*this);
}

// ---------------------------------------------------------------------------------------------
// Fliken Sammanslagning: stolpar, gemensamma värden och spann. Beräkningen och listan kommer ur
// libs/clashCalc, lagringen ur projectdb, och svaren räknas i clashWorker_ på spannens signatur.
// ---------------------------------------------------------------------------------------------

namespace {

namespace cc = kalkyl::clashcalc;

// Färgerna för svaret per spann och för stolparnas status.
const gfx::Color kClashGreen{40, 150, 70, 255};
const gfx::Color kClashRed{215, 60, 60, 255};
const gfx::Color kClashAmber{225, 140, 30, 255};
const gfx::Color kClashGray{128, 128, 128, 255};

// Spänningsnivåerna i rullistans ordning: nyckeln som sparas och värdet i kV.
constexpr std::array<const char*, 5> kVoltageKeys = {"72.5", "145", "170", "245", "420"};
constexpr std::array<double, 5> kVoltageValues = {72.5, 145, 170, 245, 420};

// Spanntabellens kolumner för resultatet och anmärkningen.
constexpr int kClashResultColumn = 8;
constexpr int kClashNoteColumn = 9;

// Tänder eller släcker en widget (enable och disable är de publika vägarna).
void setOn(glaze::Widget& widget, bool on)
{
    if (on)
        widget.enable();
    else
        widget.disable();
}

// Talet med decimalkomma och ett fast antal decimaler.
std::string meters(double value, int decimals = 2)
{
    return kalkyl::tabletext::formatDecimal(value, decimals);
}

// Kanonisk decimaltext som visas med decimalkomma (decimalerna som de skrevs).
std::string showNumber(const std::string& canonical)
{
    return kalkyl::tabletext::formatDecimalText(canonical);
}

// Ett tal som kanonisk decimaltext (punkt som decimaltecken, kortaste exakta form).
std::string canonicalNumber(double value)
{
    return kalkyl::tabletext::formatDecimal(value, -1, '.');
}

// Texterna skilda med skilj, utan tomma.
std::string joinTexts(const std::vector<std::string>& texts, const std::string& separator)
{
    std::string out;
    for (const auto& t : texts) {
        if (t.empty())
            continue;
        if (!out.empty())
            out += separator;
        out += t;
    }
    return out;
}

// Linans namn, stadiet och lastfallet för ett minsta avstånd, till tooltipen.
std::string closestText(const std::string& title, const cc::Closest& c)
{
    const auto stage = [](cc::Stage s) { return s == cc::Stage::Ei ? "Ei" : "Ep"; };
    return title + ": " + meters(c.distanceM, 3) + " m, " + cc::wireName(c.a) + " " + c.caseA + " (" + stage(c.stageA) +
           ") mot " + cc::wireName(c.b) + " " + c.caseB + " (" + stage(c.stageB) + "), Case " + std::to_string(c.caseNo) +
           ", " + (c.wind == cc::Wind::Left ? "vänster" : "höger") + " vind";
}

// Linans rad i Gemensamt: namn, aₙ, σ₀ och max temp, eller att linan saknas.
std::string wireSummary(const std::string& title, const std::optional<kalkyl::linecalc::LineInput>& line)
{
    if (!line)
        return title + " saknas";
    std::string text = title + " " + (line->conductor ? line->conductor->name : std::string("–"));
    text += " · aₙ " + (line->normalSpanM ? meters(*line->normalSpanM, 1) + " m" : std::string("–"));
    text += " · σ₀ " + (line->tensionMpa ? meters(*line->tensionMpa, 0) + " MPa" : std::string("–"));
    text += " · max temp " + meters(line->maxTempC, 0) + " °C";
    return text;
}

// Ett sparat tal (kanonisk decimaltext), tomt när fältet är tomt eller ogiltigt.
std::optional<double> storedNumber(const std::string& canonical)
{
    if (canonical.empty())
        return std::nullopt;
    return kalkyl::tabletext::parseDecimal(canonical);
}

// Ritningens geometri för stolpen: punkterna relativt FAS2 när både X och Z är ifyllda, kedjan per
// fas och topplinehållaren, och delledarna ur Dokumentationens konfiguration med de gemensamma
// avstånden eller arkets förval (duplex 0,225, triplex 0,3 och 0,52), som i beräkningen.
kalkyl::clashgeometryview::PoleGeometry poleGeometryOf(const cc::StoredPole& pole, const std::optional<cc::Bundle>& bundle,
                                                       const cc::StoredSettings& settings)
{
    namespace gv = kalkyl::clashgeometryview;
    const auto point = [](const std::string& x, const std::string& z) -> std::optional<gv::Point> {
        const auto px = storedNumber(x);
        const auto pz = storedNumber(z);
        if (!px || !pz)
            return std::nullopt;
        return gv::Point{*px, *pz};
    };
    gv::PoleGeometry g;
    g.phase1 = point(pole.phase1X, pole.phase1Z);
    g.phase3 = point(pole.phase3X, pole.phase3Z);
    g.top1 = point(pole.top1X, pole.top1Z);
    g.top2 = point(pole.top2X, pole.top2Z);
    g.tension = pole.chain == cc::Chain::Tension;
    for (std::size_t i = 0; i < 3; ++i)
        g.chainLengthM[i] = storedNumber(pole.chainLengthM[i]);
    g.holderLengthM = storedNumber(pole.topHolderLengthM);
    if (bundle == cc::Bundle::Duplex) {
        g.bundleCount = 2;
        g.bundleHorizontalM = storedNumber(settings.bundleHorizontalM).value_or(0.225);
    } else if (bundle == cc::Bundle::Triplex) {
        g.bundleCount = 3;
        g.bundleHorizontalM = storedNumber(settings.bundleHorizontalM).value_or(0.3);
        g.bundleVerticalM = storedNumber(settings.bundleVerticalM).value_or(0.52);
    }
    return g;
}

} // namespace

// Sant när fliken Sammanslagning är framme. Då räknas spannen som saknar svar.
bool MainWindow::clashTabShown() const
{
    return flikar.selectedIndex() == flikar.pageIndex(smslSida);
}

// Flikbytet: visas Sammanslagning läses allt om, och spannen som saknar svar räknas.
void MainWindow::flikarChanged(glaze::Widget*, glaze::ChangeArgs&)
{
    if (clashTabShown())
        refreshClash();
    if (localIceTabShown())
        refreshLocalIce();
}

// Den sparade posten för raden rowId, eller en tom post med Häng.
cc::StoredPole MainWindow::storedPoleOf(std::int64_t rowId) const
{
    for (const auto& pole : clashPoles_)
        if (pole.rowId == rowId)
            return pole;
    cc::StoredPole empty;
    empty.rowId = rowId;
    return empty;
}

// Läser sammanslagningens data, bygger listan, spannen och signaturerna, fyller fliken och startar
// beräkningen. Körs efter varje ändring som kan påverka ett spann.
void MainWindow::refreshClash()
{
    if (!beforeGrid_ || !afterGrid_)
        return;

    if (auto s = kalkyl::projectdb::clashSettings(*project_)) {
        clashSettings_ = std::move(s).value();
    } else {
        gfx::log("Sammanslagningens inställningar kunde inte läsas: %s", s.error().detail.c_str());
        setPoleStatus("Sammanslagningens inställningar kunde inte läsas: " + s.error().message);
    }
    if (auto p = kalkyl::projectdb::clashPoles(*project_)) {
        clashPoles_ = std::move(p).value();
    } else {
        gfx::log("Sammanslagningens stolpar kunde inte läsas: %s", p.error().detail.c_str());
        setPoleStatus("Sammanslagningens stolpar kunde inte läsas: " + p.error().message);
    }
    if (auto sp = kalkyl::projectdb::clashSpans(*project_)) {
        clashSpans_ = std::move(sp).value();
    } else {
        gfx::log("Sammanslagningens linhöjder kunde inte läsas: %s", sp.error().detail.c_str());
        setPoleStatus("Sammanslagningens linhöjder kunde inte läsas: " + sp.error().message);
    }
    if (auto h = kalkyl::projectdb::lineHeights(*project_)) {
        clashHeights_ = std::move(h).value();
    } else {
        gfx::log("Linhöjderna kunde inte läsas: %s", h.error().detail.c_str());
        setPoleStatus("Linhöjderna kunde inte läsas: " + h.error().message);
    }
    if (auto d = kalkyl::projectdb::docLineSources(*project_)) {
        clashLines_ = kalkyl::projectdb::clashLines(d.value());
    } else {
        gfx::log("Dokumentationens uppgifter kunde inte läsas: %s", d.error().detail.c_str());
        clashLines_ = {};
    }

    const auto& before = beforeGrid_->rows();
    const auto& after = afterGrid_->rows();
    clashList_ = cc::poleList(before, after, clashPoles_);
    clashPlan_ = cc::planSpans(before, after, clashPoles_, clashSpans_, clashSettings_, clashHeights_, clashLines_);

    // Gamla svar kan komma tillbaka när indatat ändras tillbaka, så de sparas. Växer tabellen för
    // mycket behålls bara svaren för spannen som visas.
    if (clashCache_.size() > 400) {
        std::map<std::string, cc::SpanCalculation> kept;
        for (const auto& span : clashPlan_) {
            const auto it = clashCache_.find(span.signature);
            if (it != clashCache_.end())
                kept.emplace(it->first, it->second);
        }
        clashCache_ = std::move(kept);
    }

    fillClashCommon();
    fillClashGrid();
    fillClashSpans();
    startClashCalc();
}

// Det som stolptabellen visar för stolpen på plats index i listan: statusen, Av och topplinans Av
// (poleValues), Ah och brytvinkeln ur Stolptabell efter.
cc::SheetPoleInfo MainWindow::clashPoleInfo(std::size_t index) const
{
    cc::SheetPoleInfo info;
    if (index >= clashList_.size())
        return info;
    const cc::ListPole& listed = clashList_[index];
    info.status = listed.status;
    const auto& after = afterGrid_->rows();
    if (listed.row < 0 || static_cast<std::size_t>(listed.row) >= after.size())
        return info;
    const auto row = static_cast<std::size_t>(listed.row);
    const cc::StoredPole pole = storedPoleOf(listed.rowId);
    info.values = cc::poleValues(after[row], &pole, clashHeights_);
    info.ahM = kalkyl::poletable::numberValue(after[row], kalkyl::poletable::kAh);
    const auto angles = kalkyl::automode::breakAngles(after);
    if (row < angles.size())
        info.breakAngleGon = angles[row];
    return info;
}

// Bygger stolptabellen: en spalt per stolpe och en rad per fält. Cellerna får redigerare efter
// radens slag (text, rullista eller kryssruta), låses vid Spänn och skrivskyddat, och får länksymbol
// och tooltip. Rubrikraderna och de låsta raderna är passiva i SheetGrid. Utan stolpar döljs
// tabellerna, och infotexten säger varför.
void MainWindow::fillClashGrid()
{
    using Kind = cc::SheetKind;
    const auto& defs = cc::poleSheetRows();
    const bool ro = readOnly();
    if (std::none_of(clashList_.begin(), clashList_.end(), [&](const cc::ListPole& lp) { return lp.rowId == clashSelected_; }))
        clashSelected_ = clashList_.empty() ? 0 : clashList_.front().rowId;

    // Cellerna per spalt.
    clashCells_.clear();
    for (std::size_t i = 0; i < clashList_.size(); ++i) {
        const cc::StoredPole pole = storedPoleOf(clashList_[i].rowId);
        const cc::SheetPoleInfo info = clashPoleInfo(i);
        std::vector<cc::SheetCellView> column;
        for (const auto& def : defs)
            column.push_back(cc::sheetCell(def.item, pole, info));
        clashCells_.push_back(std::move(column));
    }

    // Spalterna: radrubriken och en per stolpe med Stolpnr. Den aktuella cellen och rullningen behålls.
    const int keepRow = smslStolpGrid.currentRow();
    const int keepColumn = smslStolpGrid.currentColumn();
    const float scrollX = smslStolpGrid.scrollX();
    const float scrollY = smslStolpGrid.scrollY();
    std::vector<glaze::DataGrid::Column> columns;
    columns.push_back({.text = "", .width = 190});
    for (const auto& lp : clashList_)
        columns.push_back({.text = lp.label, .width = 92, .align = glaze::Align::Right, .headerAlign = glaze::Align::Center});
    const bool reshaped = smslStolpGrid.columnCount() != static_cast<int>(columns.size()) || !clashPoleSheet_;
    smslStolpGrid.setColumns(std::move(columns));

    std::vector<glaze::DataGrid::Row> rows;
    for (std::size_t r = 0; r < defs.size(); ++r) {
        glaze::DataGrid::Row row;
        row.cells.push_back(defs[r].label);
        for (const auto& column : clashCells_)
            row.cells.push_back(column[r].text);
        rows.push_back(std::move(row));
    }
    smslStolpGrid.setRows(std::move(rows));

    const gfx::Color headingBg{128, 128, 128, 60};
    smslStolpGrid.setColumnEditor(0, {glaze::DataGrid::Editor::None});
    for (std::size_t r = 0; r < defs.size(); ++r) {
        const int row = static_cast<int>(r);
        const cc::SheetRowDef& def = defs[r];
        smslStolpGrid.setCellToolTip(row, 0, def.toolTip);
        if (def.kind == Kind::Heading)
            smslStolpGrid.setCellColor(row, 0, headingBg, std::nullopt);
        for (std::size_t c = 0; c < clashCells_.size(); ++c) {
            const int column = static_cast<int>(c) + 1;
            const cc::SheetCellView& view = clashCells_[c][r];
            glaze::DataGrid::EditorSpec spec;
            switch (def.kind) {
            case Kind::Heading:
            case Kind::Info:
                spec.editor = glaze::DataGrid::Editor::None;
                break;
            case Kind::Text:
            case Kind::Number:
                spec.editor = glaze::DataGrid::Editor::Text;
                break;
            case Kind::Choice:
                spec.editor = glaze::DataGrid::Editor::Choice;
                spec.choices = {cc::kSheetSuspension, cc::kSheetTension};
                break;
            case Kind::Check:
                spec.editor = glaze::DataGrid::Editor::Check;
                break;
            }
            spec.readOnly = ro && spec.editor != glaze::DataGrid::Editor::None;
            smslStolpGrid.setCellEditor(row, column, spec);
            smslStolpGrid.setCellEnabled(row, column, view.enabled || def.kind == Kind::Info);
            smslStolpGrid.setCellToolTip(row, column, view.toolTip);
            smslStolpGrid.setCellImage(row, column, view.linked ? glaze::stockIcon(glaze::StockIcon::Sync) : glaze::ImageSource{});
            if (def.kind == Kind::Heading) {
                smslStolpGrid.setCellColor(row, column, headingBg, std::nullopt);
            } else if (def.item == cc::SheetItem::Status) {
                const auto state = clashList_[c].status.state;
                smslStolpGrid.setCellColor(row, column, std::nullopt,
                                           state == cc::PoleState::Filled  ? kClashGreen
                                           : state == cc::PoleState::Empty ? kClashGray
                                                                           : kClashAmber);
            }
        }
    }

    // SheetGrid görs om när antalet spalter ändras; rubrikraderna och de låsta raderna är passiva.
    if (reshaped) {
        if (!clashPoleHost_)
            clashPoleHost_ = std::make_unique<ClashSheetHost>(*this, true);
        kalkyl::sheetgrid::SheetShape shape;
        shape.rowCount = static_cast<int>(defs.size());
        shape.columnCount = static_cast<int>(clashCells_.size()) + 1;
        shape.firstColumn = 1;
        shape.headerTakesRow = false;
        shape.skipRow = [](int row) {
            const auto& d = cc::poleSheetRows();
            const Kind kind = d[static_cast<std::size_t>(row)].kind;
            return kind == Kind::Heading || kind == Kind::Info;
        };
        shape.isInput = [this](int row, int column) {
            const auto c = static_cast<std::size_t>(column - 1);
            return column >= 1 && c < clashCells_.size() && clashCells_[c][static_cast<std::size_t>(row)].enabled;
        };
        // En inklistring som sätter Kedja till Häng låser upp spaltens celler för resten av blocket.
        shape.opens = [this](int row, int column, const std::vector<kalkyl::sheetgrid::CellEdit>& earlier) {
            const auto c = static_cast<std::size_t>(column - 1);
            if (column < 1 || c >= clashList_.size())
                return false;
            const auto& d = cc::poleSheetRows();
            if (!cc::opensWithSuspension(d[static_cast<std::size_t>(row)].item, storedPoleOf(clashList_[c].rowId)))
                return false;
            const int chainRow = cc::sheetRowOf(cc::SheetItem::Chain);
            return std::any_of(earlier.begin(), earlier.end(), [&](const auto& e) {
                return e.column == column && e.row == chainRow && cc::acceptSheetText(cc::SheetItem::Chain, e.text) ==
                                                                      std::optional<std::string>(cc::kSheetSuspension);
            });
        };
        shape.accept = [](int row, int, const std::string& field) {
            return cc::acceptSheetText(cc::poleSheetRows()[static_cast<std::size_t>(row)].item, field);
        };
        shape.columnName = [this](int column) {
            const auto c = static_cast<std::size_t>(column - 1);
            return column >= 1 && c < clashList_.size() ? clashList_[c].label : std::string();
        };
        clashPoleSheet_ = std::make_unique<kalkyl::sheetgrid::SheetGrid>(smslStolpGrid, std::move(shape), *clashPoleHost_);
    }
    clashPoleSheet_->setReadOnly(ro);
    clashPoleSheet_->paintAll();

    // Den aktuella cellen följer stolpen clashSelected_ när spalterna ändrats, annars står den kvar.
    int column = keepColumn;
    for (std::size_t c = 0; c < clashList_.size(); ++c)
        if (reshaped && clashList_[c].rowId == clashSelected_)
            column = static_cast<int>(c) + 1;
    const int columnCount = static_cast<int>(clashCells_.size()) + 1;
    if (!clashCells_.empty()) {
        const int row = std::clamp(keepRow < 0 ? cc::sheetRowOf(cc::SheetItem::PoleType) : keepRow, 0,
                                   static_cast<int>(defs.size()) - 1);
        smslStolpGrid.setCurrentCell(row, std::clamp(column, 1, columnCount - 1));
    }
    smslStolpGrid.setScroll(scrollX, scrollY);

    const bool any = !clashList_.empty();
    smslInfo.setText(any ? "Avstånd fas–fas och fas–topp per spann enligt Sammanslagning.xlsm (SS-EN 50341-2-18, 5.8/SE.3). "
                           "Stolparna är de förändrade ±2 i Stolptabell efter. Ett spann räknas när båda stolparna är ifyllda. "
                           "Geometrin anges i meter relativt FAS2:s kedjeinfästning, X åt höger i tabellens riktning och Z uppåt."
                         : "Inga stolpar i Stolptabell efter är ändrade. Sammanslagningen räknar spannen kring de ändrade stolparna.");
    if (any) {
        smslStolpPanel.show();
        smslSpannPanel.show();
    } else {
        smslStolpPanel.hide();
        smslSpannPanel.hide();
    }
    updateClashSelection();
}

// Ritningen visar stolpen i stolptabellens aktuella spalt, och rubriken säger vilken.
void MainWindow::updateClashSelection()
{
    const int column = smslStolpGrid.currentColumn();
    if (column >= 1 && static_cast<std::size_t>(column - 1) < clashList_.size())
        clashSelected_ = clashList_[static_cast<std::size_t>(column - 1)].rowId;
    const auto it = std::find_if(clashList_.begin(), clashList_.end(),
                                 [&](const cc::ListPole& lp) { return lp.rowId == clashSelected_; });
    if (it == clashList_.end()) {
        smslGeoView.setGeometry({});
        smslGeoView.setToolTip("Geometrin för stolpen i den aktuella spalten.");
        return;
    }
    smslGeoView.setGeometry(poleGeometryOf(storedPoleOf(clashSelected_), clashLines_.bundle, clashSettings_));
    smslGeoView.setToolTip("Stolpe " + it->label + " i skala, sedd i Stolptabell efters riktning. FAS2 är origo.");
}

// Fyller de gemensamma fälten ur det sparade: spänningsnivån och kraven, faskonfigurationen med
// avstånden, läget och linorna ur Dokumentation. Skrivskyddat släcker rullistan och lägesknapparna.
void MainWindow::fillClashCommon()
{
    clashFilling_ = true;
    const bool ro = readOnly();
    const auto show = [](glaze::TextInput& input, const std::string& canonical) { input.setText(showNumber(canonical)); };

    // Gemensamt.
    int voltage = -1;
    for (std::size_t i = 0; i < kVoltageKeys.size(); ++i)
        if (clashSettings_.voltageKv == kVoltageKeys[i])
            voltage = static_cast<int>(i);
    smslUmDrop.setSelectedIndex(voltage);
    smslKravLbl.setText(voltage >= 0 ? "Erf. avstånd fas–fas " + meters(cc::requiredPhasePhaseM(kVoltageValues[static_cast<std::size_t>(voltage)])) +
                                           " m, fas–topp " + meters(cc::requiredPhaseTopM(kVoltageValues[static_cast<std::size_t>(voltage)])) +
                                           " m (k · Uk)"
                                     : std::string("Erf. avstånd fas–fas –, fas–topp – (välj spänningsnivå)"));
    show(smslPlexH, clashSettings_.bundleHorizontalM);
    show(smslPlexV, clashSettings_.bundleVerticalM);
    (clashSettings_.mode == kalkyl::linecalc::CalcMode::Excel ? smslExcelRadio : smslNyRadio).setChecked(true);

    // Faskonfigurationen ur Dokumentation: förvalen visas som platshållare.
    std::string bundleName = "saknas i Dokumentation";
    std::string placeholderH = "–";
    std::string placeholderV = "–";
    bool lockH = true;
    bool lockV = true;
    if (clashLines_.bundle) {
        switch (*clashLines_.bundle) {
        case cc::Bundle::Simplex:
            bundleName = "Singel";
            break;
        case cc::Bundle::Duplex:
            bundleName = "Duplex";
            placeholderH = "0,225";
            lockH = false;
            break;
        case cc::Bundle::Triplex:
            bundleName = "Triplex";
            placeholderH = "0,3";
            placeholderV = "0,52";
            lockH = false;
            lockV = false;
            break;
        }
    }
    smslKonfLbl.setText("Faskonfiguration: " + bundleName + (clashLines_.bundle ? " (ur Dokumentation)" : ""));
    smslPlexH.setPlaceholder(placeholderH);
    smslPlexV.setPlaceholder(placeholderV);
    smslPlexH.setReadOnly(ro || lockH);
    smslPlexV.setReadOnly(ro || lockV);
    setOn(smslUmDrop, !ro);
    setOn(smslNyRadio, !ro);
    setOn(smslExcelRadio, !ro);

    std::vector<std::string> lines;
    lines.push_back(wireSummary("Faslina", clashLines_.phase));
    lines.push_back(wireSummary("Topplina vänster (TOPP1)", clashLines_.top1));
    if (clashLines_.top1 && clashLines_.top2 && clashLines_.top1->conductor && clashLines_.top2->conductor &&
        clashLines_.top1->conductor->name == clashLines_.top2->conductor->name)
        lines.push_back("Topplina höger (TOPP2) som vänster");
    else
        lines.push_back(wireSummary("Topplina höger (TOPP2)", clashLines_.top2));
    std::string linesText = joinTexts(lines, kNl);
    if (!clashLines_.missing.empty())
        linesText += kNl + "Saknas i Dokumentation: " + joinTexts(clashLines_.missing, " ");
    smslLinorLbl.setText(linesText);

    clashFilling_ = false;
}

// Fyller spanntabellen ur clashPlan_ och clashCache_: ett svar visas bara när spannets nuvarande
// signatur finns i tabellen. Linhöjderna visas länkade (⟳), egna eller som förval. Samma antal rader
// skrivs rad för rad, och en rad som redigeras får bara sina andra celler, så att det man skriver
// står kvar. Den aktuella raden behålls, och statusraden och knapparna följer.
void MainWindow::fillClashSpans()
{
    namespace lh = kalkyl::lineheight;
    const std::size_t n = clashPlan_.size();
    std::vector<std::vector<std::string>> table(n);
    std::vector<std::string> tips(n);
    clashSpanHeights_.assign(n, {});
    clashSpanFill_.assign(n, std::nullopt);
    const auto fill = [](gfx::Color c) { return gfx::Color{c.r, c.g, c.b, 70}; };

    for (std::size_t i = 0; i < n; ++i) {
        const auto& span = clashPlan_[i];
        std::vector<std::string>& cells = table[i];
        cells.assign(10, std::string());
        cells[0] = span.label;
        const cc::SpanValues heights = cc::spanValues(lh::spanKey(span.rowId1, span.rowId2), clashSpans_, clashHeights_);
        clashSpanHeights_[i] = heights;
        cells[1] = showNumber(heights.phaseHeight.text);
        cells[2] = showNumber(heights.topHeight.text);
        std::string tip = joinTexts(span.reasons, kNl);
        if (span.state == cc::SpanState::NotIncluded) {
            cells[kClashResultColumn] = span.reasons.empty() ? std::string("Inte med") : span.reasons.front();
            clashSpanFill_[i] = fill(kClashGray);
        } else if (span.state == cc::SpanState::Blocked) {
            cells[kClashResultColumn] = "Kan inte räknas: " + (span.reasons.empty() ? std::string() : span.reasons.front());
            clashSpanFill_[i] = fill(kClashAmber);
        } else {
            const auto it = clashCache_.find(span.signature);
            if (it == clashCache_.end()) {
                cells[kClashResultColumn] = clashRunning_ && clashTabShown() ? "Räknar…" : "Inte beräknat";
                clashSpanFill_[i] = fill(kClashGray);
            } else if (it->second.result) {
                const auto& r = *it->second.result;
                cells[3] = meters(r.spanLengthM);
                cells[4] = meters(r.phasePhase.distanceM);
                cells[5] = meters(r.requiredPhasePhaseM);
                cells[6] = r.phaseTop ? meters(r.phaseTop->distanceM) : std::string("–");
                cells[7] = r.phaseTop ? meters(r.requiredPhaseTopM) : std::string("–");
                cells[kClashResultColumn] = r.ok ? "Godkänd" : "Inte godkänd";
                clashSpanFill_[i] = fill(r.ok ? kClashGreen : kClashRed);
                tip = std::string("Läge ") + (clashSettings_.mode == kalkyl::linecalc::CalcMode::Excel ? "Excel" : "Ny") + kNl +
                      closestText("Fas–fas", r.phasePhase);
                if (r.phaseTop)
                    tip += kNl + closestText("Fas–topp", *r.phaseTop);
            } else {
                const std::string why = it->second.issues.empty() ? std::string("Det minsta avståndet gick inte att bestämma.")
                                                                  : it->second.issues.front().message;
                cells[kClashResultColumn] = "Kan inte räknas: " + why;
                clashSpanFill_[i] = fill(kClashAmber);
                tip = why;
            }
            cells[kClashNoteColumn] = joinTexts(span.shortNotes, ", ");
            if (!span.notes.empty())
                tip += (tip.empty() ? "" : kNl) + joinTexts(span.notes, kNl);
        }
        tips[i] = tip;
    }

    // Raderna: alla på en gång när antalet ändrats, annars rad för rad.
    const int keepRow = smslSpannGrid.currentRow();
    const int keepColumn = smslSpannGrid.currentColumn();
    const bool sameCount = smslSpannGrid.rowCount() == static_cast<int>(n);
    const int editRow = smslSpannGrid.isEditing() ? smslSpannGrid.editRow() : -1;
    const int editColumn = smslSpannGrid.isEditing() ? smslSpannGrid.editColumn() : -1;
    if (!sameCount) {
        std::vector<glaze::DataGrid::Row> rows;
        for (auto& cells : table) {
            glaze::DataGrid::Row row;
            row.cells = std::move(cells);
            rows.push_back(std::move(row));
        }
        smslSpannGrid.setRows(std::move(rows));
    } else {
        for (std::size_t i = 0; i < n; ++i) {
            const int row = static_cast<int>(i);
            if (row != editRow) {
                smslSpannGrid.setRow(row, table[i]);
                continue;
            }
            for (int c = 0; c < 10; ++c)
                if (c != editColumn)
                    smslSpannGrid.setCell(row, c, table[i][static_cast<std::size_t>(c)]);
        }
    }

    // Länksymbolen och tooltipen per cell.
    const auto heightTip = [](const cc::ShownValue& v, const std::string& part) -> std::string {
        switch (v.source) {
        case cc::ValueSource::Linked: return "Länkat ur fliken Linhöjder (" + part + "). Skriv ett eget värde för sammanslagningen.";
        case cc::ValueSource::Manual: return "Eget värde för sammanslagningen. Töm cellen för att länka igen.";
        default: return "Saknas i fliken Linhöjder. Förvalet 25,0 m används.";
        }
    };
    for (std::size_t i = 0; i < n; ++i) {
        const int row = static_cast<int>(i);
        const cc::SpanValues& h = clashSpanHeights_[i];
        const auto icon = [](const cc::ShownValue& v) {
            return v.source == cc::ValueSource::Linked ? glaze::stockIcon(glaze::StockIcon::Sync) : glaze::ImageSource{};
        };
        smslSpannGrid.setCellImage(row, 1, icon(h.phaseHeight));
        smslSpannGrid.setCellImage(row, 2, icon(h.topHeight));
        smslSpannGrid.setCellToolTip(row, 1, heightTip(h.phaseHeight, "linhöjd faslina för beräkning av sammanslagning"));
        smslSpannGrid.setCellToolTip(row, 2, heightTip(h.topHeight, "topplinan"));
        for (int c : {0, 3, 4, 5, 6, 7, kClashResultColumn, kClashNoteColumn})
            smslSpannGrid.setCellToolTip(row, c, tips[i]);
    }

    // SheetGrid görs en gång; linhöjderna är inmatning, resten kopieras.
    if (!clashSpanSheet_) {
        clashSpanHost_ = std::make_unique<ClashSheetHost>(*this, false);
        const bool ro = readOnly();
        smslSpannGrid.setColumnEditor(1, {.editor = glaze::DataGrid::Editor::Text, .readOnly = ro});
        smslSpannGrid.setColumnEditor(2, {.editor = glaze::DataGrid::Editor::Text, .readOnly = ro});
        kalkyl::sheetgrid::SheetShape shape;
        shape.rowCount = static_cast<int>(n);
        shape.columnCount = 10;
        shape.firstColumn = 0;
        shape.headerTakesRow = false;
        shape.isInput = [ro](int, int column) { return !ro && (column == 1 || column == 2); };
        shape.accept = [](int, int, const std::string& field) { return cc::acceptValue(cc::Field::LineHeight, field); };
        shape.columnName = [this](int column) {
            return column >= 0 && column < smslSpannGrid.columnCount()
                       ? smslSpannGrid.columns()[static_cast<std::size_t>(column)].text.str()
                       : std::string();
        };
        clashSpanSheet_ = std::make_unique<kalkyl::sheetgrid::SheetGrid>(smslSpannGrid, std::move(shape), *clashSpanHost_);
        clashSpanSheet_->setReadOnly(ro);
    } else if (!sameCount) {
        clashSpanSheet_->rowsChanged();
    }
    clashSpanSheet_->paintAll();
    if (!sameCount && n > 0)
        smslSpannGrid.setCurrentCell(std::clamp(keepRow, 0, static_cast<int>(n) - 1), std::clamp(keepColumn, 0, 9));

    updateClashStatus();
    updateClashSpanTip();
}

// Visa spannet… tänds när spannet på den aktuella raden har ett svar.
void MainWindow::updateClashSpanTip()
{
    const int row = smslSpannGrid.currentRow();
    bool canShow = false;
    if (row >= 0 && static_cast<std::size_t>(row) < clashPlan_.size()) {
        const auto& span = clashPlan_[static_cast<std::size_t>(row)];
        const auto it = clashCache_.find(span.signature);
        canShow = span.state == cc::SpanState::Ready && it != clashCache_.end() && it->second.result.has_value();
    }
    if (canShow)
        smslVisaBtn.enable();
    else
        smslVisaBtn.disable();
}

// Statusraden: hur många spann som räknats och godkänts, och hur många som inte är med eller inte
// kan räknas. Grönt när allt är godkänt, rött när något inte är det, grått när inget kan räknas.
void MainWindow::updateClashStatus()
{
    std::size_t included = 0;
    std::size_t notIncluded = 0;
    std::size_t blocked = 0;
    std::size_t calculated = 0;
    std::size_t approved = 0;
    std::size_t pending = 0;
    for (const auto& span : clashPlan_) {
        if (span.state == cc::SpanState::NotIncluded) {
            ++notIncluded;
            continue;
        }
        ++included;
        if (span.state == cc::SpanState::Blocked) {
            ++blocked;
            continue;
        }
        const auto it = clashCache_.find(span.signature);
        if (it == clashCache_.end())
            ++pending;
        else if (!it->second.result)
            ++blocked;
        else {
            ++calculated;
            if (it->second.result->ok)
                ++approved;
        }
    }
    const std::size_t notApproved = calculated - approved;

    if (clashRunning_)
        smslBeraknaBtn.disable();
    else
        smslBeraknaBtn.enable();

    std::string text;
    gfx::Color color = kClashGray;
    if (included == 0) {
        text = "Inga spann är med. Fyll i stolparna i listan.";
    } else if (pending > 0 && clashRunning_) {
        text = "Räknar " + std::to_string(calculated) + " av " + std::to_string(calculated + pending) + " spann…";
    } else if (pending > 0) {
        text = "Inte beräknat: " + std::to_string(pending) + (pending == 1 ? " spann" : " spann");
    } else {
        text = "Aktuell: " + std::to_string(calculated) + " spann räknade, " + std::to_string(approved) +
               (approved == 1 ? " godkänd" : " godkända");
        if (notApproved > 0)
            text += ", " + std::to_string(notApproved) + " inte godkänt";
        if (notIncluded > 0)
            text += " · " + std::to_string(notIncluded) + " inte med";
        if (blocked > 0)
            text += " · " + std::to_string(blocked) + " kan inte räknas";
        color = notApproved > 0 ? kClashRed : kClashGreen;
    }
    smslStatus.setText(text);
    smslStatus.setColor(color);
}

// Startar arbetstråden för de spann vars signatur saknas i clashCache_, och bara när fliken är
// framme. En körning i taget: ändras indatat under tiden räknas de nya signaturerna efteråt, och
// varje svar läggs in på sin signatur och gäller även om indatat hunnit ändras.
void MainWindow::startClashCalc()
{
    if (clashRunning_ || !clashTabShown())
        return;
    std::vector<std::pair<std::string, cc::SpanInput>> jobs;
    for (const auto& span : clashPlan_) {
        if (span.state != cc::SpanState::Ready || !span.input || span.signature.empty())
            continue;
        if (clashCache_.count(span.signature) != 0)
            continue;
        const bool queued = std::any_of(jobs.begin(), jobs.end(), [&](const auto& job) { return job.first == span.signature; });
        if (!queued)
            jobs.emplace_back(span.signature, *span.input);
    }
    if (jobs.empty()) {
        updateClashStatus();
        return;
    }

    clashRunning_ = true;
    updateClashStatus();
    fillClashSpans();
    clashWorker_.run(
        [this, jobs = std::move(jobs)](std::stop_token stop) {
            for (const auto& job : jobs) {
                if (stop.stop_requested())
                    break;
                cc::SpanCalculation calc = cc::calculateSpan(job.second);
                clashWorker_.post(stop, [this, signature = job.first, calc = std::move(calc)]() mutable {
                    clashCache_[signature] = std::move(calc);
                    fillClashSpans();
                });
            }
            return 0;
        },
        [this](glaze::threads::Result<int>& r) {
            clashRunning_ = false;
            if (r.cancelled())
                return;
            // Indatat kan ha ändrats medan tråden räknade: det som saknar svar räknas nu.
            fillClashSpans();
            startClashCalc();
        });
}

// Beräkna: tömmer svaren för spannen i listan och räknar alla spann som är med direkt. Statusraden
// visar svaret i grönt eller rött när allt är klart.
void MainWindow::smslBeraknaBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    commitEdits();
    if (clashRunning_)
        return;
    for (const auto& span : clashPlan_)
        clashCache_.erase(span.signature);
    fillClashSpans();
    startClashCalc();
}

// Läget Ny eller Excel sparas i projektet, och alla spann räknas om.
void MainWindow::smslLageChanged(glaze::Widget*, glaze::ChangeArgs&)
{
    if (clashFilling_ || readOnly())
        return;
    const auto mode = smslExcelRadio.isChecked() ? kalkyl::linecalc::CalcMode::Excel : kalkyl::linecalc::CalcMode::New;
    editClashSettings([mode](cc::StoredSettings& s) { s.mode = mode; });
}

// i-knappen: PM:et om avstegen från Excel-arket i sammanslagningen.
void MainWindow::smslLageInfoBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    LineCalcInfoDialog dlg;
    dlg.setDocument("Avstegen från Excel-arket i sammanslagningen", kalkyl::res::kClashExcelMd);
    dlg.run(*this);
}

// Spänningsnivån sparas, och kraven och spannen följer.
void MainWindow::smslUmDropChanged(glaze::Widget*, glaze::ChangeArgs&)
{
    if (clashFilling_ || readOnly())
        return;
    const int index = smslUmDrop.selectedIndex();
    const std::string key = index >= 0 && static_cast<std::size_t>(index) < kVoltageKeys.size()
                                ? std::string(kVoltageKeys[static_cast<std::size_t>(index)])
                                : std::string();
    editClashSettings([key](cc::StoredSettings& s) { s.voltageKv = key; });
}

// Faskonfigurationens avstånd: texten kontrolleras med acceptValue och sparas. Ogiltig text ger en
// rad i statusraden, och fältet får det sparade värdet.
void MainWindow::smslGemCommitted(glaze::Widget* sender, glaze::ChangeArgs&)
{
    if (clashFilling_ || readOnly())
        return;
    const auto* input = static_cast<const glaze::TextInput*>(sender);
    const auto value = cc::acceptValue(cc::Field::BundleDistance, input->text());
    if (!value) {
        setPoleStatus("Talet är ogiltigt och sparades inte.");
        refreshClash();
        return;
    }
    const std::string text = *value;
    editClashSettings([&](cc::StoredSettings& s) {
        if (input == &smslPlexH)
            s.bundleHorizontalM = text;
        else
            s.bundleVerticalM = text;
    });
}

// En cell i stolptabellen sparades av tabellens redigerare: texten går som en ändring genom
// applyClashPoleEdits, som i en inklistring.
void MainWindow::smslStolpGridCommitted(glaze::Widget*, glaze::CellChangeArgs& e)
{
    if (clashFilling_ || readOnly() || e.row < 0 || e.column < 1)
        return;
    applyClashPoleEdits({{e.row, e.column, smslStolpGrid.cell(e.row, e.column)}});
}

// Tangenterna i stolptabellen: Excel-beteendet, och ritningen följer den aktuella spalten.
void MainWindow::smslStolpGridKeyDown(glaze::Widget*, glaze::KeyArgs& e)
{
    if (clashPoleSheet_)
        clashPoleSheet_->keyDown(e);
    updateClashSelection();
}

// Musen i stolptabellen: markeringen, och ritningen följer den aktuella spalten.
void MainWindow::smslStolpGridMouseUp(glaze::Widget*, glaze::MouseArgs& e)
{
    if (clashPoleSheet_)
        clashPoleSheet_->mouseUp(e);
    updateClashSelection();
}

// Snabbmenyn i stolptabellen: kopiera, klistra in, töm och Hämta geometri (SvK).
void MainWindow::smslStolpGridContextMenu(glaze::Widget*, glaze::ContextMenuArgs& e)
{
    if (clashPoleSheet_)
        clashPoleSheet_->contextMenu(e);
}

// En linhöjd i spanntabellen sparades av tabellens redigerare.
void MainWindow::smslSpannGridCommitted(glaze::Widget*, glaze::CellChangeArgs& e)
{
    if (clashFilling_ || readOnly() || e.row < 0 || (e.column != 1 && e.column != 2))
        return;
    applyClashSpanEdits({{e.row, e.column, smslSpannGrid.cell(e.row, e.column)}});
}

// Tangenterna i spanntabellen: Excel-beteendet, och Visa spannet… följer den aktuella raden.
void MainWindow::smslSpannGridKeyDown(glaze::Widget*, glaze::KeyArgs& e)
{
    if (clashSpanSheet_)
        clashSpanSheet_->keyDown(e);
    updateClashSpanTip();
}

// Musen i spanntabellen: markeringen, och Visa spannet… följer den aktuella raden.
void MainWindow::smslSpannGridMouseUp(glaze::Widget*, glaze::MouseArgs& e)
{
    if (clashSpanSheet_)
        clashSpanSheet_->mouseUp(e);
    updateClashSpanTip();
}

// Snabbmenyn i spanntabellen: kopiera, klistra in, töm och Visa spannet….
void MainWindow::smslSpannGridContextMenu(glaze::Widget*, glaze::ContextMenuArgs& e)
{
    if (clashSpanSheet_)
        clashSpanSheet_->contextMenu(e);
}

// Visa spannet…: öppnar ClashSpanDialog för spannet på den aktuella raden när det har ett svar.
// Projektnamnet ur Dokumentation följer med till rubrikraden i redovisningen.
void MainWindow::smslVisaBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    const int row = smslSpannGrid.currentRow();
    if (row < 0 || static_cast<std::size_t>(row) >= clashPlan_.size())
        return;
    const auto& span = clashPlan_[static_cast<std::size_t>(row)];
    const auto it = clashCache_.find(span.signature);
    if (span.state != cc::SpanState::Ready || it == clashCache_.end() || !it->second.result)
        return;
    ClashSpanDialog dlg;
    dlg.setSpan(span, it->second, docProjectName());
    dlg.run(*this);
}

// Ändrade celler i stolptabellen: varje text kontrolleras för sin rad, skrivs i stolpens post och
// varje ändrad post sparas. Den första ogiltiga texten visas i statusraden.
void MainWindow::applyClashPoleEdits(const std::vector<kalkyl::sheetgrid::CellEdit>& edits)
{
    if (readOnly())
        return;
    const auto& defs = cc::poleSheetRows();
    std::map<std::size_t, cc::StoredPole> changed;
    std::string rejected;
    for (const auto& e : edits) {
        if (e.column < 1 || e.row < 0 || static_cast<std::size_t>(e.row) >= defs.size())
            continue;
        const auto index = static_cast<std::size_t>(e.column - 1);
        if (index >= clashList_.size())
            continue;
        const cc::SheetRowDef& def = defs[static_cast<std::size_t>(e.row)];
        const auto accepted = cc::acceptSheetText(def.item, e.text);
        if (!accepted) {
            if (rejected.empty()) {
                const bool chainValue = def.field == cc::Field::ChainLength || def.field == cc::Field::ChainWeight ||
                                        def.field == cc::Field::HolderLength || def.field == cc::Field::HolderWeight ||
                                        def.field == cc::Field::ExtraWeight || def.field == cc::Field::LineHeight;
                const bool negative = def.kind == cc::SheetKind::Number && chainValue &&
                                      cc::acceptValue(cc::Field::PhaseX, e.text).has_value();
                rejected = std::string(def.label) + " för " + clashList_[index].label + ": " +
                           (negative ? "värdet kan inte vara negativt." : "\"" + e.text + "\" är inget giltigt värde.");
            }
            continue;
        }
        auto it = changed.find(index);
        if (it == changed.end()) {
            cc::StoredPole pole = storedPoleOf(clashList_[index].rowId);
            pole.rowId = clashList_[index].rowId;
            it = changed.emplace(index, std::move(pole)).first;
        }
        cc::applySheetValue(it->second, def.item, *accepted, clashPoleInfo(index).values);
    }
    std::vector<cc::StoredPole> poles;
    for (auto& [index, pole] : changed)
        if (!(pole == storedPoleOf(pole.rowId)))
            poles.push_back(std::move(pole));
    if (!rejected.empty())
        setPoleStatus(rejected + " Värdet ändrades inte.");
    if (poles.empty()) {
        refreshClash();
        return;
    }
    saveClashPoles(poles);
}

// Ändrade linhöjder i spanntabellen: varje text kontrolleras och blir ett eget värde, eller länkat
// igen när den är tom eller samma tal som det länkade. Varje ändrat spann sparas.
void MainWindow::applyClashSpanEdits(const std::vector<kalkyl::sheetgrid::CellEdit>& edits)
{
    namespace lh = kalkyl::lineheight;
    if (readOnly())
        return;
    std::map<lh::SpanKey, cc::StoredSpan> changed;
    bool rejected = false;
    for (const auto& e : edits) {
        if ((e.column != 1 && e.column != 2) || e.row < 0 || static_cast<std::size_t>(e.row) >= clashPlan_.size())
            continue;
        const auto value = cc::acceptValue(cc::Field::LineHeight, e.text);
        if (!value) {
            rejected = true;
            continue;
        }
        const auto& planned = clashPlan_[static_cast<std::size_t>(e.row)];
        const lh::SpanKey key = lh::spanKey(planned.rowId1, planned.rowId2);
        auto it = changed.find(key);
        if (it == changed.end()) {
            cc::StoredSpan span{key, {}, {}};
            for (const auto& s : clashSpans_)
                if (s.key == key)
                    span = s;
            it = changed.emplace(key, span).first;
        }
        const cc::SpanValues shown = cc::spanValues(key, clashSpans_, clashHeights_);
        if (e.column == 1)
            it->second.phaseHeightM = cc::ownValue(*value, shown.phaseHeight);
        else
            it->second.topHeightM = cc::ownValue(*value, shown.topHeight);
    }
    if (rejected)
        setPoleStatus("Linhöjden måste vara ett tal som är 0 eller större, till exempel 12,3. Värdet ändrades inte.");
    bool saved = false;
    for (const auto& [key, span] : changed) {
        const auto result = kalkyl::projectdb::setClashSpan(*project_, span);
        if (result) {
            saved = true;
        } else if (result.error().code == kalkyl::core::ErrorCode::NotFound) {
            setPoleStatus(result.error().message);
        } else {
            gfx::log("Linhöjden kunde inte sparas: %s", result.error().detail.c_str());
            glaze::messageBox(*this, "Linhöjden kunde inte sparas." + kNl + result.error().message, "Kalkyl",
                              glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
            break;
        }
    }
    if (saved)
        updateTitle();
    refreshClash();
}

// Hämta geometri (SvK): stolptypen och de åtta geometrivärdena för varje stolpe i spalterna.
void MainWindow::applySvkGeometry(int firstColumn, int lastColumn, std::size_t geometry)
{
    const auto& geometries = cc::svkGeometries();
    if (readOnly() || geometry >= geometries.size())
        return;
    const cc::SvkGeometry& g = geometries[geometry];
    std::vector<cc::StoredPole> poles;
    for (int column = std::max(1, firstColumn); column <= lastColumn; ++column) {
        const auto index = static_cast<std::size_t>(column - 1);
        if (index >= clashList_.size())
            break;
        cc::StoredPole p = storedPoleOf(clashList_[index].rowId);
        p.rowId = clashList_[index].rowId;
        p.poleType = std::string(g.name);
        p.phase1X = canonicalNumber(g.phase1.xM);
        p.phase1Z = canonicalNumber(g.phase1.zM);
        p.phase3X = canonicalNumber(g.phase3.xM);
        p.phase3Z = canonicalNumber(g.phase3.zM);
        p.top1X = canonicalNumber(g.top1.xM);
        p.top1Z = canonicalNumber(g.top1.zM);
        p.top2X = canonicalNumber(g.top2.xM);
        p.top2Z = canonicalNumber(g.top2.zM);
        poles.push_back(std::move(p));
    }
    if (!poles.empty())
        saveClashPoles(poles);
}

// Sparar posterna en i taget. En försvunnen rad visas i statusraden och andra fel i en ruta, och
// fliken läses om efteråt så att tabellen visar det sparade.
bool MainWindow::saveClashPoles(const std::vector<cc::StoredPole>& poles)
{
    bool all = true;
    bool any = false;
    for (const cc::StoredPole& pole : poles) {
        const auto saved = kalkyl::projectdb::setClashPole(*project_, pole);
        if (saved) {
            any = true;
            continue;
        }
        all = false;
        if (saved.error().code == kalkyl::core::ErrorCode::NotFound) {
            setPoleStatus(saved.error().message);
        } else {
            gfx::log("Stolpens värden kunde inte sparas: %s", saved.error().detail.c_str());
            glaze::messageBox(*this, "Stolpens värden kunde inte sparas." + kNl + saved.error().message, "Kalkyl",
                              glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
            break;
        }
    }
    if (any)
        updateTitle();
    refreshClash();
    return all;
}

// Kopians text: stolptabellens cell som den visas (kryssrutan som Ja), spanntabellens som den står.
std::string MainWindow::ClashSheetHost::copyText(int row, int column) const
{
    if (!poles_)
        return window_.smslSpannGrid.cell(row, column);
    const auto& defs = cc::poleSheetRows();
    const auto c = static_cast<std::size_t>(column - 1);
    if (column < 1 || c >= window_.clashCells_.size() || row < 0 || static_cast<std::size_t>(row) >= defs.size())
        return {};
    return cc::sheetCopyText(defs[static_cast<std::size_t>(row)], window_.clashCells_[c][static_cast<std::size_t>(row)]);
}

// Cellens bakgrund: grönt för ett länkat värde och grått för ett förval eller ett värde som saknas,
// och i spanntabellen svarets färg i Resultat.
std::optional<gfx::Color> MainWindow::ClashSheetHost::baseColor(int row, int column) const
{
    const gfx::Color linked{146, 208, 80, 60};
    const gfx::Color dim{128, 128, 128, 45};
    if (poles_) {
        const auto c = static_cast<std::size_t>(column - 1);
        if (column < 1 || c >= window_.clashCells_.size() || row < 0 ||
            static_cast<std::size_t>(row) >= window_.clashCells_[c].size())
            return std::nullopt;
        const cc::SheetCellView& view = window_.clashCells_[c][static_cast<std::size_t>(row)];
        if (view.linked)
            return linked;
        if (view.dim)
            return dim;
        return std::nullopt;
    }
    const auto r = static_cast<std::size_t>(row);
    if (row < 0 || r >= window_.clashSpanHeights_.size())
        return std::nullopt;
    if (column == 1 || column == 2) {
        const cc::ShownValue& v = column == 1 ? window_.clashSpanHeights_[r].phaseHeight : window_.clashSpanHeights_[r].topHeight;
        if (v.source == cc::ValueSource::Linked)
            return linked;
        if (v.source == cc::ValueSource::Default)
            return dim;
        return std::nullopt;
    }
    if (column == kClashResultColumn && r < window_.clashSpanFill_.size())
        return window_.clashSpanFill_[r];
    return std::nullopt;
}

// Ändringarna från en inklistring eller Delete.
void MainWindow::ClashSheetHost::applyEdits(const std::vector<kalkyl::sheetgrid::CellEdit>& edits)
{
    if (poles_)
        window_.applyClashPoleEdits(edits);
    else
        window_.applyClashSpanEdits(edits);
}

// Snabbmenyn: Hämta geometri (SvK) för de markerade stolparna, eller Visa spannet….
void MainWindow::ClashSheetHost::addMenuItems(glaze::Menu& menu, const kalkyl::sheetgrid::CellRect& selection)
{
    if (!poles_) {
        menu.addSeparator();
        glaze::MenuItem& show = menu.addItem("Visa spannet…");
        show.enabled = window_.smslVisaBtn.isEnabled();
        show.onClick = [this] {
            glaze::ClickArgs click;
            window_.smslVisaBtnClicked(nullptr, click);
        };
        return;
    }
    menu.addSeparator();
    glaze::MenuItem& submenu = menu.addSubmenu("Hämta geometri (SvK)");
    const bool enabled = !window_.readOnly() && selection.column1 >= 1;
    const auto& geometries = cc::svkGeometries();
    for (std::size_t i = 0; i < geometries.size(); ++i) {
        glaze::MenuItem entry;
        entry.text = std::string(geometries[i].name);
        entry.enabled = enabled;
        const int first = selection.column0;
        const int last = selection.column1;
        entry.onClick = [this, first, last, i] { window_.applySvkGeometry(first, last, i); };
        submenu.submenu.push_back(std::move(entry));
    }
}

// Statusraden får SheetGrids meddelanden.
void MainWindow::ClashSheetHost::showStatus(const std::string& text)
{
    window_.setPoleStatus(text);
}

// Sparar de gemensamma värdena efter att edit ändrat dem, med samma felhantering som stolpen.
bool MainWindow::editClashSettings(const std::function<void(cc::StoredSettings&)>& edit)
{
    cc::StoredSettings settings = clashSettings_;
    edit(settings);
    const bool voltageChanged = settings.voltageKv != clashSettings_.voltageKv;
    const auto saved = kalkyl::projectdb::setClashSettings(*project_, settings);
    if (!saved) {
        gfx::log("Sammanslagningens inställningar kunde inte sparas: %s", saved.error().detail.c_str());
        glaze::messageBox(*this, "Inställningen kunde inte sparas." + kNl + saved.error().message, "Kalkyl",
                          glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
        refreshClash();
        return false;
    }
    updateTitle();
    refreshClash();
    if (voltageChanged)
        notifyPoleMate();
    return true;
}

// ---------------------------------------------------------------------------------------------
// Fliken Lokal islast: en lista med beräkningar, Indata med källor, Underlag och Resultat.
// Beräkningen och källorna kommer ur libs/localIceCalc, lagringen och kopplingarna ur projectdb.
// Allt räknas om vid varje visning och efter varje ändring (refreshLocalIce), och inget lagras.
// ---------------------------------------------------------------------------------------------

namespace {

namespace lic = kalkyl::localicecalc;
namespace pdb = kalkyl::projectdb;

// Indatats tre kolumner: Uppgift, Värde och Källa.
constexpr int kLisValueColumn = 1;
constexpr int kLisSourceColumn = 2;

// Resultatets kolumner: Spannlängd, F, b, Mall och Anmärkning.
constexpr int kLisForceColumn = 1;
constexpr int kLisRemarkColumn = 4;

// Färgerna som i Linberäkningens formulär: halvgenomskinliga, så att de syns i ljust och mörkt läge.
// Över vitt blir de arkets grå (217, 217, 217) och ljust orange (252, 213, 180).
const gfx::Color kLisGray{128, 128, 128, 77};
const gfx::Color kLisOrange{246, 136, 43, 90};
const gfx::Color kLisDim{128, 128, 128, 45};
const gfx::Color kLisWarn{220, 160, 40, 72};
const gfx::Color kLisError{220, 60, 60, 80};

// Fältets plats i Indata, eller -1.
constexpr int lisFieldRow(lic::Field field)
{
    for (std::size_t i = 0; i < lic::kInputFields.size(); ++i)
        if (lic::kInputFields[i] == field)
            return static_cast<int>(i);
    return -1;
}

// Läget som text i listan och statusraden.
std::string lisModeText(lic::CalcMode mode)
{
    return mode == lic::CalcMode::Excel ? "Excel" : "Ny";
}

// Isspannen i listan: ett tal, eller "165–225" när största skiljer sig från minsta.
std::string lisSpanRangeText(const lic::Effective& effective)
{
    const std::string low = showNumber(effective.fields[static_cast<std::size_t>(lisFieldRow(lic::Field::MinSpan))].text);
    const std::string high = showNumber(effective.fields[static_cast<std::size_t>(lisFieldRow(lic::Field::MaxSpan))].text);
    if (low.empty() && high.empty())
        return "–";
    if (high.empty() || low == high)
        return low;
    return low.empty() ? high : low + "–" + high;
}

// Sant när upplysningen gäller hela beräkningen och inte en rad i resultatet.
bool lisWholeIssue(const lic::Issue& issue)
{
    return issue.row < 0;
}

// Första upplysningen för hela beräkningen som stoppar den (Missing eller Error), annars tom.
std::string lisFirstStopper(const lic::Calculation& calc)
{
    for (const auto& issue : calc.issues)
        if (lisWholeIssue(issue) && issue.kind != kalkyl::linecalc::LineIssueKind::Warning)
            return issue.message;
    return {};
}

// Antalet rader i resultatet som har en anmärkning.
int lisRemarkCount(const lic::Calculation& calc)
{
    int count = 0;
    if (!calc.result)
        return 0;
    for (std::size_t i = 0; i < calc.result->rows.size(); ++i)
        if (!lic::remarkText(calc, static_cast<int>(i)).empty())
            ++count;
    return count;
}

// Statusraden: antalet spannlängder och anmärkningar, med första varningen för hela beräkningen,
// eller första upplysningen som stoppar beräkningen.
std::string lisStatusText(const lic::Calculation& calc, lic::CalcMode mode)
{
    if (!calc.result)
        return lisFirstStopper(calc);
    const std::size_t n = calc.result->rows.size();
    std::string text = n == 1 ? std::string("1 spannlängd i läget ") : std::to_string(n) + " spannlängder i läget ";
    text += lisModeText(mode) + ".";
    const int remarks = lisRemarkCount(calc);
    if (remarks > 0)
        text += " " + std::to_string(remarks) + " med anmärkning.";
    for (const auto& issue : calc.issues) {
        if (lisWholeIssue(issue) && issue.kind == kalkyl::linecalc::LineIssueKind::Warning) {
            text += " " + issue.message;
            break;
        }
    }
    return text;
}

// Färgen för en upplysning: rött för fel, gult för saknat och varning.
gfx::Color lisIssueColor(kalkyl::linecalc::LineIssueKind kind)
{
    return kind == kalkyl::linecalc::LineIssueKind::Error ? kLisError : kLisWarn;
}

// Texten i kolumnen Källa för raden: valet som gäller.
std::string lisSourceCell(const std::vector<std::string>& choices, int index, lic::Field field, const lic::FieldValue& value)
{
    if (index >= 0 && static_cast<std::size_t>(index) < choices.size())
        return choices[static_cast<std::size_t>(index)];
    return lic::sourceText(field, value);
}

} // namespace

// Sant när fliken Lokal islast är framme.
bool MainWindow::localIceTabShown() const
{
    return flikar.selectedIndex() == flikar.pageIndex(lisSida);
}

// Platsen i localIceCalcs_ för den valda beräkningen, eller -1.
int MainWindow::selectedLocalIceIndex() const
{
    for (std::size_t i = 0; i < localIceCalcs_.size(); ++i)
        if (localIceCalcs_[i].id == localIceSelected_)
            return static_cast<int>(i);
    return -1;
}

// Läser källorna en gång, räknar varje beräkning och fyller allt som visar dem. Behåller den
// valda beräkningen, annars väljs den första. Ett fel visas i statusraden.
void MainWindow::refreshLocalIce()
{
    if (!project_ || !beforeGrid_ || !afterGrid_)
        return;
    auto sources = pdb::localIceSources(*project_);
    if (!sources) {
        gfx::log("Lokal islast kunde inte läsa projektet: %s", sources.error().detail.c_str());
        setPoleStatus("Lokal islast kunde inte läsa projektet: " + sources.error().message);
        return;
    }
    auto calcs = pdb::localIceCalcs(*project_);
    if (!calcs) {
        gfx::log("Lokal islast kunde inte läsas: %s", calcs.error().detail.c_str());
        setPoleStatus("Lokal islast kunde inte läsas: " + calcs.error().message);
        return;
    }
    localIceSources_ = std::move(sources).value();
    localIceCalcs_ = std::move(calcs).value();
    localIceEvaluations_.clear();
    for (const auto& calc : localIceCalcs_)
        localIceEvaluations_.push_back(pdb::evaluateLocalIce(localIceSources_, calc));
    if (selectedLocalIceIndex() < 0)
        localIceSelected_ = localIceCalcs_.empty() ? 0 : localIceCalcs_.front().id;

    localIceFilling_ = true;
    fillLocalIceSpanDrop();
    fillLocalIceList();
    fillLocalIceDetail();
    localIceFilling_ = false;
}

// Spannen vars båda stolpar ligger i det ändrade området i Stolptabell efter (förändrade ±2, som
// filtret och Sammanslagning). Utan förändrade stolpar blir listan tom.
namespace {
std::vector<kalkyl::projectdb::LocalIceSpanChoice>
changedLocalIceSpans(const std::vector<kalkyl::poletable::PoleRow>& before,
                     const std::vector<kalkyl::poletable::PoleRow>& after)
{
    namespace pv = kalkyl::poleview;
    const std::vector<bool> marks = pv::filterMarks(before, after);
    const pv::MarkedRange area = pv::changedArea(static_cast<int>(after.size()), marks, pv::kMargin);
    // Radens plats i after på id, eller -1.
    const auto indexOf = [&](std::int64_t id) {
        for (std::size_t i = 0; i < after.size(); ++i)
            if (after[i].id == id)
                return static_cast<int>(i);
        return -1;
    };
    const auto inArea = [&](int i) { return i >= 0 && area.first >= 0 && i >= area.first && i <= area.last; };
    std::vector<kalkyl::projectdb::LocalIceSpanChoice> out;
    for (auto& choice : kalkyl::projectdb::localIceSpanChoices(after))
        if (inArea(indexOf(choice.key.a)) && inArea(indexOf(choice.key.b)))
            out.push_back(std::move(choice));
    return out;
}
} // namespace

// Rullistan med spann i Stolptabell efter, bara bland de förändrade stolparna ±2. Valet behålls när
// spannet finns kvar, annars väljs spannet för den valda automatiska beräkningen, eller det första.
void MainWindow::fillLocalIceSpanDrop()
{
    std::optional<kalkyl::lineheight::SpanKey> keep;
    const int old = lisSpannDrop.selectedIndex();
    if (old >= 0 && static_cast<std::size_t>(old) < localIceSpans_.size())
        keep = localIceSpans_[static_cast<std::size_t>(old)].key;
    const int selected = selectedLocalIceIndex();
    if (!keep && selected >= 0 && localIceCalcs_[static_cast<std::size_t>(selected)].kind == lic::Kind::Automatic)
        keep = kalkyl::lineheight::spanKey(localIceCalcs_[static_cast<std::size_t>(selected)].rowA,
                                           localIceCalcs_[static_cast<std::size_t>(selected)].rowB);

    localIceSpans_ = changedLocalIceSpans(beforeGrid_->rows(), localIceSources_.after);
    std::vector<std::string> items;
    int index = localIceSpans_.empty() ? -1 : 0;
    for (std::size_t i = 0; i < localIceSpans_.size(); ++i) {
        items.push_back(localIceSpans_[i].label);
        if (keep && localIceSpans_[i].key == *keep)
            index = static_cast<int>(i);
    }
    lisSpannDrop.setItems(std::move(items));
    lisSpannDrop.setSelectedIndex(index);
}

// Listan med beräkningar: spannet eller Manuell, läget, linberäkningen, isspannen, islasten, antalet
// spann och största kraften och mallarna. Automatiska rader har Sync-bild och rosa ton, manuella gul.
void MainWindow::fillLocalIceList()
{
    std::vector<glaze::DataGrid::Row> rows;
    localIceListIds_.clear();
    for (std::size_t i = 0; i < localIceCalcs_.size(); ++i) {
        const auto& calc = localIceCalcs_[i];
        const auto& ev = localIceEvaluations_[i];
        const bool automatic = calc.kind == lic::Kind::Automatic;
        glaze::DataGrid::Row row;
        if (automatic)
            row.img = glaze::stockIcon(glaze::StockIcon::Sync);
        std::string lineText = "–";
        if (ev.lineInput)
            lineText = conductorText(*ev.lineInput) + " · aₙ " + spanText(*ev.lineInput) + " m · σ₀ " +
                       tensionText(*ev.lineInput) + " MPa";
        const auto text = [&](lic::Field field) {
            return showNumber(ev.effective.fields[static_cast<std::size_t>(lisFieldRow(field))].text);
        };
        const std::string force = lic::maxForceText(ev.calculation);
        const std::string mall = lic::mallRangeText(ev.calculation);
        row.cells = {automatic ? (ev.linked.spanLabel.empty() ? std::string("–") : ev.linked.spanLabel) : std::string("Manuell"),
                     lisModeText(calc.mode),
                     lineText,
                     lisSpanRangeText(ev.effective),
                     text(lic::Field::Ice),
                     text(lic::Field::SpanCount),
                     force.empty() ? std::string("–") : force,
                     mall.empty() ? std::string("–") : mall,
                     calc.note};
        rows.push_back(std::move(row));
        localIceListIds_.push_back(calc.id);
    }
    lisLista.setRows(std::move(rows));

    const gfx::Color red{200, 0, 0, 255};
    for (std::size_t i = 0; i < localIceCalcs_.size(); ++i) {
        const int row = static_cast<int>(i);
        const bool automatic = localIceCalcs_[i].kind == lic::Kind::Automatic;
        const gfx::Color tone = rowTone(automatic ? kRose : kAmber, i);
        const bool failed = !localIceEvaluations_[i].calculation.result;
        for (int col = 0; col < lisLista.columnCount(); ++col)
            lisLista.setCellColor(row, col, tone, failed && (col == 6 || col == 7) ? std::optional<gfx::Color>(red) : std::nullopt);
    }
    const int selected = selectedLocalIceIndex();
    if (selected >= 0) {
        lisLista.setSelected(selected, true);
        lisLista.ensureVisible(selected);
    }
}

// Linberäkningens rullista. Manuellt läge: Välj linberäkning och alla linberäkningar, med samma text
// som menyn Koppla befintlig. Automatiskt läge: en avstängd post med faslinan efter ombyggnad.
void MainWindow::fillLocalIceLineDrop()
{
    localIceLineIds_.clear();
    const int selected = selectedLocalIceIndex();
    std::vector<std::string> items;
    int index = 0;
    std::string tip;
    if (selected >= 0) {
        const auto& calc = localIceCalcs_[static_cast<std::size_t>(selected)];
        const auto& ev = localIceEvaluations_[static_cast<std::size_t>(selected)];
        for (const auto& issue : ev.calculation.issues)
            if (issue.field == lic::Field::Line && tip.empty())
                tip = issue.message;
        if (calc.kind == lic::Kind::Automatic) {
            std::string text = "ingen linberäkning i Dokumentation";
            if (ev.lineCalc)
                for (std::size_t i = 0; i < lineCalcs_.size(); ++i)
                    if (lineCalcs_[i].id == ev.lineCalc->id)
                        text = lineCalcSummary(i);
            items.push_back("Faslinan efter ombyggnad: " + text);
            localIceLineIds_.push_back(0);
        } else {
            items.push_back("Välj linberäkning");
            localIceLineIds_.push_back(0);
            for (std::size_t i = 0; i < lineCalcs_.size(); ++i) {
                items.push_back(lineCalcSummary(i));
                localIceLineIds_.push_back(lineCalcs_[i].id);
                if (calc.lineCalcId && *calc.lineCalcId == lineCalcs_[i].id)
                    index = static_cast<int>(i) + 1;
            }
        }
    }
    lisLinDrop.setItems(std::move(items));
    lisLinDrop.setSelectedIndex(localIceLineIds_.empty() ? -1 : index);
    lisLinDrop.setToolTip(tip);
}

// Indata, Underlag, Resultat och statusraden för den valda beräkningen, och knapparna.
void MainWindow::fillLocalIceDetail()
{
    const bool was = localIceFilling_;
    localIceFilling_ = true;
    const int selected = selectedLocalIceIndex();
    if (selected >= 0) {
        const auto& calc = localIceCalcs_[static_cast<std::size_t>(selected)];
        (calc.mode == lic::CalcMode::Excel ? lisExcelRadio : lisNyRadio).setChecked(true);
        lisAnteckning.setText(calc.note);
    } else {
        lisAnteckning.setText("");
    }
    fillLocalIceLineDrop();
    fillLocalIceInputs();

    // Underlag: raderna ur infoRows, eller bara spannet när linberäkningen saknas.
    std::vector<glaze::DataGrid::Row> info;
    if (selected >= 0) {
        const auto& calc = localIceCalcs_[static_cast<std::size_t>(selected)];
        const auto& ev = localIceEvaluations_[static_cast<std::size_t>(selected)];
        if (ev.lineInput && ev.basis) {
            for (const auto& r : lic::infoRows(*ev.lineInput, *ev.basis, calc.kind == lic::Kind::Automatic ? &ev.linked : nullptr))
                info.push_back({{r.label, r.value}});
        } else if (calc.kind == lic::Kind::Automatic) {
            info.push_back({{"Spann", ev.linked.spanLabel}});
            if (ev.linked.spanM)
                info.push_back({{"Spannlängd (m)", meters(*ev.linked.spanM)}});
        }
    }
    lisUnderlagGrid.setRows(std::move(info));

    fillLocalIceResults();
    updateLocalIceButtons();
    localIceFilling_ = was;
}

// Indata: en rad per fält i slaget (lic::inputFields; en automatisk beräkning har inte isspannen
// och intervallet) med värdet som gäller och källan. Ett värde som inte är eget visas dämpat.
// Källan är en rullista med valen för fältet, låst när det bara finns ett. Upplysningar om ett
// fält ger rubrikcellen färg och tooltip.
void MainWindow::fillLocalIceInputs()
{
    const int selected = selectedLocalIceIndex();
    const bool ro = readOnly();
    localIceFields_.clear();
    if (selected >= 0)
        localIceFields_ = lic::inputFields(localIceCalcs_[static_cast<std::size_t>(selected)].kind);
    localIceChoices_.assign(localIceFields_.size(), {});
    localIceDim_.assign(localIceFields_.size(), false);
    std::vector<glaze::DataGrid::Row> rows;
    if (selected >= 0) {
        const auto& calc = localIceCalcs_[static_cast<std::size_t>(selected)];
        const auto& ev = localIceEvaluations_[static_cast<std::size_t>(selected)];
        const bool byggPm = lic::hasByggPmIce(calc.kind, ev.linked);
        for (std::size_t r = 0; r < localIceFields_.size(); ++r) {
            const lic::Field field = localIceFields_[r];
            const lic::FieldValue& value = ev.effective.fields[static_cast<std::size_t>(lisFieldRow(field))];
            localIceChoices_[r] = lic::sourceChoices(field, calc.kind, byggPm);
            const int index = lic::sourceIndex(calc, field, byggPm);
            localIceDim_[r] = value.source != lic::Source::Own && value.source != lic::Source::Preset;
            glaze::DataGrid::Row row;
            row.cells = {std::string(lic::fieldLabel(field)), showNumber(value.text),
                         lisSourceCell(localIceChoices_[r], index, field, value)};
            rows.push_back(std::move(row));
        }
    }
    lisIndataGrid.setRows(std::move(rows));
    if (selected >= 0) {
        const auto& calc = localIceCalcs_[static_cast<std::size_t>(selected)];
        const auto& ev = localIceEvaluations_[static_cast<std::size_t>(selected)];
        const bool byggPm = lic::hasByggPmIce(calc.kind, ev.linked);
        for (std::size_t r = 0; r < localIceFields_.size(); ++r) {
            const int row = static_cast<int>(r);
            const lic::Field field = localIceFields_[r];
            const lic::FieldValue& value = ev.effective.fields[static_cast<std::size_t>(lisFieldRow(field))];

            glaze::DataGrid::EditorSpec valueSpec;
            valueSpec.editor = glaze::DataGrid::Editor::Text;
            valueSpec.readOnly = ro;
            lisIndataGrid.setCellEditor(row, kLisValueColumn, valueSpec);

            glaze::DataGrid::EditorSpec sourceSpec;
            sourceSpec.editor = glaze::DataGrid::Editor::Choice;
            sourceSpec.choices = localIceChoices_[r];
            sourceSpec.readOnly = ro || localIceChoices_[r].size() <= 1;
            lisIndataGrid.setCellEditor(row, kLisSourceColumn, sourceSpec);

            std::string sourceTip;
            switch (value.source) {
            case lic::Source::Clash: sourceTip = ev.linked.chain.detail; break;
            case lic::Source::ByggPm: sourceTip = "Värdet kommer ur Dokumentation, raden Lokal islast (ByggPM)."; break;
            case lic::Source::Span: sourceTip = "Spannets längd ur Stolptabell efter."; break;
            case lic::Source::NormalSpan: sourceTip = "Antalet spann i faslinans normalspann " + ev.linked.normalSpanLabel + "."; break;
            default: break;
            }
            lisIndataGrid.setCellToolTip(row, kLisSourceColumn, sourceTip);
            if (field == lic::Field::Ice && byggPm &&
                (value.source == lic::Source::Own || value.source == lic::Source::Preset))
                lisIndataGrid.setCellToolTip(row, kLisValueColumn,
                                             "ByggPM anger " + showNumber(ev.linked.byggPmIceText) +
                                                 " N/m. Delete eller valet ByggPM återställer det värdet.");

            for (const auto& issue : ev.calculation.issues) {
                if (!lisWholeIssue(issue) || issue.field != field)
                    continue;
                lisIndataGrid.setCellColor(row, 0, lisIssueColor(issue.kind), std::nullopt);
                lisIndataGrid.setCellToolTip(row, 0, issue.message);
                break;
            }
        }
    }

    // SheetGrid ger Excel-markering, kopiering och inklistring i kolumnen Värde.
    if (!localIceInputSheet_) {
        if (!localIceInputHost_)
            localIceInputHost_ = std::make_unique<LocalIceSheetHost>(*this, true);
        kalkyl::sheetgrid::SheetShape shape;
        shape.rowCount = static_cast<int>(localIceFields_.size());
        shape.columnCount = 3;
        shape.firstColumn = 1;
        shape.headerTakesRow = false;
        shape.skipRow = [](int) { return false; };
        shape.isInput = [this](int, int column) { return column == kLisValueColumn && selectedLocalIceIndex() >= 0; };
        shape.accept = [this](int row, int, const std::string& field) -> std::optional<std::string> {
            if (row < 0 || static_cast<std::size_t>(row) >= localIceFields_.size())
                return std::nullopt;
            return lic::acceptField(localIceFields_[static_cast<std::size_t>(row)], field);
        };
        shape.columnName = [](int) { return std::string("Värde"); };
        localIceInputSheet_ = std::make_unique<kalkyl::sheetgrid::SheetGrid>(lisIndataGrid, std::move(shape), *localIceInputHost_);
    }
    localIceInputSheet_->rowsChanged();   // en automatisk och en manuell beräkning har olika många rader
    localIceInputSheet_->setReadOnly(ro);
    localIceInputSheet_->paintAll();
}

// Resultat: en rad per spannlängd, med arkets färger (kolumn 1 grå, de andra orange på rad 0, 2, 4 …).
// Anmärkningen får gul eller röd ton. I läget Ny har F ett tips med kraften på varje sida.
void MainWindow::fillLocalIceResults()
{
    const int selected = selectedLocalIceIndex();
    std::vector<glaze::DataGrid::Row> rows;
    localIceRowMarks_.clear();
    std::vector<std::string> forceTips;
    std::string status;
    std::string statusTip;
    bool stopped = false;
    kalkyl::linecalc::LineIssueKind stopKind = kalkyl::linecalc::LineIssueKind::Missing;
    if (selected >= 0) {
        const auto& calc = localIceCalcs_[static_cast<std::size_t>(selected)];
        const auto& ev = localIceEvaluations_[static_cast<std::size_t>(selected)];
        const lic::Calculation& result = ev.calculation;
        if (result.result) {
            const lic::CalcMode mode = result.result->mode;
            for (std::size_t i = 0; i < result.result->rows.size(); ++i) {
                const lic::Row& r = result.result->rows[i];
                const int index = static_cast<int>(i);
                glaze::DataGrid::Row row;
                row.cells = {lic::spanText(r.spanM),
                             r.computed ? lic::forceText(r, mode) : std::string("–"),
                             r.computed ? lic::sagText(r, mode) : std::string("–"),
                             r.computed ? lic::mallText(r, mode) : std::string("–"),
                             lic::remarkText(result, index)};
                rows.push_back(std::move(row));
                int mark = 0;
                for (const auto& issue : result.issues)
                    if (issue.row == index)
                        mark = std::max(mark, issue.kind == kalkyl::linecalc::LineIssueKind::Error ? 2 : 1);
                localIceRowMarks_.push_back(mark);
                forceTips.push_back(mode == lic::CalcMode::New && r.computed
                                        ? "Vänster sida: " + meters(r.forceLeftN, 1) + " N, höger sida: " + meters(r.forceRightN, 1) + " N"
                                        : std::string());
            }
        } else {
            for (const auto& issue : result.issues)
                if (lisWholeIssue(issue) && issue.kind != kalkyl::linecalc::LineIssueKind::Warning) {
                    stopped = true;
                    stopKind = issue.kind;
                    break;
                }
        }
        status = lisStatusText(result, calc.mode);
        std::vector<std::string> all;
        for (const auto& issue : result.issues)
            if (lisWholeIssue(issue))
                all.push_back(issue.message);
        statusTip = joinTexts(all, kNl);
    } else {
        status = "Lägg till ett spann eller skapa en manuell beräkning.";
    }
    lisResultatGrid.setRows(std::move(rows));
    for (std::size_t i = 0; i < forceTips.size(); ++i)
        if (!forceTips[i].empty())
            lisResultatGrid.setCellToolTip(static_cast<int>(i), kLisForceColumn, forceTips[i]);

    lisStatus.setText(status);
    lisStatus.setToolTip(statusTip);
    if (stopped)
        lisStatus.setColor(stopKind == kalkyl::linecalc::LineIssueKind::Error ? gfx::Color{200, 0, 0, 255} : gfx::Color{200, 120, 0, 255});
    else
        lisStatus.setRole(glaze::Label::Role::Text);

    // SheetGrid i Resultat görs om när antalet rader ändras. Tabellen är skrivskyddad.
    const int count = static_cast<int>(localIceRowMarks_.size());
    if (!localIceResultSheet_ || localIceResultSheetRows_ != count) {
        if (!localIceResultHost_)
            localIceResultHost_ = std::make_unique<LocalIceSheetHost>(*this, false);
        kalkyl::sheetgrid::SheetShape shape;
        shape.rowCount = count;
        shape.columnCount = 5;
        shape.firstColumn = 0;
        shape.headerTakesRow = false;
        shape.skipRow = [](int) { return false; };
        shape.isInput = [](int, int) { return false; };
        shape.accept = [](int, int, const std::string&) -> std::optional<std::string> { return std::nullopt; };
        shape.columnName = [](int) { return std::string(); };
        localIceResultSheet_ = std::make_unique<kalkyl::sheetgrid::SheetGrid>(lisResultatGrid, std::move(shape), *localIceResultHost_);
        localIceResultSheetRows_ = count;
    }
    localIceResultSheet_->setReadOnly(true);
    localIceResultSheet_->paintAll();
}

// Knapparna, radioknapparna, rullistorna och anteckningen: tända efter valet, avstängda
// skrivskyddat. Linberäkningen kan bara väljas för en manuell beräkning.
void MainWindow::updateLocalIceButtons()
{
    const int selected = selectedLocalIceIndex();
    const bool has = selected >= 0;
    const bool write = !readOnly();
    const bool manual = has && localIceCalcs_[static_cast<std::size_t>(selected)].kind == lic::Kind::Manual;
    setOn(lisSpannDrop, write && !localIceSpans_.empty());
    setOn(lisLaggTillBtn, write && lisSpannDrop.selectedIndex() >= 0);
    setOn(lisNyManuellBtn, write);
    setOn(lisKopieraBtn, has && write);
    setOn(lisTaBortBtn, has && write);
    setOn(lisLinDrop, manual && write);
    setOn(lisNyRadio, has && write);
    setOn(lisExcelRadio, has && write);
    setOn(lisAnteckning, has && write);
}

// Sparar posten och läser om fliken. Ett fel visas (ett spann som försvunnit eller redan har en
// beräkning i statusraden, andra fel i en ruta). Svarar med id:t, eller 0 vid fel.
std::int64_t MainWindow::saveLocalIce(const lic::StoredCalc& calc)
{
    const auto saved = pdb::saveLocalIceCalc(*project_, calc);
    if (!saved) {
        const auto code = saved.error().code;
        if (code == kalkyl::core::ErrorCode::NotFound || code == kalkyl::core::ErrorCode::Invalid) {
            setPoleStatus(saved.error().message);
        } else {
            gfx::log("Lokal islast kunde inte sparas: %s", saved.error().detail.c_str());
            glaze::messageBox(*this, "Lokal islast kunde inte sparas." + kNl + saved.error().message, "Kalkyl",
                              glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
        }
        refreshLocalIce();
        return 0;
    }
    updateTitle();
    localIceSelected_ = saved.value();
    refreshLocalIce();
    return saved.value();
}

// Väljer fliken och skapar spannets automatiska beräkning, eller väljer den som redan finns.
// Skrivskyddat skapas ingen ny.
void MainWindow::showLocalIceFor(kalkyl::lineheight::SpanKey span)
{
    commitEdits();
    flikar.setSelectedIndex(flikar.pageIndex(lisSida));
    refreshLocalIce();
    for (const auto& calc : localIceCalcs_) {
        if (calc.kind == lic::Kind::Automatic && kalkyl::lineheight::spanKey(calc.rowA, calc.rowB) == span) {
            localIceSelected_ = calc.id;
            refreshLocalIce();
            return;
        }
    }
    if (readOnly()) {
        setPoleStatus("Projektet är skrivskyddat, så beräkningen kan inte läggas till.");
        return;
    }
    lic::StoredCalc calc;
    calc.kind = lic::Kind::Automatic;
    calc.rowA = span.a;
    calc.rowB = span.b;
    calc.mode = lic::CalcMode::New;
    saveLocalIce(calc);
}

// Islastkartan: standardens text och den schematiska kartan i samma fönster som PM:en.
void MainWindow::showLocalIceMap()
{
    LineCalcInfoDialog dlg;
    dlg.setDocument("Lokal islast per lina", kalkyl::res::kLocalIceMapMd);
    dlg.run(*this);
}

// Rullistan med spann: har spannet en beräkning väljs den i listan.
void MainWindow::lisSpannDropChanged(glaze::Widget*, glaze::ChangeArgs&)
{
    if (localIceFilling_)
        return;
    const int index = lisSpannDrop.selectedIndex();
    if (index >= 0 && static_cast<std::size_t>(index) < localIceSpans_.size()) {
        const auto& key = localIceSpans_[static_cast<std::size_t>(index)].key;
        for (const auto& calc : localIceCalcs_)
            if (calc.kind == lic::Kind::Automatic && kalkyl::lineheight::spanKey(calc.rowA, calc.rowB) == key)
                localIceSelected_ = calc.id;
    }
    refreshLocalIce();
}

// Lägg till spannet: skapar spannets automatiska beräkning eller väljer den som redan finns.
void MainWindow::lisLaggTillBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    const int index = lisSpannDrop.selectedIndex();
    if (index < 0 || static_cast<std::size_t>(index) >= localIceSpans_.size())
        return;
    showLocalIceFor(localIceSpans_[static_cast<std::size_t>(index)].key);
}

// Ny manuell beräkning: förvalen, och faslinans linberäkning efter ombyggnad när den finns.
void MainWindow::lisNyManuellBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    commitEdits();
    if (readOnly())
        return;
    lic::StoredCalc calc;
    calc.kind = lic::Kind::Manual;
    calc.mode = lic::CalcMode::New;
    const std::string key = pdb::lineCalcDocKey(Wire::Phase, Stage::After);
    for (const auto& lc : lineCalcs_)
        if (std::find(lc.docKeys.begin(), lc.docKeys.end(), key) != lc.docKeys.end())
            calc.lineCalcId = lc.id;
    saveLocalIce(calc);
}

// Kopiera: en manuell kopia med värdena som gäller. En automatisk beräkning blir en manuell kopia.
void MainWindow::lisKopieraBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    commitEdits();
    const int selected = selectedLocalIceIndex();
    if (selected < 0 || readOnly())
        return;
    const auto& calc = localIceCalcs_[static_cast<std::size_t>(selected)];
    const auto& ev = localIceEvaluations_[static_cast<std::size_t>(selected)];
    std::optional<std::int64_t> lineCalcId = calc.lineCalcId;
    if (calc.kind == lic::Kind::Automatic)
        lineCalcId = ev.lineCalc ? std::optional<std::int64_t>(ev.lineCalc->id) : std::nullopt;
    lic::StoredCalc copy = lic::copyOf(calc, ev.effective, lineCalcId, ev.linked);
    copy.id = 0;
    saveLocalIce(copy);
}

// Ta bort: frågar och tar sedan bort den valda beräkningen.
void MainWindow::lisTaBortBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    commitEdits();
    const int selected = selectedLocalIceIndex();
    if (selected < 0 || readOnly())
        return;
    const auto& calc = localIceCalcs_[static_cast<std::size_t>(selected)];
    const auto& ev = localIceEvaluations_[static_cast<std::size_t>(selected)];
    const std::string what = calc.kind == lic::Kind::Automatic
                                 ? "Lokal islast för spannet " + ev.linked.spanLabel
                                 : std::string("den manuella beräkningen") + (calc.note.empty() ? "" : " " + calc.note);
    if (glaze::messageBox(*this, "Ta bort " + what + " ur projektet?", "Ta bort beräkning",
                          glaze::MessageBoxButtons::YesNo, glaze::MessageBoxType::Warning) != glaze::DialogResult::Yes)
        return;
    const auto done = pdb::removeLocalIceCalc(*project_, calc.id);
    if (!done) {
        gfx::log("Lokal islast kunde inte tas bort: %s", done.error().detail.c_str());
        glaze::messageBox(*this, done.error().message, "Kalkyl", glaze::MessageBoxButtons::OK, glaze::MessageBoxType::Error);
    } else {
        updateTitle();
    }
    localIceSelected_ = 0;
    refreshLocalIce();
}

// Valet i listan ändrades: Indata, Underlag och Resultat visar den valda beräkningen.
void MainWindow::lisListaSelectionChanged(glaze::Widget*, glaze::ChangeArgs&)
{
    if (localIceFilling_)
        return;
    const auto rows = lisLista.selectedRows();
    if (rows.empty() || rows.front() < 0 || static_cast<std::size_t>(rows.front()) >= localIceListIds_.size())
        return;
    localIceSelected_ = localIceListIds_[static_cast<std::size_t>(rows.front())];
    localIceFilling_ = true;
    fillLocalIceSpanDrop();
    fillLocalIceDetail();
    localIceFilling_ = false;
}

// Linberäkningen för en manuell beräkning.
void MainWindow::lisLinDropChanged(glaze::Widget*, glaze::ChangeArgs&)
{
    const int selected = selectedLocalIceIndex();
    if (localIceFilling_ || readOnly() || selected < 0)
        return;
    lic::StoredCalc calc = localIceCalcs_[static_cast<std::size_t>(selected)];
    if (calc.kind != lic::Kind::Manual)
        return;
    const int index = lisLinDrop.selectedIndex();
    calc.lineCalcId.reset();
    if (index > 0 && static_cast<std::size_t>(index) < localIceLineIds_.size())
        calc.lineCalcId = localIceLineIds_[static_cast<std::size_t>(index)];
    if (calc != localIceCalcs_[static_cast<std::size_t>(selected)])
        saveLocalIce(calc);
}

// Läget Ny eller Excel sparas direkt, och beräkningen räknas om i det nya läget.
void MainWindow::lisLageChanged(glaze::Widget*, glaze::ChangeArgs&)
{
    const int selected = selectedLocalIceIndex();
    if (localIceFilling_ || readOnly() || selected < 0)
        return;
    lic::StoredCalc calc = localIceCalcs_[static_cast<std::size_t>(selected)];
    calc.mode = lisExcelRadio.isChecked() ? lic::CalcMode::Excel : lic::CalcMode::New;
    if (calc != localIceCalcs_[static_cast<std::size_t>(selected)])
        saveLocalIce(calc);
}

// i-knappen vid lägena: PM:et om avstegen från Excel-arket.
void MainWindow::lisLageInfoBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    LineCalcInfoDialog dlg;
    dlg.setDocument("Lokal islast och Excel-arket", kalkyl::res::kLocalIceExcelMd);
    dlg.run(*this);
}

// Islastkarta: öppnar kartan, också skrivskyddat och utan vald beräkning.
void MainWindow::lisIslastInfoBtnClicked(glaze::Widget*, glaze::ClickArgs&)
{
    showLocalIceMap();
}

// En cell i Indata sparades. Kolumn Värde blir ett eget värde, och kolumn Källa väljer källan.
// En oförändrad text i ett dämpat värde gör det inte eget.
void MainWindow::lisIndataGridCommitted(glaze::Widget*, glaze::CellChangeArgs& e)
{
    const int selected = selectedLocalIceIndex();
    if (localIceFilling_ || readOnly() || selected < 0 || e.row < 0 ||
        static_cast<std::size_t>(e.row) >= localIceFields_.size())
        return;
    const auto r = static_cast<std::size_t>(e.row);
    const lic::Field field = localIceFields_[r];
    const auto& ev = localIceEvaluations_[static_cast<std::size_t>(selected)];
    const lic::FieldValue& current = ev.effective.fields[static_cast<std::size_t>(lisFieldRow(field))];
    if (e.column == kLisValueColumn) {
        const std::string text = lisIndataGrid.cell(e.row, e.column);
        if (r < localIceDim_.size() && localIceDim_[r] && text == showNumber(current.text))
            return;
        applyLocalIceEdits({{e.row, e.column, text}});
        return;
    }
    if (e.column != kLisSourceColumn || r >= localIceChoices_.size())
        return;
    const std::string chosen = lisIndataGrid.cell(e.row, e.column);
    const auto& choices = localIceChoices_[r];
    const auto found = std::find(choices.begin(), choices.end(), chosen);
    if (found == choices.end())
        return;
    lic::StoredCalc calc = localIceCalcs_[static_cast<std::size_t>(selected)];
    lic::chooseSource(calc, field, static_cast<int>(found - choices.begin()), current,
                      lic::hasByggPmIce(calc.kind, ev.linked));
    if (calc != localIceCalcs_[static_cast<std::size_t>(selected)])
        saveLocalIce(calc);
    else
        refreshLocalIce();
}

// Tangenterna i Indata: Excel-beteendet (kopiera, klistra in, Delete).
void MainWindow::lisIndataGridKeyDown(glaze::Widget*, glaze::KeyArgs& e)
{
    if (localIceInputSheet_)
        localIceInputSheet_->keyDown(e);
}

// Musen i Indata: markeringen.
void MainWindow::lisIndataGridMouseUp(glaze::Widget*, glaze::MouseArgs& e)
{
    if (localIceInputSheet_)
        localIceInputSheet_->mouseUp(e);
}

// Snabbmenyn i Indata: kopiera, klistra in, töm och Islastkarta på islastens rad.
void MainWindow::lisIndataGridContextMenu(glaze::Widget*, glaze::ContextMenuArgs& e)
{
    if (localIceInputSheet_)
        localIceInputSheet_->contextMenu(e);
}

// Anteckningen sparas när fältet lämnas.
void MainWindow::lisAnteckningCommitted(glaze::Widget*, glaze::ChangeArgs&)
{
    const int selected = selectedLocalIceIndex();
    if (localIceFilling_ || readOnly() || selected < 0)
        return;
    lic::StoredCalc calc = localIceCalcs_[static_cast<std::size_t>(selected)];
    calc.note = lisAnteckning.text();
    if (calc != localIceCalcs_[static_cast<std::size_t>(selected)])
        saveLocalIce(calc);
}

// Resultattabellen: markering och kopiering.
void MainWindow::lisResultatGridKeyDown(glaze::Widget*, glaze::KeyArgs& e)
{
    if (localIceResultSheet_)
        localIceResultSheet_->keyDown(e);
}

void MainWindow::lisResultatGridMouseUp(glaze::Widget*, glaze::MouseArgs& e)
{
    if (localIceResultSheet_)
        localIceResultSheet_->mouseUp(e);
}

void MainWindow::lisResultatGridContextMenu(glaze::Widget*, glaze::ContextMenuArgs& e)
{
    if (localIceResultSheet_)
        localIceResultSheet_->contextMenu(e);
}

// Ändrade värden i Indata (en cell, en inklistring eller Delete): varje text kontrolleras och blir
// ett eget värde, och en tom text ger källan tillbaka. Den första texten som inte passar visas.
void MainWindow::applyLocalIceEdits(const std::vector<kalkyl::sheetgrid::CellEdit>& edits)
{
    const int selected = selectedLocalIceIndex();
    if (readOnly() || selected < 0)
        return;
    lic::StoredCalc calc = localIceCalcs_[static_cast<std::size_t>(selected)];
    std::string rejected;
    for (const auto& edit : edits) {
        if (edit.column != kLisValueColumn || edit.row < 0 || static_cast<std::size_t>(edit.row) >= localIceFields_.size())
            continue;
        const lic::Field field = localIceFields_[static_cast<std::size_t>(edit.row)];
        if (!lic::setOwn(calc, field, edit.text) && rejected.empty())
            rejected = std::string(lic::fieldLabel(field)) + ": " + char{34} + edit.text + char{34} + " är inget giltigt värde.";
    }
    if (!rejected.empty())
        setPoleStatus(rejected + " Värdet ändrades inte.");
    if (calc != localIceCalcs_[static_cast<std::size_t>(selected)])
        saveLocalIce(calc);
    else
        refreshLocalIce();
}

// Kopians text: cellen som den visas.
std::string MainWindow::LocalIceSheetHost::copyText(int row, int column) const
{
    return inputs_ ? window_.lisIndataGrid.cell(row, column) : window_.lisResultatGrid.cell(row, column);
}

// Cellens bakgrund. Indata: grått för ett värde som inte är eget. Resultat: som arket, kolumn 1 grå
// och de andra orange på rad 0, 2, 4 …, med gul eller röd ton på en anmärkning.
std::optional<gfx::Color> MainWindow::LocalIceSheetHost::baseColor(int row, int column) const
{
    if (inputs_) {
        if (column == kLisValueColumn && row >= 0 && static_cast<std::size_t>(row) < window_.localIceDim_.size() &&
            window_.localIceDim_[static_cast<std::size_t>(row)])
            return kLisDim;
        return std::nullopt;
    }
    if (column == 0)
        return kLisGray;
    if (column == kLisRemarkColumn && row >= 0 && static_cast<std::size_t>(row) < window_.localIceRowMarks_.size()) {
        const int mark = window_.localIceRowMarks_[static_cast<std::size_t>(row)];
        if (mark == 2)
            return kLisError;
        if (mark == 1)
            return kLisWarn;
    }
    if (row % 2 == 0)
        return kLisOrange;
    return std::nullopt;
}

// Ändringarna från en inklistring, Delete eller Ctrl+X i Indata. Resultatet är skrivskyddat.
void MainWindow::LocalIceSheetHost::applyEdits(const std::vector<kalkyl::sheetgrid::CellEdit>& edits)
{
    if (inputs_)
        window_.applyLocalIceEdits(edits);
}

// Snabbmenyn i Indata får Islastkarta… när markeringen omfattar islastens rad.
void MainWindow::LocalIceSheetHost::addMenuItems(glaze::Menu& menu, const kalkyl::sheetgrid::CellRect& selection)
{
    if (!inputs_)
        return;
    const auto& fields = window_.localIceFields_;
    const auto ice = std::find(fields.begin(), fields.end(), lic::Field::Ice);
    const int iceRow = ice == fields.end() ? -1 : static_cast<int>(ice - fields.begin());
    if (iceRow < 0 || selection.row0 > iceRow || selection.row1 < iceRow)
        return;
    menu.addSeparator();
    glaze::MenuItem& item = menu.addItem("Islastkarta…");
    item.onClick = [this] { window_.showLocalIceMap(); };
}

// Statusraden får SheetGrids meddelanden.
void MainWindow::LocalIceSheetHost::showStatus(const std::string& text)
{
    window_.setPoleStatus(text);
}

// ---------------------------------------------------------------------------------------------
// Synken mot PoleMate: glyfen i namnlisten, förbindelsen (libs/appLink) och logiken
// (libs/poleMateSync). Allt körs i UI-tråden, och tiden drivs av EN en-gångs-timer (syncTimer_).
// ---------------------------------------------------------------------------------------------

namespace {

// Vänteintervallet medan en fråga till PoleMate är obesvarad: Link skickar om en fråga efter busy
// utan att säga till, så fönstret tittar till med så här korta mellanrum tills svaret kommit.
constexpr std::chrono::milliseconds kPoleMateWatch{250};

// Ikonen i glyfen för en vy (ritade i src/polemate_icons.cpp).
const char* poleMateIconName(const kalkyl::polematesync::View& view)
{
    using kalkyl::polematesync::Phase;
    using kalkyl::polematesync::Status;
    switch (view.status) {
    case Status::Off:          return "PoleMateOff";
    case Status::NotLinked:    return "PoleMateUnlinked";
    case Status::WrongProject: return "PoleMateWrong";
    case Status::Linked:
        switch (view.phase) {
        case Phase::Idle:    return "PoleMateOk";
        case Phase::Pending:
        case Phase::Syncing: return "PoleMateBusy";
        case Phase::Problem: return "PoleMateProblem";
        }
        break;
    }
    return "PoleMateOff";
}

} // namespace

// Skickar frågan till Link och räknar den som obesvarad tills svaret kommer. Efteråt får fönstret veta
// att tiden kan ha ändrats.
void MainWindow::PoleMateRequester::request(std::string op, kalkyl::applink::Json body, kalkyl::applink::Done done)
{
    ++pending_;
    link_.request(std::move(op), std::move(body),
                  [this, done = std::move(done)](const kalkyl::applink::Response& response) {
                      if (pending_ > 0)
                          --pending_;
                      done(response);
                      if (activity_)
                          activity_();
                  });
    if (activity_)
        activity_();
}

// Förbindelsen är klar när hello är besvarat.
bool MainWindow::PoleMateRequester::ready() const
{
    return link_.ready();
}

// Skapar Link och Controller och kopplar ihop dem med fönstret: kopplingen läses ur projektet, Link
// anropar Controller, och Controller sparar bokföringen och visar läget. Därefter börjar Link ansluta
// till PoleMate (obegränsad väntan). Ett skrivskyddat projekt synkas med bokföringen i minnet.
void MainWindow::startPoleMate()
{
    namespace pms = kalkyl::polematesync;
    syncTimer_.setSingleShot(true);
    syncTimer_.onTick = [this](glaze::Timer* sender, glaze::TimerArgs& e) { syncTimerTick(sender, e); };
    syncBtn.onDropDown = [this] { fillSyncMenu(); };

    poleMateLink_ = std::make_unique<kalkyl::applink::Link>(glaze::threads::defaultContext());
    poleMateRequester_ = std::make_unique<PoleMateRequester>(*poleMateLink_, [this] { restartSyncTimer(); });
    pms::Environment env;
    env.log = [](const std::string& text) { gfx::log("PoleMate: %s", text.c_str()); };
    poleMateCtrl_ = std::make_unique<pms::Controller>(*poleMateRequester_, env);

    poleMateCtrl_->onView = [this](const pms::View& view) { poleMateViewChanged(view); };
    poleMateCtrl_->onStateChanged = [this](const kalkyl::projectdb::PoleMateLink& link,
                                           kalkyl::projectdb::LinkWrite how) { poleMateStateSaved(link, how); };
    poleMateCtrl_->onUnlinked = [this] { poleMateUnlinked(); };
    poleMateCtrl_->onDueChanged = [this] { restartSyncTimer(); };
    poleMateCtrl_->onGroundHeights = [this](const std::vector<pms::GroundHeight>& heights, bool automatic) {
        groundHeightsFetched(heights, automatic);
    };

    poleMateLink_->onReady = [this](const kalkyl::applink::HelloInfo& info) {
        if (poleMateCtrl_)
            poleMateCtrl_->connected(info);
        restartSyncTimer();
    };
    poleMateLink_->onDown = [this](std::string reason) {
        if (poleMateCtrl_)
            poleMateCtrl_->disconnected(reason);
        restartSyncTimer();
    };
    poleMateLink_->onEvent = [this](const kalkyl::applink::Event& event) {
        if (poleMateCtrl_)
            poleMateCtrl_->event(event);
        restartSyncTimer();
    };

    std::optional<kalkyl::projectdb::PoleMateLink> stored;
    if (auto read = kalkyl::projectdb::poleMateLink(*project_)) {
        stored = std::move(read).value();
    } else {
        gfx::log("Kopplingen till PoleMate kunde inte läsas: %s", read.error().detail.c_str());
    }
    poleMateCtrl_->setLink(std::move(stored), !readOnly());
    if (auto inputs = poleMateInputs())
        poleMateCtrl_->setInputs(std::move(*inputs));
    poleMateViewChanged(poleMateCtrl_->view());

    poleMateLink_->start(pms::helloParams(KALKYL_VERSION));
    restartSyncTimer();
}

// Stoppar timern och river Controller, förfrågaren och Link i den ordningen. Obesvarade frågor kastas
// bort, och ingen återanropning kan nå fönstret efteråt.
void MainWindow::stopPoleMate()
{
    syncTimer_.stop();
    poleMateCtrl_.reset();
    poleMateRequester_.reset();
    poleMateLink_.reset();
}

// Projektnamn ur Dokumentations värden (byggPmValues_), som det står. Tomt när raden saknas.
std::string MainWindow::docProjectName() const
{
    const std::size_t nameDef = defIndexForKey(std::string(kalkyl::projectdb::kProjectNameKey));
    return nameDef < byggPmValues_.size() ? byggPmValues_[nameDef][0] : std::string();
}

// Läser Stolptabell före och efter ur projektet (radernas id står bara där), projektnamnet ur
// Dokumentation (annars filnamnet utan ändelse) och spänningsnivån ur Sammanslagningens inställningar.
std::optional<kalkyl::polematesync::Inputs> MainWindow::poleMateInputs()
{
    auto before = kalkyl::projectdb::poles(*project_, Stage::Before);
    auto after = kalkyl::projectdb::poles(*project_, Stage::After);
    if (!before || !after) {
        const auto& error = !before ? before.error() : after.error();
        gfx::log("Stolptabellerna kunde inte läsas till PoleMate: %s", error.detail.c_str());
        return std::nullopt;
    }
    kalkyl::polematesync::Inputs inputs;
    inputs.before = std::move(before.value());
    inputs.after = std::move(after.value());

    inputs.projectName = kalkyl::tabletext::trimmed(docProjectName());
    if (inputs.projectName.empty()) {
        std::string file = kalkyl::platform::fileName(project_->path());
        const std::size_t dot = file.rfind('.');
        if (dot != std::string::npos && dot > 0)
            file.erase(dot);
        inputs.projectName = file.empty() ? project_->info().name : file;
    }
    if (auto settings = kalkyl::projectdb::clashSettings(*project_))
        inputs.voltageKv = settings.value().voltageKv;
    return inputs;
}

// Något som synken bygger på är ändrat och sparat. Controller väntar kDebounce efter den senaste
// ändringen innan ett pass startar.
void MainWindow::notifyPoleMate()
{
    if (!poleMateCtrl_)
        return;
    if (auto inputs = poleMateInputs())
        poleMateCtrl_->polesChanged(std::move(*inputs));
    restartSyncTimer();
}

// Stoppar timern och startar den om till den första tidpunkt som Controller (väntetid), Link
// (omsändning och ny anslutning) eller en obesvarad fråga (tittar till med kPoleMateWatch) väntar på.
// Utan väntande tid står timern still.
void MainWindow::restartSyncTimer()
{
    syncTimer_.stop();
    if (!poleMateCtrl_ || !poleMateLink_)
        return;
    using Clock = std::chrono::steady_clock;
    std::optional<Clock::time_point> due = poleMateCtrl_->nextDue();
    if (const auto linkDue = poleMateLink_->nextDue(); linkDue && (!due || *linkDue < *due))
        due = linkDue;
    if (poleMateRequester_ && poleMateRequester_->pending() > 0) {
        const auto watch = Clock::now() + kPoleMateWatch;
        if (!due || watch < *due)
            due = watch;
    }
    if (!due)
        return;
    const long long wait = std::chrono::duration_cast<std::chrono::milliseconds>(*due - Clock::now()).count();
    syncTimer_.setInterval(static_cast<int>(std::clamp<long long>(wait, glaze::Timer::kMinIntervalMs, 3600000)));
    syncTimer_.start();
}

// Tiden är inne: Link skickar om det som väntar, Controller startar ett pass om väntetiden har gått,
// och timern startas om till nästa tidpunkt.
void MainWindow::syncTimerTick(glaze::Timer*, glaze::TimerArgs&)
{
    if (!poleMateCtrl_ || !poleMateLink_)
        return;
    poleMateLink_->poll();
    poleMateCtrl_->tick();
    restartSyncTimer();
}

// Glyfens ikon och tooltip följer vyn. Menyn byggs först när den öppnas (fillSyncMenu).
void MainWindow::poleMateViewChanged(const kalkyl::polematesync::View& view)
{
    poleMateView_ = view;
    syncBtn.setImg(glaze::drawnIcon(poleMateIconName(view), 16, glaze::IconStyle::Auto));
    syncBtn.setToolTip(view.text);
}

// Bygger menyn före varje öppning: statusraden (släckt) och sedan Koppla, Synka nu, Visa i PoleMate och
// Koppla från, tända efter vad vyn tillåter. Statusraden står alltid kvar, så knappen öppnar alltid menyn.
void MainWindow::fillSyncMenu()
{
    const kalkyl::polematesync::View& view = poleMateView_;
    glaze::Menu& menu = syncBtn.menu();
    menu.items.clear();
    menu.addItem(view.text).enabled = false;
    menu.addSeparator();

    const bool relink = view.status == kalkyl::polematesync::Status::WrongProject && !view.linkedProject.empty();
    const std::string project = view.poleMateProject.empty() ? std::string("PoleMate-projektet")
                                                             : kalkyl::polematesync::quotedName(view.poleMateProject);
    glaze::MenuItem& link = menu.addItem((relink ? "Koppla om till " : "Koppla till ") + project);
    link.enabled = view.canLink;
    link.onClick = [this] { poleMateLinkAsked(); };

    glaze::MenuItem& sync = menu.addItem("Synka nu");
    sync.enabled = view.canSync;
    sync.onClick = [this] { poleMateSyncNow(); };

    glaze::MenuItem& show = menu.addItem("Visa i PoleMate");
    show.enabled = view.canShow;
    show.onClick = [this] { poleMateShow(); };

    glaze::MenuItem& unlink = menu.addItem("Koppla från");
    unlink.enabled = view.canUnlink;
    unlink.onClick = [this] { poleMateUnlinkAsked(); };
}

// Koppla till (eller om till) PoleMate-projektet som är öppet. Frågar först, och Controller skriver
// kopplingen (en ändring i projektet) och startar en full synk.
void MainWindow::poleMateLinkAsked()
{
    if (!poleMateCtrl_ || readOnly())
        return;
    commitEdits();
    const kalkyl::polematesync::View view = poleMateCtrl_->view();
    if (!view.canLink)
        return;
    const std::string target = kalkyl::polematesync::quotedName(view.poleMateProject);
    std::string text = view.linkedProject.empty()
                           ? "Koppla Kalkyl-projektet till PoleMate-projektet " + target + "?"
                           : "Kalkyl-projektet är kopplat till " + kalkyl::polematesync::quotedName(view.linkedProject) +
                                 ". Koppla om det till PoleMate-projektet " + target + "?";
    text += kNl + kNl + "Kalkyl lägger ut de förändrade stolparna ±2 och en ledning där.";
    if (glaze::messageBox(*this, text, "Koppla till PoleMate", glaze::MessageBoxButtons::YesNo,
                          glaze::MessageBoxType::Confirmation) != glaze::DialogResult::Yes)
        return;
    if (!poleMateCtrl_)
        return;
    if (auto inputs = poleMateInputs())
        poleMateCtrl_->setInputs(std::move(*inputs));
    if (!poleMateCtrl_->link(view.poleMateProject))
        setPoleStatus("Kopplingen till PoleMate gick inte att göra just nu.");
    restartSyncTimer();
}

// Koppla från. Frågar först, och lagret och ledningen lämnas kvar i PoleMate.
void MainWindow::poleMateUnlinkAsked()
{
    if (!poleMateCtrl_ || readOnly())
        return;
    commitEdits();
    const kalkyl::polematesync::View view = poleMateCtrl_->view();
    if (!view.canUnlink)
        return;
    const std::string text = "Koppla från PoleMate-projektet " + kalkyl::polematesync::quotedName(view.linkedProject) +
                             "?" + kNl + kNl +
                             "Lagret och ledningen ligger kvar i PoleMate, men Kalkyl uppdaterar dem inte längre.";
    if (glaze::messageBox(*this, text, "Koppla från PoleMate", glaze::MessageBoxButtons::YesNo,
                          glaze::MessageBoxType::Confirmation) != glaze::DialogResult::Yes)
        return;
    if (!poleMateCtrl_)
        return;
    poleMateCtrl_->unlink();
    restartSyncTimer();
}

// Synka nu: färska indata och ett pass direkt, också för skuggningen som inte gick tidigare.
void MainWindow::poleMateSyncNow()
{
    if (!poleMateCtrl_)
        return;
    commitEdits();
    if (auto inputs = poleMateInputs())
        poleMateCtrl_->setInputs(std::move(*inputs));
    poleMateCtrl_->syncNow();
    restartSyncTimer();
}

// Visa i PoleMate: kameran passas in på lagret. PoleMates fönster lyfts aldrig.
void MainWindow::poleMateShow()
{
    if (poleMateCtrl_)
        poleMateCtrl_->show();
    restartSyncTimer();
}

// Snabbmenyn i Stolptabell efter. Posten kommer bara när höjder går att hämta (vyn) och minst en av de
// markerade raderna, eller den högerklickade, har ett id på linjen i PoleMate. Klicket hämtar höjderna
// för just de raderna, och svaret kommer till groundHeightsFetched.
void MainWindow::addGroundMenuItem(glaze::Menu& menu, int row)
{
    if (readOnly() || !poleMateCtrl_ || !afterGrid_ || !poleMateCtrl_->view().canFetchGround)
        return;
    std::vector<int> picked = afterGrid_->selectedRows();
    if (picked.empty() && row >= 0)
        picked.push_back(row);
    const auto& rows = afterGrid_->rows();
    const std::vector<std::int64_t> onLine = poleMateCtrl_->groundRowIds();
    std::vector<std::int64_t> ids;
    for (const int m : picked) {
        if (m < 0 || static_cast<std::size_t>(m) >= rows.size())
            continue;
        const std::int64_t id = rows[static_cast<std::size_t>(m)].id;
        if (id > 0 && std::find(onLine.begin(), onLine.end(), id) != onLine.end())
            ids.push_back(id);
    }
    if (ids.empty())
        return;
    glaze::MenuItem& entry = menu.addItem("Hämta från PoleMate");
    entry.onClick = [this, ids] {
        if (poleMateCtrl_)
            poleMateCtrl_->fetchGround(ids);
        restartSyncTimer();
    };
}

// Höjderna ur profilen skrivs som Koordinat Z mark med flaggan hämtad från PoleMate i raderna med
// samma id i Stolptabell efter. En rad som redan har samma text och flaggan lämnas orörd, och en
// automatiskt hämtad höjd skrivs bara i en rad som fortfarande är märkt (annars har användaren
// skrivit värdet själv). PoleGrid sparar ändringen som en vanlig redigering; inga ändrade rader
// ger ingen sparning. Skrivskyddat gör ingenting.
void MainWindow::groundHeightsFetched(const std::vector<kalkyl::polematesync::GroundHeight>& heights, bool automatic)
{
    if (readOnly() || !afterGrid_ || heights.empty())
        return;
    const bool changed = afterGrid_->changeHeights([&heights, automatic](std::vector<kalkyl::poletable::PoleRow>& rows) {
        bool any = false;
        for (const auto& h : heights) {
            const auto it = std::find_if(rows.begin(), rows.end(),
                                         [&h](const kalkyl::poletable::PoleRow& r) { return r.id == h.rowId; });
            if (it == rows.end())
                continue;
            if (automatic && !it->zMarkPoleMate)
                continue;
            if (it->height == h.zText && it->zMarkPoleMate)
                continue;
            it->height = h.zText;
            it->zMarkPoleMate = true;
            any = true;
        }
        return any;
    });
    if (changed)
        setPoleStatus("Koordinat Z mark hämtad från PoleMate.");
}

// Controller vill spara kopplingen. Koppla är en ändring i projektet (Modified), och synkens bokföring
// skrivs tyst (Quiet): den gör varken projektet ändrat eller startar en automatisk sparning. Ett fel loggas.
void MainWindow::poleMateStateSaved(const kalkyl::projectdb::PoleMateLink& link, kalkyl::projectdb::LinkWrite how)
{
    const auto saved = kalkyl::projectdb::setPoleMateLink(*project_, link, how);
    if (!saved) {
        gfx::log("Kopplingen till PoleMate kunde inte sparas: %s", saved.error().detail.c_str());
        if (how == kalkyl::projectdb::LinkWrite::Modified)
            setPoleStatus("Kopplingen till PoleMate kunde inte sparas. " + saved.error().message);
        return;
    }
    if (how == kalkyl::projectdb::LinkWrite::Modified)
        updateTitle();
}

// Koppla från: kopplingen och bokföringen tas bort ur projektet, vilket är en ändring.
void MainWindow::poleMateUnlinked()
{
    const auto cleared = kalkyl::projectdb::clearPoleMateLink(*project_);
    if (!cleared) {
        gfx::log("Kopplingen till PoleMate kunde inte tas bort: %s", cleared.error().detail.c_str());
        setPoleStatus("Kopplingen till PoleMate kunde inte tas bort. " + cleared.error().message);
        return;
    }
    updateTitle();
}
