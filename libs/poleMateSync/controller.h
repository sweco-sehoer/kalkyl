#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "appLink/envelope.h"
#include "appLink/hello.h"
#include "appLink/json.h"
#include "appLink/requester.h"
#include "poleMateSync/bodies.h"
#include "poleMateSync/plan.h"
#include "poleMateSync/selection.h"
#include "poleMateSync/status.h"
#include "poleTable/pole_table.h"
#include "projectdb/project_data.h"

// Controller avgör när Kalkyl ska synka mot PoleMate och kör passet (planen, avsnitt 2.3, 5): verifiering med
// layer.list och object.list, lagret, ledningen, profilen, skuggningen och kameran, ett steg i taget. Allt är
// ren logik över en Requester med injicerad klocka, utan egen timer och utan GUI. Fönstret anropar tick() när
// nextDue() har passerats och sparar bokföringen när onStateChanged anropas. Allt körs i en och samma tråd.

namespace kalkyl::polematesync {

using TimePoint = std::chrono::steady_clock::time_point;

// Det synken bygger på: Stolptabell före och efter, Kalkyl-projektets namn och Sammanslagningens spänningsnivå
// (texten som den sparas, till exempel "245", tom ger 420 kV).
struct Inputs {
    std::vector<poletable::PoleRow> before;
    std::vector<poletable::PoleRow> after;
    std::string projectName;
    std::string voltageKv;
};

// Det Controller hämtar utifrån, så att tester kan byta det. Tomma funktioner får förvalen: steady_clock,
// platform::nowUtcIso, klockslaget ur platform::localTimeText, ett slumpat nyckelprefix och ingen logg.
struct Environment {
    std::function<TimePoint()> now;
    std::function<std::string()> utcNow;                              // ISO 8601 UTC
    std::function<std::string(const std::string&)> localClock;        // UTC-tid till "14:32"
    std::function<std::string()> newPrefix;                           // "kalkyl-3f9a12c4"
    std::function<void(const std::string&)> log;
};

// En hämtad höjd: radens id i Stolptabell efter och Koordinat Z mark som kanonisk decimaltext med exakt tre
// decimaler ("47.512"), avrundad halvt bort från noll.
struct GroundHeight {
    std::int64_t rowId = 0;
    std::string zText;
};

// Höjden som decimaltext med tre decimaler, halvt bort från noll. Noll får aldrig minustecken.
std::string groundText(double z);

// En stolpe på linjen som höjden hämtas för: radens id i Stolptabell efter och läget (E, N).
struct GroundPole {
    std::int64_t rowId = 0;
    double east = 0.0;
    double north = 0.0;
};

// Parar stolparna med raderna i centerLine ur ett object.getProfile-svar: raden vars x och y ligger
// närmast stolpens E och N, inom 0,01 m. Saknas en sådan rad, eller är z null, hoppas stolpen över.
std::vector<GroundHeight> pairGroundHeights(const applink::Json& profile, const std::vector<GroundPole>& poles);

class Controller {
public:
    // Tiden efter den senaste ändringen innan ett pass startar.
    static constexpr std::chrono::milliseconds kDebounce{1500};

    explicit Controller(applink::Requester& requester, Environment env = Environment());
    ~Controller();
    Controller(const Controller&) = delete;
    Controller& operator=(const Controller&) = delete;

    // Kalkyl-projektet byts (eller stängs med tomt svar): kopplingen ur projektfilen och om projektet är skrivbart.
    // Pågående pass avbryts och indata glöms. Anropa setInputs efteråt.
    void setLink(std::optional<projectdb::PoleMateLink> link, bool writable);

    // Indata för det öppna projektet, utan väntetid: ett pass startar vid nästa tick när allt är på plats.
    void setInputs(Inputs inputs);

    // Stolpar, projektnamn eller spänningsnivå har ändrats och sparats. Passet startar när kDebounce gått efter
    // den senaste ändringen, och ändras indata under ett pass körs ett nytt pass efteråt.
    void polesChanged(Inputs inputs);

    // Förbindelsen: hello är besvarat, och förbindelsen har fallit eller kan inte användas (texten visas).
    void connected(const applink::HelloInfo& info);
    void disconnected(const std::string& reason);

    // En händelse från PoleMate (Link::onEvent).
    void event(const applink::Event& event);

    // Koppla till PoleMate-projektet poleMateName (som view().poleMateProject). Ger sant när kopplingen gjordes.
    // Skriver kopplingen med LinkWrite::Modified och startar en full synk.
    bool link(const std::string& poleMateName);

    // Koppla från. Objekten i PoleMate lämnas kvar. Anropar onUnlinked.
    void unlink();

    // Synka nu, utan väntetid. Ger falskt när det inte går just nu (annat projekt, Bara titta, ingen kontakt).
    bool syncNow();

    // Visa i PoleMate: kameran passas in på lagret, utan att fönstret lyfts.
    void show();

    // Startar ett pass om väntetiden har gått. Anropas när nextDue() har passerats.
    void tick();

    // När tick() ska anropas nästa gång. Tomt svar när inget väntar eller ett pass pågår.
    std::optional<TimePoint> nextDue() const;

    // Radernas id i urvalet som PoleMates ledning har just nu (det senaste passet där ledningens signatur stämde
    // eller där object.sync lyckades). Tomt när det inte går att hämta: ingen kontakt, annat projekt, inte
    // kopplat eller ledningen saknas.
    std::vector<std::int64_t> groundRowIds() const;

    // Begär Koordinat Z mark ur ledningens profil för raderna i rowIds som finns i groundRowIds(). Ger falskt, och
    // skickar inget, när view().canFetchGround är falskt eller inget id ligger på linjen. Svaret går till
    // onGroundHeights(heights, false). Hämtningen går vid sidan av passen och ändrar inte bokföringen.
    bool fetchGround(std::vector<std::int64_t> rowIds);

    // Läget just nu, och kopplingen med bokföringen som Controller håller.
    View view() const;
    const std::optional<projectdb::PoleMateLink>& currentLink() const { return link_; }

    // Läget har ändrats. Anropas bara när något i vyn är nytt.
    std::function<void(const View&)> onView;
    // Kopplingen eller bokföringen ska sparas i projektet. Anropas inte när projektet är skrivskyddat. Modified
    // gäller bara Koppla, och synkens bokföring är Quiet.
    std::function<void(const projectdb::PoleMateLink&, projectdb::LinkWrite)> onStateChanged;
    // Kopplingen togs bort med Koppla från.
    std::function<void()> onUnlinked;
    // nextDue() kan ha ändrats, så fönstret ska starta om sin en-gångs-timer.
    std::function<void()> onDueChanged;
    // Höjder hämtade ur profilen (automatic är sant när de hämtades av sig själva efter object.profileReady). Anropas
    // vid ett lyckat svar, också med tom lista. Ett fel loggas och ger inget anrop.
    std::function<void(const std::vector<GroundHeight>&, bool automatic)> onGroundHeights;

private:
    struct Pass;

    bool canSync() const;
    bool nameMatches() const;
    void requestPass(std::chrono::milliseconds delay);
    void resetPass();
    void startPass();
    void loadCatalog(const std::shared_ptr<Pass>& pass);
    void loadFacts(const std::shared_ptr<Pass>& pass);
    void planPass(const std::shared_ptr<Pass>& pass);
    void runNext(const std::shared_ptr<Pass>& pass);
    void advance(const std::shared_ptr<Pass>& pass);
    void runLayer(const std::shared_ptr<Pass>& pass);
    void runRoute(const std::shared_ptr<Pass>& pass, const Step& step);
    void runProfile(const std::shared_ptr<Pass>& pass);
    void runPointCloud(const std::shared_ptr<Pass>& pass);
    void runCamera(const std::shared_ptr<Pass>& pass);
    void hardFailure(const std::shared_ptr<Pass>& pass, const applink::Response& response);
    void stop(const std::shared_ptr<Pass>& pass, const std::string& problem);
    void finishOk(const std::shared_ptr<Pass>& pass);
    applink::Done bind(const std::shared_ptr<Pass>& pass,
                       std::function<void(const std::shared_ptr<Pass>&, const applink::Response&)> fn);
    projectdb::PoleMateObject& object(const std::string& role);
    void save(projectdb::LinkWrite how);
    void log(const std::string& text) const;
    void notify();
    void requestGround(const std::vector<GroundPole>& poles, bool automatic);
    void fetchGroundAutomatically();
    std::vector<GroundPole> polesOf(const Selection& sel) const;

    applink::Requester& req_;
    Environment env_;
    bool connected_ = false;
    std::string downReason_;
    applink::ProjectInfo project_;
    std::optional<projectdb::PoleMateLink> link_;
    bool writable_ = true;
    std::optional<Inputs> inputs_;
    std::vector<GroundPole> groundPoles_;   // urvalet som ledningen i PoleMate har
    std::optional<applink::Json> catalog_;
    std::string problem_;
    std::string syncedAt_;
    std::optional<TimePoint> due_;
    bool running_ = false;
    bool dirty_ = false;
    std::shared_ptr<Pass> pass_;
    View lastView_;
    std::optional<TimePoint> lastDue_;
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
};

} // namespace kalkyl::polematesync
