#include "poleMateSync/bodies.h"

#include <cmath>
#include <cstdio>
#include <string_view>

#include "tableText/table_text.h"

namespace kalkyl::polematesync {

using applink::Json;

namespace {

// Det största antalet byte i lagrets namn (manualen, avsnitt 15).
constexpr std::size_t kMaxNameBytes = 128;

// Ett fält i lagret: namn, typ, bredd och decimaler (-1 = inga). Namnen följer shapefilens regler (högst 10 byte).
struct FieldDef {
    const char* name;
    const char* type;
    int width;
    int decimals;
};

constexpr FieldDef kFields[] = {
    {"STOLPNR", "string", 32, -1},  {"RAD", "integer", 9, -1},    {"STATUS", "string", 16, -1},
    {"Z_MARK", "double", 12, 3},    {"Z_FAS2", "double", 12, 3},  {"SPANN", "double", 12, 2},
    {"BRYTV", "double", 12, 2},     {"AH", "double", 12, 3},      {"AV1", "double", 12, 3},
    {"AV2", "double", 12, 3},       {"AV3", "double", 12, 3},     {"LKL", "string", 32, -1},
};

// Fältbeskrivningarna i lagrets fields.
Json fieldsJson() {
    Json fields = Json::array();
    for (const FieldDef& f : kFields) {
        Json j = Json::object();
        j["name"] = f.name;
        j["type"] = f.type;
        j["width"] = f.width;
        if (f.decimals >= 0) j["decimals"] = f.decimals;
        fields.push_back(std::move(j));
    }
    return fields;
}

// Ett tal som attribut: avrundat till fältets decimaler och null när det saknas eller inte ryms i bredden.
Json numberAttr(const poletable::PoleRow& row, int column, int decimals, int width) {
    const auto value = poletable::numberValue(row, column);
    if (!value || !std::isfinite(*value)) return Json(nullptr);
    char buffer[64];
    const int n = std::snprintf(buffer, sizeof buffer, "%.*f", decimals, *value);
    if (n <= 0 || n > width) return Json(nullptr);
    const double scale = std::pow(10.0, decimals);
    return Json(std::round(*value * scale) / scale);
}

// En text som attribut: kapad till fältets bredd i byte, och null när den är tom.
Json textAttr(const std::string& text, std::size_t width) {
    if (text.empty()) return Json(nullptr);
    return Json(truncateUtf8(text, width));
}

// Fältets beskrivning i kFields. Namnet finns alltid där; ett okänt namn ger det första fältet.
const FieldDef& fieldDef(std::string_view name) {
    for (const FieldDef& f : kFields) {
        if (name == f.name) return f;
    }
    return kFields[0];
}

// Ett tal ur raden som attributet name, med fältets bredd och decimaler ur kFields.
Json numberField(const poletable::PoleRow& row, int column, std::string_view name) {
    const FieldDef& f = fieldDef(name);
    return numberAttr(row, column, f.decimals, f.width);
}

// Featuren för en stolpe: id rad-<id>, punkten [E, N] och attributen.
Json featureJson(const Pole& pole) {
    const poletable::PoleRow& row = pole.data;
    Json attr = Json::object();
    attr["STOLPNR"] = textAttr(row.pole, static_cast<std::size_t>(fieldDef("STOLPNR").width));
    attr["RAD"] = pole.row;
    attr["STATUS"] = statusText(pole.status);
    attr["Z_MARK"] = numberField(row, poletable::kHeight, "Z_MARK");
    attr["Z_FAS2"] = numberField(row, poletable::kZFas2, "Z_FAS2");
    attr["SPANN"] = numberField(row, poletable::kSpan, "SPANN");
    if (pole.breakGon && std::isfinite(*pole.breakGon)) {
        attr["BRYTV"] = std::round(*pole.breakGon * 100.0) / 100.0;
    } else {
        attr["BRYTV"] = nullptr;
    }
    attr["AH"] = numberField(row, poletable::kAh, "AH");
    attr["AV1"] = numberField(row, poletable::kAv, "AV1");
    attr["AV2"] = numberField(row, poletable::kAv2, "AV2");
    attr["AV3"] = numberField(row, poletable::kAv3, "AV3");
    attr["LKL"] = textAttr(row.lkl, static_cast<std::size_t>(fieldDef("LKL").width));

    Json coordinates = Json::array();
    coordinates.push_back(pole.east);
    coordinates.push_back(pole.north);
    Json geometry = Json::object();
    geometry["type"] = "Point";
    geometry["coordinates"] = std::move(coordinates);

    Json feature = Json::object();
    feature["id"] = "rad-" + std::to_string(pole.rowId);
    feature["geometry"] = std::move(geometry);
    feature["attributes"] = std::move(attr);
    return feature;
}

// Utseendet för en punkt (cirkel 2 mm med svart kontur), en linje och en ofylld yta i färgen fill.
Json paintJson(const char* fill) {
    Json outline = Json::object();
    outline["color"] = "#000000";
    outline["widthRatio"] = 0.1;
    Json point = Json::object();
    point["symbol"] = "builtin:circle";
    point["size"] = 2.0;
    point["unit"] = "mm";
    point["fill"] = fill;
    point["outline"] = std::move(outline);
    Json line = Json::object();
    line["color"] = fill;
    line["widthMm"] = 0.5;
    line["dash"] = Json::array();
    line["dashOffsetMm"] = 0.0;
    Json polygon = Json::object();
    polygon["enabled"] = false;
    polygon["color"] = "#80808060";
    Json paint = Json::object();
    paint["point"] = std::move(point);
    paint["line"] = std::move(line);
    paint["polygonFill"] = std::move(polygon);
    return paint;
}

// En kategori i stilen: värdet i STATUS, förklaringen och utseendet.
Json categoryJson(const char* value, const char* fill) {
    Json v = Json::object();
    v["type"] = "string";
    v["value"] = value;
    Json c = Json::object();
    c["value"] = std::move(v);
    c["legend"] = value;
    c["paint"] = paintJson(fill);
    return c;
}

} // namespace

std::string truncateUtf8(const std::string& text, std::size_t maxBytes) {
    if (text.size() <= maxBytes) return text;
    std::size_t cut = maxBytes;
    // Backa över fortsättningsbyte (10xxxxxx) så att inget tecken delas.
    while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) --cut;
    return text.substr(0, cut);
}

std::string poleKey(const std::string& prefix) { return prefix + "-stolpar"; }

std::string lineKey(const std::string& prefix) { return prefix + "-ledning"; }

applink::HelloParams helloParams(const std::string& version) {
    applink::HelloParams p;
    p.clientVersion = truncateUtf8(version, 64);
    p.crs = kDefaultCrs;
    return p;
}

std::string layerName(const std::string& projectName) {
    std::string name = "Kalkyl – ";
    if (!projectName.empty()) name += projectName + " – ";
    name += "stolpar";
    if (name.size() <= kMaxNameBytes) return name;
    // Det som kapas är projektnamnet: bygg om med ett kortare namn.
    const std::string head = "Kalkyl – ";
    const std::string tail = " – stolpar";
    const std::size_t room = kMaxNameBytes - head.size() - tail.size();
    return head + truncateUtf8(projectName, room) + tail;
}

Json layerStyle() {
    Json categories = Json::array();
    categories.push_back(categoryJson("Ändrad", "#D25A8C"));
    categories.push_back(categoryJson("Ny", "#46AA5A"));
    categories.push_back(categoryJson("Som före", "#808080"));
    categories.push_back(categoryJson("Tvetydig", "#E0A030"));

    Json attribute = Json::object();
    attribute["mode"] = "categorized";
    attribute["expression"] = R"("STATUS")";
    attribute["categories"] = std::move(categories);
    attribute["classes"] = Json::array();
    attribute["ramp"] = Json::array();
    attribute["fallback"] = "base";

    Json label = Json::object();
    label["enabled"] = true;
    label["expression"] = R"("STOLPNR")";
    label["placement"] = "point";
    label["collide"] = true;

    Json paint = Json::object();
    paint["opacity"] = 1.0;
    paint["base"] = paintJson("#808080");
    paint["attribute"] = std::move(attribute);
    paint["label"] = std::move(label);

    Json scale = Json::object();
    scale["min"] = nullptr;
    scale["max"] = nullptr;

    Json style = Json::object();
    style["pmStyle"] = 1;
    style["kind"] = "vector";
    style["scale"] = std::move(scale);
    style["paint"] = std::move(paint);
    return style;
}

Json layerBody(const Selection& sel, const Naming& naming, std::int64_t revision, bool withStyle) {
    Json features = Json::array();
    for (const Pole& pole : sel.poles) features.push_back(featureJson(pole));

    Json body = Json::object();
    body["key"] = poleKey(naming.prefix);
    body["name"] = layerName(naming.projectName);
    body["geometry"] = "point";
    body["z"] = false;
    body["format"] = "shp";
    body["crs"] = naming.crs;
    body["revision"] = revision;
    body["fields"] = fieldsJson();
    body["features"] = std::move(features);
    if (withStyle) body["style"] = layerStyle();
    return body;
}

std::optional<Json> routeBody(const Selection& sel, const Naming& naming, std::int64_t revision,
                              bool updateProfile, std::int64_t voltageId) {
    Json points = Json::array();
    double lastE = 0.0;
    double lastN = 0.0;
    for (const Pole& pole : sel.poles) {
        if (!points.empty() && std::fabs(pole.east - lastE) < 1e-6 && std::fabs(pole.north - lastN) < 1e-6) continue;
        Json p = Json::array();
        p.push_back(pole.east);
        p.push_back(pole.north);
        points.push_back(std::move(p));
        lastE = pole.east;
        lastN = pole.north;
    }
    if (points.size() < 2) return std::nullopt;

    std::string title = "Kalkyl";
    if (!naming.projectName.empty()) title += " – " + naming.projectName;

    Json body = Json::object();
    body["key"] = lineKey(naming.prefix);
    body["kind"] = "overheadLine";
    body["title"] = truncateUtf8(title, kMaxNameBytes);
    body["description"] = "Synkad från Kalkyl: förändrade stolpar ±2 i Stolptabell efter.";
    body["voltageId"] = voltageId;
    body["corridorWidth"] = 0.0;
    body["crs"] = naming.crs;
    body["revision"] = revision;
    body["updateProfile"] = updateProfile;
    body["points"] = std::move(points);
    return body;
}

Json profileBody(const std::string& key) {
    Json sides = Json::array();
    for (double d : {2.0, 4.0, 6.0, 8.0, 10.0, 12.0}) sides.push_back(d);
    Json body = Json::object();
    body["key"] = key;
    body["sideLines"] = std::move(sides);
    return body;
}

Json pointCloudBody(const std::string& key) {
    Json body = Json::object();
    body["key"] = key;
    return body;
}

std::optional<Bbox> parseBbox(const Json& body, const char* key) {
    const Json* list = applink::arrayField(body, key);
    if (list == nullptr || list->size() != 4) return std::nullopt;
    Bbox box{};
    for (std::size_t i = 0; i < 4; ++i) {
        const Json& v = (*list)[i];
        if (!v.is_number()) return std::nullopt;
        box[i] = v.get<double>();
        if (!std::isfinite(box[i])) return std::nullopt;
    }
    return box;
}

Json cameraBody(const Bbox& bbox, int crs) {
    Json box = Json::array();
    for (double v : bbox) box.push_back(v);
    Json fit = Json::object();
    fit["bbox"] = std::move(box);
    Json body = Json::object();
    body["crs"] = crs;
    body["fit"] = std::move(fit);
    body["flat"] = true;
    body["northUp"] = true;
    body["raise"] = false;
    return body;
}

Json showBody(const std::vector<std::string>& layerKeys) {
    Json keys = Json::array();
    for (const std::string& k : layerKeys) keys.push_back(k);
    Json fit = Json::object();
    fit["layers"] = std::move(keys);
    Json body = Json::object();
    body["fit"] = std::move(fit);
    body["raise"] = false;
    return body;
}

double voltageLevel(const std::string& text) {
    // Samma tolkning som Sammanslagningen (clash_input); tomt, ogiltigt eller inte positivt ger förvalet.
    const auto v = tabletext::parseDecimal(text);
    return v && *v > 0.0 ? *v : kDefaultVoltageKv;
}

std::optional<std::int64_t> findVoltageId(const Json& catalogBody, double kv) {
    const Json* list = applink::arrayField(catalogBody, "voltages");
    if (list == nullptr) return std::nullopt;
    // Um motsvarar constructionKv; nominalKv tas bara om ingen post har constructionKv lika med kv.
    for (const char* field : {"constructionKv", "nominalKv"}) {
        for (const Json& entry : *list) {
            const auto level = applink::num(entry, field);
            const auto id = applink::integer(entry, "id");
            if (level && id && std::fabs(*level - kv) < 1e-6) return id;
        }
    }
    return std::nullopt;
}

} // namespace kalkyl::polematesync
