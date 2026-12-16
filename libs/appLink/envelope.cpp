#include "appLink/envelope.h"

#include <utility>

namespace kalkyl::applink {

namespace {

// Tolkar felobjektet i ett felsvar. Saknade fält ger tomma värden, och en trasig post ger koden invalid_response.
ErrorInfo parseError(const Json& root) {
    ErrorInfo info;
    const Json* e = objectField(root, "error");
    if (e == nullptr) {
        info.code = "invalid_response";
        info.message = "Felsvaret från PoleMate saknar felobjekt.";
        return info;
    }
    info.code = str(*e, "code").value_or("invalid_response");
    info.message = str(*e, "message").value_or(std::string());
    info.retryAfterMs = integer(*e, "retryAfterMs");
    info.path = str(*e, "path").value_or(std::string());
    auto it = e->find("details");
    if (it != e->end()) info.details = *it;
    return info;
}

// Hämtar body som ett objekt. Saknas den eller är den null blir den ett tomt objekt, annars Invalid.
std::optional<Json> bodyOf(const Json& root) {
    auto it = root.find("body");
    if (it == root.end() || it->is_null()) return Json::object();
    if (!it->is_object()) return std::nullopt;
    return *it;
}

// Ett svar: id inom 1 till 2^53 − 1 och ok krävs. Ett lyckat svar har body som objekt, ett fel har error.
Incoming parseResponse(const Json& root) {
    auto id = integer(root, "id");
    if (!id || *id < 1 || *id > kMaxRequestId) return Invalid{"svar utan giltigt id"};
    auto ok = boolean(root, "ok");
    if (!ok) return Invalid{"svar utan ok"};
    Response r;
    r.id = *id;
    r.ok = *ok;
    if (*ok) {
        auto body = bodyOf(root);
        if (!body) return Invalid{"svarets body är inte ett objekt"};
        r.body = std::move(*body);
    } else {
        r.error = parseError(root);
    }
    return r;
}

// En händelse: namnet krävs och body ska vara ett objekt. seq saknas som 0.
Incoming parseEvent(const Json& root) {
    auto name = str(root, "event");
    if (!name || name->empty()) return Invalid{"händelse utan namn"};
    auto body = bodyOf(root);
    if (!body) return Invalid{"händelsens body är inte ett objekt"};
    Event e;
    e.name = std::move(*name);
    e.seq = integer(root, "seq").value_or(0);
    e.body = std::move(*body);
    return e;
}

} // namespace

std::string requestText(std::int64_t id, std::string_view op, const Json& body) {
    Json j = Json::object();
    j["type"] = "request";
    j["id"] = id;
    j["to"] = "host";
    j["op"] = std::string(op);
    j["body"] = body.is_object() ? body : Json::object();
    return dumpJson(j);
}

Incoming parseIncoming(std::string_view text) {
    try {
        auto root = parseJson(text);
        if (!root) return Invalid{"trasig JSON"};
        if (!root->is_object()) return Invalid{"meddelandet är inte ett objekt"};
        auto type = str(*root, "type");
        if (!type) return Invalid{"meddelande utan type"};
        if (*type == "response") return parseResponse(*root);
        if (*type == "event") return parseEvent(*root);
        return Invalid{"okänd type"};
    } catch (...) {
        return Invalid{"meddelandet gick inte att tolka"};
    }
}

Response localError(std::int64_t id, std::string code, std::string message) {
    Response r;
    r.id = id;
    r.ok = false;
    r.error.code = std::move(code);
    r.error.message = std::move(message);
    return r;
}

} // namespace kalkyl::applink
