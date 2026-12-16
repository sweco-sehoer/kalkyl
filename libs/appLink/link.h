#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <glaze_ipc/channel.h>
#include <glaze_threads/context.h>

#include "appLink/envelope.h"
#include "appLink/hello.h"
#include "appLink/json.h"
#include "appLink/requester.h"
#include "appLink/requests.h"

// Förbindelsen till PoleMate över glaze::ipc::Client: anslutning med ny anslutning vid fall, hello som första
// fråga, ihopparning av svar på id, busy med omsändning och händelserna. Allt går i kontextens tråd (UI-tråden
// i programmet), så inga lås behövs. Biblioteket länkar aldrig glaze.

namespace kalkyl::applink {

class Link : public Requester {
public:
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;

    // Tiden till en ny anslutning efter ett fall, och efter Refused eller Permission. Högst så många frågor
    // hålls tills hello är besvarat.
    static constexpr std::chrono::milliseconds kReconnectDelay{1000};
    static constexpr std::chrono::milliseconds kRefusedDelay{5000};
    static constexpr std::size_t kMaxHeld = 256;

    // ctx är kontexten som händelserna körs i och måste leva längre än Link. now är klockan (byts i tester).
    explicit Link(glaze::threads::Context& ctx, std::string channel = "polemate.applink",
                  std::function<TimePoint()> now = Clock::now);
    ~Link() override;
    Link(const Link&) = delete;
    Link& operator=(const Link&) = delete;

    // Börjar ansluta med obegränsad väntan. hello skickas först när anslutningen finns.
    void start(HelloParams params);

    // Stänger förbindelsen. Obesvarade frågor får felet disconnected, och ingen ny anslutning görs.
    void stop();

    // Skickar en fråga. Före hello-svaret hålls den. Svaret kommer i done, aldrig under själva anropet.
    void request(std::string op, Json body, Done done) override;
    bool ready() const override;

    // Skickar om frågor efter busy och gör en ny anslutning när det är dags. Anropas när nextDue() har passerats.
    void poll();
    std::optional<TimePoint> nextDue() const;

    // PoleMates process-id, ur kanalen. Typen är glaze_ipc:s (std::int64_t).
    std::int64_t serverProcessId() const;

    // Hello-svaret efter att förbindelsen blivit klar, annars nullptr.
    const HelloInfo* hello() const;

    // hello är besvarat och förbindelsen är klar.
    std::function<void(const HelloInfo&)> onReady;
    // En händelse från PoleMate. project.changed väcker också de frågor som väntar på omsändning.
    // server.closing lämnas inte vidare utan ger onDown.
    std::function<void(const Event&)> onEvent;
    // Förbindelsen är borta eller kan inte användas. Texten är för användaren.
    std::function<void(std::string reason)> onDown;

private:
    enum class State { Stopped, Connecting, AwaitHello, Ready, Failed };

    // En fråga som hålls tills hello är besvarat.
    struct Held {
        std::string op;
        Json body;
        Done done;
    };

    void connectNow();
    void sendHello();
    void onConnected();
    void onMessage(const std::string& data);
    void onHelloResponse(const Response& response);
    void onDisconnected(const glaze::ipc::DisconnectArgs& args);
    void dropConnection(const std::string& reason, std::chrono::milliseconds delay);
    void fatal(const std::string& reason);
    void failEverything(const std::string& reason);
    void deliver(RequestTable::Step&& step, bool async);
    void failLater(Done done, const std::string& reason);

    glaze::threads::Context& ctx_;
    std::string channel_;
    std::function<TimePoint()> now_;
    glaze::ipc::Client client_;
    RequestTable table_;
    HelloParams params_;
    std::optional<HelloInfo> hello_;
    std::vector<Held> held_;
    State state_ = State::Stopped;
    std::uint64_t generation_ = 0;
    std::optional<TimePoint> reconnectAt_;
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
};

} // namespace kalkyl::applink
