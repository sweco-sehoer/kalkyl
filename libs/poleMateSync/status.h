#pragma once

#include <string>
#include <string_view>

#include "appLink/hello.h"

// Statusmodellen för glyfen i namnlisten (planen, avsnitt 2.4): vilket läge kopplingen till PoleMate är i,
// vad synken håller på med och texterna. makeView är en ren funktion av det som Controller vet.

namespace kalkyl::polematesync {

// Läget mot PoleMate. Linked betyder kopplad till rätt projekt.
enum class Status { Off, NotLinked, WrongProject, Linked };

// Vad synken gör i läget Linked. Problem betyder att senaste försöket eller PoleMates läge hindrar synken.
enum class Phase { Idle, Pending, Syncing, Problem };

// Det fönstret visar: läget, texten (menyns statusrad och glyfens tooltip) och vad menyn tillåter.
struct View {
    Status status = Status::Off;
    Phase phase = Phase::Idle;
    std::string text;
    std::string poleMateProject;   // PoleMates projektnamn, trimmat, tomt utan projekt
    std::string linkedProject;     // projektet Kalkyl är kopplat till, tomt när det inte är kopplat
    bool canLink = false;
    bool canSync = false;
    bool canShow = false;
    bool canUnlink = false;
    bool canFetchGround = false;   // Koordinat Z mark går att hämta ur profilen (Linked, inget problem)
    bool operator==(const View&) const = default;
};

// Det som läget byggs av. offReason är texten när förbindelsen saknas (tom ger standardtexten),
// syncedAt är klockslaget för senaste synk (till exempel "14:32"), och problem är texten i fasen Problem.
struct ViewInput {
    bool connected = false;
    std::string offReason;
    applink::ProjectInfo project;
    bool linked = false;
    std::string linkedProject;
    bool writable = true;
    Phase phase = Phase::Idle;
    std::string problem;
    std::string syncedAt;
    bool layerExists = false;
    bool groundReady = false;   // ledningen har en färdig profil och stolpar att hämta höjder för
};

// Namnet inom typografiska citattecken (”namn”), som i statustexterna och fönstrets menyer och frågor.
std::string quotedName(std::string_view name);

// Sant när två projektnamn är lika byte för byte efter att blanktecken i början och slutet tagits bort.
bool sameProject(std::string_view a, std::string_view b);

// Bygger vyn ur det som är känt.
View makeView(const ViewInput& in);

} // namespace kalkyl::polematesync
