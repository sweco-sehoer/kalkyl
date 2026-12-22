# libs/clashGeometryView

Stolpens geometri i fliken Sammanslagning, ritad i skala som en egen widget. X är åt höger och Z uppåt, sett i Stolptabell efters
riktning, med FAS2:s kedjeinfästning i origo. Widgeten tar inga inmatningar.

- **Delledarna** sitter vid kedjans ände som i beräkningen: duplex ±H, triplex den nedre i änden och de två övre ±H och +V.
- **Spänn** eller en fas utan kedjelängd ger linan i infästningen. Topplinan sitter i topplinehållarens ände, vid Spänn i infästningen.
- **Skalan** är gemensam för båda leden och täcker minst 2 m i varje led.
- **Paletten:** `Palette::Theme` (förval) följer fönstrets tema. `Palette::Sheet` ritar som Stolpgeometri i Excel-utskriften, också i mörkt läge, och används av redovisningen tillsammans med `setTitle`.
