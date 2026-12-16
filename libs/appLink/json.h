#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

// JSON-lagret för AppLink: typen Json, tolkning utan undantag, utskrift och läshjälpare med typkontroll.
// Allt som kommer från PoleMate är främmande indata, så läsningen går alltid genom hjälparna här
// och aldrig genom at() eller en okontrollerad get<T>().

namespace kalkyl::applink {

using Json = nlohmann::json;

// Tolkar text till JSON. Ger inget värde för trasig text, och kastar aldrig.
std::optional<Json> parseJson(std::string_view text);

// Skriver JSON som kompakt UTF-8. Ogiltiga UTF-8-sekvenser ersätts, och nycklarna kommer i bokstavsordning.
std::string dumpJson(const Json& j);

// Läser ett fält med typkontroll. Ger inget värde när j inte är ett objekt, fältet saknas eller har fel typ.
std::optional<std::string> str(const Json& j, const char* key);
std::optional<double> num(const Json& j, const char* key);
std::optional<std::int64_t> integer(const Json& j, const char* key);
std::optional<bool> boolean(const Json& j, const char* key);

// Ger en pekare till ett fält som är ett objekt respektive en lista, annars nullptr.
const Json* objectField(const Json& j, const char* key);
const Json* arrayField(const Json& j, const char* key);

} // namespace kalkyl::applink
