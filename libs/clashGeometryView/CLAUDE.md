# libs/clashGeometryView

Ritningen av stolpens geometri i fliken Sammanslagning som en egen GlazeUI-widget, `kalkyl::clashgeometryview::ClashGeometryView` (`kalkyl_clashgeometryview`).
Den ritar den valda stolpen i skala, sedd i Stolptabell efters riktning: X åt höger och Z uppåt, med FAS2:s kedjeinfästning i origo.
Widgeten sparar inget och tar inga inmatningar. Huvudfönstret ger den geometrin med `setGeometry` i `updateClashSelection` (stolpen i stolptabellens aktuella spalt).

| Fil | Innehåll |
|---|---|
| `CMakeLists.txt` | OBJECT-biblioteket `kalkyl_clashgeometryview` (länkar bara `glaze`) och länkningen in i `glaze-render` och `GlazeBuilder` |
| `clash_geometry_view.h` | `Point`, `PoleGeometry` (FAS1, FAS3, TOPP1 och TOPP2, Spänn, kedjans längd per fas, topplinehållarens längd och delledarna), ritningens delar (`Part`, `Segment`, `Dot`, `Label`, `Drawing`), den rena `buildDrawing`, paletten `Palette` och `ClashGeometryView : glaze::Panel` med `setGeometry`, `geometry`, `setPalette`, `palette`, `setTitle` och `title` |
| `clash_geometry_view.cpp` | Registreringen, `buildDrawing` och ritningen |

## Ritningen

- **`buildDrawing`** är ren och utan fönster, och testas i `tests/clashgeometryview_test.cpp`.
  - Fasernas infästningar (FAS2 alltid i origo) är punkter utan linjer mellan dem.
  - Hängkedjan hänger rakt ned sin längd per fas. Spänn eller en fas utan längd ger linan i infästningen.
  - Delledarna sitter vid kedjans ände som i beräkningen: duplex ±H, triplex den nedre i änden och de två övre ±H och +V, med ett tunt ok mellan dem.
  - Topparna får topplinehållaren rakt ned och topplinan i dess ände (vid Spänn i infästningen).
  - Etiketten står ovanför fasens högsta punkt. Gränserna täcker alla punkter.
- **`draw`**: rubrikraden, axlarna genom FAS2 i temats kantfärg, delarna i en gemensam skala (minst 2 m i varje led, luft runt om), etiketterna och en skalstock (1, 2 eller 5 gånger en tiopotens, ungefär en femtedel av bredden).
  Infästningarna och linorna har textfärgen, kedjorna och topplinehållarna accentfärgen och topplinorna en ring. Utan geometri står en upplysning mitt i ytan.
- **Paletten och rubriken:** `Palette::Theme` (förval) ritar med fönstrets tema, som i fliken Sammanslagning. `Palette::Sheet` ritar som Stolpgeometri i Excel-utskriften, också i mörkt läge: ljusorange yta (FCD5B4), FAS som blå (0000FF) och TOPP som röda (FF0000) prickar, svart text och grå axlar. `setTitle` lägger en vit ruta med fet text uppe till vänster ("Stp 379") i stället för förklaringsraden, och ritningen börjar under den. Tom rubrik och Theme ger ritningen som förut. Redovisningen (`libs/clashReportSheet`) använder Sheet med rubriken.
- **Registreringen** är som för `LineHeightSheet`: OBJECT-bibliotek, `GLAZE_REGISTER_WIDGET("clashgeometryview", ClashGeometryView)` inne i namnrymden, och medlemsraden i `.glazeui`-regionen skriver hela namnrymden.
  Med `-DGLAZE_TOOLS=ON` ritar glaze-render widgeten, men utan geometri, eftersom den sätts i koden.

## Tester

`tests/clashgeometryview_test.cpp` (ctest `clashgeometryview`) provar `buildDrawing` och ritar två bilder i ett dolt fönster, `geometri.png` (triplex med häng och kedjan per fas), `geometri_spann.png` (Spänn) och `geometri_blad.png` (paletten Sheet med rubriken Stp 379, där orange, blå, röd och vit färg räknas i bilden), i `KALKYL_PROV_DIR`. Utan skärm hoppas bilderna över.
