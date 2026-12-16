#include "poleMateSync/controller.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <set>

#include "appLink/errors.h"
#include "appLink/layer_sync.h"
#include "platform/system.h"
#include "poleMateSync/signature.h"
#include "tableText/table_text.h"

namespace kalkyl::polematesync {

using applink::Json;
using tabletext::trimmed;
using applink::Response;
using projectdb::LinkWrite;
using projectdb::PoleMateObject;

namespace {

// Rollerna i bokföringen (polemate_object): stolplagret och ledningen.
constexpr const char* kRolePoles = "poles";
constexpr const char* kRoleLine = "line";

// Ett slumpat nyckelprefix: "kalkyl-" och åtta hexsiffror.
std::string randomPrefix() {
    std::random_device device;
    const auto mix = static_cast<std::uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    const std::uint32_t value = static_cast<std::uint32_t>(device()) ^ mix;
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "kalkyl-%08x", static_cast<unsigned>(value));
    return buffer;
}

// Klockslaget "14:32" ur en UTC-tid, tomt när tiden inte går att tolka.
std::string clockOf(const std::string& utcIso) {
    const std::string local = platform::localTimeText(utcIso);
    return local.size() >= 16 ? local.substr(11, 5) : std::string();
}

// Texten i loggen för ett felsvar: kod, PoleMates text, pekaren och detaljerna.
std::string describe(const Response& r) {
    std::string text = r.error.code;
    if (!r.error.message.empty()) text += ": " + r.error.message;
    if (!r.error.path.empty()) text += " (" + r.error.path + ")";
    if (!r.error.details.is_null()) text += " " + applink::dumpJson(r.error.details);
    return text;
}

// Texten i fasen Problem när PoleMate var upptaget för länge (busy eller gave_up).
constexpr const char* kBusyText = "PoleMate var upptaget – välj Synka nu";

// Största avståndet (m) mellan en stolpe och raden i profilen som paras med den.
constexpr double kGroundTolerance = 0.01;

// En rad i centerLine: läget och höjden (tom när z är null).
struct ProfilePoint {
    double x = 0.0;
    double y = 0.0;
    std::optional<double> z;
};

// Läser centerLine ur ett object.getProfile-svar. Kolumnordningen tas ur columns när den finns, annars den
// dokumenterade (section, z, x, y, missing). Rader som inte går att tolka hoppas över.
std::vector<ProfilePoint> readCenterLine(const Json& profile) {
    std::size_t zi = 1, xi = 2, yi = 3;
    if (const Json* columns = applink::arrayField(profile, "columns")) {
        for (std::size_t i = 0; i < columns->size(); ++i) {
            const Json& c = (*columns)[i];
            if (!c.is_string()) continue;
            const std::string name = c.get<std::string>();
            if (name == "z") zi = i;
            if (name == "x") xi = i;
            if (name == "y") yi = i;
        }
    }
    std::vector<ProfilePoint> points;
    const Json* rows = applink::arrayField(profile, "centerLine");
    if (!rows) return points;
    const std::size_t need = std::max({zi, xi, yi}) + 1;
    for (const Json& row : *rows) {
        if (!row.is_array() || row.size() < need) continue;
        if (!row[xi].is_number() || !row[yi].is_number()) continue;
        ProfilePoint p;
        p.x = row[xi].get<double>();
        p.y = row[yi].get<double>();
        if (row[zi].is_number()) p.z = row[zi].get<double>();
        points.push_back(p);
    }
    return points;
}

// Stolparna i poles vars id finns i ids, i linjens ordning.
std::vector<GroundPole> polesWithIds(const std::vector<GroundPole>& poles, const std::set<std::int64_t>& ids) {
    std::vector<GroundPole> picked;
    for (const GroundPole& p : poles) {
        if (ids.count(p.rowId) != 0) picked.push_back(p);
    }
    return picked;
}

} // namespace

// Höjden med tre decimaler: heltalet i tusendelar avrundas halvt bort från noll (llround), och noll får
// inget minustecken.
std::string groundText(double z) {
    const long long thousandths = std::llround(z * 1000.0);
    const long long a = thousandths < 0 ? -thousandths : thousandths;
    char buffer[48];
    std::snprintf(buffer, sizeof buffer, "%s%lld.%03lld", thousandths < 0 ? "-" : "", a / 1000, a % 1000);
    return buffer;
}

// Varje stolpe paras med den rad i mittlinjen som ligger närmast (x = E, y = N). Ligger närmaste rad längre bort
// än toleransen, eller saknar höjd, hoppas stolpen över.
std::vector<GroundHeight> pairGroundHeights(const Json& profile, const std::vector<GroundPole>& poles) {
    std::vector<GroundHeight> heights;
    const std::vector<ProfilePoint> points = readCenterLine(profile);
    for (const GroundPole& pole : poles) {
        const ProfilePoint* best = nullptr;
        double bestDistance = 0.0;
        for (const ProfilePoint& p : points) {
            const double dx = p.x - pole.east;
            const double dy = p.y - pole.north;
            const double d2 = dx * dx + dy * dy;
            if (!best || d2 < bestDistance) {
                best = &p;
                bestDistance = d2;
            }
        }
        if (!best || bestDistance > kGroundTolerance * kGroundTolerance + 1e-12) continue;
        if (!best->z || !std::isfinite(*best->z)) continue;
        heights.push_back(GroundHeight{pole.rowId, groundText(*best->z)});
    }
    return heights;
}

// Ett pass: indata och urval som de var när passet började, fakta ur PoleMate, planen och var i den passet är.
struct Controller::Pass {
    Inputs inputs;
    Selection sel;
    Naming naming;
    std::int64_t voltageId = 0;
    bool retried = false;
    bool revisionTaken = false;
    bool sentAnything = false;
    Facts facts;
    Desired desired;
    std::vector<Step> steps;
    std::size_t next = 0;
    std::optional<Bbox> layerBbox;
    bool firstContent = false;
};

Controller::Controller(applink::Requester& requester, Environment env) : req_(requester), env_(std::move(env)) {
    if (!env_.now) env_.now = [] { return std::chrono::steady_clock::now(); };
    if (!env_.utcNow) env_.utcNow = [] { return platform::nowUtcIso(); };
    if (!env_.localClock) env_.localClock = clockOf;
    if (!env_.newPrefix) env_.newPrefix = randomPrefix;
}

Controller::~Controller() { *alive_ = false; }

// En rad i loggen, när fönstret har gett en logg.
void Controller::log(const std::string& text) const {
    if (env_.log) env_.log(text);
}

// Ger fönstret bokföringen att spara, utom i ett skrivskyddat projekt.
void Controller::save(LinkWrite how) {
    if (link_ && writable_ && onStateChanged) onStateChanged(*link_, how);
}

// Posten i bokföringen för rollen (stolplagret eller ledningen). Saknas den läggs den till sist.
PoleMateObject& Controller::object(const std::string& role) {
    const std::string key = role == kRolePoles ? poleKey(link_->keyPrefix) : lineKey(link_->keyPrefix);
    for (PoleMateObject& o : link_->objects) {
        if (o.key == key) return o;
    }
    PoleMateObject created;
    created.key = key;
    created.role = role;
    link_->objects.push_back(created);
    return link_->objects.back();
}

// Sant när PoleMate har det kopplade projektet öppet.
bool Controller::nameMatches() const {
    return link_ && project_.open && sameProject(project_.name, link_->projectName);
}

// Sant när ett pass får köras: kontakt, koppling, indata, rätt projekt och ett projekt som går att ändra.
bool Controller::canSync() const {
    return connected_ && link_ && inputs_ && nameMatches() && project_.editable && !project_.viewOnly &&
           !project_.loading;
}

std::optional<TimePoint> Controller::nextDue() const {
    if (running_) return std::nullopt;
    return due_;
}

View Controller::view() const {
    ViewInput in;
    in.connected = connected_;
    in.offReason = downReason_;
    in.project = project_;
    in.linked = link_.has_value();
    if (link_) in.linkedProject = link_->projectName;
    in.writable = writable_;
    in.syncedAt = syncedAt_;
    in.problem = problem_;
    if (running_) {
        in.phase = Phase::Syncing;
    } else if (due_) {
        in.phase = Phase::Pending;
    } else if (!problem_.empty()) {
        in.phase = Phase::Problem;
    }
    if (link_) {
        const std::string key = poleKey(link_->keyPrefix);
        for (const PoleMateObject& o : link_->objects) {
            if (o.key == key && !o.signature.empty()) in.layerExists = true;
        }
        const std::string line = lineKey(link_->keyPrefix);
        for (const PoleMateObject& o : link_->objects) {
            if (o.key == line && o.profile == "ready") in.groundReady = !groundRowIds().empty();
        }
    }
    return makeView(in);
}

// Urvalets stolpar som de paras med profilen: radens id och läget.
std::vector<GroundPole> Controller::polesOf(const Selection& sel) const {
    std::vector<GroundPole> poles;
    for (const Pole& p : sel.poles) poles.push_back(GroundPole{p.rowId, p.east, p.north});
    return poles;
}

std::vector<std::int64_t> Controller::groundRowIds() const {
    std::vector<std::int64_t> ids;
    if (!connected_ || !link_ || !nameMatches()) return ids;
    for (const GroundPole& p : groundPoles_) ids.push_back(p.rowId);
    return ids;
}

// Begäran om höjderna går vid sidan av passen med en egen fråga, och svaret paras med stolparna som begärdes.
// Ett fel loggas och ger inget anrop. Bokföringen och passen rörs inte.
void Controller::requestGround(const std::vector<GroundPole>& poles, bool automatic) {
    Json body = Json::object();
    body["key"] = lineKey(link_->keyPrefix);
    body["crs"] = link_->crs;
    std::weak_ptr<bool> alive = alive_;
    req_.request("object.getProfile", std::move(body), [this, alive, poles, automatic](const Response& r) {
        if (alive.expired()) return;
        if (!r.ok) {
            log("Höjderna gick inte att hämta: " + describe(r));
            return;
        }
        const std::vector<GroundHeight> heights = pairGroundHeights(r.body, poles);
        if (onGroundHeights) onGroundHeights(heights, automatic);
    });
}

// Hämta från PoleMate: bara när vyn tillåter det och för de id som ligger på linjen.
bool Controller::fetchGround(std::vector<std::int64_t> rowIds) {
    if (!view().canFetchGround) return false;
    const std::vector<GroundPole> poles =
        polesWithIds(groundPoles_, std::set<std::int64_t>(rowIds.begin(), rowIds.end()));
    if (poles.empty()) return false;
    requestGround(poles, false);
    return true;
}

// Efter object.profileReady: raderna i efter som har höjd från PoleMate och ligger på linjen hämtas om.
void Controller::fetchGroundAutomatically() {
    if (!inputs_ || groundRowIds().empty()) return;
    std::set<std::int64_t> marked;
    for (const poletable::PoleRow& row : inputs_->after) {
        if (row.zMarkPoleMate && row.id != 0) marked.insert(row.id);
    }
    const std::vector<GroundPole> poles = polesWithIds(groundPoles_, marked);
    if (!poles.empty()) requestGround(poles, true);
}

// Säger till fönstret när vyn eller nästa tidpunkt har ändrats sedan förra gången.
void Controller::notify() {
    const View v = view();
    if (!(v == lastView_)) {
        lastView_ = v;
        if (onView) onView(v);
    }
    const auto due = nextDue();
    if (due != lastDue_) {
        lastDue_ = due;
        if (onDueChanged) onDueChanged();
    }
}

// Glömmer passet, väntande start och problem.
void Controller::resetPass() {
    pass_.reset();
    running_ = false;
    dirty_ = false;
    due_.reset();
    problem_.clear();
}

// Ber om ett pass efter delay. Pågår ett pass körs ett nytt efteråt (dirty_).
void Controller::requestPass(std::chrono::milliseconds delay) {
    if (!canSync()) return;
    if (running_) {
        dirty_ = true;
        return;
    }
    due_ = env_.now() + delay;
}

// Bindning av ett svar till ett pass: svaret ignoreras när Controller är borta eller passet har ersatts.
applink::Done Controller::bind(const std::shared_ptr<Pass>& pass,
                               std::function<void(const std::shared_ptr<Pass>&, const Response&)> fn) {
    std::weak_ptr<bool> alive = alive_;
    std::weak_ptr<Pass> weak = pass;
    return [this, alive, weak, fn = std::move(fn)](const Response& response) {
        if (alive.expired()) return;
        const std::shared_ptr<Pass> current = weak.lock();
        if (!current || current != pass_) return;
        fn(current, response);
    };
}

void Controller::setLink(std::optional<projectdb::PoleMateLink> link, bool writable) {
    resetPass();
    inputs_.reset();
    groundPoles_.clear();
    link_ = std::move(link);
    writable_ = writable;
    syncedAt_.clear();
    if (link_ && !link_->syncedUtc.empty()) syncedAt_ = env_.localClock(link_->syncedUtc);
    notify();
}

void Controller::setInputs(Inputs inputs) {
    inputs_ = std::move(inputs);
    requestPass(std::chrono::milliseconds(0));
    notify();
}

void Controller::polesChanged(Inputs inputs) {
    inputs_ = std::move(inputs);
    requestPass(kDebounce);
    notify();
}

void Controller::connected(const applink::HelloInfo& info) {
    connected_ = true;
    downReason_.clear();
    project_ = info.project;
    catalog_.reset();
    if (link_) {
        // Begäranden som väntade när förbindelsen föll kommer aldrig att meddelas.
        for (PoleMateObject& o : link_->objects) {
            if (o.profile == "requested") o.profile = "none";
            if (o.pointCloud == "requested") o.pointCloud = "none";
        }
    }
    requestPass(std::chrono::milliseconds(0));
    notify();
}

void Controller::disconnected(const std::string& reason) {
    connected_ = false;
    downReason_ = reason;
    catalog_.reset();
    groundPoles_.clear();
    resetPass();
    notify();
}

void Controller::event(const applink::Event& e) {
    const std::string key = applink::str(e.body, "key").value_or("");
    if (e.name == "project.changed") {
        project_ = applink::parseProject(e.body);
        requestPass(std::chrono::milliseconds(0));
    } else if (e.name == "object.profileReady") {
        if (link_ && key == lineKey(link_->keyPrefix)) {
            object(kRoleLine).profile = "ready";
            save(LinkWrite::Quiet);
            requestPass(std::chrono::milliseconds(0));
            fetchGroundAutomatically();
        }
    } else if (e.name == "object.pointCloudReady") {
        if (link_ && key == lineKey(link_->keyPrefix)) {
            const bool ok = applink::boolean(e.body, "ok").value_or(false);
            object(kRoleLine).pointCloud = ok ? "ready" : "failed";
            if (!ok) log("Skuggningen misslyckades: " + applink::str(e.body, "message").value_or(""));
            save(LinkWrite::Quiet);
        }
    } else if (e.name == "layer.removed" || e.name == "object.removed") {
        // Det användaren tagit bort skapas igen vid nästa ändring eller Synka nu, inte direkt.
        if (link_ && applink::str(e.body, "source").value_or("") == "user") {
            const bool isLayer = e.name == "layer.removed";
            if (isLayer && key == poleKey(link_->keyPrefix)) {
                object(kRolePoles).signature.clear();
                save(LinkWrite::Quiet);
                log("Lagret togs bort i PoleMate");
            } else if (!isLayer && key == lineKey(link_->keyPrefix)) {
                PoleMateObject& line = object(kRoleLine);
                line.signature.clear();
                line.profile = "none";
                line.pointCloud = "none";
                groundPoles_.clear();
                save(LinkWrite::Quiet);
                log("Ledningen togs bort i PoleMate");
            }
        }
    }
    notify();
}

bool Controller::link(const std::string& poleMateName) {
    const std::string name = trimmed(poleMateName);
    if (!connected_ || !writable_ || !project_.open || project_.loading || name.empty()) return false;
    if (!sameProject(name, project_.name)) return false;

    resetPass();
    groundPoles_.clear();
    projectdb::PoleMateLink fresh;
    fresh.projectName = name;
    fresh.keyPrefix = env_.newPrefix();
    fresh.crs = kDefaultCrs;
    fresh.linkedUtc = env_.utcNow();
    link_ = std::move(fresh);
    object(kRolePoles);
    object(kRoleLine);
    syncedAt_.clear();
    save(LinkWrite::Modified);
    requestPass(std::chrono::milliseconds(0));
    notify();
    return true;
}

void Controller::unlink() {
    if (!link_ || !writable_) return;
    resetPass();
    groundPoles_.clear();
    link_.reset();
    syncedAt_.clear();
    if (onUnlinked) onUnlinked();
    notify();
}

bool Controller::syncNow() {
    if (!canSync()) return false;
    problem_.clear();
    // Skuggningen som inte gick tidigare försöks igen.
    PoleMateObject& line = object(kRoleLine);
    if (line.pointCloud == "failed" || line.pointCloud == "no_point_clouds" || line.pointCloud == "license_missing") {
        line.pointCloud = "none";
    }
    if (running_) {
        dirty_ = true;
    } else {
        due_ = env_.now();
    }
    notify();
    return true;
}

void Controller::show() {
    if (!connected_ || !link_) return;
    std::weak_ptr<bool> alive = alive_;
    req_.request("camera.set", showBody({poleKey(link_->keyPrefix)}), [this, alive](const Response& r) {
        if (alive.expired()) return;
        if (!r.ok) log("Visa i PoleMate misslyckades: " + describe(r));
    });
}

void Controller::tick() {
    if (!due_ || env_.now() < *due_ || running_) return;
    due_.reset();
    if (canSync()) startPass();
    notify();
}

// Startar ett pass med dagens indata: urvalet görs nu, och sedan kommer katalogen och verifieringen.
void Controller::startPass() {
    auto pass = std::make_shared<Pass>();
    pass->inputs = *inputs_;
    pass->sel = selectPoles(pass->inputs.before, pass->inputs.after);
    pass->naming = Naming{link_->keyPrefix, pass->inputs.projectName, link_->crs};
    pass_ = pass;
    running_ = true;
    dirty_ = false;
    problem_.clear();
    loadCatalog(pass);
}

// Spänningsnivåerna hämtas en gång per förbindelse. Ett fel hindrar inte passet: nivån blir då 0.
void Controller::loadCatalog(const std::shared_ptr<Pass>& pass) {
    if (catalog_) {
        loadFacts(pass);
        return;
    }
    req_.request("catalog.voltages", Json::object(), bind(pass, [this](const std::shared_ptr<Pass>& p, const Response& r) {
        if (r.ok) {
            catalog_ = r.body;
        } else if (r.error.code == "disconnected") {
            stop(p, "");
            return;
        } else {
            log("Spänningsnivåerna gick inte att hämta: " + describe(r));
        }
        loadFacts(p);
    }));
}

// Verifieringen: layer.list och object.list ger vad PoleMate visar för våra nycklar.
void Controller::loadFacts(const std::shared_ptr<Pass>& pass) {
    pass->facts = Facts{};
    req_.request("layer.list", Json::object(), bind(pass, [this](const std::shared_ptr<Pass>& p, const Response& r) {
        if (!r.ok) {
            hardFailure(p, r);
            return;
        }
        const std::string poles = poleKey(link_->keyPrefix);
        if (const Json* layers = applink::arrayField(r.body, "layers")) {
            for (const Json& layer : *layers) {
                if (applink::str(layer, "key").value_or("") == poles) p->facts.layerExists = true;
            }
        }
        req_.request("object.list", Json::object(), bind(p, [this](const std::shared_ptr<Pass>& q, const Response& o) {
            if (!o.ok) {
                hardFailure(q, o);
                return;
            }
            const std::string line = lineKey(link_->keyPrefix);
            if (const Json* objects = applink::arrayField(o.body, "objects")) {
                for (const Json& entry : *objects) {
                    if (applink::str(entry, "key").value_or("") != line) continue;
                    q->facts.routeExists = true;
                    if (const Json* profile = applink::objectField(entry, "profile")) {
                        q->facts.profilePresent = applink::boolean(*profile, "present").value_or(false);
                    }
                    q->facts.pointCloudPresent = applink::boolean(entry, "pointCloud").value_or(false);
                }
            }
            planPass(q);
        }));
    }));
}

// Planen: bokföringen läggs mot fakta, kropparna byggs, signaturerna jämförs och stegen väljs.
void Controller::planPass(const std::shared_ptr<Pass>& pass) {
    const Facts& facts = pass->facts;
    // Båda posterna skapas först, så att referenserna inte ogiltigförklaras av en insättning.
    object(kRolePoles);
    object(kRoleLine);
    PoleMateObject& poles = object(kRolePoles);
    PoleMateObject& line = object(kRoleLine);
    if (!facts.layerExists) poles.signature.clear();
    if (!facts.routeExists) {
        line.signature.clear();
        line.profile = "none";
        line.pointCloud = "none";
    } else {
        if (facts.profilePresent) line.profile = "ready";
        if (facts.pointCloudPresent) {
            line.pointCloud = "ready";
        } else if (line.pointCloud == "ready") {
            line.pointCloud = "none";
        }
    }

    // Spänningsnivån: Sammanslagningens, annars 420 kV. Saknas nivån i katalogen skickas 0.
    const double kv = voltageLevel(pass->inputs.voltageKv);
    std::optional<std::int64_t> voltageId;
    if (catalog_) voltageId = findVoltageId(*catalog_, kv);
    if (!voltageId) log("Spänningsnivån saknas i PoleMates katalog, ledningen skickas utan nivå");
    pass->voltageId = voltageId.value_or(0);

    pass->desired.layerSignature = layerSignature(layerBody(pass->sel, pass->naming, 0, false));
    pass->desired.routeSignature.reset();
    if (const auto route = routeBody(pass->sel, pass->naming, 0, false, pass->voltageId)) {
        pass->desired.routeSignature = routeSignature(*route);
    }

    SyncState state;
    state.layerSignature = poles.signature;
    state.routeSignature = line.signature;
    state.profile = line.profile;
    state.pointCloud = line.pointCloud;
    state.zoomed = link_->zoomed;
    pass->steps = planSync(state, pass->desired, facts);
    pass->next = 0;

    // Ledningen i PoleMate: saknas den är urvalet okänt, och stämmer signaturen utan ett Route-steg har
    // ledningen redan det här urvalet. Annars sätts urvalet när object.sync lyckas.
    if (!facts.routeExists) {
        groundPoles_.clear();
    } else if (pass->desired.routeSignature) {
        const bool sendsRoute = std::any_of(pass->steps.begin(), pass->steps.end(),
                                            [](const Step& s) { return s.kind == StepKind::Route; });
        if (!sendsRoute) groundPoles_ = polesOf(pass->sel);
    }

    // Revisionen ökas en gång per pass som skickar lager eller ledning.
    bool sends = false;
    for (const Step& s : pass->steps) sends = sends || s.kind == StepKind::Layer || s.kind == StepKind::Route;
    if (sends && !pass->revisionTaken) {
        ++link_->revision;
        pass->revisionTaken = true;
    }
    runNext(pass);
}

// Kör nästa steg i planen, eller avslutar passet när alla steg är gjorda.
void Controller::runNext(const std::shared_ptr<Pass>& pass) {
    if (pass_ != pass) return;
    if (pass->next >= pass->steps.size()) {
        finishOk(pass);
        return;
    }
    const Step step = pass->steps[pass->next];
    switch (step.kind) {
    case StepKind::Layer: runLayer(pass); break;
    case StepKind::Route: runRoute(pass, step); break;
    case StepKind::Profile: runProfile(pass); break;
    case StepKind::PointCloud: runPointCloud(pass); break;
    case StepKind::Camera: runCamera(pass); break;
    }
}

// Ett steg är klart: bokföringen sparas tyst och nästa steg körs.
void Controller::advance(const std::shared_ptr<Pass>& pass) {
    ++pass->next;
    save(LinkWrite::Quiet);
    runNext(pass);
}

// Stolplagret (i delar vid behov). Svaret ger lagrets bbox och om det fick innehåll för första gången.
void Controller::runLayer(const std::shared_ptr<Pass>& pass) {
    const Step step = pass->steps[pass->next];
    Json body = layerBody(pass->sel, pass->naming, link_->revision, step.withStyle);
    std::vector<Json> features;
    for (Json& f : body["features"]) features.push_back(std::move(f));
    body.erase("features");
    pass->sentAnything = true;
    applink::syncLayer(req_, std::move(body), std::move(features),
                       bind(pass, [this](const std::shared_ptr<Pass>& p, const Response& r) {
        if (!r.ok) {
            hardFailure(p, r);
            return;
        }
        PoleMateObject& poles = object(kRolePoles);
        poles.signature = p->desired.layerSignature;
        poles.syncedUtc = env_.utcNow();
        p->layerBbox = parseBbox(r.body, "bbox");
        const bool created = applink::boolean(r.body, "created").value_or(false);
        std::int64_t added = 0;
        std::int64_t total = 0;
        if (const Json* counts = applink::objectField(r.body, "counts")) {
            added = applink::integer(*counts, "added").value_or(0);
            total = applink::integer(*counts, "total").value_or(0);
        }
        // Första gången lagret får innehåll är allt tillagt, också när lagret fanns tomt.
        p->firstContent = created || (total > 0 && added == total);
        advance(p);
    }));
}

// Ledningen med en brytpunkt per stolpe. Lyckas den är urvalet det som PoleMates ledning har.
void Controller::runRoute(const std::shared_ptr<Pass>& pass, const Step& step) {
    const auto body = routeBody(pass->sel, pass->naming, link_->revision, step.updateProfile, pass->voltageId);
    if (!body) {
        advance(pass);
        return;
    }
    pass->sentAnything = true;
    req_.request("object.sync", *body, bind(pass, [this](const std::shared_ptr<Pass>& p, const Response& r) {
        if (!r.ok) {
            hardFailure(p, r);
            return;
        }
        PoleMateObject& line = object(kRoleLine);
        line.signature = *p->desired.routeSignature;
        line.syncedUtc = env_.utcNow();
        groundPoles_ = polesOf(p->sel);
        if (applink::boolean(r.body, "profileStale").value_or(false)) log("Ledningens profil är inte aktuell");
        advance(p);
    }));
}

// Begär ledningens profil. Den byggs i bakgrunden, och object.profileReady säger när den är klar.
void Controller::runProfile(const std::shared_ptr<Pass>& pass) {
    req_.request("object.profile", profileBody(lineKey(link_->keyPrefix)),
                 bind(pass, [this](const std::shared_ptr<Pass>& p, const Response& r) {
        if (!r.ok) {
            hardFailure(p, r);
            return;
        }
        object(kRoleLine).profile = "requested";
        advance(p);
    }));
}

// Skuggningen: fel loggas bara, och visas aldrig. Lagrets och ledningens fel går som vanligt.
void Controller::runPointCloud(const std::shared_ptr<Pass>& pass) {
    req_.request("object.pointCloud", pointCloudBody(lineKey(link_->keyPrefix)),
                 bind(pass, [this](const std::shared_ptr<Pass>& p, const Response& r) {
        if (r.ok) {
            object(kRoleLine).pointCloud = "requested";
            advance(p);
            return;
        }
        const std::string& code = r.error.code;
        if (code == "disconnected") {
            stop(p, "");
            return;
        }
        if (applink::classify(code) == applink::ErrorClass::Missing) {
            hardFailure(p, r);
            return;
        }
        log("Skuggningen gick inte att begära: " + describe(r));
        if (code == "license_missing" || code == "no_point_clouds") object(kRoleLine).pointCloud = code;
        advance(p);
    }));
}

// Kameran flyttas bara första gången lagret får innehåll, och PoleMates fönster lyfts aldrig.
void Controller::runCamera(const std::shared_ptr<Pass>& pass) {
    if (!pass->layerBbox || !pass->firstContent) {
        advance(pass);
        return;
    }
    req_.request("camera.set", cameraBody(*pass->layerBbox, link_->crs),
                 bind(pass, [this](const std::shared_ptr<Pass>& p, const Response& r) {
        if (r.ok) {
            link_->zoomed = true;
        } else if (r.error.code == "disconnected") {
            stop(p, "");
            return;
        } else {
            log("Kameran gick inte att flytta: " + describe(r));
        }
        advance(p);
    }));
}

// Fel i ett steg som passet behöver. Saknade objekt ger en ny verifiering en gång, väntan på projektet
// avbryter utan fel, och resten blir ett problem med PoleMates text.
void Controller::hardFailure(const std::shared_ptr<Pass>& pass, const Response& r) {
    const std::string& code = r.error.code;
    log("PoleMate svarade med fel: " + describe(r));
    if (code == "disconnected") {
        stop(pass, "");
        return;
    }
    switch (applink::classify(code)) {
    case applink::ErrorClass::Missing:
        if (!pass->retried) {
            pass->retried = true;
            loadFacts(pass);
            return;
        }
        stop(pass, "PoleMate hittar inte det som Kalkyl har lagt ut – välj Synka nu");
        return;
    case applink::ErrorClass::WaitForProject:
        if (code == "view_only") {
            project_.viewOnly = true;
            project_.editable = false;
        } else {
            project_.open = false;
        }
        stop(pass, "");
        return;
    case applink::ErrorClass::Retry:
        stop(pass, kBusyText);
        return;
    case applink::ErrorClass::Feature:
    case applink::ErrorClass::Fatal:
        break;
    }
    if (code == "gave_up") {
        stop(pass, kBusyText);
        return;
    }
    stop(pass, r.error.message.empty() ? "PoleMate svarade med felet " + code : r.error.message);
}

// Passet avbryts. En tom text är ingen felrad. Ändrades indata under passet startar ett nytt.
void Controller::stop(const std::shared_ptr<Pass>& pass, const std::string& problem) {
    if (pass_ != pass) return;
    running_ = false;
    pass_.reset();
    problem_ = problem;
    if (dirty_) {
        dirty_ = false;
        if (!due_) due_ = env_.now();
    }
    notify();
}

// Passet lyckades: klockslaget sätts, bokföringen sparas tyst och ett nytt pass körs om indata ändrats under tiden.
void Controller::finishOk(const std::shared_ptr<Pass>& pass) {
    if (pass_ != pass) return;
    const std::string now = env_.utcNow();
    if (pass->sentAnything) link_->syncedUtc = now;
    syncedAt_ = env_.localClock(now);
    running_ = false;
    pass_.reset();
    problem_.clear();
    save(LinkWrite::Quiet);
    if (dirty_) {
        dirty_ = false;
        if (!due_) due_ = env_.now();
    }
    notify();
}

} // namespace kalkyl::polematesync
