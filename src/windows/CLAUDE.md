# src/windows

Fönster och dialoger i GlazeUI:s 3-filsmetod (avsnittet `three-files` i GlazeUI:s `MANUAL.md`).

## Tre filer per fönster

- `<namn>.h` har klassen. `#pragma region GlazeBuilder` tillhör editorn.
- `<namn>.glazeui` har layouten i `initializeComponent()`. Inga handkodade layouter utanför den. Rader i tabeller fylls i koden.
- `<namn>.cpp` har den egna koden, en medlemsfunktion per event.
- Ett nytt fönster läggs till med `glaze_add_window` i `src/CMakeLists.txt`.
- Klassen ligger utanför namespace, eftersom GlazeBuilder bara läser okvalificerade klassnamn (`MainWindow::MainWindow()`).
- Fönstret ska gå att öppna i GlazeBuilder och förhandsgranskas.

## Utseende

- Slate med temat Windows, satt i varje toppfönsters `onLoad` med `kalkyl::appearance::apply`.
- Varje `.glazeui` har designraden `// glazeui-design: ui=Slate theme=slate(Windows) style=0 lang=sv`.
- Σ (`StockIcon::Sum`) betyder ett uträknat värde och Sync ett automatiskt eller länkat. Ett förval visas dämpat.
- Radtonen växlar mellan alfa 64 och 52. Lila är före ombyggnad, rosa är efter.
- `syncBtn` adopteras före `themeBtn`, så att den står till vänster om lägesknappen.

## Livslängd och trådar

- `Worker`-medlemmar står sist i klassen, så att de rivs först.
- Ett postat anrop skyddas av `alive_`. En tabell byggs aldrig om mitt i sin egen händelse.
- `stopPoleMate` river kontrollern, förfrågaren och länken i den ordningen, före `glaze::App`. Den körs när stängningen är bekräftad i `onClosing`.
- 3D-scenen i `clash_span_dialog` byggs första gången fliken visas, i pump-svansen, så att ritytan har fått sin storlek.

## Huvudfönstret

- **Sparning:** varje ändring sparas direkt i arbetskopian och publiceras med Ctrl+S eller automatisk sparning.
- **Omräkning:** en sparad ändring i en stolptabell ger `refreshAutomatic`, som kör `refreshLineHeights` och `refreshClash` sist. `refreshClash` körs också efter en ändring i Dokumentation, Linhöjder och Sammanslagning.
- **Dokumentation:** raderna står i `kByggPmRows` och hittas på nyckeln (`defIndexForKey`, `shownRowOfKey`), aldrig på ett fast radnummer.
- **Automatiska beräkningar** är vanliga beräkningar märkta med `automatic`. De visas skrivskyddade, och en kopia blir en vanlig, lös beräkning.
- **Skrivskyddat projekt:** cellerna låses och ändringsknapparna släcks. Filtret, Visa förändrade, Beräkna och detaljfönstret fungerar ändå.
- **Kopiera från Stolptabell före…** tar bort linhöjder, sammanslagningens indata per rad och Koordinat Z FAS2. Frågan före måste nämna allt som försvinner.
- **Förval** skrivs bara i ett nytt projekt (`ProjectDb::created()`), aldrig i ett befintligt.

## Sammanslagning och Lokal islast

- Sammanslagningen länkar värden ur Stolptabell efter och Linhöjder men skriver aldrig dit. Tom text eller samma tal som det länkade länkar igen.
- Ett spann visar ett svar bara när dess signatur finns i `clashCache_`. Räkningen går i `clashWorker_`, en i taget och bara när fliken är framme.
- `fillClashSpans` skriver rad för rad och rör inte cellen som redigeras.
- Lokal islast erbjuder bara spannen bland de förändrade stolparna ±2.

## Synken mot PoleMate

- Fel visas bara i glyfen, tooltipen och menyns statusrad, aldrig i en ruta.
- En synk är ingen projektändring: bokföringen sparas med `LinkWrite::Quiet`. Bara Koppla och Koppla från är ändringar.
- `syncTimer_` är den enda timern, en engångstimer till det tidigaste av kontrollerns och länkens `nextDue`.
- En ändring som påverkar det som synkas anropar `notifyPoleMate`.
- Visa i PoleMate flyttar bara kartan, aldrig PoleMates fönster.
- En höjd som hämtas automatiskt skrivs bara i en rad som fortfarande är märkt `zMarkPoleMate`.

## Dialogerna

- `NormalSpanDialog` och `LineCalcDialog` sparar själva i projektet. `PoleImportDialog` skriver inte: huvudfönstret sparar efter OK.
- Importen byter bara raderna i Stolptabell före. Sträckorna, läget, Stolptabell efter och Dokumentation rörs inte.
- I läget Ny visar Pi-cellen i Linberäkning tecknet π, låst, men kopieras som exakt π (D10).
