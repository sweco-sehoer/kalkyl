# AppLink — klientmanual

Den här manualen är för den som bygger ett program som visar sitt arbete i PoleMates karta. Programmet kallas här "klienten". Klienten är ett eget program, till exempel ett program där användaren arbetar med en stolplista. Det ansluter till PoleMate på samma dator och skapar vektorlager och sträckor (luftledningar och kabelstråk) i det öppna projektet.

Manualen räcker för att bygga en fungerande klient. Allt klienten behöver av protokollet står här: operationerna, varje fält, felkoderna, taken och de fasta gränserna. Klienten behöver ingenting annat från PoleMate än den här manualen.

## Innehåll

1. Vad AppLink är
2. Ägarskapet
3. Anslutningen och säkerheten
4. Kuvertet
5. Handskakningen
6. Operationerna
7. Koordinatsystemen
8. Lagrens synk
9. Stildokumentet
10. Sträckorna
11. Kameran
12. Felkoderna
13. Versioneringen
14. Händelserna
15. Taken
16. Så bygger du en klient, och det som är reserverat
17. Modulerna

---

## 1. Vad AppLink är

AppLink är en lokal kanal mellan PoleMate och andra program. Genom den kan en klient:

- skapa, synka, stila, lista och ta bort vektorlager (shapefil, GeoJSON, GeoPackage) med fält och attribut,
- skapa, ändra och ta bort sträckor av typen luftledning och kabelstråk, med spänningsnivå och ledningsgata,
- skapa och läsa sträckans profil med sidolinjer,
- be om sträckans punktmoln (skuggningen ur projektets punktmolnslager),
- ställa kameran: mitt, skala, vridning och tilt, eller passa in det klienten just ändrat,
- hämta markhöjden för positioner i kartans höjdmodeller (`terrain.heights`),
- lista modulerna som erbjuder verktyg för klienter, anropa deras verktyg och ta emot deras händelser (avsnitt 17),
- få händelser när användaren ändrar eller tar bort något av det klienten skapat.

Det här krävs:

| Krav | Gäller |
|------|--------|
| Licenskoden **LNK** i PoleMate | Hela AppLink. Utan koden finns ingen kanal att ansluta till. |
| Licenskoden **LAS** i PoleMate | Bara `object.pointCloud` (punktmolnet). Utan den svarar servern `license_missing`. |
| Modulens licenskod | Bara anrop till just den modulen (avsnitt 17). Utan den svarar servern `license_missing`. |
| Ett projekt **öppet för redigering** | Allt som skriver. Är projektet öppnat med Bara titta svarar servern `view_only`. |
| PoleMate 3.14.1 eller senare | AppLink finns från 3.14.1. `hello` svarar med serverns version. |
| PoleMate 3.14.2 eller senare | Markhöjden (`terrain.heights`), `sections` i `object.get` och modulerna (`module.list`, `module.describe`, modulanrop och modulhändelser). Kontrollera förmågorna `terrain`, `modules.mcp` och `modules.events` i `hello`. |

PoleMate startar kanalen vid programstart när koden LNK finns. Utan giltig licens (läsläget) startar den inte. Licensen avgörs vid start och ändras inte under körningen. Har användaren fått koden LNK medan PoleMate körde måste PoleMate startas om innan kanalen finns.

### Det här behöver klienten

- **GlazeUI** för kanalen: `glaze_ipc` (som drar in `glaze_threads`). Ett fönsterprogram länkar dessutom `glaze` och `glaze_threads_ui`, som ger händelserna i UI-tråden. Ett program utan fönster använder `glaze_ipc` med en egen kontext för händelserna.
- **nlohmann/json**: `json.hpp`, en enda fil under MIT-licens utan andra beroenden. Vilken JSON-läsare som helst fungerar, men exemplen i manualen använder den.
- **C++20**.
- **Windows:** `user32` (ingår i Windows) för `AllowSetForegroundWindow`, som låter PoleMate lyfta sitt fönster (avsnitt 11).

Inget annat behövs. Klienten skriver sin egen förbindelse efter avsnitt 3 till 5 och 16.

---

## 2. Ägarskapet

Ägarskapet är regeln som skyddar användarens projekt. Läs det här avsnittet före resten.

- **Klienten når bara det AppLink skapat.** Aldrig projektets övriga lager och sträckor. Det finns ingen operation som listar, läser eller ändrar något annat. Det finns ingen motsvarighet till "lista alla lager i projektet".
- **Allt AppLink skapat hör till en gemensam ägare, AppLink.** Klientens namn (`client` och `displayName` i `hello`) är bara information. Flera klienter kan vara anslutna samtidigt, och varje klient når alla lager och sträckor som någon klient skapat.
- **Klienten pekar ut lager och sträckor med sin egen nyckel.** Aldrig med något id ur projektet. Svaren innehåller inga id:n ur projektet.
- **En nyckel som AppLink inte känner ger `unknown_key`.** Det gäller en nyckel som aldrig skapats, en vars lager eller sträcka användaren tagit bort, och en vars post inte längre är en AppLink-post. Svaret är detsamma vad det än beror på. Klienten kan inte använda det för att undersöka resten av projektet.
- **Allt visas med "(LNK)" efter namnet i PoleMate:** i lagerträdet, i Stilpanelens rubrik och i attributtabellens titel. Märkningen syns alltid, också om PoleMate körs utan koden LNK, eftersom innehållet styrs utifrån och nästa synk skriver över det. Märkningen är aldrig en del av namnet klienten skickar. Klienten ser namnet utan den.
- **Användaren kan ta bort och döpa om, men inte ändra innehållet.** Med LNK licensierad kan användaren inte ändra geometrin eller fälten i AppLinks lager och sträckor: redigeraren, Egenskaper och attributtabellen är spärrade, och en modul kan inte skriva i dem. Fritt för användaren är att ta bort, byta namn, ändra stil och slå av och på lagret. Sträckans profil och punktmoln kan användaren också ändra.
- **Användarens namnbyte på ett lager består.** En synk byter lagrets namn bara om användaren inte har döpt om det.
- **Lagren och sträckorna ligger först i en mapp "AppLink"** överst i lagerträdet. Tar användaren bort mappen skapas den igen när klienten nästa gång skapar något.
- **Ett undantag: markhöjden.** `terrain.heights` ger höjden ur projektets höjdmodeller, som inte är AppLinks eget. Operationen listar och ändrar ingenting, och svaret säger bara slaget av modell som svarade (`dem` eller `tin`), aldrig vilket lager det var.
- **Modulernas data om AppLinks sträckor nås med `objectKey`.** Klienten pekar ut sträckan med sin egen nyckel också när den frågar en modul, och inget id ur projektet går åt något håll. En modul når bara sträckor AppLink skapat. En nyckel PoleMate inte känner ger `unknown_key`, som annars (avsnitt 17).
- **Vid en uppdatering gör PoleMate bara två saker:** lagerträdet uppdateras och kartan ritas om. PoleMate markerar inget, öppnar inga paneler och flyttar aldrig kameran av sig själv. Allt annat styr klienten, till exempel genom `camera.set`.

---

## 3. Anslutningen och säkerheten

### Kanalen

- Kanalens namn är **`polemate.applink`**. Namnet är detsamma för alla versioner av protokollet. Versionen förhandlas i `hello`.
- Kanalen är en lokal namngiven kanal i GlazeUI-paketet `glaze_ipc`: en named pipe på Windows och en Unix-socket på macOS och Linux. Ett meddelande är en byteström av känd längd. Inget nät används.
- Bara samma användare i samma inloggning når kanalen. Fjärrklienter nekas. En vanlig process når inte en upphöjd PoleMate (`Permission`). Klienten ska köras av samma användare som PoleMate, och inte mer upphöjd än PoleMate behöver. På Linux delas kanalen mellan inloggningssessioner för samma användare.
- Servern tar emot högst 8 samtidiga förbindelser. En nionde nekas (`Refused`).

### En PoleMate åt gången

Kör två PoleMate samtidigt för samma användare lyssnar bara den första. Den andra får `AddressInUse` när den försöker lyssna, loggar det och startar ingen AppLink-server. Klienten ansluter alltså till den första.

### Så ansluter klienten

Klienten använder `glaze::ipc::Client`:

```cpp
glaze::ipc::Client client;
client.onConnect = [](glaze::ipc::Client&, glaze::ipc::ConnectArgs&) { /* skicka hello */ };
client.onMessage = [](glaze::ipc::Client&, glaze::ipc::MessageArgs& e) { /* e.data är ett JSON-meddelande */ };
client.onDisconnect = [](glaze::ipc::Client&, glaze::ipc::DisconnectArgs&) { /* anslutningen är borta */ };
glaze::ipc::ChannelOptions channel;
channel.maxMessage = 4 * 1024 * 1024;   // PoleMates tak; förvalet i glaze_ipc är 1 MiB
client.connect("polemate.applink", std::chrono::seconds(2), channel);
```

- `connect` blockerar inte. Utfallet kommer i `onConnect` eller `onDisconnect`. Med en tidsgräns över noll väntar klienten på att PoleMate ska starta, med omförsök.
- `onDisconnect` med `NotFound` betyder att ingen server lyssnar: PoleMate körs inte, saknar koden LNK eller är i läsläge. `Refused` betyder att servern är full. `Permission` betyder fel användare eller att PoleMate är mer upphöjd än klienten.
- Händelserna körs i den kontext objektet skapades i. Med `glaze_threads_ui` länkat är det UI-tråden.
- `send` köar meddelandet, också före anslutningen.
- Ett meddelande får vara högst **4 MiB** (serverns `maxMessage`). Ett större stoppas redan av `glaze_ipc`, som stänger förbindelsen. Klienten ska därför öppna kanalen med `ChannelOptions{maxMessage = 4 MiB}` (förvalet i `glaze_ipc` är 1 MiB) och dela upp stora lager i delar (avsnitt 8 och 16).
- Högst **256** frågor får stå i kö på en förbindelse. Fler stänger PoleMate förbindelsen. Skicka inte fler frågor i rad än så utan att vänta på svar.
- Ett ordnat slut är ett meddelande i protokollet (`bye` och `server.closing`). Oläst data när servern stänger kan gå förlorad.

Allt klienten tar emot är indata från en annan process. Klienten ska kontrollera det den läser.

### Ett meddelande

Ett meddelande är ett JSON-objekt i UTF-8, ett per `glaze_ipc`-meddelande. Radbrytning mellan meddelanden behövs inte och används inte.

---

## 4. Kuvertet

Varje meddelande är ett kuvert av en av tre slag.

**Fråga** (klient till PoleMate):

```json
{"type":"request","id":17,"to":"host","op":"layer.sync","body":{}}
```

**Svar** (PoleMate till klient):

```json
{"type":"response","id":17,"ok":true,"body":{}}
```

**Felsvar:**

```json
{"type":"response","id":17,"ok":false,"error":{"code":"unknown_key","message":"Nyckeln finns inte.","retryAfterMs":null,"path":null}}
```

**Händelse** (PoleMate till klient):

```json
{"type":"event","from":"host","event":"object.removed","seq":5,"body":{"key":"ledning-12","source":"user"}}
```

### Fälten

| Fält | Gäller | Regel |
|------|--------|-------|
| `type` | alla | `request`, `response` eller `event` |
| `id` | fråga, svar | Heltal 1 till 2^53 − 1. Klienten väljer det. Det ska vara unikt bland förbindelsens obesvarade frågor. Svaret bär samma `id`. |
| `to` | fråga | Krävs. `"host"` är PoleMate. `"module:<id>"` är en modul (avsnitt 17). Allt annat ger `unknown_recipient`. |
| `op` | fråga | Operationens namn, `[a-z][a-zA-Z0-9.]{0,63}`. Till en modul är det verktygets namn. |
| `body` | fråga, svar, händelse | Ett JSON-objekt. Saknas det eller är det `null` räknas det som `{}`. |
| `ok` | svar | `true` eller `false`. |
| `error` | felsvar | `code`, `message`, `retryAfterMs`, `path` och ibland `details`. |
| `from` | händelse | `"host"`, eller `"module:<id>"` för en moduls händelse (avsnitt 17). |
| `event` | händelse | Händelsens namn. |
| `seq` | händelse | Räknas upp per förbindelse. |

### Felet

```json
{"code":"invalid_argument","message":"Ska vara ett tal.","retryAfterMs":null,"path":"/body/features/12/geometry/coordinates/0","details":null}
```

- `code` är kontraktet. Klienten ska bygga sin logik på koden.
- `message` är svensk text för människor. Visa den gärna för användaren, men tolka den inte.
- `retryAfterMs` är satt vid `busy`.
- `path` är en JSON-pekare (RFC 6901) till det som är fel i frågan, till exempel `/body/features/12/geometry`. `~` och `/` i ett nyckelnamn skrivs `~0` och `~1`.
- `details` finns bara ibland. Vid `limit_exceeded` är det `{"limit":"maxFeatures","max":250000,"actual":250001}`. Vid `unsupported_protocol` är det `{"min":1,"max":1}`. Vid `module_error` är det `{"reason":"tool","moduleId":"com.example.module","code":"conflict"}` (avsnitt 17).

### Ordningen

- Frågorna på en förbindelse körs i tur och ordning. Nästa fråga börjar först när den förra fått svar. Klienten får gärna skicka flera frågor i rad, men ska para ihop svar och fråga med `id`.
- Flera förbindelser körs i tur och ordning i PoleMates huvudtråd. En fråga från en annan förbindelse kan alltså komma emellan.
- Händelser kan komma mellan ett svar och nästa.

### Fel i formen

Trasig JSON, ett för djupt dokument (över 32 nivåer), en nyckel som förekommer två gånger i samma objekt, ett tal som inte ryms i en `double` (`1e400`), ogiltig UTF-8, ett `id` utanför intervallet eller fel JSON-typ i kuvertet ger `bad_request`. Gick `id` att läsa bär felsvaret det, och förbindelsen står kvar. Annars skrivs `"id":null`, och PoleMate stänger förbindelsen.

Fel JSON-typ eller ett saknat fält i en operations `body` är `invalid_argument` med en pekare.

### Okända fält

**Okända fält, händelser och felkoder ignoreras åt båda hållen.** Det gör att protokollet kan växa utan att klienterna bryts. Det betyder också att servern tyst ignorerar ett fält klienten stavat fel. Stavar klienten `sidelines` i stället för `sideLines` ger det inget fel. Servern använder förvalet.

---

## 5. Handskakningen

`hello` ska vara den första frågan och komma **inom 5 sekunder** efter anslutningen. Annars stänger PoleMate förbindelsen. En annan fråga före `hello` får `hello_required`.

### Frågan

```json
{"type":"request","id":1,"to":"host","op":"hello","body":{
  "client":"stolplista",
  "displayName":"Stolplista",
  "clientVersion":"1.2.0",
  "protocol":{"min":1,"max":1},
  "crs":3006,
  "capabilities":["events"],
  "subscribe":["project.*","layer.*","object.*"]}}
```

| Fält | Krav |
|------|------|
| `client` | Krävs. `[a-z0-9][a-z0-9_-]{0,31}`. Bara information: loggen och texten "Uppdateras av AppLink". |
| `displayName` | Valfri. Högst 128 byte UTF-8, inga styrtecken. Bara information. |
| `clientVersion` | Valfri. Högst 64 byte. |
| `protocol` | Krävs, ett objekt med heltalen `min` och `max`. `min` är minst 1 och `max` är minst `min`. Klienten anger det intervall den talar. |
| `crs` | Valfritt heltal: EPSG-numret för klientens koordinater (avsnitt 7). **Ange det alltid.** Ett system som inte stöds ger `crs_unsupported`. |
| `capabilities` | Valfri lista med text. Högst 64 poster på 1–64 byte utan styrtecken. Bara information. |
| `subscribe` | Valfri lista med text. Högst 32 mönster (avsnitt 14). Utan `subscribe` prenumererar förbindelsen inte på något. |

`displayName` och `clientVersion` ska vara giltig UTF-8 utan styrtecken. En andra `hello` på samma förbindelse ger `invalid_state`.

### Svaret

```json
{"type":"response","id":1,"ok":true,"body":{
  "protocol":1,
  "server":{"product":"PoleMate","version":"3.14.2"},
  "capabilities":["layers","layers.parts","styles","objects","objects.profile","objects.pointCloud","camera","events","format.shp","format.geojson","format.gpkg","geometry.point","geometry.line","geometry.polygon","geometry.z","terrain","modules.mcp","modules.events"],
  "limits":{"maxMessageBytes":4194304,"maxLayers":50,"maxObjects":500,"maxFeatures":250000,"maxVerticesPerFeature":100000,"maxVerticesPerLayer":5000000,"maxObjectPoints":100000,"maxFields":64,"maxStringBytes":254,"maxIdBytes":64,"stagingIdleMs":60000,"maxHeightPoints":100000},
  "project":{"open":true,"editable":true,"viewOnly":false,"loading":false,"modulesReady":true,"name":"Exempel","epsg":3006},
  "subscribed":["project.changed","project.saved","layer.changed","layer.removed","object.changed","object.removed","object.profileReady","object.pointCloudReady"]}}
```

- **`protocol`** är den version som valts: den högsta som klienten och servern har gemensam. Finns ingen gemensam version svarar servern `unsupported_protocol` med `details` `{"min":1,"max":1}` (serverns intervall).
- **`capabilities`** är det servern kan. Klienten kontrollerar listan innan den använder något som kom efter version 1 av protokollet. I version 1 finns:

| Förmåga | Betyder |
|---------|---------|
| `layers`, `layers.parts` | Lager, och synk i delar |
| `styles` | `layer.style` och `layer.getStyle` |
| `objects`, `objects.profile`, `objects.pointCloud` | Sträckor, profil och punktmoln |
| `camera` | `camera.get` och `camera.set` |
| `events` | Händelser |
| `format.shp`, `format.geojson`, `format.gpkg` | Filformaten |
| `geometry.point`, `geometry.line`, `geometry.polygon`, `geometry.z` | Geometrierna, och z-värden |
| `terrain` | `terrain.heights` (markhöjden, avsnitt 6) och `sections` i `object.get` (avsnitt 10) |
| `modules.mcp` | `module.list`, `module.describe` och frågor med `to: "module:<id>"` (avsnitt 17) |
| `modules.events` | Händelser från modulerna, med `from: "module:<id>"` och mönstren `module:<id>/…` (avsnitt 14 och 17) |

  Förmågorna `layers.patch`, `geometry.holes` och `geometry.multi` är reserverade. De finns inte i version 1 och ingår aldrig i svaret. `terrain`, `modules.mcp` och `modules.events` är tillägg i version 1. En server utan dem (PoleMate 3.14.1) saknar operationerna och svarar `unknown_op`, eller `recipient_unavailable` på en fråga till en modul. Kontrollera därför förmågan först.
- **`limits`** är taken (avsnitt 15). Klienten ska läsa dem ur svaret och inte hårdkoda dem.
- **`project`** är projektets läge (avsnitt 6, `project.info`). `modulesReady` är `true` när modulerna har startat för projektet. Före det svarar ett modulanrop `busy`, och `project.changed` kommer med `modulesReady: true` när de startat (avsnitt 17).
- **`subscribed`** är de händelser förbindelsen prenumererar på.

`bye` avslutar ordnat: svaret är `{}` och sedan stänger PoleMate förbindelsen. `ping` svarar `{}` och används för att se att förbindelsen lever.

---

## 6. Operationerna

Alla operationer skickas med `"to":"host"`. I exemplen nedan visas bara `op` och `body`. Kuvertet runt är som i avsnitt 4. Ett svar visas som sin `body`.

| `op` | Frågans `body` | Svarets `body` | Skriver |
|------|----------------|----------------|---------|
| `hello` | avsnitt 5 | avsnitt 5 | nej |
| `bye` | `{}` | `{}`, sedan stängs förbindelsen | nej |
| `ping` | `{}` | `{}` | nej |
| `events.subscribe` | `{"events":[…]}` | `{"subscribed":[…]}` | nej |
| `project.info` | `{}` | projektets läge | nej |
| `catalog.voltages` | `{}` | `{"voltages":[…]}` | nej |
| `layer.list` | `{}` | `{"layers":[…]}` | nej |
| `layer.sync` | avsnitt 8 | avsnitt 8 | ja |
| `layer.syncBegin`, `syncPart`, `syncCommit`, `syncAbort` | avsnitt 8 | avsnitt 8 | ja (`syncCommit`) |
| `layer.style` | `{"key","style"}` | `{"key"}` | ja |
| `layer.getStyle` | `{"key"}` | `{"style","explicit"}` | nej |
| `layer.remove` | `{"key"}` | `{"key","removed":true}` | ja |
| `object.list` | `{}` | `{"objects":[…]}` | nej |
| `object.get` | `{"key","crs"?}` | en rad plus beskrivning och punkter | nej |
| `object.sync` | avsnitt 10 | avsnitt 10 | ja |
| `object.remove` | `{"key"}` | `{"key","removed":true}` | ja |
| `object.profile` | `{"key","stepInterval"?,"sideLines"?}` | `{"key","created"}` | ja |
| `object.getProfile` | `{"key","from"?,"to"?,"every"?,"sideLines"?,"crs"?}` | profilen | nej |
| `object.pointCloud` | `{"key","classes"?,"thinGround"?}` | `{"key","queued":true}` | ja |
| `object.clearPointCloud` | `{"key"}` | `{"key"}` | ja |
| `camera.get` | `{"crs"?}` | kamerans läge | nej |
| `camera.set` | avsnitt 11 | kamerans läge | nej |
| `terrain.heights` | `{"points":[…],"crs"?,"sources"?}` | `{"crs","heights","sources"?,"complete"}` | nej |
| `module.list` | `{}` | `{"modules":[…]}` | nej |
| `module.describe` | `{"moduleId"}` | en moduls verktyg med scheman | nej |

Frågor till en modul (`to: "module:<id>"`) är en egen grupp: avsnitt 17.

Ett frågetecken efter ett fältnamn betyder att fältet är valfritt. `null` och ett utelämnat fält är samma sak.

### Vad läget tillåter

| Läge | Vad som gäller |
|------|----------------|
| Inget projekt öppet | Allt utom `hello`, `bye`, `ping`, `events.subscribe`, `project.info`, `catalog.voltages`, `module.list` och `module.describe` ger `no_project`. Det gäller också `terrain.heights` och frågor till en modul. |
| Projektet öppnat med Bara titta | Det som skriver ger `view_only`. Läsning, kameran och `terrain.heights` fungerar. Ett modulverktyg som skriver svarar `view_only` (modulen avgör vilka). |
| Öppning, inläsning eller stängning pågår | Det som skriver ger `busy` med `retryAfterMs` 500. Frågor till en modul ger `busy` på samma sätt. |
| Modulerna har inte startat för projektet (`modulesReady` är `false` i `project.info`) | Frågor till en modul ger `busy` med `retryAfterMs` 500. Vänta på `project.changed` med `modulesReady: true` (avsnitt 17). |
| En annan förbindelse skriver samma nyckel | `busy`. |
| Användaren redigerar samma sträcka eller fil i PoleMate | `busy` med `retryAfterMs` 1000. |
| En sparning pågår | Spärrar ingenting. Det som ändras går med nästa sparning. |

Klienten väntar på `project.changed` (avsnitt 14) i stället för att fråga om och om igen.

### `events.subscribe`

```json
{"events":["layer.*","object.*"]}
```

```json
{"subscribed":["layer.changed","layer.removed","object.changed","object.removed","object.profileReady","object.pointCloudReady"]}
```

`events` krävs och är en lista med mönster, högst 32 per anrop (annars `limit_exceeded`); ett ogiltigt mönster ger `invalid_argument` med pekare till posten. Mönstren LÄGGS TILL dem förbindelsen redan har (från `hello` och tidigare `events.subscribe`); en prenumeration tas aldrig bort under förbindelsen. Svaret listar alla händelser förbindelsen nu prenumererar på. Mönstren beskrivs i avsnitt 14.

### `project.info`

```json
{}
```

```json
{"open":true,"editable":true,"viewOnly":false,"loading":false,"modulesReady":true,"name":"Exempel","epsg":3006}
```

- `open`: ett projekt är öppet.
- `editable`: projektet är öppet för redigering. Då går det att skriva.
- `viewOnly`: projektet är öppnat med Bara titta.
- `loading`: projektet håller på att öppnas eller läsas in.
- `modulesReady`: modulerna har startat för projektet och kan anropas (avsnitt 17). Fältet saknas när inget projekt är öppet.
- `name` är projektets namn (sökvägen visas aldrig) och `epsg` projektets koordinatsystem. De saknas när inget projekt är öppet.

Det här är allt klienten ser av projektet utanför sitt eget.

### `catalog.voltages`

Ger spänningsnivåerna som en sträcka kan ha. Fungerar också utan öppet projekt.

```json
{}
```

```json
{"voltages":[
  {"id":2,"name":"0,4 kV","nominalKv":0.4,"constructionKv":0.4},
  {"id":3,"name":"12 kV","nominalKv":12.0,"constructionKv":12.0}]}
```

Värdena ovan är ett exempel. Hämta listan ur PoleMate. `id` är det som `voltageId` i `object.sync` ska vara.

### `layer.list`

```json
{}
```

```json
{"layers":[
  {"key":"stolpar","name":"Stolpar","geometry":"point","z":false,"format":"shp","crs":3006,
   "fields":[
     {"name":"NR","type":"integer","width":9},
     {"name":"TYP","type":"string","width":32},
     {"name":"HOJD","type":"double","width":12,"decimals":2}],
   "revision":42,"featureCount":99,
   "bbox":[673900.0,6580700.0,674300.0,6581100.0],"styled":true}]}
```

- Listan innehåller bara AppLinks lager. `layer.list` har inga fält i frågan.
- `name` är lagrets namn i PoleMate utan märkningen "(LNK)". Har användaren döpt om lagret är det användarens namn.
- `geometry` är `point`, `line` eller `polygon`. Varje post i `fields` har `name`, `type` och `width`, och `decimals` för ett `double`-fält.
- `crs` och `bbox` är i klientens koordinatsystem: det som angavs med `crs` i `hello`, annars projektets. Frågan har inget eget `crs`. `bbox` är `null` för ett lager utan features.
- `revision` är det klienten skickade vid senaste synken. PoleMate tolkar inte talet. Det finns för att klienten ska kunna se vad som ligger i projektet.
- `styled` säger om lagret har en uttryckligen sparad stil.

### `layer.style`, `layer.getStyle`

Se avsnitt 9 för stildokumentet.

```json
{"key":"stolpar","style":{"pmStyle":1,"kind":"vector","scale":{"min":null,"max":10000},"paint":{}}}
```

```json
{"key":"stolpar"}
```

`layer.getStyle` med `{"key":"stolpar"}` svarar:

```json
{"style":{"pmStyle":1,"kind":"vector","scale":{"min":null,"max":10000},"paint":{"opacity":1.0}},"explicit":true}
```

`layer.style` kräver `key` (text) och `style` (ett objekt, annars `invalid_argument`). Det byter hela stilen, inte delar av den. `layer.getStyle` kräver `key` och svarar med hela stildokumentet, med alla medlemmar ifyllda (`paint` i exemplet ovan är förkortat; svaret har alla medlemmar som avsnitt 9 räknar upp).

`explicit` är `false` när lagret inte har någon sparad stil. Stilen är då den PoleMate härleder ur lagret. Är dokumentet ogiltigt svarar servern `invalid_style` med en text om vad som är fel, och ingenting ändras.

### `layer.remove`

```json
{"key":"stolpar"}
```

```json
{"key":"stolpar","removed":true}
```

Tar bort lagret, dess plats i lagerträdet och dess stil. Filerna tas bort vid nästa lyckade Spara. En synk av samma nyckel efteråt skapar lagret igen.

### `object.list`

```json
{}
```

```json
{"objects":[
  {"key":"ledning-12","kind":"overheadLine","title":"L12 Norrby","voltageId":3,"corridorWidth":24.0,
   "length":273.7,"bbox":[674000.0,6580800.0,674250.5,6580910.2],"revision":7,
   "profile":{"present":true,"stepInterval":1.0,"sideLines":[2.0,5.0]},"pointCloud":false}]}
```

- `object.list` har inga fält i frågan. Koordinaterna i svaret är i klientens koordinatsystem (`hello`, annars projektets).
- `kind` är `overheadLine` eller `cableRoute`. `voltageId` är 0 för en sträcka utan spänningsnivå.
- `length` är sträckans längd i meter.
- `profile.present` säger om sträckan har en profil. `stepInterval` är `null` och `sideLines` en tom lista när profil saknas.
- `pointCloud` säger om sträckan har ett punktmoln (skuggningen).

### `object.get`

```json
{"key":"ledning-12","crs":3006}
```

`key` krävs, `crs` är valfritt (förval enligt avsnitt 7). Svaret är samma rad som i listan plus `description`, `crs` (det som används) och `points`:

```json
{"key":"ledning-12","kind":"overheadLine","title":"L12 Norrby","voltageId":3,"corridorWidth":24.0,
 "length":273.7,"bbox":[674000.0,6580800.0,674250.5,6580910.2],"revision":7,
 "profile":{"present":false,"stepInterval":null,"sideLines":[]},"pointCloud":false,
 "description":"","crs":3006,
 "points":[[674000.0,6580800.0],[674250.5,6580910.2]],
 "sections":[0.0,273.7]}
```

Har sträckan höjd skrivs varje punkt med tre tal.

`sections` har ett tal per punkt, i samma ordning som `points`: sträckans horisontella 2D-längd i meter från första punkten till punkten, mätt i projektets koordinatsystem. Det är samma mått som profilens sektion (avsnitt 10, `object.getProfile`), så klienten kan para ihop sina punkter med profilens rader utan att räkna själv. Längden i ett annat system än projektets ger en annan sektion. Första talet är alltid 0. Fältet finns när förmågan `terrain` finns.

### `object.remove`, `object.clearPointCloud`

```json
{"key":"ledning-12"}
```

`object.remove` svarar `{"key":"ledning-12","removed":true}`. Profilen och punktmolnet tas bort tillsammans med sträckan. `object.clearPointCloud` svarar `{"key":"ledning-12"}` och tar bara bort punktmolnet.

### `object.sync`, `object.profile`, `object.getProfile`, `object.pointCloud`

Se avsnitt 10.

### `camera.get`, `camera.set`

Se avsnitt 11.

### `layer.sync`, `layer.syncBegin` med flera

Se avsnitt 8.

### `terrain.heights`

Ger markhöjden i positioner. Kräver ett öppet projekt (`no_project`), skriver ingenting och går också när projektet är öppnat med Bara titta.

```json
{"points":[[674032.1,6580822.4],[674300.0,6580900.0]],"crs":3006,"sources":true}
```

```json
{"crs":3006,"heights":[41.234,null],"sources":["dem",null],"complete":true}
```

| Fält i frågan | Krav |
|---------------|------|
| `points` | Krävs. Minst 1 och högst `maxHeightPoints` (100 000) positioner `[x, y]`. Ett tredje tal i en position läses men används inte. Talen ska vara ändliga och inom ±1e8. Fler punkter ger `limit_exceeded`. |
| `crs` | Heltal, valfritt. EPSG för punkterna, annars förval enligt avsnitt 7. Ett system som inte stöds ger `crs_unsupported`, en omräkning som misslyckas `transform_failed`. |
| `sources` | Sant eller falskt, förval `false`. `true` ger också slaget av höjdmodell per punkt. |

- **`heights`** har ett värde per punkt i samma ordning, i meter, avrundat till millimeter. Höjden är den som kartan själv använder: den översta synliga höjdmodellen (DEM eller TIN) i lagerträdet som har en höjd i punkten svarar. En avkryssad höjdmodell svarar aldrig.
- **`null`** betyder att ingen synlig höjdmodell har någon höjd i punkten, eller att den modell som skulle ha svarat inte är inläst än (se `complete`).
- **`sources`** finns bara när frågan bad om den. Den har ett värde per punkt: `"dem"`, `"tin"` eller `null` där höjden saknas. Svaret säger aldrig vilket lager det var.
- **`complete`** är `false` när en synlig höjdmodell ännu läses in. Då kan ett `null` betyda "inte inläst än" i stället för "ingen höjd". PoleMate skickar ingen händelse när inläsningen är klar: klienten får fråga om senare. En höjdmodell vars fil saknas eller inte gick att läsa väntas inte på. Är `complete` `true` betyder `null` att höjd saknas.
- **Koordinaterna** räknas om som annars (avsnitt 7), och `crs` i svaret är det som användes. Höjden räknas inte om.

### `module.list`

Listar de moduler klienten kan anropa. Fungerar också utan öppet projekt.

```json
{}
```

```json
{"modules":[
  {"moduleId":"com.example.module","name":"Exempelmodul","version":"1.4.0",
   "tools":["applink.catalog","applink.state"]}]}
```

- Listan har bara moduler som är laddade och för vilka användaren har licens, och bara verktyg vars namn börjar med `applink.`.
- `moduleId` är det som `to: "module:<id>"` ska ha. `tools` är verktygens namn, som `op` i en fråga till modulen.
- Att en modul finns i listan betyder inte att den kan anropas just nu: den svarar `busy` tills `modulesReady` är `true`.

### `module.describe`

Ger en moduls verktyg med scheman. Fungerar också utan öppet projekt.

```json
{"moduleId":"com.example.module"}
```

```json
{"moduleId":"com.example.module","name":"Exempelmodul","version":"1.4.0",
 "tools":[
   {"name":"applink.state","description":"Revisionen per sträcka.",
    "inputSchema":{"type":"object","properties":{"objectKey":{"type":"string"}}}}]}
```

- `description` är verktygets beskrivning och `inputSchema` dess argument som ett JSON Schema. Det är `null` när modulen inte lämnat något läsbart schema.
- Schemat är skrivet för klienten: en sträcka pekas ut med `objectKey` (avsnitt 17).
- Svaret bär inte modulens bruksanvisning. Hur verktygen används står i modulens egen manual.
- `moduleId` krävs (text). En modul som inte är laddad eller inte har några verktyg för AppLink ger `recipient_unavailable`. En laddad modul som användaren saknar licens för står inte i `module.list` och ger `license_missing`.

---

## 7. Koordinatsystemen

- Klienten anger **sitt eget EPSG-nummer** med `crs` i `hello`. Det är förvalet för alla koordinater i frågor och svar. En fråga som har ett eget `crs` (`layer.sync` och `layer.syncBegin`, `object.sync`, `object.get`, `object.getProfile`, `camera.get`, `camera.set`) överstyr det för just den frågan. `layer.list` och `object.list` har inget eget `crs` och svarar i förvalet. Ett lagers koordinater i `layer.sync` och svaret på synken är i lagrets `crs`. Utan `crs` i `hello` är förvalet projektets koordinatsystem (`project.epsg`), och det kan skilja mellan projekt — ange därför `crs` i `hello`.
- **Alla svar kommer i klientens EPSG:** lådor, punkter, kamerans mitt, profilens koordinater.
- PoleMate räknar om till projektets koordinatsystem och tillbaka. Projektets EPSG står i `project.info`. Filen skrivs i projektets koordinatsystem.
- Koordinaterna är `x, y` (och valfritt `z`). För WGS 84 (4326) är `x` longitud och `y` latitud, i grader.
- Stödda koordinatsystem: SWEREF 99 (3006, och de lokala zonerna 3007–3018), RT 90 (3019–3024) och WGS 84 (4326). Web Mercator (3857) godtas som klientens system men inte norr eller söder om ±85,0511°. Ett system som inte stöds ger `crs_unsupported`.
- **En omräkning som misslyckas är alltid ett fel, `transform_failed`.** PoleMate skriver aldrig råkoordinater. Det som inte gick att räkna om har inte skrivits.
- Koordinaterna ska vara ändliga tal inom ±1e8.
- Höjden (`z`) räknas inte om, åt något håll: en position skickas och kommer tillbaka med samma `z`. Det gäller också `terrain.heights`, som ger höjden i projektets höjdsystem för punkter som räknats om till projektets koordinatsystem.
- Längder och avstånd (ledningsgata, stegintervall, sidolinjer, `length`) är i meter oavsett koordinatsystem.

---

## 8. Lagrens synk

### Upsert

`layer.sync` skapar lagret om det saknas och ersätter hela innehållet om det finns. Klienten skickar alltid det lager den vill ha, inte ändringar. Det som inte är med är borta.

- Saknas lagret skapas det: filen, lagerposten, platsen i mappen AppLink, stilen och ägarskapet.
- Finns det skrivs filen om i sin helhet, på plats och direkt, också när schemat eller geometrin ändras.
- Byts formatet får lagret en ny fil (en annan ändelse). Den förra tas bort vid nästa lyckade Spara.
- Namnet byts bara om användaren inte har döpt om lagret.
- `revision` sparas och visas i `layer.list` men tolkas inte.
- `style` prövas **före** skrivningen, mot det nya schemat. En ogiltig stil lämnar ingen halv synk. Ger stilen fel svarar servern `invalid_style` och lagret är oförändrat. Utelämnas `style` får ett nytt lager den stil PoleMate härleder, och ett befintligt lager behåller sin stil.
- Högst `maxLayers` (50) lager kan skapas av AppLink i ett projekt. Ett nytt lager utöver det ger `limit_exceeded` med `details` `{"limit":"maxLayers","max":50,"actual":51}`. En synk av ett lager som redan finns räknas inte.
- Pågår redan en synk av samma nyckel svarar servern `busy` (`retryAfterMs` 500).
- Skrivningen är allt eller inget. Misslyckas den (till exempel för att ett annat program håller filen öppen) svarar servern `write_failed` och originalfilen är orörd.

### Nyckeln och filnamnet

`key` följer `[a-z0-9][a-z0-9_-]{0,47}`. Den får inte vara ett reserverat namn i Windows: `con`, `prn`, `aux`, `nul`, `com1` till `com9`, `lpt1` till `lpt9`, också med en ändelse. Filen blir `applink/<nyckel>.<ändelse>` i projektets katalog, med `shp`, `geojson` eller `gpkg`. Sökvägen byggs bara av nyckeln. Klienten kan aldrig ange en sökväg.

### Frågan

```json
{"key":"stolpar","name":"Stolpar","geometry":"point","z":false,"format":"shp","crs":3006,
 "fields":[
   {"name":"NR","type":"integer","width":9},
   {"name":"TYP","type":"string","width":32},
   {"name":"HOJD","type":"double","width":12,"decimals":2}],
 "revision":42,
 "style":{"pmStyle":1,"kind":"vector","scale":{"min":null,"max":10000},"paint":{"opacity":1.0}},
 "features":[
   {"id":"S1","geometry":{"type":"Point","coordinates":[674032.1,6580822.4]},
    "attributes":{"NR":1,"TYP":"Bärstolpe","HOJD":12.0}},
   {"id":"S2","geometry":{"type":"Point","coordinates":[674055.7,6580840.9]},
    "attributes":{"NR":2,"TYP":"Hörnstolpe","HOJD":11.5}}]}
```

| Fält | Krav |
|------|------|
| `key` | Text, krävs. Se ovan. |
| `name` | Text. Lagrets namn, 1–128 byte UTF-8, inga styrtecken. Saknas det används nyckeln. Tom text ger `invalid_argument`. |
| `geometry` | Text, krävs. `point`, `line` eller `polygon`. Ett lager har en geometrityp. |
| `z` | Sant eller falskt. `true` om geometrin har höjd. Då ska varje position ha tre tal. Förval `false`. |
| `format` | Text. `shp` (förval), `geojson` eller `gpkg`. |
| `crs` | Heltal. Klientens EPSG för det här lagret. Överstyr `hello`. Förval: `hello`, annars projektets. |
| `fields` | Lista med fältbeskrivningar (se Fälten). Förval: inga. |
| `revision` | Heltal, 0 eller mer. Klientens egen räknare. Förval 0. |
| `style` | Objekt: ett stildokument (avsnitt 9). Valfritt. |
| `features` | Lista, krävs i `layer.sync` (inte i `layer.syncBegin`). Alla features som lagret ska ha. Varje feature har `id` (text) och `geometry` (objekt), och valfritt `attributes` (objekt). |

### Geometrin

Geometrin är en GeoJSON-geometri.

Ett objekt med `type` (`Point`, `LineString` eller `Polygon`) och `coordinates`. En position är `[x, y]` eller `[x, y, z]`, med tal.

- `Point`: en position, `[x, y]`.
- `LineString`: en lista med minst 2 positioner.
- `Polygon`: en lista med **en** ring, och ringen är en lista med minst 3 hörn (räknat utan den avslutande punkten). Ringen får vara sluten (sista punkten lika med den första, den tas bort) eller öppen. **Hål stöds inte** och ger `invalid_argument` med pekare till ringlistan. Multigeometrier och samlingar stöds inte. En flerdelad geometri skickas som flera features med olika `id`.
- `z: true` kräver tre tal i varje position. Alla positioner i en geometri ska ha lika många tal. Mer än 100 000 hörn per feature, eller 5 000 000 per lager, ger `limit_exceeded`.
- En geometri vars typ inte stämmer med lagrets `geometry` ger `invalid_argument`.

### Fälten

```json
{"name":"HOJD","type":"double","width":12,"decimals":2}
```

| Typ | Bredd | Anmärkning |
|-----|-------|------------|
| `string` | 1–254 (förval 80) | Bredden räknas i byte UTF-8. |
| `integer` | 1–9 i shapefil, 1–18 i GeoJSON och GeoPackage (förval 9) | Heltal har bredd högst 9 i en shapefil, annars läses de som decimaltal. |
| `double` | 1–24 (förval 18) | `decimals` 0–15 (förval 6, men högst bredd − 2; gäller bara `double`). Tecken och decimalpunkt räknas i bredden. |

Ett fält är ett objekt med `name` (text, krävs), `type` (`string`, `integer` eller `double`, krävs), `width` (heltal, valfritt) och `decimals` (heltal, valfritt). En utelämnad `width` ger förvalet i tabellen.

- Fältnamn i **shapefil** har 1–10 byte och följer `[A-Za-z][A-Za-z0-9_]*`. I **GeoJSON** och **GeoPackage** har de 1–64 byte UTF-8 utan styrtecken.
- Namnen är unika utan hänsyn till skiftläge (ASCII).
- **`AL_ID` är reserverat** i alla format. I GeoPackage är också `fid` och `geom` reserverade.
- Högst 64 fält.

`AL_ID` är fältet där PoleMate lagrar klientens feature-id i filen. Det finns i filen och syns i attributtabellen, men klienten definierar det aldrig själv. Med det kan PoleMate jämföra förra och nya innehållet också efter en omstart, utan att något annat behöver sparas.

### Attributen

- `attributes` är ett objekt med fältnamn som nycklar. Ett fält som inte finns i `fields` ger `invalid_argument`. Ett värde är text, ett tal eller `null`; sant/falskt, listor och objekt ger `invalid_argument`.
- JSON-typen ska stämma med fältet: text för `string`, ett **heltal** för `integer` (`12`, inte `12.0` eller `1e1`: ett tal skrivet med decimalpunkt eller exponent är ett decimaltal), ett tal för `double` (ett heltal duger).
- `null` eller ett utelämnat fält betyder NULL.
- En text ska rymmas i fältets bredd i byte, vara giltig UTF-8 och sakna NUL. Ett heltals siffror (med minustecken) ska rymmas i bredden. Ett decimaltal, skrivet med fältets antal decimaler, ska rymmas i bredden.

### Feature-id

`id` är text på 1–64 byte, utan styrtecken, och unik i lagret. Id:t är klientens stabila namn på featuren. PoleMate jämför nya och gamla features med det.

### Svaret

```json
{"key":"stolpar","created":false,"revision":42,
 "counts":{"added":1,"changed":2,"removed":1,"unchanged":96,"total":99},
 "changedBbox":[674010.0,6580800.0,674060.0,6580850.0],
 "bbox":[673900.0,6580700.0,674300.0,6581100.0]}
```

- `counts` räknar mot lagrets förra innehåll: tillagda, ändrade, borttagna och oförändrade features, och totalen i det nya lagret.
- En **ändrad geometri** är en skillnad över 1e-6 m i någon koordinat, eller ändrad typ, ändrat antal hörn eller ändrat z. Ett ändrat attribut räknas också som ändring.
- Saknar den förra filen `AL_ID` (till exempel en fil från ett annat schema) räknas allt som borttaget och nytt.
- `changedBbox` är lådan runt det som ändrats: den gamla geometrin för det som ändrats eller tagits bort och den nya för det som ändrats eller lagts till. Den är `null` när inget ändrats. Vid en första synk är allt tillagt, så lådan är hela lagret. Den är i lagrets `crs` och passar direkt i `camera.set` (`fit.bbox`), om `camera.set` får samma `crs`.
- `bbox` är lådan runt hela lagret, i lagrets `crs`, eller `null` för ett lager utan features.
- `revision` är det klienten skickade.
- `created` är `true` när lagret skapades av den här synken.

### Synk i delar

Ett stort lager skickas i delar. Ett meddelande får vara högst 4 MiB, och `glaze_ipc` stänger förbindelsen om det blir större. Klienten ska därför dela upp lagret i delar där varje del högst är **1 MiB kodad JSON-text** (räknat på texten som skickas, i byte UTF-8, inte på antalet features). Räkna storleken på varje feature när den är kodad, lägg ihop dem till en del tills nästa inte ryms, och lämna ett par hundra byte åt kuvertet och `syncId` runt delen. Ett lager som i sin helhet ryms i 1 MiB kodad JSON kan skickas som en enda `layer.sync`.

| Steg | `op` | Frågans `body` | Svarets `body` |
|------|------|----------------|----------------|
| 1 | `layer.syncBegin` | som `layer.sync`, utan `features` | `{"syncId"}` |
| 2 | `layer.syncPart` | `{"syncId","features"}` | `{"received"}` |
| 3 | `layer.syncCommit` | `{"syncId"}` | som `layer.sync` |
| – | `layer.syncAbort` | `{"syncId"}` | `{}` |

```json
{"key":"stolpar","name":"Stolpar","geometry":"point","z":false,"format":"shp","crs":3006,
 "fields":[{"name":"NR","type":"integer","width":9},{"name":"TYP","type":"string","width":32}],
 "revision":43}
```

`layer.syncBegin` svarar:

```json
{"syncId":"a1b2c3d4e5f60718293a4b5c6d7e8f90"}
```

`layer.syncPart`:

```json
{"syncId":"a1b2c3d4e5f60718293a4b5c6d7e8f90","features":[
  {"id":"S1","geometry":{"type":"Point","coordinates":[674032.1,6580822.4]},"attributes":{"NR":1,"TYP":"Bärstolpe"}},
  {"id":"S2","geometry":{"type":"Point","coordinates":[674055.7,6580840.9]},"attributes":{"NR":2,"TYP":"Hörnstolpe"}}]}
```

```json
{"received":2}
```

`received` är antalet features mottagna hittills. `layer.syncCommit` och `layer.syncAbort` tar `{"syncId":"a1b2c3d4e5f60718293a4b5c6d7e8f90"}`.

Reglerna:

- En förbindelse har högst **en** pågående synk i delar. En andra `layer.syncBegin` ger `invalid_state`.
- Huvudet (`syncBegin`) prövas direkt: nyckel, namn, `crs`, `revision` och fält. Stilen prövas först vid `layer.syncCommit` och ger då `invalid_style`. Varje del prövas mot huvudets schema när den kommer. En del med fel ger felsvar men avbryter inte synken. Klienten kan skicka en rättad del.
- Taken räknas över alla delar tillsammans: antal features, hörn per lager och unika `id`. Samma `id` i två delar ger `invalid_argument`. En del får högst `maxFeatures` features, men taket gäller summan.
- Ingenting skrivs före `layer.syncCommit`. Det är då skrivningen sker, och då svarar servern med räkningen. `layer.syncCommit` ger också `view_only`, `busy` och `limit_exceeded` (`maxLayers`) som `layer.sync`. `layer.syncBegin`, `layer.syncPart` och `layer.syncAbort` skriver ingenting och går också när projektet är öppnat med Bara titta.
- **Synken avbryts efter 60 sekunder** (`stagingIdleMs`) utan en ny del, och när förbindelsen stängs eller projektet stängs. Ett okänt, avbrutet eller avslutat `syncId` ger `unknown_sync`. Klienten börjar då om med `layer.syncBegin`.
- Pågår en skrivning på samma nyckel från en annan förbindelse svarar `layer.syncCommit` `busy`.
- Efter ett fel i en del, eller ett `busy` eller `view_only` på `layer.syncCommit`, står synken kvar: klienten kan skicka en rättad del, försöka `layer.syncCommit` igen eller avbryta med `layer.syncAbort`. Ger klienten upp ska den skicka `layer.syncAbort`, annars hindrar den förbindelsens nästa `layer.syncBegin` i upp till 60 sekunder. När `layer.syncCommit` väl har tagit ut delarna är synken avslutad, också om skrivningen sedan misslyckas (`write_failed`, `invalid_style`, `limit_exceeded`); klienten börjar då om med `layer.syncBegin`.

### Stäng utan att spara och Spara som nytt projekt

PoleMate sparar projektet först när användaren väljer Spara (eller vid autosparning). AppLinks poster hör till projektet och följer samma regler.

- **Stäng utan att spara:** användaren stänger projektet och väljer att inte spara. Då rullas projektets ändringar tillbaka: lagerposter, registret över klientens nycklar och sträckor som skapats sedan senaste Spara. Vektorfilerna ligger kvar på disken. Nästa synk av samma nyckel har samma filnamn och läker det. En sträcka som skapats efter senaste Spara försvinner. Klienten synkar den igen. **Klienten ska därför efter `project.changed` (projektet öppet igen) jämföra `layer.list` och `object.list` med sin egen bild och synka om det som saknas.** Talet `revision` i listan är en undre gräns för vad som finns i projektet.
- **Spara som nytt projekt:** registret följer med till det nya projektet. Lagrets sökväg pekar först på den gamla katalogen. Nästa synk skriver en ny fil i det nya projektets katalog; den gamla projektets fil rörs aldrig.
- **Krasch:** som annan vektorredigering är filen då nyare än projektet. Nästa synk läker det.
- `project.saved` kommer när registret och revisionerna ligger i projektfilen.

---

## 9. Stildokumentet

Stilen är samma dokument som projektet lagrar för ett vektorlager. Det skickas som ett JSON-objekt i `style` (i `layer.sync` och `layer.syncBegin`) eller i `layer.style`.

```text
{"pmStyle":1,"kind":"vector","scale":{"min":null,"max":10000},"paint":{<utseendet>}}
```

| Medlem | Betyder |
|--------|---------|
| `pmStyle` | Dokumentversionen. Ska vara `1`. |
| `kind` | Ska vara `"vector"`. |
| `scale` | Skalintervallet. `{"min":N|null,"max":N|null}`. |
| `paint` | Utseendet. Alla medlemmar är valfria. En saknad medlem får sitt förval. |

**Skalintervallet** anges som nämnare N i 1:N. `min` är **närgränsen**: lagret syns inte när man zoomat in förbi 1:min. `max` är **fjärrgränsen**: lagret syns inte utzoomat förbi 1:max. `null` betyder obegränsat åt det hållet. Båda ska vara ändliga och större än noll, och `min` ska vara högst `max`. Utan `scale` är intervallet obegränsat.

**`paint`** har fyra delar:

| Medlem | Betyder |
|--------|---------|
| `opacity` | Lagrets opacitet, 0 till 1. Förval 1. |
| `base` | Grundutseendet: `point`, `line` och `polygonFill`. Alla geometrislag finns med, så att ett lager kan blanda. |
| `attribute` | Stil efter fält (se nedan): `mode`, `expression`, `categories`, `classes`, `ramp` och `fallback`. |
| `label` | Etiketten: `enabled` (förval `false`), `expression` (förval tomt), `placement` (`auto` förval, `point`, `line` eller `polygon`) och `collide` (förval `false`). |

`opacity` är ett tal 0 till 1. En medlem som har fel JSON-typ, eller ett värde som inte finns i tabellerna nedan, ger `invalid_style`. Okända medlemmar ignoreras.

`attribute` har dessa medlemmar:

| Medlem | Betyder |
|--------|---------|
| `mode` | `single` (förval), `categorized` eller `graduated`. |
| `expression` | Uttrycket som ger värdet per feature, till exempel `"TYP"` (ett fältnamn inom citationstecken). Krävs (får inte vara tomt) när `mode` inte är `single`. |
| `categories` | Lista för `categorized`. Varje post har `value` (se nedan), `legend` (text, förval tom) och `paint` (ett utseende). |
| `classes` | Lista för `graduated`. Varje post har `lower` och `upper` (tal, båda krävs), `legend` och `paint`. |
| `ramp` | Valfri lista med färgstopp `{"position":0..1,"color":"#RRGGBB"}` som kategorierna eller klasserna färgades med. Klienten kan lämna den tom. |
| `fallback` | Utseendet för det som inte matchar: texten `"base"` (förval, grundutseendet) eller ett eget utseende med `point`, `line` och `polygonFill`. |

En kategoris `value` är ett objekt `{"type":T,"value":V}` där `T` är `string` (V text), `int` (V heltal), `double` (V tal, eller texten `"nan"`, `"inf"`, `"-inf"`), `bool` (V sant eller falskt) eller `null` (då utan `value`). Ett utseende (`paint` i en kategori eller klass, och `fallback`) är ett objekt med `point`, `line` och `polygonFill` som utseendet ovan.

Kontrollerna före en stil sparas, som alla ger `invalid_style`:

- `opacity` 0–1. Skalintervallet som ovan.
- `point.symbol` får inte vara tom, `point.size` är ett tal över 0 (högst 100 000), `point.outline.widthRatio` 0–1.
- `line.widthMm` 0–1000. `line.dash` har ett jämnt antal tal, alla över 0. `line.dashOffsetMm` är ett ändligt tal.
- För `graduated`: varje klass har `lower` ≤ `upper` (lika bara om det är den enda klassen), klasserna ligger i stigande ordning utan överlapp (`lower` är minst föregående `upper`) och alla gränser är ändliga. Rampens lägen är 0–1.
- Uttrycken parsas: `expression` när `mode` inte är `single`, och etikettens `expression` när etiketten är påslagen och uttrycket inte är tomt. Ett uttryck som nämner ett fält lagret saknar ger också `invalid_style`.

Utseendet (`point`, `line`, `polygonFill`) har dessa medlemmar:

| Medlem | Betyder |
|--------|---------|
| `point.symbol` | `builtin:circle` (förval), `builtin:square`, `builtin:triangle_up`, `builtin:triangle_down`, `builtin:diamond`, `builtin:plus`, `builtin:cross`, `builtin:star` eller `builtin:hexagon` |
| `point.size` | Storleken. Förval 1. |
| `point.unit` | `mm` (millimeter på skärmen, förval) eller `m` (meter i världen) |
| `point.fill` | Fyllningens färg |
| `point.outline` | `{"color","widthRatio"}`, eller `null` för ingen kontur. `widthRatio` är konturens andel av symbolens storlek. |
| `line.color`, `line.widthMm` | Linjens färg och bredd i mm. Linjen är också ytans kontur. |
| `line.dash`, `line.dashOffsetMm` | Streckning: en lista i mm på, av, på, av. Tom lista är heldragen. |
| `polygonFill.enabled`, `polygonFill.color` | Om ytan fylls, och med vilken färg |

**Färger** skrivs som text: `#RRGGBB` eller `#RRGGBBAA` (hexadecimala siffror, alfa sist; utan alfa är färgen ogenomskinlig).

**En saknad medlem får sitt förval, inte grundutseendets värde.** En kategori som bara har `point.fill` får därför symbolens förvalda storlek. Skriv ut hela `point`, `line` och `polygonFill` för varje utseende du vill ha.

Ett stildokument som inte går att avkoda ger `invalid_style` med en svensk text. Uttryck (kategorier och etikett) prövas mot lagrets fält. Ett fält som inte finns i lagret ger också `invalid_style`.

### Exempel 1: enkel stil

Punktlager, röda cirklar med svart kontur, alltid synliga.

```json
{
  "pmStyle": 1,
  "kind": "vector",
  "scale": {"min": null, "max": null},
  "paint": {
    "opacity": 1.0,
    "base": {
      "point": {
        "symbol": "builtin:circle",
        "size": 2.5,
        "unit": "mm",
        "fill": "#E04030",
        "outline": {"color": "#000000", "widthRatio": 0.1}
      },
      "line": {"color": "#E04030", "widthMm": 0.5, "dash": [], "dashOffsetMm": 0.0},
      "polygonFill": {"enabled": true, "color": "#E0403060"}
    },
    "attribute": {
      "mode": "single",
      "expression": "",
      "categories": [],
      "classes": [],
      "ramp": [],
      "fallback": "base"
    },
    "label": {"enabled": false, "expression": "", "placement": "auto", "collide": false}
  }
}
```

### Exempel 2: kategorier efter ett fält

Stolparna färgas efter fältet `TYP`. `expression` är ett uttryck, och ett rent fält skrivs som `"TYP"` med citationstecken runt fältnamnet. Kategorins `value` har en typ: `string`, `int`, `double`, `bool` eller `null`. Typen ska stämma med fältet. Texten `"1"` och talet 1 är olika kategorier. `fallback` är utseendet för det som inte matchar någon kategori, eller `"base"` för grundutseendet.

```json
{
  "pmStyle": 1,
  "kind": "vector",
  "scale": {"min": null, "max": null},
  "paint": {
    "opacity": 1.0,
    "base": {
      "point": {"symbol": "builtin:circle", "size": 2.0, "unit": "mm", "fill": "#808080", "outline": null},
      "line": {"color": "#808080", "widthMm": 0.4, "dash": [], "dashOffsetMm": 0.0},
      "polygonFill": {"enabled": false, "color": "#80808080"}
    },
    "attribute": {
      "mode": "categorized",
      "expression": "\"TYP\"",
      "categories": [
        {
          "value": {"type": "string", "value": "Bärstolpe"},
          "legend": "Bärstolpe",
          "paint": {
            "point": {"symbol": "builtin:circle", "size": 2.5, "unit": "mm", "fill": "#2060C0", "outline": null},
            "line": {"color": "#2060C0", "widthMm": 0.4, "dash": [], "dashOffsetMm": 0.0},
            "polygonFill": {"enabled": false, "color": "#2060C080"}
          }
        },
        {
          "value": {"type": "string", "value": "Hörnstolpe"},
          "legend": "Hörnstolpe",
          "paint": {
            "point": {"symbol": "builtin:square", "size": 3.0, "unit": "mm", "fill": "#D02020", "outline": null},
            "line": {"color": "#D02020", "widthMm": 0.4, "dash": [], "dashOffsetMm": 0.0},
            "polygonFill": {"enabled": false, "color": "#D0202080"}
          }
        }
      ],
      "classes": [],
      "ramp": [],
      "fallback": "base"
    },
    "label": {"enabled": false, "expression": "", "placement": "auto", "collide": false}
  }
}
```

`mode: "graduated"` fungerar på samma sätt för ett talfält, med `classes` i stället för `categories`. Varje klass har `lower`, `upper`, `legend` och `paint`. Klassen är halvöppen, `[lower, upper)`, och den sista klassen tar också `upper`. Gränserna ska vara ändliga och stigande.

### Exempel 3: etikett efter uttryck

Etiketten visar typ och nummer. Uttrycket använder PoleMates uttrycksspråk: fältnamn inom citationstecken, text inom apostrofer, och funktioner som `concat`, `||` och `CASE`. `collide: true` döljer etiketter som krockar. Etikettens textstorlek och skalgränsen är PoleMates inställning (Inställningar → Text, förvalet gömmer etiketterna ovanför 1:5000), inte stilens.

```json
{
  "pmStyle": 1,
  "kind": "vector",
  "scale": {"min": null, "max": null},
  "paint": {
    "opacity": 1.0,
    "base": {
      "point": {"symbol": "builtin:triangle_up", "size": 2.5, "unit": "mm", "fill": "#208040", "outline": {"color": "#000000", "widthRatio": 0.1}},
      "line": {"color": "#208040", "widthMm": 0.4, "dash": [], "dashOffsetMm": 0.0},
      "polygonFill": {"enabled": false, "color": "#20804080"}
    },
    "attribute": {"mode": "single", "expression": "", "categories": [], "classes": [], "ramp": [], "fallback": "base"},
    "label": {
      "enabled": true,
      "expression": "concat(\"TYP\", ' ', \"NR\")",
      "placement": "point",
      "collide": true
    }
  }
}
```

Ett uttryck som inte går att tolka, eller som nämner ett fält som lagret saknar, ger `invalid_style`.

### Exempel 4: skalintervall

Linjelager med streckad linje som bara syns mellan 1:500 och 1:10 000.

```json
{
  "pmStyle": 1,
  "kind": "vector",
  "scale": {"min": 500, "max": 10000},
  "paint": {
    "opacity": 0.8,
    "base": {
      "point": {"symbol": "builtin:circle", "size": 1.0, "unit": "mm", "fill": "#0050A0", "outline": null},
      "line": {"color": "#0050A0", "widthMm": 0.6, "dash": [4.0, 2.0], "dashOffsetMm": 0.0},
      "polygonFill": {"enabled": false, "color": "#0050A080"}
    },
    "attribute": {"mode": "single", "expression": "", "categories": [], "classes": [], "ramp": [], "fallback": "base"},
    "label": {"enabled": false, "expression": "", "placement": "auto", "collide": false}
  }
}
```

---

## 10. Sträckorna

En sträcka är en luftledning eller ett kabelstråk. Klienten skapar och ändrar den med `object.sync`, som är en upsert på `key` på samma sätt som lagrens synk.

### `object.sync`

```json
{"key":"ledning-12","kind":"overheadLine","title":"L12 Norrby","description":"",
 "voltageId":3,"corridorWidth":24.0,"crs":3006,
 "points":[[674000.0,6580800.0],[674120.0,6580850.0],[674250.5,6580910.2]],
 "revision":7,"updateProfile":true}
```

| Fält | Krav |
|------|------|
| `key` | Text, krävs. `[a-z0-9][a-z0-9_-]{0,47}`. En sträckas nyckel blir aldrig ett filnamn, så inga namn är reserverade. |
| `kind` | Text, krävs. `overheadLine` (luftledning) eller `cableRoute` (kabelstråk). Inga andra typer finns. På en befintlig sträcka byter `kind` typen. |
| `title` | Text, krävs, högst 128 byte UTF-8, får vara tom. Inga styrtecken. |
| `description` | Text, valfri, högst 1000 byte UTF-8. Radbrytning och tabb tillåten, övriga styrtecken inte. Förval tom. |
| `voltageId` | Heltal. Ett id ur `catalog.voltages`, eller 0 för ingen spänningsnivå (förval). Ett id som inte finns ger `invalid_argument` med pekare `/body/voltageId`. |
| `corridorWidth` | Tal. Ledningsgatans bredd i meter, 0–500. Förval 0. |
| `crs` | Heltal. Klientens EPSG för punkterna. Överstyr `hello`. |
| `points` | Lista, krävs. Minst 2 och högst `maxObjectPoints` (100 000) positioner. Alla positioner har lika många tal: `[x,y]` eller `[x,y,z]`. |
| `revision` | Heltal, 0 eller mer. Klientens egen räknare. Förval 0. |
| `updateProfile` | Sant eller falskt. `true` bygger om profilen vid ändrad geometri. Förval `false`. |

Övriga egenskaper hos en sträcka skickas inte i version 1. En ändrad sträcka får titel, beskrivning, spänningsnivå, ledningsgata och punkter ur frågan, så skicka alltid alla fälten. Titeln byts bara om användaren inte har döpt om sträckan i PoleMate, på samma sätt som lagrens namn.

Svaret:

```json
{"key":"ledning-12","created":true,"revision":7,
 "bbox":[674000.0,6580800.0,674250.5,6580910.2],"profileStale":false}
```

- `created` är `true` när sträckan skapades.
- `bbox` är lådan runt sträckan, i klientens EPSG.
- Sträckan hamnar först i mappen AppLink i lagerträdet.
- En ändrad sträcka behåller sin plats, profil och sitt punktmoln, om inte annat sägs nedan.

### Profil och `profileStale`

Har sträckan en profil och ändras geometrin är profilen inte längre rätt. Svaret säger då **`"profileStale":true`**. Klienten väljer:

- skicka `updateProfile: true` i samma `object.sync`. Profilen byggs då om med de parametrar den har, eller
- anropa `object.profile` senare.

Profilen byggs i bakgrunden. När den är klar kommer händelsen `object.profileReady`.

### `object.profile`

Skapar sträckans profil när sträckan saknar en, annars byggs den om.

```json
{"key":"ledning-12","stepInterval":1.0,"sideLines":[2.0,5.0]}
```

```json
{"key":"ledning-12","created":true}
```

| Fält | Gräns |
|------|-------|
| `key` | Text, krävs. |
| `stepInterval` | Tal, 0,1–10 m. Det största avståndet mellan profilens punkter längs sträckan. |
| `sideLines` | Lista med tal, högst 16 avstånd, vart och ett 0,1–100 m. Sidolinjer ligger på avståndet från mittlinjen. Tom lista ger en profil utan sidolinjer. Avstånden sorteras stigande och dubbletter inom 5 mm slås ihop. |

Ett utelämnat `stepInterval` eller `sideLines` behåller det profilen har. Saknar sträckan profil blir `stepInterval` 1 m och sidolinjerna de som skickas (inga om `sideLines` utelämnas). `created` är `true` när profilen skapades och `false` när den byggdes om. Ett värde utanför gränserna ger `invalid_argument` med pekare, och `limit_exceeded` (`maxSideLines`) för fler än 16 sidolinjer.

Svaret kommer direkt. Själva beräkningen går i bakgrunden, och `object.profileReady` säger när den är klar. En profil utan höjdmodell skapas med interpolerade och märkta punkter.

### `object.getProfile`

```json
{"key":"ledning-12","from":0.0,"to":273.7,"every":1.0,"sideLines":true,"crs":3006}
```

Alla fält utom `key` är valfria:

| Fält | Betyder |
|------|---------|
| `key` | Text, krävs. |
| `from`, `to` | Tal. Sektionsintervallet i meter längs sträckan; raderna med sektion från `from` till och med `to` tas med. Utelämnade ger profilens början respektive slut. `from` ska vara högst `to`. |
| `every` | Tal större än noll. Det minsta avståndet i sektion mellan två rader i svaret. Utelämnat ger alla rader. |
| `sideLines` | Sant eller falskt, förval `false`. `true` tar med sidolinjerna. |
| `crs` | Heltal. Koordinaternas system i svaret (förval enligt avsnitt 7). |

Sträckan måste ha en profil som är byggd, annars svarar servern `invalid_state`. Vänta på `object.profileReady` efter `object.profile`.

```json
{"stepInterval":1.0,
 "sections":[0.0,273.7],
 "elevations":[41.2,44.8],
 "columns":["section","z","x","y","missing"],
 "centerLine":[
   [0.0,41.2,674000.0,6580800.0,false],
   [1.0,null,674000.9,6580800.4,true],
   [2.0,41.5,674001.8,6580800.9,false]],
 "sideLines":[
   {"name":"2,0 m","offset":2.0,"points":[
     [0.0,41.3,674000.4,6580801.8,false],
     [1.0,41.4,674001.3,6580802.2,false]]}]}
```

- `stepInterval` är profilens stegintervall i meter.
- `sections` är profilens första och sista sektion (position längs sträckan, i meter), oberoende av `from` och `to`. `elevations` är lägsta och högsta höjd; ett värde kan vara `null` när profilen saknar höjd (räkna då själv ur raderna).
- `columns` är alltid `["section","z","x","y","missing"]`. Varje rad följer `columns`: sektion, höjd, `x`, `y` (klientens EPSG) och `missing`.
- `centerLine` är mittlinjen. `sideLines` är en lista med `name` (text), `offset` (avståndet i meter) och `points` (rader som i mittlinjen), och är tom om `sideLines` inte begärdes.
- **`missing: true`** betyder att höjden saknas i höjdmodellen i punkten. Höjden är då interpolerad, eller `null` när punkten saknar höjd. `z` är `null` bara när ingen höjd finns.
- Läs profilen efter `object.profileReady` när den nyss byggts.

**Så ligger raderna.** Profilen delar varje del mellan två brytpunkter i sträckan i lika steg om högst stegintervallet, med båda ändarna med. Varje brytpunkt har därför en egen rad på sin exakta sektion. Svaret märker inte vilka rader som är brytpunkter: klienten räknar själv ut sektionen för sina punkter, som den sammanlagda längden av delarna före punkten. Ett segment kortare än 1 mm hoppas över. Med `every` sållas raderna så att avståndet i sektion mellan två rader är minst `every`; första raden i intervallet och den sista följer alltid med, men en brytpunkts rad kan gallras bort. Behöver klienten brytpunkternas rader ska den därför inte ange `every`, eller ange ett värde som är högst det minsta avståndet mellan två rader.

### Punktmolnet: `object.pointCloud`

Punktmolnet är **skuggningen**: sträckans punkter tas ur projektets befintliga punktmolnslager (LAS/LAZ) och sparas på sträckan. Det går lokalt, utan nät och inloggning. Det är inte en nedladdning av laserdata.

```json
{"key":"ledning-12","classes":[2,3,4,5],"thinGround":true}
```

```json
{"key":"ledning-12","queued":true}
```

Kraven:

- Licenskoden **LAS** (annars `license_missing`).
- Sträckan har en profil (annars `invalid_state`). Skapa den med `object.profile` först.
- Projektet har minst ett punktmolnslager som går att läsa och är placerat (annars `no_point_clouds`).

`key` (text) krävs. `classes` är en lista med heltal, LAS-klasser 0–255 (högst 256 poster; till exempel 2 mark, 3–5 vegetation), och `thinGround` är sant eller falskt och glesar ut markpunkterna. Båda sparas som sträckans klassval. Utelämnade fält ger sträckans tidigare val, eller PoleMates förval. En klass utanför 0–255 ger `invalid_argument` med pekare. Kontrollerna sker i den ordningen: licensen, profilen, punktmolnslagren. Svaret `queued: true` betyder att uttaget är köat. När det är klart kommer händelsen:

```json
{"type":"event","from":"host","event":"object.pointCloudReady","seq":9,"body":{"key":"ledning-12","ok":true}}
```

`ok` är `false` om uttaget misslyckades, och `message` bär då en text om orsaken. `object.pointCloudReady` kommer bara för ett uttag som klienten själv begärt med `object.pointCloud`. `object.clearPointCloud` tar bort punktmolnet och ger kartan ritad på nytt. `object.list` visar `pointCloud`.

Användaren kan själv ändra profilen och punktmolnet på en sträcka (de krockar inte med klientens synk). Klienten får då `object.changed` med `source:"user"` och `what` `profile` eller `pointCloud`; ett punktmolnsuttag som användaren startat ger alltså `object.changed` och inte `object.pointCloudReady`.

### Borttagning

När användaren tar bort en sträcka tas profilen och punktmolnet med. Händelsen `object.removed` går ut. Skapar klienten sträckan igen får den ingen profil förrän klienten ber om en.

---

## 11. Kameran

Klienten ställer kameran själv. **PoleMate flyttar aldrig kameran av sig själv för AppLinks skull**, inte heller efter en synk. Kameran flyttas bara på `camera.set`.

**Flytta kameran bara när något skapats, och en gång.** En klient anropar `camera.set` när den har skapat något (`created: true` i svaret), aldrig vid en uppdatering av något som redan finns: användaren tittar kanske på ett annat ställe. Skapar klienten flera saker flyttar den kameran en gång, sist, runt allt den skapat, inte efter varje sak.

### `camera.get`

```json
{"crs":3006}
```

```json
{"crs":3006,"center":[674100.0,6580900.0],"scale":2000.0,"bearing":0.0,"pitch":0.0,"flight":false}
```

`crs` (heltal) är valfritt, förval enligt avsnitt 7. Båda kamerafrågorna kräver ett öppet projekt (`no_project`) men går också när projektet är öppnat med Bara titta.

- `crs` är systemet för `center`.
- `center` är kartans mitt i det systemet.
- `scale` är N i 1:N.
- `bearing` är vridningen i grader, `pitch` tilten i grader.
- `flight` är `true` när kartan är i flygläget.

### `camera.set`

```json
{"crs":3006,
 "center":[674100.0,6580900.0],"scale":2000,"bearing":0.0,"pitch":0.0,
 "fit":{"bbox":[673900.0,6580700.0,674300.0,6581100.0]},
 "flat":true,"northUp":true,
 "raise":false}
```

**Allt är valfritt.** Ett utelämnat fält behåller kamerans nuvarande värde.

| Fält | Betyder |
|------|---------|
| `crs` | Heltal. EPSG för `center` och för `fit.bbox`. Förval: `hello`, annars projektets. |
| `center` | Lista med två tal, kartans nya mitt `[x, y]`. |
| `scale` | Tal över 0. Ny skala, N i 1:N (avrundas till ett heltal). |
| `zoom` | Tal över 0. Ny skala som logiska pixlar per meter. Anges i stället för `scale`. |
| `bearing` | Tal. Vridning i grader. |
| `pitch` | Tal, tilt i grader, 0–90. 0 är platt. |
| `fit` | Objekt. Passa in ett område. Exakt en av `bbox`, `layers`, `features` eller `objects`. |
| `flat` | Sant eller falskt. `true` är en förkortning för `pitch` 0. |
| `northUp` | Sant eller falskt. `true` är en förkortning för `bearing` 0. |
| `raise` | Sant eller falskt, förval `false`. `true` lyfter PoleMates fönster. |

**`fit`:**

```json
{"fit":{"bbox":[673900.0,6580700.0,674300.0,6581100.0]}}
{"fit":{"layers":["stolpar","kablar"]}}
{"fit":{"features":{"key":"stolpar","ids":["S1","S2"]}}}
{"fit":{"objects":["ledning-12"]}}
```

- `bbox` är en lista med fyra tal, `[minX, minY, maxX, maxY]`, med `min` högst `max`, i `crs`.
- `layers` och `objects` är listor med nycklar och `features` är ett objekt `{"key","ids"}` (lagrets nyckel och en lista med feature-id). De slår upp nycklarna bland AppLinks lager och sträckor. En okänd nyckel ger `unknown_key`. Listorna får inte vara tomma. Högst `maxLayers` lager och `maxObjects` sträckor (`maxFeatures` id).
- Ett lager utan features, och en sträcka utan punkter, går inte att passa in på: svaret är `invalid_state`.
- `features`: id som inte finns i lagret hoppas över; inpassningen görs på dem som finns. Finns inget av dem blir svaret `invalid_argument` med `path` `/body/fit/features/ids`. Lagrets fil läses för det: går den inte att läsa svarar servern `write_failed`, och stängs projektet under tiden `no_project`.
- Anges inte exakt ett av `bbox`, `layers`, `features` och `objects` i `fit` ger det `invalid_argument` med pekare `/body/fit`.
- Inpassningen ger 10 % luft runt området, minst 10 m, och görs med den vridning och tilt som gäller efter anropet.
- `changedBbox` ur en synk passar direkt som `fit.bbox`.

**Regler som ger `invalid_argument`:**

- `fit` tillsammans med `center`, `scale` eller `zoom`.
- `scale` tillsammans med `zoom`.
- `flat: true` tillsammans med `pitch`.
- `northUp: true` tillsammans med `bearing`.
- En skala, zoom eller mitt som inte är ändliga tal, eller en skala och zoom som inte är större än noll.

**Tiltregeln gäller.** Med PoleMates inställning "Drapera vid tilt" tiltas kartan bara på Tiltzoom-skalan och närmare. En tilt som begärs längre ut läggs platt. Varje ändring avslutar också flygläget.

**Svaret är kamerans faktiska läge efter anropet**, i samma form som `camera.get`. Klienten ser alltså vad som gällde, till exempel att tilten blev 0.

```json
{"crs":3006,"center":[674100.0,6580900.0],"scale":2000.0,"bearing":0.0,"pitch":0.0,"flight":false}
```

### `raise` och förgrunden på Windows

`raise: true` lyfter PoleMates fönster och ger det fokus. Windows tillåter inte att ett program tar förgrunden åt ett annat om det inte fått lov. Klienten ska därför, **före** `camera.set` med `raise`, anropa

```cpp
AllowSetForegroundWindow(client.serverProcessId());
```

(`user32`; `serverProcessId()` är PoleMates process-id ur `glaze::ipc::Client`). På macOS och Linux behövs inget anrop. På Wayland avgör fönsterhanteraren om fönstret lyfts; svaret är detsamma i båda fallen.

Kameran fungerar också i Bara titta, eftersom den inte ändrar projektet.

---

## 12. Felkoderna

Koden är kontraktet. `message` är svensk text för människor.

| Kod | När | Klienten gör |
|-----|-----|--------------|
| `bad_request` | Meddelandet är felaktigt uppbyggt: trasig JSON, för djupt, dubbla nycklar, fel typ eller fel `id`. | Rätta programmet. Försök inte igen med samma meddelande. |
| `unsupported_protocol` | `hello` har ingen gemensam protokollversion. `details` bär serverns intervall. | Visa att klienten och PoleMate inte passar ihop. Uppdatera det som är äldst. |
| `hello_required` | En fråga kom före `hello`. | Skicka `hello` först. |
| `unknown_op` | Operationen finns inte. Till en modul: verktyget börjar inte med `applink.`, eller modulen har inget verktyg med det namnet. | Kontrollera `capabilities` och `module.describe`. Rätta stavningen. |
| `unknown_recipient` | `to` är något annat än `host` eller `module:<id>`. | Rätta `to`. |
| `recipient_unavailable` | `to` är `module:<id>` och modulen är inte laddad eller har inga verktyg för AppLink, eller PoleMate saknar förmågan `modules.mcp`. En laddad modul utan licens ger i stället `license_missing`. Förbindelsen står kvar. | Visa att modulen saknas. Fråga `module.list` igen vid `project.changed`. |
| `invalid_argument` | Ett fält saknas, har fel typ eller ett ogiltigt värde. `path` pekar ut var. Till en modul: `objectId` eller `objectIds` i frågan, eller en `objectKey` som inte är text. Också när modulen själv nekar ett argument. | Rätta det som `path` pekar på. Försök inte igen oförändrat. |
| `limit_exceeded` | Ett tak är överskridet. `details` har `limit` (taket, till exempel `maxFeatures`, `maxLayers`, `maxSideLines`, `maxHeightPoints`), `max` och `actual`. Också när en moduls svar är större än `maxMessageBytes`. | Dela upp eller minska. Läs taken ur `hello`. |
| `no_project` | Inget projekt är öppet. | Vänta på `project.changed` med `open: true`. |
| `view_only` | Projektet är öppnat med Bara titta och frågan skriver. | Visa att projektet måste öppnas för redigering. Vänta på `project.changed` med `editable: true`. |
| `busy` | PoleMate öppnar, läser in eller stänger projektet (`retryAfterMs` 500), modulerna har inte startat för projektet (500), en annan förbindelse skriver samma nyckel (500), eller användaren redigerar samma sträcka eller fil i PoleMate (1000). `retryAfterMs` säger när. Också när en modul själv svarar `busy`. | Försök igen efter `retryAfterMs`, eller direkt vid `project.changed`. Ge upp efter en minut. |
| `unknown_key` | Nyckeln finns inte bland AppLinks lager eller sträckor. Gäller också en `objectKey` eller `objectKeys` i en fråga till en modul. | Synka lagret eller sträckan. Användaren kan ha tagit bort det. |
| `unknown_sync` | `syncId` är okänt, avbrutet, avslutat eller utgånget (60 s utan del, eller projektet stängdes). | Börja om med `layer.syncBegin`. |
| `invalid_state` | Det går inte i det här läget: en synk i delar pågår redan på förbindelsen, en andra `hello`, en sträcka saknar profil vid `object.pointCloud` eller `object.getProfile`, eller ett lager eller en sträcka utan innehåll vid `camera.set` med `fit`. | Avsluta eller avbryt synken som pågår. Skapa profilen först. |
| `license_missing` | `object.pointCloud` utan licenskoden LAS, eller en fråga till en modul vars licenskod användaren saknar. Modulen anropas inte. | Visa att funktionen kräver licensen. Försök inte igen. |
| `no_point_clouds` | Projektet har inget punktmoln som går att läsa. | Visa att användaren måste lägga till ett punktmolnslager. |
| `crs_unsupported` | Ett EPSG-nummer i frågan stöds inte. | Använd ett stött system (avsnitt 7). |
| `transform_failed` | Koordinaterna gick inte att räkna om. Ingenting har skrivits. | Kontrollera koordinaterna och systemet. |
| `invalid_style` | Stildokumentet är ogiltigt eller ett uttryck nämner ett okänt fält. `message` säger vad som är fel. | Rätta dokumentet. Lagret ändrades inte. |
| `write_failed` | Filen gick inte att skriva, till exempel för att ett annat program håller den. Originalet är orört. | Försök igen senare. Visa felet om det består. |
| `internal` | Ett internt fel i PoleMate. | Försök igen en gång. Visa felet och be användaren rapportera det. |
| `shutting_down` | PoleMate avslutas. | Stäng förbindelsen och anslut igen när PoleMate startat. |
| `module_error` | En modul svarade med ett fel som inte har en egen kod i protokollet, ett svar som bryter formen, eller inte i tid. `details.reason` säger vilket (`tool`, `response` eller `timeout`), `details.moduleId` vilken modul, och `details.code` modulens egen felkod vid `tool`. | Läs `details.code` och modulens manual. Se avsnitt 17. |

Klienten ignorerar en felkod den inte känner och behandlar den som ett allmänt fel.

---

## 13. Versioneringen

- **Protokollversionen** är ett heltal som förhandlas i `hello`. Klienten anger `protocol: {min, max}`. Servern stöder ett intervall och väljer **den högsta versionen som båda har gemensam**. I dag är det version 1.
- **Tillägg höjer inte versionen.** Ett tillägg är ett nytt valfritt fält, en ny operation, en ny händelse, en ny felkod eller en ny förmåga. En klient som följer regeln om okända fält fortsätter fungera. Klienten ska ignorera okända fält, händelser och felkoder. Det som är nytt visas som en förmåga i `hello`-svaret. Kontrollera `capabilities` innan en nyare operation används.
- **Kuvertet och `hello` är frysta.** Deras form ändras aldrig i version 1.
- **Ett brott kräver version 2.** Ett brott är att ta bort eller byta betydelse på ett fält, en operation, en händelse eller en felkod, eller att göra ett valfritt fält obligatoriskt. Då stöder servern båda versionerna, och `hello` väljer. En klient som bara talar version 1 fortsätter fungera mot en server som stöder 1 och 2.
- Taken och förvalen kan ändras mellan PoleMate-versioner. Läs dem ur `hello`.

---

## 14. Händelserna

Händelser går från PoleMate till klienten. De kommer bara på förbindelser som prenumererar.

### Prenumerationen

En prenumeration är en lista mönster, i `hello` (`subscribe`) eller i `events.subscribe`. Ett mönster är:

- `*`: alla händelser,
- `layer.*`: alla händelser som börjar med `layer.`,
- ett fullständigt namn, till exempel `object.removed`,
- en moduls händelser (förmågan `modules.mcp` och `modules.events`):
  - `module:<id>/*`: alla händelser från modulen,
  - `module:<id>/<händelse>`: en bestämd händelse, till exempel `module:com.example.module/changed`,
  - `module:<id>/<prefix>.*`: alla händelser som börjar med `<prefix>.`.

Ett mönster har högst 64 tecken, och `*` står bara sist. Ett modulmönster `module:<id>/…` har högst **160** tecken. Högst 32 mönster, båda slagen tillsammans.

**`*` och `layer.*` gäller bara PoleMates egna händelser.** En moduls händelser kommer bara till en förbindelse som har ett mönster för just den modulen. `subscribed` i svaren listar PoleMates händelser först och modulmönstren sist.

### Händelserna i version 1

| Händelse | `body` | När |
|----------|--------|-----|
| `project.changed` | projektets läge (som `project.info`) | Projektet öppnas, projektets data är inläst, stängningen börjar, stängningen avbryts (projektet är öppet igen) eller projektet är stängt. |
| `project.saved` | `{}` | Registret och revisionerna ligger i projektfilen: användaren (eller autosparningen) har sparat. |
| `layer.changed` | `{"key","source","what","client"?}` | Ett lager har ändrats av användaren eller av en annan förbindelse. |
| `object.changed` | `{"key","source","what","client"?}` | En sträcka har ändrats av användaren eller av en annan förbindelse. |
| `layer.removed` | `{"key","source","client"?}` | Lagret är borttaget, av användaren (också genom att ta bort mappen) eller av en annan förbindelse. |
| `object.removed` | `{"key","source","client"?}` | Sträckan är borttagen, av användaren eller av en annan förbindelse. |
| `object.profileReady` | `{"key"}` | Profilens bakgrundsjobb är klart. |
| `object.pointCloudReady` | `{"key","ok","message"?}` | Skuggningen som klienten begärt med `object.pointCloud` är klar (`ok` sant eller falskt). |
| `server.closing` | `{}` | PoleMate avslutas. Går alltid, också utan prenumeration, och kan gå förlorad. |
| `module.eventsDropped` | `{"moduleId","count"}` | En moduls händelser har tappats av strypningen (avsnitt 17). Går bara till förbindelser som har ett mönster för modulen, och högst en gång per sekund. |

Händelserna från modulerna (`from: "module:<id>"`) står i avsnitt 17.

- **`source`** är `"user"` när användaren ändrat eller tagit bort något i PoleMate, och `"applink"` när en annan förbindelse gjort det. Den förbindelse som gjorde ändringen får inte händelsen. Den fick redan svaret. En `layer.sync` där inget ändrats ger ingen händelse. En skrivning som blir klar efter att den skrivande förbindelsen stängts ger ändå de andra händelsen med `source:"applink"`.
- **`what`** är en lista med det som ändrats: `content`, `style`, `name`, `geometry`, `fields`, `profile` eller `pointCloud`.
- **`client`** finns bara vid `source:"applink"` och är den andra klientens `client`.

```json
{"type":"event","from":"host","event":"layer.changed","seq":12,"body":{"key":"stolpar","source":"user","what":["style","name"]}}
```

### Vad klienten gör

- **PoleMate ändrar ingenting när en händelse går ut.** Klienten bestämmer. En synk av samma nyckel efter `layer.removed` eller `object.removed` skapar posten igen. Vill användaren ha bort lagret ska klienten sluta synka det.
- `project.changed` med `editable: true` är tillfället att läsa `layer.list` och `object.list` och synka det som saknas (avsnitt 8, Stäng utan att spara).
- `project.changed` med `loading: true` eller `open: false` betyder att klienten ska vänta med skrivande frågor.
- `server.closing` följs av att förbindelsen stängs. Klienten ansluter igen när PoleMate startat om.

---

## 15. Taken

Taken står i `limits` i `hello`-svaret. Förvalen:

| Tak | Förval | Betyder |
|-----|--------|---------|
| `maxMessageBytes` | 4 194 304 (4 MiB) | Ett meddelande. Ett större stoppas av `glaze_ipc` och stänger förbindelsen. |
| `maxLayers` | 50 | Antal lager AppLink kan ha i ett projekt, och antal nycklar i `fit.layers`. |
| `maxObjects` | 500 | Antal nycklar i `fit.objects`. |
| `maxFeatures` | 250 000 | Features i ett lager. Också antalet id i `fit.features`. |
| `maxVerticesPerFeature` | 100 000 | Hörn i en geometri. |
| `maxVerticesPerLayer` | 5 000 000 | Hörn i ett lager. |
| `maxObjectPoints` | 100 000 | Punkter i en sträcka. |
| `maxFields` | 64 | Fält i ett lager. |
| `maxStringBytes` | 254 | Bredd på ett textfält. |
| `maxIdBytes` | 64 | Ett feature-id. |
| `stagingIdleMs` | 60 000 | Tid utan en ny del innan en synk i delar avbryts. |
| `maxHeightPoints` | 100 000 | Punkter i en fråga till `terrain.heights`. |

Fasta gränser som inte går att ställa:

| Gräns | Värde |
|-------|-------|
| Samtidiga förbindelser | 8 |
| Frågor i kö per förbindelse | 256 (fler stänger förbindelsen) |
| Tid till `hello` | 5 s |
| Tid att försöka igen efter `busy` | högst 60 s (rekommenderat; klientens egen regel) |
| Del i en synk i delar | högst 1 MiB kodad JSON (klientens regel) |
| JSON-djup | 32 nivåer |
| Kuvertets `id` | 1 till 2^53 − 1 |
| Koordinater | ändliga, inom ±1e8 |
| Lagrets namn, sträckans titel | 1–128 byte (titeln får vara tom) |
| Sträckans beskrivning | högst 1000 byte |
| Lagrets nyckel, sträckans nyckel | `[a-z0-9][a-z0-9_-]{0,47}` |
| Klientens id | `[a-z0-9][a-z0-9_-]{0,31}` |
| `displayName` | högst 128 byte |
| `clientVersion` | högst 64 byte |
| `hello.capabilities` | högst 64 poster |
| `subscribe` | högst 32 mönster, vart och ett högst 64 tecken (ett modulmönster `module:<id>/…` högst 160) |
| Modulens id i `to` | `[A-Za-z0-9._-]{1,64}` |
| Modulens verktygsnamn | `applink.` följt av `op`-regeln: `[a-z][a-zA-Z0-9.]{0,63}` |
| Modulens svar | högst `maxMessageBytes` (annars `limit_exceeded`) |
| Väntan på en modul | 60 s (annars `module_error` med `reason` `timeout`) |
| En moduls händelse | högst 16 KiB (`body` som JSON-text), annars tappas den |
| Strypning av en moduls händelser | 100 i följd, sedan 20 per sekund per modul |
| Fältnamn i shapefil | 1–10 byte |
| Fältnamn i GeoJSON och GeoPackage | 1–64 byte |
| Heltalsfält | bredd 1–9 (shapefil) eller 1–18 |
| Decimaltalsfält | bredd 1–24, decimaler 0–15 |
| Ledningsgata | 0–500 m |
| Profilens `stepInterval` | 0,1–10 m |
| Sidolinje | 0,1–100 m, högst 16 |
| LAS-klass | 0–255, högst 256 poster i `classes` |
| Mönster per `events.subscribe` | högst 32 |
| Tilt | 0–90 grader |

---

## 16. Så bygger du en klient, och det som är reserverat

Klienten skriver sin egen förbindelse av fem delar. Allt de behöver finns i avsnitt 3 till 15.

### Kanalen

- Skapa en `glaze::ipc::Client` som **medlem** i fönstret eller tjänsten. Den ska dö före `glaze::App`, så den får inte vara global eller statisk.
- Anslut med `connect("polemate.applink", tidsgräns, ChannelOptions{maxMessage = 4 MiB})`. Förvalet i `glaze_ipc` är 1 MiB, och ett meddelande över taket stänger förbindelsen. Tidsgränsen är hur länge klienten väntar på att PoleMate startar (avsnitt 3).
- Skicka `hello` så fort `onConnect` kommer, och vänta på svaret innan något annat skickas. Det måste komma inom 5 sekunder (avsnitt 5).
- Händelserna körs i objektets kontext: UI-tråden i ett fönsterprogram som länkar `glaze_threads_ui`. Klienten behöver då inga egna trådar eller lås.
- `onDisconnect` med `error` satt efter en etablerad förbindelse betyder att förbindelsen föll; låt de obesvarade frågorna få ett fel och visa det för användaren.

### Frågor och svar

- Ge varje fråga ett eget, löpande `id` (1, 2, 3 …). Spara ett svarsåteranrop per `id` och anropa det EN gång när ett `response` med samma `id` kommer. PoleMate svarar på en förbindelses frågor i tur och ordning, men klienten ska para ihop på `id` och inte på ordningen.
- Ett svar med `ok: true` bär `body`; ett med `ok: false` bär `error` (avsnitt 4 och 12). Ett svar vars `id` klienten inte känner ignoreras. Allt som kommer in är indata från en annan process och ska kontrolleras.
- Skicka inte fler än 256 frågor i kö.

### Händelserna

Ett meddelande med `type: "event"` lämnas till ett återanrop med händelsens namn och `body` (avsnitt 14). En klient som använder modulerna lämnar också `from` till återanropet: en moduls händelse har `from: "module:<id>"` (avsnitt 17) och kan heta samma som en av PoleMates. Klienten behöver inte svara. `project.changed` är dessutom tecknet att skicka om det som väntar efter `busy` (se nedan).

### Stora lager

Ett lager som i sin helhet ryms i 1 MiB kodad JSON-text skickas som en `layer.sync`. Ett större delas så här:

1. Kapsla in varje feature som JSON-text och räkna dess längd i byte (plus ett tecken för komma). Det är JSON-texten som räknas, inte antalet features.
2. Lägg featuresen i delar tills nästa inte ryms inom 1 MiB minus ett par hundra byte för kuvert och `syncId`. En del har minst en feature.
3. Skicka `layer.syncBegin` med huvudet (som `layer.sync`, utan `features`), och spara `syncId` ur svaret.
4. Skicka delarna med `layer.syncPart` **en i taget**: nästa del skickas först när svaret på den förra kommit.
5. Skicka `layer.syncCommit`. Svaret är samma som för `layer.sync`.
6. Går något fel i en del, eller ger klienten upp, skickas `layer.syncAbort` med `syncId` (avsnitt 8).

### `busy`

När PoleMate svarar `busy` ska klienten skicka samma fråga igen efter `retryAfterMs` (är det inte angivet: 500 ms, och aldrig under 50 ms), eller direkt när `project.changed` kommer, och ge upp efter en minut sammanlagt. Med ett fönsterprogram räcker en `glaze::Timer` som tickar medan någon fråga väntar: den lämnar tiden till UI-tråden, så ingen egen tråd behövs. Ge varje omsändning ett nytt `id`.

### Förgrunden på Windows

Före en `camera.set` med `raise: true`: `AllowSetForegroundWindow` med PoleMates process-id (`glaze::ipc::Client::serverProcessId()`), annars lyfter Windows inte fönstret (avsnitt 11). Länka `user32`. På andra system behövs inget.

### Exempel

Ett fullständigt, kort exempel som bara använder GlazeUI och `json.hpp`: anslut, skicka `hello`, synka ett punktlager, passa in kameran på det som ändrats (`changedBbox`) och lyssna på händelser. Exemplet visar förbindelsens kärna; stora lager (som ovan) och `busy` lägger klienten till på samma sätt.

```cpp
#include <glaze/glaze.h>
#include <glaze_ipc/channel.h>

#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <string>

using Json = nlohmann::json;

// Ett fönsterprogram: förbindelsen är en medlem som dör före glaze::App.
class PoleSync {
public:
    PoleSync()
    {
        m_ipc.onConnect = [this](glaze::ipc::Client&, glaze::ipc::ConnectArgs&) { sendHello(); };
        m_ipc.onMessage = [this](glaze::ipc::Client&, glaze::ipc::MessageArgs& e) { onMessage(e.data); };
        m_ipc.onDisconnect = [](glaze::ipc::Client&, glaze::ipc::DisconnectArgs&) {
            std::printf("Förbindelsen föll\n");
        };
    }

    void start()
    {
        glaze::ipc::ChannelOptions channel;
        channel.maxMessage = 4 * 1024 * 1024;
        m_ipc.connect("polemate.applink", std::chrono::seconds(5), channel);
    }

private:
    // `ok` är svarets ok; `body` är svarets body, eller felobjektet när ok är falskt.
    using Reply = std::function<void(bool ok, const Json& body)>;

    // Läsning ur indata utan att kasta: fel typ eller saknat fält ger förvalet.
    static std::string text(const Json& object, const char* key)
    {
        const auto it = object.find(key);
        return (it != object.end() && it->is_string()) ? it->get<std::string>() : std::string();
    }
    static std::int64_t integer(const Json& object, const char* key)
    {
        const auto it = object.find(key);
        return (it != object.end() && it->is_number_integer()) ? it->get<std::int64_t>() : 0;
    }
    static bool flag(const Json& object, const char* key)
    {
        const auto it = object.find(key);
        return it != object.end() && it->is_boolean() && it->get<bool>();
    }
    static Json member(const Json& object, const char* key)
    {
        const auto it = object.find(key);
        return (it != object.end() && it->is_object()) ? *it : Json::object();
    }

    // En fråga till PoleMate med ett löpande id; svaret paras ihop på id.
    void send(const std::string& op, Json body, Reply reply)
    {
        const std::int64_t id = m_nextId++;
        m_pending[id] = std::move(reply);
        Json message = {{"type", "request"}, {"id", id}, {"to", "host"}, {"op", op}, {"body", std::move(body)}};
        m_ipc.send(message.dump(-1, ' ', false, Json::error_handler_t::replace));
    }

    void sendHello()
    {
        Json hello = {{"client", "stolplista"},
                      {"displayName", "Stolplista"},
                      {"clientVersion", "1.2.0"},
                      {"protocol", {{"min", 1}, {"max", 1}}},
                      {"crs", 3006},
                      {"capabilities", Json::array({"events"})},
                      {"subscribe", Json::array({"project.*", "layer.*", "object.*"})}};
        send("hello", std::move(hello), [this](bool ok, const Json& body) {
            if (!ok) {
                std::printf("Hello nekades: %s\n", text(body, "message").c_str());
                return;
            }
            if (flag(member(body, "project"), "editable"))
                syncPoles();
        });
    }

    // Allt som kommer in är indata från en annan process: trasigt ignoreras.
    void onMessage(const std::string& data)
    {
        const Json root = Json::parse(data, nullptr, false);
        if (root.is_discarded() || !root.is_object())
            return;
        const std::string type = text(root, "type");
        const Json body = member(root, "body");

        if (type == "response") {
            const auto id = root.find("id");
            if (id == root.end() || !id->is_number_integer())
                return;
            const auto pending = m_pending.find(id->get<std::int64_t>());
            if (pending == m_pending.end())
                return;
            Reply reply = std::move(pending->second);
            m_pending.erase(pending);
            const bool ok = flag(root, "ok");
            reply(ok, ok ? body : member(root, "error"));
        } else if (type == "event") {
            onEvent(text(root, "event"), body);
        }
    }

    void syncPoles()
    {
        Json features = Json::array();
        for (int i = 0; i < 20; ++i) {
            features.push_back({{"id", "S" + std::to_string(i + 1)},
                                {"geometry", {{"type", "Point"}, {"coordinates", {674000.0 + 25.0 * i, 6580800.0 + 5.0 * i}}}},
                                {"attributes", {{"NR", i + 1}, {"TYP", "Bärstolpe"}}}});
        }
        Json layer = {{"key", "stolpar"},
                      {"name", "Stolpar"},
                      {"geometry", "point"},
                      {"format", "shp"},
                      {"fields", Json::array({{{"name", "NR"}, {"type", "integer"}, {"width", 9}},
                                              {{"name", "TYP"}, {"type", "string"}, {"width", 32}}})},
                      {"revision", ++m_revision},
                      {"features", std::move(features)}};

        // Ett lager som ryms i 1 MiB kodad JSON går i ett anrop. Ett större delas i
        // layer.syncBegin, layer.syncPart och layer.syncCommit (avsnitt 8).
        send("layer.sync", std::move(layer), [this](bool ok, const Json& body) {
            if (!ok) {
                std::printf("Synken misslyckades: %s (%s)\n", text(body, "message").c_str(), text(body, "code").c_str());
                return;
            }
            const Json counts = member(body, "counts");
            std::printf("Tillagda %lld, ändrade %lld, borttagna %lld\n", static_cast<long long>(integer(counts, "added")),
                        static_cast<long long>(integer(counts, "changed")), static_cast<long long>(integer(counts, "removed")));
            // Kameran flyttas bara när lagret skapades, aldrig vid en uppdatering (avsnitt 11).
            // Ändringens låda passar direkt som fit.bbox.
            const auto box = body.find("changedBbox");
            const auto created = body.find("created");
            if (created != body.end() && created->is_boolean() && created->get<bool>() && box != body.end() &&
                box->is_array())
                showChanged(*box);
        });
    }

    void showChanged(const Json& box)
    {
        Json camera = {{"fit", {{"bbox", box}}}, {"flat", true}, {"northUp", true}};
        send("camera.set", std::move(camera), [](bool ok, const Json& body) {
            if (ok)
                std::printf("Kameran: %s\n", body.dump().c_str());
        });
    }

    void onEvent(const std::string& event, const Json& body)
    {
        if (event == "layer.removed")
            std::printf("Användaren tog bort %s\n", text(body, "key").c_str());
        else if (event == "project.changed")
            std::printf("Projektet ändrades: öppet=%d\n", flag(body, "open") ? 1 : 0);
    }

    glaze::ipc::Client m_ipc;
    std::int64_t m_nextId = 1;
    std::int64_t m_revision = 0;
    std::map<std::int64_t, Reply> m_pending;
};
```

Klienten ska vara en medlem i ett fönster eller en tjänst och dö före `glaze::App`. Den ska inte vara global eller statisk.

### Det som är reserverat

Förmågorna **`layers.patch`** (ändringar per feature), **`geometry.holes`** (hål i ytor) och **`geometry.multi`** (multigeometrier) är reserverade. De finns inte i version 1 och ingår aldrig i svaret.

En klient som kontrollerar `capabilities` före varje användning av något nytt fungerar mot både dagens och senare versioner.

---

## 17. Modulerna

En modul är ett tillägg till PoleMate som kan erbjuda klienter egna verktyg: beräkningar, uppslag och synk av data som modulen äger. Klienten når dem genom AppLink. Kuvertet är detsamma som för PoleMate själv, men `to` pekar på modulen. Modulen kan också skicka händelser till klienten.

Det här avsnittet beskriver vägen till modulen: kuvertet, nycklarna, felen, väntan och händelserna. **Vilka verktyg en modul har, vad de heter, vilka argument och svar de har och vilka händelser modulen skickar står i modulens egen manual.** Den här manualen känner inga verktyg.

Förutsättningar:

- PoleMate 3.14.2 eller senare, med förmågorna `modules.mcp` (anrop) och `modules.events` (händelser) i `hello`.
- Användaren har licens för modulen (modulens licenskod, utöver LNK), och modulen är laddad.
- Ett projekt är öppet och modulerna har startat (`modulesReady` är `true`).

### Hitta modulen

`module.list` listar modulerna och verktygens namn, `module.describe` ger verktygens beskrivningar och scheman (avsnitt 6). Båda fungerar utan öppet projekt. Verktygens namn börjar alltid med `applink.`, följer `op`-regeln (`[a-z][a-zA-Z0-9.]{0,63}`, alltså inget `_`) och är de enda en modul erbjuder klienter. Resten av modulens verktyg når klienten inte.

### Anropet

```json
{"type":"request","id":31,"to":"module:com.example.module","op":"applink.state","body":{"objectKey":"ledning-12"}}
```

```json
{"type":"response","id":31,"ok":true,"body":{"objectKey":"ledning-12","revision":12}}
```

Verktyget i exemplet är påhittat.

- `to` är `module:` följt av `moduleId` ur `module.list`.
- `op` är verktygets namn och `body` verktygets argument, ett JSON-objekt. Saknat eller `null` räknas som `{}`.
- `hello` ska vara skickat, annars `hello_required`. Ett verktyg som inte finns hos modulen, eller vars namn inte börjar med `applink.`, ger `unknown_op`.
- Läget prövas i den här ordningen: öppning eller stängning pågår ger `busy` (500 ms), inget projekt ger `no_project`, modulerna har inte startat ger `busy` (500 ms) och en modul som inte är laddad, eller som inte har några verktyg för AppLink, ger `recipient_unavailable`. Saknar användaren modulens licens ger servern `license_missing` och modulen anropas aldrig.
- Frågor till modulen går i förbindelsens kö som alla andra. Medan ett modulanrop väntar står kön still, så nästa fråga på samma förbindelse börjar först när svaret kommit.
- Ett modulanrop tar inget av nyckellåsen: en annan förbindelse kan synka samma sträcka medan modulen arbetar.

### Sträckorna: `objectKey` och `objectId`

En modul kan arbeta med AppLinks sträckor. Klienten pekar då ut sträckan med sin egen nyckel, samma som i `object.sync`:

- `objectKey` är en text, och `objectKeys` en lista med text. De får stå på vilken nivå som helst i `body`.
- PoleMate byter nyckeln mot sträckans id åt modulen, och tillbaka i svar och händelser. Klienten ser aldrig ett id ur projektet.
- **`objectId` och `objectIds` är reserverade namn.** Skickar klienten ett av dem ger servern `invalid_argument` med en pekare. Det gör också en `objectKey` som inte är text och en `objectKeys` som inte är en lista med text.
- En nyckel som AppLink inte känner ger `unknown_key`, med en pekare till nyckeln, på samma sätt som för PoleMates egna operationer. Det går inte att nå en sträcka AppLink inte skapat.
- Modulens egna nycklar och namn för sina saker (till exempel en lista med poster och en nyckel per post) är modulens. Reglerna för dem står i modulens manual.

### Svaret

- Ett lyckat svar har `ok: true`, och `body` är modulens svar, ett JSON-objekt. Tomt svar blir `{}`.
- Ett svar som inte är ett JSON-objekt (en lista, ett tal, text som inte är JSON) ger `module_error` med `details.reason` `"response"`. Det gör också ett `objectId` i svaret som inte hör till en sträcka AppLink skapat. Id:t står aldrig i felet.
- Ett svar vars kodade kuvert är större än `maxMessageBytes` (4 MiB) ger `limit_exceeded`. Klienten ber då modulen om mindre i taget.
- En bild i modulens svar ignoreras.

### Felen

| Modulen svarar | Klienten får |
|----------------|--------------|
| `invalid_argument`, `invalid_state`, `busy`, `view_only` eller `limit_exceeded` | Samma kod och modulens `message`, kortad till högst 1000 byte. `path` är modulens pekare med `/body` först, och ett led som heter `objectId` heter `objectKey`. `retryAfterMs` och `details` följer med; ett `busy` utan väntetid får 500 ms. Blir felsvaret större än `maxMessageBytes` kommer `limit_exceeded` i stället. |
| En annan kod (till exempel `conflict`, `not_ready` eller `license`) | `module_error` med `details` `{"reason":"tool","moduleId":"…","code":"<modulens kod>"}` och modulens `message`. |
| Ett svar som bryter formen | `module_error` med `details.reason` `"response"`. |
| Ingenting inom 60 s | `module_error` med `details.reason` `"timeout"`. |

```json
{"type":"response","id":32,"ok":false,"error":{"code":"module_error","message":"Sträckan har ändrats sedan du hämtade den.","retryAfterMs":null,"path":null,"details":{"reason":"tool","moduleId":"com.example.module","code":"conflict"}}}
```

- Klienten bygger sin logik på `code`, och för `module_error` på `details.reason` och `details.code`. Modulens manual säger vad dess koder betyder.
- `view_only` är modulens eget beslut. PoleMate vet inte vilka verktyg som skriver, så modulen avgör, och verktyg som bara läser svarar som vanligt när projektet är öppnat med Bara titta.
- Felen från PoleMate själv (`no_project`, `busy`, `recipient_unavailable`, `license_missing`, `unknown_op`, `unknown_key`) står i avsnitt 12.

### Väntan: `pending` och 60 sekunder

En modul kan svara att den inte är klar än. PoleMate frågar den då igen var 200:e millisekund, i högst 60 sekunder. Klienten ser inget av det: den får ett svar när modulen är klar, eller `module_error` med `reason` `"timeout"` efter 60 sekunder. Klienten sätter därför sin egen tidsgräns på ett modulanrop till minst 70 sekunder. Stänger klienten förbindelsen medan modulen arbetar slutar PoleMate fråga, men modulen kan räkna klart.

Medan ett anrop väntar står förbindelsens kö still (avsnitt 4, Ordningen). Ett verktyg som tar tid ska därför vara ett jobb.

### Jobb för långa beräkningar

Ett verktyg som kan ta mer än några sekunder svarar direkt och gör arbetet i bakgrunden. När det är klart skickar modulen en händelse, och klienten hämtar resultatet med ett annat anrop:

1. Klienten anropar verktyget som startar beräkningen. Svaret kommer direkt.
2. Klienten fortsätter. Kön är fri.
3. Modulen skickar en händelse (till exempel `calculated`) när beräkningen är klar.
4. Klienten hämtar resultatet med modulens läsverktyg.

Modulens manual säger vilka verktyg som är jobb och vilken händelse som betyder klart. Klienten väntar på händelsen och frågar inte om och om igen.

### Händelserna

En klient prenumererar på en moduls händelser med `module:<id>/*`, `module:<id>/<händelse>` eller `module:<id>/<prefix>.*` i `hello` (`subscribe`) eller `events.subscribe` (avsnitt 14). Mönstret `*` gäller inte modulerna.

```json
{"type":"event","from":"module:com.example.module","event":"changed","seq":17,"body":{"objectKey":"ledning-12","revision":12}}
```

- `from` är modulen och `event` modulens eget namn på händelsen (`[a-z][a-zA-Z0-9.]{0,63}`). `body` är ett JSON-objekt där `objectId` har blivit `objectKey`. `seq` räknas upp per förbindelse tillsammans med PoleMates egna händelser.
- Händelserna går till alla förbindelser med ett matchande mönster, också den som just gjorde anropet som orsakade händelsen.
- En händelse om en sträcka som inte är AppLinks når aldrig klienten. En händelse från en modul vars licens användaren saknar tappas.
- **Ordningen:** en händelse kan komma före svaret på anropet som orsakade den. Klienten får inte anta att svaret kommer först. Klienten följer revisionerna (se nedan).
- **Storleken:** högst 16 KiB per händelse. Större tappas.
- **Strypningen:** PoleMate släpper igenom 100 händelser i följd från en modul och sedan 20 per sekund. Det som tappas meddelas som värdhändelsen `module.eventsDropped` med `{"moduleId","count"}`, högst en gång per sekund, till förbindelser som har ett mönster för modulen:

```json
{"type":"event","from":"host","event":"module.eventsDropped","seq":18,"body":{"moduleId":"com.example.module","count":37}}
```

Då har klienten missat händelser och jämför allt den följer mot modulen.

### Hålla data i takt: revisionerna

PoleMate och modulen ger bara besked om att något ändrats. Klienten avgör själv om modulen har nyare data än den själv och hämtar då. Det kräver att modulen numrerar sina ändringar, och modulens manual säger hur. En klient som följer en moduls data gör så här:

- Den minns den revision den fick i senaste svaret eller hämtningen, per sträcka.
- Den jämför med modulens billiga verktyg för revisioner när den ansluter, när `project.changed` kommer med `modulesReady: true` och efter `module.eventsDropped`.
- Den hämtar det som har en högre revision än den egna.
- En händelse med en revision klienten redan har (från sitt eget synkanrop) kräver ingen hämtning.
- Användaren kan stänga projektet utan att spara. Då rullas modulens data tillbaka tillsammans med PoleMates egna ändringar (avsnitt 8, Stäng utan att spara). Klienten jämför därför revisionerna efter `project.changed`.

### `modulesReady`

Modulerna startar först när kartan varit lugn en stund och projektets data är inläst. Före det svarar PoleMate `busy` (500 ms) på ett modulanrop. `project.changed` kommer med `modulesReady: true` när modulerna har startat, och är tecknet att skicka om det som väntar. `modulesReady` är `false` mellan en öppning och startet.

