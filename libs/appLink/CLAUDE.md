# libs/appLink

AppLink-klienten mot PoleMate (kartprogrammet). Protokollet står i `doc/APPLINK_MANUAL.md`, och kanalen är GlazeUI:s `glaze_ipc`.
Biblioteket är allmänt, känner inte till Kalkyls data och länkar **aldrig `glaze`**.

## Regler

- **Allt som kommer in är främmande indata.** Läs bara med hjälparna i `json.h`, aldrig med `at()` eller en okontrollerad `get<T>()`. Implicita konverteringar är avstängda i nlohmann (`JSON_ImplicitConversions OFF`).
- **`Done` anropas exakt en gång.** Lokala fel har `ok == false` och koden `disconnected`, `gave_up` eller `too_large` (och `invalid_response` för ett svar som saknar det som krävs). `Link::request` anropar aldrig `done` under själva anropet: lokala fel läggs i kontextens kö. Svar och `failAll` anropas direkt i kanalens händelse.
- **`RequestTable` anropar aldrig `done` själv.** Varje metod ger ett `Step` med texterna som ska skickas och de färdiga frågorna, så att ägaren anropar dem när tabellens tillstånd är uppdaterat.
- **busy.** Frågan skickas om med nytt id efter `max(50 ms, retryAfterMs)`, eller 500 ms när fältet saknas. `project.changed` väcker alla väntande (`wakeAll`). Efter 60 s från första sändningen ges den upp (`gave_up`), också när tiden går ut under väntan.
- **Högst 256 obesvarade frågor.** Fler köas lokalt och skickas när svar kommer. En fråga större än `limits.maxMessageBytes` skickas inte (`too_large`).
- **Synk i delar.** Ryms huvudet och alla features i `kMaxPartBytes` (1 MiB minus 512 byte) går lagret som en `layer.sync`. Annars delas featurerna (kodad storlek plus ett komma, minst en per del), delarna skickas en i taget, och ett fel ger `layer.syncAbort` (utom vid `disconnected` och `unknown_sync`).
- **Link.**
  - `hello` är första frågan, och andra frågor hålls (högst 256) tills det är besvarat.
  - Ett fall eller `server.closing` ger `failAll("disconnected")` och `onDown`. Ny anslutning görs i `poll()` efter 1 s, efter `Refused` och `Permission` efter 5 s (`nextDue()` säger när). Protokoll annat än 1 och `crs_unsupported` ger `onDown` utan ny anslutning förrän nästa `start`.
  - `stop()` avslutar obesvarade frågor med `disconnected` men anropar inte `onDown`. Destruktorn kastar bara bort dem.
  - `server.closing` lämnas inte vidare till `onEvent`.
  - `serverProcessId()` är `std::int64_t`, som i `glaze_ipc`.
- **Allt går i kontextens tråd** (UI-tråden när `glaze_threads_ui` är länkat i programmet). Inga egna trådar och inga lås. En `Link` ska vara en medlem som dör före `glaze::App`, aldrig global eller statisk.
