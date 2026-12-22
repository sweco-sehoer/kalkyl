# libs

Stödbibliotek, en katalog per bibliotek. Fönster hör inte hit utan till `src/windows/`, och tester till `tests/`.

- **En uppgift per bibliotek.** En ny beräkning eller ett nytt hjälpmedel får ett eget bibliotek, och kod som flera bibliotek använder ligger i ett eget.
- **Namn:** katalogen får ha versal i mitten (`anCalc`). Målet och namnrymden skrivs med gemener (`kalkyl_ancalc`, `kalkyl::ancalc`).
- **Includes** skrivs med katalogen: `"core/result.h"`, `"platform/files.h"`. Varje bibliotek exporterar `libs/` som include-katalog.
- **Ordningen i `CMakeLists.txt`** är beroendeordningen.

## Beroenden

- De går åt ett håll: `core` ← `platform` ← `db` ← `systemdb`/`projectdb` ← `appearance`.
- Beräkningarna och modellerna (`conductor`, `tableText`, `anCalc`, `lineCalc`, `clashCalc`, `localIceCalc`, `poleTable`, `autoMode`, `poleView`, `lineHeight`, `poleImport`) beror aldrig på `glaze` eller databaserna.
- `appLink` och `poleMateSync` beror aldrig på `glaze`. `appLink` känner inte till Kalkyls data.
- Bara `appearance`, `sheetGrid`, `poleGrid`, `lineHeightSheet`, `clashGeometryView`, `clashReportSheet` och `clashSceneView` länkar `glaze`.
- `systemdb` beror inte på `poleView`. Den har en egen `AfterFilter` som speglar `poleview::Filter`.
