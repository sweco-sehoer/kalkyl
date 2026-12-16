#include "appLink/json.h"

#include <limits>

namespace kalkyl::applink {

namespace {

// Hittar ett fält i ett objekt, eller nullptr när j inte är ett objekt eller fältet saknas.
const Json* field(const Json& j, const char* key) {
    if (!j.is_object()) return nullptr;
    auto it = j.find(key);
    if (it == j.end()) return nullptr;
    return &*it;
}

} // namespace

std::optional<Json> parseJson(std::string_view text) {
    try {
        Json parsed = Json::parse(text.begin(), text.end(), nullptr, false);
        if (parsed.is_discarded()) return std::nullopt;
        return parsed;
    } catch (...) {
        return std::nullopt;
    }
}

std::string dumpJson(const Json& j) {
    return j.dump(-1, ' ', false, Json::error_handler_t::replace);
}

std::optional<std::string> str(const Json& j, const char* key) {
    const Json* f = field(j, key);
    if (f == nullptr || !f->is_string()) return std::nullopt;
    return f->get<std::string>();
}

std::optional<double> num(const Json& j, const char* key) {
    const Json* f = field(j, key);
    if (f == nullptr || !f->is_number()) return std::nullopt;
    return f->get<double>();
}

std::optional<std::int64_t> integer(const Json& j, const char* key) {
    const Json* f = field(j, key);
    if (f == nullptr || !f->is_number_integer()) return std::nullopt;
    if (f->is_number_unsigned()) {
        const auto u = f->get<std::uint64_t>();
        if (u > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) return std::nullopt;
    }
    return f->get<std::int64_t>();
}

std::optional<bool> boolean(const Json& j, const char* key) {
    const Json* f = field(j, key);
    if (f == nullptr || !f->is_boolean()) return std::nullopt;
    return f->get<bool>();
}

const Json* objectField(const Json& j, const char* key) {
    const Json* f = field(j, key);
    return (f != nullptr && f->is_object()) ? f : nullptr;
}

const Json* arrayField(const Json& j, const char* key) {
    const Json* f = field(j, key);
    return (f != nullptr && f->is_array()) ? f : nullptr;
}

} // namespace kalkyl::applink
