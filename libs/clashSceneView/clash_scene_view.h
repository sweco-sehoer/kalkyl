#pragma once
#include <glaze/glaze.h>

#include <array>
#include <string>
#include <vector>

#include "clashSceneView/clash_scene.h"

namespace kalkyl::clashsceneview {

// Spannet i 3D som en egen GlazeUI-widget: en glaze::Canvas med kamerans gränser och gester, lagren
// Mark, Stolpar, Alla linbågar, Linor, Minsta avstånd, Pekad och Etiketter, och axlarna i en del-vy.
// Widgeten ritar en Scene och räknar ingenting själv.
class ClashSceneView : public glaze::Canvas {
public:
    ClashSceneView();                              // bakgrund, lager, gester, kamerans gränser, axlar

    // Byter scenen. false: hela spannet i bild, true: kameran står kvar.
    void setScene(Scene scene, bool keepCamera);
    const Scene& scene() const;

    // Glider kameran till läget, och ramar in hela spannet (zoomToBox).
    void showCamera(const SceneCamera& camera, int ms = 250);
    void showAll();
    void setOrthographic(bool on);

    // Texten för det som ligger under punkten (ritytans lokala px), och gör linan under punkten vit.
    std::string infoAt(glaze::Point local) const;
    void highlightAt(glaze::Point local);

    // Tooltipen är samma text som infoAt.
    glaze::TrText toolTipAt(const glaze::Ctx& c, float x, float y) const override;

private:
    int lineAt(glaze::Point local) const;

    Scene scene_;
    int picked_ = -1;                              // scenens linje som är vit, eller -1
    std::array<std::vector<int>, 8> shapeLine_;    // per lager: formens plats -> scenens linje, eller -1
};

} // namespace kalkyl::clashsceneview
