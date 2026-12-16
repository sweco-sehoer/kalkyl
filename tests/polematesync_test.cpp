#include <algorithm>
#include <chrono>
#include <cstdio>
#include <deque>
#include <iostream>
#include <limits>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <string>
#include <vector>

#include "appLink/errors.h"
#include "appLink/json.h"
#include "appLink/requester.h"
#include "poleMateSync/bodies.h"
#include "poleMateSync/controller.h"
#include "poleMateSync/plan.h"
#include "poleMateSync/selection.h"
#include "poleMateSync/signature.h"
#include "poleMateSync/status.h"
#include "poleTable/pole_table.h"
#include "projectdb/project_data.h"

using namespace kalkyl;
using namespace kalkyl::polematesync;
using applink::Json;
using applink::Response;
using poletable::PoleRow;
using std::chrono::milliseconds;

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

// Tolkar text som JSON i testerna, eller null vid fel.
Json J(const std::string& text)
{
    auto j = applink::parseJson(text);
    return j ? *j : Json();
}

// Tal som kanonisk decimaltext med n decimaler.
std::string dec(double v, int decimals)
{
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%.*f", decimals, v);
    return buffer;
}

// En syntetisk rad i en lång stolprad: ST001, ST002 ... med SWEREF-lika koordinater.
PoleRow makeRow(int i)
{
    PoleRow r;
    char name[16];
    std::snprintf(name, sizeof name, "ST%03d", i + 1);
    r.pole = name;
    r.north = dec(6512240.85 + 50.0 * i, 2);
    r.east = dec(674000.0 + 10.0 * i, 2);
    r.height = "41.2";
    r.lkl = "N";
    r.av = "9.5";
    r.av2 = "9.5";
    r.av3 = "9.5";
    return r;
}

std::vector<PoleRow> makeTable(int count)
{
    std::vector<PoleRow> rows;
    for (int i = 0; i < count; ++i)
        rows.push_back(makeRow(i));
    return rows;
}

// Före och efter: lika tabeller på count rader, efter med id.
struct Tables {
    std::vector<PoleRow> before;
    std::vector<PoleRow> after;
};

Tables makeTables(int count)
{
    Tables t;
    t.before = makeTable(count);
    t.after = makeTable(count);
    poletable::assignRowIds(t.after);
    return t;
}

std::vector<int> rowsOf(const Selection& sel)
{
    std::vector<int> rows;
    for (const Pole& p : sel.poles)
        rows.push_back(p.row);
    return rows;
}

// Sant när texten är giltig UTF-8 (bara längderna prövas).
bool validUtf8(const std::string& s)
{
    std::size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        std::size_t n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
        if (n == 0 || i + n > s.size())
            return false;
        for (std::size_t k = 1; k < n; ++k)
            if ((static_cast<unsigned char>(s[i + k]) & 0xC0) != 0x80)
                return false;
        i += n;
    }
    return true;
}

// Urvalet: ändrat område ±2, tomma rader och rader utan N och E, statusarna.
void testSelection()
{
    // Tolv rader där rad 6 ändrats ger raderna 4 till 8.
    Tables t = makeTables(12);
    t.after[5].height = "42.0";
    Selection sel = selectPoles(t.before, t.after);
    CHECK((rowsOf(sel) == std::vector<int>{4, 5, 6, 7, 8}));
    if (sel.poles.size() == 5) {
        CHECK(sel.poles[2].status == PoleStatus::Changed);
        CHECK(sel.poles[0].status == PoleStatus::Same && sel.poles[4].status == PoleStatus::Same);
        CHECK(sel.poles[2].rowId == t.after[5].id);
        CHECK(sel.poles[2].east == 674050.0);
        CHECK(sel.poles[2].north == 6512240.85 + 250.0);
        CHECK(sel.poles[2].breakGon.has_value());
    }

    // Inga ändringar ger tomt urval.
    Tables same = makeTables(12);
    CHECK(selectPoles(same.before, same.after).empty());
    CHECK(selectPoles({}, {}).empty());

    // En tom rad och en rad utan E hoppas över.
    Tables skip = makeTables(12);
    skip.after[5].height = "42.0";
    skip.after[4] = PoleRow{};
    skip.after[4].id = 55;
    skip.after[6].east.clear();
    sel = selectPoles(skip.before, skip.after);
    // Filtret märker också platsen där ST005 saknas (grannraderna), så området börjar vid rad 2.
    CHECK((rowsOf(sel) == std::vector<int>{2, 3, 4, 6, 8, 9}));

    // En rad utan id hoppas över.
    Tables noId = makeTables(12);
    noId.after[5].height = "42.0";
    noId.after[5].id = 0;
    sel = selectPoles(noId.before, noId.after);
    std::vector<int> noIdRows = rowsOf(sel);
    CHECK(!noIdRows.empty());
    CHECK(std::find(noIdRows.begin(), noIdRows.end(), 6) == noIdRows.end());

    // Koordinater utanför 1e8 och icke ändliga kommer inte med.
    Tables far = makeTables(6);
    far.after[2].height = "42.0";
    far.after[3].north = "123456789";
    sel = selectPoles(far.before, far.after);
    std::vector<int> farRows = rowsOf(sel);
    CHECK(!farRows.empty());
    CHECK(std::find(farRows.begin(), farRows.end(), 4) == farRows.end());
    CHECK(validCoordinate(6512240.85) && !validCoordinate(1.5e8) && !validCoordinate(std::numeric_limits<double>::infinity()));

    // Ny och tvetydig rad.
    Tables states;
    states.before = makeTable(3);
    states.before[1].pole = "ST001";
    states.after = makeTable(3);
    states.after[0].pole = "ST001";
    PoleRow fresh = makeRow(3);
    fresh.pole = "NYTT";
    states.after.push_back(fresh);
    poletable::assignRowIds(states.after);
    sel = selectPoles(states.before, states.after);
    CHECK(!sel.empty());
    for (const Pole& p : sel.poles) {
        if (p.data.pole == "NYTT")
            CHECK(p.status == PoleStatus::New);
        if (p.data.pole == "ST001")
            CHECK(p.status == PoleStatus::Ambiguous);
    }
    CHECK(std::string(statusText(PoleStatus::Same)) == "Som före");
    CHECK(std::string(statusText(PoleStatus::Changed)) == "Ändrad");
    CHECK(std::string(statusText(PoleStatus::New)) == "Ny");
    CHECK(std::string(statusText(PoleStatus::Ambiguous)) == "Tvetydig");
}

Naming testNaming()
{
    Naming n;
    n.prefix = "kalkyl-test0001";
    n.projectName = "Exempel";
    return n;
}

Selection changedSelection()
{
    Tables t = makeTables(12);
    t.after[5].height = "42.0";
    t.after[5].zFas2 = "70.125";
    t.after[5].lkl = "227/262";
    return selectPoles(t.before, t.after);
}

// Kropparna: fält, bredder, null, feature-id, koordinater, namn, stil, ledning, profil och kamera.
void testBodies()
{
    const Selection sel = changedSelection();
    const Json body = layerBody(sel, testNaming(), 7, false);
    CHECK(body["key"] == "kalkyl-test0001-stolpar");
    CHECK(body["name"] == "Kalkyl – Exempel – stolpar");
    CHECK(body["geometry"] == "point" && body["z"] == false && body["format"] == "shp");
    CHECK(body["crs"] == 3006 && body["revision"] == 7);
    CHECK(!body.contains("style"));

    // Fältnamn: högst 10 byte och enligt shapefilens regler, unika, och bredderna i planen.
    const std::regex nameRule(R"([A-Za-z][A-Za-z0-9_]*)");
    std::set<std::string> names;
    for (const Json& f : body["fields"]) {
        const std::string name = f["name"].get<std::string>();
        CHECK(name.size() <= 10 && std::regex_match(name, nameRule));
        CHECK(names.insert(name).second);
    }
    CHECK(body["fields"].size() == 12);
    CHECK(body["fields"][0]["name"] == "STOLPNR" && body["fields"][0]["width"] == 32);
    CHECK(body["fields"][1]["name"] == "RAD" && body["fields"][1]["type"] == "integer" && body["fields"][1]["width"] == 9);
    CHECK(body["fields"][2]["name"] == "STATUS" && body["fields"][2]["width"] == 16);
    CHECK(body["fields"][3]["name"] == "Z_MARK" && body["fields"][3]["decimals"] == 3);
    CHECK(body["fields"][5]["name"] == "SPANN" && body["fields"][5]["decimals"] == 2);
    CHECK(body["fields"][6]["name"] == "BRYTV" && body["fields"][6]["decimals"] == 2);
    CHECK(body["fields"][11]["name"] == "LKL" && body["fields"][11]["width"] == 32);

    // Featuren för rad 6: rad-<id>, [E, N] och attributen.
    CHECK(body["features"].size() == 5);
    const Json& f = body["features"][2];
    CHECK(f["id"] == "rad-" + std::to_string(sel.poles[2].rowId));
    CHECK(f["geometry"]["type"] == "Point");
    CHECK(f["geometry"]["coordinates"][0] == 674050.0);
    CHECK(f["geometry"]["coordinates"][1] == 6512240.85 + 250.0);
    const Json& a = f["attributes"];
    CHECK(a["STOLPNR"] == "ST006" && a["RAD"] == 6 && a["STATUS"] == "Ändrad");
    CHECK(a["Z_MARK"] == 42.0 && a["Z_FAS2"] == 70.125);
    CHECK(a["SPANN"].is_null());
    CHECK(a["AH"].is_null() && a["AV2"] == 9.5 && a["AV3"] == 9.5);
    CHECK(a["AV1"] == 9.5 && a["LKL"] == "227/262");
    CHECK(a["BRYTV"].is_number());
    // Den första stolpen i urvalet har ingen tom Z_FAS2.
    CHECK(body["features"][0]["attributes"]["Z_FAS2"].is_null());

    // Med stil.
    const Json styled = layerBody(sel, testNaming(), 7, true);
    CHECK(styled.contains("style") && styled["style"] == layerStyle());

    // Namnet kapas på en UTF-8-gräns till högst 128 byte.
    std::string longName;
    for (int i = 0; i < 100; ++i)
        longName += "Å";
    const std::string cut = layerName(longName);
    CHECK(cut.size() <= 128 && validUtf8(cut) && cut.rfind("Kalkyl – ", 0) == 0);
    CHECK(layerName("") == "Kalkyl – stolpar");
    CHECK(truncateUtf8("ÅÄÖ", 3) == "Å");
    CHECK(truncateUtf8("ÅÄÖ", 4) == "ÅÄ");
    CHECK(truncateUtf8("abc", 10) == "abc");

    // Text kapas till fältets bredd i byte.
    Selection longText = sel;
    longText.poles[0].data.pole = std::string(40, 'x');
    const Json lt = layerBody(longText, testNaming(), 0, false);
    CHECK(lt["features"][0]["attributes"]["STOLPNR"].get<std::string>().size() == 32);

    // Nycklarna följer manualens mönster.
    const std::regex keyRule(R"([a-z0-9][a-z0-9_-]{0,47})");
    CHECK(std::regex_match(poleKey("kalkyl-3f9a12c4"), keyRule));
    CHECK(std::regex_match(lineKey("kalkyl-3f9a12c4"), keyRule));
    CHECK(poleKey("kalkyl-3f9a12c4") == "kalkyl-3f9a12c4-stolpar");
    CHECK(lineKey("kalkyl-3f9a12c4") == "kalkyl-3f9a12c4-ledning");
}

// Stilen: kategorierna, färgerna, cirkeln, etiketten och att allt går igenom JSON utan förlust.
void testStyle()
{
    const Json s = layerStyle();
    CHECK(s["pmStyle"] == 1 && s["kind"] == "vector");
    CHECK(s["scale"]["min"].is_null() && s["scale"]["max"].is_null());
    const Json& attr = s["paint"]["attribute"];
    CHECK(attr["mode"] == "categorized");
    CHECK(attr["expression"].get<std::string>() == R"("STATUS")");
    CHECK(attr["categories"].size() == 4);
    std::map<std::string, std::string> colors;
    for (const Json& c : attr["categories"]) {
        CHECK(c["value"]["type"] == "string" && c["legend"] == c["value"]["value"]);
        colors[c["value"]["value"].get<std::string>()] = c["paint"]["point"]["fill"].get<std::string>();
        CHECK(c["paint"]["point"]["symbol"] == "builtin:circle");
        CHECK(c["paint"]["point"]["size"] == 2.0 && c["paint"]["point"]["unit"] == "mm");
        CHECK(c["paint"]["point"]["outline"]["color"] == "#000000");
    }
    CHECK(colors["Ändrad"] == "#D25A8C" && colors["Ny"] == "#46AA5A");
    CHECK(colors["Som före"] == "#808080" && colors["Tvetydig"] == "#E0A030");
    CHECK(attr["fallback"] == "base");
    const Json& label = s["paint"]["label"];
    CHECK(label["enabled"] == true && label["expression"].get<std::string>() == R"("STOLPNR")");
    CHECK(label["placement"] == "point" && label["collide"] == true);
    // Texten går att läsa tillbaka.
    CHECK(J(applink::dumpJson(s)) == s);
}

// Ledningen: punkterna, dubbletter, färre än två punkter, nycklarna och spänningsnivån.
void testRoute()
{
    const Selection sel = changedSelection();
    const auto body = routeBody(sel, testNaming(), 7, false, 7);
    CHECK(body.has_value());
    if (!body)
        return;
    CHECK((*body)["key"] == "kalkyl-test0001-ledning" && (*body)["kind"] == "overheadLine");
    CHECK((*body)["title"] == "Kalkyl – Exempel");
    CHECK((*body)["voltageId"] == 7 && (*body)["corridorWidth"] == 0.0);
    CHECK((*body)["crs"] == 3006 && (*body)["revision"] == 7 && (*body)["updateProfile"] == false);
    CHECK((*body)["points"].size() == 5);
    CHECK((*body)["points"][0][0] == sel.poles[0].east && (*body)["points"][0][1] == sel.poles[0].north);
    CHECK(routeBody(sel, testNaming(), 7, true, 7).value()["updateProfile"] == true);

    // Två punkter i följd på samma läge slås ihop.
    Selection dup = sel;
    dup.poles[1].east = dup.poles[0].east;
    dup.poles[1].north = dup.poles[0].north;
    CHECK(routeBody(dup, testNaming(), 0, false, 0).value()["points"].size() == 4);

    // Färre än två punkter ger ingen ledning.
    Selection one;
    one.poles.push_back(sel.poles[0]);
    CHECK(!routeBody(one, testNaming(), 0, false, 0).has_value());
    CHECK(!routeBody(Selection{}, testNaming(), 0, false, 0).has_value());
    Selection same = one;
    same.poles.push_back(sel.poles[0]);
    CHECK(!routeBody(same, testNaming(), 0, false, 0).has_value());

    // Profil, skuggning, kamera.
    const Json profile = profileBody("k-ledning");
    CHECK(profile["key"] == "k-ledning" && profile["sideLines"].size() == 6 && !profile.contains("stepInterval"));
    CHECK(profile["sideLines"][0] == 2.0 && profile["sideLines"][5] == 12.0);
    CHECK(pointCloudBody("k-ledning") == J(R"({"key":"k-ledning"})"));
    const Json cam = cameraBody({1.0, 2.0, 3.0, 4.0}, 3006);
    CHECK(cam["crs"] == 3006 && cam["fit"]["bbox"].size() == 4 && cam["flat"] == true && cam["northUp"] == true);
    CHECK(cam["raise"] == false && !cam.contains("allowForeground"));
    const Json show = showBody({"a"});
    CHECK(show["fit"]["layers"][0] == "a" && show["raise"] == false);

    // hello.
    const applink::HelloParams hp = helloParams("0.11.0");
    CHECK(hp.clientVersion == "0.11.0" && hp.crs == 3006 && hp.protocolMin == 1 && hp.protocolMax == 1);

    // Lådan ur ett svar.
    CHECK(parseBbox(J(R"({"bbox":[1,2,3,4.5]})"), "bbox").value()[3] == 4.5);
    CHECK(!parseBbox(J(R"({"bbox":null})"), "bbox"));
    CHECK(!parseBbox(J(R"({"bbox":[1,2,3]})"), "bbox"));
    CHECK(!parseBbox(J(R"({"bbox":[1,2,3,"a"]})"), "bbox"));

    // Spänningen.
    CHECK(voltageLevel("") == 420.0 && voltageLevel("245") == 245.0 && voltageLevel("72.5") == 72.5);
    CHECK(voltageLevel("abc") == 420.0 && voltageLevel("-3") == 420.0);
    const Json catalog = J(R"({"voltages":[{"id":2,"nominalKv":0.4},{"id":7,"nominalKv":420.0},{"id":5,"nominalKv":245.0}]})");
    CHECK(findVoltageId(catalog, 420.0) == 7 && findVoltageId(catalog, 245.0) == 5);
    CHECK(!findVoltageId(catalog, 300.0));
    CHECK(!findVoltageId(Json::object(), 420.0));
    // Um 420 och 245 hittas på constructionKv, också när nominalKv är 400 och 220; nominalKv är reserven.
    const Json grid = J(R"({"voltages":[{"id":3,"nominalKv":220.0,"constructionKv":245.0},
        {"id":4,"nominalKv":400.0,"constructionKv":420.0},{"id":9,"nominalKv":420.0}]})");
    CHECK(findVoltageId(grid, 420.0) == 4 && findVoltageId(grid, 245.0) == 3);
    CHECK(findVoltageId(grid, 400.0) == 4 && findVoltageId(grid, 72.5) == std::nullopt);
}

// Signaturen: stabil, oberoende av revision och stil, och känslig för innehållet.
void testSignature()
{
    const Selection sel = changedSelection();
    const std::string a = layerSignature(layerBody(sel, testNaming(), 1, false));
    CHECK(a.size() == 16);
    CHECK(a == layerSignature(layerBody(sel, testNaming(), 99, false)));
    CHECK(a == layerSignature(layerBody(sel, testNaming(), 5, true)));
    Selection moved = sel;
    moved.poles[1].east += 1.0;
    CHECK(a != layerSignature(layerBody(moved, testNaming(), 1, false)));
    Selection attr = sel;
    attr.poles[1].data.lkl = "Z";
    CHECK(a != layerSignature(layerBody(attr, testNaming(), 1, false)));

    const std::string r = routeSignature(routeBody(sel, testNaming(), 1, false, 7).value());
    CHECK(r == routeSignature(routeBody(sel, testNaming(), 9, true, 7).value()));
    CHECK(r != routeSignature(routeBody(sel, testNaming(), 1, false, 5).value()));
    CHECK(r != routeSignature(routeBody(moved, testNaming(), 1, false, 7).value()));
    Naming other = testNaming();
    other.projectName = "Annat";
    CHECK(r != routeSignature(routeBody(sel, other, 1, false, 7).value()));
    // Ändrat attribut flyttar inte ledningen.
    CHECK(r == routeSignature(routeBody(attr, testNaming(), 1, false, 7).value()));

    // FNV-1a 64 av en tom text och av "a" (kända värden).
    CHECK(fnv1a64Hex("") == "cbf29ce484222325");
    CHECK(fnv1a64Hex("a") == "af63dc4c8601ec8c");
}

// Planeraren fall för fall.
void testPlan()
{
    SyncState done;
    done.layerSignature = "L1";
    done.routeSignature = "R1";
    done.profile = "ready";
    done.pointCloud = "ready";
    done.zoomed = true;
    Desired want;
    want.layerSignature = "L1";
    want.routeSignature = "R1";
    Facts all;
    all.layerExists = all.routeExists = all.profilePresent = all.pointCloudPresent = true;

    // Första passet: lager med stil, ledning, profil och kamera.
    const SyncState fresh;
    const auto first = planSync(fresh, want, Facts{});
    CHECK((first == std::vector<Step>{{StepKind::Route, false, false},
                                       {StepKind::Profile, false, false},
                                       {StepKind::Layer, true, false},
                                       {StepKind::Camera, false, false}}));

    // Ett identiskt pass ger inget.
    CHECK(planSync(done, want, all).empty());

    // Ändrat attribut ger bara lagret, utan stil.
    Desired attrChanged = want;
    attrChanged.layerSignature = "L2";
    CHECK((planSync(done, attrChanged, all) == std::vector<Step>{{StepKind::Layer, false, false}}));

    // En flyttad stolpe ger lagret och ledningen med updateProfile, men ingen profil och ingen kamera.
    Desired moved = want;
    moved.layerSignature = "L2";
    moved.routeSignature = "R2";
    CHECK((planSync(done, moved, all) == std::vector<Step>{{StepKind::Route, false, true},
                                                           {StepKind::Layer, false, false}}));

    // Ett lager som saknas i listan ger lagret med stil (kameran bara om kartan inte zoomats).
    Facts noLayer = all;
    noLayer.layerExists = false;
    CHECK((planSync(done, want, noLayer) == std::vector<Step>{{StepKind::Layer, true, false}}));
    SyncState notZoomed = done;
    notZoomed.zoomed = false;
    CHECK((planSync(notZoomed, want, noLayer) == std::vector<Step>{{StepKind::Layer, true, false},
                                                                    {StepKind::Camera, false, false}}));

    // En ledning som saknas ger ledning och profil.
    Facts noRoute = all;
    noRoute.routeExists = noRoute.profilePresent = noRoute.pointCloudPresent = false;
    SyncState noRouteState = done;
    noRouteState.profile = noRouteState.pointCloud = "none";
    CHECK((planSync(noRouteState, want, noRoute) == std::vector<Step>{{StepKind::Route, false, false},
                                                                       {StepKind::Profile, false, false}}));

    // Utan ledning att skicka lämnas ledningen orörd.
    Desired noLine;
    noLine.layerSignature = "L1";
    CHECK(planSync(done, noLine, noRoute).empty());
    Desired noLineChanged = noLine;
    noLineChanged.layerSignature = "L2";
    CHECK((planSync(done, noLineChanged, noRoute) == std::vector<Step>{{StepKind::Layer, false, false}}));

    // Ledningen finns utan profil som aldrig begärts: profilen begärs. Redan begärd: väntar.
    Facts noProfile = all;
    noProfile.profilePresent = noProfile.pointCloudPresent = false;
    SyncState never = done;
    never.profile = "none";
    never.pointCloud = "none";
    CHECK((planSync(never, want, noProfile) == std::vector<Step>{{StepKind::Profile, false, false}}));
    SyncState asked = never;
    asked.profile = "requested";
    CHECK(planSync(asked, want, noProfile).empty());

    // Profilen finns men skuggningen saknas: skuggningen begärs, också efter ett fel förra gången.
    Facts noCloud = all;
    noCloud.pointCloudPresent = false;
    SyncState cloudNone = done;
    cloudNone.pointCloud = "none";
    CHECK((planSync(cloudNone, want, noCloud) == std::vector<Step>{{StepKind::PointCloud, false, false}}));
    cloudNone.pointCloud = "license_missing";
    CHECK((planSync(cloudNone, want, noCloud) == std::vector<Step>{{StepKind::PointCloud, false, false}}));
    cloudNone.pointCloud = "no_point_clouds";
    CHECK((planSync(cloudNone, want, noCloud) == std::vector<Step>{{StepKind::PointCloud, false, false}}));
    cloudNone.pointCloud = "requested";
    CHECK(planSync(cloudNone, want, noCloud).empty());
}

// Statusmodellen: texter och vad menyn tillåter.
void testView()
{
    ViewInput in;
    View v = makeView(in);
    CHECK(v.status == Status::Off && v.text == "Ingen kontakt med PoleMate" && !v.canLink && !v.canSync);
    in.offReason = "PoleMate körs som administratör";
    CHECK(makeView(in).text == "PoleMate körs som administratör");

    in = ViewInput{};
    in.connected = true;
    v = makeView(in);
    CHECK(v.status == Status::NotLinked && !v.canLink && v.text == "PoleMate är igång – inget projekt är öppet");
    in.project.open = true;
    in.project.editable = true;
    in.project.name = "  Exempel ";
    v = makeView(in);
    CHECK(v.status == Status::NotLinked && v.canLink && v.poleMateProject == "Exempel");
    CHECK(v.text == "PoleMate är igång med ”Exempel” – Kalkyl är inte kopplat");
    in.writable = false;
    CHECK(!makeView(in).canLink);
    in.writable = true;

    in.linked = true;
    in.linkedProject = "Annat";
    v = makeView(in);
    CHECK(v.status == Status::WrongProject && v.canLink && v.canUnlink && !v.canSync);
    CHECK(v.text == "PoleMate har ”Exempel” öppet – Kalkyl är kopplat till ”Annat”");
    in.project.open = false;
    CHECK(makeView(in).status == Status::WrongProject && makeView(in).text == "Inget projekt öppet i PoleMate");
    in.project.open = true;
    in.project.loading = true;
    CHECK(makeView(in).status == Status::WrongProject);
    in.project.loading = false;

    in.linkedProject = "Exempel";
    in.syncedAt = "14:32";
    v = makeView(in);
    CHECK(v.status == Status::Linked && v.phase == Phase::Idle && v.canSync && v.canUnlink);
    CHECK(v.text == "Kopplat till ”Exempel” – synkat 14:32");
    in.phase = Phase::Syncing;
    CHECK(makeView(in).text == "Synkar till ”Exempel” …" && makeView(in).phase == Phase::Syncing);
    in.phase = Phase::Problem;
    in.problem = "Fel från PoleMate";
    CHECK(makeView(in).text == "Fel från PoleMate" && makeView(in).phase == Phase::Problem);
    in.layerExists = true;
    CHECK(makeView(in).canShow);
    in.phase = Phase::Idle;
    in.project.viewOnly = true;
    v = makeView(in);
    CHECK(v.status == Status::Linked && v.phase == Phase::Problem && !v.canSync);
    CHECK(v.text == "PoleMate har ”Exempel” öppet i Bara titta – inget synkas");
    in.project.viewOnly = false;
    in.project.loading = true;
    CHECK(makeView(in).status == Status::Linked && makeView(in).phase == Phase::Pending);
    CHECK(sameProject(" a ", "a") && !sameProject("a", "A") && quotedName("x y") == "”x y”");
}

// En falsk PoleMate bakom Requester: svaren kommer först när pump() körs, och lager och ledningar
// finns kvar mellan frågorna, som i det riktiga programmet.
class FakePoleMate : public applink::Requester {
public:
    struct Obj {
        bool profile = false;
        bool cloud = false;
    };
    struct Call {
        std::string op;
        Json body;
        applink::Done done;
    };

    void request(std::string op, Json body, applink::Done done) override
    {
        requests.emplace_back(op, body);
        queue.push_back({std::move(op), std::move(body), std::move(done)});
    }
    bool ready() const override { return true; }

    // Svarar på allt som köats, också det som köas under tiden.
    void pump()
    {
        while (!queue.empty()) {
            Call c = std::move(queue.front());
            queue.pop_front();
            const Response r = respond(c.op, c.body);
            c.done(r);
        }
    }

    int count(const std::string& op) const
    {
        int n = 0;
        for (const auto& r : requests)
            n += r.first == op ? 1 : 0;
        return n;
    }
    std::vector<std::string> ops() const
    {
        std::vector<std::string> o;
        for (const auto& r : requests)
            o.push_back(r.first);
        return o;
    }
    const Json* last(const std::string& op) const
    {
        for (auto it = requests.rbegin(); it != requests.rend(); ++it)
            if (it->first == op)
                return &it->second;
        return nullptr;
    }
    void forget() { requests.clear(); }

    std::vector<std::pair<std::string, Json>> requests;
    std::deque<Call> queue;
    std::set<std::string> layers;
    std::map<std::string, std::size_t> layerCounts;
    std::map<std::string, Obj> objects;
    std::map<std::string, std::string> failOnce;
    std::map<std::string, std::string> failAlways;
    Json centerLine = Json::array();   // svaret på object.getProfile
    bool profileColumns = true;        // om svaret har columns

private:
    static Response error(const std::string& code)
    {
        Response r;
        r.ok = false;
        r.error.code = code;
        r.error.message = "Fel " + code;
        return r;
    }

    Response respond(const std::string& op, const Json& body)
    {
        if (auto it = failOnce.find(op); it != failOnce.end()) {
            const std::string code = it->second;
            failOnce.erase(it);
            return error(code);
        }
        if (auto it = failAlways.find(op); it != failAlways.end())
            return error(it->second);

        Response r;
        r.ok = true;
        if (op == "catalog.voltages") {
            r.body = J(R"({"voltages":[{"id":2,"name":"0,4 kV","nominalKv":0.4,"constructionKv":0.4},
                {"id":5,"name":"245 kV","nominalKv":245.0,"constructionKv":245.0},
                {"id":7,"name":"420 kV","nominalKv":420.0,"constructionKv":420.0}]})");
        } else if (op == "layer.list") {
            Json list = Json::array();
            for (const std::string& key : layers) {
                Json l = Json::object();
                l["key"] = key;
                list.push_back(l);
            }
            r.body = Json::object();
            r.body["layers"] = list;
        } else if (op == "object.list") {
            Json list = Json::array();
            for (const auto& [key, o] : objects) {
                Json e = Json::object();
                e["key"] = key;
                e["kind"] = "overheadLine";
                e["profile"] = J(o.profile ? R"({"present":true})" : R"({"present":false})");
                e["pointCloud"] = o.cloud;
                list.push_back(e);
            }
            r.body = Json::object();
            r.body["objects"] = list;
        } else if (op == "layer.sync") {
            const std::string key = body["key"].get<std::string>();
            const bool created = layers.insert(key).second;
            const std::size_t before = layerCounts[key];
            Json bbox = Json(nullptr);
            const std::size_t n = body["features"].size();
            if (n > 0) {
                double minX = 1e300, minY = 1e300, maxX = -1e300, maxY = -1e300;
                for (const Json& f : body["features"]) {
                    const double x = f["geometry"]["coordinates"][0].get<double>();
                    const double y = f["geometry"]["coordinates"][1].get<double>();
                    minX = std::min(minX, x);
                    maxX = std::max(maxX, x);
                    minY = std::min(minY, y);
                    maxY = std::max(maxY, y);
                }
                bbox = Json::array({minX, minY, maxX, maxY});
            }
            r.body = Json::object();
            r.body["key"] = key;
            r.body["created"] = created;
            r.body["revision"] = body["revision"];
            r.body["counts"] = J(R"({"added":0,"changed":0,"removed":0,"unchanged":0,"total":0})");
            // Allt är tillagt när lagret var tomt förut.
            r.body["counts"]["added"] = before == 0 ? n : 0;
            r.body["counts"]["total"] = n;
            layerCounts[key] = n;
            r.body["bbox"] = bbox;
        } else if (op == "object.sync") {
            const std::string key = body["key"].get<std::string>();
            const bool created = objects.find(key) == objects.end();
            objects[key];
            r.body = Json::object();
            r.body["key"] = key;
            r.body["created"] = created;
            r.body["profileStale"] = false;
        } else if (op == "object.profile") {
            r.body = Json::object();
            r.body["key"] = body["key"];
            r.body["created"] = true;
        } else if (op == "object.pointCloud") {
            r.body = Json::object();
            r.body["key"] = body["key"];
            r.body["queued"] = true;
        } else if (op == "object.getProfile") {
            r.body = Json::object();
            r.body["stepInterval"] = 1.0;
            if (profileColumns)
                r.body["columns"] = J(R"(["section","z","x","y","missing"])");
            r.body["centerLine"] = centerLine;
            r.body["sideLines"] = Json::array();
        } else {
            r.body = Json::object();
        }
        return r;
    }
};

const char* kLineKey = "kalkyl-test0001-ledning";
const char* kPoleKey = "kalkyl-test0001-stolpar";

// En provbänk för Controller: falsk PoleMate, klocka, bokföringen som sparas och loggen.
struct Bench {
    FakePoleMate fake;
    TimePoint t = std::chrono::steady_clock::time_point(std::chrono::seconds(1000));
    std::vector<projectdb::PoleMateLink> saved;
    std::vector<projectdb::LinkWrite> writes;
    std::vector<View> views;
    std::vector<std::string> logs;
    int unlinked = 0;
    int dueChanges = 0;
    Controller ctl;

    static Environment makeEnv(Bench* b)
    {
        Environment e;
        e.now = [b] { return b->t; };
        e.utcNow = [] { return std::string("2026-12-16T13:32:00.000Z"); };
        e.localClock = [](const std::string&) { return std::string("14:32"); };
        e.newPrefix = [] { return std::string("kalkyl-test0001"); };
        e.log = [b](const std::string& s) { b->logs.push_back(s); };
        return e;
    }

    Bench() : ctl(fake, makeEnv(this))
    {
        ctl.onStateChanged = [this](const projectdb::PoleMateLink& l, projectdb::LinkWrite how) {
            saved.push_back(l);
            writes.push_back(how);
        };
        ctl.onUnlinked = [this] { ++unlinked; };
        ctl.onView = [this](const View& v) { views.push_back(v); };
        ctl.onDueChanged = [this] { ++dueChanges; };
    }

    // Kör passen som är förfallna: tick, svar, och så vidare tills inget väntar.
    void settle()
    {
        for (int i = 0; i < 20; ++i) {
            ctl.tick();
            fake.pump();
            const auto due = ctl.nextDue();
            if (!due || *due > t)
                break;
        }
    }

    void advance(milliseconds d) { t += d; }

    static applink::HelloInfo hello(const std::string& project, bool open = true, bool editable = true,
                                    bool viewOnly = false, bool loading = false)
    {
        applink::HelloInfo info;
        info.protocol = 1;
        info.project.open = open;
        info.project.editable = editable;
        info.project.viewOnly = viewOnly;
        info.project.loading = loading;
        info.project.name = project;
        return info;
    }

    static applink::Event event(const std::string& name, const std::string& body)
    {
        applink::Event e;
        e.name = name;
        e.body = J(body);
        return e;
    }
};

Inputs inputsFor(const Tables& t, const std::string& voltage = "")
{
    Inputs in;
    in.before = t.before;
    in.after = t.after;
    in.projectName = "Exempel";
    in.voltageKv = voltage;
    return in;
}

Tables changedTables()
{
    Tables t = makeTables(12);
    t.after[5].height = "42.0";
    return t;
}

// Ett kopplat projekt som redan har bokföring, för tester som inte provar Koppla.
projectdb::PoleMateLink existingLink()
{
    projectdb::PoleMateLink l;
    l.projectName = "Exempel";
    l.keyPrefix = "kalkyl-test0001";
    l.linkedUtc = "2026-12-16T12:00:00.000Z";
    return l;
}

// Kopplar Kalkyl-projektet till PoleMate-projektet Exempel och kör första passet.
void linkAndSync(Bench& b, const Tables& t, const std::string& voltage = "")
{
    b.ctl.setLink(std::nullopt, true);
    b.ctl.setInputs(inputsFor(t, voltage));
    b.ctl.connected(Bench::hello("Exempel"));
    CHECK(b.ctl.link("Exempel"));
    b.settle();
}

// Status för annat projekt, inget projekt, ej kopplat och rätt projekt.
void testControllerStatus()
{
    Bench b;
    CHECK(b.ctl.view().status == Status::Off);
    b.ctl.setLink(std::nullopt, true);
    b.ctl.setInputs(inputsFor(changedTables()));
    b.ctl.connected(Bench::hello("Exempel"));
    CHECK(b.ctl.view().status == Status::NotLinked && b.ctl.view().canLink);
    CHECK(b.ctl.view().poleMateProject == "Exempel");
    CHECK(!b.ctl.nextDue().has_value());
    CHECK(b.fake.requests.empty());

    // Kopplat men annat projekt öppet.
    b.ctl.setLink(existingLink(), true);
    b.ctl.setInputs(inputsFor(changedTables()));
    b.ctl.event(Bench::event("project.changed", R"({"open":true,"editable":true,"viewOnly":false,"loading":false,"name":"Annat","epsg":3006})"));
    CHECK(b.ctl.view().status == Status::WrongProject && b.ctl.view().canLink);
    CHECK(b.ctl.view().linkedProject == "Exempel");
    b.settle();
    CHECK(b.fake.requests.empty());

    // Inget projekt öppet.
    b.ctl.event(Bench::event("project.changed", R"({"open":false,"editable":false,"viewOnly":false,"loading":false})"));
    CHECK(b.ctl.view().status == Status::WrongProject && !b.ctl.view().canLink);
    CHECK(b.ctl.view().text == "Inget projekt öppet i PoleMate");

    // Rätt projekt öppnas: verifiering och pass startar av sig själva.
    b.ctl.event(Bench::event("project.changed", R"({"open":true,"editable":true,"viewOnly":false,"loading":false,"name":"Exempel","epsg":3006})"));
    CHECK(b.ctl.view().status == Status::Linked && b.ctl.view().phase == Phase::Pending);
    b.settle();
    CHECK(b.ctl.view().status == Status::Linked && b.ctl.view().phase == Phase::Idle);
    CHECK(b.ctl.view().text == "Kopplat till ”Exempel” – synkat 14:32");
    CHECK(b.fake.count("layer.sync") == 1);

    // Förbindelsen faller och kommer tillbaka.
    b.ctl.disconnected("PoleMate avslutas");
    CHECK(b.ctl.view().status == Status::Off && b.ctl.view().text == "PoleMate avslutas");
    b.fake.forget();
    b.ctl.connected(Bench::hello("Exempel"));
    b.settle();
    CHECK(b.ctl.view().status == Status::Linked && b.fake.count("layer.list") == 1);
    CHECK(b.fake.count("layer.sync") == 0);
}

// Koppla och Koppla från, och första passet i exakt ordning.
void testControllerFirstPass()
{
    Bench b;
    b.ctl.setLink(std::nullopt, true);
    b.ctl.setInputs(inputsFor(changedTables()));
    b.ctl.connected(Bench::hello("Exempel"));

    // Fel projektnamn går inte att koppla till.
    CHECK(!b.ctl.link("Annat"));
    CHECK(b.writes.empty());
    CHECK(b.ctl.link("Exempel"));
    CHECK(b.writes.size() == 1 && b.writes[0] == projectdb::LinkWrite::Modified);
    CHECK(b.saved[0].keyPrefix == "kalkyl-test0001" && b.saved[0].projectName == "Exempel");
    CHECK(b.saved[0].crs == 3006 && !b.saved[0].zoomed);
    CHECK(b.ctl.view().status == Status::Linked);
    b.settle();

    const std::vector<std::string> expected = {"catalog.voltages", "layer.list",     "object.list", "object.sync",
                                               "object.profile",   "layer.sync",     "camera.set"};
    CHECK(b.fake.ops() == expected);
    const Json* layer = b.fake.last("layer.sync");
    CHECK(layer != nullptr && layer->contains("style") && (*layer)["revision"] == 1);
    CHECK(layer != nullptr && (*layer)["features"].size() == 5);
    const Json* route = b.fake.last("object.sync");
    CHECK(route != nullptr && (*route)["voltageId"] == 7 && (*route)["updateProfile"] == false);
    const Json* profile = b.fake.last("object.profile");
    CHECK(profile != nullptr && (*profile)["key"] == kLineKey && (*profile)["sideLines"].size() == 6);
    const Json* camera = b.fake.last("camera.set");
    CHECK(camera != nullptr && (*camera)["raise"] == false && (*camera)["fit"]["bbox"].size() == 4);
    CHECK(camera != nullptr && !camera->contains("allowForeground") && (*camera)["flat"] == true);

    // Bokföringen: bara Koppla är Modified, resten Quiet.
    CHECK(b.writes.size() > 1);
    for (std::size_t i = 1; i < b.writes.size(); ++i)
        CHECK(b.writes[i] == projectdb::LinkWrite::Quiet);
    const projectdb::PoleMateLink& s = b.saved.back();
    CHECK(s.zoomed && s.revision == 1 && s.syncedUtc == "2026-12-16T13:32:00.000Z");
    CHECK(s.objects.size() == 2);
    for (const auto& o : s.objects) {
        CHECK(!o.signature.empty() && !o.syncedUtc.empty());
        if (o.role == "line")
            CHECK(o.profile == "requested" && o.key == kLineKey);
        else
            CHECK(o.role == "poles" && o.key == kPoleKey);
    }
    CHECK(b.ctl.view().text == "Kopplat till ”Exempel” – synkat 14:32" && b.ctl.view().canShow);

    // Ett andra pass med oförändrade data skickar ingenting men verifierar.
    b.fake.forget();
    CHECK(b.ctl.syncNow());
    b.settle();
    CHECK((b.fake.ops() == std::vector<std::string>{"layer.list", "object.list"}));

    // Visa i PoleMate: bara kameran, inget lyft.
    b.fake.forget();
    b.ctl.show();
    b.fake.pump();
    const Json* show = b.fake.last("camera.set");
    CHECK(show != nullptr && (*show)["fit"]["layers"][0] == kPoleKey && (*show)["raise"] == false);

    // Koppla från: objekten lämnas kvar, och Controller gör inga fler frågor.
    b.fake.forget();
    b.ctl.unlink();
    CHECK(b.unlinked == 1 && !b.ctl.currentLink().has_value());
    CHECK(b.ctl.view().status == Status::NotLinked);
    CHECK(b.fake.layers.size() == 1 && b.fake.objects.size() == 1);
    b.ctl.polesChanged(inputsFor(changedTables()));
    b.advance(milliseconds(2000));
    b.settle();
    CHECK(b.fake.requests.empty());
}

// Debounce: ändringar vid t och t + 1 s ger förfallotid t + 2,5 s, och ett pass med bara ändrat attribut
// skickar lagret utan stil.
void testControllerDebounce()
{
    Bench b;
    linkAndSync(b, changedTables());
    CHECK(!b.ctl.nextDue().has_value());
    b.fake.forget();
    const TimePoint t0 = b.t;

    Tables t = changedTables();
    t.after[5].lkl = "Z";
    b.ctl.polesChanged(inputsFor(t));
    CHECK(b.ctl.nextDue() && *b.ctl.nextDue() == t0 + milliseconds(1500));
    CHECK(b.ctl.view().phase == Phase::Pending);
    b.advance(milliseconds(1000));
    t.after[5].lkl = "Y";
    b.ctl.polesChanged(inputsFor(t));
    CHECK(b.ctl.nextDue() && *b.ctl.nextDue() == t0 + milliseconds(2500));
    CHECK(b.dueChanges > 0);

    // Före förfallotiden händer inget.
    b.advance(milliseconds(1000));
    b.ctl.tick();
    b.fake.pump();
    CHECK(b.fake.requests.empty());
    b.advance(milliseconds(500));
    b.settle();
    CHECK(b.fake.count("layer.sync") == 1 && b.fake.count("object.sync") == 0);
    const Json* layer = b.fake.last("layer.sync");
    CHECK(layer != nullptr && !layer->contains("style") && (*layer)["revision"] == 2);
    CHECK(layer != nullptr && (*layer)["features"][2]["attributes"]["LKL"] == "Y");
    CHECK(b.fake.count("object.profile") == 0 && b.fake.count("camera.set") == 0);
    CHECK(b.ctl.view().phase == Phase::Idle);
}

// En flyttad stolpe ger lager och ledning med updateProfile true, men ingen profil och ingen kamera.
void testControllerMovedPole()
{
    Bench b;
    linkAndSync(b, changedTables());
    b.fake.objects[kLineKey].profile = true;
    b.fake.forget();
    Tables t = changedTables();
    t.after[5].east = "674055.00";
    b.ctl.polesChanged(inputsFor(t));
    b.advance(milliseconds(1500));
    b.settle();
    CHECK(b.fake.count("layer.sync") == 1 && b.fake.count("object.sync") == 1);
    const Json* route = b.fake.last("object.sync");
    CHECK(route != nullptr && (*route)["updateProfile"] == true && (*route)["revision"] == 2);
    CHECK(b.fake.count("object.profile") == 0 && b.fake.count("camera.set") == 0);
    // Profilen finns, så skuggningen begärs i samma pass.
    CHECK(b.fake.count("object.pointCloud") == 1);
    CHECK(b.saved.back().revision == 2);
}

// Senaste vinner: ändras indata under ett pass körs ett nytt pass med färska indata efteråt.
void testControllerLatestWins()
{
    Bench b;
    linkAndSync(b, changedTables());
    b.fake.forget();

    Tables second = changedTables();
    second.after[5].height = "43.0";
    b.ctl.polesChanged(inputsFor(second));
    b.advance(milliseconds(1500));
    b.ctl.tick();
    CHECK(b.ctl.view().phase == Phase::Syncing && !b.ctl.nextDue().has_value());

    // Under passet ändras indata igen.
    Tables third = changedTables();
    third.after[5].height = "44.0";
    b.ctl.polesChanged(inputsFor(third));
    b.fake.pump();
    CHECK(b.ctl.nextDue().has_value());
    b.settle();
    CHECK(b.fake.count("layer.sync") == 2);
    const Json* layer = b.fake.last("layer.sync");
    CHECK(layer != nullptr && (*layer)["features"][2]["attributes"]["Z_MARK"] == 44.0);
    CHECK(!b.ctl.nextDue().has_value() && b.ctl.view().phase == Phase::Idle);
}

// unknown_key ger ny verifiering och samma steg en gång till, aldrig en slinga.
void testControllerUnknownKey()
{
    Bench b;
    linkAndSync(b, changedTables());
    b.fake.forget();
    Tables t = changedTables();
    t.after[5].lkl = "Z";
    b.fake.failOnce["layer.sync"] = "unknown_key";
    b.ctl.polesChanged(inputsFor(t));
    b.advance(milliseconds(1500));
    b.settle();
    CHECK(b.fake.count("layer.list") == 2 && b.fake.count("layer.sync") == 2);
    CHECK(b.ctl.view().phase == Phase::Idle);

    // Fortsätter felet blir det ett problem efter en omgång.
    b.fake.forget();
    t.after[5].lkl = "Y";
    b.fake.failAlways["layer.sync"] = "unknown_key";
    b.ctl.polesChanged(inputsFor(t));
    b.advance(milliseconds(1500));
    b.settle();
    CHECK(b.fake.count("layer.list") == 2 && b.fake.count("layer.sync") == 2);
    CHECK(b.ctl.view().phase == Phase::Problem && b.ctl.view().status == Status::Linked);
    CHECK(!b.ctl.nextDue().has_value());
}

// Skuggningens fel ändrar inte vyn och försöks igen i nästa pass. Profilen klar ger skuggning.
void testControllerPointCloud()
{
    Bench b;
    linkAndSync(b, changedTables());
    CHECK(b.fake.count("object.pointCloud") == 0);

    // profileReady: bokföringen blir ready och ett pass begär skuggningen.
    b.fake.objects[kLineKey].profile = true;
    b.fake.forget();
    b.fake.failOnce["object.pointCloud"] = "license_missing";
    b.ctl.event(Bench::event("object.profileReady", std::string(R"({"key":")") + kLineKey + R"("})"));
    b.settle();
    CHECK(b.fake.count("object.pointCloud") == 1);
    const View after = b.ctl.view();
    CHECK(after.status == Status::Linked && after.phase == Phase::Idle);
    CHECK(after.text == "Kopplat till ”Exempel” – synkat 14:32");
    bool sawLicense = false;
    for (const auto& o : b.ctl.currentLink()->objects)
        sawLicense = sawLicense || (o.role == "line" && o.pointCloud == "license_missing" && o.profile == "ready");
    CHECK(sawLicense);

    // Nästa pass försöker igen, och no_point_clouds visas inte heller.
    b.fake.forget();
    b.fake.failOnce["object.pointCloud"] = "no_point_clouds";
    CHECK(b.ctl.syncNow());
    b.settle();
    CHECK(b.fake.count("object.pointCloud") == 1);
    CHECK(b.ctl.view().phase == Phase::Idle);

    // Slutligen går det, och pointCloudReady blir ready utan att vyn rörs.
    b.fake.forget();
    CHECK(b.ctl.syncNow());
    b.settle();
    CHECK(b.fake.count("object.pointCloud") == 1);
    b.ctl.event(Bench::event("object.pointCloudReady", std::string(R"({"key":")") + kLineKey + R"(","ok":true})"));
    for (const auto& o : b.ctl.currentLink()->objects)
        if (o.role == "line")
            CHECK(o.pointCloud == "ready");
    b.fake.objects[kLineKey].cloud = true;
    b.fake.forget();
    CHECK(b.ctl.syncNow());
    b.settle();
    CHECK(b.fake.count("object.pointCloud") == 0);
}

// Spänningsnivån ur Sammanslagningen, 420 kV som förval och 0 när nivån saknas i katalogen.
void testControllerVoltage()
{
    {
        Bench b;
        linkAndSync(b, changedTables(), "245");
        CHECK(b.fake.last("object.sync") != nullptr && (*b.fake.last("object.sync"))["voltageId"] == 5);
    }
    {
        Bench b;
        linkAndSync(b, changedTables(), "");
        CHECK((*b.fake.last("object.sync"))["voltageId"] == 7);
    }
    {
        Bench b;
        linkAndSync(b, changedTables(), "300");
        CHECK((*b.fake.last("object.sync"))["voltageId"] == 0);
        CHECK(!b.logs.empty());
    }
    {
        // En ändrad nivå ger ny ledning med updateProfile.
        Bench b;
        linkAndSync(b, changedTables(), "");
        b.fake.objects[kLineKey].profile = true;
        b.fake.forget();
        b.ctl.polesChanged(inputsFor(changedTables(), "245"));
        b.advance(milliseconds(1500));
        b.settle();
        const Json* route = b.fake.last("object.sync");
        CHECK(route != nullptr && (*route)["voltageId"] == 5 && (*route)["updateProfile"] == true);
        CHECK(b.fake.count("layer.sync") == 0);
    }
}

// view_only, upptaget och skrivskyddat Kalkyl-projekt.
void testControllerProblems()
{
    // Bara titta: inget synkas, och project.changed med editable startar synken.
    {
        Bench b;
        b.ctl.setLink(existingLink(), true);
        b.ctl.setInputs(inputsFor(changedTables()));
        b.ctl.connected(Bench::hello("Exempel", true, false, true));
        b.settle();
        CHECK(b.fake.requests.empty());
        CHECK(b.ctl.view().status == Status::Linked && b.ctl.view().phase == Phase::Problem);
        CHECK(b.ctl.view().text == "PoleMate har ”Exempel” öppet i Bara titta – inget synkas");
        b.ctl.event(Bench::event("project.changed", R"({"open":true,"editable":true,"viewOnly":false,"loading":false,"name":"Exempel","epsg":3006})"));
        b.settle();
        CHECK(b.fake.count("layer.sync") == 1 && b.ctl.view().phase == Phase::Idle);
    }
    // view_only som svar: Problem tills project.changed kommer.
    {
        Bench b;
        b.ctl.setLink(existingLink(), true);
        b.ctl.setInputs(inputsFor(changedTables()));
        b.fake.failOnce["layer.sync"] = "view_only";
        b.ctl.connected(Bench::hello("Exempel"));
        b.settle();
        CHECK(b.ctl.view().phase == Phase::Problem && b.fake.count("layer.sync") == 1);
    }
    // Upptaget i en minut ger Problem med texten, och Synka nu försöker igen.
    {
        Bench b;
        linkAndSync(b, changedTables());
        b.fake.failAlways["layer.sync"] = "gave_up";
        Tables t = changedTables();
        t.after[5].lkl = "Z";
        b.ctl.polesChanged(inputsFor(t));
        b.advance(milliseconds(1500));
        b.settle();
        CHECK(b.ctl.view().phase == Phase::Problem);
        CHECK(b.ctl.view().text == "PoleMate var upptaget – välj Synka nu");
        b.fake.failAlways.clear();
        CHECK(b.ctl.syncNow());
        b.settle();
        CHECK(b.ctl.view().phase == Phase::Idle);
    }
    // Andra fel visar PoleMates text, och inget nytt försök förrän nästa ändring.
    {
        Bench b;
        linkAndSync(b, changedTables());
        b.fake.failAlways["layer.sync"] = "invalid_argument";
        Tables t = changedTables();
        t.after[5].lkl = "Z";
        b.ctl.polesChanged(inputsFor(t));
        b.advance(milliseconds(1500));
        b.settle();
        CHECK(b.ctl.view().phase == Phase::Problem && b.ctl.view().text == "Fel invalid_argument");
        CHECK(!b.ctl.nextDue().has_value());
    }
    // Skrivskyddat Kalkyl-projekt: synkas med bokföringen i minnet, men inget sparas och Koppla är släckt.
    {
        Bench b;
        b.ctl.setLink(existingLink(), false);
        b.ctl.setInputs(inputsFor(changedTables()));
        b.ctl.connected(Bench::hello("Exempel"));
        b.settle();
        CHECK(b.fake.count("layer.sync") == 1 && b.writes.empty());
        const View v = b.ctl.view();
        CHECK(v.status == Status::Linked && !v.canUnlink && !v.canLink);
        b.ctl.unlink();
        CHECK(b.unlinked == 0 && b.ctl.currentLink().has_value());
        Bench c;
        c.ctl.setLink(std::nullopt, false);
        c.ctl.connected(Bench::hello("Exempel"));
        CHECK(!c.ctl.link("Exempel") && !c.ctl.view().canLink);
    }
}

// Lager och ledning som tagits bort i PoleMate skapas igen med stil respektive profil.
void testControllerRecreate()
{
    Bench b;
    linkAndSync(b, changedTables());
    b.fake.objects[kLineKey].profile = true;

    // Användaren tar bort lagret.
    b.fake.layers.clear();
    b.ctl.event(Bench::event("layer.removed", std::string(R"({"key":")") + kPoleKey + R"(","source":"user"})"));
    b.fake.forget();
    CHECK(b.ctl.view().canShow == false);
    CHECK(b.ctl.syncNow());
    b.settle();
    const Json* layer = b.fake.last("layer.sync");
    CHECK(layer != nullptr && layer->contains("style"));
    CHECK(b.fake.count("object.sync") == 0 && b.fake.count("camera.set") == 0);

    // Användaren tar bort ledningen.
    b.fake.objects.clear();
    b.ctl.event(Bench::event("object.removed", std::string(R"({"key":")") + kLineKey + R"(","source":"user"})"));
    b.fake.forget();
    CHECK(b.ctl.syncNow());
    b.settle();
    CHECK(b.fake.count("object.sync") == 1 && b.fake.count("object.profile") == 1);
    CHECK(b.fake.count("layer.sync") == 0);

    // Ändringar som användaren gör i stil och namn ignoreras.
    b.fake.forget();
    b.ctl.event(Bench::event("layer.changed", std::string(R"({"key":")") + kPoleKey + R"(","source":"user","what":["style"]})"));
    b.settle();
    CHECK(b.fake.requests.empty());
}

// Färre än två stolpar lämnar ledningen orörd, och ett tomt urval synkas som ett tomt lager utan kamera.
void testControllerSmallSelections()
{
    {
        // Bara en ny rad ändrad: ett urval med en stolpe.
        Bench b;
        Tables t;
        t.before = makeTable(1);
        t.after = makeTable(1);
        t.after[0].height = "50";
        poletable::assignRowIds(t.after);
        linkAndSync(b, t);
        CHECK(b.fake.count("layer.sync") == 1);
        CHECK(b.fake.count("object.sync") == 0 && b.fake.count("object.profile") == 0);
        CHECK(b.ctl.view().phase == Phase::Idle);
    }
    {
        // Inga ändringar: ett tomt lager, ingen ledning och ingen kamera.
        Bench b;
        linkAndSync(b, makeTables(5));
        CHECK(b.fake.count("layer.sync") == 1 && (*b.fake.last("layer.sync"))["features"].empty());
        CHECK(b.fake.count("object.sync") == 0 && b.fake.count("camera.set") == 0);
        CHECK(!b.ctl.currentLink()->zoomed);

        // När det sedan finns stolpar zoomas kartan första gången lagret får innehåll.
        b.fake.forget();
        Tables t = makeTables(5);
        t.after[2].height = "50";
        b.ctl.polesChanged(inputsFor(t));
        b.advance(milliseconds(1500));
        b.settle();
        CHECK(b.fake.count("camera.set") == 1 && b.ctl.currentLink()->zoomed);
    }
}

// Kameran flyttas bara första gången.
void testControllerZoomOnce()
{
    Bench b;
    linkAndSync(b, changedTables());
    CHECK(b.fake.count("camera.set") == 1);
    b.fake.forget();
    Tables t = changedTables();
    t.after[5].east = "674055.00";
    b.ctl.polesChanged(inputsFor(t));
    b.advance(milliseconds(1500));
    b.settle();
    CHECK(b.fake.count("layer.sync") == 1 && b.fake.count("camera.set") == 0);
}

// En rad i centerLine: sektion, höjd (null utan värde), x, y och missing.
Json profileRow(double section, std::optional<double> z, double x, double y)
{
    return Json::array({section, z ? Json(*z) : Json(nullptr), x, y, false});
}

// Koordinaterna för rad i (index) i efter, som tal.
double eastOf(const Tables& t, int i) { return std::stod(t.after[i].east); }
double northOf(const Tables& t, int i) { return std::stod(t.after[i].north); }

// En mittlinje med en rad per stolpe (höjd 40 + index + 0,1234) och en mellanliggande rad mellan stolparna.
Json groundLine(const Tables& t, const std::vector<int>& indices)
{
    Json rows = Json::array();
    double section = 0.0;
    for (int i : indices) {
        rows.push_back(profileRow(section, 40.0 + i + 0.1234, eastOf(t, i), northOf(t, i)));
        rows.push_back(profileRow(section + 25.0, 0.5, eastOf(t, i) + 5.0, northOf(t, i) + 25.0));
        section += 51.0;
    }
    return rows;
}

// Radernas id för index i..j i efter.
std::vector<std::int64_t> idsOf(const Tables& t, int from, int to)
{
    std::vector<std::int64_t> ids;
    for (int i = from; i <= to; ++i)
        ids.push_back(t.after[i].id);
    return ids;
}

// Texten och parningen: tre decimaler, halvt bort från noll, inget minus på noll, närmaste rad inom 0,01 m.
void testGroundPairing()
{
    CHECK(groundText(47.512) == "47.512" && groundText(47.5) == "47.500" && groundText(0.0) == "0.000");
    CHECK(groundText(0.0625) == "0.063" && groundText(-0.0625) == "-0.063");
    CHECK(groundText(-0.25) == "-0.250" && groundText(-0.0004) == "0.000" && groundText(-0.0006) == "-0.001");
    CHECK(groundText(1234.5674) == "1234.567" && groundText(12.0) == "12.000");

    const std::vector<GroundPole> poles = {{1, 674000.0, 6512240.0}, {2, 674050.0, 6512290.0}, {3, 674100.0, 6512340.0},
                                           {4, 674150.0, 6512390.0}, {5, 674200.0, 6512440.0}};
    Json rows = Json::array();
    rows.push_back(profileRow(0, 41.0, 674000.0, 6512240.0));            // stolpe 1: exakt
    rows.push_back(profileRow(10, 99.0, 674050.009, 6512290.0));         // stolpe 2: 0,009 m bort
    rows.push_back(profileRow(20, 98.0, 674100.02, 6512340.0));          // stolpe 3: 0,02 m bort, utanför
    rows.push_back(profileRow(30, std::nullopt, 674150.0, 6512390.0));   // stolpe 4: z null
    rows.push_back(profileRow(40, 7.0, 674150.003, 6512390.0));          // stolpe 4: en längre bort med höjd, men raden utan höjd är närmast
    Json body = Json::object();
    body["columns"] = J(R"(["section","z","x","y","missing"])");
    body["centerLine"] = rows;
    std::vector<GroundHeight> h = pairGroundHeights(body, poles);
    CHECK(h.size() == 2);
    if (h.size() == 2) {
        CHECK(h[0].rowId == 1 && h[0].zText == "41.000");
        CHECK(h[1].rowId == 2 && h[1].zText == "99.000");
    }

    // Närmaste rad vinner, och en rad med null z längre bort är ingen reserv.
    Json two = Json::array();
    two.push_back(profileRow(0, 1.0, 10.005, 20.0));
    two.push_back(profileRow(1, 2.0, 10.002, 20.0));
    Json body2 = Json::object();
    body2["centerLine"] = two;
    h = pairGroundHeights(body2, {{9, 10.0, 20.0}});
    CHECK(h.size() == 1 && h[0].zText == "2.000");

    // Kolumnerna läses ur svaret när de finns, annars gäller den dokumenterade ordningen.
    Json moved = Json::object();
    moved["columns"] = J(R"(["section","x","y","z","missing"])");
    moved["centerLine"] = J(R"([[0.0,5.0,6.0,7.25,false]])");
    h = pairGroundHeights(moved, {{1, 5.0, 6.0}});
    CHECK(h.size() == 1 && h[0].zText == "7.250");
    Json plain = Json::object();
    plain["centerLine"] = J(R"([[0.0,7.25,5.0,6.0,false]])");
    h = pairGroundHeights(plain, {{1, 5.0, 6.0}});
    CHECK(h.size() == 1 && h[0].zText == "7.250");

    // Trasiga rader och saknad mittlinje ger inga höjder och inga fel.
    Json bad = Json::object();
    bad["centerLine"] = J(R"([[0.0,1.0],"x",[0.0,1.0,"a",3.0,false]])");
    CHECK(pairGroundHeights(bad, {{1, 5.0, 6.0}}).empty());
    CHECK(pairGroundHeights(Json::object(), {{1, 5.0, 6.0}}).empty());
    CHECK(pairGroundHeights(body, {}).empty());
}

// View::canFetchGround: bara Linked, utan Problem, och med en färdig profil och stolpar.
void testViewGround()
{
    ViewInput in;
    in.connected = true;
    in.project.open = true;
    in.project.editable = true;
    in.project.name = "Exempel";
    in.linked = true;
    in.linkedProject = "Exempel";
    in.groundReady = true;
    CHECK(makeView(in).canFetchGround);
    in.phase = Phase::Syncing;
    CHECK(makeView(in).canFetchGround);
    in.phase = Phase::Problem;
    CHECK(!makeView(in).canFetchGround);
    in.phase = Phase::Idle;
    in.project.viewOnly = true;
    CHECK(!makeView(in).canFetchGround);
    in.project.viewOnly = false;
    in.groundReady = false;
    CHECK(!makeView(in).canFetchGround);
    in.groundReady = true;
    in.linkedProject = "Annat";
    CHECK(!makeView(in).canFetchGround);
    in.linked = false;
    CHECK(!makeView(in).canFetchGround);
    in.connected = false;
    CHECK(!makeView(in).canFetchGround);
}

// Hämtningen ur profilen: begäran, urvalet, parningen, felen och att passen och bokföringen inte rörs.
void testControllerGround()
{
    const Tables t = changedTables();   // urvalet är rad 4-8, index 3-7
    const std::vector<std::int64_t> ids = idsOf(t, 3, 7);
    const std::string profileReady = std::string(R"({"key":")") + kLineKey + R"("})";

    // Inte kopplat: inget att hämta och inget skickas.
    {
        Bench b;
        b.ctl.setLink(std::nullopt, true);
        b.ctl.setInputs(inputsFor(t));
        b.ctl.connected(Bench::hello("Exempel"));
        CHECK(b.ctl.groundRowIds().empty() && !b.ctl.view().canFetchGround && !b.ctl.fetchGround(ids));
        CHECK(b.fake.requests.empty());
    }

    Bench b;
    std::vector<GroundHeight> got;
    std::vector<bool> automatic;
    int calls = 0;
    b.ctl.onGroundHeights = [&](const std::vector<GroundHeight>& h, bool a) {
        got = h;
        automatic.push_back(a);
        ++calls;
    };
    linkAndSync(b, t);

    // Efter första passet vet Controller urvalet, men profilen är bara begärd.
    CHECK(b.ctl.groundRowIds() == ids);
    CHECK(!b.ctl.view().canFetchGround && !b.ctl.fetchGround(ids));
    CHECK(b.fake.count("object.getProfile") == 0);

    // Profilen är klar: inga rader med flaggan, så ingen automatisk hämtning, men skuggningen begärs som förut.
    b.fake.objects[kLineKey].profile = true;
    b.fake.forget();
    b.ctl.event(Bench::event("object.profileReady", profileReady));
    b.settle();
    CHECK(b.fake.count("object.getProfile") == 0 && b.fake.count("object.pointCloud") == 1 && calls == 0);
    CHECK(b.ctl.view().canFetchGround);

    // En hämtning: bara id på linjen, kroppen utan every, from, to och sideLines, och svaret utan flaggan automatic.
    b.fake.centerLine = groundLine(t, {3, 4, 5, 6, 7});
    b.fake.forget();
    const std::size_t views = b.views.size();
    const std::size_t saves = b.saved.size();
    CHECK(b.ctl.fetchGround({t.after[4].id, t.after[6].id, 9999, t.after[0].id}));
    CHECK(b.fake.ops() == std::vector<std::string>{"object.getProfile"});
    CHECK(*b.fake.last("object.getProfile") == J(R"({"key":"kalkyl-test0001-ledning","crs":3006})"));
    CHECK(calls == 0);
    b.fake.pump();
    CHECK(calls == 1 && automatic.back() == false && got.size() == 2);
    if (got.size() == 2) {
        CHECK(got[0].rowId == t.after[4].id && got[0].zText == "44.123");
        CHECK(got[1].rowId == t.after[6].id && got[1].zText == "46.123");
    }
    CHECK(b.views.size() == views && b.saved.size() == saves);
    CHECK(b.ctl.view().phase == Phase::Idle && !b.ctl.nextDue().has_value());

    // Id utanför linjen, tomt och ingen rad ger falskt, och inget skickas.
    b.fake.forget();
    CHECK(!b.ctl.fetchGround({9999}) && !b.ctl.fetchGround({t.after[0].id}) && !b.ctl.fetchGround({}));
    CHECK(b.fake.requests.empty());

    // Parningen: rad inom 0,01 m tas, null z, rad utanför och saknad rad hoppas över.
    Json partial = Json::array();
    partial.push_back(profileRow(0, 43.5, eastOf(t, 3), northOf(t, 3)));
    partial.push_back(profileRow(50, 44.5, eastOf(t, 4) + 0.009, northOf(t, 4)));
    partial.push_back(profileRow(100, std::nullopt, eastOf(t, 5), northOf(t, 5)));
    partial.push_back(profileRow(150, 46.5, eastOf(t, 6) + 0.02, northOf(t, 6)));
    b.fake.centerLine = partial;
    b.fake.forget();
    CHECK(b.ctl.fetchGround(ids));
    b.fake.pump();
    CHECK(calls == 2 && got.size() == 2);
    if (got.size() == 2) {
        CHECK(got[0].rowId == t.after[3].id && got[0].zText == "43.500");
        CHECK(got[1].rowId == t.after[4].id && got[1].zText == "44.500");
    }

    // invalid_state (profilen byggs): inget anrop, ingen ändring av vyn, bara en rad i loggen.
    b.fake.centerLine = groundLine(t, {3, 4, 5, 6, 7});
    b.fake.failOnce["object.getProfile"] = "invalid_state";
    const std::size_t logs = b.logs.size();
    const std::size_t viewsBefore = b.views.size();
    CHECK(b.ctl.fetchGround(ids));
    b.fake.pump();
    CHECK(calls == 2 && b.logs.size() == logs + 1 && b.views.size() == viewsBefore);
    CHECK(b.ctl.view().phase == Phase::Idle && b.ctl.view().canFetchGround);
    b.fake.failOnce["object.getProfile"] = "disconnected";
    CHECK(b.ctl.fetchGround(ids));
    b.fake.pump();
    CHECK(calls == 2 && b.logs.size() == logs + 2);
    CHECK(b.ctl.fetchGround(ids));
    b.fake.pump();
    CHECK(calls == 3 && got.size() == 5);

    // Ett pågående pass störs inte: hämtningen går i samma kö och passet blir klart som vanligt.
    b.fake.forget();
    Tables t2 = t;
    t2.after[5].lkl = "Z";
    b.ctl.polesChanged(inputsFor(t2));
    b.advance(milliseconds(1500));
    b.ctl.tick();
    CHECK(b.ctl.view().phase == Phase::Syncing);
    CHECK(b.ctl.fetchGround({t.after[5].id}));
    b.fake.pump();
    CHECK(b.fake.count("layer.sync") == 1 && b.fake.count("object.getProfile") == 1);
    CHECK(b.ctl.view().phase == Phase::Idle && !b.ctl.nextDue().has_value());
    CHECK(calls == 4 && got.size() == 1 && got[0].zText == "45.123");

    // Förbindelsen faller: urvalet glöms. När passet efter anslutningen inte behöver skicka något är det tillbaka.
    b.ctl.disconnected("PoleMate avslutas");
    CHECK(b.ctl.groundRowIds().empty() && !b.ctl.fetchGround(ids));
    b.fake.forget();
    b.ctl.connected(Bench::hello("Exempel"));
    CHECK(b.ctl.groundRowIds().empty());
    b.settle();
    CHECK(b.fake.count("layer.sync") == 0 && b.fake.count("object.sync") == 0);
    CHECK(b.ctl.groundRowIds() == ids && b.ctl.view().canFetchGround);

    // Ledningen tas bort i PoleMate: urvalet glöms, och när ledningen skapas på nytt är det tillbaka.
    b.fake.objects.clear();
    b.ctl.event(Bench::event("object.removed", std::string(R"({"key":")") + kLineKey + R"(","source":"user"})"));
    CHECK(b.ctl.groundRowIds().empty() && !b.ctl.view().canFetchGround);
    CHECK(b.ctl.syncNow());
    b.settle();
    CHECK(b.ctl.groundRowIds() == ids && !b.ctl.view().canFetchGround);

    // Ett annat projekt öppet i PoleMate: ingen hämtning.
    b.ctl.event(Bench::event("project.changed", R"({"open":true,"editable":true,"viewOnly":false,"loading":false,"name":"Annat","epsg":3006})"));
    CHECK(b.ctl.groundRowIds().empty() && !b.ctl.fetchGround(ids));
}

// Efter en omstart med samma bokföring skickas inget nytt, men urvalet är känt.
void testControllerGroundRestart()
{
    const Tables t = changedTables();
    Bench first;
    linkAndSync(first, t);
    first.fake.objects[kLineKey].profile = true;

    Bench second;
    second.fake.layers = first.fake.layers;
    second.fake.layerCounts = first.fake.layerCounts;
    second.fake.objects = first.fake.objects;
    second.ctl.setLink(first.ctl.currentLink(), true);
    second.ctl.setInputs(inputsFor(t));
    second.ctl.connected(Bench::hello("Exempel"));
    CHECK(second.ctl.groundRowIds().empty());
    second.settle();
    CHECK(second.fake.count("layer.sync") == 0 && second.fake.count("object.sync") == 0);
    CHECK(second.ctl.groundRowIds() == idsOf(t, 3, 7));

    // Profilen är klar enligt PoleMate, så hämtningen går att begära.
    second.ctl.event(Bench::event("object.profileReady", std::string(R"({"key":")") + kLineKey + R"("})"));
    second.settle();
    CHECK(second.ctl.view().canFetchGround);
}

// En flyttad stolpe: urvalet i PoleMate är det nya, så parningen sker mot det nya läget.
void testControllerGroundMoved()
{
    const Tables t = changedTables();
    Bench b;
    std::vector<GroundHeight> got;
    int calls = 0;
    b.ctl.onGroundHeights = [&](const std::vector<GroundHeight>& h, bool) {
        got = h;
        ++calls;
    };
    linkAndSync(b, t);
    b.fake.objects[kLineKey].profile = true;
    b.ctl.event(Bench::event("object.profileReady", std::string(R"({"key":")") + kLineKey + R"("})"));
    b.settle();

    Tables moved = t;
    moved.after[5].east = "674055.00";
    b.fake.forget();
    b.ctl.polesChanged(inputsFor(moved));
    b.advance(milliseconds(1500));
    b.settle();
    CHECK(b.fake.count("object.sync") == 1);
    CHECK(b.ctl.groundRowIds() == idsOf(t, 3, 7));

    // En rad på det nya läget ger höjden, en rad på det gamla ger ingen.
    b.fake.centerLine = Json::array();
    b.fake.centerLine.push_back(profileRow(0, 45.1234, 674055.0, northOf(t, 5)));
    CHECK(b.ctl.fetchGround({t.after[5].id}));
    b.fake.pump();
    CHECK(calls == 1 && got.size() == 1 && got[0].zText == "45.123");
    b.fake.centerLine = Json::array();
    b.fake.centerLine.push_back(profileRow(0, 45.1234, eastOf(t, 5), northOf(t, 5)));
    CHECK(b.ctl.fetchGround({t.after[5].id}));
    b.fake.pump();
    CHECK(calls == 2 && got.empty());
}

// Automatisk hämtning vid profileReady: bara rader med flaggan som ligger på linjen.
void testControllerGroundAutomatic()
{
    const std::string profileReady = std::string(R"({"key":")") + kLineKey + R"("})";
    Tables f = changedTables();
    f.after[5].zMarkPoleMate = true;
    f.after[6].zMarkPoleMate = true;
    f.after[9].zMarkPoleMate = true;   // utanför urvalet

    Bench a;
    std::vector<GroundHeight> got;
    std::vector<bool> automatic;
    a.ctl.onGroundHeights = [&](const std::vector<GroundHeight>& h, bool x) {
        got = h;
        automatic.push_back(x);
    };
    linkAndSync(a, f);
    CHECK(a.ctl.groundRowIds() == idsOf(f, 3, 7));
    a.fake.objects[kLineKey].profile = true;
    a.fake.centerLine = groundLine(f, {3, 4, 5, 6, 7});
    a.fake.forget();
    a.ctl.event(Bench::event("object.profileReady", profileReady));
    CHECK(a.fake.count("object.getProfile") == 1);
    CHECK(*a.fake.last("object.getProfile") == J(R"({"key":"kalkyl-test0001-ledning","crs":3006})"));
    a.settle();
    CHECK(automatic == std::vector<bool>{true} && got.size() == 2);
    if (got.size() == 2) {
        CHECK(got[0].rowId == f.after[5].id && got[0].zText == "45.123");
        CHECK(got[1].rowId == f.after[6].id && got[1].zText == "46.123");
    }
    // Det befintliga beteendet står kvar: ett pass begär skuggningen.
    CHECK(a.fake.count("object.pointCloud") == 1);

    // En annan nyckel ger ingenting.
    a.fake.forget();
    a.ctl.event(Bench::event("object.profileReady", R"({"key":"annan"})"));
    a.settle();
    CHECK(a.fake.count("object.getProfile") == 0 && automatic.size() == 1);

    // Ett fel vid den automatiska hämtningen ger inget anrop.
    a.fake.failOnce["object.getProfile"] = "invalid_state";
    a.ctl.event(Bench::event("object.profileReady", profileReady));
    a.settle();
    CHECK(automatic.size() == 1 && a.ctl.view().phase == Phase::Idle);

    // Inga rader med flaggan på linjen: ingen begäran.
    {
        Tables only = changedTables();
        only.after[9].zMarkPoleMate = true;
        Bench n;
        n.ctl.onGroundHeights = [&](const std::vector<GroundHeight>&, bool) { automatic.push_back(true); };
        linkAndSync(n, only);
        n.fake.objects[kLineKey].profile = true;
        n.fake.forget();
        n.ctl.event(Bench::event("object.profileReady", profileReady));
        n.settle();
        CHECK(n.fake.count("object.getProfile") == 0 && n.fake.count("object.pointCloud") == 1);
    }
    // Ingen flagga alls: ingen begäran.
    {
        Bench n;
        linkAndSync(n, changedTables());
        n.fake.objects[kLineKey].profile = true;
        n.fake.forget();
        n.ctl.event(Bench::event("object.profileReady", profileReady));
        n.settle();
        CHECK(n.fake.count("object.getProfile") == 0);
    }
}

} // namespace

int main()
{
    testSelection();
    testBodies();
    testStyle();
    testRoute();
    testSignature();
    testPlan();
    testView();
    testControllerStatus();
    testControllerFirstPass();
    testControllerDebounce();
    testControllerMovedPole();
    testControllerLatestWins();
    testControllerUnknownKey();
    testControllerPointCloud();
    testControllerVoltage();
    testControllerProblems();
    testControllerRecreate();
    testControllerSmallSelections();
    testControllerZoomOnce();
    testGroundPairing();
    testViewGround();
    testControllerGround();
    testControllerGroundRestart();
    testControllerGroundMoved();
    testControllerGroundAutomatic();
    if (g_failures != 0) {
        std::cerr << g_failures << " misslyckade kontroller" << std::endl;
        return 1;
    }
    std::cout << "polematesync: alla kontroller gick bra" << std::endl;
    return 0;
}
