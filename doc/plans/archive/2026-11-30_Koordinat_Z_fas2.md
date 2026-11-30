# Koordinat Z mark och Koordinat Z inf.FAS2 i stolptabellerna

- **Datum:** 2026-11-30.
- **Status:** godkänd 2026-11-30. Frågorna i avsnitt 0 är avgjorda.
- **Version:** 0.7.0 står i `project(Kalkyl VERSION 0.7.0` i rotens `CMakeLists.txt`. Planen och agenterna rör den aldrig. Användaren bestämmer om en ny version.
- **Underlag:**
  - Koden: `libs/poleTable`, `libs/tableText`, `libs/autoMode`, `libs/poleGrid`, `libs/projectdb`, `libs/poleImport`, `src/windows/main_window.*` och `src/windows/pole_import_dialog.glazeui`. Utan ändring: `libs/poleView`, `libs/lineHeight`, `libs/sheetGrid` och `libs/systemdb`.
  - GlazeUI v0.11.1: `build/_deps/glazeui-src/MANUAL.md` (avsnitten `widget-data-grid`, `widget-list-view`, `tooltip` och `glaze-render`) och källan `Glaze/widgets/src/widgets/column_panel.cpp` (`fittedW`, `headerLineCount`, `toolTipAt`) och `data_grid.cpp` (`toolTipAt`).
  - De arkiverade planerna `2026-11-27_Filter_stolptabell_efter.md` (avsnitt 16, Av per fas) och `2026-11-27_Linhojder.md` (steg 8, radernas id).
- **Bindande:** API:t i avsnitt 6, texterna i avsnitt 7 och raderna i `.glazeui` i avsnitt 8. Namn, signaturer och texter följs ordagrant. Behöver ett paket ändra en signatur säger det till i rapporten, och samordnaren beslutar.

---

## 0. Frågorna (avgjorda)

Användaren 2026-11-30: Koordinat Z inf.FAS2 är ett eget fält som man fyller i, för sammanslagningen. Det har inget med stolptabellernas data att göra (Banken, Excel, jämförelsen med före). Vid inklistring används fälten som de står, och användaren styr var blocket hamnar.

Besluten är rekommendationerna i tabellen, med två ändringar:
- **Ö2:** rubrikens tooltip är exakt "Kedjeinfästning FAS2", utan förklaring (7.1).
- **Inklistringen (K15):** positionell som i alla kolumner. Det är ingen risk, eftersom användaren styr.
- **Ö6, K12, 6.6 och 10.6 utgår:** "Koordinat Z mark" är bara ett visningsnamn, så att användaren ser vad som efterfrågas. Importen letar efter samma kolumner som förut, och `libs/poleImport/recognize.cpp` ändras inte. Bara visningsnamnet (`columnName`, förhandsvisningens rubrik) och de tester som innehåller namnet ändras.

**Ändringar efter handtestet (2026-11-30), går före resten av planen:**
- **Namnet** är "Koordinat Z FAS2" (rubriken "Koordinat" / "Z FAS2"), inte "Koordinat Z inf.FAS2". Rubrikens tooltip är fortfarande "Kedjeinfästning FAS2".
- **Jämförelsen (ersätter Ö4, K8 och K9):** Z FAS2 jämförs med sin egen cell i före, som alltid är tom (`beforeField(kZFas2) == kZFas2`). Ett ifyllt värde gör raden ändrad (ljust rosa) och cellen starkare rosa, som i de andra kolumnerna. Filtret och Linhöjder följer jämförelsen, och Kopiera från Stolptabell före tömmer cellen.

| # | Fråga | Beslut |
|---|---|---|
| Ö1 | **Rubriken "Koordinat Z inf.FAS2" på två rader.** Huvudet i stolptabellerna är alltid två rader högt. Hur delas rubriken, och vad gäller om den inte ryms? | Delas "Koordinat" / "Z inf.FAS2", som Koordinat N, E och Z mark. Kolumnen har `AutoMin`, så GlazeUI gör den så bred som den bredaste rubrikraden: den ryms alltid och får aldrig "…" så länge användaren inte drar den smalare (avsnitt 5). **Reserv**, bara om användaren efter handtestet tycker att kolumnen blir för bred: "Koordinat" / "Z FAS2". |
| Ö2 | **Rubrikens tooltip på Koordinat Z inf.FAS2.** Exakt "Kedjeinfästning FAS2", eller en förklaring som börjar så? | Exakt "Kedjeinfästning FAS2" (användaren). |
| Ö3 | **Rubrikens tooltip på Koordinat Z mark** i båda tabellerna. | "Koordinat Z mark (m): markens höjd vid stolpen. Komma eller punkt som decimaltecken, och decimalerna visas som du skriver dem." |
| Ö4 | **Jämförelsen med före.** Stolptabell före har ingen Koordinat Z inf.FAS2. Hur beter sig fältet i jämförelsen, färgerna, filtret Förändrade ±2, fliken Linhöjder och snabbmenyns Kopiera från Stolptabell före? | **(a) Fältet jämförs inte.** Det är aldrig ändrat, så en rad som bara skiljer sig i Z inf.FAS2 är "Som i före" (gul), cellen blir aldrig starkare rosa, filtret och Linhöjder påverkas inte, och Kopiera från Stolptabell före är släckt på cellen. Alternativet (b), att ett ifyllt värde är en ändring mot ett tomt i före, gör varje rad med kedjeinfästning rosa. Då blir filtret och Linhöjder värdelösa så snart kolumnen fylls i. |
| Ö5 | **Kopiera från Stolptabell före…** (hela tabellen) ersätter raderna i efter. Vad händer med Z inf.FAS2? | **(a) Den töms**, som linhöjderna, och frågan säger på hur många rader (7.4). Alternativet (b), att behålla värdet på rader med samma Stolpnr, gissar på ett namn som kan finnas flera gånger (Linhöjder-planen B13: Stolpnr är inget id). |
| Ö6 | **Importens rubrikvarianter** (Importera stolptabell… i före). | Oförändrade (användaren): importen letar efter samma kolumner som förut. |
| Ö7 | **Andra texter med "H".** Normalspannsformulärets kolumn "H", anCalcs "H saknas på …" och panelens "aₙ,ΔH". | **Oförändrade.** De följer Normalspannberäkning.xlsm och gäller normalspannets H, inte stolptabellens kolumn. Bara stolptabellerna, importdialogen, meddelandena (`columnName`), kommentarerna och CLAUDE.md-filerna byter till "Koordinat Z mark". |
| Ö8 | **Cellens tooltip när ett av talen saknas.** | Ingen tooltip i cellen. Rubrikens tooltip förklarar kolumnen. |
| Ö9 | **Negativ skillnad och noll.** | Visas som de är: "-150 mm" och "0 mm", utan varning. |
| Ö10 | **Stavningen.** Användaren skrev "FAS2" med versaler. Av-kolumnerna heter "Av Fas2". | Som användaren skrev: "Koordinat Z inf.FAS2" och "Kedjeinfästning FAS2". |

---

## 1. Användarens önskemål

Ordagrant:

> "Ok, på stolptabell efter. Koordinat H -> Koordinat H mark. Bakom den en ny kolumn som blir Koordinat Z FAS2. Mouse hoover, skall det stå. Kedjeinfästning FAS2. Det kommer behövas senare. Vid mouse hoover över den nya kolumn, så vill jag ha skillnaden mellan mark och kedjeinfästning i mm. ex. 23010 mm. med tusental avgränsare."

Användarens svar via samordnaren samma dag (går före citatet):

- **B1, Koordinat Z mark:** rubriken Koordinat H byter namn till "Koordinat Z mark", både i Stolptabell före och i Stolptabell efter.
- **B2, bara i efter:** den nya kolumnen finns bara i Stolptabell efter. Den är viktig, eftersom sammanslagningen (Sammanslagning.xlsm, en framtida modul) ska använda den.
- **B3, rubriken:** den nya kolumnen heter "Koordinat Z inf.FAS2", om den ryms. Rubrikens tooltip är "Kedjeinfästning FAS2".
- **B4, cellens tooltip:** Z inf.FAS2 − Z mark i hela mm med tusentalsavgränsare, till exempel "23 010 mm".
- **B5, eget fält:** Koordinat Z inf.FAS2 fylls i för hand och har inget med stolptabellernas data att göra.
- **B6, inklistring:** fälten används som de står, och användaren styr.

---

## 2. Mål och avgränsning

### Användarens krav
| # | Krav | Var |
|---|---|---|
| A1 | Koordinat H heter Koordinat Z mark i Stolptabell före och efter. | K1, 7.1, 8.1 |
| A2 | Direkt efter Koordinat Z mark i Stolptabell efter står en ny talkolumn, Koordinat Z inf.FAS2, med rubrikens tooltip "Kedjeinfästning FAS2". | K2, K3, 5, 7.1 |
| A3 | Den nya kolumnen redigeras, klistras in, kopieras och sparas i projektet som de andra talen. | K4, 9 |
| A4 | Tooltipen på en cell i den nya kolumnen visar Z inf.FAS2 − Z mark i hela mm med tusentalsavgränsare, "23 010 mm". | K6, K7, 7.2 |
| A5 | Stolptabell före har inte kolumnen. Jämförelsen, filtret, återställningen och kopieringen ur före har ett eget beteende för den. | K8–K11 |

### Ingår
- **Fältet** `kZFas2` i `libs/poleTable`, kolumnordningen i efter, namnen och höjden över mark i mm.
- **Exakt räkning i decimaltext** i `libs/tableText`: skillnad, flytt av decimalpunkten och avrundning.
- **Jämförelsen** i `libs/autoMode`: fältet jämförs inte och återställs inte.
- **Cellens tooltip** i `libs/poleGrid`.
- **Projektfilen:** steg 9, kolumnen `pole_after.coord_z_fas2`, med migreringstest.
- **Importens igenkänning** av "Koordinat Z mark", "Z mark" och "Koordinat Z" i `libs/poleImport`.
- **Fönstren:** rubrikerna i Stolptabell före och efter och i importdialogens förhandsvisning, upplysningen i efter och frågan Kopiera från Stolptabell före….
- **Tester** i `tests/`.

### Ingår inte
- Någon beräkning med Koordinat Z inf.FAS2. Sammanslagningen är en framtida modul.
- Kedjeinfästning för fas 1 och fas 3.
- Koordinat Z inf.FAS2 i Stolptabell före och i importen.
- Namnbyte av fältet i koden (`kHeight`, `PoleRow::height`) och av kolumnen `coord_h` i projektfilen (K1).
- Ändringar i normalspannet och dess texter (Ö7).
- Någon ändring i `libs/poleView`, `libs/lineHeight`, `libs/sheetGrid` eller `libs/systemdb`.

---

## 3. Nuläge

- **`libs/poleTable`:**
  - Fälten är `kPole` 0, `kNorth` 1, `kEast` 2, `kHeight` 3 (Koordinat H), `kSpan` 4, `kAh` 5, `kAv` 6, `kLkl` 7 (`kColumnCount` 8), och bara i efter `kAv2` 8 och `kAv3` 9 (`kFieldCount` 10).
  - `PoleRow` har tio textfält och `id`. Testerna bygger `PoleRow` positionellt med högst tio fält, aldrig med `id`.
  - `beforeField` ger Av för Av Fas2 och Fas3 och fältet självt annars. `afterColumns()` är `{kPole, kNorth, kEast, kHeight, kSpan, kAh, kAv, kAv2, kAv3, kLkl}`.
  - `columnName(kHeight)` är "Koordinat H", och `afterColumnName` byter bara Av mot "Av Fas1".
  - `isEmptyRow`, `firstInvalidColumn`, `acceptField` och `applyEdits` går över alla `kFieldCount` fält.
- **`libs/tableText`:** `normalizeDecimal` ger kanonisk decimaltext (inget minustecken på noll: "-0,00" ger "0.00"). `formatDecimalText(text, ',', true)` grupperar heltalsdelen med hårt mellanslag (U+00A0) och behåller minustecknet. Ingen funktion räknar med decimaltext.
- **`libs/lineHeight`** räknar exakt i decimaltext (`halfSum`, `roundedText`) med privata hjälpfunktioner i `line_height.cpp`. Den använder fältkonstanterna, aldrig kolumnnummer.
- **`libs/autoMode`:**
  - `compareAfter` jämför alla `kFieldCount` fält med `beforeField`, och `RowCompare::changed` är en `std::array<bool, kFieldCount>`.
  - `restoreFromBefore` ger före-cellens text för ett fält 1–9 som är `changed`.
  - `spanPoles` tar `kHeight` som normalspannets H.
- **`libs/poleView`** märker raderna med `compareAfter` (`filterMarks`). Filtret Förändrade ±2, Visa förändrade, infotexten och de grå raderna följer alltså jämförelsen utan egen kod. `libs/lineHeight` tar området ur `filterMarks`.
- **`libs/poleGrid`:**
  - `PoleGrid` får tabellens kolumner som fält (`columns_`, `afterColumns()` i efter) och översätter med `fieldOf` och `columnOf`. Radera-kolumnen står sist.
  - `fieldName` ger `afterColumnName` i en tabell med `kAv2`.
  - `cellLook(looks, row, column, dataRows, pole)` ger tooltipens delar i ordningen fel, jämförelse, spannlängd ur koordinaterna (Σ), not.
  - `PoleLooks::coordinateSpans` räknas av `PoleGrid` själv i `fill`, `applyLooks` och `committed`.
  - `applyLooks` sätter `setCellToolTip` på varje cell. Den körs av `setLooks`, som värden anropar efter varje sparad ändring (`polesChanged`, `refreshAutomatic`, `updatePoleLooks`).
- **`libs/projectdb`:**
  - Steg 1–8 är committade, steg 8 i 62c7645 (0.7.0). Arbetskatalogen har bara `TODO.md` ändrad. `kSchemaVersion` är 8, och schemat har 19 tabeller.
  - `libs/projectdb/CLAUDE.md` säger felaktigt att steg 8 inte är committat.
  - `readPoles` läser `av2, av3, row_id` bara i efter, och `writePoleRows` skriver dem bara i efter.
  - `copyBeforeToAfter` kopierar med SQL och nämner kolumnerna, så en ny kolumn i `pole_after` blir NULL där.
  - `validatePoleRows` skriver kolumnens namn med `afterColumnName` i efter och `columnName` i före.
  - Testerna `testCreate…` (rad 537) och `testMigrateFromStep7` (rad 3982) kontrollerar `kSchemaVersion == 8`.
- **`libs/poleImport`:** `recognize.cpp` känner igen Koordinat H på delarna "koordinat h" (60), "h" (50), "höjd" (40) och "z" (30), plus 30 för ordet koordinat. "PartIs" kräver att en dels ord är exakt mängden, så "Koordinat Z mark" och "Z mark" känns inte igen i dag. Importdialogens fältlista tar namnen ur `columnName`.
- **Fönstret (`main_window.glazeui`):**
  - `stolpGrid` (rad 271) och `efterGrid` (rad 485) har `setHeaderLines(2)` och var sin `setColumns`-rad med rubrikerna. Talkolumnerna har `ColumnSizing::AutoMin`.
  - Rubrikerna delas med en radbrytning (`\n` i texten): "Koordinat" och "H".
  - `efterGrid.setColumnEditor` står för kolumn 1–8 (Text) och 10 (Button).
  - Upplysningen `efterInfo` (rad 294) har `setWrap(true)`.
- **`main_window.cpp`:** `copyBeforeToAfterAsked` frågar med antalet ändrade och nya rader och nämner linhöjderna. Ett värde som bara finns i efter syns inte i den räkningen.
- **`pole_import_dialog.glazeui`:** förhandsvisningen `previewGrid` har rubriken "Koordinat" / "H" utan tooltip (rad 126).
- **GlazeUI v0.11.1:**
  - `Column` har `toolTip`, som visas över rubriken (`ColumnPanel::toolTipAt`). `setColumnToolTip(index, text)` gör samma sak.
  - En cell visar i ordningen felets text, cellens egen tooltip (`setCellToolTip`) och sist tabellens egen (`DataGrid::toolTipAt`). Rubrikens tooltip visas aldrig över cellerna.
  - `setHeaderLines(2)` ger ett fast huvud på två rader. En rubrik bryts bara vid radbrytningar och kortas med "…" när kolumnen är för smal.
  - `AutoMin` (`fittedW`) ger bredden ur den bredaste rubrikraden och det bredaste cellinnehållet, plus luften på båda sidor och en px. `.width` används inte för `AutoMin`. Drar användaren i avdelaren blir kolumnen `Manual`.

---

## 4. Beslut med motivering

| # | Beslut | Motivering | Var |
|---|---|---|---|
| K1 | **Koordinat H heter Koordinat Z mark** överallt där användaren ser den: rubrikerna i båda tabellerna och i importens förhandsvisning, `columnName(kHeight)` (fältlistan i importdialogen och alla meddelanden) och kommentarer och CLAUDE.md. Konstanten `kHeight`, fältet `PoleRow::height` och kolumnerna `coord_h` och `pole_import_column.field = 'coord_h'` behåller sina namn. | Ett namnbyte i projektfilen kräver en migrering utan nytta. Konstanten får en kommentar med det nya namnet. | 6.2, 7.1 |
| K2 | **Ett nytt fält `kZFas2` (10)**, `PoleRow::zFas2` och kolumnen `pole_after.coord_z_fas2`. `kFieldCount` blir 11, `kColumnCount` är 8 som förut. | Fältnamnet följer `kAv2`/`av2`, kolumnen följer `coord_h`. | 6.2, 9 |
| K3 | **Kolumnordningen i efter:** Stolpnr, Koordinat N, Koordinat E, Koordinat Z mark, Koordinat Z inf.FAS2, Avstånd föregående, Ah, Av Fas1, Av Fas2, Av Fas3, LKL och radera-kolumnen, alltså tolv kolumner. Före är oförändrad med nio. | Användaren: "Bakom den en ny kolumn". | 6.2, 8.1 |
| K4 | **Ett vanligt talfält:** komma eller punkt, decimalerna som de skrevs, ogiltig text återställs tyst, tusentalsavgränsare i tabellen och inga i urklippet. Det ingår i `isEmptyRow` och `firstInvalidColumn`. | Samma regler som de andra talen. | 6.2 |
| K5 | **Rubrikerna** enligt Ö1–Ö3 och avsnitt 5. | | 5, 7.1 |
| K6 | **Cellens tooltip** i Koordinat Z inf.FAS2 är höjden över mark: (Z inf.FAS2 − Z mark) × 1000, avrundad till hela mm halvt bort från noll, med tusentalsavgränsare som i tabellen och " mm" efter, t.ex. "23 010 mm", "-150 mm" och "0 mm". Den finns bara när båda talen finns och är giltiga. Annars har cellen ingen tooltip (Ö8, Ö9). | Användarens exempel. Tusentalsavgränsaren är det hårda mellanslaget som tabellen redan använder. | 6.2, 6.4, 7.2 |
| K7 | **Räkningen är exakt i decimaltext,** aldrig via double: `tabletext::subtractDecimalText`, `shiftDecimalText` och `roundDecimalText`. | Med double blir 73,1339 − 50,1234 = 23,0105 m till 23010,4999… mm och avrundas fel. Med exakt text blir det 23 011 mm. | 6.1 |
| K8 | **Fältet jämförs inte med före** (Ö4 a). `beforeField(kZFas2)` är -1, `compareAfter` hoppar över fält utan motsvarighet, och `changed[kZFas2]` är alltid falskt. En rad som bara skiljer sig i Z inf.FAS2 är Same. Cellen får radens ton och aldrig `kChangedCell`. Filtret, Visa förändrade, infotexten, de grå raderna och fliken Linhöjder påverkas inte. | Fältet finns bara i efter. Ett ifyllt värde är inte en ombyggnad av stolpen. | 6.2, 6.3 |
| K9 | **Kopiera från Stolptabell före i snabbmenyn är släckt** på en cell i Z inf.FAS2, också i en rosa rad: `restoreFromBefore` svarar tomt för ett fält utan motsvarighet. | Det finns inget värde i före. | 6.3 |
| K10 | **Kopiera från Stolptabell före…** (hela tabellen) tömmer Z inf.FAS2 på alla rader (Ö5 a). Frågan säger hur många rader i efter som har ett värde (7.4). | Samma regel som linhöjderna. Antalet ändrade rader i frågan räknar inte Z inf.FAS2 (K8), så den behöver en egen mening. | 8.2, 9 |
| K11 | **Stolptabell före har inte fältet.** `pole_before` får ingen kolumn, `setPoles(Before)` skriver aldrig `zFas2`, och `polesBefore` ger det tomt. Importen skriver bara före och rör det inte. | B2. | 6.5 |
| K12 | **Importen** känner också igen "Koordinat Z mark", "Z mark" och "Koordinat Z" som Koordinat Z mark (Ö6). | Fältet heter nu så i programmet. | 6.6 |
| K13 | **Normalspannet** och de automatiska beräkningarna tar Koordinat Z mark (`kHeight`) som H, som förut. Formulärets "H" och anCalcs texter står kvar (Ö7). | Inget i beräkningen ändras. | |
| K14 | **Upplysningen i efter** får en mening om den nya kolumnen (7.5). | Användaren ser varför raden förblir gul. | 7.5 |
| K15 | **Urklipp och inklistring** följer tabellens kolumnordning, och `sheetGrid` ändras inte. Fälten används som de står, och användaren styr var blocket hamnar. | Användaren 2026-11-30. | |
| K16 | **Exakt räkning i två bibliotek:** `lineHeight` behåller sina privata hjälpfunktioner. Att låta `halfSum` och `roundedText` använda `tableText` blir en 💡 i `TODO.md`. | Planen rör inte `lineHeight`, och dess tester täcker räkningen. | 14 |

---

## 5. Rubrikerna och kolumnbredden

- **Två rader:** stolptabellerna har `setHeaderLines(2)`, så huvudet är alltid två rader högt. En rubrik bryts bara där texten har en radbrytning och aldrig mot bredden. En tredje rad skulle kapas.
- **Hur rubrikerna delas i dag:** "Koordinat" / "N", "Koordinat" / "E", "Koordinat" / "H", "Avstånd" / "föregående", "Av" / "Fas1". "Stolpnr", "Ah" och "LKL" har en rad.
- **De nya rubrikerna:**
  - Koordinat Z mark: "Koordinat" / "Z mark".
  - Koordinat Z inf.FAS2: "Koordinat" / "Z inf.FAS2" (Ö1).
  - "Koordinat Z" / "inf.FAS2" är sämre: första raden blir bredare än i grannkolumnerna, och mönstret "Koordinat" överst bryts.
- **Bredden:**
  - Talkolumnerna har `ColumnSizing::AutoMin`. GlazeUI (`ColumnPanel::fittedW`) gör då kolumnen så bred som den bredaste rubrikraden eller det bredaste cellinnehållet, plus cellens luft på båda sidor och en px. `.width` används inte.
  - "Z inf.FAS2" har tio tecken mot nio i "Koordinat", men i, f och punkten är smala. Kolumnen blir därför ungefär lika bred som Koordinat Z mark. Uppskattningen med Slates typsnitt är 75–80 logiska px.
  - Rubriken ryms alltså alltid och kortas aldrig med "…" så länge kolumnen är `AutoMin`.
  - Drar användaren i avdelaren blir kolumnen `Manual`. Då kortas rubriken med "…" när kolumnen blir för smal, som alla andra rubriker.
- **Om den inte ryms:** det kan bara hända efter ett drag. Reserven "Koordinat" / "Z FAS2" (Ö1) är ett byte av texten i `.glazeui` och i `columnName(kZFas2)`.
- **Kontroll:** paket 4 bygger glaze-render och ritar huvudfönstret (8.4). Syns inte fliken Stolptabell efter i bilden kontrolleras rubrikerna i röktestet och handtestet.
- **Namnet i meddelanden** är rubrikens rader med mellanslag: "Koordinat Z mark" och "Koordinat Z inf.FAS2".

---

## 6. API (bindande)

### 6.1 `libs/tableText/table_text.h`, tillägg efter `formatDecimalText`
```cpp
// Exakt a − b av två kanoniska decimaltexter (normalizeDecimal), räknat på siffrorna utan väg via
// double. Svaret är kanonisk decimaltext med lika många decimaler som det av talen som har flest
// ("68.133" − "45.123" ger "23.010") och utan minustecken på noll. Tomt svar när något av talen är
// tom text eller inte är kanonisk decimaltext.
std::optional<std::string> subtractDecimalText(std::string_view a, std::string_view b);

// Kanonisk decimaltext gånger 10^power, power >= 0: decimalpunkten flyttas power steg åt höger, och
// nollor fylls på där siffror saknas ("23.0105" och 3 ger "23010.5", "0.5" och 3 ger "500",
// "-0.0004" och 3 ger "-0.4"). Svaret är kanonisk decimaltext. Tom text, power < 0 eller text som
// inte är kanonisk ger tom text.
std::string shiftDecimalText(std::string_view canonical, int power);

// Kanonisk decimaltext avrundad till decimals decimaler (>= 0), halvt bort från noll, exakt på
// siffrorna. Svaret är kanonisk decimaltext med exakt decimals decimaler och utan minustecken på
// noll ("23010.5" och 0 ger "23011", "-0.4" och 0 ger "0", "1.2" och 3 ger "1.200"). Tom text,
// decimals < 0 eller text som inte är kanonisk ger tom text.
std::string roundDecimalText(std::string_view canonical, int decimals);
```
- **Kanonisk** betyder `normalizeDecimal(text) == text` och att texten inte är tom.
- **Implementationen** räknar på siffersträngar: tecknet, heltalssiffrorna och decimalerna var för sig, jämkade till samma antal decimaler. Subtraktionen tar den största absolutbeloppet minus det minsta och sätter tecknet efter.
- Inga gränser för antalet siffror. Inget går via `double` eller heltalstyper som kan svämma över.

### 6.2 `libs/poleTable/pole_table.h`, ändringar
**Fältkonstanterna** (kommentaren överst skrivs om enligt nedan):
```cpp
// Fälten i stolptabellen. 0-7 är Stolptabell före i tabellens ordning, samma ordning som i
// stolptabellerna som klistras in och importeras (kColumnCount fält). Stolptabell efter har
// dessutom Av per fas (kAv är Av Fas1, kAv2 och kAv3 är Fas2 och Fas3) och Koordinat Z inf.FAS2
// (kZFas2), som saknar motsvarighet i före (kFieldCount fält). Fält 1-6 och 8-10 är tal, 0 och 7
// är text. Radera-kolumnen hör till fönstret och räknas inte här.
inline constexpr int kPole = 0;       // Stolpnr
inline constexpr int kNorth = 1;      // Koordinat N
inline constexpr int kEast = 2;       // Koordinat E
inline constexpr int kHeight = 3;     // Koordinat Z mark (markens höjd), coord_h i projektfilen
inline constexpr int kSpan = 4;       // Avstånd föregående (spannlängden)
inline constexpr int kAh = 5;         // Ah
inline constexpr int kAv = 6;         // Av (Av Fas1 i Stolptabell efter)
inline constexpr int kLkl = 7;        // LKL
inline constexpr int kColumnCount = 8;
inline constexpr int kAv2 = 8;        // Av Fas2, bara i Stolptabell efter
inline constexpr int kAv3 = 9;        // Av Fas3, bara i Stolptabell efter
inline constexpr int kZFas2 = 10;     // Koordinat Z inf.FAS2 (kedjeinfästning fas 2), bara i Stolptabell efter
inline constexpr int kFieldCount = 11;
```
**`PoleRow`:** `std::string zFas2;` direkt efter `av3` och före `id`. Kommentaren får meningen "zFas2 är Koordinat Z inf.FAS2 och används, som av2 och av3, bara i Stolptabell efter."

**Ändrade deklarationer och kommentarer:**
```cpp
// Fältet i Stolptabell före som ett fält i efter jämförs med och återställs från: Av Fas2 och Fas3
// jämförs med Av, de andra med sig själva. -1 för Koordinat Z inf.FAS2, som inte finns i före och
// aldrig jämförs.
int beforeField(int field);

// Kolumnernas fält i tabellens ordning. Före: de åtta fälten 0-7. Efter: Stolpnr, Koordinat N och E,
// Koordinat Z mark, Koordinat Z inf.FAS2, Avstånd föregående, Ah, Av Fas1, Av Fas2, Av Fas3 och LKL.
const std::vector<int>& beforeColumns();
const std::vector<int>& afterColumns();

// Sant för talfälten 1-6 och 8-10.
bool isNumberColumn(int column);

// Fältets namn i meddelanden, t.ex. "Koordinat N" och "Koordinat Z mark". Av heter "Av", Fas2 och
// Fas3 "Av Fas2" och "Av Fas3", och kZFas2 "Koordinat Z inf.FAS2". Tom text utanför 0-10.
std::string columnName(int column);
```
- `afterColumns()` blir `{kPole, kNorth, kEast, kHeight, kZFas2, kSpan, kAh, kAv, kAv2, kAv3, kLkl}`.
- `beforeColumns()` är oförändrad.
- `field` (båda) får `case kZFas2: return row.zFas2;`.
- `isNumberColumn` blir sann också för `kZFas2`.
- **Kommentarer som säger "0-9" eller "tio fält"** blir "0-10" och "elva fält": `field`, `isEmptyRow`, `Edit`, `applyEdits` och implementationens kommentarer.

**Tillägg sist i namnrymden:**
```cpp
// Kedjeinfästningens höjd över mark i hela millimeter: (Koordinat Z inf.FAS2 − Koordinat Z mark)
// × 1000, räknat exakt på decimaltexten (tabletext::subtractDecimalText, shiftDecimalText och
// roundDecimalText) och avrundat halvt bort från noll, som kanonisk heltalstext ("23010", "-150",
// "0"). Tomt svar när något av fälten är tomt eller inte kanonisk decimaltext.
std::optional<std::string> zFas2AboveGroundMm(const PoleRow& row);

// Tooltipen på en cell i Koordinat Z inf.FAS2: zFas2AboveGroundMm med tusentalsavgränsare som i
// tabellen (formatDecimalText med gruppering, hårt mellanslag) och " mm" efter, t.ex. "23 010 mm".
// Tom text när höjden inte går att räkna.
std::string zFas2AboveGroundText(const PoleRow& row);
```
Mellanslaget före "mm" är ett vanligt mellanslag.

### 6.3 `libs/autoMode`, ändringar
- **`compareAfter`:** fält med `poletable::beforeField(c) < 0` hoppas över. Deras `changed` är falskt, och de påverkar aldrig `state`.
- **`restoreFromBefore`:** svarar tomt när `poletable::beforeField(column) < 0`. Kontrollen står direkt efter kontrollen av fältets gränser.
- **Kommentarerna i `auto_mode.h`:**
  - `RowState::Same`: "Stolpplats finns på en rad i före, och alla fält som finns i före är lika".
  - `compareAfter`: "En jämförelse per rad i after, för alla fält som finns i före. Av Fas2 och Fas3 jämförs med Av i före (poletable::beforeField), och Koordinat Z inf.FAS2 jämförs aldrig och är aldrig changed. Talfälten jämförs som tal …" (resten som förut).
  - `restoreFromBefore`: "för ett fält utanför 0-10 och för Koordinat Z inf.FAS2, som saknas i före".
  - `spanPoles`: "Koordinat Z mark som H".
- **`libs/autoMode/CLAUDE.md`:** jämförelsen ("alla fält som finns i före; Koordinat Z inf.FAS2 jämförs inte"), återställningen (fält 1–10, inte Z inf.FAS2) och "Koordinat Z mark" i normalspannets stolpar.

### 6.4 `libs/poleGrid/pole_grid.h` och `pole_grid.cpp`, ändringar
**`PoleLooks`**, sist i structen:
```cpp
    // Kedjeinfästningens höjd över mark per rad som tooltiptext (poletable::zFas2AboveGroundText,
    // "23 010 mm"), tom när den inte går att räkna. PoleGrid räknar den själv ur sina rader i
    // applyLooks, så värden behöver inte sätta den.
    std::vector<std::string> zFas2Heights;
```
**`cellLook`:**
- Kommentaren: "column är fältet 0-10 (poletable)", och tooltipens delar kommer i ordningen fel, jämförelse, uträkning (Σ eller höjden över mark), not.
- Direkt efter Σ-delen för `kSpan`, och före noten:
  - När `column == pt::kZFas2`, raden finns i `looks.zFas2Heights` och texten inte är tom, läggs den till med `appendTip`.
- Jämförelsen ger aldrig `kChangedCell` på `kZFas2`, eftersom `changed[kZFas2]` alltid är falskt (6.3). Ingen särskild kod behövs.

**`applyLooks`:** sätter `looks_.zFas2Heights` ur `rows_` (en post per rad, `pt::zFas2AboveGroundText`) direkt efter `looks_.coordinateSpans`. `fill` kör `applyLooks` och behöver inget eget.

**Oförändrat:** `committed`, inklistringen, `fieldName` (efter har `kAv2`, så `afterColumnName` gäller), `restoreCell` och `beforeText`.

**`libs/poleGrid/CLAUDE.md`:**
- kolumnerna i efter med Koordinat Z inf.FAS2,
- tooltipen med höjden över mark (`zFas2Heights`, räknad i `applyLooks` som `coordinateSpans`),
- att kolumnen aldrig blir starkare rosa och att Kopiera från Stolptabell före är släckt där.

### 6.5 `libs/projectdb`, ändringar
- **`dev_migration.h`**, nytt steg sist:
  ```cpp
  // Steg 9 (user_version 8 -> 9): Koordinat Z inf.FAS2 i Stolptabell efter. coord_z_fas2 är kanonisk
  // decimaltext, NULL = tom cell. Kolumnen finns bara i pole_after, och de befintliga raderna får NULL.
  inline constexpr std::string_view kStep9 = R"sql(
  ALTER TABLE pole_after ADD COLUMN coord_z_fas2 TEXT;
  )sql";
  ```
- **`project_db.h`:** `kSchemaVersion = 9`.
- **`project_db.cpp`:** `dev::kStep9` sist i `s.steps`. `kExpectedTablesSql` och `kExpectedTableCount` (19) är oförändrade, eftersom ingen tabell tillkommer.
- **`project_data.cpp`:**
  - `readPoles` läser i efter `", av2, av3, row_id, coord_z_fas2"`, och `row.zFas2 = s.text(11)`.
  - `writePoleRows` skriver i efter `coord_z_fas2` som `?13` med `number(poletable::kZFas2)`. Före skriver som förut.
  - `copyBeforeToAfter`: SQL-satsen är oförändrad, så `coord_z_fas2` blir NULL. Funktionens kommentar säger "Koordinat Z inf.FAS2 blir tom, eftersom före saknar den."
  - `validatePoleRows` är oförändrad. `firstInvalidColumn` prövar `zFas2`, och namnet blir "Koordinat Z inf.FAS2" i efter.
  - Kommentarerna till `readPoles` och `writePoleRows` nämner `coord_z_fas2` bredvid `av2`, `av3` och `row_id`.
- **`project_data.h`:** kommentarerna till `poles` och `setPoles` nämner Koordinat Z inf.FAS2 (bara i efter).
- **`libs/projectdb/CLAUDE.md`:**
  - steg 9 och `coord_z_fas2`,
  - `kSchemaVersion` 9,
  - rättelsen att steg 8 är committat i v0.7.0,
  - att steg 9 inte är committat (och vad som gäller efter handtestet, risk 5),
  - testerna `testMigrateFromStep8` och `testPoleZFas2`,
  - att `copyBeforeToAfter` tömmer `coord_z_fas2`.

### 6.6 `libs/poleImport/recognize.cpp`, tillägg
Direkt efter raden med `W({"z"}), 30, "Z"`:
```cpp
        base(kHeight, Match::PartIs, W({"koordinat", "z", "mark"}), 60, "koordinat Z mark");
        base(kHeight, Match::PartIs, W({"z", "mark"}), 50, "Z mark");
        base(kHeight, Match::PartIs, W({"koordinat", "z"}), 50, "koordinat Z");
```
- **Före ändringen** kontrollerar agenten med `normalizeHeader`/`normalizedWords` att "Koordinat Z mark" ger orden koordinat, z och mark, och att "Z inf.FAS2" inte ger exakt någon av mängderna.
- **Poängen** för de befintliga rubrikerna ändras inte. Banken Ver. 6 och alla befintliga tester går igenom oförändrade.
- **`libs/poleImport/CLAUDE.md`:** de nya varianterna, och att fältet heter Koordinat Z mark.

---

## 7. Texter (ordagrant)

### 7.1 Rubrikerna
Radbrytningen skrivs `\n` i `.glazeui`, mellan första och andra raden.

| Tabell | Rubrik (rad 1 / rad 2) | Rubrikens tooltip |
|---|---|---|
| Stolptabell före och efter | "Koordinat" / "Z mark" | "Koordinat Z mark (m): markens höjd vid stolpen. Komma eller punkt som decimaltecken, och decimalerna visas som du skriver dem." |
| Stolptabell efter | "Koordinat" / "Z inf.FAS2" | "Kedjeinfästning FAS2" |
| Importens förhandsvisning | "Koordinat" / "Z mark" | ingen, som förut |

- **Fältnamnen** (`columnName`): "Koordinat Z mark" och "Koordinat Z inf.FAS2".
- **Exempel på meddelanden** som följer med utan egen kod:
  - "Stolptabell efter har ett ogiltigt tal på rad 3 i kolumnen Koordinat Z inf.FAS2."
  - "Koordinat Z mark för STO450 är nu som i Stolptabell före: 50."
  - "Ingen kolumn känns igen som Koordinat Z mark. Fältet lämnas tomt, eller välj en kolumn."

### 7.2 Cellens tooltip
- "{mm} mm", där `{mm}` är heltalet med hårt mellanslag (U+00A0) mellan tretalen och minustecken för ett negativt tal: "23 010 mm", "1 234 500 mm", "-150 mm", "0 mm".
- I koden byggs det hårda mellanslaget med `char`-värden, som i `libs/tableText`.

### 7.3 Räkneexempel (facit för testerna)
| Z mark | Z inf.FAS2 | Tooltip |
|---|---|---|
| 45.123 | 68.133 | "23 010 mm" |
| 50.1234 | 73.1339 | "23 011 mm" (23 010,5 avrundas uppåt) |
| 45.123 | 45.1225 | "-1 mm" (-0,5 avrundas bort från noll) |
| 45.123 | 45.1234 | "0 mm" |
| 45.123 | 45.1226 | "0 mm" (inte "-0 mm") |
| 50 | 49.85 | "-150 mm" |
| -10 | 1234.5 | "1 244 500 mm" |
| 0 | 0.0004999999999999999 | "0 mm" |
| 0 | 0.0005 | "1 mm" |
| tom | 68.133 | ingen |
| 45.123 | tom | ingen |

### 7.4 Frågan Kopiera från Stolptabell före…
När minst en rad i efter har ett värde i Koordinat Z inf.FAS2 läggs en mening till sist i frågan, efter meningen om linhöjderna:
- en rad: " Koordinat Z inf.FAS2 töms på 1 rad, eftersom Stolptabell före inte har den."
- fler: " Koordinat Z inf.FAS2 töms på {n} rader, eftersom Stolptabell före inte har den."

### 7.5 Upplysningen `efterInfo`, ny text
"Kopiera Stolptabell före hit och ändra sedan de stolpar som byggs om. Raderna jämförs med Stolptabell före på Stolpnr: färgen visar om raden är som i före, ändrad eller ny, och tooltipen på en ändrad cell visar värdet i före. Filtret Förändrade ±2 visar bara de förändrade stolparna och två rader före och efter dem, och resten står ihop i grå rader. Redigering, inklistring och papperskorgen fungerar som i Stolptabell före. Koordinat Z inf.FAS2 finns bara här och jämförs inte med före, och tooltipen på en cell i den visar höjden över Koordinat Z mark i mm."

---

## 8. Fönstren

Raderna i `.glazeui` ändras för hand i grammatikens form. `.glazeui` hålls fri från logik, och designraden står kvar.

**Regel för `setColumns`-raderna:** de är 1 900–2 600 tecken långa. En Edit tar bara radens början, från `stolpGrid.setColumns(` eller `efterGrid.setColumns(` till och med H-kolumnens avslutande `}`. Då är `old_string` entydig och kort, och hela raden tas aldrig med. Rubrikerna innehåller `\n` efter en bokstav, vilket hooken släpper igenom. En rubrik får aldrig börja med en radbrytning.

### 8.1 `src/windows/main_window.glazeui`
- **`stolpGrid.setColumns`:** H-kolumnen byts mot
  ```cpp
  {.text = "Koordinat\nZ mark", .width = 80, .align = glaze::Align::Right, .sizing = glaze::ColumnSizing::AutoMin, .toolTip = "Koordinat Z mark (m): markens höjd vid stolpen. Komma eller punkt som decimaltecken, och decimalerna visas som du skriver dem."}
  ```
- **`efterGrid.setColumns`:** H-kolumnen byts mot samma kolumn, och direkt efter den, före Avstånd föregående, kommer
  ```cpp
  {.text = "Koordinat\nZ inf.FAS2", .width = 80, .align = glaze::Align::Right, .sizing = glaze::ColumnSizing::AutoMin, .toolTip = "Kedjeinfästning FAS2"}
  ```
- **`efterGrid.setColumnEditor`:**
  - En rad `efterGrid.setColumnEditor(9, {glaze::DataGrid::Editor::Text});` efter raden för 8.
  - `setColumnEditor(10, {glaze::DataGrid::Editor::Button})` blir `setColumnEditor(11, {glaze::DataGrid::Editor::Button})`.
  - Kolumn 10 (LKL) har ingen egen rad, som förut kolumn 9.
- **`efterInfo.setText`:** texten i 7.5.
- **Inget annat** ändras. `PoleGrid` tar kolumnerna ur `poletable::afterColumns()`, som redan skickas i `main_window.cpp`.

### 8.2 `src/windows/main_window.cpp`
- **`copyBeforeToAfterAsked`:** räknar raderna i `after` med icke-tom `zFas2` och lägger till meningen i 7.4 sist i `text`, efter linhöjderna.
- **Kommentaren** till funktionen nämner att frågan säger hur många rader som har Koordinat Z inf.FAS2.
- `main_window.h` ändras inte.

### 8.3 `src/windows/pole_import_dialog.glazeui`
- I `previewGrid.setColumns` byts `{.text = "Koordinat\nH", .width = 80, .align = glaze::Align::Right, .sizing = glaze::ColumnSizing::AutoMin}` mot samma kolumn med `"Koordinat\nZ mark"`.
- Fragmentet finns en gång i filen och är `old_string`.

### 8.4 Förhandsgranskning och röktest (paket 4)
- **glaze-render:** konfigurera med `-DGLAZE_TOOLS=ON` och bygg `--target glaze-render`. Rita `src/windows/main_window.h` och `src/windows/pole_import_dialog.h` till scratchpad.
  - Exit 0 krävs, och bilderna granskas med Read.
  - Syns fliken Stolptabell efter står det i rapporten, med bredden på kolumnen Koordinat Z inf.FAS2 mot Koordinat Z mark och om rubriken kortas.
- **Röktest:** `KALKYL_DATA_DIR=build-fonster/smoke timeout -k 2 3 ./build-fonster/src/kalkyl.exe; echo $?` ger 124 eller 137.

---

## 9. Persistens och migrering

- **Steg 9** (6.5) är det nya steget sist i `dev_migration.h`. Steg 1–8 är committade och ändras aldrig.
  - `ALTER TABLE … ADD COLUMN` utan CHECK och utan DEFAULT. De befintliga raderna får NULL, alltså tom cell.
  - Ingen ny tabell och inget index.
- **En `.kalkyl` från 0.7.0** (user_version 8) migreras när den öppnas. Alla rader i efter får en tom Koordinat Z inf.FAS2, och inget annat ändras.
- **Stolptabell före** (`pole_before`) och importens rådata får ingen kolumn.
- **Migreringstestet** `testMigrateFromStep8` står i 10.5.
- **Efter handtestet:** har användaren filer med steg 9 och behöver schemat ändras igen, kommer ändringen i ett nytt steg 10. Steg 9 utökas inte (risk 5).

---

## 10. Tester (ctest i `tests/`)

Inga nya testprogram. `tests/CMakeLists.txt` ändras inte.

### 10.1 `tests/tabletext_test.cpp` (paket 1)
**`testSubtractDecimalText`:**
| a | b | Svar |
|---|---|---|
| "68.133" | "45.123" | "23.010" |
| "45.123" | "68.133" | "-23.010" |
| "1" | "1" | "0" |
| "1.50" | "1.5" | "0.00" (inte "-0.00") |
| "-2.5" | "-3" | "0.5" |
| "-2.5" | "3" | "-5.5" |
| "0.001" | "0.01" | "-0.009" |
| "6512240.8500000000" | "0.0000000001" | "6512240.8499999999" |
| "" | "1" | tomt svar |
| "1,5" | "1" | tomt svar (inte kanonisk) |
| "1" | "abc" | tomt svar |

**`testShiftDecimalText`:** "23.0105" och 3 ger "23010.5", "0.5" och 3 ger "500", "-0.0004" och 3 ger "-0.4", "12" och 3 ger "12000", "0.000" och 3 ger "0", "7.25" och 0 ger "7.25", "" och 3 ger "", "1" och -1 ger "", "1,5" och 3 ger "".

**`testRoundDecimalText`:** "23010.5" och 0 ger "23011", "-23010.5" och 0 ger "-23011", "-0.4" och 0 ger "0", "-0.5" och 0 ger "-1", "16.765" och 2 ger "16.77", "16.775" och 2 ger "16.78", "1.2" och 3 ger "1.200", "9.96" och 1 ger "10.0", "-0.04" och 1 ger "0.0", "999.5" och 0 ger "1000", "" och 0 ger "", "1" och -1 ger "".

### 10.2 `tests/poletable_test.cpp` (paket 1)
- **Uppdaterade kontroller:**
  - `columnName(3) == "Koordinat Z mark"` och `columnName(kZFas2) == "Koordinat Z inf.FAS2"`,
  - `afterColumnName(kZFas2) == "Koordinat Z inf.FAS2"` och `afterColumnName(kHeight) == "Koordinat Z mark"`,
  - `kFieldCount == 11`,
  - `afterColumns()` enligt 6.2,
  - `isNumberColumn(kZFas2)`, `columnName(kFieldCount)` tom.
- **`testZFas2`:**
  - `field(row, kZFas2)` läser och skriver `zFas2`.
  - `acceptField(kZFas2, "73,01")` ger "73.01", och "abc" ger tomt svar.
  - `displayText` och `copyText` som de andra talen ("1 234,5" med hårt mellanslag och "1234,5").
  - En rad med bara `zFas2` är inte tom (`isEmptyRow`).
  - `firstInvalidColumn` ger `kZFas2` för "abc".
  - `applyEdits` med `{0, kZFas2, "5"}`.
  - `beforeField(kZFas2) == -1`.
- **`testZFas2AboveGround`:** tabellen i 7.3 med `zFas2AboveGroundMm` ("23010", "23011", "-1", "0", "0", "-150", "1244500", "0", "1", tomt, tomt) och `zFas2AboveGroundText` (7.3, med U+00A0 byggt med `char`-värden). Dessutom tomt svar för `height = "abc"`.

### 10.3 `tests/automode_test.cpp` och `tests/poleview_test.cpp` (paket 1)
- **`testCompareZFas2`** (automode, efter = före med ändringar):
  - En rad som bara skiljer sig i `zFas2` är Same, och `changed` är helt falskt.
  - En rad med ändrad Ah och `zFas2` är Changed med `changed[kAh]` och utan `changed[kZFas2]`.
  - `restoreFromBefore(before, cmp, rad, kZFas2)` ger tomt svar i den raden, och `kAh` ger en ändring.
  - En rad utan Stolpnr med bara `zFas2` är New, inte Empty.
- **poleview:** `filterMarks` märker inte en rad som bara skiljer sig i `zFas2`.

### 10.4 `tests/polegrid_test.cpp` (paket 3)
**`testZFas2ToolTip`:**
- `looks.zFas2Heights = {"", "23 010 mm"}` (U+00A0 med `char`-värden): `cellLook(looks, 1, pt::kZFas2, 2).toolTip` är texten, och raden 0 har tom tooltip.
- I en Changed-rad med `changed[kAh]` har `kZFas2` radens rosa ton, inte `kChangedCell`, och tooltipen är bara höjden.
- `kHeight` får aldrig höjdens text.
- En rad utanför `zFas2Heights` och den tomma raden sist ger ingen tooltip och ingen krasch.

### 10.5 `tests/projectdb_test.cpp` (paket 2)
- **`kSchemaVersion == 8`** blir `== 9` på båda ställena (rad 537 och 3982).
- **`testMigrateFromStep8`:**
  - Filen byggs som `testMigrateFromStep7`, med steg 5–8 och `PRAGMA user_version = 8`.
  - Den har tre rader i `pole_after` med `row_id` 1, 2 och 3, den mittersta helt tom, ett spann i `line_height_span` och en topplinans Av i `line_height_pole`.
  - Efter öppningen:
    - `user_version` är 9, och schemat har 19 tabeller.
    - `pragma_table_info('pole_after')` har `coord_z_fas2`, och `pragma_table_info('pole_before')` har den inte.
    - Alla rader har tom `zFas2`, och `pole`, `av2`, `av3`, `row_id` och linhöjderna är oförändrade.
  - Sedan:
    - `zFas2 = "68.133"` sätts på första raden och sparas med `setPoles`.
    - Projektet publiceras, stängs och öppnas igen. Värdet är kvar, och raden har kvar sitt id och sina linhöjder.
- **`testPoleZFas2`:**
  - **Efter:** `setPoles(After)` med "73.0105" och en rad med bara `zFas2` läses tillbaka exakt. Raden med bara `zFas2` sparas (den är inte tom) och får ett id.
  - **Före:** `setPolesBefore` med `zFas2` satt sparar inte värdet, och `polesBefore` ger det tomt.
  - **Fel:**
    - `zFas2 = "abc"` i efter ger `Invalid` med "Stolptabell efter har ett ogiltigt tal på rad 1 i kolumnen Koordinat Z inf.FAS2."
    - `height = "abc"` i före ger "Stolptabell före har ett ogiltigt tal på rad 1 i kolumnen Koordinat Z mark."
  - **Kopieringen:** `copyBeforeToAfter` ger tom `zFas2` på alla rader.
  - **Bara Z ändras:** en ändring av bara `zFas2` lämnar linhöjderna och de automatiska beräkningarnas `modified_utc` orörda.
- **Provprojektet** (`testProvProject`) får `zFas2` på två rader i efter, så att röktestet visar tooltipen. Den ena raden får en skillnad på 23 010 mm mot sin Z mark. Raderna och värdena står i rapporten.

### 10.6 `tests/poleimport_test.cpp` (paket 4)
**`testHeightVariants`:** en platt tabell med rubrikerna "Stolpnr", "N", "E", "Koordinat Z mark", "Avstånd föregående", "Ah", "Av" och "LKL".
- "Koordinat Z mark" blir Koordinat Z mark med samma poäng som "Koordinat H" på samma plats i samma tabell, och Säker.
- "Z mark" och "Koordinat Z" blir Koordinat Z mark, var för sig i samma tabell.
- En kolumn "Koordinat Z inf.FAS2" bredvid "Z mark" ger 0 poäng för Koordinat Z mark.
- De befintliga testerna (Banken Ver. 6, "H", "Koordinat H") går igenom oförändrade.

### 10.7 Det som kräver fönster
- Rubrikerna och tooltipsen provas med glaze-render (8.4), röktestet och handtestet.
- `tests/lineheight_test.cpp`, `sheetgrid_test.cpp` och `poleimport_flow_test.cpp` går igenom oförändrade.

---

## 11. Arbetspaket

Fyra Sonnet-agenter (high) arbetar samtidigt. Varje agent äger sina filer, och ingen fil delas mellan paketen.

### Gemensamt för alla paket
- **HÅRD REGEL, bara syntetiska data:** användarens projektfiler (`.kalkyl`), `system.db` under `%LOCALAPPDATA%`, filer på skrivbordet och i Dokument och listor över senaste projekt öppnas, läses och kopieras aldrig, inte ens för att hitta dem. Felsökning, tester och röktest körs bara med testernas egna data och provprojekt.
- **Byggkatalogen** ligger i repots rot och konfigureras med MSYS2:s cmake (`C:/msys64/ucrt64/bin/cmake.exe`):
  ```sh
  cmake -S . -B build-<paket> -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=C:/msys64/ucrt64/bin/gcc.exe -DCMAKE_CXX_COMPILER=C:/msys64/ucrt64/bin/g++.exe -DKALKYL_TESTS=ON -DFETCHCONTENT_SOURCE_DIR_GLAZEUI=C:/Users/sehoer/Source/Kalkyl/build/_deps/glazeui-src
  ```
- **Städning:** `build-<paket>` tas alltid bort när agenten är klar (`rm -rf build-<paket>`).
  - `build/` rörs aldrig: den byggs inte, rensas inte och konfigureras inte om.
- **Fel i ett annat pakets fil:** faller bygget i en fil som ett annat paket äger väntar agenten och försöker igen. Den ändrar aldrig filen.
- **Steg 0:** paket 1 skriver inom några minuter `pole_table.h` och `table_text.h` ordagrant ur 6.1 och 6.2, med kroppar som kompilerar. De andra paketen börjar med de delar som inte beror på dem och bygger när steg 0 finns.

### Paket 1: tal, radmodell och jämförelse (`build-rad`)
- **Äger:**
  - `libs/tableText/table_text.h`, `table_text.cpp` och `CLAUDE.md`,
  - `libs/poleTable/pole_table.h`, `pole_table.cpp` och `CLAUDE.md`,
  - `libs/autoMode/auto_mode.h`, `auto_mode.cpp` och `CLAUDE.md`,
  - `libs/CLAUDE.md`,
  - `tests/tabletext_test.cpp`, `tests/poletable_test.cpp`, `tests/automode_test.cpp` och `tests/poleview_test.cpp`.
- **Arbete:** 6.1–6.3, 7.3, 10.1–10.3.
- **Bygg och kör:** `ctest -R "tabletext|poletable|automode|poleview|lineheight"`. `lineheight` är med för att `kFieldCount` ändras.
- **CLAUDE.md:**
  - `libs/tableText/CLAUDE.md`: de tre funktionerna och regeln att de aldrig går via double.
  - `libs/poleTable/CLAUDE.md`: `kZFas2` (10), `kFieldCount` 11, `zFas2`, `beforeField` -1, kolumnordningen i efter, "3 Koordinat Z mark" och de två funktionerna för höjden över mark.
  - `libs/autoMode/CLAUDE.md`: enligt 6.3.
  - `libs/CLAUDE.md`: raderna `tableText/` (exakt räkning i decimaltext) och `poleTable/` (Koordinat Z inf.FAS2 bara i efter).
  - Rapporten innehåller texten till `tests/CLAUDE.md`.

### Paket 2: projektfilen (`build-projekt`)
- **Äger:** `libs/projectdb/dev_migration.h`, `project_db.h`, `project_db.cpp`, `project_data.h`, `project_data.cpp` och `CLAUDE.md`, och `tests/projectdb_test.cpp`.
- **Arbete:** 6.5, 9 och 10.5.
- **Bygg och kör:** `ctest -R "projectdb|poleimport_flow"`.
- **CLAUDE.md:** `libs/projectdb/CLAUDE.md` enligt 6.5. Rapporten innehåller texten till `tests/CLAUDE.md`.

### Paket 3: tabellen (`build-grid`)
- **Äger:** `libs/poleGrid/pole_grid.h`, `pole_grid.cpp` och `CLAUDE.md`, och `tests/polegrid_test.cpp`.
- **Arbete:** 6.4 och 10.4.
- **Bygg och kör:** `ctest -R polegrid` och målet `kalkyl`.
- **CLAUDE.md:** `libs/poleGrid/CLAUDE.md` enligt 6.4.

### Paket 4: fönstren och importen (`build-fonster`)
- **Äger:**
  - `src/windows/main_window.glazeui`, `src/windows/main_window.cpp`, `src/windows/pole_import_dialog.glazeui` och `src/windows/CLAUDE.md`,
  - `libs/poleImport/recognize.cpp` och `libs/poleImport/CLAUDE.md`, och `tests/poleimport_test.cpp`.
- **Arbete:** 5, 6.6, 7.1, 7.4, 7.5, avsnitt 8 och 10.6.
- **Bygg och kör:** `ctest -R "poleimport"`, glaze-render och röktestet (8.4).
- **CLAUDE.md:**
  - `src/windows/CLAUDE.md`, raden för `main_window.glazeui`:
    - `stolpGrid` har Koordinat Z mark,
    - `efterGrid` har tolv kolumner med Koordinat Z inf.FAS2 efter Koordinat Z mark,
    - upplysningen.
  - `src/windows/CLAUDE.md`, raden för `main_window.cpp`: frågan Kopiera från Stolptabell före… räknar raderna med Koordinat Z inf.FAS2.
  - `src/windows/CLAUDE.md`, raden för `pole_import_dialog.glazeui`: rubriken Koordinat Z mark.
  - `libs/poleImport/CLAUDE.md` enligt 6.6.
  - Rapporten innehåller texten till `tests/CLAUDE.md`.

### Regler för alla implementeringsagenter
- **Kommentarer:**
  - Varje funktion, klass och logisk del har en kommentar på 2–5 rader.
  - Inline-kommentarer är korta och säger bara vad som händer.
  - Ingen historik i kommentarerna: inget om vad som ändrats, vem, när eller hur det var förut. "Hette Koordinat H" får inte stå i en kommentar.
- **Fönster:**
  - Fönster görs bara med GlazeUI:s 3-filsmetod.
  - Layouten står bara i `.glazeui`, och `.glazeui` har ingen logik.
  - Klassen ligger utanför namespace, och designraden `// glazeui-design: ui=Slate theme=slate(Windows) style=0 lang=sv` står kvar.
  - Från GlazeUI inkluderas bara `<glaze/glaze.h>` och `<glaze_threads/threads.h>`.
- **Filredigering:**
  - Filer ändras bara med verktygen Edit och Write, aldrig med Python- eller sed-skript.
  - Skalet används bara för bygge, körning, test och läsning.
  - `setColumns`-raderna ändras enligt regeln i avsnitt 8.
- **Hooken `~/.claude/hooks/only-c-drive.sh`** granskar varje verktygsanrop, också filinnehållet. Den stoppar:
  - två bakvända snedstreck i rad,
  - ett bakvänt snedstreck och en bokstav efter skiljetecken eller blanksteg och före citattecken eller slut,
  - andra enhetsbokstäver än C följda av kolon.

  **Därför:**
  - råa strängliteraler `R"sql( … )sql"` och `R"( … )"` för SQL och reguljära uttryck,
  - teckenklasser som `[.]`,
  - `char{10}`, `char{9}` och `char{34}`, och U+00A0 som `char`-värden,
  - snedstreck framåt i sökvägar,
  - bracket-argument och `string(ASCII 10 NL)` i CMake.
- **Varningar:** bygget är fritt från varningar (`-Wall -Wextra`).
- **Versionen (0.7.0)** rörs inte.
- **Inga commits.**

---

## 12. Integration (samordnaren)

1. **Bygget utan varningar** i `build/`: `cmake --build --preset debug 2>&1 | grep -i warning` ger ingen utdata.
   - `PoleRow` och `kFieldCount` ändras, så varje objekt som tar in `pole_table.h` måste byggas om.
   - `ninja -C build -t deps` kontrolleras för objekt med `#deps 0`, som inte byggs om efter en headerändring. De tas bort och byggs igen.
2. **Testerna** i en tillfällig `build-verify`, konfigurerad som i 11 och med `-DGLAZE_TOOLS=ON`:
   ```sh
   cmake --build build-verify && ctest --test-dir build-verify --output-on-failure
   ```
   Alla tester går igenom, också de nya i avsnitt 10.
3. **glaze-render** ger exit 0 på `main_window.h` och `pole_import_dialog.h`.
4. **Kontroller:**
   - `grep -rn "Koordinat H" libs src` ger ingen träff. Skälet "koordinat H" i `recognize.cpp` skrivs med litet k och gäller filens rubriker.
   - `git diff --stat libs/poleView libs/lineHeight libs/sheetGrid libs/systemdb` är tom.
   - Versionen är 0.7.0.
5. **Röktest** med provprojektet `build-verify/prov/Prov åäö.kalkyl`: Stolptabell efter har Koordinat Z mark och Koordinat Z inf.FAS2, och en cell visar "23 010 mm".
6. **Städning:** inga `build-*` utom `build/` finns kvar.
7. **CLAUDE.md och `TODO.md`** enligt avsnitt 14. Användaren får handtestet i avsnitt 13.

---

## 13. Handtest (användaren)

**Provdata:** stolpar ur Excel.
- Skriv i A1 `="STO"&(ROW()+99)`, i B1 `=6600000-ROW()*300`, i C1 `=400000` och i D1 `=50`, och fyll ner till rad 20.
- Kopiera A1:D20 och klistra in på den tomma raden i Stolptabell före.
- Välj "Kopiera från Stolptabell före…" i Stolptabell efter.

**Rubrikerna**
1. **Stolptabell före:** kolumnen heter "Koordinat" / "Z mark", och rubrikens tooltip är texten i 7.1.
2. **Stolptabell efter:** "Koordinat" / "Z mark" följs av "Koordinat" / "Z inf.FAS2" och sedan Avstånd föregående.
   - Den nya rubriken ryms utan "…", och kolumnen är ungefär lika bred som Koordinat Z mark (Ö1).
   - Rubrikens tooltip börjar med "Kedjeinfästning FAS2".
3. **Importera stolptabell…:** fältlistan säger "Koordinat Z mark", och förhandsvisningens rubrik är "Koordinat" / "Z mark".

**Höjden över mark**
4. **Skriv 73,01 i Koordinat Z inf.FAS2 på STO105** (Z mark 50). Cellen visar "73,01", och tooltipen är "23 010 mm".
5. **Exakt avrundning:** skriv 50,1234 i Z mark och 73,1339 i Z inf.FAS2 på STO106. Tooltipen är "23 011 mm".
6. **Negativt och noll** på STO107 (Z mark 50): Z inf.FAS2 49,85 ger "-150 mm", och 50 ger "0 mm".
7. **Stora tal** på STO108: Z mark 0 och Z inf.FAS2 1234,5 ger "1 234 500 mm".
8. **Ändra Z mark** på STO105 till 40. Tooltipen blir "33 010 mm" direkt efter Enter.
9. **Tom Z mark eller tom Z inf.FAS2:** cellen har ingen tooltip.
10. **Ogiltig text** "abc" i Z inf.FAS2 återställs tyst.

**Jämförelsen och filtret**
11. **Z inf.FAS2 på en rad som är som i före** (STO110):
    - raden förblir gul,
    - infotexten ändras inte,
    - fliken Linhöjder får inget nytt block.
12. **Med filtret Förändrade ±2:** skriv en Z inf.FAS2 på en synlig rad som är som i före. Vyn och infotexten ändras inte, och raden förblir gul.
13. **Ändra Ah på STO105**, som har Z inf.FAS2 och en ändrad Z mark (punkt 8):
    - raden är rosa, Ah och Z mark är starkare rosa, och Z inf.FAS2 har radens ton,
    - tooltipen på Z inf.FAS2 är fortfarande bara höjden.
14. **Högerklicka på Z inf.FAS2 i den rosa raden:** Kopiera från Stolptabell före är släckt.
15. **Högerklicka på en ändrad Koordinat Z mark i en rosa rad:** Kopiera från Stolptabell före är tänd, och statusraden säger "Koordinat Z mark för STO105 är nu som i Stolptabell före: 50.".

**Urklipp, sparning och kopiering**
16. **Ctrl+C** på en markering över Z mark och Z inf.FAS2, och inklistring i Excel, ger två kolumner med decimalkomma och utan tusentalsavgränsare.
17. **Klistra in en kolumn med fem värden ur Excel** i Z inf.FAS2. Tooltipsen kommer direkt.
18. **Klistra in ett block i efter med elva kolumner** i tabellens nya ordning. Allt hamnar rätt.
19. **Ctrl+S, stäng och öppna igen:** Z inf.FAS2 och tooltipsen finns kvar.
20. **Kopiera från Stolptabell före…:**
    - Frågan säger "Koordinat Z inf.FAS2 töms på {n} rader, eftersom Stolptabell före inte har den."
    - Efter Ja är kolumnen tom.
21. **Skrivskyddat:** cellerna är låsta, och tooltipen med höjden syns.
22. **Ett projekt som sparats med 0.7.0** (en kopia) öppnas utan fråga, och Z inf.FAS2 är tom.

**Övrigt**
23. **Automatiskt läge:** normalspannet för faslinan i efter ger samma aₙ och aₙ,ΔH som före ändringen, eftersom H är Koordinat Z mark.
24. **Import:** en Banken-fil känns igen som förut. Fältet heter "Koordinat Z mark" i listan, men det är samma kolumner som letas upp.
25. **Mörkt och ljust läge, och ett smalt fönster:** rubrikerna är läsbara, och tabellen rullar i sidled.

---

## 14. CLAUDE.md och TODO.md

| Fil | Vem | Ändring |
|---|---|---|
| Rotens `CLAUDE.md` | samordnaren | Se nedan |
| `libs/CLAUDE.md`, `libs/tableText/CLAUDE.md`, `libs/poleTable/CLAUDE.md`, `libs/autoMode/CLAUDE.md` | paket 1 | 11, paket 1 |
| `libs/projectdb/CLAUDE.md` | paket 2 | 6.5 |
| `libs/poleGrid/CLAUDE.md` | paket 3 | 6.4 |
| `src/windows/CLAUDE.md`, `libs/poleImport/CLAUDE.md` | paket 4 | 11, paket 4 |
| `tests/CLAUDE.md` | samordnaren | Raderna för `tabletext`, `poletable`, `automode`, `poleview`, `polegrid`, `projectdb` och `poleimport` med paketens text |
| `doc/plans/CLAUDE.md` | samordnaren | Raden för den här planen |
| `TODO.md` | samordnaren | Se nedan |

**Rotens `CLAUDE.md`:**
- **Huvudfönstrets rad:**
  - Stolptabell före och efter har Koordinat Z mark.
  - Stolptabell efter har dessutom Koordinat Z inf.FAS2 efter Koordinat Z mark, bara i efter och utan jämförelse mot före, med höjden över mark i mm som tooltip.
- **Raden för `libs/tableText`:** "… och exakt räkning i decimaltext (skillnad, flytt av decimalpunkten och avrundning)".
- **Raden för `libs/poleTable`:** "… och Koordinat Z inf.FAS2 bara i efter".
- **Raden för `libs/projectdb`:** `coord_z_fas2`.
- **Avsnittet Data:** "… och i efter Av Fas1, Fas2 och Fas3 och Koordinat Z inf.FAS2".

**`TODO.md`:**
- Punkten "Koordinat Z FAS2" får de nya namnen (Koordinat Z mark i båda tabellerna och Koordinat Z inf.FAS2 i efter). Status ⬜ när planen är godkänd och 🔨 under implementeringen.
- Ny idé: "💡 `libs/lineHeight` räknar exakt i decimaltext med egna hjälpfunktioner. Låt `halfSum` och `roundedText` använda `tabletext::subtractDecimalText`, `shiftDecimalText` och `roundDecimalText` och liknande. Se doc/plans/2026-11-30_Koordinat_Z_fas2.md, K16."

---

## 15. Risker och luckor

1. **Inklistringen** är positionell (K15). Användaren styr var blocket hamnar, så det är ingen risk.
2. **En rad som bara skiljer sig i Z inf.FAS2 är "som i före"** (K8). Den kan stå i en grå rad med filtret Förändrade ±2, och den grå radens text säger "stolpar som i före". Det gäller fälten som finns i före.
3. **Kopiera från Stolptabell före… tömmer Z inf.FAS2** (K10). Frågan säger hur många rader som berörs. Det som senast publicerades går att få tillbaka genom att stänga utan att spara.
4. **`PoleRow` och `kFieldCount` ändras.** Objekt i `build/` utan registrerade beroenden byggs inte om och ger fel i körningen (minnet: Ninja tappar beroenden). Samordnaren kontrollerar med `ninja -t deps` (12, punkt 1).
5. **Steg 9 efter handtestet.** När användaren har öppnat sina projekt med steg 9 utökas steget inte. En senare schemaändring blir steg 10.
6. **Exakt räkning på två ställen** (K16) tills idén i `TODO.md` är gjord.
7. **Bredden på Z inf.FAS2** beror på typsnittet. `AutoMin` gör att rubriken alltid ryms, men kolumnen kan bli några px bredare än Koordinat Z mark. Reserven står i Ö1.
8. **Normalspannets "H"** står kvar i formuläret och anCalcs texter (Ö7). I stolptabellerna heter samma tal Koordinat Z mark.
9. **`libs/projectdb/CLAUDE.md`** säger att steg 8 inte är committat. Paket 2 rättar det.

---

### Kritiska filer för implementeringen
- C:/Users/sehoer/Source/Kalkyl/libs/poleTable/pole_table.h
- C:/Users/sehoer/Source/Kalkyl/libs/tableText/table_text.cpp
- C:/Users/sehoer/Source/Kalkyl/libs/autoMode/auto_mode.cpp
- C:/Users/sehoer/Source/Kalkyl/libs/poleGrid/pole_grid.cpp
- C:/Users/sehoer/Source/Kalkyl/libs/projectdb/project_data.cpp
- C:/Users/sehoer/Source/Kalkyl/src/windows/main_window.glazeui
