#include "appLink/link.h"

#include <utility>

namespace kalkyl::applink {

namespace {

// Texten till användaren för ett uteblivet eller fallet läge, ur felkoden från kanalen.
std::string downText(const std::error_code& code) {
    if (code == glaze::ipc::Code::Permission) {
        return "PoleMate körs som administratör – Kalkyl når det inte";
    }
    if (code == glaze::ipc::Code::Refused) return "PoleMate nekade anslutningen";
    return "Ingen kontakt med PoleMate";
}

} // namespace

Link::Link(glaze::threads::Context& ctx, std::string channel, std::function<TimePoint()> now)
    : ctx_(ctx),
      channel_(std::move(channel)),
      now_(now ? std::move(now) : std::function<TimePoint()>(Clock::now)),
      client_(ctx),
      table_(now_) {
    client_.onConnect = [this](glaze::ipc::Client&, glaze::ipc::ConnectArgs&) { onConnected(); };
    client_.onMessage = [this](glaze::ipc::Client&, glaze::ipc::MessageArgs& e) { onMessage(e.data); };
    client_.onDisconnect = [this](glaze::ipc::Client&, glaze::ipc::DisconnectArgs& e) { onDisconnected(e); };
}

Link::~Link() {
    *alive_ = false;
    client_.close();
}

void Link::start(HelloParams params) {
    stop();
    params_ = std::move(params);
    connectNow();
}

void Link::stop() {
    state_ = State::Stopped;
    ++generation_;
    reconnectAt_.reset();
    client_.close();
    hello_.reset();
    failEverything("Förbindelsen till PoleMate stängdes");
}

// Öppnar kanalen. Utfallet kommer som onConnect eller onDisconnect, och väntan på PoleMate är obegränsad.
void Link::connectNow() {
    state_ = State::Connecting;
    hello_.reset();
    client_.close();
    glaze::ipc::ChannelOptions options;
    options.maxMessage = std::size_t{4} << 20;
    auto r = client_.connect(channel_, std::chrono::milliseconds::max(), options);
    if (!r) fatal("Kalkyl kan inte öppna kanalen till PoleMate");
}

// Skickar hello som första fråga, direkt efter att anslutningen kom.
void Link::sendHello() {
    const std::uint64_t generation = generation_;
    deliver(table_.add("hello", helloBody(params_),
                       [this, generation](const Response& r) {
                           if (generation != generation_) return;
                           onHelloResponse(r);
                       }),
            false);
}

// Kanalen är öppen: hello skickas som första fråga.
void Link::onConnected() {
    if (state_ != State::Connecting) return;
    state_ = State::AwaitHello;
    sendHello();
}

// Svaret på hello: ett fel eller fel protokoll är slutgiltigt. Annars gäller taken, de hållna frågorna skickas
// och onReady anropas.
void Link::onHelloResponse(const Response& response) {
    if (!response.ok) {
        const std::string& code = response.error.code;
        if (code == "unsupported_protocol") {
            fatal("Kalkyl och PoleMate talar inte samma version av AppLink");
        } else if (code == "crs_unsupported") {
            fatal("PoleMate stöder inte koordinatsystemet som Kalkyl använder");
        } else {
            fatal("PoleMate nekade handskakningen: " + response.error.message);
        }
        return;
    }
    auto info = parseHello(response.body);
    if (!info || info->protocol != 1) {
        fatal("Kalkyl och PoleMate talar inte samma version av AppLink");
        return;
    }
    table_.setMaxMessageBytes(static_cast<std::size_t>(info->limits.maxMessageBytes));
    hello_ = std::move(*info);
    state_ = State::Ready;

    // Frågorna som hölls skickas först, före onReady.
    std::vector<Held> held = std::move(held_);
    held_.clear();
    for (Held& h : held) deliver(table_.add(std::move(h.op), std::move(h.body), std::move(h.done)), false);
    if (onReady && hello_) {
        const HelloInfo copy = *hello_;
        onReady(copy);
    }
}

// Ett meddelande från PoleMate: svar paras med sin fråga, server.closing ger ett fall och andra händelser
// går till onEvent (project.changed väcker dessutom frågorna som väntar efter busy).
void Link::onMessage(const std::string& data) {
    Incoming incoming = parseIncoming(data);
    if (auto* response = std::get_if<Response>(&incoming)) {
        deliver(table_.onResponse(*response), false);
        return;
    }
    if (auto* event = std::get_if<Event>(&incoming)) {
        if (event->name == "server.closing") {
            dropConnection("PoleMate avslutas", kReconnectDelay);
            return;
        }
        if (event->name == "project.changed") deliver(table_.wakeAll(), false);
        if (onEvent) onEvent(*event);
    }
}

// Kanalen föll eller gick inte att öppna. Refused och Permission försöker igen efter längre tid.
void Link::onDisconnected(const glaze::ipc::DisconnectArgs& args) {
    if (state_ == State::Stopped || state_ == State::Failed) return;
    const bool refused = args.error.code == glaze::ipc::Code::Refused ||
                         args.error.code == glaze::ipc::Code::Permission;
    dropConnection(downText(args.error.code), refused ? kRefusedDelay : kReconnectDelay);
}

// Förbindelsen är borta: obesvarade frågor får disconnected, onDown anropas och en ny anslutning planeras.
void Link::dropConnection(const std::string& reason, std::chrono::milliseconds delay) {
    state_ = State::Connecting;
    ++generation_;
    hello_.reset();
    client_.close();
    failEverything("Förbindelsen till PoleMate föll");
    reconnectAt_ = now_() + delay;
    if (onDown) onDown(reason);
}

// Ett fel som inte går att försöka om: ingen ny anslutning förrän nästa start.
void Link::fatal(const std::string& reason) {
    state_ = State::Failed;
    ++generation_;
    hello_.reset();
    reconnectAt_.reset();
    client_.close();
    failEverything(reason);
    if (onDown) onDown(reason);
}

// Avslutar alla frågor, de hållna och de i tabellen, med disconnected.
void Link::failEverything(const std::string& reason) {
    std::vector<Held> held = std::move(held_);
    held_.clear();
    for (Held& h : held) {
        if (h.done) h.done(localError(0, "disconnected", reason));
    }
    deliver(table_.failAll("disconnected", reason), false);
}

// Skickar tabellens texter och anropar de färdiga frågornas Done, direkt eller via kontextens kö (async).
void Link::deliver(RequestTable::Step&& step, bool async) {
    for (const std::string& text : step.send) client_.send(text);
    for (RequestTable::Finished& f : step.finished) {
        if (!f.done) continue;
        if (!async) {
            f.done(f.response);
            continue;
        }
        ctx_.post([alive = alive_, done = std::move(f.done), response = std::move(f.response)]() {
            if (*alive) done(response);
        });
    }
}

// Ger ett lokalt fel i kontexten, aldrig under anropet som gav frågan.
void Link::failLater(Done done, const std::string& reason) {
    if (!done) return;
    ctx_.post([alive = alive_, done = std::move(done), reason]() {
        if (*alive) done(localError(0, "disconnected", reason));
    });
}

void Link::request(std::string op, Json body, Done done) {
    switch (state_) {
        case State::Ready:
            deliver(table_.add(std::move(op), std::move(body), std::move(done)), true);
            break;
        case State::Connecting:
        case State::AwaitHello:
            if (held_.size() >= kMaxHeld) {
                failLater(std::move(done), "Förbindelsen till PoleMate är inte klar");
            } else {
                held_.push_back({std::move(op), std::move(body), std::move(done)});
            }
            break;
        case State::Stopped:
        case State::Failed:
            failLater(std::move(done), "Ingen förbindelse till PoleMate");
            break;
    }
}

bool Link::ready() const {
    return state_ == State::Ready;
}

void Link::poll() {
    const TimePoint now = now_();
    if (reconnectAt_ && now >= *reconnectAt_ && state_ == State::Connecting) {
        reconnectAt_.reset();
        connectNow();
    }
    deliver(table_.takeDue(now), false);
}

std::optional<Link::TimePoint> Link::nextDue() const {
    std::optional<TimePoint> next = table_.nextDue();
    if (reconnectAt_ && (!next || *reconnectAt_ < *next)) next = reconnectAt_;
    return next;
}

std::int64_t Link::serverProcessId() const {
    return client_.serverProcessId();
}

const HelloInfo* Link::hello() const {
    return hello_ ? &*hello_ : nullptr;
}

} // namespace kalkyl::applink
