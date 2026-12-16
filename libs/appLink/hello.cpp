#include "appLink/hello.h"

namespace kalkyl::applink {

namespace {

// Läser en lista med text och hoppar över poster av fel typ.
std::vector<std::string> stringList(const Json& j, const char* key) {
    std::vector<std::string> out;
    const Json* a = arrayField(j, key);
    if (a == nullptr) return out;
    for (const Json& item : *a) {
        if (item.is_string()) out.push_back(item.get<std::string>());
    }
    return out;
}

// Läser ett tak. Ett värde under 1 eller av fel typ ger förvalet.
void readLimit(const Json& limits, const char* key, std::int64_t& target) {
    auto v = integer(limits, key);
    if (v && *v >= 1) target = *v;
}

} // namespace

Json helloBody(const HelloParams& params) {
    Json j = Json::object();
    j["client"] = params.client;
    j["displayName"] = params.displayName;
    if (!params.clientVersion.empty()) j["clientVersion"] = params.clientVersion;
    j["protocol"] = {{"min", params.protocolMin}, {"max", params.protocolMax}};
    j["crs"] = params.crs;
    j["capabilities"] = params.capabilities.empty() ? Json::array() : Json(params.capabilities);
    j["subscribe"] = params.subscribe.empty() ? Json::array() : Json(params.subscribe);
    return j;
}

Limits parseLimits(const Json& limits) {
    Limits l;
    readLimit(limits, "maxMessageBytes", l.maxMessageBytes);
    readLimit(limits, "maxLayers", l.maxLayers);
    readLimit(limits, "maxObjects", l.maxObjects);
    readLimit(limits, "maxFeatures", l.maxFeatures);
    readLimit(limits, "maxVerticesPerFeature", l.maxVerticesPerFeature);
    readLimit(limits, "maxVerticesPerLayer", l.maxVerticesPerLayer);
    readLimit(limits, "maxObjectPoints", l.maxObjectPoints);
    readLimit(limits, "maxFields", l.maxFields);
    readLimit(limits, "maxStringBytes", l.maxStringBytes);
    readLimit(limits, "maxIdBytes", l.maxIdBytes);
    readLimit(limits, "stagingIdleMs", l.stagingIdleMs);
    return l;
}

ProjectInfo parseProject(const Json& body) {
    ProjectInfo p;
    p.open = boolean(body, "open").value_or(false);
    p.editable = boolean(body, "editable").value_or(false);
    p.viewOnly = boolean(body, "viewOnly").value_or(false);
    p.loading = boolean(body, "loading").value_or(false);
    p.name = str(body, "name").value_or(std::string());
    p.epsg = integer(body, "epsg");
    return p;
}

std::optional<HelloInfo> parseHello(const Json& body) {
    auto protocol = integer(body, "protocol");
    if (!protocol) return std::nullopt;
    HelloInfo info;
    info.protocol = *protocol;
    if (const Json* server = objectField(body, "server")) {
        info.product = str(*server, "product").value_or(std::string());
        info.version = str(*server, "version").value_or(std::string());
    }
    info.capabilities = stringList(body, "capabilities");
    if (const Json* limits = objectField(body, "limits")) info.limits = parseLimits(*limits);
    if (const Json* project = objectField(body, "project")) info.project = parseProject(*project);
    return info;
}

} // namespace kalkyl::applink
