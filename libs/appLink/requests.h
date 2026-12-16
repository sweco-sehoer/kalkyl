#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "appLink/envelope.h"
#include "appLink/json.h"
#include "appLink/requester.h"

// Tabellen över obesvarade frågor. Den är ren och har en injicerad klocka, så att id, ihopparning av svar,
// busy med omsändning och uppgivande kan provas utan kanal. Tabellen anropar aldrig done själv.
// Varje metod ger i stället ett Step: texterna som ska skickas och de frågor som är färdiga, och ägaren
// skickar och anropar dem efter att tabellens tillstånd är helt uppdaterat.

namespace kalkyl::applink {

class RequestTable {
public:
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;

    // Högst så många frågor står obesvarade på förbindelsen, fler köas lokalt.
    static constexpr std::size_t kMaxInFlight = 256;
    // Tiderna för busy: golv, förval när retryAfterMs saknas, och när frågan ges upp (från första sändningen).
    static constexpr std::chrono::milliseconds kBusyFloor{50};
    static constexpr std::chrono::milliseconds kBusyDefault{500};
    static constexpr std::chrono::milliseconds kGiveUp{60000};

    // En färdig fråga med sitt svar (eller lokala fel).
    struct Finished {
        Done done;
        Response response;
    };
    // Det ägaren ska göra efter ett anrop: skicka texterna och sedan anropa de färdiga.
    struct Step {
        std::vector<std::string> send;
        std::vector<Finished> finished;
    };

    explicit RequestTable(std::function<TimePoint()> now = Clock::now);

    // Lägger till en fråga. Den skickas direkt om det finns plats, annars köas den lokalt.
    Step add(std::string op, Json body, Done done);

    // Tar emot ett svar. Ett svar på ett okänt id ignoreras. Ett busy-svar ger omsändning med nytt id.
    Step onResponse(const Response& response);

    // Gör alla frågor som väntar på omsändning aktuella nu (project.changed).
    Step wakeAll();

    // Skickar om de frågor vars tid har kommit, och ger upp de som passerat 60 s från första sändningen.
    Step takeDue(TimePoint now);

    // Avslutar alla frågor (obesvarade, väntande och köade) med ett lokalt fel.
    Step failAll(const std::string& code, const std::string& message);

    // Nästa tidpunkt då takeDue har något att göra, eller inget värde när ingen fråga väntar.
    std::optional<TimePoint> nextDue() const;

    // Största tillåtna meddelande i byte (limits.maxMessageBytes). Större frågor ger lokalt fel too_large.
    void setMaxMessageBytes(std::size_t bytes);

    std::size_t inFlight() const { return inFlight_.size(); }
    std::size_t queued() const { return queue_.size(); }
    std::size_t waiting() const { return waiting_.size(); }

private:
    // En fråga med det som behövs för att skicka om den.
    struct Entry {
        std::string op;
        Json body;
        Done done;
        std::optional<TimePoint> firstSent;
        TimePoint retryAt{};
    };

    std::int64_t allocateId();
    void fill(Step& step);
    void giveUp(Entry&& entry, Step& step);

    std::function<TimePoint()> now_;
    std::int64_t nextId_ = 1;
    std::size_t maxMessageBytes_ = 4194304;
    std::map<std::int64_t, Entry> inFlight_;
    std::vector<Entry> waiting_;
    std::deque<Entry> queue_;
};

} // namespace kalkyl::applink
