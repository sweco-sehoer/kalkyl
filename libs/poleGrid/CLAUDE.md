# libs/poleGrid

Stolptabellen i en GlazeUI DataGrid, delad av Stolptabell före och Stolptabell efter. I efter har den dessutom filtret
Förändrade ±2/Alla med grå rader, Visa förändrade och Kopiera från Stolptabell före. Excel-markeringen kommer ur `libs/sheetGrid`
och vyn ur `libs/poleView`. Planen för filtret är `doc/plans/archive/2026-11-27_Filter_stolptabell_efter.md`.

## Regler

- **Fönstret äger projektet.** `PoleGrid` håller raderna (`rows_`) och det senast sparade (`saved_`) och frågar `PoleGridHost` om allt annat. `polesChanged` körs efter varje lyckad sparning som skrev något, och `poleRenamed` före den.
- **Inga layouter i koden.** Tabellen och kolumnerna står i `.glazeui`. `PoleGrid` styr en befintlig `DataGrid`.
- **Kolumn är inte fält.** DataGrid och `SheetGrid` talar om tabellens kolumner. Översätt med `fieldOf` och `columnOf`. `cellText`, `cellLook` och `restoreCell` tar fältet, och -1 är radera-kolumnen.
- **`cellLook`** är en ren funktion och enda stället för färger och tooltips. Ett fel eller en osäker Stolpnr vinner över jämförelsen med före. Tooltipens ordning är fel, jämförelse, uträkning, not.
- **Uträknade värden** (spannlängd ur koordinaterna, Brytvinkel) lagras aldrig i modellen, som har kvar den tomma texten. Ett uträknat värde som bekräftas oförändrat förblir uträknat.
- **En koordinat som bekräftas som den visas** ("70,500" när "70.5" är lagrat) behåller sin lagrade text, så att utfyllnaden inte blir en ändring.
- **Brytvinkel** är en låst kolumn utan fält: ingen inklistring, Delete eller Ctrl+X, och ingen jämförelse med före. Ctrl+C kopierar den som den visas.
- **Koordinat Z FAS2** är alltid tom i före, så ett ifyllt värde räknas som en ändring, och Kopiera från Stolptabell före tömmer cellen.
- **Märket från PoleMate** (`PoleRow::zMarkPoleMate`) nollas när värdet skrivs om. `changeHeights` är fönstrets väg att skriva hämtade höjder.
- **Tom Koordinat Z mark i efter:** `save()` kör `automode::fillEmptyHeights` först, så att en raderad Z mark blir värdet i före. `dirty()` räknar med samma ifyllnad.
- **Radernas id:** `save()` kör `poletable::assignRowIds` före jämförelsen och `savePoles`, så att tabellen och projektet har samma id. En ny väg som skapar rader måste sluta i `save()`.
- **Sparningen** sker direkt vid varje ändring, bara när `rowsToSave` skiljer sig från det sparade. Misslyckas den postas en omläsning bakom `alive_`.
- **`setLooks`** måste följa efter `setRows` och varje strukturell ändring (`fill`), eftersom `DataGrid::setRows` nollar cellinställningarna.
- **Skrivskyddat** låser cellerna och tar bort papperskorgarna. Filtret och Visa alla rader fungerar ändå.

## Vyn och modellen

- **Modellen** är `rows_`. Filtret ändrar den aldrig.
- **Vyn** (`view_`) är raderna i DataGrid: `Pole`, `Hidden` (en grå rad för minst två dolda) eller `Blank` (den tomma raden sist). Allt `SheetGrid` och DataGrid talar om är vyns rader. Översätt med `poleview::modelRow`, `viewRowOf` och `visibleViewRow`.
- **Utan jämförelse** (Stolptabell före) är vyn identiteten.
- **Strukturella ändringar** sätter vyn själva, eftersom modellens index flyttas. `applyEdits` och en ny stolpe i den tomma raden behåller formen med `resizeView` och kör sedan `refreshView`, så att markeringen stämmer.

## De grå raderna

- En grå rad är en vanlig rad med `Editor::None`. `RowKind::Category` och `RowKind::Blank` duger inte, eftersom de fäller ihop eller inte ritar text.
- `SheetShape::hiddenRow` pekar ut dem. De markeras, målas och ändras aldrig, och kopiering, Delete och Ctrl+X hoppar över dem.
- Radera rader… och papperskorgen tar bara synliga stolpar. Är de inte i följd säger frågan att dolda rader däremellan inte raderas.

## Ombyggnaden av vyn

- **Aldrig mitt i en händelse eller en redigering.** `EventScope` räknar händelserna (`inEvent_`). `refreshView` bygger om direkt när inget pågår och postar annars ombyggnaden, högst en åt gången, bakom `alive_`.
- En ny händelsehanterare behöver en `EventScope`. `committed`, `keyDown` och `mouseUp` postar dessutom en väntande ombyggnad sist.
- **`setFilter`** bygger om direkt och får aldrig anropas ur tabellens egen händelse.
- **Radhöjden** är `owner_.style().gridRowH`. Sätts en ikonstorlek på tabellen blir rullningen fel.
- **`showChanged`** mäter synfältet genom att rulla längst ned, vilket kräver ett öppet fönster.

## Kopiera från Stolptabell före

- Gäller bara cellen under pekaren vid högerklicket (`menuCell_`), aldrig markeringen.
- **`GridProbe`** når den skyddade `glaze::Table::columnAt` genom en pekare till medlem, eftersom DataGrid saknar en publik fråga om kolumnen under pekaren (kontrollerat i GlazeUI v0.16.1). Signaturen kan ändras när GlazeUI uppgraderas. Ta bort `GridProbe` när GlazeUI får en publik fråga.
- `columnAt` tar fönstrets fysiska px, alltså `ContextMenuArgs::x` som den är. Raden tas separat ur `rowAt` med `fromWindow`.

## Inklistringen när vyn har grå rader

- `PoleGrid` tar över i `pasteBlock` och planerar mot modellens form. Blocket skrivs i modellens rader i följd från ankaret, också i dolda rader, och rader under tabellen blir nya.
- Kopiering och inklistring är med flit inte symmetriska: kopieringen hoppar över grå rader, som Excel med ett filtrerat område.
