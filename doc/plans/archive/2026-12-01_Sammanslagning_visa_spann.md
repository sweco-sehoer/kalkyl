# Sammanslagning: Visa spannet… som Excel-utskriften, med en 3D-flik

- **Datum:** 2026-12-01, uppdaterad 2026-12-02 efter användarens svar.
- **Status:** ⬜ beslutad. Besluten står i avsnitt 16. Inga frågor är öppna.
- **Version:** 0.9.0, satt av samordnaren på användarens begäran 2026-12-02.
- **Grund:** commit 2c14975 (stolptabellen och spanntabellen i fliken Sammanslagning). Planen bygger på [2026-11-30_Sammanslagning.md](2026-11-30_Sammanslagning.md).
- **Databasen:** ingen schemaändring och inget nytt migreringssteg. `kSchemaVersion` förblir 12 (9.10).
- **Underlag, bara `ref/` och syntetiska data:**
  - `ref/Sammanslagning Topp Opto 379-380.pdf`, förlagan för sidan;
  - `ref/Sammanslagning.xlsm`, bladet "Sammanslagning utskrift" (`xl/worksheets/sheet4.xml`) och färgerna i `xl/styles.xml`;
  - `ref/vba/5420_Verktyg/Linber_Smsl_20160421.bas`. Ett radnummer utan filnamn gäller den filen;
  - GlazeUI i `build/_deps/glazeui-src`: MANUAL-avsnitten `canvas-3d`, `canvas-meshes`, `canvas-layers` och del-vyerna, och `widgets/canvas.h`, `canvas/camera.h`, `canvas/shape.h`.
- **Bindande:** namnen i avsnitt 9 och texterna i 5 och 6. Vill ett paket ändra något säger det till, och samordnaren beslutar.

**Ord i planen:**

- **Ei och Ep** är linans två stadier: ny lina och lina efter krypning.
- **Delledare** är en av linorna i en fas. Triplex har tre.
- **Linbåge** är en delledares kurva mellan stolparna i ett lastfall, ett stadium och en vindriktning.
- **Vila** är lastfall 201-F i Ep, alltså utan is och vind.

---

## 0. Sammanfattning

- **Detaljfönstret får två flikar.**
  - **Redovisning** visar samma sak som Excel-utskriften, i samma ordning och med samma rubriker, tabeller och färger.
  - **3D** visar spannet i rymden. Den öppnar med alla lastfall och alla linor synliga och med de två minsta avstånden markerade. Syftet är att kunna kontrollera att beräkningen är rätt.
- **Peka på en linbåge i 3D** för att se lina, delledare, lastfall, stadium och vindriktning.
- **Dokumentation får en ny grupp, Projekt,** överst, med raderna Projektnamn och Projektnummer. Redovisningens rubrikrad använder Projektnamn.
- **Beräkningen ändras inte.** `clashCalc` visar bara mer av det den redan räknar.
- **Fyra paket** med egna filer. Bara paket 4 rör `src/windows/`.

---

## 1. Användarens önskemål

- Fönstret bakom "Visa spannet…" ska visa det som Excel-utskriften visar. Layouten ska följa PDF:en.
- Fönstret ska få en flik med spannet i 3D.
- Svaren på planens frågor står ordagrant i avsnitt 16.

---

## 2. Förlagan: PDF:en

### 2.1 Delarna

PDF:en är en sida i A2, stående. Den är utskriften av området A2:X67 på bladet "Sammanslagning utskrift". Kolumnerna B och O är smala sidolister med lodrät text.

| # | Del | Innehåll |
|---|---|---|
| R1 | Titelraden | "REDOVISNING SAMMANSLAGNING", "SS-EN 50341-2-18" och SWECO-loggan |
| R2 | Rubrikraden | "CL4 S1-3 379-380" |
| R3 | Lindata | "LINA 1 (TOPPLINA):" och "LINA 2 (FASLINA):" med linans namn, normalspann aₙ, uppspänning σ₀ och linhöjd, och en notis om ett annat blad |
| R4 | Faskonfiguration | Antal linor per fas, vågrätt och lodrätt avstånd och en figur med prickar |
| R5 | Övrigt | Spannlängd, topplinehållarens längd och vikt, spänning Uₖ, krav fas–fas och fas–topp |
| R6 | Koordinater | Per stolpe: stakningslinje X och Y, kedjeinfästning FAS2 X, Y och Z, bäring och brytningsvinkel, och en förklaringsruta |
| R7 | Stolpe 379 och 380 | Stolptyp, kedjans längd och vikt, kedjetyp, ah, av och brytningsvinkel per fas, tillsatsvikt |
| R8 | Geometri (m) | FAS1, FAS3, TOPP1 och TOPP2, X och Z, per stolpe |
| R9 | Resultat vänster vind | Rubrik i rosa med pilen →, FALL 1–8, stadium och vindandel för lina 1 och 2, sex rader fas–topp, tre rader fas–fas och en rad topp–topp |
| R10 | Resultat höger vind | Samma, rubrik i ljusgrönt med pilen ← |
| R11 | FAS <--> TOPP | Minsta avståndet, lastfallen, Case, en spannlinje med ett streck där minimum ligger, jämförelsen mot kravet och OK |
| R12 | FAS <--> FAS | Samma för fas–fas |
| R13 | Stolpgeometri | En ljusorange yta per stolpe med FAS som blå och TOPP som röda prickar, 10 punkter per meter (rad 870–1098) |
| R14 | Sidfoten | Signatur, version och utskriftsdatum |

### 2.2 Färgerna

Fyllningen för varje cell i rad 2–67 är läst ur `sheet4.xml` och `styles.xml`.

| Färg | RGB | Var |
|---|---|---|
| Vit | FFFFFF | Värden och varannan resultatrad |
| Ljusgrå | D9D9D9 | Titelraderna, etiketterna, resultatrubrikerna, sammanfattningsraderna, och FALL 3–6 på fas–fas och topp–topp |
| Mörkgrå | A6A6A6 | Blockrubrikerna ("Koordinater", "Stolpe 379", "LINA 1") |
| Ljusorange | FCD5B4 | Varannan resultatrad, två tomma rader i tabellen och Stolpgeometri |
| Mörkorange | E26B0A | Minimum i resultattabellerna (rad 1320–1341) |
| Rosa | E6B8B7 | "VÄNSTER VIND" |
| Ljusgrön | D7E4BC | "HÖGER VIND" |
| Grön | 92D050 | OK (rad 1264, 1306) |
| Röd | FF0000 | EJ OK (rad 1259, 1301) och TOPP i Stolpgeometri |
| Blå | 0000FF | FAS i Stolpgeometri |
| Grå text | 808080 | Det större talet när en cell har både Case 1 och Case 2 (rad 3887–3891) |
| Mörkblå | 1F497D | Spannlinjen, avläst ur PDF:en |

### 2.3 Reglerna i makrot

- **Mörkorange:** en cell färgas när dess text innehåller minimum med en decimal (rad 1314–1344). Det är en sökning på del av text, så "16,0" färgas vid minimum 6,0.
- **Grå del:** är Case 1 större än Case 2 blir Case 1 grått, annars Case 2.
- **Strecket på spannlinjen** (rad 1206–1237): vågräta avståndet från stolpe 1:s FAS2 till minimumets första punkt, delat med spannlängden. **Första punkten ligger alltid på parets första lina** (`firstPhase`, rad 3427, 3451, 3492, 3515), oavsett vilken lina som har full vind. I Kalkyl är det `Closest::pointA`.
- **Lastfallen i R12** står i samma ordning: parets första lina överst (rad 3434, 3498).
- **Fel på utskriften:** fas–fas-strecket ritas 18 punkter för långt åt höger (rad 1222). Fas–topp-strecket är rätt (rad 1237).
- **Texten** är alltid "x m > krav m", också när avståndet är för litet, och 6,0 skrivs "6" (rad 1252, 1294).

---

## 3. Färgerna i 3D

Excel-makrots textfil till Microstation innehåller inga färger. Den enda uppgiften är en kommentar om att minsta avståndet är gult (rad 1348). Användaren har valt egna färger på mörk bakgrund.

| Del | RGB |
|---|---|
| Bakgrund, i båda lägena | 28, 30, 34 |
| FAS1 | 80, 160, 255 |
| FAS2 | 70, 215, 170 |
| FAS3 | 175, 130, 255 |
| TOPP1 | 255, 95, 85 |
| TOPP2 | 255, 120, 200 |
| Minsta avstånden | 255, 230, 0 |
| Isolatorkedjor, ok och topplinehållare | 200, 200, 200 |
| Stolpar | 150, 150, 150 |
| Mark | linje 90, 115, 70 och yta 60, 80, 50 med alfa 110 |
| Vindpil | 230, 230, 230 |
| Text | 235, 235, 235 med mörk kant |
| Linan under pekaren | 255, 255, 255 |

- Varje lina har en egen färg, så att man kan följa den när många linbågar ligger tätt.
- **Fyra styrkor** på linjerna, med bredd i px på skärmen: Strong (3 px), Normal (2 px), All (1 px, alfa 130) och Dim (1,5 px, alfa 90).

---

## 4. Nuläge

- **`ClashSpanDialog`** visar indatat som löptext, två listor och två sammanfattningsrader. `MainWindow::smslVisaBtnClicked` öppnar den med `setSpan(PlannedSpan, SpanCalculation)`.
- **Efter commit 2c14975** består fliken Sammanslagning av två tabeller. Stolptabellens modell är `libs/clashCalc/clash_sheet.*`, och `updateClashSelection` ritar den valda stolpen med `poleGeometryOf(StoredPole, …)`. Planen ändrar inget av detta.
- **`ClashGeometryView`** ritar en stolpe i skala och går att återanvända.
- **Dokumentation** byggs av tabellen `kByggPmRows` i `main_window.cpp`. Tre ställen använder fasta radnummer: `kConductorRows` {0, 2, 3}, `kRightTopDef` 3 och rad 1 för Konfiguration (rad 40, 147 och 1468). De måste följa med när två rader läggs till överst.
- **GlazeUI** har det 3D behöver: `Canvas` med `Camera3D`, musgester, `polyline3`, `text3`, `marker3`, `polygon3`, lager, del-vyer, `zoomToBox`, `renderToBitmap` och träffprövning. `hitTest(Point, HitOptions)` prövar linjer i rymden med en tolerans på skärmen. `Widget::toolTipAt` kan ge en tooltip per del.

**Det som saknas i dag:**

| Behövs för | Saknas | Läggs i |
|---|---|---|
| R3, R7 och marken i 3D | Linornas namn, σ₀, linhöjd, stolptyp och Koordinat Z mark | `SpanInfo` (9.3) |
| R9–R10 | Kolumnernas stadium och vindandel, regeln för orange och grå | `clash_report` (9.7) |
| R11–R12 | Strecket på spannlinjen | `spanFraction` (9.2) |
| 3D, minimum | Lastfallens nummer och delledaren i `Closest` | 9.1 |
| 3D, linbågar och kedjor | Kurvan och kedjans punkter per lastfall | `wireCurve`, `chainPoints` (9.2) |
| R2 | Projektets namn | Dokumentation (9.10) |

---

## 5. Fliken Redovisning

### 5.1 Fönstret

```
+-- Spann ST0379–ST0380 ------------------------------------------------------------+
| [ Redovisning ] [ 3D ]                                                             |
|  REDOVISNING SAMMANSLAGNING                                    SS-EN 50341-2-18     |
|  Projektnamn ST0379–ST0380                                                          |
|  [Lindata]          [Koordinater]   [Stolpe ST0379]    [Stolpe ST0380]              |
|  [Faskonfiguration]  Stolpe ST0379   ...                ...                         |
|  [Övrigt]            Stolpe ST0380  [Geometri (m)]     [Geometri (m)]               |
|  RESULTAT SAMMANSLAGNING  VÄNSTER VIND →   RESULTAT SAMMANSLAGNING  HÖGER VIND ←    |
|  FAS ↔ TOPP | 5,2 m | Lastfall … | (Case 2) | ----|---- | 5,2 m > 2,52 m | OK       |
|  FAS ↔ FAS  | 6,0 m | Lastfall … | (Case 1) | --------| | 6,0 m > 2,94 m | OK       |
|  [Stolpgeometri]                                                                    |
|  +- Stp ST0379 ------------+  +- Stp ST0380 ------------+                           |
|  Om beräkningen: läge, konstanter, anmärkningar                                     |
|                                                                          [ Stäng ]  |
+-------------------------------------------------------------------------------------+
```

- **Storlek:** 1520 × 900 vid start, minst 820 × 560. Sidan rullar i båda led när fönstret är mindre.
- **Bladet ser ut som papper** också i mörkt läge, som linhöjdsbladet.
- **Sidolisterna blir rubrikrader.** Varje block får en mörkgrå rad (A6A6A6, fet text) med sitt namn vågrätt, som "Koordinater" och "Stolpe 379" redan har i PDF:en. De smala kolumnerna B och O tas bort. "Kombinationer" står i den tomma etikettcellen till vänster om FALL 1. "Stolpgeometri" är en rubrikrad sist i resultatbladet, rakt ovanför ritningarna.
- **Talen avrundas som i Excel:** i decimaltext, halvt bort från noll. 4,195 blir "4,20".
- **Saknade värden** visas som "–".
- **Stolpens namn:** börjar Stolpnr med en siffra skrivs "STP 379" och "Stp 379" som i PDF:en. Annars skrivs Stolpnr som det är, till exempel "ST0379".

### 5.2 Delarna

`in` är spannets indata, `r` resultatet och `info` det nya i 9.3.

| # | Innehåll och texter | Data |
|---|---|---|
| R1 | "REDOVISNING SAMMANSLAGNING" (fet) och "SS-EN 50341-2-18". Ingen logga | – |
| R2 | "{Projektnamn} {Stolpnr 1}–{Stolpnr 2}". Är Projektnamn tomt: "Spann {Stolpnr 1}–{Stolpnr 2}", med tooltipen "Fyll i Projektnamn i Dokumentation så visas det här." | Dokumentation, `in` |
| R3 | Rubrikrad "Lindata". "LINA 1 (TOPPLINA):" med namn, "Normalspann, aₙ (m)" (en decimal) och "Uppspänning, σ₀ (MPa) / Linhöjd (m)", till exempel "90 / 25". "LINA 2 (FASLINA):" likadant. Är topplina höger en annan lina: "LINA 1 (TOPPLINA VÄNSTER, TOPP1):" och sist "LINA 3 (TOPPLINA HÖGER, TOPP2):". Utan topplina: "Ingen topplina". Linhöjd som är förval får "(förval)". Notisen ersätts av spannets korta anmärkningar, eller "Linhöjden är spannets i fliken Linhöjder." | `info`, `in` |
| R4 | Rubrikrad "Faskonfiguration". "Antal linor per fas", "Horisontellt avstånd, kedjecentrum till linhållare (m)" och "Vertikalt avstånd, nedre lina till övre lina (m)" (två decimaler, "–" när de inte används), och figuren med delledarna i skala | `in.settings` |
| R5 | Rubrikrad "Övrigt". "Spannlängd (m)" (räknad, två decimaler), "Höjdskillnad, Z FAS2 (m)" (ny, tre decimaler), "Spänning Uₖ (kV)", "Krav minsta avstånd fas-fas (m)", "Krav minsta avstånd fas-topp (m)" (två decimaler) och "Beräkningsläge" (ny, "Ny" eller "Excel") | `r`, `in.settings` |
| R6 | "Koordinater". Per stolpe "Stolpe {Stolpnr}", "Stakningslinje" X och Y, "Kedjeinfästning, FAS2" X, Y och Z, "Bäring (bisektris) (gon)" och "Brytningsvinkel, stakningslinje (gon)" (tre decimaler). Stakningslinjen har samma tal som FAS2, med tooltipen "Stakningslinjen är alltid kedjeinfästning FAS2 i Kalkyl (PM A10)." Ruta: "X = Nord-Syd", "Y = Väst-Öst", "Bäring = Stolpens bisektris mot höger" | `in.pole1`, `in.pole2` |
| R7 | "Stolpe {Stolpnr}". "Stolptyp", "Isolatorkedjans längd (m)" och "vikt (kg)" FAS1–3 (två decimaler), "Kedjetyp (häng/spänn)", "ah (m)" och "av maxtemp (m)" FAS1–3 (två decimaler), "Brytningsvinkel (gon)" FAS1–3 (tre decimaler), "Tillsatsvikt (kg)". Nya rader: "Topplinehållare, längd (m)", "Topplinehållare, vikt (kg)", "Topplinans av (m)" och "Hängkedjan har samma utslag som linan" ("Ja" eller "Nej"). Vid Spänn står "–" på det som inte används | `in`, `info` |
| R8 | Rubrikrad "Geometri (m)". "FAS1 kedjeinfästning, X", "FAS1 kedjeinfästning, Z", samma för FAS3, "TOPP1 infästning, X", "TOPP1 infästning, Z" och samma för TOPP2 (tre decimaler) | `in` |
| R9, R10 | "RESULTAT SAMMANSLAGNING", "(5.4.3/SE.3)", "VÄNSTER VIND" med → eller "HÖGER VIND" med ←. "Kombinationer" och "FALL 1" … "FALL 8". "Lina 1 (topp)" och "Lina 2 (fas)" med till exempel "Ei 1,0". Sedan en tom rad, "FAS1 ↔ TOPP1" … "FAS3 ↔ TOPP2", en tom rad, "FAS1 ↔ FAS2", "FAS1 ↔ FAS3", "FAS2 ↔ FAS3", en tom rad och "TOPP1 ↔ TOPP2". Alla tio paren visas, med "–" när topplinan saknas. Raderna växlar ljusorange och vitt med början på ljusorange vid FAS1 ↔ TOPP1. FALL 3–6 är ljusgrå från FAS1 ↔ FAS2 och nedåt. Cellen är "6,9" eller "6,8 \| 5,8" med det större talet grått. Minimum är mörkorange. Tooltip med tre decimaler | `r.rows`, `r.phaseTop`, `r.phasePhase` |
| R11 | "FAS ↔ TOPP", minimum med en decimal, "Lastfall topp: …" och "Lastfall fas: …", "(Case n)", spannlinjen med streck, "5,2 m > 2,52 m" eller "… < …", "OK" eller "EJ OK". Tooltipen på minimum: tre decimaler, linorna, delledarna, lastfallen, stadierna, vinden och avståndet från stolpe 1. Utan topplina "–" och ingen dom | `r`, `spanFraction` |
| R12 | "FAS ↔ FAS", likadant, med parets första lina överst | `r` |
| R13 | `ClashGeometryView` per stolpe i paletten Sheet med rubriken "Stp {Stolpnr}" | `in` |
| R14 | Utelämnas | – |
| – | Sist "Om beräkningen": läget, konstanterna, kedjans vindbredd och toleransen (läget Ny), anmärkningarna och informationstexten. Texterna är dagens | `in`, `span.notes` |

Strecket ritas inom spannlinjens ändar. Tooltipen har det verkliga läget.

---

## 6. Fliken 3D

### 6.1 Skiss

```
| Visa [Alla lastfall v]  [Ei och Ep v] [Båda vindar v] [107-B v]  [x] Övriga linor  [ ] Ortografisk |
| [Hela spannet] [Längs spannet] [Från sidan] [Uppifrån] [Fas–topp] [Fas–fas]                        |
| ■ FAS1  ■ FAS2  ■ FAS3  ■ TOPP1  ■ TOPP2  ■ Minsta avstånd                                         |
| +-----------------------------------------------------------------------------------------------+ |
| |   STP 379   ====== alla linbågar, i linornas färger ======   STP 380               [Ö N Z]     | |
| |             gula linjer: Fas–topp 5,234 m och Fas–fas 6,015 m                                  | |
| +-----------------------------------------------------------------------------------------------+ |
| Alla 23 lastfall i Ei och Ep, vänster och höger vind, 946 linbågar. Minsta avstånd …               |
| Vänsterdrag vrider, … · FAS3 · delledare 2 · 206-C · Ep · höger vind                               |
```

### 6.2 Koordinaterna

- x är öster, y är norr och z är uppåt, i meter. Origo är stolpe 1:s FAS2.
- `clashCalc` räknar i ordningen N, E, Z. Scenen byter till E, N, Z. Testet prövar det.
- Spannets riktning är 0° rakt norrut och ökar medurs, som kamerans azimut.
- Vänster vind blåser åt höger sett från stolpe 1 mot stolpe 2. Spann rakt norrut: åt öster.

### 6.3 Vyerna

| Visa | Vad som syns | Förval |
|---|---|---|
| **Alla lastfall** | Alla linbågar för alla linor: 23 lastfall, Ei och Ep, båda vindarna, styrka All. Kedjorna med utslag. Båda minsta avstånden i gult | Vid start |
| **Minsta avstånd fas–topp** | Parets två linor (alla delledare) i sina lastfall och stadier, Strong. Minsta avståndet | Finns bara med topplina |
| **Minsta avstånd fas–fas** | Samma för fas–fas | |
| **Ett lastfall** | Alla linor i valt lastfall, stadium och vind, Normal | Lastfallet i det minsta avstånd som har minst marginal till sitt krav |

- **Stadium och vind** går att välja i Alla lastfall och Ett lastfall. Förvalet är Ei och Ep och Båda vindar. Rutan Lastfall är tänd bara i Ett lastfall.
- **Övriga linor** (förvald) är tänd i de tre sista vyerna. Där ritas linornas viloläge dämpat (Dim): i vyerna för minsta avstånd linorna utanför paret, i Ett lastfall alla linor.
- **Lastfall utan vind** (101-G, 102-E och 201-F) ritas en gång, eftersom båda vindarna ger samma linbåge. Texten säger "utan vind". De visas oavsett vilken vind som är vald.
- **Antal:** triplex med två topplinor ger 11 delledare gånger 86 linbågar (2 stadier × (20 lastfall med vind × 2 vindar + 3 utan)), alltså 946.
- **Läget Ny** ritar bågen med 64 punkter. **Läget Excel** ritar arkets 20 punkter, och bildtexten säger det.

### 6.4 Resten av scenen

- **Kedjor:** en linje från infästningen till kedjans ände efter utslaget, och ok till delledarna. Spänn har ingen kedja. De ritas för varje linbåge som syns, och dämpade i viloläget (handtest 2026-12-02).
- **Stolpar:** en lodrät linje genom FAS2, från Koordinat Z mark (annars från lägsta kedjeänden) till högsta infästningen, med stolpens namn. Infästningarna är små kvadrater i linans färg.
- **Mark:** en linje och en 40 m bred remsa mellan stolparnas Koordinat Z mark. Saknas någon ritas ingen mark, och bildtexten säger det.
- **Minsta avstånd:** en gul linje mellan `pointA` och `pointB`, prickar i ändarna och texten "Fas–topp 5,234 m".
- **Vindpil** mitt över spannet, när bara en vind visas.
- **Axlar** Ö, N och Z i en liten del-vy uppe till höger.

### 6.5 Kontrollen: vilken linbåge är det?

- Pekar man på en linbåge eller kedja blir den vit. Raden under vyn och tooltipen säger till exempel "FAS3 · delledare 2 · 206-C · Ep · höger vind". För kedjor läggs "kedja vid {Stolpnr}" till.
- Det görs med `hitTest(Point, HitOptions)` med 4 px tolerans. Ligger flera linbågar på samma plats gäller den översta.
- Träffar pekaren ett minsta avstånd visas dess text.

### 6.6 Kameran och musen

- Vänsterdrag vrider, mittendrag eller Shift+drag flyttar, hjulet zoomar.
- Elevationen går mellan −30° och 89°, avståndet mellan 1 och 5000 m.
- **Vid start ryms hela spannet i vyn**, med 24 px luft (`zoomToBox`). Ett nytt val i rutorna behåller kameran.

| Knapp | Kameran |
|---|---|
| Hela spannet (start) | Riktning + 35°, elevation 20°, allt i bild |
| Längs spannet | I spannets riktning, elevation 8°, 0,75 × spannlängden |
| Från sidan | Riktning − 90°, elevation 5°, stolpe 1 till vänster |
| Uppifrån | Elevation 89°, spannet uppåt i bilden |
| Fas–topp, Fas–fas | Mot minsta avståndets mitt, i spannets riktning, elevation 5°, max(20 m, 6 × avståndet) |

Kameran glider till läget på 250 ms.

---

## 7. Avsteg i PM:et

`res/sammanslagning_excel.md` får avsnittet "## Redovisningen i detaljfönstret":

- **V1.** Excel skriver alltid ">". Kalkyl skriver "<" när avståndet är för litet, och alltid en decimal.
- **V2.** Excel färgar en cell när texten innehåller minimum. Kalkyl jämför hela talet med en decimal.
- **V3.** Excel ritar fas–fas-strecket 18 punkter för långt åt höger på utskriften. Kalkyl ritar det rätt.
- **V4.** Topplinehållaren står per stolpe (A12).
- **V5.** Sidolisternas namn står vågrätt i rubrikrader.
- **V6.** Stakningslinjen har samma koordinater som FAS2 (A10).

---

## 8. Designbeslut

| # | Beslut | Varför |
|---|---|---|
| 1 | Redovisningen är en egen widget, `ClashReportSheet`, i nya `libs/clashReportSheet`. Innehållet byggs av rena funktioner. | Utskriftens sammanslagna celler och delvis grå text går inte i en vanlig lista. Samma mönster som linhöjdsbladet. |
| 2 | Stolpgeometrin återanvänder `ClashGeometryView` med paletten Sheet. | Återanvändning. |
| 3 | 3D är `ClashSceneView : glaze::Canvas` i nya `libs/clashSceneView`. Scenen byggs av rena funktioner. | Scenen kan testas utan fönster. |
| 4 | `clashCalc` ger 3D och redovisningen samma punkter som beräkningen använder. | Kontrollen blir meningslös om 3D räknar själv. |
| 5 | `SpanInfo` ingår inte i signaturen. | Namn och stolptyp påverkar inte svaret. |
| 6 | Ingen logga, sidfot eller utskrift. | Användaren sa ok (fråga 9). |
| 7 | Projektnamn och Projektnummer är två nya nycklar i `doc_value`. | Tabellen har fria nycklar, så schemat behöver inte ändras. |

---

## 9. API (bindande)

### 9.1 `clash_calc.h` (paket 1)

`Closest` får fyra fält sist. Avstånd, Case och punkter ändras inte.

```cpp
    int loadCaseA = 1;   // lastfall nr 1-23 för linan a (caseA == caseName(loadCaseA))
    int loadCaseB = 1;   // lastfall nr 1-23 för linan b
    int subA = 0;        // delledaren på a (0-2)
    int subB = 0;        // delledaren på b
```

`offer` i `clash_calc.cpp` sätter dem. `hf` betyder att linan a har full vind: `loadCaseA = hf ? i : n`, `loadCaseB = hf ? n : i`, `subA = hf ? e : f`, `subB = hf ? f : e`.

### 9.2 `clash_parts.h`, tillägg (paket 1)

```cpp
// Antalet delledare: 1 för topplinorna, faskonfigurationens för faserna.
int subCount(const SpanInput& in, Wire wire);
// Finns linan i spannet, med samma regel som tabellens rader?
bool wireExists(const SpanInput& in, Wire wire);
// Har lastfallet vind (vindfaktorn M är inte 0) för linan?
bool caseHasWind(const SpanInput& in, Wire wire, Stage stage, int caseNo);

// Kedjan vid stolpe 0 eller 1 i N, E, Z: infästningen, kedjans ände och delledarnas fästen.
// Spänn: änden är infästningen.
struct ChainPoints {
    std::array<double, 3> attachment{};
    std::array<double, 3> end{};
    std::array<std::array<double, 3>, 3> subs{};
    int subCount = 1;
};
ChainPoints chainPoints(const SpanInput& in, int pole, Wire wire, Stage stage, int caseNo, Wind wind);

// Linbågen i N, E, Z. Läget Excel: arkets 20 punkter. Läget Ny: samples punkter på bågen.
std::vector<std::array<double, 3>> wireCurve(const SpanInput& in, Wire wire, int sub, Stage stage,
                                             int caseNo, Wind wind, int samples = 64);

// Strecket på spannlinjen: vågräta avståndet från stolpe 1:s FAS2 till closest.pointA, delat med
// spannlängden (rad 1206-1237). Inte begränsat till 0-1.
double spanFraction(const SpanInput& in, const Closest& closest);
```

### 9.3 `clash_input.h`, tillägg (paket 1)

```cpp
// Det detaljfönstret visar men beräkningen inte läser. Ingår inte i signaturen.
struct LineInfo {
    std::string name;
    double tensionMpa = 0;
    ShownValue height;                     // spannets linhöjd och varifrån den kommer
};
struct PoleInfo {
    std::string poleType;
    std::optional<double> groundZM;        // Koordinat Z mark (poletable::kHeight)
};
struct SpanInfo {
    LineInfo phase;
    std::optional<LineInfo> top1;
    std::optional<LineInfo> top2;
    std::array<PoleInfo, 2> poles;
};
```

`PlannedSpan` får sist `std::optional<SpanInfo> info;`. `planSpans` fyller den när spannet har indata.

### 9.4 `libs/clashSceneView/clash_scene.h` (paket 3, ren)

```cpp
namespace kalkyl::clashsceneview {

using ScenePoint = std::array<double, 3>;   // x öster, y norr, z upp

enum class SceneView { AllCases, PhaseTop, PhasePhase, LoadCase };
struct SceneChoice {
    SceneView view = SceneView::AllCases;
    std::optional<clashcalc::Stage> stage;   // tomt = Ei och Ep
    std::optional<clashcalc::Wind> wind;     // tomt = båda vindarna
    int caseNo = 7;                          // bara LoadCase
    bool otherWires = true;                  // viloläget dämpat, inte AllCases
    int samples = 64;
};

enum class SceneRole { Wire, Chain, Pole, Ground, Minimum, Wind };
enum class SceneTone { Strong, Normal, All, Dim };

// En linje. info är texten när man pekar på den; tom för stolpar, mark och pil.
struct SceneLine {
    std::vector<ScenePoint> points;
    SceneRole role = SceneRole::Wire;
    SceneTone tone = SceneTone::Normal;
    std::optional<clashcalc::Wire> wire;
    int sub = 0;
    int caseNo = 0;
    std::optional<clashcalc::Stage> stage;
    std::optional<clashcalc::Wind> wind;     // tomt = utan vind
    std::string info;
};
struct SceneMarker { ScenePoint at{}; std::optional<clashcalc::Wire> wire; };
struct SceneLabel { ScenePoint at{}; std::string text; };
struct SceneMinimum {
    bool phaseTop = false;
    std::array<ScenePoint, 2> ends{};
    double distanceM = 0;
    std::string text;                        // "Fas–topp 5,234 m"
    std::string info;                        // linor, delledare, lastfall, stadier, vind och Case
};
struct Scene {
    std::vector<SceneLine> lines;
    std::vector<SceneMarker> markers;
    std::vector<SceneLabel> labels;
    std::vector<ScenePoint> ground;          // markremsan, tom utan mark
    std::vector<SceneMinimum> minimums;
    std::string caption;                     // raden under vyn
    int wireCount = 0;                       // antalet linbågar utan viloläget
    ScenePoint boundsMin{};
    ScenePoint boundsMax{};
    ScenePoint spanMid{};
    double spanLengthM = 0;
    double spanBearingDeg = 0;               // 0 = norr, medurs
};
Scene buildScene(const clashcalc::SpanInput& in, const clashcalc::SpanResult& result,
                 const clashcalc::SpanInfo* info, const SceneChoice& choice);

// Valet för Ett lastfall: minsta avståndet med minst marginal (avstånd / krav), linan a.
SceneChoice loadCaseChoice(const clashcalc::SpanResult& result);

enum class ScenePreset { Overview, AlongSpan, Side, Top, PhaseTop, PhasePhase };
struct SceneCamera { ScenePoint target{}; double distance = 0; float azimuthDeg = 0; float elevationDeg = 0; };
// Tomt för PhaseTop och PhasePhase när spannet saknar det minsta avståndet.
std::optional<SceneCamera> sceneCamera(const Scene& scene, const clashcalc::SpanResult& result,
                                       const clashcalc::SpanInput& in, ScenePreset preset);

// Färgen (r, g, b, a) enligt avsnitt 3.
std::array<std::uint8_t, 4> sceneColor(SceneRole role, SceneTone tone, std::optional<clashcalc::Wire> wire);
}
```

### 9.5 `libs/clashSceneView/clash_scene_view.h` (paket 3)

```cpp
class ClashSceneView : public glaze::Canvas {
public:
    ClashSceneView();                              // bakgrund, lager, gester, kamerans gränser, axlar
    void setScene(Scene scene, bool keepCamera);   // false: hela spannet i bild
    const Scene& scene() const;
    void showCamera(const SceneCamera& camera, int ms = 250);
    void showAll();                                // zoomToBox
    void setOrthographic(bool on);
    std::string infoAt(glaze::Point local) const;  // texten för det som ligger under punkten
    void highlightAt(glaze::Point local);          // gör linan under punkten vit
    glaze::TrText toolTipAt(const glaze::Ctx& c, float x, float y) const override;
};
```

Lagren i ordning: Mark, Stolpar, Alla linbågar (skriver inte djup), Linor, Minsta avstånd, Pekad, Etiketter (överst) och Axlar (bara i del-vyn). Biblioteket är ett OBJECT-bibliotek som registreras med `GLAZE_REGISTER_WIDGET` och länkas in i `glaze-render` och `GlazeBuilder`.

### 9.6 `ClashGeometryView`, tillägg (paket 2)

```cpp
enum class Palette { Theme, Sheet };   // Sheet: yta FCD5B4, FAS 0000FF, TOPP FF0000, svart text
void setPalette(Palette palette);
void setTitle(std::string title);      // vit ruta uppe till vänster; tom = som förut
```

`buildDrawing` och utseendet i fliken Sammanslagning ändras inte.

### 9.7 `libs/clashReportSheet` (paket 2)

**`clash_report.h`, ren:**

```cpp
namespace kalkyl::clashreportsheet {

struct FallHeader { clashcalc::Stage topStage; double topShare; clashcalc::Stage phaseStage; double phaseShare; };
FallHeader fallHeader(int fall);                         // FALL 1-8

std::string excelNumber(double value, int decimals);     // avrundat som Excel, decimalkomma
std::string poleTag(const std::string& label, const char* prefix);   // "STP 379" eller "ST0379"

// Case 1 och Case 2 med en decimal, och vilken del som är grå.
struct CellText { std::string case1, case2; bool case1Dim = false, case2Dim = false; };
CellText cellText(const clashcalc::TableCell& cell);
bool isMinimumCell(const clashcalc::TableCell& cell, double minimumM);

enum class ReportStyle {
    Title, TitleRight, Subtitle, Band, BlockHeader, Label, SubLabel, Value, ValueBold, Note, Legend,
    ResultTitle, ResultRef, LeftWind, RightWind, FallHeader, StageLabel, StageValue,
    PairLabel, CellPeach, CellWhite, CellGrey, CellMinimum, Spacer,
    SummaryLabel, SummaryValue, SummaryText, SummaryCase, SpanLine, Ok, NotOk, Empty
};
struct Rgb { std::uint8_t r = 0, g = 0, b = 0; };
enum class Align { Left, Center, Right };
enum class Frame { None, Thin, Thick };
struct ReportLook { bool filled = false; Rgb fill; Rgb text; bool bold = false, italic = false;
                    float size = 1.0f; Align align = Align::Left; Frame frame = Frame::Thin; };
ReportLook reportLook(ReportStyle style);

enum class ReportKind { Text, SpanLine, Bundle };
struct ReportRun { std::string text; bool dim = false; };
struct ReportCell {
    int row = 0, column = 0, rows = 1, columns = 1;
    ReportStyle style = ReportStyle::Value;
    ReportKind kind = ReportKind::Text;
    std::vector<ReportRun> runs;
    std::string toolTip;
    double fraction = 0;                        // SpanLine
    std::string leftLabel, rightLabel;          // SpanLine
    std::vector<std::array<double, 2>> dots;    // Bundle, meter
};
struct Report { std::vector<float> columnChars; std::vector<float> rowPoints; std::vector<ReportCell> cells; };

Report buildInputReport(const clashcalc::PlannedSpan& span, const clashcalc::SpanResult& result,
                        const std::string& projectName);                       // R1-R8
Report buildResultReport(const clashcalc::PlannedSpan& span, const clashcalc::SpanResult& result);   // R9-R12
int cellAt(const Report& report, int row, int column);
}
```

**`clash_report_sheet.h`:** `ClashReportSheet : glaze::Panel` med `setReport`, `report`, `toolTipAt`, `draw` och `contentSize`. Placeras den utan bredd och höjd i `.glazeui` får den sin naturliga storlek. Målet är omkring 1350 px bredd. OBJECT-bibliotek, registrerat som i 9.5.

### 9.8 `ClashSpanDialog` (paket 4)

- **Regionen:** `closeBtn`, `flikar` (`TabControl`), `redovisningSida` och `scenSida` (`TabPage`), `indataBlad` och `resultatBlad` (`ClashReportSheet`), `geo1View` och `geo2View` (560 × 320), `omLbl`, `scenVerktyg` (`Panel`), `visaDrop`, `stadiumDrop`, `vindDrop`, `lastfallDrop`, `ovrigaChk`, `ortoChk`, `helaBtn`, `langsBtn`, `sidanBtn`, `uppifranBtn`, `fasToppBtn`, `fasFasBtn`, färgetiketterna `fas1Lbl`, `fas2Lbl`, `fas3Lbl`, `top1Lbl`, `top2Lbl` och `minLbl`, `scen` (`ClashSceneView`) och `scenInfo`.
- **`setSpan(const PlannedSpan&, const SpanCalculation&, const std::string& projectName)`** bygger bladen, ritningarna och den första scenen.
- **Övriga funktioner:** `onLoad`, `sceneChoiceChanged` (alla rutor), `ortoChkChanged`, `presetClicked`, `scenMouseMove`, `rebuildScene(bool keepCamera)` och `updateSceneControls`.
- Geometrin till `ClashGeometryView` byggs ur `PoleInput` och `Settings` i dialogens `.cpp`.

### 9.9 `MainWindow`, Visa spannet… (paket 4)

`smslVisaBtnClicked` skickar Projektnamn ur `byggPmValues_`. Tooltipen på `smslVisaBtn` blir "Visar redovisningen som Excel-utskriften och spannet i 3D för det valda spannet."

### 9.10 Dokumentation: gruppen Projekt (paket 1 och 4)

**Ingen schemaändring behövs.** `doc_value(key, value, reference)` tar vilken nyckel som helst. `setDocValue` kontrollerar bara linnycklarna. Ett äldre Kalkyl hoppar över nycklar det inte känner till och lämnar dem kvar. Steg 12 är committat (5f3408b) och rörs inte.

- **Paket 1**, `project_data.h`: `kProjectNameKey = "project_name"` och `kProjectNumberKey = "project_number"` bredvid de andra nycklarna.
- **Paket 4**, `main_window.*`:
  - Två rader först i `kByggPmRows`: "Projektnamn" och "Projektnummer". Gruppfärgen är turkos, `kTeal` {30, 175, 165, 56}. Värde och Referens fungerar som på övriga rader. Förvalet är tomt, också i ett nytt projekt.
  - `Unit` får `Text`: en vanlig textcell (`Editor::Text`), låst när projektet är skrivskyddat. Projektnummer är text, så inledande nollor står kvar.
  - **De fasta radnumren tas bort.** Linraderna, Konfiguration och Topplina höger hittas med `defIndexForKey` på nyckeln. De ställen som berörs är rad 40, 147, 1391–1392, 1434, 1468, 1501–1502 och 1812–1813, och kommentarerna "Raderna 0-3".
  - Rubrikraden blir "Projekt ■   Enligt ByggPM ■■■   Före ■   Efter ■". Nya etiketter: `projektRubrik` (x 16, y 12, Heading) och `projektRuta` (■, {30, 175, 165, 255}, tooltip "Projektets namn och nummer"). `byggPmRubrik` får `anchorLeft = {"projektRuta", 24}` i stället för x 16.
  - Högerklick på raderna gör ingenting, som på de andra vanliga raderna.

---

## 10. Tester

Testerna använder bara syntetiska data, eller provet i `tests/clashcalc_test.cpp` (ur `ref/`, med flyttade koordinater och stolparna ST9001 och ST9002).

**`tests/clashcalc_sample.h` (paket 1, steg 0):** `dotterelLoads`, `curlewLoads` och `sampleInput` flyttas hit, och `samplePlanned(mode)` ger en `PlannedSpan` med `info` (linornas namn, σ₀ 90 och 50, linhöjd 25, stolptyperna SV2J och B1, ingen Z mark).

**`clashcalc` (paket 1):**

1. `caseName(loadCaseA) == caseA`, likadant för b. Lastfallen är ett ur 7–12 och ett ur 18–23, eller ett ur 1–7 och ett ur 13–18. Delledarna är mindre än `subCount`.
2. `pointA` ligger på linan a:s `wireCurve` i sitt lastfall: exakt på en punkt i läget Excel, inom 1 mm med 4001 punkter i läget Ny. Likadant för `pointB`.
3. `chainPoints`: kedjans längd stämmer, vinkeln är `chainSwing` inom 0,01 gon, Spänn har änden i infästningen, och delledarnas fästen är `wireCurve`s ändpunkter.
4. `wireCurve` är `wirePoints` i läget Excel och bågen i läget Ny.
5. `spanFraction`: spann 300 m norrut med `pointA` 120 m bort ger 0,4. Provet ger 0,46–0,56 för fas–topp och 0,95–1,05 för fas–fas, som strecken i PDF:en.
6. `caseHasWind` är falskt för 101-G, 102-E och 201-F och sant annars. Utan vind ger båda vindarna samma linbågar för en fas. I läget Excel kan triplexens delledare 2 och 3 byta plats, så där jämförs fasens linbågar som mängd.
7. Alla gamla tester går igenom oförändrade.

**`clash_input` (paket 1):** `info` fylls rätt och saknas utan indata. Signaturen ändras inte av stolptyp eller Z mark.

**`projectdb` (paket 1):** Projektnamn och Projektnummer med referens skrivs, publiceras och läses tillbaka. "007" förblir "007". Tomt värde och tom referens tar bort raden. `kSchemaVersion` är 12 och antalet tabeller 22.

**`clash_report` (paket 2):**

1. `fallHeader` för FALL 1–8. `excelNumber`: 4,195 → "4,20", 4,085 → "4,09", 6,0147 → "6,0". `poleTag`: "379" → "STP 379", "ST0379" → "ST0379".
2. `cellText`: 6,8 och 5,8 gör Case 1 grått, 6,5 och 7,0 gör Case 2 grått. `isMinimumCell`: 15,2 är inte minimum när minimum är 5,2.
3. Provet i läget Excel har PDF:ens celler, och mörkorange finns exakt här: vänster vind FAS1 ↔ FAS2 och FAS2 ↔ FAS3 i FALL 2 och 8; höger vind samma par i FALL 1 och 7 och FAS3 ↔ TOPP2 i FALL 5.
4. Sammanfattningen: "5,2 m", "Lastfall topp: 104-E6B4", "Lastfall fas: 206-C", "(Case 2)", "5,2 m > 2,52 m", "OK"; "6,0 m", "Lastfall fas: 107-B", "Lastfall fas: 208-C6D4", "(Case 1)", "6,0 m > 2,94 m", "OK".
5. Utan topplina står "–". För litet avstånd ger "<" och "EJ OK" i rött.
6. Rubrikraden med och utan Projektnamn. Rubrikraderna Lindata, Faskonfiguration, Övrigt, Geometri (m), Kombinationer och Stolpgeometri finns. Olika topplinor ger tre grupper. Förval ger "(förval)".
7. Ingen ruta täcks av två celler.

**`clashreportsheet` och `clashgeometryview` (paket 2):** bilderna `redovisning_indata.png`, `redovisning_resultat.png` och `geometri_blad.png` i ett dolt fönster. Agenten jämför dem med PDF:en.

**`clash_scene` (paket 3):**

1. Spann norrut ger stolpe 2 på x = 0 och y > 0, riktning 0°. Spann österut ger 90°.
2. **Alla lastfall** för triplex med två topplinor har 946 linbågar, var och en med olika kombination av lina, delledare, lastfall, stadium och vind. Med bara Ep och höger vind: 11 × 23 = 253.
3. Alla lastfall har båda minsta avstånden, och deras ändar är `Closest`s punkter minus origo.
4. Varje linbåges punkter är `wireCurve` för samma lina, delledare, lastfall, stadium och vind.
5. Minsta avstånd: parets linor är Strong i rätt lastfall. Övriga linor är Dim i 201-F Ep, och borta när rutan är av.
6. Ett lastfall: alla linor i rätt lastfall. `loadCaseChoice` väljer avståndet med minst marginal.
7. Texten: "FAS3 · delledare 2 · 206-C · Ep · höger vind", och "utan vind" för 201-F. Simplex skriver ingen delledare.
8. Kedjorna slutar i `chainPoints`. Spänn har inga.
9. Mark med och utan Z mark. Vindpilens riktning. Läget Excel har 20 punkter.
10. Lådan innehåller alla punkter. Kamerorna i 6.6 har rätt riktning och mål.

**`clashsceneview` (paket 3):** färgerna, antalet former per lager, bilderna `scen_alla.png` och `scen_langs.png` i ett dolt fönster, och att `infoAt` mitt på en linbåges projicerade punkt ger rätt text. Utan skärm hoppas bild och träff över.

**Fönstret (paket 4):** glaze-render på `main_window.h` och på `clash_span_dialog.h`, också med fliken 3D vald i en kopia. Röktestet `KALKYL_DATA_DIR=build-smsl-fonster/smoke timeout -k 2 3 ./build-smsl-fonster/src/kalkyl.exe` ger 124 eller 137.

---

## 11. Arbetspaket

Fyra Sonnet-agenter (high). Varje fil har en ägare.

| Paket | Byggkatalog | Äger |
|---|---|---|
| 1 Grunden | `build-smsl-grund` | `libs/clashCalc/clash_calc.h`, `clash_calc.cpp`, `clash_parts.h`, `clash_input.h`, `clash_input.cpp` och `CLAUDE.md`; `libs/projectdb/project_data.h` och `CLAUDE.md`; `libs/CMakeLists.txt` och `libs/CLAUDE.md`; `tests/CMakeLists.txt`, `tests/clashcalc_sample.h` (ny), `tests/clashcalc_test.cpp`, `tests/clash_input_test.cpp` och `tests/projectdb_test.cpp` |
| 2 Redovisningen | `build-smsl-redov` | `libs/clashReportSheet/` (ny); `libs/clashGeometryView/`; `res/sammanslagning_excel.md`; `tests/clash_report_test.cpp` och `tests/clashreportsheet_test.cpp` (nya) och `tests/clashgeometryview_test.cpp` |
| 3 3D | `build-smsl-3d` | `libs/clashSceneView/` (ny); `tests/clash_scene_test.cpp` och `tests/clashsceneview_test.cpp` (nya) |
| 4 Fönstren | `build-smsl-fonster` | `src/windows/clash_span_dialog.h`, `.glazeui` och `.cpp`; `src/windows/main_window.h`, `.glazeui` och `.cpp`; `src/CMakeLists.txt`; `src/windows/CLAUDE.md` |

Ingen rör `libs/clashCalc/clash_sheet.*`, `svk_geometry.*`, `clash_distance.cpp`, `libs/projectdb/dev_migration.h` eller `project_db.*`.

**Ordning:**

1. **Steg 0, kontraktsfilerna** (några minuter):
   1. Paket 2 och 3 skapar sina mappar med `CMakeLists.txt`, headrar, stubbar och stubbtester.
   2. Paket 1 skriver headrarna i 9.1–9.3 och nycklarna i 9.10, `clashcalc_sample.h`, `add_subdirectory` för de två nya biblioteken och testmålen.
   3. Paket 4 skriver regionerna, tomma funktioner och länkningen.
2. **Samtidigt:** alla fyra fyller i sina delar. Paket 2 och 3 behöver paket 1:s funktioner för att testerna ska gå igenom. Paket 4 kan göra gruppen Projekt direkt, men dialogen fungerar först när 1–3 är klara.

**Arbetet per paket:**

- **Paket 1:** 9.1–9.3, nycklarna i 9.10 och testerna. Det rättar också `libs/projectdb/CLAUDE.md`, som felaktigt säger att steg 12 inte är committat. `libs/CLAUDE.md` får de två nya biblioteken.
- **Paket 2:** 2, 5, 7, 9.6 och 9.7, och sina `CLAUDE.md`.
- **Paket 3:** 3, 6, 9.4 och 9.5, och sin `CLAUDE.md`.
- **Paket 4:** 5.1, 6.1, 6.3, 6.5 och 6.6 (fönstrets del) och 9.8–9.10.

**Gemensamt:**

- Konfigurera med MSYS2:s cmake:
  ```sh
  cmake -S . -B build-<paket> -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=C:/msys64/ucrt64/bin/gcc.exe -DCMAKE_CXX_COMPILER=C:/msys64/ucrt64/bin/g++.exe -DKALKYL_TESTS=ON -DFETCHCONTENT_SOURCE_DIR_GLAZEUI=C:/Users/sehoer/Source/Kalkyl/build/_deps/glazeui-src -DFETCHCONTENT_SOURCE_DIR_MINIZ=C:/Users/sehoer/Source/Kalkyl/build/_deps/miniz-src
  ```
  Paket 2–4 lägger till `-DGLAZE_TOOLS=ON`.
- Byggkatalogen tas bort när paketet är klart. `build/` rörs aldrig.
- Ett fel i ett annat pakets fil: vänta och försök igen. Ändra aldrig filen.
- **Användarens data:** projektfiler, `system.db`, inställningar och filer på skrivbordet eller i Dokument öppnas, läses, kopieras eller körs aldrig, inte heller kopior eller listor över senaste projekt. Bara `ref/` och egna syntetiska data.
- Varje funktion och klass har en kommentar på 2–5 rader. Ingen historik i kommentarer. Inga varningar.
- Fönster görs med tre-filsmetoden. Layout bara i `.glazeui`. Designraden står kvar.
- Filer ändras bara med Edit och Write. **Hooken** stoppar två bakvända snedstreck i rad, ett bakvänt snedstreck och en bokstav före citattecken eller slut, och andra enhetsbokstäver än C följda av kolon. Använd `char{10}` för radbrytning. Rader med `setColumns` i `.glazeui` tas aldrig med i en Edit.
- Ingen commit, ingen push, ingen ny version.

---

## 12. Integration (samordnaren)

1. Bygg i `build/` utan varningar.
2. Kör alla tester i en tillfällig `build-verify`.
3. Granska bilderna från testerna mot PDF:en, och glaze-render för båda fönstren.
4. Kontrollera: versionen oförändrad, `kSchemaVersion` 12, `dev_migration.h` oförändrad.
5. Röktest med ett syntetiskt provprojekt: båda flikarna och gruppen Projekt.
6. Ta bort alla `build-*` utom `build/`.
7. Uppdatera `CLAUDE.md` och `TODO.md` (avsnitt 14) och ge användaren handtestet.

---

## 13. Handtest (användaren)

**Provdata:** de tolv stolparna i [2026-11-30_Sammanslagning.md](2026-11-30_Sammanslagning.md), avsnitt 15. De har Koordinat Z mark 140.

**Dokumentation**

1. Gruppen Projekt står överst i turkos, och "Projekt ■" står först i rubrikraden.
2. Skriv Projektnamn och Projektnummer, till exempel "007", och referenser. Spara, stäng och öppna igen. Allt står kvar.
3. Faslina, Konfiguration och topplinorna fungerar som förut: rullistorna, "Samma", varningsbilden och högerklicket Uppdatera från linregistret.
4. Byt Topplina höger till en egen lina och tillbaka. Raderna byts som förut.
5. Ett projekt från 0.8.0 öppnas med tomma projektrader och allt annat kvar. Skrivskyddat går raderna inte att ändra.

**Redovisning**

6. Öppna ett beräknat spann med Visa spannet…. Jämför med PDF:en uppifrån och ner.
7. Rubrikraden visar Projektnamn och stolparna. Töm Projektnamn: den visar "Spann …".
8. Rubrikraderna som ersätter sidolisterna ser bra ut.
9. Resultattabellerna: rosa och ljusgrön rubrik, ljusorange och vita rader, grått i FALL 3–6, orange minimum och grått större tal.
10. Gör ett avstånd för litet: "<" och EJ OK i rött. Ta bort topplinan: "–".
11. Läget Excel och Ny, ljust och mörkt läge, och ett mindre fönster som rullar.

**3D**

12. Fliken öppnar med alla lastfall och alla linor, hela spannet i bild och båda minsta avstånden i gult.
13. Peka på linbågar och kedjor: den blir vit, och texten säger lina, delledare, lastfall, stadium och vind.
14. Välj bara Ep, sedan bara höger vind. Bara de linbågarna syns, och pilen visar vinden.
15. **Kontroll:** i höger vind svänger linorna åt vänster sett från stolpe 1. Is ger större nedhäng än vila. De gula linjerna slutar på linbågar.
16. Visa fas–topp och fas–fas: paret syns kraftigt och övriga linor dämpat. Stäng av Övriga linor.
17. Ett lastfall: välj 107-B, Ep, höger vind. Byt till 201-F: texten säger "utan vind".
18. Vrid, flytta och zooma. Prova de sex kameraknapparna och Ortografisk.
19. Läget Excel: bildtexten säger att linorna är arkets 20 punkter.
20. Töm Koordinat Z mark på en stolpe: marken försvinner, och bildtexten säger det.
21. Säg till om färgerna eller rubrikraderna ska ändras.

---

## 14. CLAUDE.md och TODO.md

- **Paketen** uppdaterar sina egna `CLAUDE.md` (avsnitt 11) och ger samordnaren texten till `tests/CLAUDE.md`.
- **Samordnaren**, rotens `CLAUDE.md`: raden Spannet i Sammanslagning (flikarna Redovisning och 3D), nya rader för `libs/clashReportSheet` och `libs/clashSceneView`, tillägg för `clashCalc` och `clashGeometryView`, och gruppen Projekt i huvudfönstrets rad.
- **Samordnaren**, `doc/plans/CLAUDE.md`: raden för planen nämner "tolv öppna frågor". Det stämmer inte längre.
- **Samordnaren**, `TODO.md`: en punkt ⬜ med länk hit. Raden med Microstation-filen och utskrifterna står kvar som 💡.

---

## 15. Risker

1. **En Canvas-subklass är inte prövad i GlazeBuilder.** Reserv: en vanlig `glaze::Canvas` i `.glazeui` och en hjälpklass som fyller den.
2. **946 linbågar och lika många kedjor kan bli svåra att läsa.** Rutorna Stadium och Vind, egna färger och texten vid pekaren är till för det. Testet skriver ut hur lång tid scenen tar att bygga.
3. **Bladet är omkring 1350 px brett.** Det rullar på små skärmar.
4. **De fasta radnumren i Dokumentation.** Missas ett hamnar rullistorna på fel rad. Handtestet, punkt 3 och 4, prövar det.
5. **Minimumet ligger på den exakta bågen,** men den ritade linan har 64 punkter. Skillnaden är några millimeter.
6. **Paket 4 är störst,** eftersom bara det får röra `src/windows/`.

---

## 16. Beslut 2026-12-02

| Fråga | Användarens svar, ordagrant | Så blir det |
|---|---|---|
| 1 Rubrikraden | "Dokumentationsfliken, ny kategori, (ex. Projekt, före ByggPM, passande färg), Projekt, och två rader Projektnamn, och Projektnummer. Sen nyttjar vi projektnamn" | 9.10. Redovisningen använder Projektnamn |
| 2 Färger från Microstation | "Kör egna färger" | Avsnitt 3 |
| 3 Bakgrund i 3D | "mörk" | 28, 30, 34 i båda lägena |
| 4 Övriga linor vid minsta avstånd | "ok" | Dämpade i vila, med kryssruta (6.3) |
| 5 Förvald vy i 3D | "alla, så man ser dem. (kontroll att vi gör rätt också." | Alla lastfall och linor vid start (6.3), och text vid pekaren (6.5) |
| 6 Sidolisterna | "Hitta på något" | Vågräta mörkgrå rubrikrader (5.1). Ingen ny GlazeUI-tagg |
| 7 Avvikelserna V1–V3 | "ok" | Avsnitt 7 |
| 8 Bladets storlek | "ok" | Naturlig storlek, rullar |
| 9 Sidfot och logga | "ok" | Utelämnas |
| 10 Parens namn | "ok" | "FAS1 ↔ TOPP1" |
| 11 Spannlängden | "ok" | Räknad, två decimaler, och höjdskillnaden |
| 12 Notisen i Lindata | "ok" | Ersätts av anmärkningarna |

**Samordnarens tolkningar, inte användarens ord:**

- Fråga 1: gruppen Projekt får en färgruta i rubrikraden, och raderna har Värde och Referens som övriga.
- Fråga 5: "alla" betyder alla lastfall och alla linor, med båda minsta avstånden markerade och hela spannet i bild. Texten vid pekaren hör till kontrollen.
- Fråga 4: de dämpade linorna gäller när ett enskilt lastfall är valt.

**Planens egna val:**

- Turkos gruppfärg, och rubrikraden "Spann …" när Projektnamn är tomt.
- En egen färg per lina i 3D.
- "Ett enskilt lastfall" omfattar vyerna för minsta avstånd och Ett lastfall. I Ett lastfall är de dämpade linorna alla linors viloläge.
- Lastfall utan vind ritas en gång.
