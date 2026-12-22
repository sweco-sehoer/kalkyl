# libs/projectdb

Projektdatabasen: en `.kalkyl`-fil per projekt, med lokal arbetskopia, låsfil och säker publicering. Schemat står i
`project_db.cpp` (steg 1) och `dev_migration.h`.

Planerna, alla i `doc/plans/archive/` om inget annat sägs:

| Del | Plan |
|---|---|
| Arbetskopia, lås och publicering | `2026-11-20_Grunder.md` (2.3–2.7, 2.10, 5.5) |
| Dokumentation, linkopior, normalspann | `2026-11-23_Normalspann.md` (3.3–3.12) |
| Linberäkningar och upplösningen | `2026-11-25_Linberakning_fas_2.md` (2.1–2.3, 3, 4) |
| Stolptabell efter och automatiskt läge | `2026-11-26_Automatiskt_lage.md` (4–7, 12) |
| Importens rådata | `2026-11-26_Import_stolptabell.md` (3.8, 3.9, 6) |
| Sammanslagningens indata | `doc/plans/2026-11-30_Sammanslagning.md` (10, 11.3, 12.5) |
| Lokal islast | `2026-12-15_Lokal_islast.md` (6, 10, 11.2) |
| Kopplingen till PoleMate | `2026-12-16_PoleMate_synk.md` (2.5, 7.4, 10) |

## Filen, låset och publiceringen

- **SQLite öppnar aldrig originalet.** `open` kopierar filen till `workDir`, och allt arbete går mot kopian (`local()`).
- **Originalet ändras bara genom namnbyte.** `publish` skriver en dold temporär fil bredvid och byter namn. Efter ett lyckat byte är resultatet alltid lyckat, även om stämpeln inte går att läsa.
- **Konflikt:** `publish` jämför originalets `FileStamp` med `Snapshot::base` och ger `Conflict` om den ändrats.
- **Lås:** är låset vårt eget (samma dator och pid) väntar `open` upp till 2 s på att det släpps. Ett övergivet lås tas bort. Utan skrivrätt i mappen ger `open` `AccessDenied`, och väljaren erbjuder skrivskyddat läge.
- **Städning:** varje fel efter att låset tagits släpper låset och tar bort arbetskopian.
- **Trådar:** `create`, `open` och `publish` körs i en arbetstråd, `snapshot` och `published` på UI-tråden.
- **Skrivskyddat original:** arbetskopian får skrivskyddet borttaget, annars kan SQLite inte skriva.

## Alla skrivningar

- Varje skrivning kontrollerar först `access()`, sedan indata, och ändrar inget vid `Invalid` eller `NotFound`.
- Varje skrivning är en egen transaktion mot arbetskopian och anropar sedan `markModified()`.
- **Undantaget** är `setPoleMateLink` med `LinkWrite::Quiet`: en synk gör inte projektet ändrat, men bokföringen följer med vid nästa sparning. Förlorad bokföring läks av jämförelsen mot PoleMate.
- **Resultat lagras aldrig.** De räknas om från indata vid läsningen.
- **Tal är TEXT:** kanonisk decimaltext (punkt, användarens decimaler kvar), aldrig REAL. En tom cell är NULL. Undantaget är linberäkningarnas och normalspannens tal.

## Skrivningar som drar med sig andra

- **En ny skrivning av `pole_after`** ska i samma transaktion köra `pruneLineHeights`, `pruneClashPoles`, `pruneClashSpans` och `pruneLocalIceCalcs`. Kvarvarande poster skrivs aldrig om.
- **En skrivning som byter ut alla rader i efter** ska tömma linhöjderna, `clash_pole`, `clash_span` och de automatiska Lokal islast-beräkningarna. `clash_settings` och de manuella står kvar.
- **En skrivning som ändrar något som `syncAutoCalcs` läser** ska köra den sist i samma transaktion: `auto_mode`, stolptabellerna och `top_conductor_right`.
- **En skrivning som kan släppa en linkopia** ska rensa `project_conductor`.
- `setPolesBefore`, `importPolesBefore` och `setAutoSettings` rör aldrig linhöjderna eller `clash_*`. Bara `importPolesBefore` rör `pole_import*`.

## Dokumentation och linkopior

- Projektet sparar en kopia av varje lina som används, unik på namn (`COLLATE NOCASE`). Finns namnet redan återanvänds kopian oförändrad. Bara `refreshProjectConductor` ersätter värdena.
- En koppling från en rad till en beräkning tömmer radens manuella värde i `doc_value`, men referensen står kvar.
- Nycklarna till beräkningsraderna ges av `normalSpanDocKey` och `lineCalcDocKey`. Övriga nycklar i `doc_value` är fria och behöver inget migreringssteg.

## Radernas id

- `pole_after.row_id` (`PoleRow::id`) följer raden när rader infogas, raderas och ändras. Linhöjderna, sammanslagningens poster och Lokal islast hänger på det. Stolpnr är inget id.
- `setPoles(After)` ger rader utan id, och senare dubbletter, nästa lediga id. Före har alltid id 0.
- Ett spann är två radernas id med `row_a < row_b` och gäller bara när raderna är grannar (`lineheight::afterSpans`).

## Automatiska beräkningar

- De är vanliga rader i `normal_span` och `line_calc`, märkta i `auto_calc`.
- Id:na är reserverade och består över av och på. `auto_calc` har därför ingen främmande nyckel, och raden där tas inte bort när läget stängs av.
- `modified_utc` rörs bara när stolpar, anteckning eller gränser ändras.
- En lagrad koppling på en rad som det automatiska läget tar vilar, och kommer tillbaka när läget stängs av.
- **Spärrarna** ger `Invalid`, också när läget är av: ändra eller göra manuell en automatisk beräkning (T1), ta bort den (T2) och koppla om en tagen rad (T3).

## Linberäkningar

- En **kopplad** beräkning (`doc_source`) lagrar NULL för lina, aₙ och σ₀ och hämtar dem ur Dokumentation. `min_temp_c` och `max_temp_c` är senast hämtade värden och används aldrig som reserv.
- Förlorar den sin rad blir den manuell med Dokumentationens värden i det ögonblicket.
- `detachLineCalc` låter kopplingen stå kvar, `unlinkDocRow` tar bort den.
- Beräkningens egen lindata (`cond_*`) är fristående från `project_conductor`.
- `resolveLineInput` tar aₙ i ordningen kopplad beräkning, radens manuella värde, den gröna raden.

## Sammanslagning, Lokal islast och PoleMate

- Sammanslagningen skriver aldrig i linhöjderna. Egna värden ligger i `clash_pole` och `clash_span`, och NULL betyder länkat.
- `clashLines` svarar tomt för en konfiguration som inte är Singel, Duplex eller Triplex.
- Lokal islast: en automatisk beräkning gäller ett spann, högst en per spann. En manuell pekar på `line_calc.id` utan främmande nyckel, och länken nollas när linberäkningen försvinner (`pruneLocalIceLinks`).
- `z_mark_source` är `'polemate'` när Koordinat Z mark i efter är hämtad från PoleMate. Före har aldrig märket.

## Importens rådata

- Bara de importerade raderna sparas, och bara filens namn, inte sökvägen. Texten är värdet som det står i filen.
- Handändringar i Stolptabell före rör inte rådata, och en ny import ersätter dem.

## Test

- Migreringstesten heter `testMigrateFrom…` och bygger filen som den såg ut i det steget.
- Testet tar 2 s extra, eftersom en andra öppning i samma process väntar ut låset.
