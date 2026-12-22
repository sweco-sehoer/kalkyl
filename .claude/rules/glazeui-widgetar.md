---
paths:
  - "libs/{lineHeightSheet,clashGeometryView,clashReportSheet,clashSceneView}/**"
---

# Egna GlazeUI-widgetar

- Biblioteket är ett OBJECT-bibliotek. Länkaren stryker annars registreringen `GLAZE_REGISTER_WIDGET` ur ett statiskt bibliotek.
- Registreringen står i `.cpp`-filen inne i namnrymden, med det okvalificerade klassnamnet: `GLAZE_REGISTER_WIDGET("lineheightsheet", LineHeightSheet)`. Makrot gör klassnamnet till ett variabelnamn.
- Medlemsraden i `.glazeui`-regionen skriver hela namnrymden (`kalkyl::lineheightsheet::LineHeightSheet linBlad;`), så att verktygen hittar klassen i registret.
- Med `-DGLAZE_TOOLS=ON` (presetet `tools`) länkar bibliotekets `CMakeLists.txt` in det i `glaze-render` och `GlazeBuilder`. Innehåll som sätts i koden syns inte där.
- VS Code-tillägget och den medföljande GlazeBuilder ritar en ruta med klassnamnet. Det är väntat.
- Widgeten sparar inget själv. Fönstret läser och skriver i projektet.
- Innehållet byggs av rena funktioner som testas utan fönster. Bildtestet ritar i ett dolt fönster, skriver bilden i `KALKYL_PROV_DIR` och svarar 77 utan skärm.
