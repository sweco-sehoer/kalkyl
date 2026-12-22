# libs/clashSceneView

Spannet i 3D, fliken 3D i detaljfönstret för ett spann i Sammanslagning. Scenen byggs av rena funktioner (`kalkyl::clashsceneview`) och visas av
`ClashSceneView`, en `glaze::Canvas` (`kalkyl_clashsceneview`). Planen är `doc/plans/archive/2026-12-01_Sammanslagning_visa_spann.md` (avsnitt 3, 6, 9.4 och 9.5).
Syftet är att användaren ska kunna kontrollera att beräkningen är rätt, så scenen räknar ingenting själv: linbågarna är `clashcalc::wireCurve`,
kedjorna `chainPoints` och de minsta avstånden `Closest::pointA` och `pointB`, alla minus stolpe 1:s FAS2.

## Scenen

- **Koordinater:** x är öster, y norr och z upp, i meter med stolpe 1:s FAS2 i origo. clashCalc räknar i N, E, Z, och `toScene` byter plats på de två första.
  Spannets riktning är 0 grader rakt norrut och ökar medurs, som kamerans azimut. Vänster vind blåser åt höger sett från stolpe 1 mot stolpe 2 (riktning + 90 grader).
- **Vyerna** (`SceneChoice::view`):
  - `AllCases`: alla linor, delledare, lastfall, stadier och vindar, styrka All. Triplex med två topplinor ger 11 delledare × 86 = 946 linbågar. Båda minsta avstånden i gult.
  - `PhaseTop` och `PhasePhase`: parets två linor med alla delledare i sina lastfall och stadier (Closest), Strong, och de andra linorna i viloläget (201-F, Ep, utan vind) som Dim när `otherWires` är på.
  - `LoadCase`: alla linor i `caseNo`, Normal, och viloläget som Dim (utom när det valda är vilan). `loadCaseChoice` ger lastfallet för linan a i minsta avståndet med minst marginal, med stadium och vind tomma.
  - Ett lastfall utan vind (`caseHasWind` falskt: 101-G, 102-E, 201-F) ritas en gång, med vinden tom och texten "utan vind", också när en vind är vald.
  - Ett minsta avstånd visas bara om stadierna och vinden är med i valet, och i `LoadCase` bara om båda linornas lastfall är det valda.
- **Linjer:** `SceneLine::role` och `tone` ger lager, färg och bredd. Linbågarna har `wire`, `sub`, `caseNo`, `stage` och `wind`. En kedja är en linje från infästningen till kedjans
  ände och ett ok per delledare från änden till fästet (roll Chain, `info` med "kedja vid {stolpe}"). Spänn har ingen kedja. Viloläget har dämpade kedjor.
- **Stolpar och mark:** en lodrät linje per stolpe från Koordinat Z mark (annars lägsta kedjeänden) till högsta infästningen, och infästningarna som markörer. Marken är en linje och en 40 m bred remsa
  och finns bara när båda stolparna har Koordinat Z mark. Annars säger bildtexten det.
- **Vindpil:** roll Wind, mitt över spannet, bara när en vind visas (vald vind, minsta avståndets vind eller lastfallets vind).
- **Texten vid pekaren** (`SceneLine::info`): "FAS3 · delledare 2 · 206-C · Ep · höger vind". Delledare skrivs bara när linan har flera. Ett minsta avstånd har linjerna, lastfall, stadier, vind, Case och avståndet från stolpe 1.
- **Läget:** `wireCurve` ger arkets 20 punkter i läget Excel och `SceneChoice::samples` (64) i läget Ny. Bildtexten säger vilket.
- **Kamerorna** (`sceneCamera`): Overview (riktning + 35, elevation 20), AlongSpan (riktning, 8, 0,75 × spannlängden), Side (riktning − 90, 5), Top (riktning, 89) och PhaseTop och PhasePhase (mot minsta avståndets mitt, 5, max(20 m, 6 × avståndet)).
  Målet är lådans mitt, och avståndet för Overview, Side och Top räknas ur lådans projektion för ett synfält på 45 grader och en vy 1,6 gånger så bred som hög.
- **Färgerna** (`sceneColor`) står i planens avsnitt 3. Marken har linjens färg, och ytans färg (alfa 110) fås med tonen Dim. Alfa är 130 för All och 90 för Dim (170 för dämpade kedjor).

## Widgeten

- **Lager** i ordning: Mark, Stolpar, Alla linbågar (linbågar och kedjor med All eller Dim), Linor (Strong och Normal), Minsta avstånd, Pekad, Etiketter (placering Ground, överst) och Axlar (bara i del-vyn uppe till höger).
  Mark, Alla linbågar och Pekad skriver inte djup.
- **Kameran:** orbit med vänsterdrag, mittendrag eller Shift+drag flyttar, hjulet zoomar. Elevationen är −30 till 89 grader och avståndet 1 till 5000 m, MSAA 4. `setScene(scene, false)` sätter riktningen
  till spannets + 35 och ramar in lådan med `zoomToBox` och 24 px luft. `showCamera` glider (`easeTo`) och behåller projektionen.
- **Pekning:** `hitTest(local, HitOptions)` med 4 px tolerans. Den närmaste linjen med en text längs strålen gäller. Stolpar, mark och pil har ingen text och träffas inte. `highlightAt` lägger linan vit (3 px) i lagret Pekad.
  Anroparen (dialogen) kopplar `onMouseMove` till `highlightAt` och skriver `infoAt` under vyn.
- En Canvas-subklass fungerar i glaze-render: vyn ritas med bakgrund och axlar, men utan scen.
