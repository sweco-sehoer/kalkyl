# libs

Stödbibliotek. En katalog per bibliotek, som heter `kalkyl_<namn>`.
Fönster hör inte hit utan till `src/windows/`.

Varje bibliotek har en enda uppgift. En ny beräkning eller ett nytt hjälpmedel får ett eget bibliotek,
och kod som flera bibliotek använder ligger i sitt eget bibliotek.

Beroendena går åt ett håll: `core` ← `platform` ← `db` ← `systemdb`/`projectdb` ← `appearance`.
`appLink` beror bara på `glaze_ipc` och nlohmann/json.
`poleMateSync` beror på `appLink`, `poleTable` (PUBLIC), `projectdb` (PUBLIC, typerna för kopplingen) och `poleView`, `autoMode`, `platform` och `tableText` (PRIVATE), aldrig på `glaze`.
`conductor` och `tableText` beror bara på standardbiblioteket, `anCalc` beror på `tableText`,
`lineCalc` beror på `conductor` och `tableText`, `poleTable` beror på `tableText`, `systemdb` beror på `db` och `conductor`, och `projectdb` beror på `db`, `anCalc`, `autoMode`, `conductor`, `lineCalc`, `tableText` och `poleTable`.
`autoMode` beror på `poleTable` och `anCalc`; `poleView` beror på `poleTable`, `autoMode` och `tableText`; `poleGrid` beror på `glaze`, `sheetGrid`, `poleTable`, `autoMode`, `tableText` och `poleView`.
`lineHeight` beror på `poleTable` (PUBLIC) och `poleView` och `tableText`; `lineHeightSheet` beror på `glaze` och `lineHeight`, och `projectdb` beror också på `lineHeight`. `clashGeometryView` beror bara på `glaze`.
`clashCalc` beror på `lineCalc`, `lineHeight` och `poleTable` (PUBLIC) och `poleView`, `autoMode` och `tableText` (PRIVATE), och `projectdb` beror också på `clashCalc`.
`localIceCalc` beror på `lineCalc` (PUBLIC) och `tableText` (PRIVATE), och `projectdb` beror också på `localIceCalc`.
`clashReportSheet` beror på `glaze`, `clashCalc` och `tableText`, och `clashSceneView` beror på `glaze` och `clashCalc`.
`sheetGrid` beror på `glaze` och `tableText`.
`xlsx` beror på `core`, `platform` och miniz (`kalkyl_miniz`); `poleImport` beror på `xlsx`, `poleTable`, `autoMode` och `tableText`.
Katalogen får gärna ha versal i mitten (`anCalc`), och målet och namnrymden skrivs med gemener (`kalkyl_ancalc`, `kalkyl::ancalc`).
Includes skrivs som `"core/result.h"`, `"platform/files.h"` och så vidare, och varje bibliotek
exporterar `libs/` som include-katalog. Namnrymderna heter `kalkyl::core`, `kalkyl::platform` osv.

| Fil/katalog | Innehåll |
|---|---|
| `CMakeLists.txt` | Tar in varje bibliotek med `add_subdirectory`, i beroendeordning |
| `version/` | Programmets version som header och versionsresurs för kalkyl.exe (`kalkyl_version`) |
| `core/` | Felmodellen `Result<T>` och `Error` (`kalkyl_core`, INTERFACE) |
| `appLink/` | AppLink-klienten mot PoleMate: JSON med nlohmann/json, kuvertet, hello, felkoderna, tabellen över frågor med busy och omsändning, lagersynken i delar och `Link` över `glaze_ipc`. Beror bara på `glaze_ipc` och nlohmann/json, aldrig på `glaze` (`kalkyl_applink`) |
| `conductor/` | Linan som typ (`Conductor`) och valideringen, gemensam för systemdatabasen och projektdatabasen (`kalkyl_conductor`) |
| `tableText/` | Tabelltext: tal med decimalkomma, exakt räkning i decimaltext (differens, decimalflytt, avrundning), tabbseparerat urklipp och inklistring som rena funktioner (`kalkyl_tabletext`) |
| `poleTable/` | Stolptabellens rader: kolumnerna (Koordinat Z FAS2 och den uträknade Brytvinkeln bara i efter), talen som kanonisk decimaltext, höjden över mark, ändringarna och radernas id i Stolptabell efter som rena funktioner (`kalkyl_poletable`) |
| `anCalc/` | Normalspannsberäkningen som rena funktioner (`kalkyl_ancalc`) |
| `autoMode/` | Automatiskt läge som rena funktioner: sträckorna i stolptabellen, normalspannets stolpar, brytvinklarna ur koordinaterna och jämförelsen mellan Stolptabell före och efter (`kalkyl_automode`) |
| `poleView/` | Vyn av Stolptabell efter som rena funktioner: filtret Förändrade ±2, det ändrade området, de grå raderna, rullningsmålet och infotexten (`kalkyl_poleview`) |
| `lineHeight/` | Fliken Linhöjder som rena funktioner: spannen på radernas id, blocken, medelvärdena (exakt i decimaltext), det som ska stå kvar när efter ändras, bladets celler, färger och texter (`kalkyl_lineheight`) |
| `lineCalc/` | Linberäkningen enligt arket Linberäkning och lastfallsmallarna som rena funktioner (`kalkyl_linecalc`) |
| `localIceCalc/` | Lokal islast som rena funktioner: skillnadskraften på hängkedjan intill ett isbelagt spann i lägena Excel och Ny, källorna (Sammanslagningen, spannet, normalspannet, ByggPM och förvalen), valideringen och texterna (`kalkyl_localicecalc`) |
| `clashCalc/` | Sammanslagningen som rena funktioner: avstånden fas–fas och fas–topp per spann i lägena Excel och Ny, listan med stolpar, stolparnas status, spannen, signaturen och SvK-geometrierna (`kalkyl_clashcalc`) |
| `platform/` | Win32-nära hjälpmedel: text, system, filer, låsfil och filassociation (`kalkyl_platform`) |
| `xlsx/` | Excelfiler: celler, delade strängar, talformat och sammanslagningar ur .xlsx och .xlsm med miniz, utan makron (`kalkyl_xlsx`, och `kalkyl_miniz` för zip-källorna) |
| `poleImport/` | Importen av en stolptabell: rubrikerna, valet av kolumner, utdraget och rådata som rena funktioner (`kalkyl_poleimport`) |
| `db/` | SQLite-lagret: `Database`, `Statement` och `migrate` (`kalkyl_db`) |
| `systemdb/` | Systemdatabasen med inställningar, senaste projekt och linregistret med startdata (`kalkyl_systemdb`) |
| `projectdb/` | Projektdatabasen med arbetskopia, lås och publicering (`kalkyl_projectdb`) |
| `poleMateSync/` | Synken mot PoleMate: urvalet (Förändrade ±2), kropparna (lager, stil, ledning, profil, skuggning, kamera), signaturerna, statusmodellen, planeraren och `Controller` över en `applink::Requester` med injicerad klocka. Ingen egen timer, aldrig `glaze` (`kalkyl_polematesync`) |
| `appearance/` | Utseende och lägesknapp för GlazeUI-fönstren (`kalkyl_appearance`) |
| `sheetGrid/` | Excel-beteendet i en DataGrid: markering, urklipp och inklistring (`kalkyl_sheetgrid`) |
| `poleGrid/` | Stolptabellen i en DataGrid: raderna, Excel-markeringen, papperskorgen, färgerna och snabbmenyn, delad av Stolptabell före och efter (`kalkyl_polegrid`) |
| `lineHeightSheet/` | `LineHeightSheet`: linhöjdsbladet som egen GlazeUI-widget, ett OBJECT-bibliotek som också länkas in i glaze-render och GlazeBuilder (`kalkyl_lineheightsheet`) |
| `clashGeometryView/` | `ClashGeometryView`: stolpens geometri i fliken Sammanslagning ritad i skala som egen GlazeUI-widget, med den rena `buildDrawing`, ett OBJECT-bibliotek som också länkas in i glaze-render och GlazeBuilder (`kalkyl_clashgeometryview`) |
| `clashReportSheet/` | Redovisningen i detaljfönstret för Sammanslagning: cellerna, färgerna och texterna som rena funktioner (`clash_report`) och `ClashReportSheet`, bladet som egen GlazeUI-widget, ett OBJECT-bibliotek som också länkas in i glaze-render och GlazeBuilder (`kalkyl_clashreportsheet`) |
| `clashSceneView/` | Spannet i 3D i detaljfönstret: scenen som rena funktioner (`clash_scene`) och `ClashSceneView`, en `glaze::Canvas`, ett OBJECT-bibliotek som också länkas in i glaze-render och GlazeBuilder (`kalkyl_clashsceneview`) |

Inga tester ligger här. Alla tester ligger i `tests/` i roten, byggs med `-DKALKYL_TESTS=ON` och körs med `ctest`.
