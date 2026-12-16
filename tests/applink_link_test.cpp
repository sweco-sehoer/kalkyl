#include <chrono>
#include <deque>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <glaze_ipc/channel.h>
#include <glaze_threads/context.h>

#include "appLink/json.h"
#include "appLink/link.h"

using namespace kalkyl::applink;
using std::chrono::milliseconds;
using std::chrono::seconds;

namespace {

int g_failures = 0;
bool g_skip = false;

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

// En egen testkontext: kanalens händelser köas här och körs av testslingan i testets tråd.
class QueueContext : public glaze::threads::Context {
public:
    void post(std::function<void()> fn) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push_back(std::move(fn));
    }

    // Kör allt som ligger i kön, också det som körningen själv köar. Ger antalet körda.
    std::size_t run()
    {
        std::size_t count = 0;
        for (;;) {
            std::function<void()> fn;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (queue_.empty())
                    return count;
                fn = std::move(queue_.front());
                queue_.pop_front();
            }
            fn();
            ++count;
        }
    }

private:
    std::mutex mutex_;
    std::deque<std::function<void()>> queue_;
};

const char* kHelloReply =
    R"({"protocol":1,"server":{"product":"PoleMate","version":"3.14.1"},"capabilities":["layers"],"limits":{"maxMessageBytes":4194304},"project":{"open":true,"editable":true,"viewOnly":false,"loading":false,"name":"Exempel","epsg":3006},"subscribed":[]})";

// En falsk AppLink-server och en Link mot den, med injicerad klocka och en deadline på 5 s per väntan.
struct Rig {
    using TP = Link::TimePoint;

    QueueContext ctx;
    std::unique_ptr<glaze::ipc::Server> server;
    std::unique_ptr<Link> link;
    std::string name;
    TP clock = std::chrono::steady_clock::now();
    std::vector<Json> received;
    glaze::ipc::ConnectionId conn = 0;
    std::function<void(const Json&)> onRequest;
    std::string helloReply = kHelloReply;
    bool holdHello = false;
    std::int64_t heldHelloId = 0;
    int readyCount = 0;
    std::vector<std::string> downReasons;
    std::vector<Event> events;

    // Startar (eller startar om) servern på kanalens namn. Ger false när kanalen inte går att skapa.
    bool startServer()
    {
        server = std::make_unique<glaze::ipc::Server>(ctx);
        server->onMessage = [this](glaze::ipc::Server&, glaze::ipc::MessageArgs& e) {
            conn = e.connection;
            auto j = parseJson(e.data);
            if (!j)
                return;
            received.push_back(*j);
            const std::int64_t id = integer(*j, "id").value_or(0);
            if (str(*j, "op") == "hello") {
                if (holdHello)
                    heldHelloId = id;
                else
                    respondRaw(id, helloReply);
                return;
            }
            if (onRequest)
                onRequest(*j);
        };
        glaze::ipc::ChannelOptions options;
        options.maxMessage = std::size_t{4} << 20;
        auto r = server->listen(name, options);
        if (!r) {
            std::cerr << "applink_link: kanalen går inte att skapa: " << r.error() << std::endl;
            return false;
        }
        return true;
    }

    // Skapar servern och Link:en och startar Link:en. Ger false när testet ska hoppas över.
    bool init()
    {
        auto unique = glaze::ipc::uniqueName("kalkyl-test");
        if (!unique)
            return false;
        name = *unique;
        if (!startServer())
            return false;
        link = std::make_unique<Link>(ctx, name, [this] { return clock; });
        link->onReady = [this](const HelloInfo&) { ++readyCount; };
        link->onDown = [this](std::string reason) { downReasons.push_back(std::move(reason)); };
        link->onEvent = [this](const Event& e) { events.push_back(e); };
        return true;
    }

    void sendText(const std::string& text)
    {
        if (server)
            server->send(conn, text);
    }
    void respondRaw(std::int64_t id, const std::string& bodyText)
    {
        sendText(R"({"type":"response","id":)" + std::to_string(id) + R"(,"ok":true,"body":)" + bodyText + "}");
    }
    void respondError(std::int64_t id, const std::string& code, const std::string& retryAfter = "null")
    {
        sendText(R"({"type":"response","id":)" + std::to_string(id) + R"(,"ok":false,"error":{"code":")" + code +
                 R"(","message":"fel","retryAfterMs":)" + retryAfter + R"(,"path":null}})");
    }
    void sendEvent(const std::string& event, const std::string& bodyText)
    {
        sendText(R"({"type":"event","from":"host","event":")" + event + R"(","seq":1,"body":)" + bodyText + "}");
    }

    void advance(milliseconds d) { clock += d; }

    // Kör testslingan tills villkoret gäller eller 5 s gått. Ger om villkoret gäller.
    bool pump(const std::function<bool()>& pred)
    {
        const auto deadline = std::chrono::steady_clock::now() + seconds(5);
        while (std::chrono::steady_clock::now() < deadline) {
            const std::size_t ran = ctx.run();
            link->poll();
            if (pred())
                return true;
            if (ran == 0)
                std::this_thread::sleep_for(milliseconds(1));
        }
        return pred();
    }

    // Kör slingan en stund utan villkor, för att visa att något inte händer.
    void settle(milliseconds d)
    {
        const auto end = std::chrono::steady_clock::now() + d;
        while (std::chrono::steady_clock::now() < end) {
            ctx.run();
            link->poll();
            std::this_thread::sleep_for(milliseconds(1));
        }
    }

    std::size_t count(const std::string& op) const
    {
        std::size_t n = 0;
        for (const Json& j : received)
            if (str(j, "op") == op)
                ++n;
        return n;
    }
};

// hello är första meddelandet, och inget annat går före svaret.
void testHelloFirst()
{
    Rig rig;
    rig.holdHello = true;
    if (!rig.init()) {
        g_skip = true;
        return;
    }
    rig.link->start(HelloParams{.clientVersion = "0.11.0"});
    CHECK(!rig.link->ready());

    int pings = 0;
    int cameras = 0;
    rig.link->request("ping", Json::object(), [&](const Response& r) { pings += r.ok ? 1 : 0; });
    rig.link->request("camera.get", Json::object(), [&](const Response& r) { cameras += r.ok ? 1 : 0; });

    CHECK(rig.pump([&] { return rig.received.size() >= 1; }));
    rig.settle(milliseconds(150));
    CHECK(rig.received.size() == 1);
    CHECK(str(rig.received[0], "op") == "hello");
    const Json* body = objectField(rig.received[0], "body");
    CHECK(body != nullptr);
    if (body) {
        CHECK(str(*body, "client") == "kalkyl");
        CHECK(str(*body, "clientVersion") == "0.11.0");
        CHECK(integer(*body, "crs") == 3006);
        CHECK(objectField(*body, "protocol") != nullptr);
    }
    CHECK(!rig.link->ready());

    rig.respondRaw(rig.heldHelloId, rig.helloReply);
    CHECK(rig.pump([&] { return rig.received.size() >= 3; }));
    CHECK(rig.link->ready());
    CHECK(rig.readyCount == 1);
    CHECK(rig.received.size() == 3);
    if (rig.received.size() == 3) {
        CHECK(str(rig.received[1], "op") == "ping");
        CHECK(str(rig.received[2], "op") == "camera.get");
    }
    CHECK(rig.link->hello() != nullptr && rig.link->hello()->project.name == "Exempel");
    CHECK(rig.link->serverProcessId() > 0);

    rig.respondRaw(integer(rig.received[1], "id").value_or(0), "{}");
    rig.respondRaw(integer(rig.received[2], "id").value_or(0), "{}");
    CHECK(rig.pump([&] { return pings == 1 && cameras == 1; }));
}

// Svar i omvänd ordning paras ihop med rätt fråga.
void testReverseResponses()
{
    Rig rig;
    if (!rig.init()) {
        g_skip = true;
        return;
    }
    rig.link->start(HelloParams{});
    CHECK(rig.pump([&] { return rig.link->ready(); }));

    std::string got[3];
    const char* ops[] = {"op.a", "op.b", "op.c"};
    for (int i = 0; i < 3; ++i) {
        rig.link->request(ops[i], Json::object(), [&got, i](const Response& r) { got[i] = str(r.body, "v").value_or("?"); });
    }
    CHECK(rig.pump([&] { return rig.received.size() >= 4; }));
    for (int i = 3; i >= 1; --i) {
        const Json& req = rig.received[static_cast<std::size_t>(i)];
        const std::string op = str(req, "op").value_or("");
        rig.respondRaw(integer(req, "id").value_or(0), R"({"v":")" + op + R"("})");
    }
    CHECK(rig.pump([&] { return !got[0].empty() && !got[1].empty() && !got[2].empty(); }));
    CHECK(got[0] == "op.a" && got[1] == "op.b" && got[2] == "op.c");
}

// busy följt av ok ger en ny fråga med nytt id, och project.changed väcker kön före tiden.
void testBusyAndWake()
{
    Rig rig;
    if (!rig.init()) {
        g_skip = true;
        return;
    }
    int syncs = 0;
    rig.onRequest = [&](const Json& req) {
        if (str(req, "op") != "layer.sync")
            return;
        const std::int64_t id = integer(req, "id").value_or(0);
        if (++syncs == 1)
            rig.respondError(id, "busy", "500");
        else if (syncs == 2)
            rig.respondError(id, "busy", "30000");
        else
            rig.respondRaw(id, R"({"key":"stolpar","created":true})");
    };
    rig.link->start(HelloParams{});
    CHECK(rig.pump([&] { return rig.link->ready(); }));

    int done = 0;
    bool lastOk = false;
    rig.link->request("layer.sync", J(R"({"key":"stolpar"})"), [&](const Response& r) { ++done; lastOk = r.ok; });
    CHECK(rig.pump([&] { return rig.count("layer.sync") == 1 && rig.link->nextDue().has_value(); }));
    CHECK(done == 0);

    // Efter 500 ms skickas frågan igen med ett nytt id, och svarar servern busy med 30 s väntar den.
    rig.advance(milliseconds(600));
    CHECK(rig.pump([&] { return rig.count("layer.sync") == 2; }));
    CHECK(integer(rig.received[rig.received.size() - 1], "id") != integer(rig.received[rig.received.size() - 2], "id"));
    CHECK(rig.pump([&] { return rig.link->nextDue().has_value(); }));
    CHECK(done == 0);

    // project.changed väcker kön utan att klockan flyttas.
    rig.sendEvent("project.changed", R"({"open":true,"editable":true,"viewOnly":false,"loading":false,"name":"Exempel","epsg":3006})");
    CHECK(rig.pump([&] { return rig.count("layer.sync") == 3; }));
    CHECK(rig.pump([&] { return done == 1; }));
    CHECK(lastOk);
    CHECK(!rig.link->nextDue().has_value());

    // Händelsen lämnades också vidare.
    bool seen = false;
    for (const Event& e : rig.events)
        if (e.name == "project.changed" && str(e.body, "name") == "Exempel")
            seen = true;
    CHECK(seen);
}

// En händelse når onEvent, och server.closing ger onDown i stället.
void testEvents()
{
    Rig rig;
    if (!rig.init()) {
        g_skip = true;
        return;
    }
    rig.link->start(HelloParams{});
    CHECK(rig.pump([&] { return rig.link->ready(); }));
    rig.sendEvent("layer.removed", R"({"key":"kalkyl-x-stolpar","source":"user"})");
    CHECK(rig.pump([&] { return !rig.events.empty(); }));
    CHECK(rig.events[0].name == "layer.removed");
    CHECK(str(rig.events[0].body, "key") == "kalkyl-x-stolpar");
    CHECK(str(rig.events[0].body, "source") == "user");
    // En trasig rad och en okänd händelse stör inte.
    rig.sendText("inte json");
    rig.sendEvent("okand.handelse", "{}");
    CHECK(rig.pump([&] { return rig.events.size() >= 2; }));
    CHECK(rig.link->ready());
}

// Servern stängs: onDown, obesvarade får disconnected, och Link ansluter igen när servern lyssnar på nytt.
void testReconnect()
{
    Rig rig;
    if (!rig.init()) {
        g_skip = true;
        return;
    }
    rig.link->start(HelloParams{});
    CHECK(rig.pump([&] { return rig.link->ready(); }));
    CHECK(rig.readyCount == 1);

    std::vector<std::string> codes;
    rig.link->request("op.hanger", Json::object(), [&](const Response& r) { codes.push_back(r.error.code); });
    CHECK(rig.pump([&] { return rig.count("op.hanger") == 1; }));

    rig.server->stop();
    CHECK(rig.pump([&] { return !rig.downReasons.empty(); }));
    CHECK(!rig.link->ready());
    CHECK(codes.size() == 1 && codes[0] == "disconnected");
    CHECK(rig.link->nextDue().has_value());

    // Ett anrop medan förbindelsen är nere hålls och skickas när hello är besvarat igen.
    std::vector<std::string> later;
    rig.link->request("op.efter", Json::object(), [&](const Response& r) { later.push_back(r.ok ? "ok" : r.error.code); });

    CHECK(rig.startServer());
    rig.advance(milliseconds(1100));
    CHECK(rig.pump([&] { return rig.link->ready(); }));
    CHECK(rig.readyCount == 2);
    CHECK(rig.count("hello") == 2);
    CHECK(rig.pump([&] { return rig.count("op.efter") == 1; }));
    rig.respondRaw(integer(rig.received.back(), "id").value_or(0), "{}");
    CHECK(rig.pump([&] { return later.size() == 1; }));
    CHECK(later[0] == "ok");

    // server.closing ger onDown och en ny anslutning, och lämnas inte vidare som händelse.
    const std::size_t downs = rig.downReasons.size();
    const std::size_t events = rig.events.size();
    rig.sendEvent("server.closing", "{}");
    CHECK(rig.pump([&] { return rig.downReasons.size() > downs; }));
    CHECK(rig.downReasons.back() == "PoleMate avslutas");
    CHECK(rig.events.size() == events);
    CHECK(!rig.link->ready());
    rig.advance(milliseconds(1100));
    CHECK(rig.pump([&] { return rig.link->ready(); }));
    CHECK(rig.readyCount == 3);
}

// Fel protokoll eller ett koordinatsystem som inte stöds ger onDown och ingen ny anslutning.
void testFatalHello()
{
    for (int variant = 0; variant < 2; ++variant) {
        Rig rig;
        if (variant == 0)
            rig.helloReply = R"({"protocol":2,"server":{"product":"PoleMate","version":"9.0.0"}})";
        if (!rig.init()) {
            g_skip = true;
            return;
        }
        if (variant == 1) {
            rig.holdHello = true;
        }
        rig.link->start(HelloParams{});
        if (variant == 1) {
            CHECK(rig.pump([&] { return rig.heldHelloId != 0; }));
            rig.respondError(rig.heldHelloId, "crs_unsupported");
        }
        CHECK(rig.pump([&] { return !rig.downReasons.empty(); }));
        CHECK(!rig.link->ready());
        CHECK(rig.readyCount == 0);
        CHECK(!rig.downReasons[0].empty());
        CHECK(!rig.link->nextDue().has_value());

        // Ingen ny anslutning, och nya frågor får disconnected.
        rig.advance(seconds(30));
        rig.settle(milliseconds(150));
        CHECK(rig.count("hello") == 1);
        std::string code;
        rig.link->request("ping", Json::object(), [&](const Response& r) { code = r.error.code; });
        CHECK(rig.pump([&] { return !code.empty(); }));
        CHECK(code == "disconnected");
    }
}

} // namespace

int main()
{
    testHelloFirst();
    testReverseResponses();
    testBusyAndWake();
    testEvents();
    testReconnect();
    testFatalHello();
    if (g_skip) {
        std::cerr << "applink_link: kanalen går inte att använda här, hoppas över" << std::endl;
        return 77;
    }
    if (g_failures == 0)
        std::cout << "applink_link: alla kontroller lyckades" << std::endl;
    else
        std::cerr << "applink_link: " << g_failures << " kontroller misslyckades" << std::endl;
    return g_failures == 0 ? 0 : 1;
}
