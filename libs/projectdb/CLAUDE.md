# libs/projectdb

Projektdatabasen: en `.kalkyl`-fil per projekt, med lokal arbetskopia, låsfil och säker publicering.
Biblioteket heter `kalkyl_projectdb`, namnrymden `kalkyl::projectdb` och includes skrivs `"projectdb/project_db.h"`.
Arbetsmodellen (2.3 till 2.7), schemat (2.10) och API:t (5.5) står i planen `doc/plans/archive/2026-11-20_Grunder.md`.
Dokumentationens värden, linkopiorna och normalspannsberäkningarna står i planen `doc/plans/archive/2026-11-23_Normalspann.md` (3.3 till 3.12, 4.1 och 5.5 till 5.6).
Linberäkningarna, kopplingen till Dokumentation och upplösningen står i planen `doc/plans/archive/2026-11-25_Linberakning_fas_2.md` (avsnitt 2.1 till 2.3, 3 och 4).
Stolptabell före står i planen `doc/plans/archive/2026-11-26_Stolptabell_fore.md` (4 och 5.4).
Stolptabell efter, automatiskt läge och de automatiska beräkningarna står i planen `doc/plans/archive/2026-11-26_Automatiskt_lage.md` (4, 5, 6.2 till 6.4, 7.5, 7.7 och 12).
Importens rådata (`pole_import*`, `importPolesBefore` och `lastPoleImport`) står i planen `doc/plans/archive/2026-11-26_Import_stolptabell.md` (3.8, 3.9 och 6).
Sammanslagningens indata (`clash_*`, steg 10) och linorna (`clashLines`) står i planen `doc/plans/2026-11-30_Sammanslagning.md` (10, 11.3 och 12.5).
Lokal islast (`local_ice_calc`, steg 13, `kLocalIceDocKey` och `evaluateLocalIce`) står i planen `doc/plans/archive/2026-12-15_Lokal_islast.md` (6, 10, 11.2 och 12.4).
Kopplingen till PoleMate (`polemate_*`, steg 14) och Koordinat Z mark från PoleMate (`z_mark_source`, steg 15) står i planen `doc/plans/archive/2026-12-16_PoleMate_synk.md` (2.5, 7.4, 10 och beslut 10).

| Fil | Innehåll |
|---|---|
| `CMakeLists.txt` | Biblioteket (länkar `kalkyl_db`, `kalkyl_platform`, `kalkyl_ancalc`, `kalkyl_conductor`, `kalkyl_linecalc`, `kalkyl_poletable`, `kalkyl_automode` och `kalkyl_lineheight`, `kalkyl_clashcalc` och `kalkyl_localicecalc` (PUBLIC, eftersom `project_data.h` inkluderar dem), `kalkyl_tabletext` och `kalkyl_version`). Testet `projectdb` ligger i `tests/` |
| `project_db.h` | `ProjectDb`, `OpenOptions`, `Snapshot`, `Access`, `defaultWorkDir`, `withExtension` och `cleanWorkDir` |
| `dev_migration.h` | Utvecklingsmigreringen: stegen efter v0.1.0 (`dev::kStep2` med linkopiorna, Dokumentation och normalspannet, `dev::kStep3` med linberäkningarna, `dev::kStep4` med Stolptabell före, `dev::kStep5` med Stolptabell efter, automatiskt läge och märkningen av de automatiska beräkningarna, `dev::kStep6` med importens rådata `pole_import*`, `dev::kStep7` med Av per fas i `pole_after`, `dev::kStep8` med radernas id `row_id` och linhöjderna, `dev::kStep9` med Koordinat Z FAS2 `coord_z_fas2`, `dev::kStep10` med sammanslagningens indata `clash_settings` och `clash_pole`, `dev::kStep11` som flyttar topplinehållaren och kryssrutan till `clash_pole`, `dev::kStep12` med egna Av och linhöjder i sammanslagningen, `clash_span`, `dev::kStep13` med Lokal islast, `local_ice_calc`, `dev::kStep14` med kopplingen till PoleMate, `polemate_link` och `polemate_object`, `dev::kStep15` med `z_mark_source` i `pole_after`). Töms vid 1.0.0 |
| `project_db.cpp` | Schemat (steg 1, v0.1.0, och stegen ur `dev_migration.h`), `create`, `open` med schemakontroll, lås, städning vid fel, `snapshot`/`publish`/`published`, revisionen och `close` |
| `project_data.h` | Dataskrivningarna och läsningarna: `DocValue`, nycklarna för linraderna och gruppen Projekt (`kProjectNameKey` "project_name" och `kProjectNumberKey` "project_number", fri text i `doc_value` utan schemaändring) och `kLocalIceDocKey` "local_ice" (Lokal islast i N/m, gul rad i Dokumentation, också fri text i `doc_value`), `AutoOrigin`, `NormalSpan`, `LineCalc`, `Wire`, `Stage`, `docValues`, `setDocValue`, linkopiorna, beräkningarna, kopplingarna, upplösningen av linberäkningarna, `calculateSpan`, texterna (`poleTableName`, `autoLineWord`, `autoLineLabel`), stolptabellerna (`poles`, `setPoles`, `polesBefore`, `setPolesBefore`), automatiskt läge (`AutoSettings`, `autoSettings`, `setAutoSettings`, `copyBeforeToAfter`), importen av en stolptabell (`importPolesBefore`, `lastPoleImport`) linhöjderna (`lineHeights`, `setSpanHeight`, `setTopAv`) sammanslagningens indata (`clashSettings`, `setClashSettings`, `clashPoles`, `setClashPole`, `clashSpans`, `setClashSpan`, `clashLines`) och Lokal islast (`localIceCalcs`, `localIceCalc`, `saveLocalIceCalc`, `removeLocalIceCalc`, `localIceSpanChoices`, `LocalIceSources`, `localIceSources`, `LocalIceEvaluation`, `evaluateLocalIce`) och kopplingen till PoleMate (`PoleMateObject`, `PoleMateLink`, `LinkWrite`, `poleMateLink`, `setPoleMateLink`, `clearPoleMateLink`) |
| `project_data.cpp` | Implementationen av `project_data.h`: SQL i råa strängliteraler, en transaktion per skrivning, synkningen `syncAutoCalcs`, `writePoleRows` (delas av `setPoles` och `importPolesBefore`), `readLineHeights` och `pruneLineHeights`, `readClashPoles` och `pruneClashPoles`, `readClashSpans` och `pruneClashSpans`, `readLocalIceCalcs`, `pruneLocalIceCalcs` och `pruneLocalIceLinks`, `localIceLinked` och `evaluateLocalIce`, kopplingen till PoleMate (`checkPoleMateLink`; `write` har parametern `modifies` för den tysta skrivvägen) och rådataposten |
## Regler

- **SQLite öppnar aldrig originalet.** `open` kopierar filen med `CopyFileExW` till `workDir`, och allt arbete går mot arbetskopian (`local()`).
- **Originalet ändras bara genom namnbyte.** `publish` kopierar en ögonblicksbild till den dolda `~<namn>.<pid>-<nr>.tmp` bredvid originalet, visar den igen och byter namn med `moveReplace` (vid `create` `moveNew`). Efter ett lyckat byte är resultatet alltid lyckat; går stämpeln inte att läsa används den temporära filens.
- **Skrivskyddat original:** arbetskopian får skrivskyddet borttaget, så att SQLite kan skriva och filen kan tas bort.
- **Ingen skrivrätt i mappen:** låset går inte att ta, och `open` ger `AccessDenied`. Väljaren erbjuder då skrivskyddat läge, som vid `Locked`.
- **Konflikt:** `publish` jämför originalets `FileStamp` med `Snapshot::base` och ger `Conflict` om den ändrats.
- **Lås:** `<projektfil>.lock`. Är låset vårt eget (samma dator och pid) väntar `open` upp till 2 s på att det släpps.
  Är det övergivet tas det bort, och annars ger `open` felet `Locked` med vem, var och när.
- **Städning:** varje fel efter att låset tagits släpper låset och tar bort arbetskopian (och ögonblicksbilden vid `create`).
- **Trådar:** `create` och `open` körs i en arbetstråd. `snapshot` och `published` körs på UI-tråden, `publish` i en arbetstråd.
- **Arbetsmappen:** `cleanWorkDir` tar bort filer som inte är öppna, och körs vid programstart.
- **Nytt projekt:** `created()` är sann för ett projekt från `create` (inte `open`), och följer med vid flytt. Huvudfönstret skriver då Dokumentationens förval.
- **Test:** tar 2 s extra, eftersom en andra öppning i samma process väntar ut den egna lås-regeln.

## Schemat och schemakontrollen

- **Steg 1** (`kSchemaV1`, v0.1.0) har bara `project` och ändras aldrig.
- **Steg 2** (`dev::kStep2` i `dev_migration.h`) lägger till `project_conductor`, `doc_value`, `normal_span`, `normal_span_pole` och `doc_normal_span`.
  Steg 2 är committat i v0.2.0 och ändras aldrig.
- **Steg 3** (`dev::kStep3`) lägger till `line_calc`, `line_calc_case` (15 rader per beräkning) och `doc_line_calc`.
  Steg 3 är committat i v0.3.0 och ändras aldrig.
- **Steg 4** (`dev::kStep4`) lägger till `pole_before`, Stolptabell före. Steg 4 är committat i v0.4.0 och ändras aldrig.
- **Steg 5** (`dev::kStep5`) lägger till `pole_after` (Stolptabell efter), `auto_mode` och `auto_calc`.
- **Steg 6** (`dev::kStep6`) lägger till de fyra tabellerna för importens rådata (`pole_import`, `pole_import_column`, `pole_import_row` och `pole_import_cell`).
  Steg 5 och 6 är committade i v0.5.0 och ändras aldrig.
- **Steg 7** (`dev::kStep7`) ger `pole_after` kolumnerna `av2` och `av3` (Av Fas2 och Fas3; `av` är Fas1), och de befintliga raderna får Av i alla tre faserna.
  Steg 7 är committat i v0.6.0 och ändras aldrig.
- **Steg 8** (`dev::kStep8`) ger `pole_after` kolumnen `row_id` (radens id, `PoleRow::id`; de befintliga raderna får `position + 1`), det unika indexet `pole_after_row_id` och de två tabellerna
  `line_height_span` (`row_a`, `row_b` med `row_a < row_b`, `outer_m`, `middle_m`, `top_m` som kanonisk decimaltext eller NULL, `WITHOUT ROWID`) och `line_height_pole` (`row_id`, `top_av`).
  `ADD COLUMN` har ingen CHECK, eftersom SQLite prövar den mot de befintliga raderna före `UPDATE`. Steg 8 är committat i v0.7.0 och ändras aldrig.
- **Steg 9** (`dev::kStep9`) ger `pole_after` kolumnen `coord_z_fas2` (Koordinat Z FAS2, `PoleRow::zFas2`; kanonisk decimaltext, NULL = tom cell). Kolumnen finns bara i `pole_after`, inte i `pole_before`, och de befintliga raderna får NULL.
  Steg 9 är committat i v0.8.0 och ändras aldrig.
- **Steg 10** (`dev::kStep10`) lägger till `clash_settings` (en rad, `id = 1`: läge, spänningsnivå, topplinehållarens längd och vikt, de två avstånden i knippet och kryssrutan) och `clash_pole` (en rad per rad i Stolptabell efter på `row_id`: kedja, stolptyp, geometrin för FAS1, FAS3, TOPP1 och TOPP2, tillsatsvikt och kedjans längd och vikt per fas). Båda är tomma efter migreringen, talen är kanonisk decimaltext (NULL = tomt) och inget befintligt data rörs.
  Steg 10 är committat (5f3408b) och ändras aldrig.
- **Steg 11** (`dev::kStep11`) flyttar topplinehållarens längd och vikt och kryssrutan "hängkedjan har samma utslag som linan" från `clash_settings` till `clash_pole` (kolumnerna `holder_m`, `holder_kg` och `same_swing`), eftersom de gäller per stolpe.
  De gemensamma värdena kopieras till varje befintlig post, och kolumnerna tas sedan bort ur `clash_settings` med `DROP COLUMN`. `ADD COLUMN` har ingen CHECK.
  Steg 11 är committat (5f3408b) och ändras aldrig.
- **Steg 12** (`dev::kStep12`) ger `clash_pole` de egna värdena `av1_m`, `av2_m`, `av3_m`, `top_av_m` (kanonisk decimaltext, NULL = länkat) och kryssrutan `top_av_fas2`, och lägger till `clash_span` (`row_a`, `row_b` med `row_a < row_b`, `phase_h_m`, `top_h_m`, `WITHOUT ROWID`, som `line_height_span`) med egna linhöjder per spann.
  Inget befintligt data rörs: topplinans Av i `line_height_pole` står kvar och blir det länkade värdet. `ADD COLUMN` har ingen CHECK.
  Steg 12 är committat (5f3408b) och ändras aldrig.
- **Steg 13** (`dev::kStep13`) lägger till `local_ice_calc` (Lokal islast, en rad per beräkning): `kind` (`automatic` eller `manual`), `row_a < row_b` (en automatisk beräkning gäller spannet mellan två grannrader i Stolptabell efter på `row_id`, högst en per spann: unikt index), `line_calc_id` (en manuell beräkning pekar på `line_calc.id` utan främmande nyckel, NULL = ingen vald), `mode`, `note`, de sju egna talen som kanonisk decimaltext (NULL = källan eller förvalet gäller), `span_count_from_normal_span` och tiderna. Resultatet lagras inte. Tabellen börjar tom, och Lokal islast i Dokumentation behöver inget steg.
  Steg 13 är committat (d113d35) och ändras aldrig.
- **Steg 14** (`dev::kStep14`) lägger till `polemate_link` (kopplingen till PoleMate, en rad med `id = 1`: PoleMate-projektets namn, nyckelprefixet, `crs` (förval 3006), `zoomed`, `revision`, `linked_utc` och `synced_utc`) och `polemate_object` (bokföringen per objekt i PoleMate på nyckeln, `WITHOUT ROWID`: `role` som fri text, `signature`, `profile` none/requested/ready och `point_cloud` none/requested/ready/failed/license_missing/no_point_clouds, `synced_utc`). Båda är tomma efter migreringen och inget befintligt data rörs.
  Steg 14 finns hos användaren och ändras aldrig.
- **Steg 15** (`dev::kStep15`) ger `pole_after` kolumnen `z_mark_source` (`TEXT`): `'polemate'` när Koordinat Z mark är hämtad från PoleMate (`PoleRow::zMarkPoleMate`), annars NULL. Kolumnen finns bara i `pole_after`, inte i `pole_before`, och de befintliga raderna får NULL. `ADD COLUMN` har ingen CHECK.
  `readPoles` läser den (efter) och `writePoleRows` skriver den (`'polemate'` eller NULL), så `poles` och `setPoles` för flaggan med sig, och `copyBeforeToAfter` ger NULL. Före har aldrig flaggan.
  `kSchemaVersion` = 15. Steg 15 finns i användarens filer och ändras aldrig; fel rättas med ett nytt steg.
  Testerna är `testMigrateFromStep14` (en fil i steg 14 med koppling och rader migreras, flaggan är falsk och en satt flagga står kvar efter publicering och omöppning) och `testPoleZMarkSource` (flaggan tur och retur i efter, aldrig i före, `copyBeforeToAfter` ger NULL).
  Schemat har 25 tabeller, och `kExpectedTablesSql` och `kExpectedTableCount` (25) i `project_db.cpp` räknar alla.
  Ett projekt från en äldre version migreras när det öppnas och sparas med det nya schemat vid nästa publicering. Migreringen kör ingen synkning: läget är av och det finns inga automatiska beräkningar.
  Migreringstesten är `testMigrateFromV010`, `testMigrateFromV020`, `testMigrateFromV030` (filen byggd som i v0.3.2, user_version 3) och `testMigrateFromV040` (filen byggd som i v0.4.0, user_version 4, med läget på i efter efter öppningen).
  Alla räknar 25 tabeller (`kSchemaTablesSql`), och `testMigrateFromV040` kontrollerar också att `pole_import` är tom och att `lastPoleImport` ger tomt svar.
  `testMigrateFromStep5` bygger en fil med steg 1–5 och user_version 5 (13 tabeller, med Stolptabell efter och inställningen för automatiskt läge) och kontrollerar att steg 6 läggs till och att allt finns kvar.
  `testMigrateFromStep6` bygger en fil med steg 1–6 och user_version 6 och kontrollerar att Av Fas2 och Fas3 får Av (NULL förblir tomt), att faserna sparas och läses tillbaka och att `copyBeforeToAfter` ger Av i alla tre.
  `testMigrateFromStep7` bygger en fil med steg 1–7 och user_version 7 (tre rader i `pole_after`, den mittersta helt tom) och kontrollerar `row_id` 1, 2 och 3, indexet, de tomma linhöjdstabellerna, oförändrade data, ett spann förbi den tomma raden och id 4 på en ny rad sist.
  `testMigrateFromStep8` bygger en fil med steg 1–8 och user_version 8 (tre rader i `pole_after`, den mittersta helt tom, ett spann och en topplinans Av) och kontrollerar user_version 9, `coord_z_fas2` i `pole_after` men inte i `pole_before`, tom `zFas2` på alla rader, oförändrade data och linhöjder, och att ett värde sparas och finns kvar efter publicering och omöppning.
  `testMigrateFromStep9` bygger en fil med steg 1–9 och user_version 9 (tre rader i `pole_after` med `row_id` 1–3 och Koordinat Z FAS2 på en, ett spann och en topplinans Av) och kontrollerar den senaste user_version, 23 tabeller, tomma `clash_settings` och `clash_pole`, förvalen ur `clashSettings`, oförändrade rader, id, Koordinat Z FAS2 och linhöjder, och att en inställning och en post finns kvar efter publicering och omöppning.
  `testMigrateFromStep10` bygger en fil med steg 1–10 och user_version 10 (två rader i `pole_after`, `clash_settings` med topplinehållaren och kryssrutan, och två poster i `clash_pole`) och kontrollerar den senaste user_version, att kolumnerna har flyttat, att varje post fått de gemensamma värdena, att läge, spänningsnivå och knippets avstånd står kvar, och att en ändrad post finns kvar efter publicering och omöppning.
  `testMigrateFromStep11` bygger en fil med steg 1–11 och user_version 11 (två rader i `pole_after`, en post i `clash_pole`, ett spann och topplinans Av i Linhöjder) och kontrollerar de fem nya kolumnerna, tomma egna värden, en tom `clash_span`, att topplinans Av i Linhöjder är det länkade värdet och att ett eget Av och en egen linhöjd finns kvar efter publicering och omöppning.
  `testMigrateFromStep12` bygger en fil med steg 1–12 och user_version 12 och kontrollerar att `local_ice_calc` läggs till och att allt finns kvar. `testMigrateFromStep13` bygger en fil med steg 1–13 och user_version 13 (tre rader i `pole_after`, en Lokal islast och ett värde i Dokumentation) och kontrollerar den senaste user_version, 25 tabeller, tomma `polemate_link` och `polemate_object`, att `poleMateLink` ger tomt svar, oförändrade gamla data, och att en sparad koppling med två objekt finns kvar efter publicering och omöppning.
- **Schemakontroll:** `open` räknar tabellerna i `kExpectedTablesSql` efter `migrate` och före `quickCheck`. Saknas någon (skadad fil) blir felet `NotADatabase`
  med texten "Projektfilen saknar delar som den här versionen av Kalkyl behöver. Filen är skadad:" följd av en radbrytning och sökvägen.
  Låset och arbetskopian städas som vid andra fel, och texten går inte genom `relabel`. Listan hålls lika med schemat.
- **Resultatet lagras aldrig.** aₙ räknas med `ancalc::calculateNormalSpan` från stolparna som `normalSpan` läser.

## Dataskrivningarna (`project_data.h`)

- **Skrivskydd:** varje skrivning kontrollerar först `access()` och ger `AccessDenied` ("Projektet är öppnat skrivskyddat och kan inte ändras.").
- **Transaktion och revision:** varje skrivning är en egen transaktion mot arbetskopian. Efter en lyckad transaktion anropas `markModified()`, utom vid `setPoleMateLink` med `LinkWrite::Quiet` (se Kopplingen till PoleMate).
  `ProjectDb::revision()` räknar upp, och `isModified()` är sann när revisionen skiljer sig från den i den senast publicerade bilden (`published(snapshot, stamp)`).
- **Dokumentation:** `doc_value(key, value, reference)` har en rad per uppgift. Tomt värde och tom referens tar bort raden.
- **Linkopior:** projektet sparar en kopia av varje lina som en linrad i Dokumentation använder i `project_conductor`, unik på namn (`COLLATE NOCASE`).
  Finns namnet redan återanvänds kopian oförändrad. Annars kopieras linan in. `refreshProjectConductor` ersätter kopians typ och värden och behåller namn och id.
  Linraderna refererar till kopian med namn.
- **Rensning:** linor som ingen linrad (`phase_conductor`, `top_conductor_left`, `top_conductor_right`) använder
  tas bort i slutet av skrivningen som kunde släppa dem (`setDocValue` på en linrad, `setDocConductor`).
- **Beräkningar:** har ingen lina, eftersom normalspannet bara beror på stolparna. `saveNormalSpan` ersätter beräkningen och alla stolpar i en transaktion. Helt tomma stolpar sparas inte, och positionerna blir 0, 1, 2 ...
  Gränser och tal valideras (ändliga, gränser > 0) och ger `Invalid`.
- **Kopplingar:** `doc_normal_span(doc_key, span_id)` har `doc_key` som primärnyckel, så en rad visar högst en beräkning, men en beräkning kan visas på flera rader.
  `ON DELETE CASCADE` tar bort kopplingarna och stolparna när beräkningen tas bort. En koppling tömmer radens manuella värde i `doc_value` (referensen står kvar).
- **Nycklar:** de sex normalspannsnycklarna ges av `normalSpanDocKey(wire, stage)` och de sex linberäkningsnycklarna av `lineCalcDocKey(wire, stage)`
  (`lineCalcRowOf` är motsatsen). Övriga nycklar i `doc_value` är fria.

## Stolptabell före

- **Lagring:** `pole_before(position, pole, av, ah, span_m, coord_n, coord_e, coord_h, lkl)` (`coord_h` är Koordinat Z mark) har en rad per stolpe i tabellens ordning (position 0, 1, 2 ...). Tabellen har ingen kolumn för skede.
- **Talen är TEXT:** Av, Ah, spannlängd och koordinaterna lagras som kanonisk decimaltext (punkt, inga tusentalsavgränsare, användarens decimaler kvar, `poletable::acceptField`).
  Aldrig REAL, eftersom decimalerna annars går förlorade. En tom cell är NULL i talkolumnerna, och `pole` och `lkl` är text med `''` som tom.
- **Läsning:** `polesBefore` ger raderna i ordning. NULL blir tom text. En tom tabell ger en tom lista.
- **Skrivning:** `setPolesBefore` ersätter hela tabellen i EN transaktion med `poletable::rowsToSave(rows)`. Tomma rader mitt i sparas, tomma rader sist sparas inte.
  `poletable::firstInvalidColumn` kontrollerar varje talfält före allt annat: ett tal som inte är kanonisk text (till exempel `6512240,85`, `abc` eller `1e5`) ger `Invalid`
  ("Stolptabell före har ett ogiltigt tal på rad <n> i kolumnen <namn>.", raden 1-baserad i indatat) och inget ändras. Skrivskyddat ger `AccessDenied`.
  `setPolesBefore` är `setPoles(p, Stage::Before, rows)`, och skrivningen kör synkningen av de automatiska beräkningarna.

## Stolptabell efter och automatiskt läge

- **Stolptabellerna:** `pole_after` har `pole_before`s kolumner och dessutom `av2` och `av3` (Av Fas2 och Fas3, `PoleRow::av2`, `av3`), `coord_z_fas2` (Koordinat Z FAS2, `PoleRow::zFas2`) och `z_mark_source` (`'polemate'` eller NULL, `PoleRow::zMarkPoleMate`). `poles(p, stage)` och `setPoles(p, stage, rows)` gäller båda och läser och skriver faserna och Koordinat Z FAS2 bara i efter (före skriver aldrig `zFas2` och ger det tomt), och `polesBefore` och `setPolesBefore` är genvägar för före.
  Felet för ett ogiltigt tal börjar med tabellens namn ("Stolptabell före har ett ogiltigt tal på rad <n> i kolumnen <namn>.").
- **Inställningen:** `auto_mode` har en rad per skede med läget och tre sträckor (Stolpnr, trimmad, `''` = inte vald). `autoSettings`/`setAutoSettings` läser och skriver den, och utan rad är läget av.
  `copyBeforeToAfter` ersätter allt i efter (rader, sträckor och läge) med före i EN transaktion, och Av blir Av i alla tre faserna. Koordinat Z FAS2 (`coord_z_fas2`) blir tom, eftersom före saknar den, och `z_mark_source` blir NULL.
  En ändring av bara `zFas2` rör varken linhöjderna eller de automatiska beräkningarnas `modified_utc`, eftersom synkningen inte läser den (`testPoleZFas2`).
- **De automatiska beräkningarna är lagrade:** vanliga rader i `normal_span` (stolparna, förvalda gränser) och `line_calc` (kopplad till linberäkningsraden, indata `newLineInput()`), märkta av `auto_calc`.
  Resultatet lagras inte, aₙ räknas ur stolparna (`calculateSpan`) och linan, aₙ, σ₀, min och max löses upp vid läsningen som för en kopplad beräkning.
- **`auto_calc`:** en rad per skede och lina som någon gång har varit automatisk, med de reserverade id:na (`span_id`, `calc_id`) och sträckans läsning (`first_row`, `last_row`, `issue`).
  Id:na har ingen främmande nyckel och består över av och på: läget av tar bort raderna i `normal_span` och `line_calc` men inte raden i `auto_calc`, och läget på skapar dem igen med samma id (`AUTOINCREMENT` delar aldrig ut dem till andra).
- **Synkningen `syncAutoCalcs`** (intern i `project_data.cpp`) körs sist i samma transaktion av `setPoles`, `setAutoSettings`, `copyBeforeToAfter` och av `setDocValue` och `setDocConductor` när nyckeln är `top_conductor_right` (Samma styr vilka linor som är aktiva).
  Den läser `auto_mode`, båda stolptabellerna, `doc_value.top_conductor_right` och `auto_calc`, och skriver bara det som skiljer sig. `modified_utc` rörs bara när stolpar, anteckning eller gränser ändras, så en ändring i Av eller LKL rör inga beräkningar.
  **Regel:** en ny skrivning som ändrar något som synkningen läser ska också köra den.
- **Aktiva linor:** läget på ger Phase och TopLeft, och TopRight när topplina höger är en egen lina. En lina utan vald sträcka eller med ett fel får `issue` och inga stolpar. Anteckningen är "Automatisk · <tabell> · <lina> <från>–<till>".
- **Läsningarna:** `normalSpans` och `lineCalcs` ger de automatiska först (före före efter, Phase, TopLeft, TopRight) med `automatic` och `docKeys` = den egna raden. De övrigas `docKeys` saknar tagna rader, så en lagrad koppling på en tagen rad vilar (finns kvar i `doc_normal_span` och `doc_line_calc`) och kommer tillbaka när läget stängs av.
- **`docLineSources`:** en tagen rad får den automatiska beräkningens aₙ (tomt vid fel), och nyckeln läggs i `autoSpanKeys`. `resolveLineInput` ger då texten "… har fel och ger inget aₙ. Rätta sträckan eller stolparna i <tabell>."
- **Spärrarna** ger `Invalid` och ändrar inget: T1 (ändra, koppla om eller göra manuell en automatisk beräkning), T2 (ta bort den) och T3 (koppla om en tagen rad: `saveNormalSpan`/`saveLineCalc` med en tagen `linkDocKey` eller `docSource`, `linkNormalSpan`, `linkLineCalc`, `unlinkDocRow`).
  Spärrarna gäller de reserverade id:na också när läget är av. Att spara en lagrad kopplad beräkning på en tagen rad och `setDocValue` på en tagen rad är tillåtet.

## Radernas id och linhöjderna

- **Radens id** är `pole_after.row_id` (`PoleRow::id`): ett tal > 0, unikt i tabellen (`pole_after_row_id`), som följer raden när rader infogas, raderas och ändras. Stolpnr är inget id.
  `poles(p, After)` läser det, och före ger alltid 0 (`pole_before` har ingen kolumn). `setPoles(p, After, rows)` sparar `rowsToSave(rows)` och ger först rader utan id, och senare dubbletter, nästa lediga id (`poletable::assignRowIds`).
  `copyBeforeToAfter` ger raderna `row_id = position + 1`.
- **Linhöjderna** (`lineHeights`, `setSpanHeight`, `setTopAv`; typerna ur `libs/lineHeight`): `line_height_span` har en rad per spann mellan två grannrader (de två radernas `row_id`, `row_a < row_b`) med tre delar (ytterfaser, mittfas, topplina), och `line_height_pole` har topplinans Av per rad.
  Värdena är kanonisk decimaltext, en tom del är NULL och en rad utan värden tas bort.
  `setSpanHeight` kontrollerar i ordning nyckeln (Invalid "Spannet för linhöjden är ogiltigt."), talet (`acceptHeight`, Invalid "Linhöjden är inget giltigt tal.") och att spannet finns i `afterSpans` (NotFound "Spannet finns inte längre i Stolptabell efter.").
  `setTopAv` kontrollerar `row > 0` (Invalid "Raden för topplinans Av är ogiltig."), talet (`acceptAv`, Invalid "Topplinans Av är inget giltigt tal.") och att raden finns i efter och inte är helt tom (NotFound "Raden finns inte längre i Stolptabell efter."). En tom text tar bort värdet.
- **Städningen `pruneLineHeights`** körs i samma transaktion sist i varje `setPoles(After)` (efter `writePoleRows`): `lineheight::keptHeights(stored, rowsEfter)` ger det som får stå kvar, och spann som inte längre är grannar
  samt topplinans Av för borttagna eller helt tomma rader tas bort. Kvarvarande värden skrivs aldrig om. `copyBeforeToAfter` tömmer båda tabellerna. `setPolesBefore`, `importPolesBefore` och `setAutoSettings` rör dem aldrig.
- **Regel:** en ny skrivning av `pole_after` ska också köra `pruneLineHeights`, `pruneClashPoles` och `pruneClashSpans`, och en skrivning som byter ut alla rader ska tömma linhöjderna, `clash_pole` och `clash_span`.
- **Testerna** i `projectdb_test.cpp`: `testRowIds`, `testLineHeights`, `testLineHeightsFollowAfter` (nytt Stolpnr, dubbletter, tomma Stolpnr, infogad tom rad och rad med data, raderad rad, tömd rad, före/import/sträckor orörda, kopieringen), `testMigrateFromStep7`, och linhöjderna i `testReadOnlyWrites`, `testRevision` och provprojektet.

## Sammanslagningens indata

- **Typerna** (`clashcalc::StoredSettings`, `clashcalc::StoredPole`, `clashcalc::DocLines`) kommer från `libs/clashCalc/clash_input.h`. Talen är kanonisk decimaltext, tom text lagras som NULL och läses som tom text.
- **`clashSettings` och `setClashSettings`:** en rad (`id = 1`, `INSERT OR REPLACE`). Utan rad gäller förvalen i `StoredSettings` (läget Ny, ingen spänningsnivå, tomma avstånd i knippet).
  Skrivningen kontrollerar spänningsnivån (72.5, 145, 170, 245, 420 eller tom) och varje tal (`clashcalc::acceptValue` med fältets regel, och texten ska vara kanonisk) före allt annat och ger annars `Invalid`.
- **`clashPoles` och `setClashPole`:** posten har också topplinehållarens längd och vikt och kryssrutan (steg 11) och de egna Av per fas, eget topplinans Av och kryssrutan Av FAS2 (steg 12, `Field::Av` får vara negativt). `clashPoles` ger posterna i `row_id`-ordning. `setClashPole` skriver hela posten för `pole.rowId` och kontrollerar i ordning id > 0 och talen (`Invalid`), att raden finns i efter och inte är helt tom (`NotFound` "Raden finns inte längre i Stolptabell efter.") och sist att posten inte är tom (`clashcalc::isEmptyPole` tar bort raden i `clash_pole`).
- **Topplinans Av i Linhöjder** skrivs med `setTopAv` och läses med `lineHeights`. Sammanslagningen länkar till den och skriver aldrig dit; ett eget värde ligger i `clash_pole.top_av_m`.
- **`clashSpans` och `setClashSpan`:** de egna linhöjderna per spann i `clash_span`, i nyckelordning. `setClashSpan` kontrollerar i ordning nyckeln (Invalid "Spannet för sammanslagningens linhöjd är ogiltigt."), talen (`Field::LineHeight`, Invalid "Linhöjden är inget giltigt tal.") och att spannet finns i `afterSpans` (NotFound "Spannet finns inte längre i Stolptabell efter."). Ett spann utan värden tas bort.
- **`pruneClashSpans`** (intern) körs sist i varje `setPoles(After)`, efter `pruneClashPoles`: `clashcalc::keptSpans` behåller spann som fortfarande är grannrader, och resten tas bort.
- **`clashLines(docs)`** är ren: faslinan, topplina vänster och höger löses upp med `resolveLineInput(newLineInput(), lineCalcDocKey(wire, Stage::After), docs)`. Faslinan finns alltid (saknade värden ger Missing-texter i `missing`, var och en en gång).
  Topplina vänster utan lina i Dokumentation ger ingen topplina. Höger Samma eller tom ger `top2 = top1`. Konfigurationen Singel, Duplex och Triplex ger `Bundle::Simplex`, `Duplex` och `Triplex`, och allt annat (också Quadruplex) ger tomt svar.
- **`pruneClashPoles`** (intern i `project_data.cpp`) körs sist i varje `setPoles(After)`, efter `pruneLineHeights`, i samma transaktion: `clashcalc::keptPoles(stored, rowsEfter)` behåller poster vars rad finns och inte är helt tom, och resten tas bort. Kvarvarande poster skrivs aldrig om.
- **`copyBeforeToAfter`** tömmer `clash_pole` och `clash_span` (raderna blir nya med id = position + 1) men låter `clash_settings` stå kvar. `setPolesBefore`, `importPolesBefore`, `setAutoSettings`, Dokumentation och linhöjderna rör aldrig `clash_*`.
- **Testerna** i `projectdb_test.cpp`: `testClashSettings` (förvalen, tur och retur, `Invalid`, skrivskydd), `testClashPoles` (tur och retur, tom post, `NotFound`, `Invalid`), `testClashFollowAfter` (raderad och tömd rad, nytt Stolpnr, infogad rad, orörda skrivningar, kopieringen), `testClashSpans` (tur och retur, tomt spann, `Invalid`, `NotFound`, infogad och raderad rad, kopieringen), `testClashLines`, `testMigrateFromStep9`, `testMigrateFromStep10`, `testMigrateFromStep11`, och sammanslagningen i `testReadOnlyWrites`, `testRevision` och provprojektet.

## Kopplingen till PoleMate

- **Typerna** (`PoleMateObject`, `PoleMateLink`, `LinkWrite`) och planen står i `doc/plans/archive/2026-12-16_PoleMate_synk.md` (2.5). Tiderna är ISO 8601 UTC (`platform::nowUtcIso`), och en tom `syncedUtc` är NULL (aldrig synkat).
- **`poleMateLink`** ger tomt svar utan rad i `polemate_link`, annars kopplingen med objekten i nyckelordning.
- **`setPoleMateLink(p, link, how)`** ersätter raden och alla objekt i EN transaktion. Kontrollerna kommer före allt annat och ger `Invalid`: tomt namn eller prefix, `crs` ≤ 0, negativ revision, tom eller dubbel nyckel, tom roll och läge utanför de tillåtna. En tom `linkedUtc` blir nu.
- **`clearPoleMateLink`** tar bort båda tabellernas rader och räknas som en ändring. Finns ingen koppling görs ingenting.
- **Det tysta undantaget:** `LinkWrite::Quiet` är den enda skrivningen i projectdb som inte anropar `markModified()`. Skrivningen går genom samma `write()` som de andra (transaktion mot arbetskopian, `AccessDenied` när projektet är skrivskyddat) med parametern `modifies = false`, så `ProjectDb` har ingen ny väg. En synk mot PoleMate är ingen ändring i projektet: bokföringen finns i arbetskopian och följer med vid nästa Spara, men projektet blir inte ändrat av den. `LinkWrite::Modified` (Koppla, Koppla från) och `clearPoleMateLink` räknar upp revisionen som vanligt. Går bokföringen förlorad läks den av jämförelsen mot `layer.list` och `object.list` i PoleMate.
- **Testerna** i `projectdb_test.cpp`: `testPoleMateLink` (tur och retur med två objekt, `Modified` mot `Quiet` och revisionen, `Invalid` utan ändring, att den tysta bokföringen följer med en Spara och omöppning, `clearPoleMateLink`, skrivskydd) och `testMigrateFromStep13`.

## Importens rådata

- **Tabellerna** (steg 6): `pole_import` (en rad, `id = 1`: filens namn utan mapp, blad, titel, version, tid i UTC, rubrikområdet, första dataraden och sträckan),
  `pole_import_column` (kolumnnummer, bokstäver, rubrik och `field`, pole_before-kolumnens namn eller NULL), `pole_import_row` (Excelrad, `position` i Stolptabell före och Stolpnr)
  och `pole_import_cell` (rad, kolumn, `kind` text/number/bool/error och `text` som i filen, `WITHOUT ROWID`).
  Texten är värdet som det står i filen: strängen med radbrytningar, talet med punkt och alla decimaler, sant/falskt som 1/0 och felet som #N/A.
  Bara de importerade raderna (sträckan Från–Till) sparas, och bara filens namn, inte sökvägen.
- **`importPolesBefore(p, rows, record)`** skriver raderna med `writePoleRows` (samma kod som `setPoles`) och ersätter de fyra tabellerna (celler, rader, kolumner, post, i den ordningen) i EN transaktion. `syncAutoCalcs` körs sist.
  Kontrollerna kommer före allt annat och ger `Invalid` "Importen av stolptabellen är ofullständig och sparades inte." med detaljen i `detail`: lika många rader som poster, samma Stolpnr, inga tomma rader,
  unika kolumner, fält och Excelrader, unika kolumner per rad och celler som pekar på kända kolumner. Därefter kontrolleras talen som i `setPoles`. `importedUtc` sätts här.
  Satserna är förberedda en gång per tabell (`bind`, `run`, `reset`).
- **Inget annat rör `pole_import*`.** `setPoles` (båda skedena), `copyBeforeToAfter`, `setAutoSettings` och de andra skrivningarna lämnar rådata orörda, och en tömd Stolptabell före lämnar dem kvar.
  `importPolesBefore` rör inte heller `auto_mode`, `pole_after`, `doc_value`, linkopiorna och de manuella beräkningarna. Sträckorna är Stolpnr-text och hittar sina nya rader själva.
- **`lastPoleImport`** läser de fyra tabellerna: kolumnerna i kolumnordning, raderna i platsordning och cellerna i kolumnordning. Utan rad i `pole_import` blir svaret tomt,
  och en okänd `field` eller `kind` ger `Invalid` "Importens rådata i projektfilen är skadad.".
- **Exempel på en fråga** (alla celler på en stolpe):
  ```sql
  SELECT c.letter, c.header, x.text
  FROM pole_import_row r
  JOIN pole_import_cell x ON x.excel_row = r.excel_row
  JOIN pole_import_column c ON c.col = x.col
  WHERE r.pole = 'ST9002'
  ORDER BY x.col;
  ```
- **Testerna** i `projectdb_test.cpp`: `testPoleImportRoundTrip`, `testPoleImportReplaced`, `testPoleImportUntouched`, `testPoleImportInvalid`, och importen i `testReadOnlyWrites` och `testRevision`.
  Hela vägen från en xlsx-fil provas i `poleimport_flow_test.cpp`.

## Linberäkningarna

- **Lagring:** `line_calc` har en rad per beräkning och `line_calc_case` 15 rader (case_id 1–15). Källor och läge lagras som text, manuell last som två kolumner som båda är NULL eller båda har ett tal.
  Resultatet lagras aldrig, det räknas med `calculateResolved`. En okänd text eller färre än 15 lastfall ger `Invalid` ("Linberäkningen <id> i projektfilen är skadad.").
- **Eget lindata:** beräkningen lagrar sin egen kopia av linan (`cond_*`) och rör aldrig `project_conductor`, så `pruneConductors` är oförändrad.
- **Kopplad och manuell:** `doc_source` är nyckeln för raden som beräkningen hämtar sina indata ur, och NULL betyder manuell.
  En kopplad beräkning lagrar NULL i `cond_*`, `normal_span_m` och `tension_mpa` (vad `input` än innehåller) och läses tillbaka med dem tomma.
  `min_temp_c` och `max_temp_c` är det senast hämtade värdet och används aldrig som reserv. Den hör till exakt en rad, en manuell kan visas på flera.
- **Detach:** en kopplad beräkning som förlorar sin rad blir manuell med Dokumentationens värden i det ögonblicket som egna (`detachLineCalc`, `linkLineCalc` på en rad med en kopplad beräkning och `unlinkDocRow`).
  `detachLineCalc` låter kopplingen stå kvar, `unlinkDocRow` tar bort den.
- **Kopplingar:** `doc_line_calc(doc_key, calc_id)` har `doc_key` som primärnyckel. En koppling tömmer radens manuella värde i `doc_value` (referensen står kvar).
  `saveLineCalc` skriver beräkningen och lastfallen i en transaktion och kopplar den, och `removeLineCalc` tar bort lastfall och kopplingar med kaskaden.
- **Upplösningen:** `docLineSources` läser Dokumentationens värden, projektets linor och aₙ för varje kopplad normalspannsrad en gång.
  `resolveLineInput` är ren och sätter in lina, aₙ, σ₀, min och max (aₙ: kopplad beräkning, radens manuella värde, gröna raden). Det som saknas ger en Missing-upplysning med en text om var värdet fylls i.
  Topplina höger utan rad eller med "Samma" löses upp som vänster. `calculateResolved` ger inget resultat när upplösningen har en upplysning.
