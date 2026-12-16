# libs/poleTable

Radmodellen för stolptabellerna i flikarna Stolptabell före och efter: kolumnerna, talen som kanonisk decimaltext och ändringarna med nya rader.
Biblioteket heter `kalkyl_poletable`, namnrymden `kalkyl::poletable` och includes skrivs `"poleTable/pole_table.h"`.
Det beror på `tableText` och delas av `projectdb` (lagringen och valideringen), `autoMode` (sträckorna och jämförelsen),
`poleGrid` (tabellen i fönstret), `poleImport` (importen från Excel, med typerna i `import_record.h`) och huvudfönstret.

| Fil | Innehåll |
|---|---|
| `CMakeLists.txt` | Biblioteket `kalkyl_poletable` (testet `poletable` ligger i `tests/`) |
| `pole_table.h` | Fältkonstanterna `kPole`…`kLkl`, `kAv2`, `kAv3`, `kZFas2`, `kColumnCount`, `kFieldCount` och `kBreakAngle` (uträknad kolumn utan fält), `PoleRow`, `zFas2AboveGroundMm`, `zFas2AboveGroundText`, `beforeField`, `beforeColumns`, `afterColumns`, `afterColumnName` (Av heter "Av Fas1" i efter), `isNumberColumn`, `isCoordinateColumn`, `columnName`, `field`, `isEmptyRow`, `normalizeLkl`, `acceptField`, `displayText`, `copyText`, `numberValue`, `firstInvalidColumn`, `Edit`, `applyEdits`, `trimTrailingEmptyRows`, `rowsToSave` och `assignRowIds` |
| `pole_table.cpp` | Implementationen, och konstanten `kGroupThousands` för tusentalsgrupperingen i visningen |
| `import_record.h` | Bara typer: rådata för en import av en stolptabell (`ImportCellKind`, `ImportCell`, `ImportRow`, `ImportColumn` och `ImportRecord`). `poleImport` bygger posten, `projectdb` sparar och läser den och fönstret skickar den vidare |

## Regler

- **Rena funktioner:** inget tillstånd, ingen I/O, inget fönster.
- **Fälten:** 0 Stolpnr (text), 1 Koordinat N, 2 E, 3 Koordinat Z mark (`kHeight`, `PoleRow::height`, `coord_h` i projektfilen), 4 Avstånd föregående, 5 Ah, 6 Av (tal) och 7 LKL (text), samma ordning som i stolptabellerna som klistras in och importeras (`kColumnCount` = 8).
  Stolptabell efter har dessutom Av per fas: `kAv` är Av Fas1, och `kAv2` (8) och `kAv3` (9) är Fas2 och Fas3 (`PoleRow::av2`, `av3`), och Koordinat Z FAS2 (`kZFas2` = 10, `PoleRow::zFas2`), `kFieldCount` = 11. I före är de alltid tomma.
  `beforeField` ger fältet i före som ett fält i efter jämförs med och återställs från (Fas2 och Fas3 mot Av, de andra mot sig själva). `kZFas2` jämförs alltså med den alltid tomma cellen i före, så ett ifyllt värde är en ändring.
  Tabellernas kolumnordning är `beforeColumns()` (de åtta fälten) och `afterColumns()` (Stolpnr, N, E, Koordinat Z mark, Koordinat Z FAS2, Avstånd föregående, Brytvinkel, Ah, Av Fas1, Fas2 och Fas3, LKL).
  Brytvinkeln (`kBreakAngle` = 11) är en uträknad kolumn och inget fält: den ligger utanför `kFieldCount` (`static_assert`), så `acceptField`, `applyEdits`, `isEmptyRow`, `field`, `columnName` och jämförelsen med före hoppar över den. `PoleRow` har inget fält för den och den sparas inte. Värdet räknas av `automode::breakAngles`.
  Radera-kolumnen hör till fönstret och räknas inte här. Kod som läser eller skriver fälten använder konstanterna eller fältnamnen, aldrig kolumnnummer.
- **Höjd över mark:** `zFas2AboveGroundMm` ger (Koordinat Z FAS2 − Koordinat Z mark) × 1000 i hela mm, exakt i decimaltext (`tabletext::subtractDecimalText`, `shiftDecimalText`, `roundDecimalText`), tomt när något fält saknas.
  `zFas2AboveGroundText` ger tooltipen "23 010 mm" (hårt mellanslag mellan tretalen).
- **LKL** (`normalizeLkl`, via `acceptField`): delarna mellan radbrytningar och snedstreck trimmas och skrivs med ett snedstreck, så "227", två rader eller "227/262" blir "227" respektive "227/262".
- **Talen är kanonisk decimaltext** (`tabletext::normalizeDecimal`): punkt, inga tusentalsavgränsare och exakt de decimaler användaren skrev.
  Visning och urklipp skrivs ur texten, aldrig via ett double. `numberValue` ger talet för beräkningar.
- **Visning och urklipp:** `displayText` har decimalkomma och grupperar heltalsdelen med hårt mellanslag när `kGroupThousands` är sant.
  `copyText` grupperar aldrig, så att Excel läser talet.
  Koordinaterna (`isCoordinateColumn`: N, E, Z mark och Z FAS2) visas och kopieras med minst tre decimaler: färre fylls ut med nollor, fler står kvar. Den lagrade texten ändras inte.
- **Stolpnr** trimmas med `tabletext::trimmed` (ASCII-blanktecken i början och slutet), annars inga regler.
- **Radens id** (`PoleRow::id`, `std::int64_t`) är inget fält: det ingår inte i `kFieldCount`, `field`, `isEmptyRow`, `acceptField`, `displayText`, `copyText`, `firstInvalidColumn` eller `applyEdits`, och hamnar därför aldrig i urklippet eller i jämförelsen mot före.
  Det används bara i Stolptabell efter (> 0 och unikt i tabellen, 0 = inget id än) och är alltid 0 i före. Linhöjderna hänger på det.
  `operator==` på `PoleRow` tar med id:t. `applyEdits` ger nya rader bortom slutet id 0 och låter id:t i en befintlig rad stå kvar, och `rowsToSave` och `trimTrailingEmptyRows` behåller id:na.
  `assignRowIds` ger varje rad med id ≤ 0, eller med ett id som redan stått tidigare i listan, nästa lediga id (högsta id + 1) i tabellens ordning och rör inget annat.
- **Hämtad från PoleMate** (`PoleRow::zMarkPoleMate`, `bool`) betyder att Koordinat Z mark i Stolptabell efter kommer från PoleMates profil. Den är inget fält: den ingår inte i `kFieldCount`, `field`, `isEmptyRow`, `acceptField`, `displayText`, `copyText`, `firstInvalidColumn` eller jämförelsen med före, och är alltid falsk i före.
  `operator==` tar med den. `applyEdits` nollar den vid varje ändring av `kHeight` (värdet blir manuellt), och `rowsToSave` och `trimTrailingEmptyRows` behåller den.
- **Tomma rader:** `rowsToSave` behåller tomma rader mitt i tabellen och tar bara bort tomma rader sist.
  `applyEdits` lägger till tomma rader fram till en ändrad rad bortom slutet.
