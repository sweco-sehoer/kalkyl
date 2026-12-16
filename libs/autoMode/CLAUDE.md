# libs/autoMode

Automatiskt läge som rena funktioner, utan databas och GUI: sträckorna i stolptabellen, normalspannets stolpar,
panelens text, dubbletterna, markeringarna i tabellen och jämförelsen mellan Stolptabell efter och före.
Biblioteket heter `kalkyl_automode`, namnrymden `kalkyl::automode` och includes skrivs `"autoMode/auto_mode.h"`.
Det beror på `poleTable` och `anCalc` (PUBLIC) och `tableText` (PRIVATE). `projectdb` (synkningen av de automatiska
beräkningarna) och `libs/poleGrid` och huvudfönstret (panelen och tabellen) använder samma funktioner, så de visar alltid samma sak.
Planen är `doc/plans/archive/2026-11-26_Automatiskt_lage.md`, avsnitt 5–7.

| Fil | Innehåll |
|---|---|
| `CMakeLists.txt` | Biblioteket `kalkyl_automode` (testet `automode` ligger i `tests/`) |
| `auto_mode.h` | `PoleRange`, `RangeRows`, `findRange`, `coordinateSpans`, `breakAngles`, `spanPoles`, `RangeSpan`, `rangeSpan`, `RangeStatus`, `rangeStatus`, `duplicatePoles`, `RowState`, `RowCompare`, `compareAfter`, `restoreFromBefore`, `fillEmptyHeights`, `NamedRange`, `CellIssue`, `TableMarks` och `tableMarks` |
| `auto_mode.cpp` | Implementationen |

## Regler

- **Rena funktioner:** inget tillstånd, ingen I/O, inget fönster.
- **Stolpnr** jämförs exakt efter trimning (`tabletext::trimmed`). Stora och små bokstäver skiljs.
- **Sträckans fel** prövas i ordningen i planen 7.1 och har exakt de texterna; `rangeSpan` ger då inga stolpar och ett svar med bara sträckans fel.
- **Normalspannets stolpar** är raderna från första till sista stolpen, båda med, i tabellens ordning: Stolpnr, Spannlängd föreg. och Koordinat Z mark som H (`poletable::numberValue`).
  Av, Ah och LKL används inte. Gränserna är `ancalc::SpanLimits{}`.
- **Spannlängd ur koordinaterna** (`coordinateSpans`): en tom Spannlängd föreg. blir det vågräta avståndet √(ΔN² + ΔE²) till närmast föregående rad som inte är helt tom, när båda har N och E.
  Avståndet avrundas till två decimaler, så att normalspannet räknar med det tal som tabellen visar. En ifylld spannlängd gäller alltid. Tabellens första stolpe och avståndet 0 ger inget värde. `spanPoles` använder värdet, och `libs/poleGrid` visar det i cellen.
- **Brytvinkel** (`breakAngles`): en post per rad, i gon med två decimaler (`std::round(β·100)/100`), för kolumnen Brytvinkel i Stolptabell efter.
  - Formel: för stolpen *i* är *p* och *n* närmast föregående och följande rad som inte är helt tom. β = atan2(ΔN₁·ΔE₂ − ΔE₁·ΔN₂, ΔN₁·ΔN₂ + ΔE₁·ΔE₂)·200/π, där Δ₁ går från *p* till *i* och Δ₂ från *i* till *n*. Plus är högervinkel och minus vänstervinkel i tabellens ordning, i (−200, 200]: −200 skrivs som 200 och −0 som 0.
  - Ingen post för första och sista stolpen, en helt tom rad, när någon av de tre stolparna saknar N eller E (eller har ogiltig text), och när två på varandra följande punkter sammanfaller. En rad med bara Stolpnr bryter alltså kedjan.
  - Källor: `ref/Stolptabell.xlsm` (Banken: "Brytvinkel -=V.V +=H.V", gon) och `ref/vba/5420_Verktyg/Dolda_vinklar_SvK_20131216.bas`, rad 52–69 och 97–111. Excel-makrot delar med noll när N är lika på två stolpar efter varandra och ger 0 vid en hel vändning. Kalkyl räknar ut vinkeln i det första fallet och ger 200 i det andra. Inget PM behövs.
- **Jämförelsen** matchar bara på Stolpnr och gäller alla fält. Av Fas2 och Fas3 i efter jämförs med Av i före (`poletable::beforeField`), så en tom fas skiljer sig från ett ifyllt Av.
  Koordinat Z FAS2 jämförs med sin egen cell i före, som alltid är tom: ett ifyllt värde gör raden `Changed` med `changed[kZFas2]`. Talfälten jämförs som tal (44,10 = 44,1, tomt bara mot tomt) och textfälten exakt.
  En Stolpnr som finns flera gånger i före ger `Ambiguous`.
- **Återställningen** (`restoreFromBefore`): ger ändringen som skriver tillbaka före-cellens text som den står (en tom cell blir tom) i en enda cell. Bara en Changed-rad och ett fält 1-10 som skiljer sig (`changed`) ger en ändring, och Av Fas2 och Fas3 får Av ur före. Koordinat Z FAS2 töms. Stolpnr är nyckeln och återställs aldrig, och New-, Empty-, Ambiguous- och Same-rader ger inget. `libs/poleGrid` använder den för snabbmenyns Kopiera från Stolptabell före.
- **Tom Koordinat Z mark** (`fillEmptyHeights`): en rad i efter med tom Koordinat Z mark som paras med en enda rad i före (samma parning som `compareAfter`, alltså Same eller Changed) där Koordinat Z mark är ifylld får före-radens text och `zMarkPoleMate = false`. Rader utan träff, osäkra och tomma rader, rader med värde och rader där före också är tom är orörda. `PoleGrid::save()` (`libs/poleGrid`) kör den före sparningen av Stolptabell efter, så att en raderad Z mark blir före-värdet.
- **Markeringarna** (`tableMarks`): en sträcka med fel ger inga markeringar, eftersom felet visas i panelen. Dubbletter markeras alltid.
