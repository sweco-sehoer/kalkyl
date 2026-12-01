#pragma once

#include <string>
#include <vector>

#include <glaze/glaze.h>

// Typerna i libs/clashCalc nämns bara här; hela deras definition behövs först i .cpp.
namespace kalkyl::clashcalc {
struct PlannedSpan;
struct SpanCalculation;
} // namespace kalkyl::clashcalc

// Detaljfönstret för ett spann i Sammanslagning: indatat i korthet, resultattabellerna för vänster
// och höger vind (arkets rad 7-18 och FALL 1-8), sammanfattningen fas-topp och fas-fas och
// informationstexten. Modal dialog som bara visar text och inte läser något ur projektet.
// Regionen GlazeBuilder ägs av editorn. Klassen ligger utanför namespace: GlazeBuilder läser
// bara okvalificerade fönsterklasser.
class ClashSpanDialog : public glaze::AppWindow {
#pragma region GlazeBuilder
    // GENERERAD av GlazeBuilder — redigera i GlazeBuilder, inte för hand.
public:
    ClashSpanDialog();

private:
    glaze::Button closeBtn;
    glaze::Panel body;
    glaze::Label titleLbl;
    glaze::Label modeLbl;
    glaze::Label inputLbl;
    glaze::Label leftLbl;
    glaze::ListView leftList;
    glaze::Label rightLbl;
    glaze::ListView rightList;
    glaze::Label phaseTopLbl;
    glaze::Label phasePhaseLbl;
    glaze::Label infoLbl;
    void initializeComponent();
#pragma endregion

public:
    // Spannet och dess beräkning, som visas. Anropas före run(owner). Texterna och tabellraderna
    // byggs direkt, så att inget av argumenten behöver leva kvar efter anropet.
    void setSpan(const kalkyl::clashcalc::PlannedSpan& span, const kalkyl::clashcalc::SpanCalculation& calc);

private:
    // Domen för en sammanfattningsrad: ingen, godkänd eller inte godkänd (styr textfärgen).
    enum class Verdict { None, Ok, NotOk };

    // En rad i sammanfattningen: texten och domen.
    struct SummaryLine {
        std::string text;
        Verdict verdict = Verdict::None;
    };

    // Startlogik: lägger in rubriken, texterna och tabellerna som setSpan byggde.
    void onLoad(glaze::Widget* sender, glaze::EventArgs& e);

    // Färgar en sammanfattningsrad efter domen (grön, röd eller vanlig text).
    static void paintSummary(glaze::Label& label, const SummaryLine& line);

    // Texterna och raderna som setSpan byggde (tomma tills setSpan körts).
    std::string title_;
    std::string mode_;
    std::string input_;
    std::string info_;
    SummaryLine phaseTop_;
    SummaryLine phasePhase_;
    std::vector<std::vector<std::string>> leftRows_;
    std::vector<std::vector<std::string>> rightRows_;
};
