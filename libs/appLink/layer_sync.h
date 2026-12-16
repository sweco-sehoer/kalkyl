#pragma once

#include <cstddef>
#include <utility>
#include <vector>

#include "appLink/json.h"
#include "appLink/requester.h"

// Synken av ett lager (manualen, avsnitt 8): ett lager som ryms i en del skickas som layer.sync, ett större
// delas i layer.syncBegin, layer.syncPart (en i taget) och layer.syncCommit. Delningen är en ren funktion.

namespace kalkyl::applink {

// Största storlek på en del: 1 MiB minus 512 byte åt kuvertet och syncId.
inline constexpr std::size_t kMaxPartBytes = (std::size_t{1} << 20) - 512;

// Ett intervall i feature-listan, från och med first till och med utanför last.
using PartRange = std::pair<std::size_t, std::size_t>;

// Delar features i delar. Varje features storlek är dess kodade JSON plus ett komma, varje del har minst en
// feature, och ingen del är större än maxPartBytes förutom en enda feature som ensam är större.
std::vector<PartRange> splitFeatures(const std::vector<Json>& features, std::size_t maxPartBytes);

// Synkar ett lager. header är lagrets fält utan features, och svaret till done är som för layer.sync.
// Ett fel i en del eller i commit ger layer.syncAbort. Done anropas exakt en gång.
void syncLayer(Requester& requester, Json header, std::vector<Json> features, Done done);

} // namespace kalkyl::applink
