#pragma once

#include <optional>
#include <string>
#include <vector>

// Planeraren för ett pass (planen, avsnitt 5.2): vilka steg som ska skickas till PoleMate, utifrån det Kalkyl
// vet sedan förra gången (bokföringen), det Kalkyl vill ha (signaturerna) och det som PoleMate visar just nu
// (layer.list och object.list). En ren funktion, och ett nytt objekt eller steg blir en ny del här.

namespace kalkyl::polematesync {

// Stegen i den ordning de körs i ett pass: ledningen och det som hänger på den först, sedan
// lagret, så att punkterna hamnar överst i PoleMates lagerordning, och sist kameran.
enum class StepKind { Route, Profile, PointCloud, Layer, Camera };

// Ett steg. withStyle gäller Layer (lagret skapas) och updateProfile gäller Route (en befintlig ledning ändras).
struct Step {
    StepKind kind = StepKind::Layer;
    bool withStyle = false;
    bool updateProfile = false;
    bool operator==(const Step&) const = default;
};

// Bokföringen: signaturerna av det som senast skickades, profilens och skuggningens läge (som i
// polemate_object: none, requested, ready, ...) och om kartan redan zoomats.
struct SyncState {
    std::string layerSignature;
    std::string routeSignature;
    std::string profile = "none";
    std::string pointCloud = "none";
    bool zoomed = false;
};

// Det Kalkyl vill ha. Utan routeSignature finns ingen ledning att skicka (färre än två punkter), och
// ledningen lämnas då orörd.
struct Desired {
    std::string layerSignature;
    std::optional<std::string> routeSignature;
};

// Det PoleMate visar för våra nycklar.
struct Facts {
    bool layerExists = false;
    bool routeExists = false;
    bool profilePresent = false;
    bool pointCloudPresent = false;
};

// Stegen för ett pass. Tom lista betyder att allt stämmer. Lagret skickas med stil när det saknas, ledningen med
// updateProfile när en befintlig ändras, profilen när ledningen skapas eller saknar en profil som aldrig begärts,
// skuggningen när profilen finns och punktmolnet saknas, och kameran första gången lagret skickas.
std::vector<Step> planSync(const SyncState& state, const Desired& desired, const Facts& facts);

} // namespace kalkyl::polematesync
