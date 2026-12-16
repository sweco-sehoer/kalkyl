#include "appLink/layer_sync.h"

#include <memory>
#include <string>

namespace kalkyl::applink {

namespace {

// Tillståndet för en synk i delar, delat av de svar som kommer tillbaka.
struct PartState {
    Requester* requester = nullptr;
    std::vector<Json> features;
    std::vector<PartRange> parts;
    std::size_t next = 0;
    std::string syncId;
    Done done;
};

void sendNext(const std::shared_ptr<PartState>& state);

// Avbryter synken hos PoleMate (svaret behövs inte) och ger felet vidare. En förlorad förbindelse
// eller en synk som PoleMate redan glömt behöver inget abort.
void abortAndFail(const std::shared_ptr<PartState>& state, const Response& failure) {
    const bool skip = failure.error.code == "disconnected" || failure.error.code == "unknown_sync";
    if (!skip && !state->syncId.empty()) {
        state->requester->request("layer.syncAbort", Json{{"syncId", state->syncId}}, [](const Response&) {});
    }
    state->done(failure);
}

// Skickar commit och ger svaret till done.
void sendCommit(const std::shared_ptr<PartState>& state) {
    state->requester->request("layer.syncCommit", Json{{"syncId", state->syncId}},
                              [state](const Response& r) {
                                  if (r.ok) state->done(r);
                                  else abortAndFail(state, r);
                              });
}

// Skickar nästa del, eller commit när alla delar är skickade. En del skickas först när den förra besvarats.
void sendNext(const std::shared_ptr<PartState>& state) {
    if (state->next >= state->parts.size()) {
        sendCommit(state);
        return;
    }
    const PartRange range = state->parts[state->next];
    Json list = Json::array();
    for (std::size_t i = range.first; i < range.second; ++i) list.push_back(state->features[i]);
    Json body = Json::object();
    body["syncId"] = state->syncId;
    body["features"] = std::move(list);
    state->requester->request("layer.syncPart", std::move(body), [state](const Response& r) {
        if (!r.ok) {
            abortAndFail(state, r);
            return;
        }
        ++state->next;
        sendNext(state);
    });
}

} // namespace

std::vector<PartRange> splitFeatures(const std::vector<Json>& features, std::size_t maxPartBytes) {
    std::vector<PartRange> parts;
    std::size_t begin = 0;
    std::size_t bytes = 0;
    for (std::size_t i = 0; i < features.size(); ++i) {
        const std::size_t size = dumpJson(features[i]).size() + 1;
        if (i > begin && bytes + size > maxPartBytes) {
            parts.emplace_back(begin, i);
            begin = i;
            bytes = 0;
        }
        bytes += size;
    }
    if (begin < features.size()) parts.emplace_back(begin, features.size());
    return parts;
}

void syncLayer(Requester& requester, Json header, std::vector<Json> features, Done done) {
    // Ryms allt, huvudet och alla features, i en del går det som en enda layer.sync.
    std::size_t total = dumpJson(header).size();
    for (const Json& f : features) total += dumpJson(f).size() + 1;
    if (total <= kMaxPartBytes) {
        header["features"] = Json(std::move(features));
        requester.request("layer.sync", std::move(header), std::move(done));
        return;
    }

    auto state = std::make_shared<PartState>();
    state->requester = &requester;
    state->parts = splitFeatures(features, kMaxPartBytes);
    state->features = std::move(features);
    state->done = std::move(done);
    header.erase("features");
    requester.request("layer.syncBegin", std::move(header), [state](const Response& r) {
        if (!r.ok) {
            state->done(r);
            return;
        }
        auto id = str(r.body, "syncId");
        if (!id || id->empty()) {
            state->done(localError(r.id, "invalid_response", "PoleMate svarade syncBegin utan syncId."));
            return;
        }
        state->syncId = *id;
        sendNext(state);
    });
}

} // namespace kalkyl::applink
