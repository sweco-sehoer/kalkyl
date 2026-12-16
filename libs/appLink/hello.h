#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "appLink/json.h"

// Handskakningen hello (manualen, avsnitt 5): frågans kropp och tolkningen av svaret,
// med taken (avsnitt 15) och projektets läge (project.info, också kroppen i project.changed).

namespace kalkyl::applink {

// Det klienten säger om sig själv i hello.
struct HelloParams {
    std::string client = "kalkyl";
    std::string displayName = "Kalkyl";
    std::string clientVersion;
    int protocolMin = 1;
    int protocolMax = 1;
    int crs = 3006;
    std::vector<std::string> capabilities;
    std::vector<std::string> subscribe = {"project.*", "layer.*", "object.*", "server.*"};
};

// Taken ur hello-svaret. Fält som saknas får manualens förval (avsnitt 15).
struct Limits {
    std::int64_t maxMessageBytes = 4194304;
    std::int64_t maxLayers = 50;
    std::int64_t maxObjects = 500;
    std::int64_t maxFeatures = 250000;
    std::int64_t maxVerticesPerFeature = 100000;
    std::int64_t maxVerticesPerLayer = 5000000;
    std::int64_t maxObjectPoints = 100000;
    std::int64_t maxFields = 64;
    std::int64_t maxStringBytes = 254;
    std::int64_t maxIdBytes = 64;
    std::int64_t stagingIdleMs = 60000;
};

// PoleMates projekt (project.info). Namnet och epsg saknas när inget projekt är öppet.
struct ProjectInfo {
    bool open = false;
    bool editable = false;
    bool viewOnly = false;
    bool loading = false;
    std::string name;
    std::optional<std::int64_t> epsg;
};

// Svaret på hello.
struct HelloInfo {
    std::int64_t protocol = 0;
    std::string product;
    std::string version;
    std::vector<std::string> capabilities;
    Limits limits;
    ProjectInfo project;
};

// Bygger kroppen i hello.
Json helloBody(const HelloParams& params);

// Tolkar hello-svarets kropp. Ger inget värde när protocol saknas eller inte är ett heltal.
std::optional<HelloInfo> parseHello(const Json& body);

// Tolkar ett projektläge (kroppen i project.info och project.changed).
ProjectInfo parseProject(const Json& body);

// Tolkar bara taken ur ett objekt med limits-fält.
Limits parseLimits(const Json& limits);

} // namespace kalkyl::applink
