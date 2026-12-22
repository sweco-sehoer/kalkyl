# libs/lineHeightSheet

Linhöjdsbladet i fliken Linhöjder som en egen widget. Den ritar `lineheight::Sheet` (`libs/lineHeight`) som Excel-förlagan och redigerar
inmatningscellerna. Huvudfönstret läser `lastCommit()` i `onCommit` och skriver i projektet.

## Ritningen

- Måtten räknas ur Ctx:t i logiska px: kolumnbredden är `lineheight::kColumnChars[i]` gånger bredden av siffran "0" plus `2 × gridPadX`, radhöjden är `gridRowH` och luften runt bladet är 8 px.
- `Panel::draw` ritar ytan och ramen. Därefter ritas bara de block som syns, med rullningen avdragen: blockets gula yta (`lineheight::blockFill`, stolptabellernas ton som växlar mellan blocken), cellerna (fyllning, text, ram) och blockets kraftiga ram.
- Färger, fet stil, justering, ram och glyf kommer ur `lineheight::cellLook`. Bladet behåller Excel-färgerna i mörkt läge.
- Glyfen (`StockIcon::Sum` för beräknade och `StockIcon::Sync` för länkade värden, högst 16 px) står i cellens vänsterkant och ritas med fönstrets tema i den ljusa varianten, så att den syns på de gröna cellerna också i mörkt läge.
- Fet text ritas med `Draw::withFont(c, UI, Bold)`, och en text som inte ryms kortas med "…".
- Den aktuella cellen får en ram i temats accentfärg när bladet eller textfältet har fokus.
- `contentExtent` svarar med bladets bredd och höjd plus luften i fysiska px, så rullningen täcker allt. Ett smalt fönster rullar i sidled.
- Träffen (`cellAtPoint`) räknar i samma rum som ritningen och använder `lineheight::cellAt`, så den fungerar också inne i en sammanslagen cell.

## Redigeringen

- Textfältet `Editor` (en `glaze::TextInput`) är ett ägt barn som skapas i konstruktorn och göms när det inte används.
  Det läggs över den aktuella cellen med 1 px insteg, relativt barnytan, så det följer rullningen. `canReleaseChild` vägrar att släppa det.
- Ett klick på en inmatningscell sparar en öppen cell och öppnar den nya med hela texten markerad. Enter och F2 öppnar den aktuella cellen när bladet har fokus.
- Tangenterna i textfältet (Ctrl, Alt och Cmd släpps orörda till fältet, så Ctrl+Tab går till flikarna):

| Tangent | Gör |
|---|---|
| Tab · Shift+Tab | sparar och öppnar nästa respektive förra inmatningen (`moveInput`) |
| Enter · Ner | sparar och öppnar cellen nedanför i samma kolumn, också i nästa block |
| Shift+Enter · Upp | sparar och öppnar cellen ovanför |
| Escape | kastar texten, stänger fältet och ger fokus till bladet |

- Sparningen (`endEdit`) fyrar inget när texten är oförändrad mot cellens `editText`. Annars sätts `lastCommit()` (inmatningen, blockets rad-id och texten) och `onCommit` fyras.
  - Enter, Tab, pilarna, `commitEdit()` och ett klick fyrar direkt. Svarar handlern att bladet rivits returnerar koden direkt.
  - Fokusförlusten postar händelsen (`postEvent`), som bär sin egen nyckel och text och därför aldrig slopas.
- Efter en direkt sparning hittas målcellen igen med `lineheight::findInput` på radens id och inmatningen, eftersom handlern kan ha bytt bladet med `setSheet`.
- `setSheet` följer den aktuella cellen på radens id (två block med samma Stolpnr skiljs åt). En öppen redigering står kvar med det som skrivits.
  Finns cellen inte kvar stängs fältet utan händelse.
- Skrivskyddat (`setReadOnly(true)`) öppnas textfältet skrivskyddat, så att det går att markera och kopiera i, och `onCommit` fyras aldrig.
