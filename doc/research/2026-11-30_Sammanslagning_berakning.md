# Sammanslagning.xlsm: beräkningen, felen och frågorna till sakkunnig

- **Datum:** 2026-11-30.
- **Syfte:** underlag för planen [doc/plans/2026-11-30_Sammanslagning.md](../plans/2026-11-30_Sammanslagning.md), som bygger sammanslagningen i Kalkyl med lägena Excel och Ny.
- **Underlag (bara `ref/`):**
  - `ref/Sammanslagning.xlsm`: bladen, cellerna och de sparade värdena;
  - `ref/vba/Sammanslagning/`: arkmodulerna;
  - `ref/vba/5420_Verktyg/`: tillägget med logiken, främst `Smsl_Blad_20160421.bas`, `Linber_Smsl_20160421.bas` (cirka 10 000 rader) och `Linber_Modul1–3_20160421.bas`, och för jämförelse `Linber_Modul1–3_20151109.bas` och `Linber_Isolatorutslag_20151109.bas`.
- **Radnummer:** ett radnummer utan filnamn gäller `Linber_Smsl_20160421.bas`. "Modul2" är `Linber_Modul2_20160421.bas` och "Blad" är `Smsl_Blad_20160421.bas`. Celler gäller bladet Sammanslagning om inget annat står.

---

## 1. Sammanfattning

- Sammanslagning.xlsm kontrollerar **ett spann** mellan två stolpar: att faslinorna inte kommer för nära varandra eller topplinorna när vinden blåser olika hårt på dem.
- Beräkningen har fem steg:
  1. faslinan och topplinan räknas i 23 lastfall i Ei- och Ep-stadiet;
  2. isolatorkedjans utslag räknas vid båda stolparna;
  3. varje lina läggs ut i 20 punkter längs spannet;
  4. det minsta 3D-avståndet söks mellan varje par av linor, med full vind på lovartslinan och 70 % på lälinan;
  5. minsta fas–fas och fas–topp jämförs med 0,007·Um och 0,006·Um, och svaret är OK eller EJ OK.
- Linberäkningens kärna (20160421) är samma räkning som i Linberäkning.xlsm (20151109).
- Jag har hittat 31 fel och märkligheter (avsnitt 4). Sexton påverkar resultatet. De viktigaste:
  - kedjans vindlast blir alltid 0;
  - stakningsmallen, stakningstemperaturen och fasens utslag avrundas;
  - π har olika värden på olika ställen;
  - fel lastfall avgör vilken lina som får full vind;
  - geometrin för triplex och duplex blir fel i vissa lägen.
- **Kalkyls läge Excel** räknar som arket, och **läget Ny** rättar felen. Avsnitt 4 säger för varje punkt hur.
- Tolv frågor går till sakkunnig (avsnitt 5).
- Arbetsboken sparar inga resultat av sig själv. De sparade värdena i `ref/Sammanslagning.xlsm` är därför inte säkert aktuella. Facit för slutavstånden tas fram genom nya körningar i Excel (planen 12.6).

---

## 2. Arbetsboken och tillägget

- **Bladen:**
  - Sammanslagning (synligt) har indatat, lastfallstabellen och knapparna.
  - De dolda bladen är resultatet, Lindata, fyra utskrifter (resultat, lastfall, isolatorutslag och linutslag) och tre blad för Dubbel.
- **Logiken** ligger i tillägget 5420_Verktyg.xlam. Arkmodulerna anropar det med `Application.Run`.
  - Två procedurer som arket anropar saknas i tillägget: `Smsl_Stp1_Vinkelenhet` och `…Stp2…`.
- **`Workbook_Open`:**
  - kontrollerar domänen, och utanför SWECO krävs ett lösenord;
  - låser bladen;
  - fyller linlistorna ur Lindata och SvK-geometrierna.
- **Utskrift:** blad 1 och 2 är spärrade för utskrift, och utskriftsbladet kräver stolptyp.
- **Inget sparas automatiskt.** Användaren klickar Beräkna, läser resultatbladet och skriver ut. Det som står i en sparad arbetsbok är resultatet av den senaste körningen före sparningen, om den alls sparades efter körningen.

---

## 3. Beräkningen steg för steg

### 3.1 Start och kontroll

1. Beräkna (`blad1_Berakna_Click`) kör `checkIndata` (rad 9241–9773).
   - Den kontrollerar talen, topplinehållarens längd (0 < L ≤ 1), kedjorna och koordinaterna.
   - Kontrollen har fel (E19).
2. `beraknaFall` (rad 739–1391) visar resultatbladet och kontrollerar att koordinaterna och bäringarna finns (rad 800–813).
3. TOPP1 och TOPP2 finns var för sig när X och Z är ifyllda på båda stolparna (rad 816–825).

### 3.2 Linberäkningen

1. **Indata:** `indata_smsl` (Modul1) läser lina 1 (topplinan, kolumn J och O) och lina 2 (faslinan, kolumn V och AA). Egentyngden står på rad 18 och brottlasten på rad 19.
2. **Lasterna:** `lastfallsamman_160421` (Modul2 rad 620–765) räknar 23 lastfall.
   - Vindtrycket är q = (qh + dqh·(max(höjd, href) − href))·Gc·Gq·Cc, med förvalen 250 N/m².
   - Vindlasten är QWc = q·M·(d + 2·t·L)/1000 och islasten I = ρ·g·π/4·((d + 2·t·L)² − d²)·10⁻⁶, där L är islastfaktorn och M vindlastfaktorn.
   - Lastfall 1 (101-G) är lasten i 107-B lagd lodrätt, minst Imin.

   | Nr | Lastfall | L | M |
   |---|---|---|---|
   | 1 | 101-G | specialfall | 0 |
   | 2–6 | 102-E … 106-E2B8 | 1 | 0 till 0,8 |
   | 7–12 | 107-B … 112-A | 1 till 0 | 1 |
   | 13–18 | 201-F … 206-C | 0 | 0 till 0,7 |
   | 19–23 | 207-C8D2 … 211-D | 0,2 till 1 | 0,7 |

3. **Lastfall 24 och 25–48:**
   - Lastfall 24 är stakningstemperaturen utan tilläggslast.
   - Lastfall 25–48 är tomma: 0 °C och bara egentyngd.
   - `ANTLASTFALL = 48` räknar alla.
4. **Ei-stadiet:** `berakning_160421` löser tillståndsekvationen för alla lastfall vid 0 °C med Ei, och med Eiv när spänningen går över σp.
5. **Transponeringen:** `transp` räknar Ep-stadiets referens ur lastfall O17 = 1, men med E-modulen från det sista Ei-lastfallet där Eiv räknades (D1, E6).
6. **Ep-stadiet** räknar samma laster med Ep. Mallen i lastfall 24 är "Mallnr vid stakningstemperatur" (J7/V7).
7. **`RESUT_160421`** skriver lastfallstabellen F23:AA75: islast, vindlast, nedhäng b, spänning, linkraft, mall och utnyttjandegrad för båda linorna.

### 3.3 Bäringen (`calcBaring`, rad 9773–10110)

- Bäringen körs när koordinaterna eller brytvinkeln ändras, inte vid Beräkna.
- Den räknar bisektrisens bäring vid varje stolpe ur stakningslinjens koordinater (AI) och brytvinkeln.
- I klartext:
  - θ är bäringen stolpe 1 → stolpe 2;
  - b₁ = θ + 100 − β₁/2 och b₂ = θ + 100 + β₂/2 gon;
  - plus är högersväng, och bisektrisen pekar åt höger i färdriktningen.
- Koden har åtta kvadrantgrenar per stolpe med π = 3,1415 och en omräkning som inte alltid hamnar i [0, 400).

### 3.4 Isolatorutslaget (`redovisaIsolatorutslag`, rad 1391–2337, ark 6)

För varje lina, stolpe, vindriktning, stadium och lastfall:

- **Krafterna:**
  - H = TECKEN·QWc·ah·n + 2·n·F·sin(β/2) + Lk·2·qvind·0,16
  - V = (I + qe)·(ah − stakmall/mall·(ah − av))·n + Gk·g + Gt·g
  - TECKEN är ±1 efter vinden, n antalet delledare, F linkraften, Gk kedjans vikt och Gt tillsatsvikten.
- **Utslaget:**
  - tan φ = ((H − 2·0,16·qvind·Lk)·Lk + 0,16·qvind·Lk²) / ((V − Gk·g)·Lk + Gk·g·Lk/2), med π tillagt vid V < 0.
  - Med 0,32 m = 2·0,16 som kedjans bredd och W = qvind·0,32·Lk är det den vanliga formeln tan φ = (H_lina + W/2)/(V_lina + Gk·g/2). qvind är dock alltid 0 (E1).
- **Topplinan:** samma formler med topplinehållarens längd och vikt, n = 1, utan tillsatsvikt, och med stolpens (eller FAS2:s) ah och av.
- **Spänn:** ah = av = 1 och en försumbar kedja. Linan fäster i kedjeinfästningen.
- **"Hängkedja antas ha samma utslag som linan"** (bara β = 0): φ = atan(TECKEN·QWc/(I + qe)).
- **Lagringen:** fasens φ skrivs som text med två decimaler och läses tillbaka (E4).

### 3.5 Linutsvängningen (`redovisaLinutslag`, rad 2337–2509, ark 7)

- Utsvängningen är utsv = atan(QWc/(I + qe)), skriven i gon med π = 3,1416 och läst tillbaka med 3,1415.
- Nedhänget skalas med (L/aₙ)², och Mall_2D = (2000/aₙ)²·b.
- Mall_3D räknas men används aldrig.

### 3.6 Linornas punkter (`calcLindata`, rad 7873–9182)

1. **Kedjans fäste** är FAS-punkten: FAS2:s koordinat plus X längs bisektrisen och Z uppåt.
2. **Linans infästning** är fästet plus Lk·sin φ längs bisektrisen och minus Lk·cos φ i höjd.
3. **Delledarna:**
   - duplex: ±AG51 längs oket, vridet med φ;
   - triplex: den nedre i kedjeänden och två övre;
   - spänn: ±AG51 längs bisektrisen.
4. **Spannet** delas vågrätt i 20 punkter.
5. **Bågen:** höjden följer parabeln med Mall_2D genom båda infästningarna.
6. **Utsvängningen:** varje punkt flyttas vågrätt, vinkelrätt mot kordan, med tan(utsv) gånger nedhänget under kordan.
7. **Linan är alltså en plan andragradskurva i 3D.** Kalkyls läge Ny mäter direkt på den.

### 3.7 Avståndskontrollen (`Smsl_Avstand`, rad 3102–5054)

- **Paren** är fas–fas (3), fas–topp (upp till 6) och topp–topp (1).
- **Lovart och lä:** för varje par och vind avgörs vilken lina som är lovartslinan, ur mittpunkterna i ett vindstilla lastfall och en referenspunkt 100 m åt höger (E11).
- **Case 1:** lovartslinan går genom 107-B till 112-A (full vind, minskande is) och lälinan genom 206-C till 211-D (70 % vind, ökande is). Alla 36 kombinationer räknas.
- **Case 2** räknas bara när ett villkor i plan visar att lovartslinan slår förbi lälinan. Då går lovartslinan genom 101-G till 107-B och lälinan genom 201-F till 206-C.
- **Stadierna:** fas–fas och topp–topp räknas i Ei/Ei och Ep/Ep, fas–topp i alla fyra kombinationerna.
- **Avståndet** är 3D-avståndet mellan varje punkt på den ena linan och varje punkt på den andra (20 × 20), för alla delledare.
- **Minimum** tas över allt.

### 3.8 Resultatet och bedömningen

- **Resultatbladet** visar per par en tabell med FALL 1–8 (stadium och vindandel) för vänster och höger vind, och minsta fas–topp och fas–fas med lastfall och "Case".
- **Bedömningen:** EJ OK när min < 0,007·Um (fas–fas) respektive 0,006·Um (fas–topp). Exakt lika är OK.
- **Topp–topp** prövas inte.
- **Informationen** säger själv att punkt mot punkt kan ge ett för stort minsta avstånd.

### 3.9 Dubbel, utskrifterna och Microstation

- **Microstation-knappen** skriver alla linpunkter och de närmaste punktparen till en textfil.
- **Dubbel** läser två sådana filer och kontrollerar två ledningar mot varandra, med kravet ur den högre spänningen.
- **Utskriftsbladen** formaterar. Ark 6 och 7 är både utskrift och mellanlager för beräkningen.

### 3.10 Det som är kontrollerat under planeringen

- **Lastfallstabellen:** en oberoende omräkning formel för formel gav alla 644 värden i F23:AA75 och J7/V7 med största relativa avvikelse 1,3·10⁻¹⁵.
- **Isolatorutslaget:** ark 6 N8 = −4760,4128883057338 återskapas exakt, men V-värdena bara med stakningsmallen avrundad till heltal (E2).
- **Linutsvängningen:** spannlängden 332,24695526357056 m och mallarna i ark 7 stämmer.
- **Bäringen:** AE27/AE38 återskapas ur AI-koordinaterna, men AI är inaktuella i provet (E17).
- **Slutavstånden** i ark 2 är inte omräknade och är kanske inte aktuella.

---

## 4. Fel och märkligheter

För varje punkt: vad Excel gör, min bedömning och varför, och hur Kalkyl hanterar den i läget Excel och i läget Ny. S-, A- och B-numren är planens avsnitt 7.

### Påverkar resultatet

**E1. Kedjans vindlast blir alltid 0.**
- **Excel:** `qvind_160421` är global (Modul1 rad 11) men skuggas av en lokal `Dim` i `lastfallsamman_160421` (Modul2 rad 625). Den globala får aldrig något värde, och termen i H och φ (rad 1622, 1714) blir 0.
- **Bedömning:** fel. Formeln är skriven för en vindlast på kedjan (0,32 m bred, med vinden i mitten) men räknar aldrig med den. Termen saknar dessutom vindriktning och lastfallets vindfaktor, som Linberäkningens isolatorutslag har (`VIND = magn_vindlast/100`).
- **Kalkyl Excel:** 0, som arket.
- **Kalkyl Ny:** W = TECKEN·M·q·0,32·Lk med linans vindtryck och linhöjd, och tan φ = (H − W/2)/(V − Gk·g/2) (S13). Parametrarna är frågor till sakkunnig (5, F2).

**E2. Stakningsmallen avrundas till heltal.**
- **Excel:** `stakmall_topp` och `stakmall_fas` är `Integer` (rad 14), så mallen avrundas till jämnt heltal i viktspannets korrektion ah − stakmall/mall·(ah − av).
- **Bedömning:** fel. Mallen är ett decimaltal, och avrundningen ändrar av för varje lastfall något.
- **Kalkyl Excel:** avrundar likadant (till jämnt).
- **Kalkyl Ny:** oavrundad (S4).

**E3. Stakningstemperaturen avrundas till heltal.**
- **Excel:** `Dim maxtemp As Integer` (Modul2 rad 632).
- **Bedömning:** fel, samma slag som D11 i Linberäkningen. Det märks bara med en temperatur som inte är heltal.
- **Kalkyl Excel:** avrundar till jämnt heltal.
- **Kalkyl Ny:** oavrundad (S5).

**E4. Fasens utslag avrundas till två decimaler.**
- **Excel:** fasens vinkel skrivs som text med `Format(…, "#0.00")` i ark 6 och läses tillbaka (rad 1743, 7450–7539). Toppens vinkel har full precision.
- **Bedömning:** fel. Ett mellanlager för utskrift påverkar beräkningen och gör den beroende av svenska inställningar.
- **Kalkyl Excel:** avrundar halvt bort från noll till två decimaler i stolpens enhet, som `Format`.
- **Kalkyl Ny:** full precision (S6).

**E5. π har olika värden.**
- **Excel:**
  - 3,1416 (O11) i GENHET, lasterna och utsvängningen till gon;
  - 3,1415 i `calcBaring`, bäringen (rad 7191, 7200) och utsvängningens återläsning (rad 7444, 7844);
  - π/2 med O11 i kvadrant 1 men 3,1415/2 i kvadrant 2–4 (rad 8973 jämfört med 9003, 9034 och 9069).
- **Bedömning:** fel. Effekten är liten men ger olika resultat för samma geometri i olika riktningar.
- **Kalkyl Excel:** samma värden på samma ställen.
- **Kalkyl Ny:** exakt π (S3).

**E6. D1: E-modulen i transponeringen.**
- **Excel:** E4 kommer ur det sista Ei-lastfallet där Eiv räknades, i ordningen 1–48 med de tomma lastfallen (Modul2 rad 585, 762), i stället för transponeringslastfallets.
- **Bedömning:** fel, samma som D1 i Linberäkningen.
  - För Dotterel i provet flyttar det stakningsmallen 0,19 % och σ i Ep upp till 0,25 %.
  - Med felet rättat blir Ep-stadiet exakt Linberäkningens.
- **Kalkyl Excel:** återger felet med alla 48 lastfall.
- **Kalkyl Ny:** transponeringslastfallets E (S1).

**E7. D4, D5 och D6.**
- **Excel:** samma kärna som Linberäkningen, med samma fel: Eiv med tomma värden vid x₀ > σp, Eiv i Ep när Ep = Ei, och `ACOS(±1)`.
- **Bedömning:** fel, beskrivna i `res/linberakning_excel.md`.
- **Kalkyl Excel:** återger dem.
- **Kalkyl Ny:** rättar dem som i Linberäkningen (S2).

**E8. Triplex med hängkedja: de övre linornas radie.**
- **Excel:** de två övre delledarna läggs på radien (Lk − AG55) vid vinkeln φ ± atan(AG51/(Lk − AG55)) (rad 8115–8320).
- **Bedömning:** fel. Avståndet från fästet till en punkt AG51 vid sidan och AG55 ovanför kedjeänden är √((Lk − AG55)² + AG51²). Felet är några mm vågrätt och cirka 2 cm lodrätt.
- **Kalkyl Excel:** som arket.
- **Kalkyl Ny:** rätt radie (S8).

**E9. Duplex vid lyft.**
- **Excel:** `Abs(cos φ)` och `Abs(sin φ)` i okets förskjutning (rad 8028–8101).
- **Bedömning:** fel när V < 0 (lyft), eftersom oket då spegelvänds.
- **Kalkyl Excel:** som arket.
- **Kalkyl Ny:** okets riktiga vridning (S9).

**E10. En bäring utanför [0, 400) gon ger ingen förskjutning.**
- **Excel:** kvadrantgrenarna (rad 7230 och framåt, 7909 och framåt) täcker bara [0, 400). `calcBaring` kan ge värden utanför, och då blir fasernas och kedjans förskjutning 0.
- **Bedömning:** fel. Det inträffar för vissa kombinationer av riktning och brytvinkel.
- **Kalkyl Excel:** porterar `calcBaring` och grenarna, och återger felet.
- **Kalkyl Ny:** bäringen räknas exakt och normeras (S7).

**E11. Lovartslinan bestäms ur fel lastfall.**
- **Excel:**
  - Referenspunkten tas ur mittpunkten på parets andra lina i lastfall 12 (112-A, med vind) i stället för 201-F (vindstilla), som kommentaren säger (rad 3181–3203).
  - Vid höger vind läses X ur lastfall n respektive i inne i slingan (rad 4177, 4180), så valet kan skifta mellan kombinationerna.
  - Vid lika avstånd används lastfall 12 (rad 4189).
- **Bedömning:** fel. Vilken lina som är lovart beror på geometrin, inte på lastfallet i slingan.
- **Kalkyl Excel:** återger valet.
- **Kalkyl Ny:** mittpunkterna i 201-F i samma stadium, en gång per par, stadium och vind. Lika inom 1 mm ger båda rollfördelningarna (S10).

**E12. Case 2-villkoret gäller bara den sista stadiekombinationen.**
- **Excel:** `caseB` sätts i slingan över stadierna, och efter slingan gäller värdet från Ep/Ep (rad 3218–3219, 3685).
- **Bedömning:** fel. Om Case 2 räknas för Ei/Ei ska bero på Ei/Ei.
- **Kalkyl Excel:** återger det.
- **Kalkyl Ny:** villkoret per stadiekombination (S11).

**E13. Etiketten "Case 2" kan stå på ett Case 1-minimum.**
- **Excel:** etiketten sätts av `caseB`, som redan kan vara sant (rad 3437, 3460).
- **Bedömning:** fel i redovisningen, inte i avståndet.
- **Kalkyl Excel:** samma etikett.
- **Kalkyl Ny:** minimumets riktiga fall (S12).

**E14. Toppen med "per fas" påslaget använder en gammal brytvinkel.**
- **Excel:** `brytvinkel_stp1/2` sätts inte för toppen (rad 1615–1619, 1789–1793, 1968–1972). Vid vänster vind gäller förra körningens värde, vid höger vind FAS3:s.
- **Bedömning:** fel. Resultatet beror på vad som räknades förut.
- **Kalkyl, båda lägena:** stolpens brytvinkel, eftersom arkets värde inte går att återge (A3).

**E15. "Samma utslag" tillsammans med "per fas".**
- **Excel:** ark 6 kolumn V skrivs över med ett enda tal (rad 1725, 1901), men läsningen väntar sig tre rader.
- **Bedömning:** fel. Det ger fel värde eller körfel.
- **Kalkyl, båda lägena:** varje fas för sig (A4).

**E16. Quadruplex saknas.**
- **Excel:** arrayen har delledare 0–2, och knappen är släckt.
- **Bedömning:** en begränsning, inget fel i det som går att välja.
- **Kalkyl, båda lägena:** Dokumentation har bara Singel, Duplex och Triplex.

### Påverkar inte resultatet, eller bara indata och visning

**E17. Inklistring av ett block.**
- **Excel:** `Worksheet_Change` jämför med enstaka celler (Blad 1500–1542). En inklistring av AE23:AE25 kopierar inte till AI och räknar inte om bäringen.
- **Bedömning:** fel. Provet är drabbat: AE27/AE38 är räknade ur gamla AI-koordinater, och bisektrisen ligger nästan längs spannet.
- **Kalkyl, båda lägena:** bäringen räknas alltid ur Stolptabell efter. Facit tar provets bäringar som indata.

**E18. Vinkelenheten.**
- **Excel:** ett byte av enhet räknar inte om bäringen, och procedurerna för enhetsbytet saknas i tillägget.
- **Kalkyl, båda lägena:** alltid gon, som Stolptabell efter.

**E19. `checkIndata`.**
- **Excel:**
  - kedjevikten för stolpe 1 kontrolleras mot längdcellen (rad 9303, 9331);
  - `IsNumeric(AD47 = 0)` är alltid sant (rad 9276);
  - stolpe 2 utan "per fas" valideras bara när AH18 ≠ 0 (rad 9436);
  - koordinatkontrollen gäller AI och inte AE.
- **Bedömning:** fel i kontrollen. Ogiltigt indata kan passera.
- **Kalkyl, båda lägena:** egna kontroller och texter (A9).

**E20. Häng-knapparna.**
- **Excel:** `Stp2_Häng` sätter stolpe 1:s per fas-knapp (Blad 1087), och ett klick på Häng skriver över topplinehållaren med 0,25 m och 20 kg (Blad 994–995, 1119–1120).
- **Kalkyl:** inga knappar skriver över värden.

**E21. Spännkedjans längd.**
- **Excel:** 0,00001 för stolpe 1 men 0,01 för stolpe 2 (rad 1538, 1585).
- **Bedömning:** ingen verkan, eftersom kedjan hoppas över vid spänn.
- **Kalkyl, båda lägena:** ingen kedja vid spänn.

**E22. Topp–topp prövas inte.**
- **Excel:** `min_avstand_topp_topp` initieras aldrig, och topp–topp visas bara i tabellen.
- **Bedömning:** troligen avsiktligt, eftersom inget krav finns (5, F6).
- **Kalkyl, båda lägena:** som arket (B3).

**E23. Död kod och felsökning.**
- **Excel:**
  - `SMSL()` (rad 591) anropar `beraknaFall` med ett argument som den inte tar;
  - `MsgBox` på rad 8491 och en tom `If` på rad 9170;
  - B2/B3/B7 på bladet;
  - Mall_3D;
  - `MsgBox ""` i Dubbel (rad 77).
- **Kalkyl:** porteras inte.

**E24. Fel meddelandetext.** Meddelandet säger "FAS3" för stolpe 2:s FAS1 (rad 774). Kalkyl har egna texter.

**E25. Visningen.**
- **Excel:**
  - U20/U23 säger alltid ">", också vid EJ OK;
  - den orange markeringen söker på delsträng, så "6,0" träffar "16,0" (rad 1317–1344);
  - linutslagsbladets kolumn AA tar `bn(1, …)` för alla linor (rad 2410, 2471, 2474);
  - vindriktningens namn motsäger varandra (rad 30–31, 1602, 3017);
  - Microstation-knappen skapar filen "False" vid avbrott.
- **Kalkyl:** egen visning. Vänster vind är TECKEN = +1, "Vänster vind (→)".

**E26. En handskriven stakningsmall för lina 1 skrivs över.**
- **Excel:** villkoret läser G6 i stället för J6 (Modul2 rad 473). Lina 2 läser rätt cell.
- **Kalkyl:** mallen räknas alltid.

**E27. 101-G räknar med Gq·Gc·Cc.**
- **Excel:** islasten i 101-G räknas med alla tre faktorerna (Modul2 rad 757), Linberäkningens is vid vindstilla bara med Gc. Texten i K23 räknas med Gc.
- **Bedömning:** oklart. Med förvalen (Gq = Cc = 1) blir det samma tal.
- **Kalkyl, båda lägena:** som arket, och konstanterna är fasta (B4).

**E28. Islastfaktorn skalar istjockleken, inte islasten.**
- **Excel:** faktorn L multiplicerar istjockleken (Modul2 rad 688–689, 714–715, 737–738). Faktorn 0,8 ger 71 % av islasten (11,93 i stället för 13,39 N/m för Dotterel).
- **Bedömning:** kan vara avsiktligt. Lastfallens namn (B8A2: 80 % B och 20 % A) tyder snarare på en andel av lasten (5, F1).
- **Kalkyl, båda lägena:** som arket, enligt användarens beslut (B1).

**E29. Temperaturen är 0 °C i alla lastfall.**
- **Excel:** kolumn G läses inte, och alla 23 lastfall räknas vid 0 °C.
- **Bedömning:** troligen avsiktligt för is- och vindlast, men det är inte dokumenterat (5, F4).
- **Kalkyl, båda lägena:** som arket (B4).

**E30. Koordinaterna som text.**
- **Excel:** AE23/AE34 i provet är text med decimalkomma och fungerar bara med svenska inställningar.
- **Kalkyl:** talen är kanonisk decimaltext.

**E31. Ingen vinkelkorrektion av linans vindlast.**
- **Excel:** linans vindlast QWc·ah används rakt av vid en vinkelstolpe. Linberäkningens isolatorutslag (`Linber_Isolatorutslag_20151109.bas` rad 261–273, version 1.5) multiplicerar med cos³(β/2) enligt SS-EN 50341-1 4.4.1.1, eftersom vinden längs bisektrisen träffar spannen snett.
- **Bedömning:** sammanslagningen är konservativ jämfört med Linberäkningen. Det kan vara ett medvetet val eller en äldre version av metoden (5, F3).
- **Kalkyl, båda lägena:** som arket (B6).

---

## 5. Frågor till sakkunnig

- **F1. Islastfaktorn (E28).** Ska faktorn i de mellanliggande lastfallen (E8B2, B8A2, C8D2 …) skala istjockleken, som arket gör, eller islasten? Med istjockleken blir 80 % av fallet 71 % av lasten.
- **F2. Kedjans vindlast (E1, läget Ny).** Läget Ny räknar W = TECKEN·M·q·D·Lk med D = 0,32 m, linans vindtryck q (med Gq·Gc·Cc) vid linhöjden och kraften i kedjans mitt.
  1. Är 0,32 m rätt bredd, och ska den bero på kedjetypen (glas, komposit, dubbelkedja)?
  2. Ska spannfaktorn Gc (0,5, gäller linan) användas för kedjan, eller SS-EN 50341-1:s faktorer för isolatorkedjor?
  3. Ska vindtrycket räknas vid infästningens höjd över mark i stället för linhöjden?
  4. Ska is på kedjan räknas?
- **F3. Vinkelkorrektionen (E31).** Ska linans vindlast vid en vinkelstolpe få cos³(β/2) som i Linberäkningens isolatorutslag?
- **F4. Temperaturen (E29).** Är 0 °C rätt för alla 23 lastfall?
- **F5. Lovart och lä.**
  - Arket ger lovartslinan 100 % vind och lälinan 70 %, och räknar aldrig den omvända fördelningen. Är det tillräckligt?
  - Är 70 % rätt andel?
- **F6. Topp–topp (E22).** Ska avståndet mellan topplinorna prövas mot något krav?
- **F7. Topplinans av.** Arket räknar topplinans utslag med faslinans ah och av (FAS2). Kalkyls läge Ny använder topplinans eget Av ur Linhöjder. Är det rätt?
- **F8. 101-G (E27).** Ska islasten vid vindstilla räknas med Gq·Gc·Cc som i sammanslagningen eller med bara Gc som i Linberäkningen?
- **F9. Case 2.** Villkoret jämför två vinklar i plan vid stolpe 2 (107-B mot 206-C). Är det rätt kriterium för när "lovartslinan slår förbi lälinan", och ska Case 2 räknas i alla stadiekombinationer?
- **F10. Kraven.** Är 0,007·Um (fas–fas) och 0,006·Um (fas–topp) hämtade ur SS-EN 50341-2-18 5.8/SE.3, och gäller de alla fem spänningsnivåerna?
- **F11. Utnyttjandegraden.** Arket färgar bara cellen när utnyttjandegraden går över 55 %. Ska det påverka bedömningen?
- **F12. Linbågen.** Arket använder en parabel (mallmetoden). Räcker det för långa spann och stora höjdskillnader, eller behövs en kedjelinje?

---

## 6. Källor i VBA:n

| Del | Fil och rader |
|---|---|
| Beräkna och kontrollen | `Blad6.cls` rad 50–59, `checkIndata` rad 9241–9773 |
| Huvudflödet | `beraknaFall` rad 739–1391 |
| Linberäkningen | `indata_smsl` (Modul1), `lastfallsamman_160421` (Modul2 rad 620–765), `berakning_160421`, `transp`, `RESUT_160421` (Modul2) |
| Bäringen | `calcBaring` rad 9773–10110 |
| Isolatorutslaget | `redovisaIsolatorutslag` rad 1391–2337 |
| Linutsvängningen | `redovisaLinutslag` rad 2337–2509 |
| Linornas punkter | `calcLindata` rad 7873–9182, `Smsl_Lastfall_Faslina` rad 7168–7585, `Smsl_Lastfall_Topplina` rad 7585–7873 |
| Avståndet | `Smsl_LINOR` rad 2954–3102, `Smsl_Avstand` rad 3102–5054 |
| Resultatet | `beraknaFall` rad 1165–1380 |
| SvK-geometrierna | `get_SvK_geometri_value_v2` rad 2611–2888, `addStolpgeometrier_Smsl` rad 2890 |
| Arkens händelser | `Smsl_Blad_20160421.bas` (spänningsnivåerna rad 1208–1251, faskonfigurationen rad 53–86, Häng och Spänn rad 948–1207) |
| Dubbel | `beraknaFall_Dubbel` rad 45, `read_Smsl_Dubbelledning` rad 290, `Smsl_Avstand_Dubbel` rad 5054 |
| Jämförelsen med Linberäkningen | `Linber_Modul1–3_20151109.bas`, `Linber_Isolatorutslag_20151109.bas` rad 240–380 |
