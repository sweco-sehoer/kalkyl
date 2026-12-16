# src

Programmet `kalkyl`: `main.cpp` och fönstren. Stödbibliotek ligger i `libs/`.

| Fil/katalog | Innehåll |
|---|---|
| `CMakeLists.txt` | Bygger `kalkyl.exe`: `main.cpp` + fönstren via `glaze_add_window`, länkar GlazeUI, `glaze_threads_ui` och `libs/` (bland dem `kalkyl_ancalc`, `kalkyl_automode`, `kalkyl_poleview`, `kalkyl_lineheight`, `kalkyl_linecalc`, `kalkyl_clashcalc`, `kalkyl_sheetgrid`, `kalkyl_polegrid`, `kalkyl_lineheightsheet` och `kalkyl_localicecalc`, `kalkyl_clashgeometryview`, `kalkyl_clashreportsheet` och `kalkyl_clashsceneview` (OBJECT-bibliotek: registreringen av `LineHeightSheet`, `ClashGeometryView`, `ClashReportSheet` och `ClashSceneView` följer med in i `kalkyl.exe`), `kalkyl_poletable`, `kalkyl_xlsx`, `kalkyl_poleimport`, `kalkyl_tabletext` och `kalkyl_conductor`). PM:et `res/linberakning_excel.md` som strängkonstant `kalkyl::res::kLineCalcExcelMd` i `<build>/generated/res/linberakning_excel.h` och PM:et `res/sammanslagning_excel.md` som `kalkyl::res::kClashExcelMd` i `<build>/generated/res/sammanslagning_excel.h`, `res/lokal_islast_excel.md` som `kalkyl::res::kLocalIceExcelMd` i `<build>/generated/res/lokal_islast_excel.h` och `res/lokal_islast_karta.md` som `kalkyl::res::kLocalIceMapMd` i `<build>/generated/res/lokal_islast_karta.h` (CMake konfigureras om när en md-fil ändras). Programfilens ikon (`glaze_app_icon` ur `res/kalkyl.ico`), versionsresursen (windres ur `libs/version/version.rc.in`) och kopieringen av `res/assets.bin` till exe:ns katalog |
| `main.cpp` | `main()`: argument (UTF-8) och flaggorna `--registrera`/`--avregistrera`, systemdatabasen med reserv i minnet, städning av arbetskopior, automatisk filassociation i Release och slingan mellan projektväljaren och huvudfönstret |
| `windows/` | Alla fönster och dialoger, tre filer per fönster |

- En projektfil som argument öppnas direkt av en dold väljare. Väljaren visas först om öppningen drar ut på tiden eller misslyckas.
- Hjälpfunktionerna för argument och systemdatabas ligger i en anonym namnrymd i `main.cpp`.
