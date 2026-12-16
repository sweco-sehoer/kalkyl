#include "poleMateSync/plan.h"

namespace kalkyl::polematesync {

std::vector<Step> planSync(const SyncState& state, const Desired& desired, const Facts& facts) {
    std::vector<Step> steps;

    // Ledningen och det som hänger på den skickas före lagret, så att punktlagret hamnar
    // överst i PoleMates lagerordning och etiketterna syns ovanpå linjen.
    // Utan två punkter lämnas ledningen orörd.
    if (desired.routeSignature) {
        const bool created = !facts.routeExists;
        if (created) {
            steps.push_back({StepKind::Route, false, false});
        } else if (state.routeSignature != *desired.routeSignature) {
            // PoleMate bygger om en befintlig profil, och en som är begärd men inte klar bygger sig själv.
            const bool rebuild = facts.profilePresent || state.profile == "requested";
            steps.push_back({StepKind::Route, false, rebuild});
        }
        const bool needProfile = created || (!facts.profilePresent && state.profile == "none");
        if (needProfile) {
            steps.push_back({StepKind::Profile, false, false});
        } else if (facts.profilePresent && !facts.pointCloudPresent && state.pointCloud != "requested") {
            steps.push_back({StepKind::PointCloud, false, false});
        }
    }

    // Lagret: det saknas (skapas med stil), eller innehållet har ändrats (utan stil, den är användarens).
    bool layerStep = false;
    if (!facts.layerExists) {
        steps.push_back({StepKind::Layer, true, false});
        layerStep = true;
    } else if (state.layerSignature != desired.layerSignature) {
        steps.push_back({StepKind::Layer, false, false});
        layerStep = true;
    }

    if (layerStep && !state.zoomed) steps.push_back({StepKind::Camera, false, false});
    return steps;
}

} // namespace kalkyl::polematesync
