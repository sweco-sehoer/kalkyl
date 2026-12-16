#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

#include "appLink/json.h"

// Kuvertet i AppLink: frågan som skickas och tolkningen av det som kommer in (svar, händelser).
// Formen står i manualen, avsnitt 4. Indata tolkas med typkontroll och ger Invalid vid fel.

namespace kalkyl::applink {

// Det största id som kuvertet tillåter (2^53 - 1).
inline constexpr std::int64_t kMaxRequestId = (std::int64_t{1} << 53) - 1;

// Felet i ett felsvar. Koden är kontraktet, texten är för människor. Lokala fel har en egen kod.
struct ErrorInfo {
    std::string code;
    std::string message;
    std::optional<std::int64_t> retryAfterMs;
    std::string path;   // JSON-pekare till det som är fel, tom när den saknas
    Json details;       // null när den saknas
};

// Ett svar. Vid ok ligger innehållet i body, annars i error. Id 0 betyder ett lokalt fel utan fråga på vägen.
struct Response {
    std::int64_t id = 0;
    bool ok = false;
    Json body = Json::object();
    ErrorInfo error;
};

// En händelse från PoleMate.
struct Event {
    std::string name;
    std::int64_t seq = 0;
    Json body = Json::object();
};

// Ett meddelande som inte går att tolka, med orsaken till loggen.
struct Invalid {
    std::string reason;
};

using Incoming = std::variant<Response, Event, Invalid>;

// Bygger texten för en fråga till PoleMate (to = host).
std::string requestText(std::int64_t id, std::string_view op, const Json& body);

// Tolkar ett inkommande meddelande. Kastar aldrig.
Incoming parseIncoming(std::string_view text);

// Bygger ett lokalt felsvar (ok = false) med en egen kod, till exempel disconnected, gave_up eller too_large.
Response localError(std::int64_t id, std::string code, std::string message);

} // namespace kalkyl::applink
