# libs/poleMateSync

Det Kalkyl-specifika i synken mot PoleMate (kartprogrammet). Biblioteket heter `kalkyl_polematesync` och namnrymden `kalkyl::polematesync`.
Planen står i `doc/plans/archive/2026-12-16_PoleMate_synk.md` (2.3, 2.4, 4, 5, 10 och avvikelserna i 11) och protokollet i `doc/APPLINK_MANUAL.md`.
Det beror på `kalkyl_applink` (kuvertet, `Requester`, `syncLayer`), `kalkyl_poletable`, `kalkyl_poleview`, `kalkyl_automode`, `kalkyl_platform` (klockan), `kalkyl_tabletext` (trimningen och talen) och `kalkyl_projectdb` (bara typerna för kopplingen), och **aldrig på `glaze`**.
Allt är rena funktioner eller logik över en `applink::Requester` med injicerad klocka. Biblioteket har ingen egen timer och inga trådar, och allt körs i en och samma tråd.

| Fil | Innehåll |
|---|---|
| `CMakeLists.txt` | Målet `kalkyl_polematesync` (statiskt) |
| `selection.h/.cpp` | `selectPoles(before, after)`: samma stolpar som filtret Förändrade ±2 (`poleview::filterMarks` och `changedArea`) med `Pole` (radens id, radnummer från 1, `PoleStatus` ur `automode::compareAfter`, E, N, brytvinkeln i gon och raden). Tomma rader, rader utan id och rader utan giltiga N och E (ändliga, inom ±1e8) hoppas över |
| `bodies.h/.cpp` | Kropparna: `helloParams`, `poleKey` och `lineKey`, `layerName`, `layerStyle`, `layerBody`, `routeBody`, `profileBody`, `pointCloudBody`, `cameraBody` och `showBody`, och hjälparna `parseBbox`, `voltageLevel`, `findVoltageId` och `truncateUtf8`. `Naming` är nyckelprefixet, projektnamnet och `crs` |
| `signature.h/.cpp` | `fnv1a64Hex`, `layerSignature` (kroppen utan `revision` och `style`) och `routeSignature` (utan `revision` och `updateProfile`) |
| `status.h/.cpp` | `Status`, `Phase`, `View` (med `canFetchGround`) och `makeView(ViewInput)`: texten (menyns statusrad och glyfens tooltip) och vad menyn tillåter. `quotedName` ger ”namn” åt texterna och fönstret. `sameProject` jämför projektnamn byte för byte efter trimning |
| `plan.h/.cpp` | `planSync(state, desired, facts)`: ordnade `Step` (Route, Profile, PointCloud, Layer, Camera) ur bokföringen, signaturerna och det PoleMate visar |
| `controller.h/.cpp` | `Controller`: tillstånd, debounce, passet och felen. `Inputs` och `Environment` (klocka, tid, nyckelprefix och logg att byta i tester). Hämtningen av Koordinat Z mark: `GroundHeight`, `groundText`, `pairGroundHeights`, `groundRowIds`, `fetchGround` och `onGroundHeights` |

## Regler

- **Koordinater.** SWEREF 99 TM (3006), x = E och y = N. Kopplingen sker bara på PoleMate-projektets namn (trimmat, byte för byte).
- **Kalkyl skapar och uppdaterar, aldrig raderar.** Koppla från lämnar lagret och ledningen kvar. Ett tomt urval synkas som ett tomt lager, och med färre än två punkter lämnas ledningen orörd.
- **Stilen skickas bara när lagret skapas** (när det saknas i `layer.list`), så att användarens ändringar i PoleMate står sig. Stolpen är en cirkel på 2 mm, färgerna efter STATUS (Ändrad `#D25A8C`, Ny `#46AA5A`, Som före `#808080`, Tvetydig `#E0A030`) och etiketten är STOLPNR.
- **Fälten** i lagret är STOLPNR, RAD, STATUS, Z_MARK, Z_FAS2, SPANN, BRYTV, AH, AV1, AV2, AV3 och LKL (högst 10 byte, shapefilens regler). Tomt blir `null`, tal avrundas till fältets decimaler och text kapas till bredden på en UTF-8-gräns. Feature-id är `rad-<row_id>`.
- **Signaturerna** avgör vad som skickas: lagret och ledningen skickas bara när signaturen skiljer sig från bokföringen eller objektet saknas i PoleMate. Spänningen ingår i ledningens signatur men `updateProfile` gör det inte.
- **Spänningen** är Sammanslagningens (`Inputs::voltageKv`) annars 420 kV. `voltageId` är posten i `catalog.voltages` (hämtas en gång per förbindelse) vars `constructionKv` är lika med nivån, som är systemspänningen Um (420 för ett nät på 400 kV), annars den vars `nominalKv` är lika, annars 0 med en rad i loggen.
- **Profilen** har sidolinjerna 2, 4, 6, 8, 10 och 12 m och inget `stepInterval`. Den begärs när ledningen skapas, eller när den finns utan profil som Kalkyl aldrig begärt. En ändrad ledning skickas med `updateProfile` när den har (eller väntar på) en profil.
- **Skuggningen** (`object.pointCloud`) försöks i varje pass där profilen finns och punktmolnet saknas. Fel (`license_missing`, `no_point_clouds` och andra) loggas och visas aldrig, och `View` ändras inte. `object.profileReady` startar ett pass som begär den.
- **Kameran** flyttas bara första gången lagret får innehåll (`camera.set` med `fit.bbox`, platt, norr uppåt) och lyfter aldrig PoleMates fönster (`raise` är alltid `false`). Visa i PoleMate (`show`) passar in lagret på samma sätt.
- **Ett pass** är verifiering (`catalog.voltages` en gång, `layer.list`, `object.list`), ledningen, profilen eller skuggningen, lagret och kameran, ett steg i taget. Ledningen skickas före lagret, så att punktlagret hamnar överst i PoleMates lagerordning och etiketterna syns ovanpå linjen. `revision` ökas en gång per pass som skickar lager eller ledning. Efter varje steg sparas bokföringen med `onStateChanged`.
  - `unknown_key` ger en ny verifiering och samma steg en gång till, aldrig en slinga.
  - `view_only` och `no_project` avbryter utan fel och väntar på `project.changed`. Upptaget (`busy`, `gave_up`) ger Problem med "välj Synka nu". Andra fel ger Problem med PoleMates text och nytt försök först vid nästa ändring eller Synka nu.
  - Ändras indata under ett pass körs ett nytt pass efteråt med färska indata (senaste vinner).
- **Persist.** En synk mot PoleMate är ingen ändring i projektet: bokföringen går med `projectdb::LinkWrite::Quiet`. Bara Koppla är `Modified`. Koppla från går genom `onUnlinked` (fönstret anropar `clearPoleMateLink`). I ett skrivskyddat projekt synkas det med bokföringen i minnet och inget sparas.
- **Tiden.** `nextDue()` är debounce (`kDebounce`, 1,5 s efter den senaste ändringen) eller en omedelbar start, och är tomt medan ett pass pågår. Fönstret startar en en-gångs-timer till den tidpunkten och anropar `tick()`, och `onDueChanged` säger när den ska startas om. Busy-omsändningen sköter `Link`.
- **Koordinat Z mark ur profilen** (planen, avsnitt 10).
  - **Urvalet som PoleMate har.** `groundRowIds()` är radernas id i urvalet från det senaste passet där ledningens signatur stämde med bokföringen (inget Route-steg) eller där `object.sync` lyckades. Det glöms vid `setLink`, `disconnected`, Koppla, Koppla från, när ledningen saknas i `object.list` och när användaren tar bort den, och är tomt utan kontakt eller med fel projekt. Färre än två punkter ändrar det inte.
  - **`View::canFetchGround`:** status Linked, fasen inte Problem (inte heller Bara titta), ledningens profil är `ready` i bokföringen och `groundRowIds()` inte tomt.
  - **`fetchGround(rowIds)`** skickar `object.getProfile` med `{key, crs}` (inget `every`, `from`, `to` eller `sideLines`) för de id som finns i `groundRowIds()`. Falskt, och inget skickas, när `canFetchGround` är falskt eller inget id ligger på linjen. Svaret går till `onGroundHeights(heights, false)`.
  - **Automatiskt:** `object.profileReady` för vår ledning ger, förutom ett pass, en hämtning för raderna i `Inputs::after` med `zMarkPoleMate` vars id finns i `groundRowIds()`, och svaret går till `onGroundHeights(heights, true)`. Inga sådana rader ger ingen begäran.
  - **Parningen** (`pairGroundHeights`): raden i `centerLine` närmast stolpens E och N (x = E, y = N), inom 0,01 m. Ingen rad, eller `z` null i den närmaste, hoppar över stolpen. Kolumnerna läses ur `columns`, annars gäller `section, z, x, y, missing`. `z` blir tre decimaler, halvt bort från noll, och noll får inget minustecken (`groundText`).
  - **Fel:** `invalid_state` (profilen byggs), `disconnected` och andra fel loggas och ger **inget anrop** av `onGroundHeights`. Ett lyckat svar ger alltid ett anrop, också med tom lista. Vyn och bokföringen rörs inte och inga felrutor visas.
  - **Vid sidan av passen:** hämtningen är en egen fråga över samma `Requester`, ändrar inte bokföringen och anropar varken `onStateChanged` eller `notify`. Ett pågående pass störs inte.
- **Steg 2** (stolpgeometrier till profilen) kräver en ny roll i `polemate_object` och ett nytt steg i `planSync`. Lagret får ingen stolpgeometri som attribut nu.
