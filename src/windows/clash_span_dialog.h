#pragma once

#include <memory>
#include <string>
#include <vector>

#include <glaze/glaze.h>

#include "clashCalc/clash_calc.h"
#include "clashCalc/clash_input.h"
#include "clashGeometryView/clash_geometry_view.h"
#include "clashReportSheet/clash_report_sheet.h"
#include "clashSceneView/clash_scene.h"
#include "clashSceneView/clash_scene_view.h"

// Detaljfönstret för ett spann i Sammanslagning med två flikar. Redovisning visar samma sak som
// Excel-utskriften (indata, resultattabellerna för vänster och höger vind, sammanfattningarna
// och stolpgeometrin). 3D visar spannet i rymden med alla lastfall och linor, för att kunna
// kontrollera beräkningen. Modal dialog som bara visar och inte läser något ur projektet.
// Regionen GlazeBuilder ägs av editorn. Klassen ligger utanför namespace: GlazeBuilder läser
// bara okvalificerade fönsterklasser.
class ClashSpanDialog : public glaze::AppWindow {
#pragma region GlazeBuilder
    // GENERERAD av GlazeBuilder — redigera i GlazeBuilder, inte för hand.
public:
    ClashSpanDialog();

private:
    glaze::Button closeBtn;
    glaze::TabControl flikar;
    glaze::TabPage redovisningSida;
    glaze::TabPage scenSida;
    kalkyl::clashreportsheet::ClashReportSheet indataBlad;
    kalkyl::clashreportsheet::ClashReportSheet resultatBlad;
    kalkyl::clashgeometryview::ClashGeometryView geo1View;
    kalkyl::clashgeometryview::ClashGeometryView geo2View;
    glaze::Label omLbl;
    glaze::Panel scenVerktyg;
    glaze::Label visaLbl;
    glaze::Dropdown visaDrop;
    glaze::Dropdown stadiumDrop;
    glaze::Dropdown vindDrop;
    glaze::Dropdown lastfallDrop;
    glaze::Checkbox ovrigaChk;
    glaze::Checkbox ortoChk;
    glaze::Button helaBtn;
    glaze::Button langsBtn;
    glaze::Button sidanBtn;
    glaze::Button uppifranBtn;
    glaze::Button fasToppBtn;
    glaze::Button fasFasBtn;
    glaze::Label fas1Lbl;
    glaze::Label fas1Txt;
    glaze::Label fas2Lbl;
    glaze::Label fas2Txt;
    glaze::Label fas3Lbl;
    glaze::Label fas3Txt;
    glaze::Label top1Lbl;
    glaze::Label top1Txt;
    glaze::Label top2Lbl;
    glaze::Label top2Txt;
    glaze::Label minLbl;
    glaze::Label minTxt;
    glaze::Label scenInfo;
    kalkyl::clashsceneview::ClashSceneView scen;
    void initializeComponent();
#pragma endregion

public:
    // Spannet, dess beräkning och projektets namn (rubrikraden i redovisningen), som visas.
    // Anropas före run(owner). Bladen och ritningarna byggs direkt; scenen byggs när fliken 3D
    // visas första gången, så att ritytan har sin storlek.
    void setSpan(const kalkyl::clashcalc::PlannedSpan& span, const kalkyl::clashcalc::SpanCalculation& calc,
                 const std::string& projectName);

private:
    // Startlogik: rubrik, text om beräkningen, rullistornas poster och ritningarnas palett.
    void onLoad(glaze::Widget* sender, glaze::EventArgs& e);

    // Flikbytet: första gången fliken 3D visas byggs scenen (efter att layouten är klar).
    void flikarChanged(glaze::Widget* sender, glaze::ChangeArgs& e);

    // Ett val i någon av rutorna i 3D: vyn, stadiet, vinden, lastfallet eller Övriga linor.
    // Scenen byggs om och kameran står kvar.
    void sceneChoiceChanged(glaze::Widget* sender, glaze::ChangeArgs& e);

    // Ortografisk: växlar mellan perspektiv och ortografisk projektion.
    void ortoChkChanged(glaze::Widget* sender, glaze::ChangeArgs& e);

    // En kameraknapp: Hela spannet, Längs spannet, Från sidan, Uppifrån, Fas–topp och Fas–fas.
    void presetClicked(glaze::Widget* sender, glaze::ClickArgs& e);

    // Musen över scenen: linan under pekaren blir vit och raden under vyn säger vilken den är.
    void scenMouseMove(glaze::Widget* sender, glaze::CanvasMouseArgs& e);

    // Bygger scenen ur valen i rutorna. keepCamera false ramar in hela spannet.
    void rebuildScene(bool keepCamera);

    // Läser valen i rutorna till ett SceneChoice.
    kalkyl::clashsceneview::SceneChoice choiceFromControls() const;

    // Tänder och släcker rutorna efter vyn: stadium och vind i Alla lastfall och Ett lastfall,
    // Lastfall bara i Ett lastfall, Övriga linor utom i Alla lastfall, och vyerna och
    // kameraknapparna för minsta avstånd bara när spannet har en topplina.
    void updateSceneControls();

    // Lägger in raden under vyn: bildtexten och, när pekaren står på något, dess text.
    void showSceneInfo(const std::string& hover);

    // Spannet, beräkningen och texten som setSpan tog emot (tomma tills setSpan körts).
    kalkyl::clashcalc::PlannedSpan span_;
    kalkyl::clashcalc::SpanCalculation calc_;
    std::string title_;
    std::string aboutText_;
    // Sant när spannet har ett resultat och en scen kan byggas.
    bool hasResult_ = false;
    // Sant när scenen byggts första gången.
    bool sceneBuilt_ = false;
    // Sant medan koden själv ändrar rutorna, så att deras händelser inte bygger om scenen.
    bool filling_ = false;
    // Vyerna i visaDrop i ordning (fas–topp saknas utan topplina).
    std::vector<kalkyl::clashsceneview::SceneView> views_;
    // Bildtexten från den senast byggda scenen.
    std::string caption_;
    // Spärr för postade anrop: de hoppas över när fönstret hunnit försvinna.
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
};
