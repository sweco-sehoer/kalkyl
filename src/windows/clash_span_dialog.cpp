#include "clash_span_dialog.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "clashCalc/clash_calc.h"
#include "clashCalc/clash_input.h"
#include "clashReportSheet/clash_report.h"
#include "tableText/table_text.h"

namespace {

namespace cc = kalkyl::clashcalc;
namespace cs = kalkyl::clashsceneview;
namespace gv = kalkyl::clashgeometryview;

// Tal med decimalkomma och det antal decimaler som visas.
std::string num(double value, int decimals)
{
    return kalkyl::tabletext::formatDecimal(value, decimals);
}

// En punkt i ritningens form ur ett avstånd från FAS2 (x åt höger, z uppåt).
gv::Point pointOf(const cc::Offset& offset)
{
    return gv::Point{offset.xM, offset.zM};
}

// Ritningens geometri för stolpen ur beräkningens indata: infästningarna relativt FAS2, kedjan
// per fas (inte vid spänn) och topplinehållaren när en topplina finns, och delledarna ur
// faskonfigurationen med de gemensamma avstånden.
gv::PoleGeometry geometryOf(const cc::PoleInput& pole, const cc::Settings& settings, bool hasTop)
{
    gv::PoleGeometry g;
    g.phase1 = pointOf(pole.phase1);
    g.phase3 = pointOf(pole.phase3);
    if (pole.top1)
        g.top1 = pointOf(*pole.top1);
    if (pole.top2)
        g.top2 = pointOf(*pole.top2);
    g.tension = pole.chain == cc::Chain::Tension;
    if (!g.tension) {
        for (std::size_t i = 0; i < 3; ++i)
            g.chainLengthM[i] = pole.chainLengthM[i];
    }
    if (hasTop && !g.tension)
        g.holderLengthM = pole.topHolderLengthM;
    if (settings.bundle == cc::Bundle::Duplex) {
        g.bundleCount = 2;
        g.bundleHorizontalM = settings.bundleHorizontalM;
    } else if (settings.bundle == cc::Bundle::Triplex) {
        g.bundleCount = 3;
        g.bundleHorizontalM = settings.bundleHorizontalM;
        g.bundleVerticalM = settings.bundleVerticalM;
    }
    return g;
}

// Texten Om beräkningen: läget, konstanterna, kedjans vindbredd och toleransen (läget Ny),
// anmärkningarna och informationstexten.
std::string aboutTextOf(const cc::PlannedSpan& span, const cc::SpanInput& in)
{
    const std::string nl(1, char{10});
    const bool excel = in.settings.mode == cc::CalcMode::Excel;
    std::string text = excel ? "Läge Excel: räknar som arket." : "Läge Ny: rättar felen i Excel-arket.";
    text += nl + "Konstanter: vindtryck 500 N/m² vid referenshöjden 25 m och 6 N/m³ över den, istjocklek 18 mm,"
        " isdensitet 917,4 kg/m³, g " + num(in.settings.gravity, 2) + " m/s², Gq 1, Gc 0,5, Cc 1, minsta islast 20 N/m,"
        " transponeringslastfall 101-G, π " + (excel ? num(in.settings.pi, 4) : std::string("exakt")) + ".";
    if (!excel) {
        text += nl + "Kedjans vindbredd " + num(cc::kChainWindWidthM, 2) + " m. Toleransen för minsta avståndet "
            + num(cc::kExactToleranceM * 1000.0, 3) + " mm.";
    }
    for (const auto& note : span.notes)
        text += nl + "Anmärkning: " + note;
    if (excel) {
        text += nl + "Spannen är uppdelade i 20 punkter som tillämpas för att mäta minsta avstånd mellan två linbågar."
                     " I vissa fall kan det verkliga minsta avståndet mellan linbågarna vara mindre än vad som redovisas här.";
    } else {
        text += nl + "Minsta avståndet är exakt mellan linbågarna, inom 0,001 mm.";
    }
    text += nl + "I tabellerna står Case 1 först och Case 2 efter | när det räknades. För fas–fas och topp–topp är"
                 " rubrikens topp och fas parets första och andra lina.";
    return text;
}

// Postar ett anrop till UI-tråden som hoppas över om fönstret hunnit försvinna.
void postIfAlive(const std::shared_ptr<bool>& alive, std::function<void()> fn)
{
    std::weak_ptr<bool> weak = alive;
    glaze::app().post([weak, fn = std::move(fn)] {
        if (weak.lock())
            fn();
    });
}

} // namespace

// Bygger fönstrets bladen, ritningarna och texten ur spannet och dess beräkning. Det som visas
// kopieras hit, så att anroparen inte behöver låta spannet leva kvar. Utan resultat visas
// orsakerna i texten längst ned och 3D har inget att visa.
void ClashSpanDialog::setSpan(const kalkyl::clashcalc::PlannedSpan& span, const kalkyl::clashcalc::SpanCalculation& calc,
                              const std::string& projectName)
{
    span_ = span;
    calc_ = calc;
    title_ = "Spann " + span.label;
    hasResult_ = calc.result && span.input;
    sceneBuilt_ = false;

    if (!hasResult_) {
        aboutText_ = "Spannet har inget resultat.";
        for (const auto& issue : calc.issues)
            aboutText_ += std::string(1, char{10}) + issue.message;
        for (const auto& reason : span.reasons)
            aboutText_ += std::string(1, char{10}) + reason;
        return;
    }

    const auto& in = *span.input;
    const auto& result = *calc.result;
    namespace crs = kalkyl::clashreportsheet;
    indataBlad.setReport(crs::buildInputReport(span, result, projectName));
    resultatBlad.setReport(crs::buildResultReport(span, result));

    const bool hasTop = in.top1.has_value() || in.top2.has_value();
    geo1View.setGeometry(geometryOf(in.pole1, in.settings, hasTop));
    geo1View.setTitle(crs::poleTag(in.pole1.label, "Stp "));
    geo2View.setGeometry(geometryOf(in.pole2, in.settings, hasTop));
    geo2View.setTitle(crs::poleTag(in.pole2.label, "Stp "));

    aboutText_ = aboutTextOf(span, in);
}

// Startlogik, körs när fönstret laddas (aldrig i konstruktorn): rubrik, texten om beräkningen
// och rullistornas poster. Fliken 3D byggs först när den visas.
void ClashSpanDialog::onLoad(glaze::Widget*, glaze::EventArgs&)
{
    setTitle(title_.empty() ? std::string("Spann") : title_);
    omLbl.setText(aboutText_);

    filling_ = true;
    views_.clear();
    std::vector<std::string> views;
    views_.push_back(cs::SceneView::AllCases);
    views.push_back("Alla lastfall");
    if (hasResult_ && calc_.result->phaseTop) {
        views_.push_back(cs::SceneView::PhaseTop);
        views.push_back("Minsta avstånd fas–topp");
    }
    views_.push_back(cs::SceneView::PhasePhase);
    views.push_back("Minsta avstånd fas–fas");
    views_.push_back(cs::SceneView::LoadCase);
    views.push_back("Ett lastfall");
    visaDrop.setItems(std::move(views));
    visaDrop.setSelectedIndex(0);

    std::vector<std::string> cases;
    for (int n = 1; n <= cc::kCaseCount; ++n)
        cases.push_back(cc::caseName(n));
    lastfallDrop.setItems(std::move(cases));
    const int firstCase = hasResult_ ? cs::loadCaseChoice(*calc_.result).caseNo : 7;
    lastfallDrop.setSelectedIndex(std::clamp(firstCase, 1, cc::kCaseCount) - 1);
    filling_ = false;

    updateSceneControls();
    if (!hasResult_) {
        scenInfo.setText("Spannet har inget resultat att visa i 3D.");
        flikar.setSelectedIndex(0);
    }
}

// Flikbytet: första gången fliken 3D visas byggs scenen, i pump-svansen så att layouten och
// ritytans storlek är klara och hela spannet ryms i bild.
void ClashSpanDialog::flikarChanged(glaze::Widget*, glaze::ChangeArgs&)
{
    if (!hasResult_ || sceneBuilt_ || flikar.selectedIndex() != flikar.pageIndex(scenSida))
        return;
    sceneBuilt_ = true;
    postIfAlive(alive_, [this] { rebuildScene(false); });
}

// Ett val i rutorna i 3D. Väljs Ett lastfall tas stadium, vind och lastfall ur det minsta avstånd
// som har minst marginal. Därefter tänds rutorna efter vyn och scenen byggs om med kameran kvar.
void ClashSpanDialog::sceneChoiceChanged(glaze::Widget* sender, glaze::ChangeArgs&)
{
    if (filling_ || !hasResult_)
        return;
    if (sender == &visaDrop) {
        const int index = visaDrop.selectedIndex();
        if (index >= 0 && static_cast<std::size_t>(index) < views_.size() && views_[static_cast<std::size_t>(index)] == cs::SceneView::LoadCase) {
            const cs::SceneChoice pick = cs::loadCaseChoice(*calc_.result);
            filling_ = true;
            stadiumDrop.setSelectedIndex(pick.stage ? (*pick.stage == cc::Stage::Ei ? 1 : 2) : 0);
            vindDrop.setSelectedIndex(pick.wind ? (*pick.wind == cc::Wind::Left ? 1 : 2) : 0);
            lastfallDrop.setSelectedIndex(std::clamp(pick.caseNo, 1, cc::kCaseCount) - 1);
            filling_ = false;
        }
    }
    updateSceneControls();
    if (sceneBuilt_)
        rebuildScene(true);
}

// Ortografisk: växlar projektionen. Kameran står kvar.
void ClashSpanDialog::ortoChkChanged(glaze::Widget*, glaze::ChangeArgs&)
{
    scen.setOrthographic(ortoChk.isChecked());
}

// En kameraknapp: kameran glider till läget. Fas–topp och Fas–fas saknar läge när spannet inte
// har det minsta avståndet, och då gör knappen ingenting.
void ClashSpanDialog::presetClicked(glaze::Widget* sender, glaze::ClickArgs&)
{
    if (!hasResult_ || !sceneBuilt_)
        return;
    cs::ScenePreset preset = cs::ScenePreset::Overview;
    if (sender == &langsBtn)
        preset = cs::ScenePreset::AlongSpan;
    else if (sender == &sidanBtn)
        preset = cs::ScenePreset::Side;
    else if (sender == &uppifranBtn)
        preset = cs::ScenePreset::Top;
    else if (sender == &fasToppBtn)
        preset = cs::ScenePreset::PhaseTop;
    else if (sender == &fasFasBtn)
        preset = cs::ScenePreset::PhasePhase;
    const auto camera = cs::sceneCamera(scen.scene(), *calc_.result, *span_.input, preset);
    if (camera)
        scen.showCamera(*camera);
}

// Musen över scenen: utan tryck blir linan under pekaren vit och raden under vyn säger vilken
// den är. Under ett drag (vrida, flytta) ändras ingenting.
void ClashSpanDialog::scenMouseMove(glaze::Widget*, glaze::CanvasMouseArgs& e)
{
    if (!sceneBuilt_ || e.button != gfx::MouseButton::None)
        return;
    scen.highlightAt(e.local);
    showSceneInfo(scen.infoAt(e.local));
}

// Bygger scenen ur valen i rutorna och lägger in den. keepCamera false ramar in hela spannet.
void ClashSpanDialog::rebuildScene(bool keepCamera)
{
    if (!hasResult_)
        return;
    cs::Scene scene = cs::buildScene(*span_.input, *calc_.result, span_.info ? &*span_.info : nullptr,
                                     choiceFromControls());
    caption_ = scene.caption;
    scen.setScene(std::move(scene), keepCamera);
    showSceneInfo("");
}

// Läser valen i rutorna till ett SceneChoice: vyn ur visaDrop, stadium och vind (tomt = båda),
// lastfallet och Övriga linor.
cs::SceneChoice ClashSpanDialog::choiceFromControls() const
{
    cs::SceneChoice choice;
    const int view = visaDrop.selectedIndex();
    if (view >= 0 && static_cast<std::size_t>(view) < views_.size())
        choice.view = views_[static_cast<std::size_t>(view)];
    const int stage = stadiumDrop.selectedIndex();
    if (stage == 1)
        choice.stage = cc::Stage::Ei;
    else if (stage == 2)
        choice.stage = cc::Stage::Ep;
    const int wind = vindDrop.selectedIndex();
    if (wind == 1)
        choice.wind = cc::Wind::Left;
    else if (wind == 2)
        choice.wind = cc::Wind::Right;
    choice.caseNo = std::max(lastfallDrop.selectedIndex(), 0) + 1;
    choice.otherWires = ovrigaChk.isChecked();
    return choice;
}

// Tänder och släcker rutorna efter vyn. Stadium och vind gäller i Alla lastfall och Ett lastfall,
// Lastfall bara i Ett lastfall och Övriga linor i de tre sista vyerna. Kameraknapparna för
// minsta avstånd är tända bara när spannet har en topplina (fas–fas finns alltid).
void ClashSpanDialog::updateSceneControls()
{
    const int index = visaDrop.selectedIndex();
    cs::SceneView view = cs::SceneView::AllCases;
    if (index >= 0 && static_cast<std::size_t>(index) < views_.size())
        view = views_[static_cast<std::size_t>(index)];
    const bool all = view == cs::SceneView::AllCases;
    const bool one = view == cs::SceneView::LoadCase;

    const auto setEnabled = [](glaze::Widget& widget, bool on) {
        if (on)
            widget.enable();
        else
            widget.disable();
    };
    setEnabled(stadiumDrop, all || one);
    setEnabled(vindDrop, all || one);
    setEnabled(lastfallDrop, one);
    setEnabled(ovrigaChk, !all);

    const bool result = hasResult_;
    setEnabled(helaBtn, result);
    setEnabled(langsBtn, result);
    setEnabled(sidanBtn, result);
    setEnabled(uppifranBtn, result);
    setEnabled(fasToppBtn, result && calc_.result->phaseTop.has_value());
    setEnabled(fasFasBtn, result);
    setEnabled(ortoChk, result);
}

// Lägger in raden under vyn: bildtexten och, när pekaren står på en lina, kedja eller ett minsta
// avstånd, dess text på en rad för sig. Texten byts bara när den ändrats.
// (hover är texten för det pekaren står på, tom när den inte står på något.)
void ClashSpanDialog::showSceneInfo(const std::string& hover)
{
    std::string text = caption_;
    if (!hover.empty())
        text += std::string(1, char{10}) + hover;
    if (scenInfo.text() != text)
        scenInfo.setText(text);
}
