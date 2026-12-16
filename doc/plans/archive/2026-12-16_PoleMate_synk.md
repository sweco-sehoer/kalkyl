# PoleMate-synk (Kalkyl 0.11.0)

Datum: 2026-12-16. Status: klar i 0.11.0. Besluten står i avsnitt 9 och 10, och avvikelserna i det färdiga i avsnitt 11.
Underlag: `doc/APPLINK_MANUAL.md` (protokollet), `build/_deps/glazeui-src/Ipc/` (kanalen) och `libs/poleView` (filtret "Förändrade ±2").

Kalkyl ansluter till PoleMate (kartprogrammet) via AppLink. Den förändrade delen av Stolptabell efter (±2 stolpar) läggs ut på kartan som ett punktlager. Längs stolparna läggs en luftledning med profil och skuggning. En glyf i namnlisten visar läget.

---

## 0. Regler för implementeringsagenterna (gäller alla)

1. **Bara syntetiska data.** Öppna, läs eller kopiera aldrig användarens projektfiler (.kalkyl), system.db under %LOCALAPPDATA% eller filer på skrivbordet eller i Dokument. Läs bara filer i repot och i `ref/`. Testerna bygger sina egna rader, till exempel SWEREF-lika tal som N 6512240,85 och E 674000.
2. **Bara sökvägar inom C:/Users/sehoer/Source/Kalkyl.** `build/_deps/glazeui-src` räknas dit. Rör inga andra mappar. GlazeUI ändras inte.
3. **Krok i verktygen.** Ett anrop stoppas om det, också i filinnehåll, har två bakvända snedstreck i rad, ett bakvänt snedstreck följt av en bokstav efter skiljetecken eller blanksteg och före citattecken eller slut, eller en annan enhetsbokstav än C följd av kolon. Därför gäller:
   - Skriv snedstreck framåt i sökvägar.
   - Använd inga escape-sekvenser i kod. Skriv råa strängliteraler `R"(...)"`, också för all JSON i tester, och `char{10}` eller Kalkyls `kNl` för radbrytning.
   - Skriv aldrig en ensam versal följd av kolon i text, till exempel "Agent A" plus kolon. Skriv "Agent A –".
4. **Ingen git commit.**
5. **Egna filer.** Varje agent rör bara filerna i sin rad i avsnitt 6. En delad fil har exakt en ägare per fas.
6. **Eget byggträd** `build-<paket>`. Det raderas när agenten är klar:
   ```
   cmake -S . -B build-<paket> -G Ninja -DCMAKE_BUILD_TYPE=Debug -DKALKYL_TESTS=ON -DFETCHCONTENT_SOURCE_DIR_GLAZEUI=C:/Users/sehoer/Source/Kalkyl/build/_deps/glazeui-src
   ```
   - Från fas 2 läggs `-DFETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON=C:/Users/sehoer/Source/Kalkyl/build/_deps/nlohmann_json-src` till. Samordnaren konfigurerar `build` en gång efter fas 1 så att källan finns.
   - **Bygg bara de egna målen** (`cmake --build build-<paket> --target <mål>`) och kör `ctest --test-dir build-<paket> -R <egna tester>`. Andra agenter arbetar samtidigt, och deras halvfärdiga filer ska inte fälla ditt bygge.
   - Samordnaren kör hela bygget och hela `ctest` efter varje fas.
7. **Läs Kalkyls konventioner först:** rotens, `libs/`, `tests/` och den egna katalogens CLAUDE.md. Det gäller C++20, `kalkyl_<lower>` / `kalkyl::<lower>`, include-formen `"lib/fil.h"`, tester bara i `tests/` via `kalkyl_add_test` och `kalkyl_warnings` PRIVATE.
8. **Inget mot ett riktigt PoleMate i testerna.** Testkanalerna heter `glaze::ipc::uniqueName("kalkyl-test")`.
9. **Kontrollera mot källan.** Det som står "(kontrolleras)" i planen är inte verifierat. Agenten slår upp det i källan och rapporterar en avvikelse i sitt slutsvar i stället för att gissa.

---

## 1. Sammanfattning och omfattning

### Ingår i 0.11.0

- **`libs/appLink`** (ny, `kalkyl_applink`). En allmän AppLink-klient över `glaze::ipc::Client`:
  - kuvertet, löpande id och ihopparning av svar på id
  - `busy` med omsändning (nytt id, högst 60 s, väckning vid `project.changed`)
  - `hello`, händelserna, synk i delar för lager över 1 MiB, och ny anslutning när PoleMate startar om.
  - Biblioteket beror bara på `glaze_ipc` och nlohmann/json, aldrig på `glaze`.
- **`libs/poleMateSync`** (ny, `kalkyl_polematesync`). Det Kalkyl-specifika:
  - urvalet (samma som filtret "Förändrade ±2")
  - kropparna (lager, stil, ledning, profil, skuggning, kamera)
  - signaturer, statusmodellen och `Controller`, som avgör vilka steg som ska köras och kör dem.
- **projectdb steg 14.** Tabellerna `polemate_link` och `polemate_object`, ett API och ett migreringstest.
- **Glyfen `syncBtn`** i namnlisten, till vänster om `themeBtn`. Den har sex statusikoner, en tooltip och en meny: Koppla, Synka nu, Visa i PoleMate och Koppla från.
- **nlohmann/json** via FetchContent med fast tagg. Licensen läggs i `installer/licens.txt`.
- **Versionen** höjs från 0.10.1 till 0.11.0.

### Ingår inte i 0.11.0

- **Steg 2 (framtid, planeras inte här).** Stolpgeometrier, kedjelängd, kedjevikt och mallar ska skickas per rad, alltså Sammanslagningens indata i `clash_pole`, så att PoleMate kan rita dem i profilen. Det stöds inte ännu i AppLink eller GlazeUI. Längre fram ska Kalkyl kunna hämta linhöjderna ur profilen (fliken Linhöjder) och skriva ut profilblad. Avsnitt 2.7 beskriver hur designen håller den vägen öppen.
- Flera ledningar per Kalkyl-projekt, och ett lager eller en ledning per sträckning.
- Ett gränssnitt för profilens eller skuggningens parametrar, för spänningsnivån och ledningsgatan och för koordinatsystemet.
- Att Kalkyl tar bort något i PoleMate. Kalkyl skapar och uppdaterar; att radera är användarens sak.
- Glyfen i projektväljaren (bara huvudfönstret).
- Att läsa något tillbaka från PoleMate in i Kalkyls data.

---

## 2. Arkitektur

### 2.1 Översikt

```
MainWindow (src/windows)       syncBtn, syncTimer_ (en-gångs glaze::Timer), läser och skriver projectdb
   |  Inputs (före/efter, projektnamn, skrivbart)       ^  View (status, fas, text), onStateChanged
   v                                                    |
polematesync::Controller (libs/poleMateSync)   ren logik, injicerad klocka
   |  applink::Requester (abstrakt)                     ^  svar, händelser, ready/down
   v                                                    |
applink::Link (libs/appLink)   glaze::ipc::Client i kontexten (UI-tråden via glaze_threads_ui)
   v
named pipe "polemate.applink"  ->  PoleMate
```

- Allt går i UI-tråden. Kanalens händelser kommer i `Context`, och `MainWindow` länkar `glaze_threads_ui`. Inga egna trådar och inga lås.
- `Link` och `Controller` ligger bakom en `std::unique_ptr` som medlem i `MainWindow`, efter de andra medlemmarna och nära `saveWorker_`. De får aldrig vara globala eller statiska, och de dör före `glaze::App`.
- Tiden (debounce och omsändning vid busy) drivs av **en en-gångs `glaze::Timer`**. Efter varje händelse frågar fönstret `controller.nextDue()` och startar timern till den tidpunkten, eller stoppar den. Ingen timer går hela tiden (hård regel 1).

### 2.2 `libs/appLink` (namnrymd `kalkyl::applink`)

| Fil | Innehåll |
|---|---|
| `json.h/.cpp` | `using Json = nlohmann::json;`. `parseJson(text)` returnerar `std::optional<Json>` (`Json::parse(text, nullptr, false)` + `is_discarded`, aldrig undantag). `dumpJson(j)` använder `dump(-1, ' ', false, error_handler_t::replace)`. Läshjälpare `str(j, "nyckel")`, `num(...)`, `boolean(...)` returnerar `optional` och kontrollerar typen. Indata är främmande: aldrig `at()` eller okontrollerad `get<T>()`. |
| `envelope.h/.cpp` | `requestText(id, op, body)` bygger `{"type":"request","id":N,"to":"host","op":...,"body":...}`. `parseIncoming(text)` returnerar `std::variant<Response, Event, Invalid>`. `ErrorInfo {code, message, retryAfterMs (optional), path, details}`. |
| `hello.h/.cpp` | `HelloParams`, `helloBody(params)`, `parseHello(body)` → `HelloInfo {protocol, product, version, Limits, ProjectInfo}` och `parseProject(body)` → `ProjectInfo {open, editable, viewOnly, loading, name, epsg}`. `Limits` har manualens förval (§15) när fält saknas. |
| `errors.h/.cpp` | `classify(code)` → `Retry` (busy), `WaitForProject` (no_project, view_only), `Missing` (unknown_key, unknown_sync), `Feature` (license_missing, no_point_clouds) eller `Fatal` (allt annat, också okända koder). |
| `requests.h/.cpp` | `RequestTable`, ren och med injicerad klocka. Den sköter: id från 1 och unika bland obesvarade; högst 256 i kö (fler köas lokalt); `busy` → förfaller vid now + max(50, retryAfterMs, eller 500 om fältet saknas) med nytt id vid omsändning; `wakeAll()` vid `project.changed`; uppgivet efter 60 s räknat från första sändningen (lokalt fel `gave_up`); `failAll("disconnected")`; svar på okänt id ignoreras; `nextDue()` och `takeDue(now)`. |
| `layer_sync.h/.cpp` | `splitFeatures(features, maxPartBytes)`, ren funktion: kodad storlek per feature plus ett komma, minst en feature per del, delar om 1 MiB minus 512 byte. `syncLayer(Requester&, header, features, done)`: ryms allt i en del blir det `layer.sync`, annars `layer.syncBegin` och sedan `layer.syncPart` en i taget följt av `layer.syncCommit`. Vid fel eller uppgivande skickas `layer.syncAbort`. Svaret är som för `layer.sync`. |
| `link.h/.cpp` | `class Requester { virtual void request(std::string op, Json body, Done done) = 0; virtual bool ready() const = 0; }`. `class Link : public Requester`, se nedan. |

```cpp
class Link : public Requester {
public:
    Link(glaze::threads::Context& ctx, std::string channel = "polemate.applink",
         std::function<std::chrono::steady_clock::time_point()> now = std::chrono::steady_clock::now);
    void start(HelloParams p);   // connect(kanal, milliseconds::max(), {maxMessage = 4 MiB}); hello köas först
    void stop();
    void request(std::string op, Json body, Done done) override;  // hålls tills hello besvarats
    bool ready() const override;
    void poll();                                  // omsändning vid busy, ny anslutning efter Refused/Permission
    std::optional<std::chrono::steady_clock::time_point> nextDue() const;
    std::uint32_t serverProcessId() const;        // typ enligt glaze_ipc (kontrolleras)
    std::function<void(const HelloInfo&)> onReady;
    std::function<void(const Event&)> onEvent;    // project.changed väcker också busy-kön
    std::function<void(std::string reason)> onDown;
};
```

- **Anslutningen.** `start` gör `connect` med obegränsad väntan. Kanalens I/O-tråd väntar med backoff tills PoleMate startar (backoff-värdena i `Ipc/src/channel_core.h` kontrolleras).
  - Utfallet kommer i `onConnect`. Då skickas `hello` direkt, och ingen annan fråga går före svaret.
  - `onDisconnect` och `server.closing` ger `onDown` och `failAll`, och sedan en ny `connect`.
  - Efter `Refused` eller `Permission` (PoleMate körs som administratör) görs ett nytt försök efter 5 s via `poll`/`nextDue`.
- **Före `hello`-svaret:**
  - En fråga större än `limits.maxMessageBytes` skickas inte (lokalt fel `too_large`).
  - Protokoll ≠ 1 eller `crs_unsupported` ger `onDown` med en tydlig text och ingen ny anslutning förrän nästa start.
- `Done` anropas exakt en gång med en `Response`. Lokala fel har `ok == false` och en egen kod: `disconnected`, `gave_up` eller `too_large`.

### 2.3 `libs/poleMateSync` (namnrymd `kalkyl::polematesync`)

Beroenden: `kalkyl_applink`, `kalkyl_poleview`, `kalkyl_automode`, `kalkyl_poletable`, `kalkyl_projectdb` (för typen `PoleMateLink`). Aldrig `glaze`.

| Fil | Innehåll |
|---|---|
| `selection.h/.cpp` | `selectPoles(before, after)` → `Selection`. Stegen: `poleview::filterMarks(before, after)` → `poleview::changedArea(count, marks, poleview::kMargin)`, som ger ett sammanhängande intervall eller {-1,-1}. Tomma rader (`isEmptyRow`) hoppas över, och rader utan giltiga ändliga N/E inom ±1e8 kommer inte med. Status per rad kommer ur `automode::compareAfter`: Same → "Som före", Changed → "Ändrad", New → "Ny", Ambiguous → "Tvetydig". Spannlängden tas ur tabellen och brytvinkeln ur `automode::breakAngles` (gon). Varje `Pole` bär `rowId` (`PoleRow::id`), radnumret, namnet, E, N och attributen. En rad med `id == 0` hoppas över. |
| `bodies.h/.cpp` | `helloParams(version)`, `keys(prefix)` (`<prefix>-stolpar`, `<prefix>-ledning`), `layerBody(sel, naming, revision, withStyle)`, `layerStyle()`, `routeBody(sel, naming, revision, updateProfile)`, `profileBody(key)`, `pointCloudBody(key)`, `cameraBody(bbox)`, `showBody(keys)`. Allt enligt avsnitt 4, inom manualens tak (§15). |
| `signature.h/.cpp` | FNV-1a 64 (16 hex) över `dumpJson` av kroppen utan `revision`. Lagret räknas utan `style`, ledningen över punkter, titel och beskrivning. |
| `status.h/.cpp` | `enum class Status { Off, NotLinked, WrongProject, Linked }`, `enum class Phase { Idle, Pending, Syncing, Problem }` och `struct View { Status; Phase; std::string text, detail, poleMateProject; bool canLink, canSync, canShow, canUnlink; }`. Texterna står i avsnitt 2.4. |
| `plan.h/.cpp` | `planSync(state, desired, facts)` → en ordnad lista steg: `Layer{withStyle}`, `Route{updateProfile}`, `Profile`, `PointCloud`, `Camera`. `facts` kommer ur `layer.list`/`object.list`: lagret finns, ledningen finns, `profile.present`, `pointCloud`. Ren funktion, testas fall för fall. |
| `controller.h/.cpp` | `Controller(applink::Requester&, now)`. In: `setLink(optional<PoleMateLink>, bool writable)`, `connected(HelloInfo)`, `disconnected(reason)`, `event(Event)`, `polesChanged(Inputs)` (debounce 1,5 s), `link(poleMateName)`, `unlink()`, `syncNow()`, `show()`, `poll()`. Ut: `nextDue()`, `view()`, `onView` och `onStateChanged(const projectdb::PoleMateLink&, Persist)`, där `Persist` är `Quiet` eller `Modified`. Ett pass åt gången; ändras indata medan ett pass pågår körs ett nytt pass med färska indata efteråt ("senaste vinner"). |

### 2.4 Statusmodellen

| Status | När | Glyf | Tooltip och menyns statusrad (exempel) |
|---|---|---|---|
| `Off` | Inget PoleMate, förbindelsen föll, `server.closing`, `Refused`/`Permission`, fel protokoll eller `crs_unsupported` | `off`: grå bågar med ett snedstreck | "Ingen kontakt med PoleMate" (vid Permission: "PoleMate körs som administratör – Kalkyl når det inte") |
| `NotLinked` | Ansluten, inget sparat projektnamn | `unlinked`: blå bågar med ett plus | "PoleMate är igång med ”Exempel” – Kalkyl är inte kopplat" (eller "… inget projekt öppet") |
| `WrongProject` | Ansluten och kopplad, men PoleMates projektnamn ≠ det sparade, inget projekt är öppet eller ett laddas | `wrong`: bågar med ett gult varningsmärke | "PoleMate har ”Annat” öppet – Kalkyl är kopplat till ”Exempel”" |
| `Linked`, `Idle` | Rätt projekt, allt synkat | `ok`: gröna bågar | "Kopplat till ”Exempel” – synkat 14:32" |
| `Linked`, `Pending`/`Syncing` | Debounce pågår, ett pass skickar, busy väntar eller `loading` | `busy`: blå bågar | "Synkar till ”Exempel” …" |
| `Linked`, `Problem` | `view_only`, uppgiven busy, `invalid_*`, `write_failed`, `limit_exceeded` | `problem`: bågar med en röd punkt | "PoleMate har ”Exempel” öppet i Bara titta – inget synkas" |

- **Projektets identitet** är PoleMates projektnamn utan sökväg, jämfört byte för byte efter att blanktecken i början och slutet tagits bort (fråga 2). Namnet kommer i `hello`-svaret och i `project.changed`, vars body har samma form som `project.info`.
- **Övergångar:**
  - start → `Off`
  - `onReady` → `NotLinked`, `WrongProject` eller `Linked`, beroende på jämförelsen
  - `project.changed` → jämför igen. Är projektet skrivbart, inläst och kopplat körs verifiering och synk (avsnitt 5). Med `loading` eller `open: false` väntar alla skrivande frågor.
  - Koppla (från `NotLinked` eller `WrongProject`) → `Linked` och full synk. Bokföringen per objekt nollas när kopplingen byts.
  - Koppla från → `NotLinked`
  - `onDown` → `Off`. Ny anslutning sker av sig själv.
- **Kalkyl-projektet är skrivskyddat** (fråga 11). Status visas. Koppla och Koppla från är släckta. Är projektet redan kopplat synkas det med bokföringen i minnet.

### 2.5 Lagringen (projectdb steg 14)

`dev::kStep14` i `libs/projectdb/dev_migration.h`, `kSchemaVersion = 14` och `kExpectedTableCount` 23 → 25.

```sql
CREATE TABLE polemate_link (
  id INTEGER PRIMARY KEY CHECK (id = 1),
  project_name TEXT NOT NULL,                 -- PoleMate-projektets namn (kopplingen)
  key_prefix TEXT NOT NULL,                   -- t.ex. 'kalkyl-3f9a12c4', slumpat vid kopplingen
  crs INTEGER NOT NULL DEFAULT 3006,
  zoomed INTEGER NOT NULL DEFAULT 0 CHECK (zoomed IN (0, 1)),
  revision INTEGER NOT NULL DEFAULT 0 CHECK (revision >= 0),
  linked_utc TEXT NOT NULL,
  synced_utc TEXT
);
CREATE TABLE polemate_object (
  key TEXT PRIMARY KEY,                       -- AppLink-nyckeln
  role TEXT NOT NULL,                         -- 'poles', 'line'; fri text så att steg 2 kan lägga till roller
  signature TEXT NOT NULL DEFAULT '',
  profile TEXT NOT NULL DEFAULT 'none' CHECK (profile IN ('none', 'requested', 'ready')),
  point_cloud TEXT NOT NULL DEFAULT 'none'
    CHECK (point_cloud IN ('none', 'requested', 'ready', 'failed', 'license_missing', 'no_point_clouds')),
  synced_utc TEXT
) WITHOUT ROWID;
```

API i `project_data.h` (formen `core::Result` som de andra):

```cpp
struct PoleMateObject { std::string key, role, signature, profile = "none", pointCloud = "none", syncedUtc; };
struct PoleMateLink { std::string projectName, keyPrefix; int crs = 3006; bool zoomed = false;
                      std::int64_t revision = 0; std::string linkedUtc, syncedUtc;
                      std::vector<PoleMateObject> objects; };
enum class LinkWrite { Modified, Quiet };
core::Result<std::optional<PoleMateLink>> poleMateLink(ProjectDb& p);
core::Result<void> setPoleMateLink(ProjectDb& p, const PoleMateLink& link, LinkWrite how);  // ersätter allt, en transaktion
core::Result<void> clearPoleMateLink(ProjectDb& p);                                         // Modified
```

- **`Modified`** gäller koppla och koppla från, som är användarens beslut. **`Quiet`** gäller synkens bokföring: den skrivs i arbetskopian utan `markModified()` och följer med vid nästa Spara (fråga 10).
  - Om ProjectDb inte har en väg för en skrivning utan `markModified()` lägger agenten till en smal intern väg och dokumenterar undantaget i `libs/projectdb/CLAUDE.md` (kontrolleras).
  - Går bokföringen förlorad läks den: efter anslutning jämförs alltid `layer.list` och `object.list` med den.
- Båda vägarna kontrollerar `access()`. Ett skrivskyddat projekt ger AccessDenied.
- Tidsstämplarna skrivs som ISO 8601 i UTC. En befintlig hjälpare i core/platform används om den finns (kontrolleras).

### 2.6 Glyfen och klicket

- **Var.** `syncBtn` är en `glaze::ToolButton` med `setGlyphOnly(true)` och `dock = glaze::Dock::Right`. I `main_window.glazeui` adopteras den med `topBar.adopt(syncBtn);` direkt före `topBar.adopt(themeBtn);`. Slutgruppen läggs ut i barnordning från vänster till höger, så glyfen hamnar till vänster om temaknappen. Raderna följer `themeBtn`-mönstret exakt (name, setGlyphOnly, setImg, setToolTip, dock).
- **Menyn.** Med menyposter och utan `setSplit` öppnar hela glyfen menyn, utan pil. Statusraden läggs in i `onLoad` och står alltid kvar, eftersom en knapp utan poster klickar i stället för att öppna. `onDropDown` bygger om posterna före varje öppning (sättet att tömma menyn via `menu()` kontrolleras i `glaze/menu.h`). Posterna:
  - Statusraden (släckt).
  - "Koppla till PoleMate-projektet ”X”" eller "Koppla om till ”X”". Aktiv när PoleMate har ett projekt öppet och Kalkyl-projektet är skrivbart. Bekräftas med `glaze::messageBox` (YesNo): "Koppla Kalkyl-projektet till PoleMate-projektet ”X”? Kalkyl lägger ut de förändrade stolparna ±2 och en ledning där."
  - "Synka nu" (`Linked`). Hoppar över debounce och försöker också `no_point_clouds` och `failed` igen.
  - "Visa i PoleMate" (`Linked` och lagret finns). Gör `camera.set` med `fit.layers` och `raise: false`. PoleMate-fönstret lyfts aldrig (beslut 15).
  - "Koppla från" (kopplat och skrivbart). Bekräftas. Lager och ledning lämnas kvar i PoleMate (fråga 3).
- **Ikonerna** registreras med `GLAZE_REGISTER_ICON` i en ny `src/polemate_icons.cpp` i app-målet, inte i ett statiskt bibliotek. Det är sex ikoner: off, unlinked, wrong, ok, busy och problem.
  - Utgångspunkten är standardikonen Syncs form: `A 12 12 7 180 360 M 16.5 9.5 L 19 12 L 21.5 9.5 A 12 12 7 0 180 M 2.5 14.5 L 5 12 L 7.5 14.5`.
  - Färgen per läge: grå (paper) för off, blå för unlinked och busy, grön för ok. Märket ligger som ett andra lager efter `|`: snedstreck, plus, gul triangel eller röd punkt.
  - Namnen följer makrots regler (kontrolleras). Agenten granskar ikonerna i ett ikonark (`glaze::writeIconSheet` eller `tools/glaze-icons`) i ljust och mörkt läge.
  - Glyfen sätts med `glaze::drawnIcon(namn, storleksklass, IconStyle)`, och tooltipen med `setToolTip(view.detail)` vid varje ny `View`.

### 2.7 Vägen till steg 2 hålls öppen

- **Allmän klient.** `appLink` är inte Kalkyl-specifik. Nya operationer, som stolpgeometri till profilen eller `object.getProfile` för linhöjder, är nya `request(op, body)` utan ändring i transporten. Okända händelser lämnas vidare.
- **Stabila id.** Feature-id är `rad-<row_id>`, samma `row_id` som `clash_pole` och `pole_after` använder. Steg 2 kan knyta data per rad till samma identitet.
- **Nycklar per roll.** Nycklarna är `<prefix>-<roll>` med ett prefix per Kalkyl-projekt, och ledningens nyckel är stabil över tid. Det som steg 2 skickar till profilen kan knytas till samma ledning och prefix.
- **Objekttabell utan låst roll.** `polemate_object` har `role` som fri text. Nya objekt kräver ingen migrering av befintliga kolumner.
- **Utbyggbar planerare.** `planSync` är en lista steg med signatur per objekt. Ett nytt objekt eller steg blir en ny del av planeraren.
- **Ingen förhastad form.** Lagret får ingen stolpgeometri som attribut nu. Steg 2 bestämmer formen. Prenumerationen `object.*` täcker redan `profileReady`.

---

## 3. JSON

- **GlazeUI har ingen JSON-läsare.** Sökningar i `build/_deps/glazeui-src` efter nlohmann, json.hpp, `class Json` och `namespace json` gav inga träffar. Manualens exempel använder `json.hpp`.
- **Förslag: nlohmann/json 3.12.0**, header-only och MIT. Det deklareras i rotens CMakeLists bredvid miniz och efter samma mönster:
  ```cmake
  FetchContent_Declare(nlohmann_json
      GIT_REPOSITORY https://github.com/nlohmann/json.git
      GIT_TAG v3.12.0          # kontrolleras; annars v3.11.3
      GIT_SHALLOW TRUE
      SYSTEM)
  set(JSON_Install OFF CACHE INTERNAL "")
  set(JSON_ImplicitConversions OFF CACHE INTERNAL "")   # tvingar fram uttryckliga get<T>()
  FetchContent_MakeAvailable(nlohmann_json)
  ```
  - Målet är `nlohmann_json::nlohmann_json`, och lokal källa ges med `-DFETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON`.
  - Alternativet är release-arkivet `json.tar.xz` via URL och URL_HASH. Det är mindre att hämta, men mönstret blir ett annat än miniz.
- **Licensen.** I `installer/licens.txt` läggs efter miniz-avsnittet: "Kalkyl innehåller nlohmann/json (MIT-licens), som läser och skriver meddelandena till PoleMate." följt av MIT-texten med Niels Lohmanns copyright-rad ur källans LICENSE.MIT (kontrolleras).
- **Regler för användningen:**
  - Allt som kommer in är främmande indata. Läs med typkontroll och `contains`, och tolka med `allow_exceptions = false`. Ett undantag från nlohmann fångas per meddelande och ger `Invalid`.
  - Utgående text skrivs med `dumpJson` (UTF-8, ogiltiga sekvenser ersätts).
  - JSON-djupet ≤ 32 och inga dubbla nycklar. Vi bygger aldrig sådant.

---

## 4. Exakt vad som skickas

**Koordinater.** Kalkyls N/E är SWEREF 99 TM, som testerna visar (N 6512240,85). Förslag: `crs` 3006 överallt och x = E, y = N (fråga 1). Värdet lagras i `polemate_link.crs`.

### 4.1 `hello`

```json
{"client":"kalkyl","displayName":"Kalkyl","clientVersion":"0.11.0","protocol":{"min":1,"max":1},
 "crs":3006,"capabilities":[],"subscribe":["project.*","layer.*","object.*","server.*"]}
```

`clientVersion` tas ur `libs/version` (namnet på konstanten kontrolleras).

### 4.2 `layer.sync`

Kroppen nedan visas utan stil. Stilen följer bara med när lagret skapas, se 4.3.

```json
{"key":"kalkyl-3f9a12c4-stolpar","name":"Kalkyl – Exempel – stolpar","geometry":"point","z":false,
 "format":"shp","crs":3006,"revision":7,
 "fields":[
   {"name":"STOLPNR","type":"string","width":32},
   {"name":"RAD","type":"integer","width":9},
   {"name":"STATUS","type":"string","width":16},
   {"name":"Z_MARK","type":"double","width":12,"decimals":3},
   {"name":"Z_FAS2","type":"double","width":12,"decimals":3},
   {"name":"SPANN","type":"double","width":12,"decimals":2},
   {"name":"BRYTV","type":"double","width":12,"decimals":2},
   {"name":"AH","type":"double","width":12,"decimals":3},
   {"name":"AV1","type":"double","width":12,"decimals":3},
   {"name":"AV2","type":"double","width":12,"decimals":3},
   {"name":"AV3","type":"double","width":12,"decimals":3},
   {"name":"LKL","type":"string","width":32}],
 "features":[
   {"id":"rad-118","geometry":{"type":"Point","coordinates":[674032.125,6580822.400]},
    "attributes":{"STOLPNR":"STO380","RAD":38,"STATUS":"Ändrad","Z_MARK":41.2,"Z_FAS2":null,
                  "SPANN":62.5,"BRYTV":3.12,"AH":null,"AV1":9.5,"AV2":null,"AV3":null,"LKL":"N"}}]}
```

- **Lagrets namn** är "Kalkyl – <Projektnamn> – stolpar". Projektnamnet tas ur Dokumentation (`kProjectNameKey`), annars ur filnamnet utan ändelse. Namnet blir högst 128 byte och kapas på en UTF-8-gräns. PoleMate behåller användarens namn om lagret döpts om.
- **Fältens mappning:** `STOLPNR` = `pole`, `RAD` = radnummer från 1, `Z_MARK` = `height` (Koordinat Z), `Z_FAS2` = `zFas2`, `SPANN` = `spanM`, `BRYTV` = brytvinkeln i gon, `AH`/`AV1`/`AV2`/`AV3` = `ah`/`av`/`av2`/`av3`, `LKL` = `lkl`.
- **Värdena.** Tomt i Kalkyl blir `null`. Tal tolkas med poleTables talfunktion (kontrolleras) ur kanonisk decimaltext. Text kapas till fältets bredd i byte på en UTF-8-gräns.
- **Svaret** ger `created`, `revision`, `counts`, `changedBbox` och `bbox`. `bbox` används till första zoomningen.
- **Över 1 MiB** kodad JSON går lagret som `layer.syncBegin`/`syncPart`/`syncCommit` (2.2).

### 4.3 Stilen

Stilen skickas bara när lagret skapas, alltså när det saknas i `layer.list`. Enligt manualen §8 behåller ett befintligt lager sin stil när `style` utelämnas, så användarens ändringar i PoleMate står sig.

Stilen är kategoriserad på STATUS. Färgerna är Kalkyls ur `libs/poleGrid/pole_grid.cpp`: Ändrad `#D25A8C`, Ny `#46AA5A`, Som före `#808080` och Tvetydig `#E0A030`. Symbolen är `builtin:circle` 2 mm med svart kontur (`widthRatio` 0.1). Etiketten visar stolpnumret. Uttrycket är fältnamnet inom citattecken, så i koden skrivs det som en rå strängliteral:

```cpp
Json point(const char* fill) {
    return {{"symbol", "builtin:circle"}, {"size", 2.0}, {"unit", "mm"}, {"fill", fill},
            {"outline", {{"color", "#000000"}, {"widthRatio", 0.1}}}};
}
Json paint(const char* fill) {
    return {{"point", point(fill)},
            {"line", {{"color", fill}, {"widthMm", 0.5}, {"dash", Json::array()}, {"dashOffsetMm", 0.0}}},
            {"polygonFill", {{"enabled", false}, {"color", "#80808060"}}}};
}
Json category(const char* value, const char* fill) {
    return {{"value", {{"type", "string"}, {"value", value}}}, {"legend", value}, {"paint", paint(fill)}};
}
// style = {pmStyle 1, kind "vector", scale {min null, max null}, paint {opacity 1.0, base paint("#808080"),
//          attribute {mode "categorized", expression R"("STATUS")", categories [...], classes [], ramp [],
//          fallback "base"}, label {...}}}
j["paint"]["label"] = {{"enabled", true}, {"expression", R"("STOLPNR")"}, {"placement", "point"}, {"collide", true}};
```

Etiketternas textstorlek och skalgräns är en inställning i PoleMate. Förvalet döljer etiketter i skalor över 1:5000.

### 4.4 `object.sync` (ledningen)

```json
{"key":"kalkyl-3f9a12c4-ledning","kind":"overheadLine","title":"Kalkyl – Exempel",
 "description":"Synkad från Kalkyl: förändrade stolpar ±2 i Stolptabell efter.",
 "voltageId":7,"corridorWidth":0,"crs":3006,"revision":7,"updateProfile":false,
 "points":[[674032.125,6580822.400],[674088.750,6580850.210],[674140.000,6580871.500]]}
```

- **Spänningsnivån** (beslut 9) är Sammanslagningens spänningsnivå (Um i kV, `clash_settings`, samma tolkning som `clash_input` gör) när den är ifylld, annars 420 kV. `voltageId` är id:t för posten i `catalog.voltages` vars `constructionKv` är lika med den nivån (Um, till exempel 420 för ett nät på 400 kV), annars den vars `nominalKv` är lika (handtestet 2026-12-16: `nominalKv` ensam hittade inte 420). Katalogen hämtas en gång per anslutning (7 ovan är bara ett exempel). Finns nivån inte i katalogen skickas 0 och det loggas. `corridorWidth` är 0. En ändrad spänningsnivå i Sammanslagningen är en ändring som ger synk (ingår i ledningens signatur), och Inputs får spänningsnivån.

- **Punkterna** följer tabellordningen, med en brytpunkt vid varje stolpe i urvalet. De är 2D. Två punkter i följd med samma läge slås ihop.
- **Färre än två punkter** ger ingen sändning. Ledningen lämnas orörd och tooltipen säger varför (fråga 4).
- **När den skickas.** Bara när ledningen saknas i `object.list` eller när signaturen (punkter, titel, beskrivning) har ändrats.
- **`updateProfile`** är `false` när ledningen skapas och `true` när en befintlig ledning ändras. PoleMate bygger då om profilen med samma parametrar (fråga 7).
- **Svaret** innehåller också `profileStale`. Det loggas.

### 4.5 `object.profile`

Den skickas bara när ledningen skapas, eller när den finns utan profil och Kalkyl aldrig begärt någon:

```json
{"key":"kalkyl-3f9a12c4-ledning","sideLines":[2,4,6,8,10,12]}
```

`stepInterval` utelämnas, så en ny profil får PoleMates förval 1 m (fråga 6). Svaret är `{key, created}`. Profilen byggs i bakgrunden och meddelas med `object.profileReady`.

### 4.6 `object.pointCloud` (skuggningen)

```json
{"key":"kalkyl-3f9a12c4-ledning"}
```

- **När.** Efter `object.profileReady` för vår nyckel, och i varje pass där `object.list` visar att ledningen har profil men inget punktmoln (beslut 8: försök varje gång).
- **Förval.** Klasserna och `thinGround` utelämnas, så PoleMates förval gäller.
- **Utfall.** Svaret är `{key, queued: true}`. Därefter kommer `object.pointCloudReady {key, ok, message?}`, som ger `ready` eller `failed`.
- **Fel visas inte.** `license_missing`, `no_point_clouds`, `invalid_state` och `pointCloudReady` med `ok: false` loggas bara. De påverkar varken glyfen, tooltipen eller passets utfall.

### 4.7 `camera.set`

Första gången lager skapas i PoleMate (lagrets svar har `created: true`, `zoomed` är 0 och `bbox` är inte null):

```json
{"crs":3006,"fit":{"bbox":[674032.125,6580822.400,674140.000,6580871.500]},"flat":true,"northUp":true,"raise":false}
```

Efter det sätts `zoomed = 1`. "Visa i PoleMate" skickar `{"fit":{"layers":["kalkyl-3f9a12c4-stolpar"]},"raise":false}`.

### 4.8 Verifiering

`layer.list {}` och `object.list {}` skickas efter `onReady`, efter `project.changed` med `editable: true`, efter "Synka nu" och efter `unknown_key`. Svaren, filtrerade på våra nycklar, blir `facts` till `planSync`. Det följer manualens §8 om att stänga utan att spara.

---

## 5. När synken sker och hur fel visas

### 5.1 Utlösare

1. **`onReady`.** Status sätts. Är projektet kopplat, rätt, skrivbart och inte under laddning körs verifiering och sedan ett pass.
2. **`project.changed`.** Projektets läge uppdateras, busy-kön väcks och status beräknas om. Med `editable` gäller samma sak som `onReady`. Med `loading` eller `open: false` väntar skrivandet.
3. **Kalkyl ändrar stolpar.** Efter varje lyckad `savePoles` i `MainWindow` (Stolptabell efter och före, eftersom urvalet beror på båda), efter import, efter kopiering före → efter, när Projektnamn ändras och när Sammanslagningens spänningsnivå ändras. Då anropas `controller.polesChanged(inputs)`, som har en debounce på 1,5 s efter den senaste ändringen (fråga 13).
   - Inputs är före- och efter-raderna ur `projectdb::poles(p, Stage::…)` (enumnamnen kontrolleras), projektnamnet och om projektet är skrivbart.
   - Agenten kontrollerar att alla vägar som skriver `pole_before`/`pole_after` går genom `savePoles` eller får ett eget anrop.
4. **"Synka nu".** Verifiering och pass direkt.
5. **`object.profileReady`** för vår nyckel → `object.pointCloud`.
6. **`layer.removed` eller `object.removed`** för vår nyckel med `source: "user"`. Objektet markeras som saknat och skapas igen vid nästa Kalkyl-ändring eller "Synka nu", inte direkt (fråga 12).
7. **Andra händelser.** `layer.changed`/`object.changed` med `source: "user"` ignoreras, för stil och namn är användarens. Vid `server.closing` eller tappad förbindelse blir status `Off` och klienten ansluter igen.

### 5.2 Ett pass

Ordningen:

1. Verifiering vid behov.
2. Ledningen.
3. Profilen (eller skuggningen).
4. Lagret (en del eller flera).
5. Kameran.

- Ledningen skickas före lagret, så att punktlagret hamnar överst i PoleMates lagerordning och etiketterna syns ovanpå linjen (handtestet 2026-12-16).

- Allt skickas i följd: nästa steg först när svaret på det förra kommit.
- `revision` ökas en gång per pass som skickar något, och samma värde skickas i lagret och ledningen.
- Efter varje lyckat steg uppdateras bokföringen (signatur, profilens och skuggningens läge, `zoomed`, `synced_utc`) och sparas tyst via `onStateChanged`.
- Ett identiskt andra pass skickar ingenting, eftersom signaturerna och fakta stämmer.

### 5.3 Fel

| Fel | Visning | Åtgärd |
|---|---|---|
| `busy` | Ingen. Fasen `Syncing` | `Link` skickar om (avsnitt 2.2). Efter 60 s blir fasen `Problem` med texten "PoleMate var upptaget – välj Synka nu" |
| `view_only` | `Problem`: "PoleMate har ”X” öppet i Bara titta – inget synkas" | Vänta på `project.changed` med `editable: true` |
| `no_project` | `WrongProject`: "Inget projekt öppet i PoleMate" | Vänta på `project.changed` |
| `unknown_key`, `unknown_sync` | Ingen | Objektet markeras som saknat. Verifiering och samma steg en gång till i passet, aldrig i en slinga |
| `license_missing`, `no_point_clouds` (skuggningen) | Ingen | Loggas. Försöks igen i nästa pass (beslut 8) |
| `invalid_state` (punktmoln utan profil) | Ingen | Vänta på `object.profileReady` |
| `invalid_argument`, `invalid_style`, `limit_exceeded`, `write_failed`, `transform_failed`, `bad_request`, lokalt `too_large` | `Problem` med PoleMates `message` | `gfx::log` med kod, `path` och `details`. Inget nytt försök förrän nästa ändring eller "Synka nu" |
| `crs_unsupported` eller fel protokoll i `hello` | `Off` med texten | Ingen ny anslutning förrän Kalkyl startas om |
| Förbindelsen föll | `Off` | Obesvarade frågor får `disconnected`. Klienten ansluter igen |

Bakgrundsfel ger aldrig en modal ruta. De syns i glyfen, i tooltipen och på menyns statusrad. Bara kopplingens bekräftelse är modal.

---

## 6. Agenterna och deras filer

Högst fyra parallella Sonnet-agenter. Faserna följer beroendena. Varje agent har sitt eget byggträd, som raderas efteråt.

### Fas 1 (parallellt)

**Agent A – appLink och JSON** (`build-applink`). Filer:
- `libs/appLink/**` (nytt) och `libs/appLink/CLAUDE.md`
- raden i `libs/CMakeLists.txt`, efter `core` (beroendekommentaren uppdateras)
- `libs/CLAUDE.md` (radens text)
- rotens `CMakeLists.txt`: nlohmann och `VERSION 0.11.0`
- `installer/licens.txt`
- `tests/CMakeLists.txt`: `kalkyl_add_test(applink applink_test.cpp kalkyl_applink)` och `kalkyl_add_test(applink_link applink_link_test.cpp kalkyl_applink)` med `set_tests_properties(applink_link PROPERTIES TIMEOUT 30 SKIP_RETURN_CODE 77)`
- `tests/applink_test.cpp`, `tests/applink_link_test.cpp`
- `tests/CLAUDE.md` (egna rader)
- rotens CLAUDE.md, raden om teknik: JSON och glaze_ipc

Klar när målen bygger och `ctest -R applink` är grönt.

**Agent C – projectdb steg 14** (`build-projectdb`). Filer:
- `libs/projectdb/dev_migration.h` (`kStep14`)
- `project_db.h` (`kSchemaVersion`)
- `project_db.cpp` (`kExpectedTableCount = 25`, steget i migreringen)
- `project_data.h/.cpp` (API:t i 2.5)
- `libs/projectdb/CLAUDE.md`
- `tests/projectdb_test.cpp`

Klar när `ctest -R projectdb` är grönt. Agenten rapporterar sin text till `tests/CLAUDE.md` i slutsvaret.

**Agent D1 – glyfen och ikonerna, utan logik** (`build-ui`). Filer:
- `src/polemate_icons.cpp` (nytt) och raden i `src/CMakeLists.txt`
- `src/windows/main_window.glazeui` och `main_window.h`, bara regionen (`syncBtn`)

Glyfen ska synas med ikonen off, tooltipen "Ingen kontakt med PoleMate" och en släckt statusrad i menyn. Klar när `kalkyl` och de befintliga testerna bygger och är gröna, och ikonarket är granskat i ljust och mörkt läge.

### Fas 2 (efter fas 1)

Samordnaren konfigurerar först `build`, så att `build/_deps/nlohmann_json-src` finns.

**Agent B – poleMateSync** (`build-polematesync`). Filer:
- `libs/poleMateSync/**` (nytt) och `libs/poleMateSync/CLAUDE.md`
- raden i `libs/CMakeLists.txt`, efter `projectdb` och före GUI-biblioteken
- `libs/CLAUDE.md` (radens text)
- `tests/CMakeLists.txt`: `kalkyl_add_test(polematesync polematesync_test.cpp kalkyl_polematesync)`
- `tests/polematesync_test.cpp`
- `tests/CLAUDE.md`: egna rader och projectdb-raderna ur Agent C:s rapport

Klar när `ctest -R "polematesync|applink|projectdb"` är grönt.

### Fas 3 (efter fas 2)

**Agent D2 – kopplingen i huvudfönstret** (`build-ui`). Filer:
- `src/windows/main_window.h` (utanför regionen: `poleMate_` som `unique_ptr` till Link och Controller, `syncTimer_`, handlers) och `main_window.cpp`: onLoad, efter savePoles, menyn, timern, View → glyf och tooltip, `onStateChanged` → `projectdb::setPoleMateLink`, bekräftelserna
- `src/CMakeLists.txt`: länka `kalkyl_applink`, `kalkyl_polematesync` och `glaze_ipc`
- `src/CLAUDE.md`, `src/windows/CLAUDE.md`
- rotens CLAUDE.md: tabellen över delar
- `doc/plans/CLAUDE.md`: planens rad
- `doc/CLAUDE.md`: nämn `APPLINK_MANUAL.md`
- `TODO.md`

Klar när hela bygget och hela `ctest` är gröna och den manuella listan i 7.5 är lämnad till användaren.

**Delade filer:** `libs/CMakeLists.txt`, `libs/CLAUDE.md`, `tests/CMakeLists.txt`, `tests/CLAUDE.md`, `src/CMakeLists.txt`, `src/windows/main_window.h` och rotens CLAUDE.md har exakt en ägare per fas, enligt listan ovan.

---

## 7. Tester

Alla med ctest och syntetiska data.

### 7.1 `applink_test` (ren)

- **Kuvertet.** Text och fält kontrolleras genom att läsa tillbaka. `parseIncoming` testas för svar med ok och med fel (`retryAfterMs`, `path`, `details`), för en händelse, för en okänd `type`, för trasig JSON och för fel typer.
- **`RequestTable`:**
  - id från 1, unika bland obesvarade och nytt id vid omsändning
  - busy med 500 ms förval, golvet 50 ms och angivet värde
  - `wakeAll`, uppgivet efter 60 s och svar på okänt id
  - taket 256 och `failAll`.
- **`hello`.** Kroppen exakt, `parseHello` med och utan `limits`, och protokoll ≠ 1.
- **`classify`** för alla koder i manualen §12 och för en okänd kod.
- **`splitFeatures`.** Gränsen exakt, minst en feature per del och ingen del över gränsen.
- **`syncLayer`** med en falsk `Requester`. En del ger `layer.sync`. Flera delar ger begin, part (en i taget) och commit. Ett fel i en del ger abort.

### 7.2 `applink_link_test` (kanalen)

En falsk AppLink-server byggs av `glaze::ipc::Server` på `uniqueName("kalkyl-test")` och en egen testkontext, en kö som testslingan tömmer (de virtuella metoderna i `Threads/include/glaze_threads/context.h` kontrolleras). Klockan injiceras. Fallen:
- `hello` är första meddelandet och inget annat går före svaret.
- Svar i omvänd ordning paras ihop rätt.
- Busy följt av ok ger nytt id.
- `project.changed` väcker kön.
- En händelse når `onEvent`.
- Servern stängs: `onDown`, obesvarade får `disconnected`, och klienten ansluter igen när servern lyssnar på nytt.

Går kanalen inte att skapa avslutas testet med kod 77. TIMEOUT 30. Varje väntan har en deadline på 5 s.

### 7.3 `polematesync_test`

- **Urvalet.** Tolv rader där rad 6 ändrats ger raderna 4–8. Tomma rader och rader utan N/E kommer inte med. Statusarna mappas rätt. Inga ändringar ger tomt urval.
- **Kropparna:**
  - fältnamn ≤ 10 byte enligt `[A-Za-z][A-Za-z0-9_]*`, bredderna, `null` för tomma värden
  - `rad-<id>`, `[E, N]` och namnet kapat till ≤ 128 byte på en UTF-8-gräns
  - etikettuttrycket är `R"("STOLPNR")"` och kategorierna stämmer
  - ledningen: dubbletter slås ihop, färre än två punkter ger ingen ledning, nycklarna följer mönstret.
- **Signaturen** är stabil och oberoende av `revision`.
- **`planSync`:**
  - Första passet skapar lager med stil, ledning, profil och kamera.
  - Ett identiskt pass ger inget.
  - Ändrat attribut ger bara lagret, utan stil.
  - En flyttad stolpe ger lagret och ledningen med `updateProfile: true`, men ingen profil och ingen kamera.
  - Ett lager som saknas i listan ger lagret med stil.
  - En ledning som saknas ger ledning och profil.
- **`Controller`** med falsk `Requester`:
  - status för annat projekt, inget projekt, ej kopplat och rätt projekt
  - Koppla och Koppla från med rätt `Persist`
  - debounce (ändringar vid t och t + 1 s ger förfallotid t + 2,5 s)
  - "senaste vinner" under ett pass
  - `unknown_key` ger nytt försök en gång
  - skuggningens fel (`license_missing`, `no_point_clouds`) ändrar inte `View` och försöks igen i nästa pass
  - `voltageId` ur en falsk `catalog.voltages` (420 kV finns, och saknas → 0)
  - `view_only` ger `Problem`, och `profileReady` ger `pointCloud`
  - zoom bara första gången, och ett skrivskyddat projekt.

### 7.4 `projectdb_test`

- **`testMigrateFromStep13`.** En fil byggs med steg 1–13, `user_version` 13 och några rader i `pole_after`. Kontrollera: senaste `user_version`, 25 tabeller, tomma nya tabeller, orörda gamla data, och att en sparad koppling står kvar efter publicering och omöppning.
- **Tur och retur** för `PoleMateLink` med två objekt.
- **`Quiet`** markerar inte projektet som ändrat. **`Modified`** gör det.
- **Skrivskyddat** projekt ger AccessDenied.
- **`clearPoleMateLink`** tömmer båda tabellerna.

### 7.5 Manuell provning (användaren, med ett riktigt PoleMate och ett syntetiskt projekt)

Inget PoleMate igång (off) → PoleMate startas (unlinked) → koppla → lager, ledning och zoom syns, profilen blir klar och skuggningen startas eller ger ett besked → ändra en stolpe → synk efter cirka 1,5 s → öppna ett annat projekt i PoleMate (wrong) → Bara titta (problem) → stäng PoleMate utan att spara och öppna igen (allt synkas igen) → "Visa i PoleMate" zoomar kartan till lagret → koppla från.

---

## 8. CLAUDE.md-uppdateringar

| Fil | Ändring |
|---|---|
| Rotens `CLAUDE.md` | Raden om teknik: nlohmann/json via FetchContent och glaze_ipc (A). Tabellen över delar: `libs/appLink` och `libs/poleMateSync` (D2) |
| `libs/CLAUDE.md` | Rader för appLink (A) och poleMateSync (B) |
| `libs/appLink/CLAUDE.md` (ny) | Filerna, den främmande indatan, Requester och Link, busy-reglerna, synk i delar och att `glaze` aldrig länkas |
| `libs/poleMateSync/CLAUDE.md` (ny) | Urvalet, kropparna och fälten, stilen som bara skickas när lagret skapas, signaturerna, statusmodellen, passets ordning, Persist och vägen till steg 2 |
| `libs/projectdb/CLAUDE.md` | Steg 14, de två tabellerna, 25 tabeller, `LinkWrite::Quiet` som skrivet undantag och migreringstestet |
| `tests/CLAUDE.md` | applink, applink_link (kod 77, egen testkontext) och polematesync, plus raderna för projectdb |
| `src/CLAUDE.md` | `polemate_icons.cpp` och de nya länkarna |
| `src/windows/CLAUDE.md` | `syncBtn` före `themeBtn`, menyn i `onDropDown`, `syncTimer_` (en gång, startas om), var `polesChanged` anropas och `onStateChanged` → projectdb |
| `doc/plans/CLAUDE.md` | Planens rad |
| `doc/CLAUDE.md` | Nämn `APPLINK_MANUAL.md` (PoleMates manual för AppLink) |

---

## 9. Beslut (användaren 2026-12-16)

1. **Koordinatsystemet:** SWEREF 99 TM, EPSG 3006, lagrat per koppling.
2. **Kopplingen** jämförs bara med PoleMate-projektets namn.
3. **Koppla och koppla från** görs i glyfens meny, med bekräftelse. Vid Koppla från lämnas lagret och ledningen kvar i PoleMate.
4. **Kalkyl skapar och uppdaterar, aldrig raderar.** Ett tomt urval synkas som ett tomt lager. Med färre än två stolpar lämnas ledningen orörd. Att radera är användarens sak.
5. **Metadata per stolpe:** STOLPNR, RAD, STATUS, Z_MARK, Z_FAS2, SPANN, BRYTV, AH, AV1–AV3 och LKL.
6. **Profilen:** sidolinjerna 2, 4, 6, 8, 10 och 12 m. `stepInterval` utelämnas (PoleMates förval).
7. **Flyttad stolpe:** `object.sync` med `updateProfile: true`. PoleMate sköter profil och skuggning.
8. **Skuggningen** försöks i varje pass där den saknas. Inga fel visas, de loggas bara.
9. **Spänningsnivån** är Sammanslagningens spänningsnivå när den är ifylld, annars 420 kV (`voltageId` ur `catalog.voltages`). Ledningsgatan är 0.
10. **En synk mot PoleMate är ingen ändring** i Kalkyl-projektet. Bokföringen skrivs tyst (`LinkWrite::Quiet`) och följer med vid nästa Spara. Bara Koppla och Koppla från markerar projektet som ändrat.
11. **Skrivskyddat Kalkyl-projekt:** spelar ingen roll för användaren. Förslaget gäller (status visas, Koppla och Koppla från släckta).
12. **Lager eller ledning som användaren tagit bort i PoleMate** skapas igen vid nästa ändring i Kalkyl eller "Synka nu".
13. **Fördröjning:** 1,5 s efter den senaste sparade ändringen.
14. **Stilen:** cirkel 2 mm, Kalkyls färger efter STATUS, etiketten STOLPNR. Stilen skickas bara när lagret skapas.
15. **Kameran:** zoom bara första gången. "Visa i PoleMate" uppdaterar bara kameran (zoomar till lagret). PoleMate-fönstret lyfts aldrig.

---

## 10. Tillägg ur handtestet: Koordinat Z mark från PoleMate

Ur handtestet 2026-12-16. Koordinat Z mark i Stolptabell efter kan hämtas ur PoleMates profil.

### 10.1 Beslut (användaren)

- **Tre lägen** för Koordinat Z mark i efter:
  - som Stolptabell före,
  - manuellt (skrivet, får ändringsfärgen),
  - hämtat från PoleMate (får ändringsfärgen och synkcirkeln i cellen, som Σ i de uträknade cellerna).
- **Raderar man** värdet i efter blir det värdet i Stolptabell före igen. Det gäller bara Koordinat Z mark.
- **Skriver man** i cellen blir den manuell: synkcirkeln försvinner och ändringsfärgen syns.
- **Ett värde från PoleMate räknas som en ändring.** Raden blir Ändrad, och urvalet Förändrade ±2 får växa.
- **Hämta från PoleMate** finns i snabbmenyn i Stolptabell efter, bara när PoleMate är igång, rätt projekt är kopplat och linjen är synkad med en färdig profil. Den gäller de markerade raderna (eller den högerklickade) som ligger på linjen. Andra rader hoppas över.
- **Flyttas en stolpe** med värde från PoleMate hämtas Z mark om automatiskt. Det sker när PoleMate har byggt om profilen (`object.profileReady`).

### 10.2 Hur höjden hämtas

- `object.getProfile` med `{"key": <ledningens nyckel>, "crs": 3006}`, utan `every`, `from`, `to` och `sideLines` (manualen, avsnittet om `object.getProfile`). Varje brytpunkt har en egen rad i `centerLine`, och linjen har en brytpunkt per stolpe.
- Varje begärd stolpe paras med raden i `centerLine` vars x och y ligger närmast stolpens E och N, inom 0,01 m. Saknas en sådan rad, eller är `z` null, hoppas stolpen över.
- Stolparna är de i det urval vars ledning PoleMate har nu: urvalet i det senaste passet där ledningens signatur stämde med bokföringen eller där `object.sync` för ledningen lyckades.
- `z` blir kanonisk decimaltext med tre decimaler, avrundad halvt bort från noll (till exempel "47.512").
- `invalid_state` (profilen byggs) och andra fel loggas, och inga värden ges. Inga felrutor.

### 10.3 Gränssnitten

**`poleTable`** (`PoleRow`):
- `bool zMarkPoleMate = false;` – Koordinat Z mark är hämtad från PoleMate. Inget fält. Det syns aldrig i urklipp, `displayText` eller jämförelsen med före, och följer med i `operator==`. Alltid falskt i Stolptabell före.
- `applyEdits`: en ändring av `kHeight` sätter `zMarkPoleMate = false`.

**`autoMode`**:
- `void fillEmptyHeights(const std::vector<PoleRow>& before, std::vector<PoleRow>& after)`: varje rad i efter med tom Koordinat Z mark, som parats med en rad i före (samma parning som `compareAfter`) där Koordinat Z mark är ifylld, får före-radens text, och `zMarkPoleMate = false`. Andra rader är orörda.

**`projectdb`** (steg 15, user_version 14 → 15):
- `ALTER TABLE pole_after ADD COLUMN z_mark_source TEXT;` med `'polemate'` eller NULL.
- `pole_after` läser och skriver flaggan. `copyBeforeToAfter` ger NULL. Före har ingen sådan kolumn. Antalet tabeller är oförändrat.
- Migreringstest `testMigrateFromStep14` och tur och retur för flaggan.

**`poleMateSync`** (`Controller`):
- `struct GroundHeight { std::int64_t rowId; std::string zText; };`
- `std::vector<std::int64_t> groundRowIds() const`: radernas id i urvalet som PoleMates ledning har nu (10.2). Tomt när hämtning inte går.
- `View::canFetchGround`: status Linked, ingen Problem-fas, ledningen finns med profilen klar och `groundRowIds()` inte tomt.
- `bool fetchGround(std::vector<std::int64_t> rowIds)`: begär höjderna för de id som finns i `groundRowIds()`. Falskt (inget skickas) när `canFetchGround` är falskt eller inget id finns på linjen. Svaret går till `onGroundHeights(heights, false)`.
- `std::function<void(const std::vector<GroundHeight>&, bool automatic)> onGroundHeights`.
- Automatiskt: när `object.profileReady` kommer för vår ledning hämtas höjderna för raderna i `Inputs::after` som har `zMarkPoleMate` och ligger på linjen. Svaret går till `onGroundHeights(heights, true)`. Inga sådana rader ger ingen begäran.
- En hämtning går vid sidan av passen och stör dem inte. Den är ingen ändring i Kalkyl-projektet från controllerns sida. Det är fönstret som sparar raderna.

**`poleGrid`**:
- `CellLook::fromPoleMate`: Koordinat Z mark i efter med `zMarkPoleMate`. Cellen får synkcirkeln (`glaze::drawnIcon("PoleMateOk", 16, ...)` som i namnlisten) i stället för Σ, och tooltipen får raden "Hämtad från PoleMate". Ändringsfärgen kommer som vanligt ur jämförelsen.

**Huvudfönstret**:
- Snabbmenyn i Stolptabell efter (`addMenuItems`) får "Hämta från PoleMate" när `view().canFetchGround` är sant och någon markerad rad (eller den högerklickade) har ett id i `groundRowIds()`.
- `onGroundHeights`: värdena skrivs i raderna i efter med `zMarkPoleMate = true` (automatiskt bara de som skiljer sig), och raderna sparas med `savePoles(After)` som en vanlig ändring. Inga värden ger ingen sparning.
- `PoleGrid::save()` i efter kör `fillEmptyHeights(before, rows)` före sparningen, så att en raderad Z mark blir före-värdet, och tabellen visar resultatet. (Planen sa `savePoles(After)` i fönstret, men där är raderna `const` och tabellen hade visat det gamla värdet.)

### 10.4 Agenterna

- **Agent E – data** (`build-zmark-data`): `libs/poleTable` (utom fältet i `PoleRow`, som samordnaren lägger in), `libs/autoMode`, `libs/projectdb` och deras CLAUDE.md, `tests/poletable_test.cpp`, `tests/automode_test.cpp`, `tests/projectdb_test.cpp` och `tests/CLAUDE.md`.
- **Agent F – hämtningen** (`build-zmark-sync`): `libs/poleMateSync` och dess CLAUDE.md, och `tests/polematesync_test.cpp`. Rapporterar sin text till `tests/CLAUDE.md`.
- **Agent G – tabellen och fönstret** (`build-zmark-ui`), efter E och F: `libs/poleGrid` och dess CLAUDE.md, `tests/polegrid_test.cpp`, `src/windows/main_window.h/.cpp` och `src/windows/CLAUDE.md`.

---

## 11. Avvikelser i det färdiga

Det som blev annorlunda än planen ovan. Bibliotekens CLAUDE.md beskriver det färdiga.

- **API-namnen i 2.3.** Controller har `tick()` (inte `poll()`), `setInputs`, `onUnlinked` och `onDueChanged`. Persist är `projectdb::LinkWrite` rakt av. Nycklarna kommer ur `poleKey` och `lineKey` (inte `keys(prefix)`). Koppla från går genom `onUnlinked`, som fönstret låter anropa `clearPoleMateLink`. `View` har bara `text` (menyns statusrad och glyfens tooltip), inte `detail`, och dessutom `linkedProject` och `canFetchGround`.
- **Timern (2.1).** Det är fortfarande en engångstimer som startas om, men medan en fråga är obesvarad startas den högst 250 ms fram, så att `Link::poll` skickar om efter busy. Link säger inte till när en omsändning väntar.
- **Kameran (4.7).** Kartan zoomar första gången lagret får innehåll: `created`, eller allt tillagt (`counts.added == counts.total > 0`). Ett lager som först var tomt zoomar alltså när det får stolpar.
- **Passets ordning (5.2).** Ledningen, profilen eller skuggningen före lagret, så att punktlagret ligger överst (handtestet).
- **Spänningsnivån (4.4).** `voltageId` söks på `constructionKv` och sedan `nominalKv` (handtestet). Talet tolkas som i Sammanslagningen (`tabletext::parseDecimal`).
- **`profileReady`** startar ett nytt pass, som begär skuggningen, i stället för att skicka `object.pointCloud` direkt.
- **Koordinat Z mark (10.3).** `fillEmptyHeights` körs i `PoleGrid::save()`, inte i fönstrets `savePoles`.
