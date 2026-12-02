# PM: Sammanslagningen och fel i Excel-arket

## Sammanfattning

Kalkyl räknar som arket Sammanslagning i `Sammanslagning.xlsm`, med makrona i `5420_Verktyg.xlam`. Arket och makrona har fel, S1–S16 nedan. Kalkyl har därför två lägen:

- **Excel** räknar exakt som arket, också felen. Det är kontrollerat mot arkets mellanled (lastfall, isolatorutslag och linutsvängning) och mot slutavstånden i de körningar som användaren tagit fram i Excel. Kedjans längd och vikt per fas gäller också här.
- **Ny** rättar S1–S12 och räknar dessutom kedjans vindlast (S13), det exakta minsta avståndet (S14), topplinans utslag med topplinans Av (S15) och kedjans riktning vid lyft (S16). Ny är förvalt.

Läget Ny ger därför oftast något större utslag än Excel, eftersom kedjan får vind, och något mindre minsta avstånd, eftersom avståndet mäts exakt mellan linbågarna i stället för mellan 20 punkter per lina. När linan nästan lyfter kedjan kan skillnaden vara flera meter (S16). Övriga skillnader är små och märks mest vid vinkelstolpar, triplex med hängkedja och stakningsmallar som inte är heltal.

## S1. E-modulen i transponeringen

- **Excel:** använder E-modulen från det sista Ei-lastfallet där Eᵢᵥ räknades, också bland de 24 tomma lastfallen, inte transponeringslastfallets.
- **Ny:** använder transponeringslastfallets E-modul.
- **Varför:** transponeringen gäller tillståndet i transponeringslastfallet. Felet flyttar stakningsmallen och spänningen i Ep något.

## S2. Fel i kärnan som i Linberäkningen

- **Excel:** samma fel som D4, D5 och D6 i Linberäkningen: Eᵢᵥ med tomma värden, Eᵢᵥ i Ep-stadiet när Eₚ = Eᵢₖ och arccos av 1 och −1.
- **Ny:** rättar dem som i Linberäkningen.
- **Varför:** se `res/linberakning_excel.md`.

## S3. π har olika värden

- **Excel:** 3,1416 i vinkelomräkningen, lasterna och utsvängningen till gon, men 3,1415 i bäringen och i återläsningen av utsvängningen. Kvadrantgrenarna blandar också de två värdena.
- **Ny:** exakt π överallt.
- **Varför:** samma geometri ska ge samma resultat i alla riktningar.

## S4. Stakningsmallen avrundas till heltal

- **Excel:** mallen lagras i en heltalsvariabel och avrundas till jämnt tal i viktspannets korrektion.
- **Ny:** mallen används oavrundad.
- **Varför:** mallen är ett decimaltal, och avrundningen ändrar viktspannet i varje lastfall något.

## S5. Stakningstemperaturen avrundas till heltal

- **Excel:** temperaturen lagras i en heltalsvariabel och avrundas till jämnt tal.
- **Ny:** temperaturen används som den skrevs.
- **Varför:** avrundningen är inte avsiktlig. Det märks bara med en temperatur som inte är heltal.

## S6. Fasens utslag avrundas till två decimaler

- **Excel:** fasens isolatorutslag skrivs som text med två decimaler på ett utskriftsblad och läses tillbaka. Toppens utslag har full precision.
- **Ny:** full precision för både faser och topp.
- **Varför:** ett mellanlager för utskrift ska inte påverka beräkningen, och det gör den beroende av svenska inställningar.

## S7. Bäringen och bäringar utanför 0–400 gon

- **Excel:** bäringen räknas med π = 3,1415 och kvadrantgrenar som kan ge värden utanför 0–400 gon. Då träffas ingen gren och förskjutningen längs bisektrisen blir 0.
- **Ny:** bäringen är bäringen mellan stolparna plus 100 gon med halva brytvinkeln, räknad exakt och normerad till 0–400 gon.
- **Varför:** förskjutningen får aldrig bli 0 av ett räknefel i riktningen.

## S8. Triplex med hängkedja

- **Excel:** de två övre delledarna läggs på radien kedjelängd minus vertikalt avstånd.
- **Ny:** radien är √((kedjelängd − vertikalt avstånd)² + horisontellt avstånd²).
- **Varför:** det är avståndet från kedjans fäste till punkten. Felet är några millimeter vågrätt och omkring 2 cm lodrätt.

## S9. Duplex vid lyft

- **Excel:** okets förskjutning räknas med absolutbeloppet av cos och sin, så oket spegelvänds när kedjan lyfts.
- **Ny:** okets riktiga vridning.
- **Varför:** vid lyft pekar kedjan uppåt och oket ska följa den.

## S10. Lovartslinan

- **Excel:** referenspunkten för vilken lina som är lovart tas ur lastfall 112-A i stället för 201-F, och vid höger vind läses fel lastfall i slingan.
- **Ny:** lovart avgörs en gång per par, stadium och vind ur linornas mittpunkter i 201-F. Är avstånden lika inom 1 mm räknas båda rollfördelningarna.
- **Varför:** vilken lina som är lovart beror på geometrin, inte på lastfallet i slingan.

## S11. Villkoret för Case 2

- **Excel:** villkoret räknas i slingan över stadierna, och efter slingan gäller värdet från den sista kombinationen (Ep/Ep) för alla.
- **Ny:** villkoret räknas för varje stadiekombination.
- **Varför:** om Case 2 ska räknas för Ei/Ei ska det bero på Ei/Ei.

## S12. Etiketten Case 2

- **Excel:** etiketten Case 2 kan sättas på ett minsta avstånd som kommer från Case 1.
- **Ny:** etiketten visar minimumets riktiga fall.
- **Varför:** redovisningen ska visa varifrån värdet kommer. Själva avståndet påverkas inte.

## S13. Kedjans vindlast

- **Excel:** vindlasten på isolatorkedjan blir alltid 0, eftersom variabeln skuggas av en lokal variabel och aldrig får något värde. Termen saknar också vindriktning och lastfallets vindfaktor.
- **Ny:** vindlasten är tecknet för vindriktningen gånger lastfallets vindfaktor, linans vindtryck, kedjans bredd 0,32 m och kedjans längd. Den verkar i kedjans mitt. Vid spänn och för kryssrutan Hängkedjan har samma utslag som linan räknas ingen kedjevind. Is på kedjan räknas inte.
- **Varför:** formeln i arket är skriven för en vindlast på kedjan men räknar aldrig med den. Bredden, vindtrycket och höjden är frågor till sakkunnig.

## S14. Minsta avståndet mellan linorna

- **Excel:** minsta avståndet mäts mellan 20 punkter per lina och spann. Arket säger själv att det verkliga minsta avståndet kan vara mindre.
- **Ny:** minsta avståndet mäts exakt mellan linbågarna, inom 0,001 mm. Svaret är aldrig mindre än det verkliga avståndet.
- **Varför:** linbågen är en andragradskurva, och avståndet mellan två sådana går att bestämma exakt.

## S15. Topplinans utslag

- **Excel:** topplinans isolatorutslag räknas med Av Fas2.
- **Ny:** topplinans utslag räknas med topplinans Av, länkad ur fliken Linhöjder eller skriven i stolptabellen, eller med Av Fas2 när kryssrutan Av FAS2 är ikryssad. Saknas den används Av Fas2, och spannet visar det.
- **Varför:** toppen hänger inte på samma viktspann som mittfasen.

## S16. Kedjans riktning vid lyft

- **Excel:** kedjan vänds uppåt först när hela den lodräta kraften V är negativ, trots att utslaget räknas med V minus halva kedjans tyngd. Däremellan får kedjan fel riktning, mot vinden.
- **Ny:** kedjan vänds uppåt när V minus halva kedjans tyngd är negativ.
- **Varför:** kedjan ställer sig i den riktning där kraften från linan, vinden och halva kedjans tyngd drar. Felet gav både för stora och för små avstånd.

## Avsteg i båda lägena

Kalkyl gör detta annorlunda än arket i båda lägena.

- **A1. Kedjans längd och vikt:** per stolpe och fas. Arket har ett värde för alla faser. Med lika värden ger Kalkyl arkets tal.
- **A2. Ah, Av och brytvinkel:** ur Stolptabell efter. Av är alltid per fas, med stolpens Ah och brytvinkel. Arket har dem som inmatning och "per fas" som tillval.
- **A3. Topplinans brytvinkel:** stolpens brytvinkel. Arket använder en gammal brytvinkel från förra körningen när "per fas" är påslaget.
- **A4. Samma utslag och per fas:** varje fas för sig. I arket skriver de över varandra och ger fel värde eller körfel.
- **A5. Linhöjd:** per spann ur fliken Linhöjder (mittfasen för faslinan, topplinan för topplinorna), och 25,0 m när den saknas, med en anmärkning. Arket har en höjd per lina.
- **A6. Spannlängd och höjdskillnad:** ur koordinaterna. Arkets manuella spannlängd ger höjdskillnaden 0. Utan koordinater kan spannet inte räknas.
- **A7. Topplina höger:** TOPP2 räknas med topplina höger när den är en egen lina. Arket räknar TOPP2 med lina 1.
- **A8. Topplina på bara ena stolpen:** spannet kan inte räknas, med orsaken. Arket hoppar tyst över toppen.
- **A9. Kontroller av indata:** egna kontroller och texter. Arkets kontroll har fel och släpper igenom ogiltigt indata.
- **A10. Stakningslinjen:** alltid FAS2. Arket låter den skilja sig.
- **A11. Vilka spann som räknas:** bara spann där båda stolparna är ifyllda. Arket räknar ett spann i taget när det matas in.
- **A12. Topplinehållaren och samma utslag:** per stolpe. Arket har en topplinehållare och en kryssruta för båda stolparna i spannet.
- **A13. Länkade värden:** linhöjderna och Av hämtas ur Linhöjder och Stolptabell efter och visas med en länksymbol. Ett eget värde i fliken Sammanslagning gäller bara sammanslagningen. Arket har bara inmatade värden.

## Behållet som i arket

Följande räknar Kalkyl som arket i båda lägena. Det är inte prövat mot standarden.

- **B1. Islastfaktorn** skalar istjockleken, inte islasten. Faktorn 0,8 ger därför omkring 71 procent av islasten. Frågan går till sakkunnig.
- **B2. Lovart och lä:** lovartslinan får 100 procent och lälinan 70 procent, med en rollfördelning per par och vind (utom vid lika avstånd, S10).
- **B3. Topp–topp** visas men prövas inte mot något krav.
- **B4. Lastfall 101-G** räknas med alla tre faktorerna Gq, Gc och Cc, och temperaturen är 0 °C i alla lastfall. Konstanterna är arkets förval och går inte att ändra.
- **B5. Kraven** är 0,007 gånger Um och 0,006 gånger Um, och ett avstånd exakt lika med kravet är godkänt.
- **B6. Ingen vinkelkorrektion:** linans vindlast räknas inte om med cos³ av halva brytvinkeln vid vinkelstolpar, som Linberäkningens isolatorutslag gör. Frågan går till sakkunnig.
- **B7. Linbågen** är en parabel enligt mallmetoden, ingen kedjelinje.

## Redovisningen i detaljfönstret

Fliken Redovisning i Visa spannet… följer utskriften i arket (bladet Sammanslagning utskrift). Kalkyl gör detta annorlunda, i båda lägena.

- **V1. Jämförelsen mot kravet:** Excel skriver alltid ">", också när avståndet är för litet, och skriver 6,0 som "6". Kalkyl skriver "<" när avståndet är för litet och alltid en decimal på minsta avståndet.
- **V2. Mörkorange celler:** Excel färgar en cell när dess text innehåller minimum, så "16,0" färgas vid minimum 6,0. Kalkyl jämför hela talet med en decimal.
- **V3. Spannlinjen:** Excel ritar strecket för fas–fas 18 punkter för långt åt höger på utskriften. Kalkyl ritar det rätt, och inom linjens ändar. Tooltipen har det verkliga läget.
- **V4. Topplinehållaren** står per stolpe, som i stolptabellen (A12). Utskriften har en för båda stolparna.
- **V5. Sidolisterna:** namnen på blocken (Lindata, Koordinater, Stolpe, Geometri och Stolpgeometri) står vågrätt i mörkgrå rubrikrader. Utskriften har lodrät text i smala kolumner.
- **V6. Stakningslinjen** har samma koordinater som kedjeinfästningen FAS2 (A10).
- **V7. Nytt på bladet:** spannlängden räknas ur koordinaterna, och höjdskillnaden, beräkningsläget, topplinehållarens längd och vikt, topplinans av och kryssrutan för samma utslag visas. Logga, sidfot och utskrift finns inte.
