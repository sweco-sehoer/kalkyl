# PM: Lokal islast och fel i Excel-arket

## Sammanfattning

Kalkyl räknar som arket Lokal islast i `Linberäkning.xlsm`, med makrot `calcLokalislast` och `variationskurvor` i `5420_Verktyg.xlam`. Arket räknar lastfall III i SS-EN 50341-2-18: ett enda spann mellan två spännstolpar har is, och de andra spannen är isfria. Isspannet krymper, hängkedjorna på båda sidor dras mot isspannet och linkraften i isspannet stiger. För varje isspannslängd visas skillnadskraften F på kedjan närmast isspannet, nedhänget b i isspannet och mallnumret.

Arket och makrot har tolv fel och tveksamheter, I1 och I3–I13, och I2 är en notering om utgångsläget. Kalkyl har därför två lägen:

- **Excel** räknar exakt som arket, också felen I3 och I5–I9 och I13. Det är kontrollerat mot arket: alla 13 sparade rader stämmer med de visade talen, och de oavrundade talen stämmer relativt 1e−12.
- **Ny** är förvalt. Det rättar I3, I5–I9 och I13 och löser jämvikten exakt.

Avstegen I1, I4, I10, I11 och I12 gäller i båda lägena.

Båda lägena utgår från linkraften i lastfall 11 i Ep, som arket (I2). Läget Ny räknar linberäkningen i läget Ny, och läget Excel räknar den i läget Excel.

## I1. Linberäkningen som ligger i arbetsminnet

- **Excel:** arket läser inte bladet Linberäkning. Det räknar med den linberäkning som råkar ligga i arbetsminnet efter den senaste körningen, och skriver dessutom över makrots variabler c, D, e, x och K1.
- **Ny:** (gäller båda lägena) beräkningen räknar alltid från sin egen linberäkning, räknad om i samma ögonblick. Inga variabler delas.
- **Varför:** ändrat lindata utan omräkning, en Regleringstabell däremellan eller en ny session ger annars fel eller gamla tal, och bladet visar ändå den nya linans namn.

## I2. Utgångsläget är lastfall 11 i Ep (notering)

Det här är inget fel och ändras inte i något läge.

- Båda lägena utgår, som arket, från linkraften i lastfall 11 i Ep och räknar med linans egentyngd utan is.
- Med standardmallen är lastfall 11 vindstilla vid 0 °C utan is, och isen i beräkningen är bara den lokala islasten på isspannet.
- Ändras lastfall 11 i mallen ändras utgångsläget med det, och beräkningen ger ingen varning.
- Underlag visar lastfall 11 (namn, temperatur och islast) och linkraften H₀ som beräkningen utgår från.

## I3. Övre gräns för linkraften i isspannet

- **Excel:** den övre gränsen är linkraften vid 0 °C med is på alla spann. Är isspannet längre än normalspannet är det ingen gräns, och halveringen fastnar på den. Raden får för stor eller för liten kraft och en anmärkning.
- **Ny:** den övre gränsen är linkraften i isspannet med fasta ändar, som alltid är en gräns.
- **Varför:** när isspannet är längre än normalspannet kan linkraften i isspannet bli högre än linkraften med is på alla spann. Då är arkets gräns för låg.

## I4. Slingan som aldrig slutar

- **Excel:** (gäller båda lägena) hoppet tillbaka förbi slingans prov gör att samma tal prövas om och om igen när halveringen har nått gränsen. Arket räknar utan slut.
- **Ny:** (gäller båda lägena) slingan har ett tak på 100000 varv. Över taket får raden Error med texten "Arket fastnar här och räknar utan slut.", och de följande raderna räknas.
- **Varför:** ett program ska inte hänga sig, och användaren ska se vilken rad som inte går att räkna.

## I5. Jämvikten är ungefärlig

- **Excel:** halveringen stannar när utslaget är mindre än 0,0005 m eller när heltalsdelen av undre och övre gränsen är lika.
- **Ny:** jämvikten löses exakt med halvering på linkraften och på kedjans utslag tills intervallet är försvinnande litet.
- **Varför:** den andra stoppregeln ger en lösning som kan vara flera newton fel, särskilt med korta kedjor eller få spann.

## I6. Avhuggna tal

- **Excel:** skillnadskraften, nedhänget och mallnumret huggs av med heltalsdelen. Talen hamnar alltid på den osäkra sidan.
- **Ny:** talen sparas oavrundade och avrundas bara när de visas. F och mallnumret visas utan decimaler och b med två, avrundade bort från noll.
- **Varför:** vanlig avrundning ger det närmaste talet, och avhuggning ger systematiskt för litet värde.

## I7. Heltal för isspann och intervall

- **Excel:** minsta och största isspann och intervallet är heltal i arket. Decimaler avrundas till jämnt, tal över 32767 ger overflow och ett intervall under 0,5 blir 0 så att inget räknas.
- **Ny:** minsta och största isspann och intervallet får ha decimaler. Spannen är minsta plus steg gånger k så länge de inte är större än största. Ett spanns egen längd räknas därför exakt.
- **Varför:** spannlängder har decimaler. I läget Excel ger Kalkyl en anmärkning när arket avrundar ett värde, och ett fel när arket inte kan räkna.

## I8. Jämnt antal spann

- **Excel:** antalet isfria spann på varje sida är heltalsdelen av antalet spann minus ett, delat med två. Vid jämnt antal tappas ett isfritt spann, och vid två spann tappas det enda.
- **Ny:** sidorna räknas var för sig. Den ena sidan får heltalsdelen av antalet minus ett, delat med två, isfria spann och den andra sidan resten. F är den större sidans kraft.
- **Varför:** isspannet ligger närmast mitten och alla spann ska räknas med.

## I9. Ett enda spann

- **Excel:** med ett spann blir skillnadskraften nästan 0, och heltalsdelen av ett litet negativt tal blir −1. F kan visas som −1.
- **Ny:** med ett spann är linkraften den med fasta ändar och F är exakt 0.
- **Varför:** utan angränsande spann finns ingen kedja som kan ge efter.

## I10. Indata och bladets omfång

- **Excel:** (gäller båda lägena) bladet töms innan arket kontrollerar att minsta, största och intervall inte är noll. Kedjelängd 0 ger tomma rader, och bara 987 rader töms, så en längre körning skriver förbi området. Ett utslag lika med kedjans längd ger division med noll, och minsta större än största ger inga rader och ingen förklaring.
- **Ny:** (gäller båda lägena) indata kontrolleras före beräkningen och varje fel ger en text vid rätt fält. Inga rader räknas vid Missing eller Error. Högst 1000 rader räknas, och ett utslag lika med kedjans längd ger Error på raden. Saknar lastfall 11 namn, eller är linkraften där inte större än 0, får beräkningen Error.
- **Varför:** användaren ska se vad som är fel i stället för tomma eller gamla rader.

## I11. Utgångsläget i utskriften

- **Excel:** utskriften visar linkraft, nedhängning och mallnummer ur lastfall 7 i Ei, medan beräkningen utgår från lastfall 11 i Ep. Utskriften visar alltså en annan linkraft än den beräkningen utgår från.
- **Ny:** (gäller båda lägena) blocket Underlag visar det lastfall och den linkraft H₀ som beräkningen utgår från.
- **Varför:** siffrorna ska höra ihop med beräkningen.

## I12. Rutan "felaktig värde"

- **Excel:** en ruta med stavfel visas per rad när slingan inte nådde 0,0005 m. Raden skrivs ändå utan markering, så användaren ser inte vilken rad som är osäker.
- **Ny:** (gäller båda lägena) rutan ersätts av anmärkningen "Felaktigt värde: arket når inte 0,0005 m." på raden, och en sammanfattning visas i statusraden.
- **Varför:** ett fönster som avbryter arbetet hjälper inte, och raden ska markeras.

## I13. Värdet på π i tredjegradslösaren

- **Excel:** den trigonometriska grenen av tredjegradsekvationen räknar vinklarna med arkets π (3,1416). Det gäller linkraften vid 0 °C med is (den övre gränsen) och H₀ i andra mallar.
- **Ny:** exakt π. Läget Ny tar H₀ ur linberäkningen räknad i läget Ny.
- **Varför:** 3,1416 ger fel i femte eller sjätte siffran.

## Avsteg i båda lägena

- **I1:** beräkningen räknar alltid från sin linberäkning, räknad om i samma ögonblick.
- **I4:** slingan har ett tak, och raden får Error över taket.
- **I10:** indata kontrolleras före beräkningen, högst 1000 rader räknas, och utslaget lika med kedjans längd ger Error på raden.
- **I11:** Underlag visar utgångsläget (lastfall 11 och H₀).
- **I12:** "felaktigt värde" blir en anmärkning på raden i stället för en ruta.
- **Antal spann (I7, delvis):** måste vara ett heltal, minst 1, i båda lägena.

## Behållet som i arket

Följande är som i arket i båda lägena:

- utgångsläget: linkraften i lastfall 11 i Ep med linans egentyngd (I2)
- raka, plana spann och parabeln
- de isfria spannen lika långa som normalspannet
- Ep-stadiet
- isspannet i mitten
- en kedja för alla stolpar
- de vertikala lasterna med halva kedjevikten
- ingen vind
- ingen kontroll av utslaget mot avstånd
