# libs/clashReportSheet

Redovisningen i detaljfönstret bakom Visa spannet… i fliken Sammanslagning, ritad som Excel-utskriften (`ref/Sammanslagning Topp Opto 379-380.pdf`).
Biblioteket (`kalkyl_clashreportsheet`, namnrymden `kalkyl::clashreportsheet`) har två delar: de rena funktionerna som bygger bladets celler (`clash_report`) och widgeten som ritar dem (`ClashReportSheet`).
Det beror på `glaze`, `clashCalc` och `tableText`. Planen är `doc/plans/archive/2026-12-01_Sammanslagning_visa_spann.md` (avsnitt 2, 5, 7 och 9.7).

| Fil | Innehåll |
|---|---|
| `CMakeLists.txt` | OBJECT-biblioteket `kalkyl_clashreportsheet` och länkningen in i `glaze-render` och `GlazeBuilder` |
| `clash_report.h`, `clash_report.cpp` | Den rena modellen: `fallHeader`, `excelNumber`, `poleTag`, `cellText`, `isMinimumCell`, stilarna (`ReportStyle`, `reportLook`), cellerna (`ReportCell`, `Report`), `buildInputReport` (R1–R8), `buildResultReport` (R9–R12) och `cellAt` |
| `clash_report_sheet.h`, `clash_report_sheet.cpp` | `ClashReportSheet : glaze::Panel`: `setReport`, `report`, `toolTipAt`, ritningen och bladets storlek (`contentSize`, `contentExtent`) |

## Modellen

- **Ett blad är en `Report`:** kolumnbredder i tecken (siffran "0" som enhet), radhöjder i punkter (15 är en gridrad) och celler med rad, kolumn och hur många de täcker. Ingen ruta täcks av två celler.
- **Två blad per spann:** `buildInputReport` (titel, rubrikrad, Lindata, Faskonfiguration, Övrigt, Koordinater, två stolpblock med Geometri) och `buildResultReport` (de två resultattabellerna, sammanfattningsraderna fas–topp och fas–fas och rubrikraden Stolpgeometri). Stolpgeometrin ritar fönstret själv med `ClashGeometryView` i paletten Sheet.
- **Resultattabellen:** tio par i utskriftens ordning med två tomma rader, raderna växlar ljusorange och vitt (början på FAS1 ↔ TOPP1), FALL 3–6 är ljusgrå för fas–fas och topp–topp, minimum är mörkorange och en cell med både Case 1 och Case 2 har det större talet grått (`cellText`, `isMinimumCell`). Parets rad som saknas (topplinan saknas) visas med "–".
- **Minimum:** en cell är mörkorange när något av dess tal med en decimal är lika med minimum med en decimal. Fas–topp-raderna jämförs med fas–topp-minimum, fas–fas-raderna med fas–fas-minimum, topp–topp aldrig.
- **Sammanfattningen:** "x m > krav m" med en decimal på avståndet och två på kravet, "<" och EJ OK i rött när avståndet är för litet. Spannlinjen (`ReportKind::SpanLine`) har strecket på `spanFraction` (clashCalc). Utan topplina står "–" och ingen dom.
- **Avrundning:** `excelNumber` avrundar halvt bort från noll på decimaltexten (kortaste text som läses tillbaka), så 4,195 blir "4,20". Saknade värden är "–". Stolpnamnet i spannlinjen är `poleTag` ("STP 379" för en etikett som börjar med en siffra, annars etiketten).
- **Avsteg från Excel:** V1–V7 i `res/sammanslagning_excel.md`. Ett nytt avsteg uppdaterar PM:et i samma ändring.

## Widgeten

- **OBJECT-bibliotek och registrering** som `lineHeightSheet`: `GLAZE_REGISTER_WIDGET("clashreportsheet", ClashReportSheet)` inne i namnrymden, och medlemsraden i `.glazeui` skriver hela namnrymden (`kalkyl::clashreportsheet::ClashReportSheet indataBlad;`).
- **Ritningen:** pappret är vitt också i mörkt läge. Cellerna ritas med stilens fyllning, text (fet, kursiv, storlek som andel av UI-textens), ram och, för grå delar, textfärgen 808080. Måtten räknas ur Ctx:t i logiska px (kolumn = tecken × siffrans bredd + luft, 15 punkter = `gridRowH`).
- **Storlek:** bladet har sin naturliga storlek (`contentSize`, omkring 1350 px brett) utan satt bredd och höjd, och rullar i båda led när det inte ryms. Luften runt bladet är 8 px.
- **Tooltip:** `toolTipAt` ger cellens `toolTip` (kombinationernas tre decimaler, minimumets linor, lastfall, stadier, vind och avstånd från stolpe 1, linhöjdens ursprung, stakningslinjen och Projektnamn).
- Bladet tar inga inmatningar och sparar inget.

## Tester

`tests/clash_report_test.cpp` (ctest `clash_report`) provar modellen utan fönster mot provet i läget Excel (PDF:ens celler, mörkorange exakt på rätt celler, sammanfattningarna, för litet avstånd, utan topplina, rubrikraden, topplinornas grupper och att ingen ruta täcks två gånger).
`tests/clashreportsheet_test.cpp` (ctest `clashreportsheet`) ritar `redovisning_indata.png`, `redovisning_resultat.png` och `redovisning_ejok.png` i ett dolt fönster i `KALKYL_PROV_DIR` och räknar färgerna. Utan skärm svarar testet 77.
