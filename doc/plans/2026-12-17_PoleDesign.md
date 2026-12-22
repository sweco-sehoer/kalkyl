# PoleMate-synk steg 2: PoleDesign

Plan 2026-12-17. Bygger på steg 1 (`doc/plans/archive/2026-12-16_PoleMate_synk.md`) och PoleDesigns manual `doc/APPLINK_POLEDESIGN.md`.
Planen godkändes och sparades 2026-12-18. TODO.md har punkten som ⏸️ tills planen är avstämd mot de nya manualerna.
Föreslagen version är 0.12.0, men användaren beslutar.

**Väntar (användaren 2026-12-17):** PoleDesign och PoleMate får snart en uppdatering med nya manualer. Planen sparas nu,
men implementeringen startar inte. När de nya manualerna har kommit stäms planen av mot dem och uppdateras (särskilt 4.2 `cable`,
4.8 linhöjd per fas och topplina, och spännstolparna), och först därefter startar fas 1.

## Context

Steg 1 (0.11.0) lägger ut de förändrade stolparna ±2 som punktlager och en luftledning med profil i PoleMate.
PoleMate 3.14.2 har nu modulen PoleDesign genom AppLink (`doc/APPLINK_POLEDESIGN.md`, `doc/APPLINK_MANUAL.md` avsnitt 17).
Steg 2 skickar fackverkstyper med längdklasser (B1 ur `ref/B1`), stolparna med kedjor (fria eller låsta), linorna med mallnummer
och lokala islastmallar till PoleDesign, startar beräkningen och läser tillbaka Ah, Av och linhöjderna, så att Kalkyl får korrekta
värden ur PoleDesign. Användaren kan ändra längdklass och stolpens läge i PoleDesign, och det läses tillbaka; allt annat äger Kalkyl.

## 0. Regler för agenterna (ordagrant i varje agents uppdrag)

1. **Bara syntetiska data.** Öppna, läs eller kopiera aldrig användarens .kalkyl-filer, system.db under %LOCALAPPDATA% eller filer på skrivbordet eller i Dokument. Läs bara repots filer och `ref/`.
2. **Bara sökvägar inom C:/Users/sehoer/Source/Kalkyl** (build/_deps/glazeui-src räknas dit). GlazeUI ändras inte.
3. **Hook-kroken** stoppar två bakvända snedstreck i rad, ett bakvänt snedstreck följt av en bokstav efter skiljetecken eller blanksteg och före citattecken eller slut, och en annan enhetsbokstav än C följd av kolon. Därför: råa strängliteraler R"(...)" (också JSON i tester), `char{10}` eller `kNl` för radbrytning, snedstreck framåt i sökvägar, aldrig en ensam versal följd av kolon i text (skriv "Agent A –").
4. **Ingen git commit.** Versionen höjs bara när användaren säger till.
5. **Egna filer och eget byggträd.** Varje agent äger filerna i avsnitt 6 och rör inga andra. Byggträdet:
   `cmake -S C:/Users/sehoer/Source/Kalkyl -B C:/Users/sehoer/Source/Kalkyl/build-<paket> -G Ninja -DCMAKE_BUILD_TYPE=Debug -DKALKYL_TESTS=ON -DFETCHCONTENT_SOURCE_DIR_GLAZEUI=C:/Users/sehoer/Source/Kalkyl/build/_deps/glazeui-src -DFETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON=C:/Users/sehoer/Source/Kalkyl/build/_deps/nlohmann_json-src`
   - Bygg bara dina mål (`--target`) och kör bara dina tester (`ctest -R`). Radera byggträdet efteråt.
   - Huvudkatalogen build/ rörs aldrig. Högst 4 implementeringsagenter (Sonnet) samtidigt.
6. **Redigering** med Edit/Write, aldrig skript.
7. **Kommentarer** 2–5 rader per funktion, klass eller logisk del. Ingen historik.
8. **Migrering enligt rotens CLAUDE.md:** nytt steg sist i `libs/<databas>/dev_migration.h`, migreringstest från föregående steg, inga data förloras, committade steg ändras aldrig.
9. **"(kontrolleras)"** betyder att uppgiften inte är verifierad i källan. Kontrollera innan du bygger på den, och säg till samordnaren om den inte stämmer.

## 1. Sammanfattning och omfattning

Kalkyl skickar det ändrade området (Förändrade ±2, samma stolpar som steg 1:s ledning) till PoleDesign som en sträcka med fackverksstolpar, kedjor och linor. Sedan startar Kalkyl beräkningen och hämtar Ah, Av Fas1–3, linhöjderna och topplinans Av till de celler där användaren valt "Hämta från PoleDesign". LKL och stolpens läge som användaren ändrat i PoleDesign läses tillbaka. Allt annat skrivs över vid nästa synk.

**Linan styr inte synken.** Kalkyl skickar mallnumret (`templateNo`). PoleDesign använder linan bara till det som räknas fram ur mallen (σ0, is- och köldmallen, krafterna). Ah, Av i stakningsmallen och linhöjderna beror bara på mallnumret och geometrin. Sträckan synkas därför alltid, och en lina som saknas i PoleDesigns katalog byts mot den närmaste och nämns bara som en rad i tooltipen. PoleDesign kommer att göra `cable` valfritt; då tas linvalet bort.

### 1.1 Med

- **Systemdb steg 2:** registret med fackverkstyper (startdata B1) och kedjeregistret (börjar tomt).
- **Två dialoger:** Inställningar > Stolptyper… och Kedjor…
- **Projectdb steg 16:** projektets kopior av använda typer och kedjor, fyra kolumner i Stolptabell efter, källflaggorna för Ah, Av Fas1–3, linhöjderna och topplinans Av, och bokföringen av PoleDesign-synken.
- **appLink:** mottagaren (`to`), svarstidsgränsen för modulanrop, `Event::from`, modulfelen och `modulesReady`.
- **poleMateSync:** de rena funktionerna (kroppar, linval, sektioner, läsning tillbaka, resultat) och `DesignSync` under `Controller`.
- **Snabbmenyerna:** "Hämta från PoleDesign" i Stolptabell efter och i Linhöjder, med synkglyfen.

### 1.2 Inte med

- Mesh, trästolpar och `applink.latticeTypes.remove`. Kalkyl tar aldrig bort, som i steg 1.
- `clearanceM`, krafterna (`forces`) och kedjeurval i `applink.calculate`.
- Ny flik, Sammanslagningen och Stolptabell före.
- Användarens egna stolpar i PoleDesign (`pdg-<n>`) tas inte över; de försvinner vid nästa synk.
- Stolpar utanför urvalet ±2.
- "Synka namn mot PoleDesign…" i Lindata (struket av användaren 2026-12-17).
- Linhöjd per fas och per topplina: PoleDesign ger i dag en höjd per lina (medel över faserna). Användaren ordnar det i PoleDesign; då delas värdena upp i `mapResults` (💡 i TODO.md).

### 1.3 Flödet i korthet

1. Användaren väljer Stolptyp och Kedja i Stolptabell efter, och vid behov Topplinehållare och Utslag.
2. Steg 1-passet synkar ledningen, profilen och lagret som i dag.
3. Slutar passet utan fel och har minst en stolpe i urvalet Stolptyp eller Kedja, kör `DesignSync`: förmågorna, `applink.catalog`, `applink.latticeTypes.sync`, `object.get`, `applink.route.sync`, `applink.calculate`.
4. `calculated` med ok ger `applink.results`, och värdena skrivs i de flaggade cellerna.
5. `changed` med en främmande revision, eller `conflict`, ger `applink.route.get`. LKL och läge skrivs i Stolptabell efter som en vanlig ändring.

## 2. Arkitektur

### 2.1 Beroenden

- Nytt bibliotek `libs/latticeType` (`kalkyl_latticetype`, `kalkyl::latticetype`), beror bara på `conductor` och standardbiblioteket.
- Nya pilar: `systemdb` → `latticeType`, `projectdb` → `latticeType`, `poleMateSync` → `latticeType` och `conductor` (PUBLIC).
- `appLink` beror fortfarande bara på `glaze_ipc` och nlohmann. `poleGrid` och `lineHeightSheet` får inga nya beroenden (texterna kommer färdiga i `PoleLooks` och `CellLook`).

### 2.2 libs/latticeType (ny)

Filer: `CMakeLists.txt`, `lattice_type.h/.cpp`, `chain_type.h/.cpp`, `length_class.h/.cpp`, `design_basis.h`, `CLAUDE.md`.

```cpp
namespace kalkyl::latticetype {
enum class Role { Phase, Earth };                                   // "phase", "earth"
enum class KalkylRole { None, Fas1, Fas2, Fas3, Topp1, Topp2 };
enum class Origin { User, Seed, SeedModified };                     // bara registret
struct LengthClass { std::string name; int mm = 0; bool operator==(const LengthClass&) const = default; };
struct Attachment {
    std::string id; int group = 1; int position = 0;                // position 0, 1 eller 2
    Role role = Role::Phase; KalkylRole kalkyl = KalkylRole::None;
    double x = 0, y = 0, z = 0;                                     // m relativt origo
    bool operator==(const Attachment&) const = default;
};
using Segment = std::array<double, 6>;                              // x1 y1 z1 x2 y2 z2
struct LatticeType {
    std::int64_t id = 0; Origin origin = Origin::User;
    std::string name; int foundationMm = 0;
    std::vector<LengthClass> classes;                               // minst en, den första är förval
    std::vector<Attachment> attachments;
    std::vector<Segment> lines;                                     // linjebild, valfri
    std::vector<Segment> ruk;
};
bool sameContent(const LatticeType& a, const LatticeType& b);       // allt utom id och origin, namn NOCASE
std::vector<std::string> validateLatticeType(const LatticeType& t); // tom = giltig
std::string kalkylRoleText(KalkylRole r);                           // "FAS1" ... "TOPP2", "" för None
std::optional<KalkylRole> parseKalkylRole(std::string_view text);
// Fästena för en roll i typens ordning: ett på position 0 eller två på 1 och 2.
std::vector<const Attachment*> attachmentsFor(const LatticeType& t, KalkylRole r);
}
```

`validateLatticeType` ger texter som börjar med "Typen ”B1”: " och kontrollerar: namnet (inte tomt, slutar inte på " kedja" eller " mesh"); längdklasserna (minst en, unika namn som inte är tomma, mm > 0); fundamentet ≥ 0; fästena (unika id som inte är tomma, group ≥ 1, position 0–2, en lingrupp har bara position 0 eller både 1 och 2); att alla tal är ändliga; att FAS1–3 finns en gång på position 0 eller en gång på 1 och 2, i samma grupp och med rollen phase; att TOPP1 och TOPP2 (valfria) har rollen earth och var sin grupp skild från fasernas.

`chain_type.h`:

```cpp
enum class ChainKind { Suspension, Tension, Holder };               // "suspension", "tension", "holder"
inline constexpr double kMaxHolderLengthM = 0.2;
struct ChainType { std::int64_t id = 0; std::string name; ChainKind kind = ChainKind::Suspension;
                   double lengthM = 0; double massKg = 0; };
bool sameContent(const ChainType& a, const ChainType& b);
std::vector<std::string> validateChain(const ChainType& c);        // namn, tal >= 0, hållare <= 0,2 m
std::string chainKindText(ChainKind k);                             // "Hängkedja", "Spännkedja", "Topplinehållare"
```

`length_class.h` (beslut 2):

```cpp
// "365", "LKL365", "lkl 365", " LKL 365 " -> "365". ASCII-blanksteg och prefixet LKL (utan hänsyn till versaler) tas bort.
std::string classKey(std::string_view text);
// Klassen som skickas för Kalkyls LKL-text. Tom text: typens första klass. "255/262": alla delar måste finnas
// i typen, och den med störst mm väljs. issue = "LKL 255 finns inte i stolptypen ”B1”." när en del saknas.
struct PickedClass { std::string name; int mm = 0; std::string issue; };
PickedClass pickLengthClass(std::string_view lkl, const LatticeType& type);
// "LKL273" -> "273". Ett namn utan prefixet LKL lämnas som det är.
std::string lklFromClassName(std::string_view className);
```

`design_basis.h`, bara typer (Agent D fyller dem i projectdb, Agent E läser dem i poleMateSync, så de kan arbeta parallellt):

```cpp
struct WireBasis {
    std::string word;                                  // "faslinan", "topplina vänster", "topplina höger"
    std::optional<conductor::Conductor> conductor;     // projektets kopia; bara underlag för linvalet (4.2)
    std::optional<double> templateNo;                  // stakningsmallen på raden "… linberäkning efter"
    std::optional<double> anM;                         // aₙ som linberäkningen använder; tomt = PoleDesign räknar
    std::optional<double> sigma0MPa;                   // uppspänningen ur Dokumentation; tomt = null
    std::string issue;                                 // bara när templateNo saknas; tom = går att skicka
};
struct LocalIceBasis {
    std::int64_t rowA = 0, rowB = 0;                   // radernas id, rowA < rowB
    std::string label;                                 // "ST0102–ST0103"
    std::optional<double> templateNo; std::string issue;
};
struct DesignBasis {
    std::vector<LatticeType> types;                    // projektets kopior
    std::vector<ChainType> chains;
    WireBasis phase;
    std::optional<WireBasis> top1, top2;               // tomma utan topplina; top2 = top1 vid Samma
    int conductorsPerPhase = 1;                        // Konfiguration Singel/Duplex/Triplex
    std::optional<double> spacingMm;                   // clash_settings.bundle_h_m · 1000
    std::vector<LocalIceBasis> localIce;               // automatiska Lokal islast-beräkningar
};
```

### 2.3 libs/appLink

```cpp
// requester.h
struct RequestOptions {
    std::string to = "host";                           // "host" eller "module:<id>"
    std::chrono::milliseconds timeout{0};              // 0 = ingen gräns; modulanrop 75 s
};
virtual void request(std::string op, Json body, Done done, RequestOptions options = {}) = 0;
inline constexpr std::chrono::milliseconds kModuleTimeout{75000};
// envelope.h
std::string requestText(std::int64_t id, const std::string& op, const Json& body, const std::string& to = "host");
struct Event { std::string name; std::string from; std::int64_t seq; Json body; };   // from tom för värden
// hello.h
struct ProjectInfo { /* som i dag */ bool modulesReady = false; };
bool hasCapability(const HelloInfo& info, std::string_view name);
```

- **`RequestTable`:** `Entry` och `Link::Held` får `to` och `std::optional<TimePoint> deadline` (räknas från första sändningen). `takeDue` avslutar en fråga vars tid gått ut med det lokala felet `timeout` ("PoleMate svarade inte inom 75 s."). `nextDue` tar med tidsgränsen. Omsändning efter busy behåller `to` och tidsgränsen.
- **`classify`:** `recipient_unavailable` → `Missing`, `module_error` → `Fatal`, lokalt `timeout` → `Retry`. `details.code` och `details.reason` läses ur `ErrorInfo::details`.
- **`parseEvent`** läser `from`. `parseProject` läser `modulesReady` i `project.info`, hello-svarets `project` och `project.changed`.
- **Prenumerationen:** `HelloParams.subscribe` ändras inte. `polematesync::helloParams` lägger till `"module:com.polemate.poledesign/*"`.
- **Fakes:** Agent B ändrar bara signaturen i `FakeRequester` (`tests/polematesync_test.cpp`) och `PoleMateRequester` (`src/windows/main_window.h/.cpp`), så att allt bygger.

### 2.4 libs/poleTable, libs/autoMode, libs/lineHeight

`pole_table.h`:

```cpp
inline constexpr int kLatticeType = 12;   // Stolptyp (text)
inline constexpr int kChain = 13;         // Kedja (text)
inline constexpr int kHolder = 14;        // Topplinehållare (text)
inline constexpr int kSwing = 15;         // Utslag (°), tal
inline constexpr int kDesignEnd = 16;
bool isDesignField(int column);           // 12-15: redigerbara fält som aldrig jämförs med före
// PoleRow får:
std::string latticeType, chain, holder, swingDeg;
bool ahDesign = false, avDesign = false, av2Design = false, av3Design = false;  // hämtad från PoleDesign
```

- **`kFieldCount` och kBreakAngle är kvar 11.** `compareAfter`, `restoreFromBefore` och `RowCompare` rör inte de nya fälten: ett val av Stolptyp gör inte raden Ändrad, och urvalet ±2 växer inte.
- **Med 12–15:** `field`, `acceptField`, `displayText`, `copyText`, `columnName`, `applyEdits`, `isEmptyRow`, `firstInvalidColumn`.
- **Värdena:** text trimmas. Utslag är kanonisk decimaltext inom −60 ≤ v ≤ 60 (förslag).
- **`afterColumns()`** får kolumnerna sist, efter LKL: "Stolptyp", "Kedja", "Topplinehållare", "Utslag (°)".
- **Flaggorna:** `applyEdits` nollar `ahDesign` vid `kAh`, `avDesign` vid `kAv` osv. Flaggorna är inga fält och följer `zMarkPoleMate`-mönstret.

`auto_mode.h`:

```cpp
// Fyller tomma Koordinat Z mark, Ah, Av, Av Fas2 och Av Fas3 i efter ur före (beforeField), med parningen i
// compareAfter. Z mark får zMarkPoleMate = false som i dag. Ah och Av behåller sin design-flagga, så att en
// cell som väntar på PoleDesign har före-värdet tills nästa beräkning.
void fillEmptyFromBefore(const std::vector<poletable::PoleRow>& before, std::vector<poletable::PoleRow>& after);
```

`fillEmptyHeights` står kvar. `PoleGrid::save` byter till `fillEmptyFromBefore`: en tömd Ah eller Av blir före-värdet (beslut 9).

`line_height.h`:

```cpp
struct SpanHeights { std::string outer, middle, top; bool outerDesign = false, middleDesign = false, topDesign = false; };
struct StoredHeights { std::map<SpanKey, SpanHeights> spans; std::map<std::int64_t, std::string> topAv;
                       std::set<std::int64_t> topAvDesign; };
enum class Mark { None, Sum, Sync, Design };   // Design = synkglyfen, tooltip "Hämtad från PoleDesign"
```

`keptHeights` behåller flaggorna. Ett spann eller en rad är tom först när både värdena och flaggorna saknas.

### 2.5 libs/projectdb

Ny fil `project_design.cpp`; deklarationerna i `project_data.h`:

```cpp
struct DesignRegistry { std::vector<latticetype::LatticeType> types; std::vector<latticetype::ChainType> chains; };
core::Result<std::vector<latticetype::LatticeType>> projectLatticeTypes(ProjectDb& p);   // efter namn
core::Result<std::vector<latticetype::ChainType>> projectChains(ProjectDb& p);
// Som i dag, och i samma transaktion: ett namn i Stolptyp, Kedja eller Topplinehållare som saknas i projektet
// kopieras ur registry (NOCASE) och skrivs med kopians versaler; kopior som ingen rad använder tas bort;
// okända namn sparas som de står (fönstret markerar dem); pruneDesignPoles.
core::Result<void> setPoles(ProjectDb& p, Stage stage, const std::vector<poletable::PoleRow>& rows,
                            const DesignRegistry* registry = nullptr);
core::Result<void> refreshProjectLatticeType(ProjectDb& p, const latticetype::LatticeType& fresh); // NotFound, Invalid
core::Result<void> refreshProjectChain(ProjectDb& p, const latticetype::ChainType& fresh);
// fromDesign sätter källflaggan, false gör värdet manuellt. Tom text med fromDesign = true behåller raden.
core::Result<void> setSpanHeight(ProjectDb& p, const lineheight::SpanKey& span, lineheight::Part part,
                                 const std::string& value, bool fromDesign = false);
core::Result<void> setTopAv(ProjectDb& p, std::int64_t row, const std::string& value, bool fromDesign = false);
// Resultatens linhöjder: skriver bara celler som redan är flaggade, i EN transaktion. Svarar med antalet ändrade.
struct DesignHeight { lineheight::SpanKey span; lineheight::Part part; std::string value; };
struct DesignTopAv { std::int64_t row = 0; std::string value; };
core::Result<int> setDesignHeights(ProjectDb& p, const std::vector<DesignHeight>& spans,
                                   const std::vector<DesignTopAv>& topAv);
// Underlaget för synken (4.5): kopiorna, linorna, konfigurationen och Lokal islast. Fel: Sql.
core::Result<latticetype::DesignBasis> designBasis(ProjectDb& p);
// Bokföringen
struct PoleMateObject { /* som i dag */ std::optional<std::int64_t> designRevision; };
struct DesignPoleState { std::int64_t rowId = 0; std::string lengthClass; std::optional<double> sectionM; };
struct PoleMateLink { /* som i dag */ std::vector<DesignPoleState> designPoles; };
```

- `poles(p, After)` och `setPoles` läser och skriver de fyra textkolumnerna och de fyra källflaggorna.
- `setPoleMateLink` och `clearPoleMateLink` skriver och tömmer `polemate_design_pole` i samma transaktion.
- `lineHeights` läser flaggorna.

### 2.6 libs/systemdb

```cpp
core::Result<std::vector<latticetype::LatticeType>> latticeTypes();          // sort_order, id
core::Result<void> saveLatticeTypes(const std::vector<latticetype::LatticeType>& upserts,
                                    const std::vector<std::int64_t>& removals);  // EN transaktion
core::Result<void> restoreSeedLatticeTypes();                                 // AlreadyExists vid namnkrock
core::Result<std::vector<latticetype::ChainType>> chainTypes();
core::Result<void> saveChainTypes(const std::vector<latticetype::ChainType>& upserts,
                                  const std::vector<std::int64_t>& removals);
```

- **Sparningen:** validering med `validateLatticeType`/`validateChain`; NOCASE-unika namn som trimmas; ny typ får `max(sort_order) + 10`; ändrad startdatarad får `user_modified`; borttagen startdatarad skrivs i `lattice_type_seed_removed`.
- **Återställningen** i en transaktion: raden med seed_key 'B1' tas bort (barnraderna följer med via CASCADE), `lattice_type_seed_removed` töms, `kLatticeSeedV2` körs igen. En egen typ med namnet B1 ger `AlreadyExists`, och ingenting ändras. Projekten pekar på namnet, så B1:s nya id gör inget.

### 2.7 libs/poleMateSync

Nya filer:

- **`cable_match.h/.cpp`** (synkens linval, 4.2). **En liten ren funktion på ett ställe**, utan bokföring och utan att något annat beror på den, så att den kan tas bort när PoleDesign gör `cable` valfritt:
  ```cpp
  struct CatalogCable { std::string name; double areaMm2 = 0, diameterMm = 0, weightNPerM = 0; };
  std::string normalizedCableName(std::string_view name);   // ASCII-gemener, utan ASCII-blanksteg och U+00A0
  enum class CableBasis { Name, Nearest, First, None };
  struct CableChoice { std::string name; CableBasis basis = CableBasis::None; std::string note; };
  // Namnet utan hänsyn till versaler och blanksteg, annars närmast på area, diameter och vikt, annars katalogens
  // första lina. note = "PoleDesign: linan ”X” finns inte, ”Y” används" när basis inte är Name. None = tom katalog.
  CableChoice chooseCable(std::string_view kalkylName, const std::optional<conductor::Conductor>& c,
                          const std::vector<CatalogCable>& catalog);
  ```
  Avståndet är |ΔA|/A + |ΔD|/D + |Δq|/q över katalogposter med positiva tal. Lika avstånd avgörs av katalogens ordning.
- **`sections.h/.cpp`:** `ObjectGeometry {points, sections}` och `parseObjectGeometry(Json)` ur svaret på `object.get`; `pairSections(selection, geometry)` (närmaste punkt inom 0,01 m, en post per stolpe); `pointAtSection(geometry, sectionM)` (linjär interpolering längs punkterna, tre decimaler).
- **`design_bodies.h/.cpp`:** `latticeTypeJson(type)`; `designSignature(json)` (`fnv1a64Hex` över `dumpJson`); `buildRoute(basis, selection, sectionM, catalog, objectKey)` → `DesignRoute {Json body; std::vector<std::string> issues; std::vector<std::string> notes; std::vector<RoutePole> poles; std::vector<RouteLine> lines}` (4.4–4.5); `routeSignature(body)` utan `baseRevision`.
- **`design_results.h/.cpp`:** `parseRouteGet(Json)` och `readBack(route, sent, geometry, after)` → `std::vector<ReadBackRow>` (4.9); `parseResults(Json)` och `mapResults(results, route)` → `DesignResults` (4.8).
- **`design_sync.h/.cpp`:** klassen `DesignSync`, som ägs av `Controller`. Samma `Requester&`, `Environment` och `bind`/`alive_`-spärr som Controller. Eget tillstånd: katalogen, den väntande beräkningen, de egna revisionerna och de senaste resultaten.

`Controller` får:

```cpp
struct Inputs { /* som i dag */ std::optional<latticetype::DesignBasis> design; };
struct ReadBackRow { std::int64_t rowId = 0; std::optional<std::string> lkl, north, east; };
struct DesignResults {
    std::int64_t revision = 0;
    struct Pole { std::int64_t rowId = 0; std::optional<std::string> ah; std::array<std::optional<std::string>, 3> av;
                  std::optional<std::string> topAv; };
    struct Span { std::int64_t rowA = 0, rowB = 0; std::optional<std::string> phase, top; };
    std::vector<Pole> poles; std::vector<Span> spans;
};
std::function<void(const std::vector<ReadBackRow>&)> onReadBack;        // fönstret skriver, Modified
std::function<void(const DesignResults&)> onDesignResults;               // fönstret skriver flaggade celler
const std::optional<DesignResults>& lastDesignResults() const;
```

- **`View`** får `designText` (tom när PoleDesign inte används, annars rader skilda med `char{10}`), `designBusy` och `canFetchDesign` (Linked, projektet skrivbart, PoleDesign i bruk, fasen inte Problem).
- **`makeView`:** tooltipen är steg 1:s text, en radbrytning och `designText`. Ikonen visar Busy medan `designBusy` gäller. Ett PoleDesign-fel ger aldrig Problem (beslut 10).
- **`helloParams`** får `module:com.polemate.poledesign/*`.
- **Steg 1:s kod** (`planSync`, verifieringen mot `object.list`) hoppar över rollerna `design_route` och `design_type` (kontrolleras i plan.cpp och controller.cpp).

### 2.8 libs/poleGrid och libs/lineHeightSheet

**PoleGrid:**
- `PoleGridHost` får `std::vector<std::string> designChoices(int column)`.
- `PoleLooks` får `std::vector<std::array<std::string, 4>> designNotes` med tooltips per rad för kolumnerna 12–15, t.ex. "Stolptypen finns inte i Stolptyper", "Skiljer sig från registret", "LKL 255 finns inte i stolptypen ”B1”".
- Adaptern: `isInput` blir `f < kFieldCount || isDesignField(f)`; `setReadOnly` ger `Editor::Choice` för 12–14 (listan från värden) och `Editor::Text` för kSwing (Choice kontrolleras i GlazeUI MANUAL); `cellLook` hanterar 12–15 före den tidiga returen och ger `fromPoleMate`-glyfen med tooltipen "Hämtad från PoleDesign" för flaggade Ah, Av, Av Fas2 och Av Fas3.
- `changeRows(std::function<bool(std::vector<poletable::PoleRow>&)>)` sparar som en vanlig redigering när något ändrats. `changeHeights` står kvar som omslag.
- `selectedFields()` ger de markerade kolumnerna som är fält.

**LineHeightSheet:**
- `rightDown` gör cellen under pekaren aktuell och sparar `contextCell()` (`InputRef`).
- Fönstret använder `onContextMenu` om Panel har den (kontrolleras i glazeui-src); annars får bladet `std::function<void(const InputRef&, glaze::Point)> onCellMenu`.
- `Mark::Design` ritas med `glaze::drawnIcon("PoleMateOk", 16, glaze::IconStyle::Auto)`. glaze-render ritar `StockIcon::Image`.

### 2.9 Fönstren

- **`LatticeTypeDialog` (ny, Stolptyper…):** till vänster listan med typerna och Lägg till, Kopiera, Ta bort och Återställ startdata…; till höger Namn och Fundament (mm) och fyra tabeller med `SheetGrid`: Längdklasser (Namn, mm), Fästen (Id, Lingrupp, Position, Roll Fas/Topp, Kalkyl tom/FAS1/FAS2/FAS3/TOPP1/TOPP2, x, y, z), Linjebild (sex tal), RUK (sex tal). OK och Avbryt; allt buffras till OK och sparas med `saveLatticeTypes`; `onClosing` frågar som ConductorDialog.
- **`ChainDialog` (ny, Kedjor…):** en tabell med Namn, Slag (Hängkedja/Spännkedja/Topplinehållare), Längd (m), Vikt (kg); Lägg till, Ta bort, OK och Avbryt; sparas med `saveChainTypes`.
- **MainWindow:**
  - Menyposterna Stolptyper… och Kedjor… efter Lindata…
  - Fyra nya kolumner i `efterGrid` (13 → 17). `designRegistry_` läses ur systemdb.
  - `addDesignMenuItem` ("Hämta från PoleDesign") och "Uppdatera stolptypen/kedjan ”X” från registret".
  - `designReadBack`, `designResultsFetched` och snabbmenyn på `linBlad`.
  - Nya tillfällen för `notifyPoleMate`: ändringar i Dokumentationens lin-, uppspännings-, normalspanns-, konfigurations- och linberäkningsrader, i Lokal islast, i faskonfigurationens avstånd och i en uppdaterad kopia.

## 3. Lagring och migrering

### 3.1 systemdb steg 2 (user_version 1 → 2), ny `libs/systemdb/dev_migration.h`

```sql
-- Fackverkstyperna. seed_key 'B1' för startdatan, NULL för egna. Namnen NOCASE-unika.
CREATE TABLE IF NOT EXISTS lattice_type (
    id            INTEGER PRIMARY KEY AUTOINCREMENT,
    name          TEXT    NOT NULL COLLATE NOCASE UNIQUE,
    foundation_mm INTEGER NOT NULL DEFAULT 0 CHECK (foundation_mm >= 0),
    sort_order    INTEGER NOT NULL DEFAULT 0,
    seed_key      TEXT    UNIQUE,
    user_modified INTEGER NOT NULL DEFAULT 0 CHECK (user_modified IN (0, 1))
);
CREATE TABLE IF NOT EXISTS lattice_class (
    type_id  INTEGER NOT NULL REFERENCES lattice_type(id) ON DELETE CASCADE,
    position INTEGER NOT NULL CHECK (position >= 0),
    name     TEXT    NOT NULL,
    mm       INTEGER NOT NULL CHECK (mm > 0),
    PRIMARY KEY (type_id, position)
) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS lattice_attachment (
    type_id     INTEGER NOT NULL REFERENCES lattice_type(id) ON DELETE CASCADE,
    position    INTEGER NOT NULL CHECK (position >= 0),
    att_id      TEXT    NOT NULL,
    line_group  INTEGER NOT NULL CHECK (line_group >= 1),
    line_pos    INTEGER NOT NULL DEFAULT 0 CHECK (line_pos IN (0, 1, 2)),
    role        TEXT    NOT NULL CHECK (role IN ('phase', 'earth')),
    kalkyl_role TEXT    NOT NULL DEFAULT '' CHECK (kalkyl_role IN ('', 'FAS1', 'FAS2', 'FAS3', 'TOPP1', 'TOPP2')),
    x_m REAL NOT NULL, y_m REAL NOT NULL, z_m REAL NOT NULL,
    PRIMARY KEY (type_id, position)
) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS lattice_line (
    type_id  INTEGER NOT NULL REFERENCES lattice_type(id) ON DELETE CASCADE,
    kind     TEXT    NOT NULL CHECK (kind IN ('line', 'ruk')),
    position INTEGER NOT NULL CHECK (position >= 0),
    x1 REAL NOT NULL, y1 REAL NOT NULL, z1 REAL NOT NULL,
    x2 REAL NOT NULL, y2 REAL NOT NULL, z2 REAL NOT NULL,
    PRIMARY KEY (type_id, kind, position)
) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS lattice_type_seed_removed (
    seed_key TEXT PRIMARY KEY
) WITHOUT ROWID;
-- Kedjorna. En topplinehållare är högst 0,2 m.
CREATE TABLE IF NOT EXISTS chain_type (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    name       TEXT    NOT NULL COLLATE NOCASE UNIQUE,
    kind       TEXT    NOT NULL CHECK (kind IN ('suspension', 'tension', 'holder')),
    length_m   REAL    NOT NULL CHECK (length_m >= 0),
    mass_kg    REAL    NOT NULL CHECK (mass_kg >= 0),
    sort_order INTEGER NOT NULL DEFAULT 0,
    CHECK (kind <> 'holder' OR length_m <= 0.2)
);
```

- **Startdatan** i nya `lattice_seed_v2.h` som `kLatticeSeedV2`, ändras aldrig efter första taggen: `INSERT INTO lattice_type (name, foundation_mm, sort_order, seed_key) VALUES ('B1', 0, 10, 'B1');` och barnrader som pekar på `(SELECT id FROM lattice_type WHERE seed_key = 'B1')`. Innehållet är exakt det i 4.3: 24 klasser, 5 fästen med kalkyl_role FAS1–TOPP2, 14 linjer och 1 RUK.
- **Steg 2** är `dev::kStep2` + `kLatticeSeedV2`. Tabellerna blir 5 + 6 = 11 (`kExpectedTables`, `kExpectedTableCount`).
- **Främmande nycklar:** att `PRAGMA foreign_keys=ON` gäller i systemdb kontrolleras. Annars tar sparningen bort barnraderna själv.

### 3.2 projectdb steg 16 (user_version 15 → 16), `dev::kStep16`

```sql
CREATE TABLE IF NOT EXISTS project_lattice_type (
    id            INTEGER PRIMARY KEY AUTOINCREMENT,
    name          TEXT    NOT NULL COLLATE NOCASE UNIQUE,
    foundation_mm INTEGER NOT NULL DEFAULT 0 CHECK (foundation_mm >= 0)
);
CREATE TABLE IF NOT EXISTS project_lattice_class (
    type_id  INTEGER NOT NULL REFERENCES project_lattice_type(id) ON DELETE CASCADE,
    position INTEGER NOT NULL CHECK (position >= 0),
    name     TEXT    NOT NULL,
    mm       INTEGER NOT NULL CHECK (mm > 0),
    PRIMARY KEY (type_id, position)
) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS project_lattice_attachment (
    type_id     INTEGER NOT NULL REFERENCES project_lattice_type(id) ON DELETE CASCADE,
    position    INTEGER NOT NULL CHECK (position >= 0),
    att_id      TEXT    NOT NULL,
    line_group  INTEGER NOT NULL CHECK (line_group >= 1),
    line_pos    INTEGER NOT NULL DEFAULT 0 CHECK (line_pos IN (0, 1, 2)),
    role        TEXT    NOT NULL CHECK (role IN ('phase', 'earth')),
    kalkyl_role TEXT    NOT NULL DEFAULT '' CHECK (kalkyl_role IN ('', 'FAS1', 'FAS2', 'FAS3', 'TOPP1', 'TOPP2')),
    x_m REAL NOT NULL, y_m REAL NOT NULL, z_m REAL NOT NULL,
    PRIMARY KEY (type_id, position)
) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS project_lattice_line (
    type_id  INTEGER NOT NULL REFERENCES project_lattice_type(id) ON DELETE CASCADE,
    kind     TEXT    NOT NULL CHECK (kind IN ('line', 'ruk')),
    position INTEGER NOT NULL CHECK (position >= 0),
    x1 REAL NOT NULL, y1 REAL NOT NULL, z1 REAL NOT NULL,
    x2 REAL NOT NULL, y2 REAL NOT NULL, z2 REAL NOT NULL,
    PRIMARY KEY (type_id, kind, position)
) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS project_chain (
    id       INTEGER PRIMARY KEY AUTOINCREMENT,
    name     TEXT    NOT NULL COLLATE NOCASE UNIQUE,
    kind     TEXT    NOT NULL CHECK (kind IN ('suspension', 'tension', 'holder')),
    length_m REAL    NOT NULL CHECK (length_m >= 0),
    mass_kg  REAL    NOT NULL CHECK (mass_kg >= 0),
    CHECK (kind <> 'holder' OR length_m <= 0.2)
);
-- Det Kalkyl senast skickade (eller tog emot) per stolpe i PoleDesign. Tyst bokföring (LinkWrite::Quiet).
CREATE TABLE IF NOT EXISTS polemate_design_pole (
    row_id       INTEGER PRIMARY KEY CHECK (row_id > 0),
    length_class TEXT    NOT NULL DEFAULT '',
    section_m    REAL
);
ALTER TABLE pole_after ADD COLUMN lattice_type TEXT;
ALTER TABLE pole_after ADD COLUMN chain TEXT;
ALTER TABLE pole_after ADD COLUMN holder TEXT;
ALTER TABLE pole_after ADD COLUMN swing_deg TEXT;
ALTER TABLE pole_after ADD COLUMN ah_source TEXT;
ALTER TABLE pole_after ADD COLUMN av_source TEXT;
ALTER TABLE pole_after ADD COLUMN av2_source TEXT;
ALTER TABLE pole_after ADD COLUMN av3_source TEXT;
ALTER TABLE line_height_span ADD COLUMN outer_source TEXT;
ALTER TABLE line_height_span ADD COLUMN middle_source TEXT;
ALTER TABLE line_height_span ADD COLUMN top_source TEXT;
ALTER TABLE line_height_pole ADD COLUMN top_av_source TEXT;
ALTER TABLE polemate_object ADD COLUMN design_revision INTEGER;
```

- **Källkolumnerna** är 'poledesign' eller NULL (manuellt), utan CHECK, som `z_mark_source` i steg 15.
- **`line_height_pole.top_av`** är NOT NULL. En flaggad rad utan värde skrivs med `top_av = ''`, och `lineHeights` läser '' som tomt (kontrolleras mot `acceptAv`).
- **Bokföringen i `polemate_object`:** `design:<prefix>-ledning` (roll `design_route`) har signaturen för `route.sync`-kroppen och sträckans revision i `design_revision`; `design-type:<namn>` (roll `design_type`) har typens signatur och revision.
- **Schemaversionen:** `kSchemaVersion` 16. Tabellerna blir 25 + 6 = 31 (`kExpectedTablesSql`, `kExpectedTableCount`). Tabellnamnen `line_height_span` och `line_height_pole` kontrolleras mot steg 8.

### 3.3 Prune och tysta skrivningar

- **`pruneDesignPoles`** tar bort rader i `polemate_design_pole` vars row_id saknas i `pole_after` eller hör till en helt tom rad. Den körs med `pruneLineHeights`, `pruneClashPoles` och `pruneClashSpans` i varje skrivning till `pole_after` (`setPoles(After)`, `copyBeforeToAfter`).
- **`copyBeforeToAfter`** ger NULL i de nya kolumnerna. Frågan i fönstret nämner att Stolptyp och Kedja försvinner när någon rad har värden.
- **Oanvända projektkopior** tas bort i `setPoles(After)` och `copyBeforeToAfter`, som `pruneConductors`.
- **Tyst eller ändring:** bokföringen (`polemate_object`, `polemate_design_pole`) skrivs med `LinkWrite::Quiet`. Läsningen bakåt, hämtade resultat, flaggorna och kopiorna är `Modified`.

### 3.4 Migreringstester

- **`systemdb_test`: `testMigrateFromStep1`.** Syntetisk v1-databas med en egen lina och en borttagen startdatalina. Efter migreringen står linorna, `conductor_seed_removed` och inställningarna kvar; 11 tabeller och user_version 2; `latticeTypes()` ger exakt B1 enligt 4.3, `chainTypes()` är tom.
- **`projectdb_test`: `testMigrateFromStep15`.** Syntetisk v15-databas med Stolptabell efter (id, z_mark_source), linhöjder, topAv, `polemate_link` och objekt. Allt står kvar, de nya kolumnerna är NULL, `poles(After)` ger tomma fält och falska flaggor, `poleMateLink` ger tomt `designRevision` och tomt `designPoles`; 31 tabeller och user_version 16.

## 4. Exakt vad som skickas

### 4.1 Nycklar och urval

- **Sträckan** är steg 1:s ledning `<prefix>-ledning`, t.ex. `kalkyl-3f9a12c4-ledning`.
- **Stolparna** är urvalet ur `selectPoles` i tabellens ordning, nyckel `rad-<row_id>` (samma som lagrets feature-id).
- **När PoleDesign används:** när minst en stolpe i urvalet har Stolptyp eller Kedja. Annars är `designText` tom och inget skickas.
- **Kravet:** alla stolpar i urvalet har Stolptyp och Kedja. Annars text och ingen synk (beslut 3).
- **Skrivskyddat projekt:** ingen synk till PoleDesign; texten "PoleDesign synkas inte i ett skrivskyddat projekt" (förslag).

### 4.2 applink.catalog och linan

- **Katalogen** `{"type":"request","id":…,"to":"module:com.polemate.poledesign","op":"applink.catalog","body":{}}` hämtas en gång per förbindelse och efter `modulesReady`.
- **Linvalet** (`chooseCable`): katalogens namn när Kalkyls namn finns där (utan hänsyn till versaler och blanksteg), annars den närmaste på area, diameter och vikt, annars katalogens första lina.
- **Linan stoppar ingenting.** En ersatt lina ger en rad i tooltipen, "PoleDesign: linan ”X” finns inte, ”Y” används". Bara en tom katalog stoppar ("PoleDesign har inga linor i katalogen").
- **Typernas revision:** `latticeTypes[]` i katalogen jämförs med bokföringen.

### 4.3 applink.latticeTypes.sync (B1)

- **Vad:** typer som används i urvalet och vars signatur skiljer sig från `design-type:<namn>`, eller som saknas i katalogen, i ett anrop. Svaret `{types:[{name,revision}]}` skrivs tyst.
- **B1 ur `ref/B1`:** origo på RUK på mittlinjen, fundament 0 (L räknas från mark, användaren: "vi kan inte vara så exakta just nu").
- **Linjebilden** är uppskattad ur ritningen (kontrolleras mot `ref/B1/Stolpe framifrån.png` och `Stolpe sida.png`): tvärregelns fackverk med överram på z = 2,2 vid x = ±4,4, toppspetsarna till z = 3,81, och benen från (±4,4, 0, 0) till fyra fötter ±0,85 m i x och y på fundamentets nivå för förvalsklassen, z = −16,293. Fötterna följer därför fundamentet i alla klasser.

```json
{"types": [{
  "name": "B1",
  "lines": [
    [-9.0, 0.0, 0.0, 9.0, 0.0, 0.0],
    [-9.0, 0.0, 0.0, -4.4, 0.0, 2.2], [-4.4, 0.0, 2.2, 4.4, 0.0, 2.2], [4.4, 0.0, 2.2, 9.0, 0.0, 0.0],
    [-4.4, 0.0, 2.2, -4.4, 0.0, 3.81], [4.4, 0.0, 2.2, 4.4, 0.0, 3.81],
    [-4.4, 0.0, 0.0, -5.25, -0.85, -16.293], [-4.4, 0.0, 0.0, -5.25, 0.85, -16.293],
    [-4.4, 0.0, 0.0, -3.55, -0.85, -16.293], [-4.4, 0.0, 0.0, -3.55, 0.85, -16.293],
    [4.4, 0.0, 0.0, 3.55, -0.85, -16.293], [4.4, 0.0, 0.0, 3.55, 0.85, -16.293],
    [4.4, 0.0, 0.0, 5.25, -0.85, -16.293], [4.4, 0.0, 0.0, 5.25, 0.85, -16.293]
  ],
  "lengthClasses": [
    {"name": "LKL162", "mm": 16293}, {"name": "LKL170", "mm": 17057}, {"name": "LKL178", "mm": 17846},
    {"name": "LKL186", "mm": 18660}, {"name": "LKL195", "mm": 19501}, {"name": "LKL203", "mm": 20370},
    {"name": "LKL212", "mm": 21266}, {"name": "LKL221", "mm": 22192}, {"name": "LKL231", "mm": 23148},
    {"name": "LKL241", "mm": 24136}, {"name": "LKL251", "mm": 25157}, {"name": "LKL262", "mm": 26211},
    {"name": "LKL273", "mm": 27301}, {"name": "LKL284", "mm": 28427}, {"name": "LKL295", "mm": 29589},
    {"name": "LKL307", "mm": 30790}, {"name": "LKL320", "mm": 32029}, {"name": "LKL333", "mm": 33307},
    {"name": "LKL346", "mm": 34628}, {"name": "LKL365", "mm": 36501}, {"name": "LKL376", "mm": 37610},
    {"name": "LKL387", "mm": 38720}, {"name": "LKL398", "mm": 39829}, {"name": "LKL408", "mm": 40938}
  ],
  "foundationHeightMm": 0,
  "ruk": [[-9.0, 0.0, 0.0, 9.0, 0.0, 0.0]],
  "attachments": [
    {"id": "f1", "group": 1, "position": 0, "role": "phase", "x": -9.0, "y": 0.0, "z": 0.0},
    {"id": "f2", "group": 1, "position": 0, "role": "phase", "x": 0.0, "y": 0.0, "z": 0.0},
    {"id": "f3", "group": 1, "position": 0, "role": "phase", "x": 9.0, "y": 0.0, "z": 0.0},
    {"id": "t1", "group": 2, "position": 0, "role": "earth", "x": -4.4, "y": 0.0, "z": 3.81},
    {"id": "t2", "group": 3, "position": 0, "role": "earth", "x": 4.4, "y": 0.0, "z": 3.81}
  ]
}]}
```

Kopplingen till Kalkyls roller (f1 = FAS1, f2 = FAS2, f3 = FAS3, t1 = TOPP1, t2 = TOPP2) finns bara i Kalkyl och skickas inte.

### 4.4 Stolparna och kedjorna

- **Sektionen:** `sectionM` ur `object.get {"key": "<prefix>-ledning", "crs": 3006}`; `points` och `sections` paras med stolparna inom 0,01 m. En stolpe utan punkt ger "PoleDesign: stolpe ”38” ligger inte på ledningen"; samma sektion två gånger ger "PoleDesign: stolparna ”38” och ”39” står på samma sektion".
- **Konstruktion och längdklass:** `construction` = Stolptyp (kopians namn); `lengthClass` = `pickLengthClass(LKL, typ).name`. Tom LKL ger typens första klass, som skickas uttryckligen. Fel: "PoleDesign: stolpe ”38”: LKL 255 finns inte i stolptypen ”B1”."
- **Kedjorna**, en per fäste med en Kalkyl-roll:
  - **FAS1–3:** Kedja. Hängkedja → `kind` "suspension", Spännkedja → "tension", med `lengthM` och `massKg`.
  - **TOPP1 och TOPP2:** Topplinehållare som "suspension" när den är ifylld. Tom hållare ger ingen kedja (linan sitter i fästet). Utan topplina i Dokumentation skickas inga topplinekedjor.
- **Låsningen** (hängkedjor och hållare):
  - Utslag ifyllt → `locked: true` och `"swingDeg": {"transverse": v, "longitudinal": 0.0}`. +x är höger i tabellens riktning, som PoleDesigns ram.
  - Första och sista stolpen i urvalet med tomt Utslag → `locked: true` utan `end` och `swingDeg` (rakt ner).
  - Annars `locked: false`.
  - En spännkedja är alltid fri. Utslag på den ignoreras och får tooltipen "Utslag gäller bara hängkedjor".

### 4.5 Linorna

- **Lingrupperna:** faslinan i fasernas grupp, TOPP1 och TOPP2 i sina grupper, enligt typen vid varje stolpe. En lina måste ha samma gruppnummer i alla stolpar den går genom; annars "PoleDesign: faslinan har lingrupp 1 i ”37” men 2 i ”38”".
- **Delningen:** vid en stolpe vars typ har position 1 och 2 i gruppen slutar linan och en ny börjar. Nycklarna är `fas-1`, `fas-2` …, `topp1-1` …, `topp2-1` … i tabellens ordning. Vilken position som tar den slutande och den börjande linan avgör PoleDesign (kontrolleras).
- **`cable`** enligt 4.2; stoppar aldrig synken.
- **`templateNo`** = stakningsmallen på raden "<lina> linberäkning efter ombyggnad" (`lineCalcDocKey(wire, After)`), ur den automatiska eller kopplade beräkningen (`calculateResolved(...).result.stakingMall`) eller radens manuella värde, avrundad som Dokumentationen visar den (kontrolleras i `showLineCalcRows`). Den är det enda som stoppar: "PoleDesign: linberäkningen för faslinan efter ombyggnad saknar stakningsmall". Av i stakningsmallen hör alltså till just det mallnummer som skickas.
- **`anM` och `sigma0MPa`** ur `resolveLineInput` för samma rad. Ett värde som saknas skickas som `null` (PoleDesign räknar aₙ, respektive inget σ₀ sparas).
- **Topplinorna:** TOPP1 = Topplina vänster, TOPP2 = Topplina höger (vänster vid Samma).
- **`conductorsPerPhase`** (bara fasen) 1, 2 eller 3 ur Konfiguration; tom ger 1.
- **`spacingMm`** = `bundle_h_m · 1000` när ifyllt och fler än en ledare; annars utelämnat.
- **`clearanceM`** utelämnas.
- **`localIce`** (bara faslinan): en post per automatisk Lokal islast-beräkning vars spann ligger på linan; `fromPole`/`toPole` = `rad-<id>` i tabellens ordning; `templateNo` = `round(result.rows[0].mall)` som `mallText` i beräkningens läge. Utan resultat: "PoleDesign: Lokal islast ST0102–ST0103 har inget resultat".

### 4.6 route.sync, exempel (syntetiskt)

Fem stolpar, låsta ändar, låst utslag på rad-13, ingen hållare på rad-14, fasen, två topplinor och lokal islast:

```json
{"objectKey": "kalkyl-3f9a12c4-ledning", "baseRevision": 0,
 "poles": [
  {"key": "rad-11", "sectionM": 0.0, "construction": "B1", "lengthClass": "LKL365", "chains": [
    {"attachment": "f1", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": true},
    {"attachment": "f2", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": true},
    {"attachment": "f3", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": true},
    {"attachment": "t1", "kind": "suspension", "lengthM": 0.15, "massKg": 4.0, "locked": true},
    {"attachment": "t2", "kind": "suspension", "lengthM": 0.15, "massKg": 4.0, "locked": true}]},
  {"key": "rad-12", "sectionM": 412.53, "construction": "B1", "lengthClass": "LKL162", "chains": [
    {"attachment": "f1", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": false},
    {"attachment": "f2", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": false},
    {"attachment": "f3", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": false},
    {"attachment": "t1", "kind": "suspension", "lengthM": 0.15, "massKg": 4.0, "locked": false},
    {"attachment": "t2", "kind": "suspension", "lengthM": 0.15, "massKg": 4.0, "locked": false}]},
  {"key": "rad-13", "sectionM": 798.1, "construction": "B1", "lengthClass": "LKL262", "chains": [
    {"attachment": "f1", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": true, "swingDeg": {"transverse": 5.0, "longitudinal": 0.0}},
    {"attachment": "f2", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": true, "swingDeg": {"transverse": 5.0, "longitudinal": 0.0}},
    {"attachment": "f3", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": true, "swingDeg": {"transverse": 5.0, "longitudinal": 0.0}},
    {"attachment": "t1", "kind": "suspension", "lengthM": 0.15, "massKg": 4.0, "locked": true, "swingDeg": {"transverse": 5.0, "longitudinal": 0.0}},
    {"attachment": "t2", "kind": "suspension", "lengthM": 0.15, "massKg": 4.0, "locked": true, "swingDeg": {"transverse": 5.0, "longitudinal": 0.0}}]},
  {"key": "rad-14", "sectionM": 1190.4, "construction": "B1", "lengthClass": "LKL221", "chains": [
    {"attachment": "f1", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": false},
    {"attachment": "f2", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": false},
    {"attachment": "f3", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": false}]},
  {"key": "rad-15", "sectionM": 1601.75, "construction": "B1", "lengthClass": "LKL162", "chains": [
    {"attachment": "f1", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": true},
    {"attachment": "f2", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": true},
    {"attachment": "f3", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": true},
    {"attachment": "t1", "kind": "suspension", "lengthM": 0.15, "massKg": 4.0, "locked": true},
    {"attachment": "t2", "kind": "suspension", "lengthM": 0.15, "massKg": 4.0, "locked": true}]}],
 "lines": [
  {"key": "fas-1", "group": 1, "fromPole": "rad-11", "toPole": "rad-15", "cable": "593 mm² FeAl CURLEW",
   "templateNo": 760.0, "sigma0MPa": 60.0, "anM": 405.2,
   "localIce": [{"fromPole": "rad-12", "toPole": "rad-13", "templateNo": 815.0}],
   "conductorsPerPhase": 3, "spacingMm": 450.0},
  {"key": "topp1-1", "group": 2, "fromPole": "rad-11", "toPole": "rad-15", "cable": "241 mm² FeAl ATLE",
   "templateNo": 690.0, "sigma0MPa": 90.0, "anM": 405.2},
  {"key": "topp2-1", "group": 3, "fromPole": "rad-11", "toPole": "rad-15", "cable": "241 mm² FeAl ATLE",
   "templateNo": 690.0, "sigma0MPa": 90.0, "anM": 405.2}]}
```

- **Signaturen** är `routeSignature` (utan `baseRevision`). Är den lika med bokföringen och ingen främmande ändring väntar, skickas inget.
- **`baseRevision`** = `design_revision`, eller 0.
- **Svaret** `{revision, designRevision, poles, lines}` sparar revisionen i `ownRevisions_` (minnet) och `design_revision`, signaturen och `designPoles` (row_id, lengthClass, sectionM), tyst.

### 4.7 applink.calculate

```json
{"objectKey": "kalkyl-3f9a12c4-ledning", "chains": "all"}
```

Startas efter varje pass där sträckans revision skiljer sig från den senast beräknade (`calculatedRevision_` i minnet), också efter en främmande ändring och första gången efter anslutning. Svaret `{objectKey, revision, started}` ger texten "PoleDesign räknar…".

### 4.8 results → Kalkyl

`calculated` med `ok: true` för vår sträcka ger `applink.results {"objectKey": …}`. Exempel för en stolpe:

```json
{"key": "rad-13", "ahM": [{"line": "fas-1", "ahM": 393.6}, {"line": "topp1-1", "ahM": 393.6}],
 "chains": [{"attachment": "f1", "line": "fas-1", "templates": {"staking": {"avM": 401.2}}},
            {"attachment": "f2", "line": "fas-1", "templates": {"staking": {"avM": 399.8}}},
            {"attachment": "f3", "line": "fas-1", "templates": {"staking": {"avM": 398.5}}},
            {"attachment": "t1", "line": "topp1-1", "templates": {"staking": {"avM": 405.0}}},
            {"attachment": "t2", "line": "topp2-1", "templates": {"staking": {"avM": 404.1}}}]}
```

**Kalkyl räknar inget själv: a_h och a_v är PoleDesigns** (beslut 12).

| PoleDesign | Kalkyl | Regel |
|---|---|---|
| `poles[rad-<id>].ahM[]`, linor `fas-*` | Ah (rad id) | PoleDesigns a_h för faslinan. Går två faslinor genom stolpen (spännstolpe) och ger de samma värde tas det; olika värden ger inget värde och tooltipen "PoleDesign ger två a_h på stolpe ”38”" (utreds i handtestet). En decimal ("393.6") |
| `chains[]` med fästet FASk: `templates.staking.avM` | Av Fas k | PoleDesigns a_v i fästet. Har fasen två fästen (position 1 och 2) gäller samma regel som för Ah. En decimal |
| `chains[]` med TOPP1 och TOPP2: `templates.staking.avM` | Topplinans Av (Linhöjder) | Det minsta av de två |
| `spans[]`, linor `fas-*`: `lineHeightM` | Linhöjder, Ytterfaser och Mittfas | Samma värde i båda tills PoleDesign ger höjd per fas. Två decimaler |
| `spans[]`, linor `topp1-*` och `topp2-*` | Linhöjder, Topplina | Det lägsta av de två tills PoleDesign ger höjd per topplina |

- **Ändstolparna** (första och sista i urvalet) har bara ett spann i PoleDesign, så deras a_h och a_v är fel: `mapResults` tar aldrig Ah, Av Fas1–3 eller topplinans Av för dem, och "Hämta från PoleDesign" är släckt för dem med tooltipen "Ändstolpen har bara ett spann i PoleDesign". Linhöjderna i ändspannen hämtas som vanligt.
- Fördelningen av linhöjderna ligger i `mapResults` på ett ställe, så att den kan delas upp per fas och per topplina när PoleDesign ger det.
- `null` lämnar cellen orörd. Spannet blir `SpanKey{min(id), max(id)}`.
- **Bara flaggade celler skrivs:** i Stolptabell efter via `PoleGrid::changeRows` (sparar som en ändring), i Linhöjder via `setDesignHeights`. Samma text lämnar cellen orörd, och inga ändringar ger ingen sparning.
- Resultaten finns kvar i `lastDesignResults()`, så att "Hämta från PoleDesign" fyller i direkt.

### 4.9 Läsning tillbaka

- **Utlösare:** `changed` med en revision som inte finns i `ownRevisions_` och skiljer sig från `design_revision`; `applink.state {"objectKey": …}` vid anslutning, `modulesReady` och efter `module.eventsDropped` när revisionen skiljer sig (också lägre); `conflict` i `route.sync`.
- **Hämtningen:** `applink.route.get`, sedan `object.get` (geometrin).
- **Jämförelsen** för varje `rad-<id>` som finns i efter, mot det Kalkyl senast skickade (`designPoles`):
  - **LKL:** `classKey` skiljer sig och PoleDesigns värde är inte null → LKL i efter blir `lklFromClassName(lengthClass)`, t.ex. "273".
  - **Läge:** sektionen skiljer sig mer än 0,001 m → N och E blir `pointAtSection(geometri, sectionM)` med tre decimaler (x = E, y = N).
- **Ignoreras:** `pdg-<n>` och stolpar som saknas i svaret.
- **Skrivningen:** `onReadBack(rows)` → fönstret skriver via `changeRows` (Modified, `savePoles(After)`, notify); `designPoles` får PoleDesigns värden och `design_revision` får `route.get.revision`, tyst; texten "PoleDesign: ändringar hämtade (LKL på 2 stolpar, läge på 1)".
- **`conflict` utan ändringar:** bara `design_revision` uppdateras, och `route.sync` görs om en gång.
- **Ett flyttat läge** gör att nästa steg 1-pass skickar ledningen genom de nya punkterna. Flyttas en vinkelstolpe kan hörnet försvinna.

## 5. När synken sker och fel

### 5.1 Passet

`DesignSync::run` körs sist i ett lyckat steg 1-pass, före `finishOk`, också när steg 1 inte hade något att skicka. Debounce 1,5 s som i dag; ändras indata under passet körs ett nytt pass efteråt (senaste vinner). Stegen körs ett i taget med `bind`:

1. **Förmågorna:** `hasCapability` för `modules.mcp`, `modules.events` och `terrain`; saknas någon: "PoleDesign kräver PoleMate 3.14.2 eller senare". Utan `project.modulesReady`: "PoleDesign startar…", och passet väntar på `project.changed`.
2. **Lokal kontroll** (ren, utan nätverk), i ordningen Stolptyp och Kedja, kopiorna, typens giltighet, LKL, hållaren, stakningsmallarna och Lokal islast. Det första felet blir texten, och passet avbryts.
3. **`applink.catalog`** och linvalet (4.2). Ersatta linor blir rader i `designText` och stoppar inget.
4. **`applink.latticeTypes.sync`** (4.3).
5. **`object.get`** och sektionerna. En profil som inte är klar ger "PoleDesign väntar på profilen", och `profileReady` startar ett nytt pass.
6. **`applink.route.sync`** (4.6). `conflict` → läsningen bakåt (4.9).
7. **`applink.calculate`** (4.7).

Bokföringen sparas efter steg 4 och 6 med `onStateChanged(link, Quiet)`. Modulanropen går med `RequestOptions{"module:com.polemate.poledesign", kModuleTimeout}`. Medan ett modulanrop väntar står förbindelsens kö still, så Kalkyls modulanrop går ett i taget.

### 5.2 Händelser (`Controller::event` → `DesignSync`)

- **Från PoleDesign** (`from == "module:com.polemate.poledesign"`): `changed {objectKey, revision}` för vår sträcka → läsningen bakåt (under ett pass skjuts den till efter passet); `calculated` med ok → `results` och `onDesignResults`, och `calculatedRevision_` sätts; `calculated` med `ok: false` → "PoleDesign: beräkningen gick inte – <message>".
- **`project.changed`:** `modulesReady` som blir sant → ny katalog, `applink.state` och ett pass. Ett annat projekt nollställer katalogen och minnet.
- **`module.eventsDropped {moduleId}`** för PoleDesign → `applink.state`.
- **`disconnected`** nollställer katalogen och minnet. Bokföringen står kvar.

### 5.3 Texterna

I glyfens tooltip och menyns statusrad, efter steg 1:s text, aldrig i en ruta: "PoleDesign räknar…", "PoleDesign: beräknad 14:32", "PoleDesign: stolpe ”38” saknar stolptyp", "PoleDesign: stolpe ”38” saknar kedja", "PoleDesign: stolptypen ”T1” finns inte i projektet (stolpe ”38”)", "PoleDesign: stolptypen ”T1”: <valideringstext>", "PoleDesign saknas", "PoleDesign saknar licens", "PoleDesign är upptaget – välj Synka nu", "PoleDesign svarade inte – välj Synka nu", "PoleDesign nekade stolpe ”38”: <message>". Upplysning som inte stoppar: "PoleDesign: linan ”X” finns inte, ”Y” används". Pekarna översätts: `/body/poles/<i>` blir urvalets Stolpnr, `/body/lines/<i>` blir "faslinan" eller "topplina vänster".

### 5.4 Felkoderna

| Svar | Gör |
|---|---|
| `busy` | Link skickar om i högst 60 s. `gave_up` ger "PoleDesign är upptaget – välj Synka nu" |
| `invalid_state` | "PoleDesign: <message>". Saknad profil ger "PoleDesign väntar på profilen". Nytt försök vid nästa pass |
| `view_only` | "PoleMate är öppnat med Bara titta – PoleDesign synkas inte". Väntar på `project.changed` |
| `license_missing` | "PoleDesign saknar licens". Nytt försök vid ny anslutning eller `project.changed` |
| `recipient_unavailable` | "PoleDesign saknas". Nytt försök vid `modulesReady` eller `project.changed` |
| `module_error` med `details.code` "conflict" | Läsningen bakåt (4.9), sedan `route.sync` en gång |
| `module_error` med `details.reason` "timeout", eller lokalt `timeout` | "PoleDesign svarade inte – välj Synka nu" |
| `module_error` annars, eller `invalid_argument` | "PoleDesign nekade …" med stolpen eller linan ur pekaren |
| `disconnected` | Steg 1 sköter det. Minnet nollställs |

## 6. Agenterna och faserna

En agent är klar när dess mål bygger utan nya varningar, dess tester går igenom, dess biblioteks CLAUDE.md är uppdaterad, inga andra filer är rörda och byggträdet är raderat.

### Fas 1 (3 parallellt)

- **Agent A – latticeType och systemdb steg 2** (`build-lattice`). Filer: `libs/latticeType/*` (ny); `libs/CMakeLists.txt` (`add_subdirectory(latticeType)` före systemdb); `libs/systemdb/dev_migration.h` (ny), `lattice_seed_v2.h` (ny), `system_db.h/.cpp`, `CMakeLists.txt`, `CLAUDE.md`; `tests/latticetype_test.cpp` (ny), `tests/systemdb_test.cpp`, `tests/CMakeLists.txt` (bara den egna posten). Mål: `kalkyl_latticetype`, `kalkyl_systemdb`, testerna `latticetype` och `systemdb`.
- **Agent B – appLink** (`build-applink`). Filer: `libs/appLink/envelope.*`, `errors.*`, `hello.*`, `requester.h`, `requests.*`, `link.*`, `CLAUDE.md`; `tests/applink_test.cpp`, `tests/applink_link_test.cpp`; bara signaturen i `tests/polematesync_test.cpp` (FakeRequester) och `src/windows/main_window.h/.cpp` (`PoleMateRequester::request`). Mål: `kalkyl_applink`, `applink`, `applink_link`, `polematesync` och `kalkyl` (kompilering).
- **Agent C – poleTable, autoMode och lineHeight** (`build-poletable`). Filer: `libs/poleTable/pole_table.*`, `libs/autoMode/auto_mode.*`, `libs/lineHeight/line_height.*` och deras CLAUDE.md; `tests/poletable_test.cpp`, `automode_test.cpp`, `lineheight_test.cpp`. Mål: biblioteken och testerna, och en kompileringskontroll av `kalkyl_projectdb`, `kalkyl_polegrid` och `kalkyl_lineheightsheet` (bygger de inte, rapporteras det).

### Fas 2 (4 parallellt)

- **Agent D – projectdb steg 16** (`build-projectdb`). Filer: `libs/projectdb/dev_migration.h`, `project_db.h/.cpp`, `project_data.h/.cpp`, `project_design.cpp` (ny), `CMakeLists.txt`, `CLAUDE.md`, `tests/projectdb_test.cpp`. Mål: `kalkyl_projectdb` och `projectdb`.
- **Agent E – poleMateSync, rena delar** (`build-design`). Filer: `libs/poleMateSync/cable_match.*`, `sections.*`, `design_bodies.*`, `design_results.*` (nya), `libs/poleMateSync/CMakeLists.txt` (latticetype och conductor PUBLIC), `tests/polematesync_design_test.cpp` (ny), `tests/CMakeLists.txt` (den egna posten). Mål: `kalkyl_polematesync` och `polematesync_design`.
- **Agent F – poleGrid och lineHeightSheet** (`build-grid`). Filer: `libs/poleGrid/pole_grid.*`, `libs/lineHeightSheet/line_height_sheet.*` och deras CLAUDE.md, `tests/polegrid_test.cpp`, `tests/lineheightsheet_test.cpp`. Mål: biblioteken och testerna.
- **Agent G – dialogerna Stolptyper… och Kedjor…** (`build-dialogs`). Filer: `src/windows/lattice_type_dialog.{h,glazeui,cpp}` och `chain_dialog.{h,glazeui,cpp}` (nya), `src/CMakeLists.txt` (`glaze_add_window` och länken `kalkyl_latticetype`). Mål: `kalkyl`. Mönstret är ConductorDialog; dialogerna förhandsgranskas med glaze-render.

### Fas 3 (1)

- **Agent H – DesignSync och Controller** (`build-designsync`). Filer: `libs/poleMateSync/design_sync.*` (ny), `controller.*`, `status.*`, `bodies.*` (helloParams), `plan.*` (bara att de nya rollerna hoppas över), `CLAUDE.md`, `tests/polematesync_test.cpp`. Mål: `kalkyl_polematesync` och `polematesync`.

### Fas 4 (1)

- **Agent J – huvudfönstret och dokumentationen** (`build-ui`). Filer: `src/windows/main_window.{h,glazeui,cpp}`, `src/windows/CLAUDE.md`, rotens `CLAUDE.md`, `libs/CLAUDE.md`, `tests/CLAUDE.md`, `doc/CLAUDE.md`, `doc/plans/CLAUDE.md`, `TODO.md`. Innehåll: allt i 2.9. Mål: `kalkyl`.

Samordnaren gör därefter integrationen i `build/` (efter att användaren stängt Kalkyl): hela bygget, hela `ctest`, städning av byggträden och listan för handtestet.

## 7. Tester

Alla data är syntetiska, och JSON står i R"(...)".

- **7.1 latticetype:** `validateLatticeType` (blandade positioner, bara position 1, dubblett-id, FAS2 saknas, FAS i två grupper, TOPP1 och TOPP2 i samma grupp, namn som slutar på " kedja"); `validateChain` (hållare 0,21 m); `classKey` ("365", "LKL365", "lkl 365", " LKL 365 "); `pickLengthClass` (tom → LKL162, "365" → LKL365, "255/262" → issue, "251/262" och "262/251" → LKL262); `lklFromClassName` ("LKL273" → "273", "K12" → "K12"); `sameContent`.
- **7.2 systemdb:** `testMigrateFromStep1`; typerna (tillägg, ändring med user_modified, borttagning med seed_removed, rollback vid ogiltig typ, `restoreSeedLatticeTypes` och AlreadyExists); kedjorna (CRUD och CHECK för hållaren).
- **7.3 applink:** `requestText` med `to`, `parseEvent` med `from`, `classify` för de nya koderna, `modulesReady` i hello och `project.changed`; `RequestTable` (75 s ger `timeout`, busy behåller `to`, `nextDue` med tidsgränsen).
- **7.4 poleTable, autoMode, lineHeight:** de fyra fälten i accept, applyEdits, urklipp och `isEmptyRow`; flaggorna nollas vid redigering; `compareAfter` ignorerar 12–15; `afterColumns`; `fillEmptyFromBefore` (Z mark nollar flaggan, Ah och Av behåller den); `keptHeights` med flaggor utan värden.
- **7.5 projectdb:** `testMigrateFromStep15`; `testDesignColumnsRoundTrip`; `testProjectLatticeCopies` (kopiering och versaler, prune, okänt namn, `refreshProjectLatticeType`); `testDesignPolePrune`; `testPoleMateLinkDesign` (tyst, utan `markModified`); `testLineHeightSources`; `testDesignBasis` (automatisk linberäkning i efter ger templateNo, anM och σ₀; manuell mall; Triplex ger 3; 0,45 m ger 450; Lokal islast i tabellens ordning; text när mallen saknas; ingen text när linan saknas).
- **7.6 polematesync_design:** `chooseCable` (exakt namn, versaler och blanksteg, hårt mellanslag, närmast på värdena, lika avstånd → katalogens ordning, utan Kalkyl-lina → den första, tom katalog → None, texten i note); `buildRoute` (exemplet i 4.6 exakt mot R"(...)", avspänning med T1 ger `fas-1` och `fas-2`, olika grupper ger text, saknad Stolptyp eller Kedja ger text med Stolpnr, spännkedja med Utslag blir fri, utan topplina inga TOPP-kedjor, ersatt lina ger note men ingen issue); `pairSections` och `pointAtSection`; `readBack` (LKL, läget, pdg, null, tolerans); `mapResults` (tabellen i 4.8; spännstolpe med lika värden tar värdet, olika värden ger inget värde och en text; ändstolparna får inga Ah, Av eller topplinans Av men ändspannens linhöjder kommer med; null; minsta topplinans Av).
- **7.7 polematesync (Controller, FakeRequester, injicerad klocka):** nytt projekt i ordningen steg 1, katalogen, `latticeTypes.sync`, `object.get`, `route.sync` (baseRevision 0), `calculate`, med `to` = modulen; ett pass utan ändring skickar inget, en ändrad Kedja ger bara `route.sync` och `calculate`; `changed` (egen revision ignoreras, främmande ger `route.get`, `object.get` och `onReadBack`); `conflict` (`route.get`, sedan `route.sync` en gång, ingen slinga); `calculated` (ok ger `results` och `onDesignResults`, `ok: false` ger text); felen `recipient_unavailable`, `license_missing`, `gave_up`, `timeout`, `invalid_state`, `view_only` ger texter och steg 1:s fas förblir Synkad; en lina som saknas i katalogen synkas ändå med en tooltip-rad; `modulesReady` falskt ger väntan och `project.changed` med sant ger ett pass; `module.eventsDropped` ger `applink.state`.
- **7.8 polegrid och lineheightsheet:** redigerarna för 12–15 och värdens Choice-lista; låst när projektet är skrivskyddat; glyfen och tooltipen för flaggade Ah och Av; `changeRows` och `selectedFields`; `contextCell` och `Mark::Design`.

### 7.10 Manuell provlista (användaren; PoleMate 3.14.2, LNK och PDG, syntetiskt projekt)

1. **Stolptyper…:** B1 med 24 klasser. Ändra fundamentet, Avbryt och svara på frågan, ändra igen och OK, Återställ startdata.
2. **Kedjor…:** lägg in "H400" (Hängkedja 4,05 m, 220 kg), "S400" (Spännkedja 5,2 m, 310 kg) och "TLH" (Topplinehållare 0,15 m); prova 0,3 m för TLH (fel).
3. **Stolptabell efter:** B1 och H400 på stolparna ±2, TLH på några. Raderna blir inte rosa av valen.
4. **Synken:** tooltipen "PoleDesign räknar…" och sedan "beräknad". Sträckan i PoleDesign har låsta ändar.
5. **Linnamnet:** byt Faslina i Dokumentation till en lina som PoleDesign inte har. Sträckan synkas ändå, och tooltipen har raden "linan … finns inte, … används".
6. **Hämta från PoleDesign i Stolptabell efter** för Ah och Av Fas1–3 på några rader: glyfen och värdena visas. Skriv i en cell: manuell. Töm en cell: före-värdet. På första och sista stolpen i urvalet är valet släckt.
7. **Linhöjder:** Hämta från PoleDesign för en cell och för hela bladet; värdena uppdateras efter nästa beräkning.
8. **LKL ändrad i PoleDesign:** Kalkyl får den nya LKL.
9. **Stolpe flyttad längs ledningen i PoleDesign:** N och E ändras, och ledningen i PoleMate följer med.
10. **Kedja ändrad i PoleDesign:** skrivs över vid nästa synk.
11. **Utslag 5:** kedjan är låst i PoleDesign.
12. **LKL "255/262":** texten om 255 (finns inte i B1). Med "251/262" skickas LKL262.
13. **Kedja borttagen på en stolpe:** texten visas och ingen PoleDesign-synk sker, men steg 1 fungerar.
14. **PoleMate utan PDG:** "PoleDesign saknar licens".
15. **Skrivskyddat projekt:** ingen PoleDesign-synk, och texten säger det.
16. **Kopiera från Stolptabell före…:** frågan nämner att Stolptyp och Kedja försvinner.
17. **Spännstolpe** (om T1 är inlagd): se vad PoleDesign ger för Ah och Av på stolpen; två olika värden ger tooltipen och inget värde.

## 8. CLAUDE.md och TODO.md

| Fil | Ändring |
|---|---|
| `CLAUDE.md` (roten) | `latticeType` och de nya dialogerna i delarnas tabell; systemdb steg 2 och projectdb steg 16 i Data-avsnittet |
| `libs/CLAUDE.md` | Raden för `latticeType/` och de nya beroendepilarna (2.1) |
| `libs/latticeType/CLAUDE.md` (ny) | Filerna, LKL-reglerna, valideringen och `DesignBasis` |
| `libs/systemdb/CLAUDE.md` | Registren, startdatan B1 (SQL som aldrig ändras), återställningen |
| `libs/projectdb/CLAUDE.md` | Steg 16, kopiorna och deras prune, `pruneDesignPoles`, källflaggorna, `designBasis`, testnamnen |
| `libs/poleTable/CLAUDE.md` | Fälten 12–15 och flaggorna, som inte jämförs med före |
| `libs/autoMode/CLAUDE.md` | `fillEmptyFromBefore` |
| `libs/lineHeight/CLAUDE.md`, `libs/lineHeightSheet/CLAUDE.md` | Flaggorna, `Mark::Design` och snabbmenyn |
| `libs/poleGrid/CLAUDE.md` | De fyra kolumnerna, `designChoices`, `designNotes`, `changeRows`, `selectedFields` |
| `libs/appLink/CLAUDE.md` | `RequestOptions`, tidsgränsen, `from`, modulfelen, `modulesReady` |
| `libs/poleMateSync/CLAUDE.md` | Avsnittet "PoleDesign": passets ordning, nycklarna, linvalet (stoppar aldrig, tas bort när `cable` blir valfritt), texterna, läsningen bakåt, resultaten. Raden "Steg 2 …" ersätts |
| `src/windows/CLAUDE.md` | Stolptyper och Kedjor, tilläggen i MainWindow |
| `doc/CLAUDE.md` | `APPLINK_POLEDESIGN.md`: PoleDesigns manual för AppLink. Användarens fil, ändras inte här |
| `doc/plans/CLAUDE.md` | `2026-12-17_PoleDesign.md` |
| `tests/CLAUDE.md` | `latticetype` och `polematesync_design` |
| `TODO.md` | Under Arbete: "- ⏸️ **PoleMate-synk steg 2, PoleDesign:** stolptyper, kedjor, synk, beräkning och resultat. Väntar på nya manualer för PoleDesign och PoleMate. [Plan](doc/plans/2026-12-17_PoleDesign.md)" (blir ⬜ när planen är avstämd mot dem). Idén "PoleMate-synk steg 2" tas bort. Nya idéer: "💡 PoleDesign: linhöjd per fas och per topplina till Linhöjder när PoleDesign ger dem" och "💡 PoleDesign: utelämna linan (`cable`) när PoleDesign gör den valfri, och senare skicka egna lindata" |

## 9. Beslut (användaren 2026-12-17)

1. **Registren som Lindata.** Fackverkstyper och kedjor i systemdb steg 2, redigeras i Stolptyper… och Kedjor…; projektet får en kopia av varje använd typ och kedja. Mesh skickas inte; topplinorna har var sin lingrupp (vänster och höger kan vara olika linor). Kedjan har slag, längd och vikt; en topplinehållare är högst 0,2 m. Startdata är bara B1 (4.3); kedjeregistret börjar tomt; T1 lägger användaren in själv.
2. **LKL:** "365", "LKL365" och "lkl 365" är samma klass. "255/262" är vänster och höger ben, och den längre skickas. En klass som saknas i typen ger text och ingen synk.
3. **Fyra kolumner i Stolptabell efter** (som visar de förändrade ±2): Stolptyp, Kedja, Topplinehållare, Utslag (°). Ändstolparna låses rakt ner när Utslag är tomt; tomt Utslag annars = fri (PoleDesign räknar vinkeln). Inget förval i Dokumentation: Stolptyp eller Kedja som saknas ger text och ingen synk. Ett val i rullistan kopierar typen eller kedjan till projektet.
4. **Sträckan synkas alltid; linan är oväsentlig** (ändrat två gånger). Kalkyl skickar mallnumret, och linan påverkar inte Ah, Av eller linhöjderna. `cable` väljs av en enda liten ren funktion (`chooseCable`): katalogens namn när Kalkyls finns där, annars den närmaste på area, diameter och vikt, annars katalogens första. En ersatt lina ger bara en rad i tooltipen. PoleDesign kommer att göra `cable` valfritt; då tas funktionen bort. "Synka namn mot PoleDesign…" i Lindata är struket.
5. **Linorna:** lingrupperna enligt typen; `templateNo` = stakningsmallen i efter (Av hämtas ur samma mall); aₙ och σ₀ som linberäkningen i efter; antalet ledare ur Konfiguration och avståndet ur Sammanslagningen; inget `clearanceM`; `localIce` ur de automatiska Lokal islast-beräkningarna; linan delas vid position 1 och 2.
6. **Passets ordning:** steg 1, sedan förmågorna, katalogen, typerna, `object.get`, `route.sync` med `baseRevision` och alltid `calculate` (beräkning efter varje synk). Prenumeration `module:com.polemate.poledesign/*`, nyckel `rad-<row_id>`.
7. **Läsning tillbaka** bara av LKL och stolpens läge (4.9). Bokföringen är tyst, och det som läses tillbaka är en vanlig ändring. Allt annat skrivs över vid nästa synk.
8. **Resultaten:** Ah och Av Fas1–3 i Stolptabell efter, linhöjderna och topplinans Av i Linhöjder, Av och linhöjd ur stakningsmallen. Ingen ny flik, och Sammanslagningen rörs inte.
9. **Tre lägen per cell, som Koordinat Z mark:** manuellt (skrivet), tomt = Stolptabell före (linhöjderna har inget före), eller hämtat via högerklick "Hämta från PoleDesign" med samma synkglyf. Hämtat uppdateras efter varje beräkning och blir manuellt när användaren skriver i cellen.
10. **Fel och status** visas bara i glyfens tooltip och menyns statusrad. Steg 1 fälls inte, och inga rutor visas.
11. **Linhöjderna:** faslinans höjd i både Ytterfaser och Mittfas, topplinan det lägsta av de två, topplinans Av det minsta av de två fästena. Användaren ordnar höjd per fas och per topplina i PoleDesign; då delas värdena upp (💡).
12. **Spännstolpe:** PoleDesign räknar Ah och Av; Kalkyl räknar inget själv. Ger PoleDesign två olika värden för samma fas visas inget värde och en text, tills det är utrett i handtestet.
13. **Ändstolparna** i urvalet får aldrig Ah, Av eller topplinans Av ur PoleDesign (bara ett spann där); "Hämta från PoleDesign" är släckt för dem. Ändspannens linhöjder hämtas.
14. **Fas 5 (Synka namn i Lindata) är struken.**

## 10. Förval utan eget svar

Gäller om användaren inte säger annat vid genomläsningen:

1. **Topplinehållaren på inre stolpar** är fri (låst bara på ändstolparna eller med Utslag).
2. **Utslagets gräns** är ±60°.
3. **`templateNo`** skickas som Dokumentationen visar stakningsmallen (Excel-läget avrundar som arket).
4. **Skrivskyddat Kalkyl-projekt:** ingen PoleDesign-synk, och texten säger det.
5. **Vilken position** (1 eller 2) på en spännstolpe som tar den slutande och den börjande linan avgör PoleDesign; kontrolleras i handtestet.

## 11. Verifiering

- Efter varje fas: samordnaren bygger alla mål och kör hela `ctest` i ett eget byggträd; alla tester gröna.
- Integration i `build/`: hela bygget och `ctest --preset test`; glaze-render av de nya dialogerna och huvudfönstret.
- Handtest av användaren enligt 7.10 med ett riktigt PoleMate 3.14.2 med PoleDesign och ett syntetiskt projekt.
- Därefter granskning (Opus) mot planen och projektets regler.
