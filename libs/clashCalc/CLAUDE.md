# libs/clashCalc

Sammanslagningen enligt `ref/Sammanslagning.xlsm` som rena funktioner utan databas och GUI: avstånden fas–fas och fas–topp
för ett spann, listan med stolpar, stolparnas status, spannen, signaturen och SvK-geometrierna. Biblioteket heter
`kalkyl_clashcalc`, namnrymden `kalkyl::clashcalc` och includes skrivs `"clashCalc/clash_calc.h"`.
Det beror på `lineCalc`, `lineHeight` och `poleTable` (PUBLIC, eftersom headrarna använder deras typer) och på `poleView`,
`autoMode` och `tableText` (PRIVATE). Planen är `doc/plans/2026-11-30_Sammanslagning.md` och rapporten
`doc/research/2026-11-30_Sammanslagning_berakning.md` (felen E1–E31).

| Fil | Innehåll |
|---|---|
| `CMakeLists.txt` | Biblioteket `kalkyl_clashcalc` (testerna `clashcalc`, `clashcalc_sample`, `clashcalc_facit` och `clash_input` ligger i `tests/`) |
| `clash_calc.h` | Typerna (`SpanInput`, `PoleInput`, `LineLoads`, `Settings`, `SpanResult`, `Closest` med lastfallens nummer `loadCaseA` och `loadCaseB` och delledarna `subA` och `subB`, `PairRow`, `Issue`) och `calculateSpan`, kraven, `caseName` och `wireName` |
| `clash_calc.cpp` | Beräkningen: `ClashRules`, bäringen (`bisectorBearings`), isolatorutslaget, linornas ändpunkter, punkter och bågar, lovart och lä, Case 1 och 2, avståndsparen och domen |
| `clash_parts.h` | Delarna som testerna och 3D-vyn når: `bisectorBearings`, `chainSwing`, `conductorSwingGon`, `wirePoints`, `wireArc`, `arcDistance` och `segmentDistance`, och frågorna och punkterna för redovisningen och 3D: `subCount`, `wireExists`, `caseHasWind`, `chainPoints` (kedjans infästning, ände och delledarnas fästen), `wireCurve` (linbågen i N, E, Z: arkets 20 punkter i läget Excel, `samples` punkter i läget Ny) och `spanFraction` (strecket på spannlinjen) |
| `clash_distance.cpp` | `arcDistance` (gren och gräns på två parabelbågar) och `segmentDistance` (sträcka mot sträcka i 3D) |
| `clash_input.h`, `clash_input.cpp` | Per stolpe-indatat som det sparas (`StoredPole`, `StoredSettings`, `Field`, `acceptValue`), de egna linhöjderna per spann (`StoredSpan`, `isEmptySpan`, `keptSpans`), de länkade värdena (`ValueSource`, `ShownValue`, `poleValues`, `spanValues`), `isEmptyPole`, stolpens status (`poleStatus` enligt planen 9.4.1, `statusText` med texterna i 9.8.1), `keptPoles`, listan (`poleList` via `poleview::filterMarks` och `changedArea`), spannen (`DocLines`, `SpanInfo` med `LineInfo` och `PoleInfo`: linornas namn, σ₀ och linhöjd, stolptyp och Koordinat Z mark som fönstret visar men beräkningen inte läser och signaturen inte tar med, `PlannedSpan` med `reasons`, `notes`, `shortNotes` och `info`, `planSpans` med orsakerna i 9.8.2 och 9.8.3 och anmärkningarna i 9.8.4) och signaturen (`signatureOf`, `std::to_chars`) |
| `clash_sheet.h`, `clash_sheet.cpp` | Stolptabellens modell i fliken Sammanslagning (en spalt per stolpe): raderna (`SheetItem`, `SheetKind`, `SheetRowDef`, `poleSheetRows`, `sheetRowOf`), cellen (`SheetPoleInfo`, `SheetCellView`, `sheetCell` med text, lås vid Spänn, länk, dämpad och tooltip), kontrollen av inmatad text (`acceptSheetText`), skrivningen i posten (`applySheetValue`, `ownValue` som länkar igen vid tom text eller samma tal) och kopians text (`sheetCopyText`) |
| `svk_geometry.h`, `svk_geometry.cpp` | SvK:s 24 stolptyper (`svkGeometries`) ur VBA:n rad 2611–2888, i rullistans ordning |

## Regler

- **Spänn** ger 0 i Ah, Av, kedja, tillsatsvikt och brytvinkel i `PoleInput`, men en känd brytvinkel används i bäringen.
- **Länkade värden** (PM:et A13): `poleValues` och `spanValues` säger vilket värde som gäller och varifrån det kommer (`ValueSource`). `planSpans` använder dem, och fönstret visar dem.
  - **Av per fas:** eget (`StoredPole::avM`), annars Stolptabell efter (Av, Av Fas2, Av Fas3), annars saknas.
  - **Topplinans Av:** kryssrutan (`topAvFromFas2`) ger Av FAS2, annars eget (`topAvM`), annars Linhöjder (`StoredHeights::topAv`), annars förvalet Av FAS2 med en anmärkning. Gäller bara i läget Ny (S15).
  - **Linhöjderna per spann:** eget (`StoredSpan`), annars Linhöjder (mittfasen för faslinan, topplinan för topplinorna), annars 25,0 m med en anmärkning.
  - Egna värden och kryssrutan gör posten icke-tom (`isEmptyPole`) men stolpen tom i listan (`poleStatus`). `keptSpans` behåller spann som är grannrader i efter (`lineheight::afterSpans`).
- **Lyft (S16):** `swingCore` vänder kedjan uppåt när V − Gk·g/2 < 0 i läget Ny, och när V < 0 i läget Excel som arket.
- **Lovart i läget Excel:** rollen kan växla mitt i slingan. `runExcel` hoppar då ur slingorna som arket (`line_5`–`line_8`), och den sista rollen väljer FALL-kolumnen och Case 2.
- **Inklistring som byter kedjan:** `opensWithSuspension` säger vilka celler som Häng låser upp.
- **Av per fas i båda lägena:** `planSpans` ger varje fas sitt eget Av, som arkets "per fas".

- **Koordinatsystemet** (planen 3.3):
  - FAS2 är origo och har ingen egen X/Z. N och E är FAS2:s läge, och Z är Koordinat Z FAS2 (kedjeinfästningen).
  - X ligger längs bisektrisen, plus åt höger i tabellens riktning. En punkt med förskjutningen x ligger i N₀ + x·cos b och E₀ + x·sin b.
  - Z är uppåt. Talen i `Arc`, `Closest` och `wirePoints` är N, E, Z. `wireArc` är relativt FAS2 vid stolpe 1, och `wirePoints` och `Closest` är absoluta.
  - Bäringen är i gon, 0 = norr, medurs. Spannets bäring ger "höger" för vänster vind: vänster vind (TECKEN +1) blåser åt höger om spannet.
- **Lägena** (planen 7):
  - **Excel** porterar VBA:n formel för formel (`calcLindata`, `Smsl_Avstand`, `redovisaIsolatorutslag`, `redovisaLinutslag`
    och `calcBaring` i `ref/vba/5420_Verktyg/Linber_Smsl_20160421.bas`) och stämmer med provets ark 6 och 7 och tabellen i ark 2.
  - **Ny** rättar felen och räknar exakt.
  - **`ClashRules`** i `clash_calc.cpp` är enda stället för Excels grenar, med avvikelsens nummer (E1, E2, E4, E5, E8–E13, S14–S16) i en
    kommentar. Att ta bort Excel är att ta bort `CalcMode::Excel`, `ClashRules` och grenarna som läser fälten.
    Läget Excel använder arkets π (`Settings::pi`, 3,1416) och 3,1415 på de ställen VBA:n hårdkodar det (E5).
  - Stakningsmallen avrundas till jämnt heltal (E2), fasens utslag avrundas till två decimaler gon före användning (E4) och
    kedjans vindlast är 0 (E1) i läget Excel. Topplinans utslag räknas med Av Fas2 i läget Excel och med `topAvM` i läget Ny (S15).
  - Bäringen in i `PoleInput::bisectorGon` räknas av anroparen med `bisectorBearings`. Läget Excel är en port av `calcBaring` och kan ge en bäring
    utanför [0, 400), och då blir förskjutningen 0 (E10). Läget Ny är exakt och normerad.
- **Isolatorutslaget:**
  - Kedjans längd, vikt och Av är per fas, topplinan använder stolpens topplinehållare (`PoleInput::topHolderLengthM`, `topHolderWeightKg`) och ingen tillsatsvikt.
  - Spänn har ingen kedja och inget utslag, och Ah, Av, kedjan, topplinehållaren och brytvinkeln används inte (K18).
  - Stolpens kryssruta "Hängkedjan har samma utslag som linan" (`PoleInput::sameSwingAsConductor`) ger φ = atan(TECKEN·QWc/(I + qe)) vid brytvinkeln 0.
  - Topplinehållaren och kryssrutan är per stolpe (PM:et A12). `poleStatus` kräver hållarens längd och vikt för en hängstolpe med en topp.
- **Kedjans vindlast i läget Ny** (planen 7.6): W = TECKEN·M·q·D·Lk med D = `kChainWindWidthM` (0,32 m), H = linans last + W
  och tan φ = (H − W/2)/(V − Gk·g/2). Lastfall utan vind (M = 0) ger W = 0. `Swing::chainWindN` är W.
- **Det exakta minsta avståndet i läget Ny** (planen 7.7): varje delledare är en parabel P(u) = S + u·C + u·(1 − u)·B.
  `arcDistance` söker minimum med gren och gräns över parametrarna och garanterar svaret i [sant, sant + `kExactToleranceM`]
  (1·10⁻⁶ m, felet är alltid uppåt). Taket är 100 000 rutor per bågpar och ger inget svar (Error). Två bågar med exakt samma form
  och parallella kordor är värsta fallet (några tusen rutor), och i verkliga spann är lastfallens bågar olika.
- **Lovart och lä:**
  - Excel räknar som arket (referenspunkten 100 m åt höger ur lastfall 12, mittpunkterna i 201-F vid vänster vind och i lastfall i och n vid höger vind, E11).
  - Ny mäter mittens sidoläge i 201-F (medel över delledarna) mot spannets högra normal: vid vänster vind tar den mest vänstra linan vinden först, vid höger
    vind den mest högra. Lika inom 1 mm räknar båda rollfördelningarna (S10).
- **Case 2:** Excel räknar villkoret (vinklarna alpha och beta i plan) över alla stadiekombinationer och använder det som gäller efter den sista (E12). Ny
  räknar det per stadiekombination och roll, och `Closest::caseNo` är minimumets riktiga fall (S11, S12).
- **Resultattabellen** (`PairRow`, `TableCell`) har arkets rader (7–18) och kolumner FALL 1–8 per vindriktning. Fas–topp får det udda fallet när toppen har 100 %,
  och fas–fas och topp–topp när första linan har det. Topp–topp visas men prövas aldrig mot något krav (E22).
- **Godkänt:** `phasePhaseOk` är min ≥ 0,007·Um och `phaseTopOk` min ≥ 0,006·Um, som double, och exakt lika med kravet är godkänt (B5).
- **Indata:** `calculateSpan` kontrollerar spänningsnivån, faskonfigurationens avstånd, topplinehållaren på varje hängstolpe med topplina, lastfallstabellerna och koordinaterna och svarar
  med `Issue` (Missing eller Error) och inget resultat. Resten, som texterna i planen 9.8, ägs av `clash_input`.
- **Rena funktioner:** inget tillstånd, ingen I/O. Resultatet lagras aldrig, det räknas om från indata (planen 8).
- **Användare:** `libs/projectdb` (indatat, spannposterna och `clashLines`), `src/windows/main_window.*` och `clash_span_dialog.*` (listan, spannen och detaljfönstret).
