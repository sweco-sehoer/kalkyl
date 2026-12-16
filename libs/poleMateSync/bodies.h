#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "appLink/hello.h"
#include "appLink/json.h"
#include "poleMateSync/selection.h"

// Kropparna som skickas till PoleMate (planen, avsnitt 4): lagret med stil, ledningen, profilen, skuggningen
// och kameran. Allt är rena funktioner som bygger JSON, inom taken i manualen (avsnitt 15).

namespace kalkyl::polematesync {

// Koordinatsystemet som kopplingen använder: SWEREF 99 TM.
inline constexpr int kDefaultCrs = 3006;

// Vad nycklarna och namnen byggs av: nyckelprefixet (till exempel "kalkyl-3f9a12c4"), Kalkyl-projektets namn
// (tomt ger ett namn utan projekt) och koordinatsystemet (EPSG).
struct Naming {
    std::string prefix;
    std::string projectName;
    int crs = kDefaultCrs;
};

// Spänningsnivån (kV) när Sammanslagningen inte har fyllt i någon.
inline constexpr double kDefaultVoltageKv = 420.0;

// Nycklarna för lagret och ledningen: <prefix>-stolpar och <prefix>-ledning.
std::string poleKey(const std::string& prefix);
std::string lineKey(const std::string& prefix);

// Kroppen i hello med Kalkyls version (clientVersion), protokoll 1 och prenumerationen på alla händelser.
applink::HelloParams helloParams(const std::string& version);

// Lagrets namn: "Kalkyl – <Projektnamn> – stolpar", högst 128 byte och kapat på en UTF-8-gräns.
std::string layerName(const std::string& projectName);

// Stildokumentet (avsnitt 4.3): kategorierna efter STATUS i Kalkyls färger, cirkel 2 mm och etiketten STOLPNR.
applink::Json layerStyle();

// layer.sync-kroppen med alla features. Stilen följer bara med när withStyle är sant (lagret skapas).
applink::Json layerBody(const Selection& sel, const Naming& naming, std::int64_t revision, bool withStyle);

// object.sync-kroppen för ledningen: punkterna i tabellens ordning (två i följd på samma läge slås ihop).
// Ger inget värde när det blir färre än två punkter. voltageId är id:t ur catalog.voltages (0 = ingen nivå).
std::optional<applink::Json> routeBody(const Selection& sel, const Naming& naming, std::int64_t revision,
                                       bool updateProfile, std::int64_t voltageId);

// object.profile-kroppen: sidolinjerna 2, 4, 6, 8, 10 och 12 m, och stegintervallet utelämnat.
applink::Json profileBody(const std::string& key);

// object.pointCloud-kroppen: bara nyckeln, så att PoleMates förval gäller.
applink::Json pointCloudBody(const std::string& key);

// En låda [minX, minY, maxX, maxY] i lagrets koordinatsystem.
using Bbox = std::array<double, 4>;

// Läser en låda ur ett fält (lista med fyra tal). Ger inget värde för null, fel längd eller fel typ.
std::optional<Bbox> parseBbox(const applink::Json& body, const char* key);

// camera.set-kroppen för första inpassningen: lådan, platt och norr uppåt, och raise falskt.
applink::Json cameraBody(const Bbox& bbox, int crs);

// camera.set-kroppen för Visa i PoleMate: passa in lagren, raise falskt.
applink::Json showBody(const std::vector<std::string>& layerKeys);

// Spänningsnivån i kV ur Sammanslagningens text (till exempel "245" eller "72.5"). Tom eller ogiltig text ger 420.
double voltageLevel(const std::string& text);

// id:t i catalog.voltages för Sammanslagningens nivå kv, som är systemspänningen Um (420 för ett nät på 400 kV).
// Först söks en post vars constructionKv är lika med kv, sedan en vars nominalKv är det, annars inget värde.
std::optional<std::int64_t> findVoltageId(const applink::Json& catalogBody, double kv);

// Kapar text till högst maxBytes byte på en UTF-8-gräns.
std::string truncateUtf8(const std::string& text, std::size_t maxBytes);

} // namespace kalkyl::polematesync
