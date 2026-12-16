#pragma once

#include <functional>
#include <string>

#include "appLink/envelope.h"
#include "appLink/json.h"

// Gränssnittet mot en AppLink-förbindelse. Link implementerar det, och lagersynken och Kalkyls
// logik använder det, så att de kan provas med en falsk förbindelse utan kanal.

namespace kalkyl::applink {

// Anropas exakt en gång per fråga. Lokala fel har ok = false och koden disconnected, gave_up eller too_large.
using Done = std::function<void(const Response&)>;

class Requester {
public:
    virtual ~Requester() = default;

    // Skickar en fråga. Svaret kommer i done, aldrig under själva anropet.
    virtual void request(std::string op, Json body, Done done) = 0;

    // Sant när hello är besvarat och förbindelsen är klar att användas.
    virtual bool ready() const = 0;
};

} // namespace kalkyl::applink
