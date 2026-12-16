#pragma once

#include <string>
#include <string_view>

#include "appLink/json.h"

// Signaturerna som visar om det som ligger i PoleMate är det som Kalkyl vill ha: FNV-1a 64 som 16 hexsiffror
// över den kompakta JSON-texten av kroppen utan det som inte hör till innehållet.

namespace kalkyl::polematesync {

// FNV-1a 64 över bytena, som 16 gemena hexsiffror.
std::string fnv1a64Hex(std::string_view bytes);

// Lagrets signatur: layer.sync-kroppen utan revision och stil. Stilen är användarens efter att lagret skapats.
std::string layerSignature(applink::Json body);

// Ledningens signatur: object.sync-kroppen utan revision och updateProfile, alltså punkter, titel, beskrivning,
// spänningsnivå och nyckel.
std::string routeSignature(applink::Json body);

} // namespace kalkyl::polematesync
