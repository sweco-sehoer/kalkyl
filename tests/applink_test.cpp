#include <chrono>
#include <deque>
#include <iostream>
#include <string>
#include <vector>

#include "appLink/envelope.h"
#include "appLink/errors.h"
#include "appLink/hello.h"
#include "appLink/json.h"
#include "appLink/layer_sync.h"
#include "appLink/requester.h"
#include "appLink/requests.h"

using namespace kalkyl::applink;
using std::chrono::milliseconds;
using std::chrono::seconds;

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
    auto j = parseJson(text);
    return j ? *j : Json();
}

// Läser id och op ur en skickad fråga.
std::int64_t idOf(const std::string& text)
{
    return integer(J(text), "id").value_or(-1);
}

// JSON-hjälparna: tolkning utan undantag, typkontroll och utskrift.
void testJson()
{
    CHECK(!parseJson("{"));
    CHECK(!parseJson(""));
    CHECK(parseJson(R"({"a":1})"));

    Json j = J(R"({"s":"text","i":12,"f":1.5,"b":true,"n":null,"o":{"x":1},"a":[1,2],"big":18446744073709551615})");
    CHECK(str(j, "s") == "text");
    CHECK(!str(j, "i"));
    CHECK(!str(j, "saknas"));
    CHECK(integer(j, "i") == 12);
    CHECK(!integer(j, "f"));
    CHECK(!integer(j, "s"));
    CHECK(!integer(j, "big"));
    CHECK(num(j, "f") == 1.5);
    CHECK(num(j, "i") == 12.0);
    CHECK(!num(j, "b"));
    CHECK(boolean(j, "b") == true);
    CHECK(!boolean(j, "i"));
    CHECK(!boolean(j, "n"));
    CHECK(objectField(j, "o") != nullptr);
    CHECK(objectField(j, "a") == nullptr);
    CHECK(arrayField(j, "a") != nullptr);
    CHECK(arrayField(j, "o") == nullptr);

    // Ett värde som inte är ett objekt ger inga fält.
    Json list = J("[1,2]");
    CHECK(!str(list, "s"));
    CHECK(!integer(list, "i"));

    CHECK(dumpJson(J(R"({"b":2,"a":"åäö"})")) == R"({"a":"åäö","b":2})");
    std::string bad = "a";
    bad.push_back(static_cast<char>(0xFF));
    Json holder = Json::object();
    holder["t"] = bad;
    const std::string replaced = std::string("a") + static_cast<char>(0xEF) + static_cast<char>(0xBF) + static_cast<char>(0xBD);
    CHECK(dumpJson(holder) == std::string(R"({"t":")") + replaced + R"("})");
}

// Kuvertet: fråga, svar med ok och fel, händelse och allt som inte går att tolka.
void testEnvelope()
{
    Json sent = J(requestText(17, "layer.sync", J(R"({"key":"stolpar"})")));
    CHECK(str(sent, "type") == "request");
    CHECK(integer(sent, "id") == 17);
    CHECK(str(sent, "to") == "host");
    CHECK(str(sent, "op") == "layer.sync");
    CHECK(str(*objectField(sent, "body"), "key") == "stolpar");
    Json noBody = J(requestText(1, "ping", Json()));
    CHECK(objectField(noBody, "body") != nullptr);

    auto ok = parseIncoming(R"({"type":"response","id":17,"ok":true,"body":{"x":1}})");
    CHECK(std::holds_alternative<Response>(ok));
    if (auto* r = std::get_if<Response>(&ok)) {
        CHECK(r->id == 17);
        CHECK(r->ok);
        CHECK(integer(r->body, "x") == 1);
    }

    auto err = parseIncoming(R"({"type":"response","id":9,"ok":false,"error":{"code":"busy","message":"Upptaget","retryAfterMs":750,"path":"/body/a","details":{"limit":"maxLayers","max":50,"actual":51}}})");
    if (auto* r = std::get_if<Response>(&err)) {
        CHECK(!r->ok);
        CHECK(r->error.code == "busy");
        CHECK(r->error.message == "Upptaget");
        CHECK(r->error.retryAfterMs == 750);
        CHECK(r->error.path == "/body/a");
        CHECK(integer(r->error.details, "max") == 50);
    } else {
        CHECK(false);
    }

    auto nulls = parseIncoming(R"({"type":"response","id":3,"ok":false,"error":{"code":"unknown_key","message":"Nyckeln finns inte.","retryAfterMs":null,"path":null}})");
    if (auto* r = std::get_if<Response>(&nulls)) {
        CHECK(r->error.code == "unknown_key");
        CHECK(!r->error.retryAfterMs);
        CHECK(r->error.path.empty());
        CHECK(r->error.details.is_null());
    } else {
        CHECK(false);
    }

    auto noError = parseIncoming(R"({"type":"response","id":3,"ok":false})");
    if (auto* r = std::get_if<Response>(&noError)) CHECK(r->error.code == "invalid_response");
    else CHECK(false);

    auto okNoBody = parseIncoming(R"({"type":"response","id":4,"ok":true})");
    if (auto* r = std::get_if<Response>(&okNoBody)) CHECK(r->body.is_object() && r->body.empty());
    else CHECK(false);

    auto ev = parseIncoming(R"({"type":"event","from":"host","event":"object.removed","seq":5,"body":{"key":"ledning-12","source":"user"}})");
    if (auto* e = std::get_if<Event>(&ev)) {
        CHECK(e->name == "object.removed");
        CHECK(e->seq == 5);
        CHECK(str(e->body, "key") == "ledning-12");
    } else {
        CHECK(false);
    }
    auto evNoBody = parseIncoming(R"({"type":"event","event":"server.closing"})");
    CHECK(std::holds_alternative<Event>(evNoBody));

    const char* invalid[] = {
        "",
        "{",
        "[1]",
        R"({"type":"request","id":1})",
        R"({"type":"annat","id":1})",
        R"({"type":7})",
        R"({"id":1,"ok":true})",
        R"({"type":"response","id":null,"ok":false,"error":{"code":"bad_request"}})",
        R"({"type":"response","id":0,"ok":true})",
        R"({"type":"response","id":1.5,"ok":true})",
        R"({"type":"response","id":"1","ok":true})",
        R"({"type":"response","id":9007199254740992,"ok":true})",
        R"({"type":"response","id":1})",
        R"({"type":"response","id":1,"ok":"ja"})",
        R"({"type":"response","id":1,"ok":true,"body":[1]})",
        R"({"type":"event","event":5})",
        R"({"type":"event"})",
        R"({"type":"event","event":"a.b","body":"text"})",
    };
    for (const char* text : invalid) CHECK(std::holds_alternative<Invalid>(parseIncoming(text)));

    auto maxId = parseIncoming(R"({"type":"response","id":9007199254740991,"ok":true})");
    CHECK(std::holds_alternative<Response>(maxId));

    Response le = localError(4, "gave_up", "text");
    CHECK(!le.ok && le.id == 4 && le.error.code == "gave_up");
}

// Tabellen över frågor: id, ihopparning, busy, omsändning, uppgivande, taket och failAll.
struct Counter {
    int calls = 0;
    std::string lastCode;
    bool lastOk = false;
};

Done counting(Counter& c)
{
    return [&c](const Response& r) {
        ++c.calls;
        c.lastOk = r.ok;
        c.lastCode = r.error.code;
    };
}

// Anropar de färdiga frågorna i ett steg, som ägaren gör.
void finish(RequestTable::Step& step)
{
    for (auto& f : step.finished) f.done(f.response);
}

Response okResponse(std::int64_t id)
{
    Response r;
    r.id = id;
    r.ok = true;
    return r;
}

Response busyResponse(std::int64_t id, std::optional<std::int64_t> retryAfterMs)
{
    Response r;
    r.id = id;
    r.ok = false;
    r.error.code = "busy";
    r.error.retryAfterMs = retryAfterMs;
    return r;
}

void testRequestTable()
{
    using TP = RequestTable::TimePoint;
    const TP t0 = TP{} + seconds(1000);
    TP now = t0;
    RequestTable table([&now] { return now; });

    // Id från 1, unika bland obesvarade, och ett svar paras ihop på id.
    Counter a, b, c;
    auto s1 = table.add("op.a", Json::object(), counting(a));
    auto s2 = table.add("op.b", Json::object(), counting(b));
    auto s3 = table.add("op.c", Json::object(), counting(c));
    CHECK(s1.send.size() == 1 && s2.send.size() == 1 && s3.send.size() == 1);
    CHECK(idOf(s1.send[0]) == 1);
    CHECK(idOf(s2.send[0]) == 2);
    CHECK(idOf(s3.send[0]) == 3);
    CHECK(table.inFlight() == 3);

    auto r2 = table.onResponse(okResponse(2));
    CHECK(r2.finished.size() == 1);
    finish(r2);
    CHECK(a.calls == 0 && b.calls == 1 && c.calls == 0 && b.lastOk);
    // Svar på okänt id och ett andra svar på samma id ignoreras.
    CHECK(table.onResponse(okResponse(2)).finished.empty());
    CHECK(table.onResponse(okResponse(99)).finished.empty());
    CHECK(table.inFlight() == 2);

    // busy utan retryAfterMs ger 500 ms, och omsändningen får ett nytt id.
    auto busy = table.onResponse(busyResponse(1, std::nullopt));
    CHECK(busy.finished.empty() && busy.send.empty());
    CHECK(table.waiting() == 1);
    CHECK(table.nextDue() == now + milliseconds(500));
    CHECK(table.takeDue(now + milliseconds(499)).send.empty());
    auto resend = table.takeDue(now + milliseconds(500));
    CHECK(resend.send.size() == 1);
    const std::int64_t newId = idOf(resend.send[0]);
    CHECK(newId != 1 && newId != 3 && newId > 0);
    CHECK(str(J(resend.send[0]), "op") == "op.a");
    CHECK(!table.nextDue());
    CHECK(a.calls == 0);
    auto done1 = table.onResponse(okResponse(newId));
    finish(done1);
    CHECK(a.calls == 1 && a.lastOk);

    // Golvet 50 ms och ett angivet värde.
    Counter d;
    auto sd = table.add("op.d", Json::object(), counting(d));
    table.onResponse(busyResponse(idOf(sd.send[0]), 10));
    CHECK(table.nextDue() == now + milliseconds(50));
    CHECK(table.takeDue(now + milliseconds(50)).send.size() == 1);
    auto sd2 = table.add("op.e", Json::object(), counting(d));
    table.onResponse(busyResponse(idOf(sd2.send[0]), 1200));
    CHECK(table.nextDue() == now + milliseconds(1200));

    // wakeAll gör de väntande aktuella direkt.
    auto woken = table.wakeAll();
    CHECK(woken.send.size() == 1);
    CHECK(table.waiting() == 0);

    // Uppgivande 60 s efter första sändningen, också efter omsändningar.
    {
        RequestTable t([&now] { return now; });
        now = t0;
        Counter g;
        auto first = t.add("op.g", Json::object(), counting(g));
        std::int64_t id = idOf(first.send[0]);
        now = t0 + milliseconds(59900);
        t.onResponse(busyResponse(id, 500));
        CHECK(t.nextDue() == t0 + seconds(60));
        auto step = t.takeDue(t0 + seconds(60));
        CHECK(step.send.empty() && step.finished.size() == 1);
        finish(step);
        CHECK(g.calls == 1 && !g.lastOk && g.lastCode == "gave_up");
        CHECK(t.inFlight() == 0 && t.waiting() == 0);

        // Ett busy efter 60 s ger upp direkt.
        now = t0;
        Counter h;
        auto second = t.add("op.h", Json::object(), counting(h));
        id = idOf(second.send[0]);
        now = t0 + seconds(61);
        auto step2 = t.onResponse(busyResponse(id, 500));
        finish(step2);
        CHECK(h.calls == 1 && h.lastCode == "gave_up");

        // wakeAll efter 60 s ger också upp.
        now = t0;
        Counter k;
        auto third = t.add("op.k", Json::object(), counting(k));
        id = idOf(third.send[0]);
        now = t0 + seconds(30);
        t.onResponse(busyResponse(id, 500));
        now = t0 + seconds(61);
        auto step3 = t.wakeAll();
        finish(step3);
        CHECK(k.calls == 1 && k.lastCode == "gave_up");
    }

    // Taket 256: fler köas lokalt och skickas när det blir plats.
    {
        now = t0;
        RequestTable t([&now] { return now; });
        std::vector<Counter> counters(300);
        std::vector<std::int64_t> ids;
        std::size_t sent = 0;
        for (auto& cn : counters) {
            auto step = t.add("op.x", Json::object(), counting(cn));
            sent += step.send.size();
            for (auto& text : step.send) ids.push_back(idOf(text));
        }
        CHECK(sent == 256);
        CHECK(t.inFlight() == 256 && t.queued() == 44);
        auto step = t.onResponse(okResponse(ids[0]));
        CHECK(step.send.size() == 1);
        finish(step);
        CHECK(t.inFlight() == 256 && t.queued() == 43);

        // failAll avslutar alla: obesvarade, väntande och köade, exakt en gång var.
        t.onResponse(busyResponse(ids[1], 500));
        CHECK(t.waiting() == 1);
        auto failed = t.failAll("disconnected", "Förbindelsen föll");
        finish(failed);
        int total = 0;
        for (auto& cn : counters) total += cn.calls;
        CHECK(total == 300);
        CHECK(counters[0].calls == 1 && counters[0].lastOk);
        CHECK(counters[1].lastCode == "disconnected");
        CHECK(counters[299].lastCode == "disconnected");
        CHECK(t.inFlight() == 0 && t.queued() == 0 && t.waiting() == 0);
        CHECK(!t.nextDue());
    }

    // För stora frågor skickas inte.
    {
        RequestTable t([&now] { return now; });
        t.setMaxMessageBytes(100);
        Counter big;
        Json body = Json::object();
        body["t"] = std::string(500, 'x');
        auto step = t.add("op.stor", body, counting(big));
        CHECK(step.send.empty() && step.finished.size() == 1);
        finish(step);
        CHECK(big.calls == 1 && big.lastCode == "too_large");
        auto small = t.add("op.liten", Json::object(), counting(big));
        CHECK(small.send.size() == 1);
    }
}

// hello: kroppen, svaret med och utan limits, och ett annat protokoll.
void testHello()
{
    HelloParams p;
    p.clientVersion = "0.11.0";
    CHECK(helloBody(p) == J(R"({"client":"kalkyl","displayName":"Kalkyl","clientVersion":"0.11.0","protocol":{"min":1,"max":1},"crs":3006,"capabilities":[],"subscribe":["project.*","layer.*","object.*","server.*"]})"));

    auto full = parseHello(J(R"({"protocol":1,"server":{"product":"PoleMate","version":"3.14.1"},"capabilities":["layers","camera"],"limits":{"maxMessageBytes":2000000,"maxLayers":10,"stagingIdleMs":30000},"project":{"open":true,"editable":true,"viewOnly":false,"loading":false,"name":"Exempel","epsg":3006},"subscribed":["project.changed"]})"));
    CHECK(full);
    if (full) {
        CHECK(full->protocol == 1);
        CHECK(full->product == "PoleMate" && full->version == "3.14.1");
        CHECK(full->capabilities.size() == 2 && full->capabilities[1] == "camera");
        CHECK(full->limits.maxMessageBytes == 2000000);
        CHECK(full->limits.maxLayers == 10);
        CHECK(full->limits.stagingIdleMs == 30000);
        CHECK(full->limits.maxFeatures == 250000);
        CHECK(full->project.open && full->project.editable && !full->project.viewOnly && !full->project.loading);
        CHECK(full->project.name == "Exempel");
        CHECK(full->project.epsg == 3006);
    }

    auto bare = parseHello(J(R"({"protocol":1})"));
    CHECK(bare);
    if (bare) {
        CHECK(bare->limits.maxMessageBytes == 4194304);
        CHECK(bare->limits.maxLayers == 50);
        CHECK(bare->limits.maxObjects == 500);
        CHECK(bare->limits.maxFeatures == 250000);
        CHECK(bare->limits.maxVerticesPerFeature == 100000);
        CHECK(bare->limits.maxVerticesPerLayer == 5000000);
        CHECK(bare->limits.maxObjectPoints == 100000);
        CHECK(bare->limits.maxFields == 64);
        CHECK(bare->limits.maxStringBytes == 254);
        CHECK(bare->limits.maxIdBytes == 64);
        CHECK(bare->limits.stagingIdleMs == 60000);
        CHECK(!bare->project.open && bare->project.name.empty() && !bare->project.epsg);
    }

    // Ett tak av fel typ eller under 1 ger förvalet.
    auto odd = parseHello(J(R"({"protocol":1,"limits":{"maxLayers":"tio","maxObjects":0,"maxFields":-3}})"));
    CHECK(odd && odd->limits.maxLayers == 50 && odd->limits.maxObjects == 500 && odd->limits.maxFields == 64);

    auto other = parseHello(J(R"({"protocol":2})"));
    CHECK(other && other->protocol == 2);
    CHECK(!parseHello(J(R"({"server":{}})")));
    CHECK(!parseHello(J(R"({"protocol":"1"})")));
    CHECK(!parseHello(J("[1]")));

    ProjectInfo none = parseProject(J(R"({"open":false,"editable":false,"viewOnly":false,"loading":true})"));
    CHECK(!none.open && none.loading && none.name.empty() && !none.epsg);
    ProjectInfo view = parseProject(J(R"({"open":true,"editable":false,"viewOnly":true,"loading":false,"name":"Annat","epsg":3007})"));
    CHECK(view.open && view.viewOnly && !view.editable && view.name == "Annat" && view.epsg == 3007);
}

// classify: alla koder i manualens avsnitt 12, lokala koder och en okänd kod.
void testClassify()
{
    CHECK(classify("busy") == ErrorClass::Retry);
    CHECK(classify("no_project") == ErrorClass::WaitForProject);
    CHECK(classify("view_only") == ErrorClass::WaitForProject);
    CHECK(classify("unknown_key") == ErrorClass::Missing);
    CHECK(classify("unknown_sync") == ErrorClass::Missing);
    CHECK(classify("license_missing") == ErrorClass::Feature);
    CHECK(classify("no_point_clouds") == ErrorClass::Feature);
    const char* fatal[] = {"bad_request", "unsupported_protocol", "hello_required", "unknown_op", "unknown_recipient",
                           "recipient_unavailable", "invalid_argument", "limit_exceeded", "invalid_state",
                           "crs_unsupported", "transform_failed", "invalid_style", "write_failed", "internal",
                           "shutting_down", "disconnected", "gave_up", "too_large", "invalid_response",
                           "en_kod_som_inte_finns", ""};
    for (const char* code : fatal) CHECK(classify(code) == ErrorClass::Fatal);
}

// Storleken på en feature i delningen: kodad JSON plus ett komma.
std::size_t sizeOf(const Json& f)
{
    return dumpJson(f).size() + 1;
}

// En feature med en text av given längd.
Json feature(int n, std::size_t textLength)
{
    Json f = Json::object();
    f["id"] = "rad-" + std::to_string(n);
    f["t"] = std::string(textLength, 'x');
    return f;
}

// splitFeatures: gränsen exakt, minst en feature per del och ingen del över gränsen.
void testSplit()
{
    CHECK(splitFeatures({}, 100).empty());

    std::vector<Json> same;
    for (int i = 10; i < 20; ++i) same.push_back(feature(i, 40));
    const std::size_t s = sizeOf(same[0]);
    for (const Json& f : same) CHECK(sizeOf(f) == s);

    auto exact = splitFeatures(same, 3 * s);
    CHECK(exact.size() == 4);
    CHECK(exact[0] == PartRange(0, 3) && exact[1] == PartRange(3, 6) && exact[2] == PartRange(6, 9) && exact[3] == PartRange(9, 10));
    auto tight = splitFeatures(same, 3 * s - 1);
    CHECK(tight.size() == 5);
    for (const auto& part : tight) CHECK(part.second - part.first == 2);
    auto wide = splitFeatures(same, 1000 * s);
    CHECK(wide.size() == 1 && wide[0] == PartRange(0, 10));

    // En feature som ensam är större än gränsen får en egen del, och inget går förlorat.
    std::vector<Json> mixed = {feature(10, 10), feature(11, 500), feature(12, 10), feature(13, 10)};
    auto parts = splitFeatures(mixed, 100);
    CHECK(parts.size() == 3);
    std::size_t expectFirst = 0;
    for (const auto& part : parts) {
        CHECK(part.first == expectFirst);
        CHECK(part.second > part.first);
        std::size_t bytes = 0;
        for (std::size_t i = part.first; i < part.second; ++i) bytes += sizeOf(mixed[i]);
        CHECK(bytes <= 100 || part.second - part.first == 1);
        expectFirst = part.second;
    }
    CHECK(expectFirst == mixed.size());
    CHECK(parts[1] == PartRange(1, 2));

    // Gränsen räknas i byte UTF-8, inte i tecken.
    Json wideChars = Json::object();
    wideChars["t"] = std::string("ååååå");
    CHECK(sizeOf(wideChars) == std::string(R"({"t":"ååååå"})").size() + 1);
}

// En falsk Requester: sparar frågorna och svarar efter ett manus. Svaret ges direkt, vilket syncLayer ska tåla.
class FakeRequester : public Requester {
public:
    struct Call {
        std::string op;
        Json body;
    };
    std::vector<Call> calls;
    std::function<Response(const Call&)> script;

    void request(std::string op, Json body, Done done) override
    {
        calls.push_back({op, body});
        Response r = script ? script(calls.back()) : okResponse(1);
        done(r);
    }
    bool ready() const override { return true; }
};

Response errorResponse(const std::string& code)
{
    Response r;
    r.id = 1;
    r.ok = false;
    r.error.code = code;
    r.error.message = "fel";
    return r;
}

Json layerHeader()
{
    return J(R"({"key":"stolpar","name":"Stolpar","geometry":"point","z":false,"format":"shp","crs":3006,"fields":[{"name":"NR","type":"integer","width":9}],"revision":42})");
}

// En lagerfeature med en lång text, så att få features fyller en del.
std::vector<Json> bigFeatures(int count, std::size_t textLength)
{
    std::vector<Json> features;
    for (int i = 0; i < count; ++i) features.push_back(feature(i + 1, textLength));
    return features;
}

// syncLayer: en del ger layer.sync, flera delar ger begin, part och commit, och ett fel ger abort.
void testSyncLayer()
{
    // En del.
    {
        FakeRequester fake;
        fake.script = [](const FakeRequester::Call&) {
            Response r = okResponse(1);
            r.body = J(R"({"key":"stolpar","created":true,"counts":{"added":3}})");
            return r;
        };
        int done = 0;
        Response last;
        syncLayer(fake, layerHeader(), bigFeatures(3, 10), [&](const Response& r) { ++done; last = r; });
        CHECK(fake.calls.size() == 1 && fake.calls[0].op == "layer.sync");
        const Json& body = fake.calls[0].body;
        CHECK(str(body, "key") == "stolpar");
        CHECK(arrayField(body, "features") != nullptr && arrayField(body, "features")->size() == 3);
        CHECK(integer(body, "revision") == 42);
        CHECK(done == 1 && last.ok && boolean(last.body, "created") == true);
    }

    // Flera delar: tre features à 300 000 byte rymmer en del, så tio ger fyra delar.
    {
        FakeRequester fake;
        fake.script = [](const FakeRequester::Call& c) {
            Response r = okResponse(1);
            if (c.op == "layer.syncBegin") r.body = J(R"({"syncId":"a1b2"})");
            if (c.op == "layer.syncPart") r.body = J(R"({"received":1})");
            if (c.op == "layer.syncCommit") r.body = J(R"({"key":"stolpar","created":false,"counts":{"added":10}})");
            return r;
        };
        int done = 0;
        Response last;
        syncLayer(fake, layerHeader(), bigFeatures(10, 300000), [&](const Response& r) { ++done; last = r; });
        CHECK(fake.calls.size() == 6);
        if (fake.calls.size() == 6) {
            CHECK(fake.calls[0].op == "layer.syncBegin");
            CHECK(fake.calls[0].body.find("features") == fake.calls[0].body.end());
            CHECK(str(fake.calls[0].body, "key") == "stolpar");
            const std::size_t expected[] = {3, 3, 3, 1};
            for (int i = 0; i < 4; ++i) {
                const auto& call = fake.calls[static_cast<std::size_t>(i) + 1];
                CHECK(call.op == "layer.syncPart");
                CHECK(str(call.body, "syncId") == "a1b2");
                CHECK(arrayField(call.body, "features") != nullptr && arrayField(call.body, "features")->size() == expected[i]);
                CHECK(dumpJson(call.body).size() < (std::size_t{1} << 20));
            }
            CHECK(fake.calls[5].op == "layer.syncCommit");
            CHECK(str(fake.calls[5].body, "syncId") == "a1b2");
        }
        CHECK(done == 1 && last.ok && boolean(last.body, "created") == false);
    }

    // En del skickas först när svaret på den förra kommit.
    {
        struct Deferred : Requester {
            std::deque<std::pair<std::string, Done>> pending;
            void request(std::string op, Json, Done done) override { pending.emplace_back(op, std::move(done)); }
            bool ready() const override { return true; }
        } def;
        int done = 0;
        syncLayer(def, layerHeader(), bigFeatures(10, 300000), [&](const Response&) { ++done; });
        CHECK(def.pending.size() == 1 && def.pending[0].first == "layer.syncBegin");
        auto answer = [&](const char* body) {
            auto item = std::move(def.pending.front());
            def.pending.pop_front();
            Response r = okResponse(1);
            r.body = J(body);
            item.second(r);
        };
        answer(R"({"syncId":"zz"})");
        CHECK(def.pending.size() == 1 && def.pending[0].first == "layer.syncPart");
        answer(R"({"received":3})");
        CHECK(def.pending.size() == 1 && def.pending[0].first == "layer.syncPart");
        answer(R"({"received":6})");
        answer(R"({"received":9})");
        CHECK(def.pending.size() == 1 && def.pending[0].first == "layer.syncPart");
        answer(R"({"received":10})");
        CHECK(def.pending.size() == 1 && def.pending[0].first == "layer.syncCommit");
        CHECK(done == 0);
        answer(R"({"key":"stolpar"})");
        CHECK(def.pending.empty() && done == 1);
    }

    // Ett fel i en del ger abort, och done får felet en gång.
    {
        FakeRequester fake;
        int parts = 0;
        fake.script = [&parts](const FakeRequester::Call& c) {
            if (c.op == "layer.syncBegin") {
                Response r = okResponse(1);
                r.body = J(R"({"syncId":"q"})");
                return r;
            }
            if (c.op == "layer.syncPart" && ++parts == 2) return errorResponse("invalid_argument");
            return okResponse(1);
        };
        int done = 0;
        Response last;
        syncLayer(fake, layerHeader(), bigFeatures(10, 300000), [&](const Response& r) { ++done; last = r; });
        CHECK(fake.calls.size() == 4);
        CHECK(fake.calls.back().op == "layer.syncAbort");
        CHECK(str(fake.calls.back().body, "syncId") == "q");
        CHECK(done == 1 && !last.ok && last.error.code == "invalid_argument");
    }

    // Ett fel i begin ger inget abort. Ett fel i commit ger abort utom för unknown_sync och disconnected.
    {
        FakeRequester fake;
        fake.script = [](const FakeRequester::Call&) { return errorResponse("limit_exceeded"); };
        int done = 0;
        syncLayer(fake, layerHeader(), bigFeatures(10, 300000), [&](const Response&) { ++done; });
        CHECK(fake.calls.size() == 1 && done == 1);
    }
    for (const char* code : {"write_failed", "unknown_sync", "disconnected"}) {
        FakeRequester fake;
        fake.script = [code](const FakeRequester::Call& c) {
            Response r = okResponse(1);
            if (c.op == "layer.syncBegin") r.body = J(R"({"syncId":"q"})");
            if (c.op == "layer.syncCommit") return errorResponse(code);
            return r;
        };
        int done = 0;
        Response last;
        syncLayer(fake, layerHeader(), bigFeatures(10, 300000), [&](const Response& r) { ++done; last = r; });
        const bool aborted = fake.calls.back().op == "layer.syncAbort";
        CHECK(aborted == (std::string(code) == "write_failed"));
        CHECK(done == 1 && last.error.code == code);
    }

    // Ett svar på begin utan syncId är ett fel.
    {
        FakeRequester fake;
        fake.script = [](const FakeRequester::Call&) { return okResponse(1); };
        int done = 0;
        Response last;
        syncLayer(fake, layerHeader(), bigFeatures(10, 300000), [&](const Response& r) { ++done; last = r; });
        CHECK(fake.calls.size() == 1 && done == 1 && !last.ok);
    }
}

} // namespace

int main()
{
    testJson();
    testEnvelope();
    testRequestTable();
    testHello();
    testClassify();
    testSplit();
    testSyncLayer();
    if (g_failures == 0)
        std::cout << "applink: alla kontroller lyckades" << std::endl;
    else
        std::cerr << "applink: " << g_failures << " kontroller misslyckades" << std::endl;
    return g_failures == 0 ? 0 : 1;
}
