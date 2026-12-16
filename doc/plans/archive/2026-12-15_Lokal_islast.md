# Lokal islast: skillnadskraften på hängkedjan när ett spann har is

- **Datum:** 2026-12-15, reviderad 2026-12-16 efter användarens svar (1.1): utgångsläget, förvalet 10 N/m, Lokal islast i ByggPM och islastkartan.
- **Status:** ✅ klar i version 0.10.0, handtestad. Ändringarna efter handtestet står i avsnitt 0.
- **Version:** 0.10.0.
- **Grund:** commit 92c4292 (0.9.0). Projektdatabasen har steg 1–12, och alla är committade. Lokal islast blir steg 13. Den nya raden i Dokumentation behöver inget steg (10.4).
- **Underlag:**
  - `ref/Linberäkning.xlsm`: bladen "Lokal islast" (ark 9, `sheet9.xml`) och "Lokal islast utskrift" (ark 10, `sheet10.xml`), med celler, kontroller och sparade värden.
  - `ref/vba/5420_Verktyg/Linber_Lokalislast_20151109.bas`: beräkningen, 243 rader.
  - `ref/vba/5420_Verktyg/Linber_Modul1_20151109.bas`, `Linber_Modul2_20151109.bas`, `Linber_Modul3_20151109.bas` och `Linber_Blad_20151109.bas`: linberäkningens kärna och arkens händelser.
  - `ref/vba/Linberäkning/Blad11.cls` och `Blad12.cls`: arkmodulerna för de två bladen.
  - `C:/Users/sehoer/Source/PDF/SS_EN_50341_2_18_2023/`: standarden SS-EN 50341-2-18 som text och sidbilder (1.3).
  - Utkastet till islastkartan i scratchpad: `C:/Users/sehoer/AppData/Local/Temp/claude/s/317019032061/scratchpad/islastkarta.py` och `islastkarta.svg`. Koordinaterna står också i bilaga 19, så att planen räcker om utkastet försvinner.
- **Radnummer:** ett radnummer utan filnamn gäller `Linber_Lokalislast_20151109.bas`. "Blad" betyder `Linber_Blad_20151109.bas` och "Modul3" betyder `Linber_Modul3_20151109.bas`.
- **Bindande:** följande följs ordagrant:
  - API:t i avsnitt 11
  - lagringen i 10
  - avstegen och modellen i 5
  - fälten och källorna i 6
  - texterna i 7.7 och 7.8
  - raden i Dokumentation i 7.9
  - facit i 12

  Behöver ett paket ändra en signatur säger det till i rapporten, och samordnaren beslutar.

---

## 0. Sammanfattning

**Ändringar efter handtestet (2026-12-16):**
- En automatisk beräkning räknar bara spannets längd: Indata visar inte minsta, största och intervall, och egna värden där gäller inte (`lic::inputFields`).
- Lägesknapparna Ny och Excel med i-knappen står överst, till höger om Ta bort.
- Rullistan med spann har bara spannen bland de förändrade stolparna ±2 i Stolptabell efter.
- Olika kedjor vid spannets stolpar: den kortaste används med en varning, som i 6.4.

- **Arket Lokal islast** räknar lastfall III i SS-EN 50341-2-18: ett enda spann mellan två spännstolpar har is, och de andra spannen är isfria.
  - Isspannet krymper. Hängkedjorna på båda sidor dras mot isspannet, och linkraften i isspannet stiger.
  - För varje isspannslängd visar arket tre saker. Den första är skillnadskraften F på kedjan närmast isspannet. Den andra är nedhänget b i isspannet. Den tredje är mallnumret, alltså lokalislastmallen för spannet.
- **Användningen:** beräkningen görs ibland, för de spann där ledningen korsar något. Användaren väljer spannen.
- **Fliken Lokal islast** läggs längst till höger, efter Sammanslagning. Den har en lista med beräkningar av två slag:
  - **Automatisk:** användaren väljer ett spann (två grannrader i Stolptabell efter).
    - Linberäkningen och normalspannet för faslinan efter ombyggnad, som Dokumentation visar, kopplas automatiskt.
    - Spannets längd, kedjan ur Sammanslagningen, antalet spann i normalspannet och Lokal islast i Dokumentation hämtas.
    - Beräkningen sparas på spannets rader (`row_id`), följer raderna och tas bort med dem.
  - **Manuell:** användaren skriver allt själv och väljer en linberäkning.
- **Utgångsläget** är linans tillstånd innan den lokala islasten kommer.
  - Båda lägena utgår från linkraften i lastfall 11 i Ep med linans egentyngd qₑ, som arket.
  - Med standardmallen är lastfall 11 vindstilla vid 0 °C utan is. Isen i beräkningen är alltså bara den lokala islasten på isspannet.
  - Underlag visar lastfallet och H₀ (5.7).
- **Förval:**
  - intervall 5 m;
  - lokal islast 10 N/m, standardens allmänna värde (SS-EN 50341-2-18, 4.5.2/SE.2), med valen 20 och 30 N/m eller ett eget värde;
  - i en automatisk beräkning går värdet i Dokumentation (ByggPM) före när det är ifyllt. Det går att ändra och att återställa. En manuell beräkning använder det aldrig;
  - antal spann 11, med valen Normalspannet (automatiskt läge) eller ett eget värde;
  - isspannet är spannets egen längd i automatiskt läge.
- **Dokumentation** får den gula raden "Lokal islast" (N/m) sist bland de gula, tom som förval. Nyckeln `local_ice` ligger i `doc_value` utan schemaändring (7.9, 10.4).
- **Islastkartan:** knappen Islastkarta under Indata visar standardens text och en schematisk karta över områdena. Kartan är vår egen ritning efter texten (7.8). Bilden ritas av ett PowerShell-skript och ligger i `res/assets.bin`, och texten är `res/lokal_islast_karta.md`.
- **Arkets beräkning är kontrollerad.** En Python-kopia av VBA:n ger exakt arkets 13 sparade rader och utskriftens värden med full precision (3.7).
- **Excel-arket har tretton punkter, I1–I13 (4):** tolv fel och tveksamheter, och I2, som är en notering om utgångsläget.
- **Lägena:**
  - **Excel** räknar exakt som arket. Avstegen I1, I4, I10, I11 och I12 gäller i båda lägena.
  - **Ny** är förvalt. Det rättar I3 och I5–I9 och I13, och löser jämvikten exakt (5.5).
  - PM:et `res/lokal_islast_excel.md` visas med i-knappen vid lägena.
- **Hängkedjan:** steg 1 har en längd och en vikt för alla kedjor, som arket. Kedjan vid isspannets två stolpar utreds i avsnitt 17 och blir ett senare steg.
- **Arbetet** delas i fyra paket med en ägare per fil (13):
  - biblioteket `libs/localIceCalc`
  - testerna, PM:en och islastkartan
  - projektdatabasen
  - fönstret med raden i Dokumentation

---

## 1. Beslut och frågor

### 1.1 Användarens svar 2026-12-16

1. **Flera beräkningar:** ja, men användaren väljer spann att räkna på. Beräkningen görs bara på vissa spann, där ledningen korsar något.
2. **Kopplingen:** till den linberäkning och det normalspann för faslinan som det valda spannet hör till. Det blir det automatiska läget (6).
3. **Läget Excel eller Ny:** användaren förstod inte frågan. Förslaget står kvar och är fråga 1 i 1.2.
4. **Utgångsläget:** Utgångsläget är lastfall 11 i Ep i båda lägena, som arket. Användaren vill inte ändra metoden. Underlag visar lastfallet (namn, temperatur och islast) och linkraften H₀.
5. **Värsta läget intill en spännstolpe** behövs inte. Jämnt N räknas med isspannet närmast mitten (5.3, I8).
6. **Vanlig avrundning i läget Ny:** ja.
7. **Förvalen:**
   - intervall 5 m;
   - lokal islast med en rullista med 10, 20 och 30 N/m och ett eget värde, förval 10 N/m, standardens allmänna värde ("Jo, fast default var ju 10N/m i Sverige tolkade jag det som."). Beslutet 2026-12-16 ersätter samma dags förval 20 N/m (1.3). I en automatisk beräkning går ett ifyllt värde i ByggPM före (punkt 15);
   - antal spann mellan spännstolparna med en rullista med Normalspannet (antalet spann i det aktuella normalspannet), 11 eller ett eget värde, förval 11 ("normalt tar man 11, då felet inte blir så stort");
   - övriga förval enligt 6.3 och 1.2.
8. **Kedjans längd och vikt ur andra flikar:** Sammanslagningen har kedjan per fas och stolpe (`clash_pole`), och den blir förvalet (6.4). Beräkningen sparas på stolparnas rader i Stolptabell efter men syns inte där.
9. **Utskriften:** inte nu.
10. **Högst 1000 rader:** ja.
11. **Temperaturen:** som arket. Utgångsläget har lastfall 11:s temperatur, och läget Excel räknar den övre gränsen YMax vid 0 °C, som arket.
12. **Fliken** längst till höger.
13. **Nytt krav:** ett automatiskt och ett manuellt läge, som de andra beräkningarna.
14. **Hängkedjan:** steg 1 har en längd och en vikt (antas lika). Steg 2 utreder kedjan vid båda stolparna (avsnitt 17).
15. **Lokal islast i ByggPM:** Dokumentation får en gul rad "Lokal islast" i N/m, sist bland de gula raderna och tom som förval ("Sen ett tillägg, i ByggPM, som ett gult värde längst ner. Lokal islast tomt som default. I N/m för de står oftast i ByggPM.").
    - **Automatisk beräkning** (ett spann i Stolptabell efter): ett ifyllt värde är förvalet, med källan ByggPM ("Om man gör ett spann som är inläst, så gäller den för det.").
    - **Manuell beräkning:** använder aldrig ByggPM-värdet. Förvalet är 10 N/m.
16. **Ändra och återställa i automatiskt läge:** också med ett ifyllt ByggPM-värde går det att välja 10, 20 eller 30 N/m eller skriva ett eget värde ("Även om det finns, så ska man kunna ändra i auto också, och återställa till ByggPM värdet (om det finns)").
    - Delete i Värde ger källan tillbaka, alltså ByggPM-värdet.
    - Valet ByggPM finns i kolumnen Källa när värdet är ifyllt.
    - Saknas ByggPM-värdet återställs islasten till förvalet 10 N/m.
17. **Islastkartan** (tidigare fråga 7 i 1.2): en i-knapp vid Lokal islast per lina visar standardens text och en karta över områdena ("Bilden blir bra, som hjälp.").
    - Standarden har ingen karta. Kartan är därför schematisk och vår egen, ritad efter texten i 4.5.2/SE.2 (1.3, 7.8).
    - Fönstret säger att ByggPM-värdet går före kartan när det är ifyllt.

### 1.2 Öppna frågor (förslagen gäller tills användaren säger annat)

1. **Läget Excel eller Ny per beräkning.**
   - *Förklaring:* Excel räknar exakt som Excel-arket, också dess fel, så att talen går att jämföra med gamla beräkningar. Ny räknar rätt. Båda utgår från lastfall 11. Omkopplaren behövs bara när man vill jämföra med Excel.
   - *Förslag:* en omkopplare per beräkning, förval Ny. Linberäkningen räknas i samma läge.
2. **Isspannen i automatiskt läge.**
   - *Förslag:* minsta och största isspann är spannets egen längd, så tabellen får en rad med spannets mall och kraft. Användaren kan skriva egna värden för att få en tabell runt spannet.
3. **Kedjan ur Sammanslagningen.**
   - *Förslag:* hängkedjorna vid spannets två stolpar (tre faser × två stolpar) används.
     - Är de lika används värdet.
     - Skiljer de sig används den kortaste, som ger störst kraft, och en varning visas.
     - En spännstolpe i spannet ger en varning.
4. **Ett spann utanför faslinans normalspann.**
   - *Förslag:* beräkningen räknas ändå med faslinans linberäkning och visar en varning.
5. **Kopiera en automatisk beräkning.**
   - *Förslag:* kopian blir manuell, med alla värden som egna och samma linberäkning.
6. **Snabbmenyn i Stolptabell efter.**
   - *Förslag:* posten "Lokal islast för spannet ST0102–ST0103" skapar eller visar spannets beräkning.

### 1.3 Standarden SS-EN 50341-2-18 (2026-12-16)

- **Källa:** text och sidbilder i `C:/Users/sehoer/Source/PDF/SS_EN_50341_2_18_2023/`, avsnitt 4.5.2/SE.2 på PDF-sida 21.
- **Lokal islast:** islasten ligger i ett enda spann, och grannspannen är isfria. Vindstilla kan antas.
- **Temperaturen** är 0 °C (4.7/SE.1 och 5.6/SE.2.3).
- **Tillståndet vid korsning:** den övre ledningen räknas i slutligt tillstånd (Table 5.9.6/SE.1, lastfall III).
- **Islastens storlek:**
  - 10 N/m i allmänhet. Där större islast kan väntas måste högre värden övervägas;
  - minst 20 N/m i ett kustbälte mellan Gävle och Haparanda, för ledningar i klass A och spann med korsning av ledningar i klass B;
  - minst 30 N/m norr om Dalälven, i höglänt terräng från cirka 400 m ö.h., för ledningar i klass A och spann med korsning av ledningar i klass B;
  - på kalfjäll bestäms islasten från fall till fall.
- **Kartan:** standarden har ingen karta, bara texten. Kalkyls karta (7.8) är schematisk och ritad efter texten. "Within a zone of some tenths of km width" läses som en zon som är några mil bred.
- **Metoden:** standarden anger ingen metod för skillnadskraften via hängkedjorna. Arkets metod är SWECO:s egen.
- **Slutsats:** utgångsläget i planen stämmer med standarden. Lastfall 11 i Ep är vindstilla vid 0 °C utan is i slutligt tillstånd, och isen ligger bara på isspannet.
  - Rullistan för islasten får valen 10, 20 och 30 N/m, med 10 N/m, standardens allmänna värde, som förval.
  - I en automatisk beräkning går ett ifyllt värde i ByggPM före (1.1, punkt 15).

---

## 2. Mål och avgränsning

### Krav

- Kalkyl räknar lokal islast som arket och visar samma tabell.
- Läget Excel ger arkets 13 sparade rader exakt.
- Varje avsteg står i PM:et, och läget Ny rättar felen.
- Båda lägena utgår från lastfall 11 i Ep, som arket.
- Automatiskt och manuellt läge finns, som i Normalspann och Linberäkning.
- Automatiska beräkningar följer raderna i Stolptabell efter och tas bort med dem i samma transaktion.
- Ett ifyllt värde för Lokal islast i Dokumentation (ByggPM) är förvalet i de automatiska beräkningarna. Det går att ändra och att återställa.
- Gamla projekt öppnas utan dataförlust (steg 13, med ett migreringstest som också visar att Lokal islast i Dokumentation är tom).

### Ingår

- Ett nytt bibliotek `libs/localIceCalc` med rena funktioner för båda lägena, källorna, valideringen och texterna.
- Tabellen `local_ice_calc` med API och kopplingarna i `libs/projectdb`.
- Fliken Lokal islast, snabbmenyposten i Stolptabell efter, och PM:et med i-knappen.
- Raden Lokal islast (N/m) i Dokumentation, med nyckeln `local_ice` i `doc_value`.
- Islastkartan: skriptet, bilden i `res/assets.bin` och texten `res/lokal_islast_karta.md`, med knappen Islastkarta.
- Tester med arkets facit, syntetiska fall, facit genom ett helt projekt, och migreringen.

### Ingår inte (💡 i `TODO.md`)

- Steg 2: kedjan vid isspannets båda stolpar och den verkliga sträckan (avsnitt 17).
- Utskriften, bladet "Lokal islast utskrift".
- Topplinorna (Lokal islast räknar faslinan i automatiskt läge, och en manuell beräkning kan välja vilken linberäkning som helst).
- Ett annat utgångsläge än lastfall 11. Användaren vill inte ändra metoden (I2).
- Lutande spann, och arkets övriga knappar: Isolatorutslag, Regleringstabell och Slackutslag ("EJ KLART.").
- En karta med exakta gränser. Standarden har ingen.

---

## 3. Förlagan

### 3.1 Bladen och knapparna

- **"Lokal islast"** (ark 9, `Blad11.cls`):
  - Bladet är skyddat med `selectLockedCells=1`, och bara G3–G9 är olåsta.
  - Formulärknappen "Beräkna" (H8:J10) kör `calcLokalislast`.
  - Sju ActiveX-knappar navigerar mellan bladen: Linberäkning, Isolatorutslag, Sammanslagning, Regleringstabell, Lokal islast, Skriv ut och Slackutslag.
  - Sammanslagning ger en ruta om att den har flyttat, och Slackutslag ger "EJ KLART.".
  - `Worksheet_Activate` kör `blad9_Worksheet_Activate` (Blad 2158–2163). Den skriver linans namn ur Linberäkning J2 i C2 men räknar inte om.
- **"Lokal islast utskrift"** (ark 10, `Blad12.cls`) har sidfoten "Version 1.2", användaren och datumet. `Workbook_BeforePrint` stoppar utskrift av själva bladet Lokal islast.
- **Knappen Lokal islast** på bladet Linberäkning (`blad1_Lokalislast_Click`) blir aktiv först efter en linberäkning (Blad 1228 och 1783). Det finns också knappar på bladen 4, 5, 8, 9 och 10.
- **Övre linan:** mallen skriver texten "Lastfall III (lokal islast) måste beräknas separat!" (Blad 272).

### 3.2 Cellerna på bladet Lokal islast

| Cell | Text i arket | Sparat värde | Kalkyl |
|---|---|---|---|
| C2 | linans namn (skrivs vid aktivering) | "593 mm² Al59" (gammalt) | blocket Underlag |
| C3 / G3 | Isolatorkedjans längd (m) | 3,6 (format 0.0) | indata |
| C4 / G4 | Isolatorkedjans vikt (kg) | 50 | indata |
| C5 / G5 | Minsta isspann (m) | 165 | indata |
| C6 / G6 | Största isspann (m) | 225 | indata |
| C7 / G7 | Intervall, spann (m) | 5 | indata |
| C8 / G8 | Lokal islast per lina (N/m) | 20 | indata |
| C9 / G9 | Antal spann mellan spännstolpar (st) | 11 | indata |
| D11 | Resultat | | rubrik |
| B13 och nedåt | Spannlängd (m), sammanslagen | | kolumn 1, grå |
| D12 | Skillnadskraft F (N) | | kolumn 2 |
| E12 | Nedhäng vertikal projektion b (m) | | kolumn 3 |
| F12 | Mall (nr) | | kolumn 4 |
| C13:F25 | resultatet, 13 rader | se 12.1 | |

- **Radfärgerna:** udda radnummer i bladet (13, 15, …) får Accent6 med tint 0,6, alltså ljust orange RGB (252, 213, 180). Jämna rader är vita. Kolumn C är grå (Dark1 −0,15, RGB (217, 217, 217)) på alla rader. Den första raden är därför orange.

### 3.3 Utskriftsbladet (ark 10)

- C2 "LOKAL ISLAST", H2 "SS-EN 50341-2-18", B4 "Lindata", F4 = linans namn ("241 mm² FeAl ATLE").
- F5:F15 har lindata ur Linberäkning: J9–J15 i F5–F11, J16 i F13 och J17–J18 i F14–F15. Värdena är 241; 20,1; 91000; 105000; 170; 75; 15; tom; 13; 11; 123.
- Under "Indata": M5 aₙ = 265, M6 σ₀ = 90, M7 T₀ = 0 och M8 linhöjd (O3) = 25.
- **Värdena ur Linberäkning:**
  - **M10 "Linkraft (N)":** Y29 = 21690.000000000633.
  - **M11 "Nedhängning (m)":** W29 = 4.4517923005992248.
  - **M12 "Mall (nr)":** Z29 = 253.57307514983125.

  Alla tre kommer ur rad 29, alltså lastfall 7 i Ei.
- M14 "Islast vid Vindstilla (N/m)" = U32 = 22.470107862429778 (lastfall 9, Ep). M15–M18 är G8, G9, G3 och G4.
- B19–F33 är resultatet, samma som på bladet. Utskriftsområdet är `'Lokal islast utskrift'!$B$2:$M$33`.
- De tre bladen i `ref/` visar tre olika tillstånd. Linberäkning har T1 Dotterel, Lokal islast har "593 mm² Al59" i C2, och resultatet och utskriften är räknade med ATLE. Se I1.

### 3.4 VBA:n steg för steg

**`calcLokalislast` (rad 8–113)**

1. Om `IsEmpty(qe)` visas rutan "Linberäkningen har av någon anledning tappats i arbetsminnet. Gör en ny linberäkning." och blad 1 visas.
2. Arket tömmer B13:F999 på bladet och B19:F999 på utskriften.
3. G5, G6 och G7 läses in i `minispann`, `maxisspann` och `intervall`. Alla tre är `Integer`, så en tilldelning avrundar till jämnt.
4. `If minispann = 0 Or intervall = 0 Or maxisspann = 0 Then Exit Sub`. Kontrollen kommer efter tömningen.
5. `For isspann = minispann To maxisspann Step intervall`: raden ökas med ett, och `variationskurvor` körs.
6. **Formateringen:**
   - B13:B<sista> slås ihop till "Spannlängd (m)".
   - B11:F<sista> kopieras till utskriften från B19.
   - Lindata, indata och Y29/W29/Z29/U32 kopieras till utskriften enligt 3.3.
   - Utskriftsområdet blir `$B$2:$M$<rad+8>`.

**`variationskurvor` (rad 118–240)**

Det här läser `variationskurvor` ur linberäkningen (globala variabler i Modul1):

| Variabel | Innehåll |
|---|---|
| `qe` | linans egentyngd i N/m |
| `an` | normalspannet |
| `ep` | Ep |
| `linarea` | arean |
| `alfa` | längdutvidgningen |
| `SIGMA099` | σₚ₀ |
| `t099` | T_tr |
| `linkraft(2, 4)` | Y i lastfall 11 |
| `grav` | O11 |
| `pi` | O10, används av TREDJEGRAD |

```
avbrott = 0.0005; lkedja = G3; MKEDJA = G4; input_Lokalislast = G8 (ql); antalspannjmv = G9 (N)
If lkedja = 0 Or isspann = 0 Then Exit Sub
VERTIKALLASTISFRITT = an * qe + MKEDJA / 2 * grav
VERTIKALLASTIS      = an / 2 * qe + isspann / 2 * (qe + ql) + MKEDJA * grav / 2
A2 = an / ep / linarea
A1 = qe ^ 2 * an ^ 3 / 24 / (linkraft(2, 4)) ^ 2 - A2 * linkraft(2, 4)
A3 = qe ^ 2 * an ^ 3 / 24
b2 = isspann / ep / linarea
b1 = qe ^ 2 * isspann ^ 3 / 24 / (linkraft(2, 4)) ^ 2 - b2 * linkraft(2, 4)
B3 = (qe + ql) ^ 2 * isspann ^ 3 / 24
K1 = qe ^ 2 * an ^ 2 / linarea ^ 2 / 24
c  = K1 / SIGMA099 ^ 2 * ep - SIGMA099 + alfa * ((0) - t099) * ep
D  = K1 * ep * ((qe + ql) / qe) ^ 2
TREDJEGRAD                          -> YMax = x * linarea ; YMin = linkraft(2, 4)
Do
gwd:
  ymedel = (YMin + YMax) / 2
  x0 = b1 + b2 * ymedel - B3 / ymedel ^ 2 ; u0 = -x0 / 2
  If Abs(u0) > lkedja And u0 > 0 Then YMin = ymedel: GoTo gwd        ' rad 158
  If Abs(u0) > lkedja And u0 < 0 Then YMax = ymedel: GoTo gwd        ' rad 159
  deltay0 = VERTIKALLASTIS * u0 / (Sqr(lkedja ^ 2 - u0 ^ 2))
  deltay0temp = deltay0 ; ymedeltemp = ymedel
  For i = 1 To Int((antalspannjmv - 1) / 2)
    ymedeltemp = ymedeltemp - deltay0temp
    x0 = A1 + A2 * ymedeltemp - A3 / ymedeltemp ^ 2 ; u0 = u0 - x0
    If i = Int((antalspannjmv - 1) / 2) Then Exit For
    If Abs(u0) > lkedja And u0 > 0 Then YMin = ymedel: GoTo gwd      ' rad 172
    If Abs(u0) > lkedja And u0 < 0 Then YMax = ymedel: GoTo gwd      ' rad 173
    deltay0temp = VERTIKALLASTISFRITT * u0 / (Sqr(lkedja ^ 2 - u0 ^ 2))
  Next i
  If u0 > avbrott Then YMin = ymedel
  If (u0) < -avbrott Then YMax = ymedel
Loop While Abs(u0) > avbrott And Int(YMin) <> Int(YMax)
C = isspann
D = Int(deltay0)
E = Int((qe + ql) * isspann ^ 2 / 8 / ymedel * 100) / 100
F = Int((2000 / isspann) ^ 2 * (qe + ql) * isspann ^ 2 / 8 / ymedel)
radfärg: rad Mod 2 = 1 -> Accent6 tint 0,6, annars vit; kolumn C grå
If Abs(u0) > avbrott Then MsgBox "felaktig värde"                     ' rad 236
```

- VBA skiljer inte på stora och små bokstäver. `C`, `D` och `E` på resultatraderna skriver därför över linberäkningens globala `c`, `D` och `e`, där `e` är E-modulen. TREDJEGRAD skriver över `x`. Raderna räknar om `c` och `D` innan de används, så tabellen påverkas inte, men globalerna lämnas ändrade (I1).
- TREDJEGRAD (Modul3 132–160) är samma lösare som `linecalc::solveStateCubic`. Den trigonometriska grenen väljer roten närmast `SIGMA099` och räknar ACOS med arkets π (I13).

### 3.5 Metoden

- **Sträckan:** mellan två spännstolpar ligger N spann. Isspannet, med längd L och last q₁ = qₑ + q_l, ligger i mitten. De isfria spannen har längden aₙ och lasten qₑ.
- **Hängkedjorna** (längd l_k, massa m) är pendlar. Ett utslag u ger skillnadskraften F = V·u/√(l_k² − u²).
  - Vid isspannet är V = aₙ/2·qₑ + L/2·q₁ + m·g/2 (VERTIKALLASTIS).
  - Vid de andra kedjorna är V = aₙ·qₑ + m·g/2 (VERTIKALLASTISFRITT).
- **Längdändringen** för ett spann med längd s, från utgångsläget (H₀, qₑ) till (H, q), är x₀ = qₑ²s³/(24·H₀²) − q²s³/(24·H²) + s·(H − H₀)/(Eₚ·A). Det är parabeln med elastisk töjning, och båda tillstånden har samma temperatur. H₀ är linkraften i lastfall 11 i Ep.
- **Isspannets förkortning** delas lika på de två närmaste kedjorna (u = −x₀/2). Arket går sedan utåt spann för spann. Linkraften minskar med F vid varje kedja, varje isfritt spann ändrar längd, och utslaget vid nästa kedja ändras med lika mycket.
- **Villkoret:** utslaget vid spännstolpen ska bli 0. Arket halverar på H i isspannet mellan H₀ och YMax tills |u| < 0,0005 m. YMax är linkraften vid 0 °C med is i alla spann.
- **Resultaten:**
  - F är skillnadskraften på kedjan närmast isspannet.
  - b = q₁·L²/(8·H).
  - Mall = 2000²·q₁/(8·H), som inte beror på L.

### 3.6 Kopplingen till Linberäkning och andra blad

- **Det enda bladet läser är C2.** Allt annat är VBA-globaler som lever kvar efter den senaste körningen i sessionen:
  - `qe`, `an`, `ep`, `linarea` och `alfa` ur lindata
  - `SIGMA099`, `t099` och `linkraft(2, 4)` ur `berakning`, `calcEP` och `transp`
  - `pi` och `grav` ur `indata`
- **Regleringstabellen** (`Linber_Regleringstbl_20151109.bas` 93–134) sätter `SIGMA099 = SIGMA0`, `e = ei` och `j = 1` och kör `berakning`. Kör man Lokal islast efteråt räknas YMax från σ₀ med `t099` = T_tr. `linkraft(2, 4)` ändras inte, eftersom bara `linkraft(1, …)` skrivs.
- **Isolatorutslaget** läser `linkraft(2, 4)` men ändrar ingenting.
- **Omräkningen:** Linberäkning räknar om vid aktivering (Blad 1222–1273) och vid ändringar i J2–J7, O3–O5, O9–O17 och lastfallen (Blad 1405–1802), men inte vid ändringar i lindata J9–J18. Lokal islast räknas bara om med knappen Beräkna.

### 3.7 Kontroll: arket återskapat

- **Linberäkningen återskapad:** en Python-kopia, med följande indata:
  - standardmallen och 241 mm² FeAl ATLE
  - aₙ 265, σ₀ 90, T₀ 0, linhöjd 25
  - O4 500, O5 800, O17 = 5
  - π 3,1416 och g 9,81

  Den gav:
  - Y29 = 21690.000000000633, W29 = 4.451792300599225 och U32 = 22.470107862429778, exakt som utskriften.
  - σₚ₀ = 78.83819111562933, T_tr = 0, E4 = 90268.98645181344.
  - H₀ = `linkraft(2, 4)` = Y34 = 19000.004058867245.
  - YMax = 39587.078641862885.

  Alla fall räknades i Cardanos gren. J6 och J7 (−50/50 eller −40/60) påverkar inte resultatet.
- **`variationskurvor`:** med G3–G9 = 3,6 / 50 / 165 / 225 / 5 / 20 / 11 ger kopian arkets alla 13 rader exakt (12.1).
  - Slingan slutade varje gång på |u0| < 0,0005.
  - Ingen rad gav "felaktig värde".
  - Antalet varv var 7–13.

---

## 4. Fel och tveksamheter i Excel

| Nr | Var | Vad | Effekt |
|---|---|---|---|
| I1 | rad 10–13, globalerna (3.6) | Arket räknar med linberäkningen som råkar ligga i arbetsminnet, inte med bladet Linberäkning. | Kan ge fel eller gamla tal: ändrat lindata utan omräkning, en Regleringstabell däremellan eller en ny session ("tappats i arbetsminnet"). C2 uppdateras fast resultatet är gammalt. Beräkningen skriver dessutom över globalerna `c`, `D`, `e`, `x` och `K1`. |
| I2 | rad 141 och 143, `linkraft(2, 4)` | Notering, inget fel. Utgångsläget H₀ är Y i lastfall 11 i Ep. Lasten är linans egentyngd qₑ, och längdändringen har ingen temperaturterm. | Behålls i båda lägena, eftersom användaren inte vill ändra metoden. Med standardmallen är lastfall 11 vindstilla vid 0 °C utan is, och isen i beräkningen är bara den lokala islasten. En mall med annan temperatur i lastfall 11 ger en annan linkraft, och båda lägena följer den utan varning (S5). |
| I3 | rad 151–155 | YMax, linkraften vid 0 °C med is i alla spann, är ingen övre gräns när L är större än aₙ. Isspannet med fasta ändar kan få högre linkraft. | Med N 3 och L 500: H fastnar på YMax och F blir 1381 med "felaktig värde". Rätt svar är 1101,951 med H 40779,77. Vid L 600 blir F 3206 i stället för 1394,758. |
| I4 | rad 158, 159, 172 och 173 | `GoTo gwd` hoppar förbi provet i `Loop While`. När ymedel har nått YMax prövas samma tal om och om igen. | Excel räknar utan slut, till exempel vid (L, l_k) = (600; 0,2), (600; 1,0), (500; 0,3) och (400; 0,1) med N 11 och ATLE. |
| I5 | rad 177–179 | Slingan stannar när abs(u0) < 0,0005 m **eller** när Int(YMin) = Int(YMax). | Lösningen är ungefärlig. Vid L 400 och N 3 visar arket 802 mot exakt 803,457. Vid l_k 0,05 visar det 14269 mot exakt 14267,242. |
| I6 | rad 181–183 | F, b och mallnumret huggs av med Int. | b och F hamnar alltid på den osäkra sidan. Vid L 225 visar arket b 8,86 mot 8,87, och mall 759 mot 760 vid L 165. |
| I7 | rad 4–6 och 19–21 | Minsta och största isspann och intervallet är `Integer`. | Decimaler avrundas till jämnt (166,5 blir 166). Över 32767 blir det overflow, och ett intervall under 0,5 blir 0, så inget räknas. |
| I8 | rad 165, `Int((N − 1) / 2)` | Vid jämnt N tappas ett isfritt spann, och vid N = 2 tappas det enda. | N 2: F = 0 i stället för 304,313. N 4: 229 i stället för 362,798. N 12: 384 i stället för 407,621 (L 200). |
| I9 | rad 182 | Vid N = 1 blir deltay0 nästan 0, och Int av ett litet negativt tal ger −1. | F kan visas som −1. |
| I10 | rad 11–23, 135 och 161 | Bladet töms innan noll i min, max eller intervall ger Exit Sub. Kedjelängd 0 ger tomma rader. Bara B13:F999 töms (987 rader), och en längre körning skriver förbi området. abs(u0) = l_k ger division med noll. Min > max eller ett negativt intervall ger inga rader och ingen förklaring. | Tomma eller gamla rader, eller ett körfel. |
| I11 | utskriften M10–M12 | "Linkraft (N)", "Nedhängning (m)" och "Mall (nr)" är lastfall 7 i Ei (Y29, W29, Z29). Beräkningen utgår från lastfall 11 i Ep. | Utskriften visar en annan linkraft än den beräkningen utgår från: 21690 mot 19000. |
| I12 | rad 236 | En ruta "felaktig värde" visas per rad, med stavfel. Raden skrivs ändå, utan markering. | Användaren kan inte se vilken rad som är osäker. |
| I13 | Modul3 145–148 | TREDJEGRAD räknar ACOS och vinklarna med arkets π = 3,1416. | Den trigonometriska grenen, för YMax och för H₀ i andra mallar, får fel i femte eller sjätte siffran. |

**Behållet som i arket (båda lägena):**
- utgångsläget: linkraften i lastfall 11 i Ep med linans egentyngd qₑ (I2)
- raka, plana spann och parabeln
- de isfria spannen lika långa som aₙ
- Ep-stadiet
- isspannet i mitten
- en kedja för alla stolpar
- de vertikala lasterna med halva kedjevikten
- ingen vind
- ingen kontroll av utslaget mot avstånd

---

## 5. Lägena och avstegen

### 5.1 Lägena

- Varje beräkning har sitt läge, med Ny som förval (1.2, fråga 1). Läget styr också linberäkningens läge när den räknas för Lokal islast. `LineCalc.input.mode` sätts till beräkningens läge före `resolveLineInput`, som i Sammanslagning. Den sparade linberäkningen ändras inte.
- **Excel** porterar 3.4 rad för rad, med samma uttryck i samma ordning, samma Int (golv) och samma heltalsregler.
- **Ny** följer 5.3 och 5.5.
- **Båda lägena** utgår från linkraften i lastfall 11 i Ep med linans egentyngd qₑ (I2, 5.7). Det går inte att välja något annat lastfall.

### 5.2 Avsteg i båda lägena

- **I1:** beräkningen räknar alltid från sin linberäkning, räknad om i samma ögonblick. Inga globaler finns.
- **I4:** slingan får ett tak, `kExcelPassLimit` = 100000 varv genom `gwd`. Över taket får raden Error, och de följande raderna räknas.
- **I10:** indata kontrolleras före beräkningen enligt reglerna och texterna i 7.7.
  - Inga rader räknas vid Missing eller Error.
  - Högst `kMaxRows` = 1000 rader.
  - abs(u0) = l_k ger Error på raden.
  - Saknar lastfall 11 namn, eller är linkraften där inte större än 0, får beräkningen Error ("Lastfall 11 används inte …").
- **I11:** blocket Underlag visar utgångsläget som beräkningen räknar från: lastfall 11 med namn, temperatur och islast, och H₀. Utskriftens Y29/W29/Z29 visas inte.
- **I12:** "felaktig värde" blir en anmärkning (Warning) på raden och syns i statusraden. Ingen ruta visas.
- **Antal spann (I7, delvis):** måste vara ett heltal ≥ 1 i båda lägena.

### 5.3 Rättat i läget Ny

- **I3:** den övre gränsen är linkraften i isspannet med fasta ändar (x₀ = 0, `detail::fixedEndTensionN`), som alltid är en gräns.
- **I5:** jämvikten löses exakt (5.5).
- **I6:** talen sparas oavrundade och avrundas bara när de visas. F och mallnumret visas utan decimaler och b med två, avrundade bort från noll.
- **I7:** minsta och största isspann och intervallet får ha decimaler. Spannen är min + k·steg för k = 0, 1, … så länge de är ≤ max + 1e−9·max. Spannets egen längd (6.3) räknas därför exakt.
- **I8:** vid jämnt N räknas sidorna var för sig, med n_L = floor((N−1)/2) och n_R = N−1−n_L isfria spann. F är den större sidans kraft.
- **I9:** vid N = 1 är H linkraften med fasta ändar och F = 0 exakt.
- **I13:** exakt π. Det gäller redan i `solveStateCubic` med `CalcMode::New`, och därmed i linberäkningens lastfall. Läget Ny tar H₀ ur linberäkningen räknad i läget Ny (5.7).

### 5.4 Behållet

Se listan efter tabellen i avsnitt 4, med I2 först. PM:et har samma lista under "Behållet som i arket".

### 5.5 Läget Ny: lösningen

Med H₀ = linkraften i lastfall 11 (`case11ForceN`), q₁ = qₑ + q_l, EA = Eₚ·A, V₁ = aₙ/2·qₑ + L/2·q₁ + m·g/2 och V₂ = aₙ·qₑ + m·g/2:

1. `slack(s, q, H)` = qₑ²·s³/(24·H₀²) − q²·s³/(24·H²) + s·(H − H₀)/EA, alltså x₀ i 3.5.
2. **En sida med n isfria spann, `side(H, n)`:**
   - Vid n = 0 är u₁ = 0 och F = 0.
   - Annars söks u₁ i (−l_k, l_k) så att `end(H, n, u₁)` = 0. Bisektionen pågår tills intervallet är under 1e−13·l_k, högst 200 varv.
   - `end` går ut från isspannet:
     - u = u₁ och Hₜ = H − V₁·u₁/√(l_k² − u₁²);
     - för i = 1..n:
       - Hₜ ≤ 0 ger +∞;
       - u −= slack(aₙ, qₑ, Hₜ);
       - vid i = n svaras u;
       - abs(u) ≥ l_k ger sign(u)·∞;
       - Hₜ −= V₂·u/√(l_k² − u²).

     `end` växer med u₁.
3. **Isspannet:** f(H) = u_L(H) + u_R(H) + slack(L, q₁, H).
   - Bisektion på H i [H₀, H_fix] tills intervallet är under 1e−12·H, högst 200 varv.
   - f(H₀) < 0 och f(H_fix) > 0. Byter f inte tecken får raden Error ("Ingen lösning…").
   - q_l = 0 ger H = H₀ och F = 0 direkt.
4. **H_fix** löser slack(L, q₁, H) = 0. Bisektionen börjar i [H₀, 2·H₀], och den övre gränsen dubblas tills slack är > 0.
5. **Resultaten:**
   - F_L = V₁·u_L/√(l_k² − u_L²), F_R på samma sätt, och F = max(F_L, F_R);
   - b = q₁·L²/(8·H);
   - Mall = (2000/L)²·q₁·L²/8/H, i samma ordning som arket.
6. **Udda N:** u_L = u_R = −slack/2, alltså arkets modell, löst exakt. Med standardmallen ger prototypen arkets rader inom 0,06 N och exakt talen i 12.2.

### 5.6 PM:et `res/lokal_islast_excel.md`

- Skrivs i samma form som `res/linberakning_excel.md`.
- **Innehållet:**
  - Sammanfattning: arket, lägena, kontrollen mot arket (13 rader exakt), och att båda lägena utgår från lastfall 11 i Ep.
  - I1 och I3–I13 var för sig med **Excel**, **Ny** och **Varför**, kort och utan exempel.
  - I2 som notering:
    - Båda lägena utgår, som arket, från linkraften i lastfall 11 i Ep och räknar med linans egentyngd utan is.
    - Med standardmallen är lastfall 11 vindstilla vid 0 °C utan is, och isen i beräkningen är bara den lokala islasten på isspannet.
    - Ändras lastfall 11 i mallen ändras utgångsläget med det.
  - Avsteg i båda lägena (5.2).
  - Behållet som i arket (5.4).
- Får inte innehålla `)md"` eller `@`.
- Byggs in som `kalkyl::res::kLocalIceExcelMd` i `generated/res/lokal_islast_excel.h` av `src/CMakeLists.txt`, på samma sätt som `kClashExcelMd`.
- Visas med `LineCalcInfoDialog::setDocument("Lokal islast och Excel-arket", kLocalIceExcelMd)`.

### 5.7 Utgångsläget med standardmallen

- Den automatiska faslinans linberäkning skapas med `newLineInput()` (`libs/projectdb`, `syncAutoCalcs`), alltså standardmallen (`kStandard` i `libs/lineCalc/load_cases.cpp`).
- **Lastfall 11** i standardmallen är "Vindstilla" vid 0 °C utan is och utan vind, i Ep.
  - Isen i beräkningen är alltså bara den lokala islasten på isspannet, och de andra spannen är isfria, som arket.
  - Is på hela ledningen är lastfall 9, "Islast och Vindstilla", som Lokal islast inte använder.
- **Med provets lina:**
  - Läget Excel får H₀ = 19000.004058867245.
  - Läget Ny med samma underlag ger exakt talen i 12.2.
- **Genom projektet:** linberäkningen räknas i läget Ny med exakt π (D10 i linberäkningen), också i islasten i transponeringslastfallet. H₀ kan därför skilja sig något från 19000.004058867245, och testet i 12.4 har en vidare tolerans.
- **En annan mall** eller ett ändrat lastfall 11 följs av båda lägena, utan varning (I2, S5).
- **Underlag** visar "Lastfall 11 i Ep: Vindstilla, 0 °C, islast 0,00 N/m" och "Linkraft i lastfall 11, H₀ (N)".

---

## 6. Automatiskt och manuellt läge

### 6.1 De två slagen

| | Automatisk | Manuell |
|---|---|---|
| Skapas | för ett spann: två grannrader i Stolptabell efter | utan spann |
| Linberäkning | den som Dokumentation visar på raden "Faslina linberäkning efter ombyggnad" (`lineCalcDocKey(Wire::Phase, Stage::After)`), alltså den automatiska när automatiskt läge är på | vald i rullistan, vilken som helst i projektet |
| Normalspann | det som Dokumentation visar på raden för faslinans normalspann efter (`normalSpanDocKey(Wire::Phase, Stage::After)`) | inget |
| Lokal islast | värdet i Dokumentation (ByggPM) när det är ifyllt, annars 10 N/m | 10 N/m |
| Sparas | på spannets rader (`row_a`, `row_b` = `row_id`), en beräkning per spann | fristående |
| Följer raderna | ja: spannet tas bort när raderna inte längre är grannar, i samma transaktion som ändringen i Stolptabell efter | – |
| Syns i Stolptabell efter | nej, bara snabbmenyposten (7.5) | – |

- Slaget väljs när beräkningen skapas och ändras inte. Kopiera av en automatisk beräkning ger en manuell kopia (6.7).

### 6.2 Kopplingarna i automatiskt läge

- **Linberäkningen:** den beräkning vars `docKeys` innehåller `lineCalcDocKey(Wire::Phase, Stage::After)`.
  - Den räknas i Lokal islasts läge (5.1).
  - Saknas den visas "Dokumentation visar ingen linberäkning för faslinan efter ombyggnad.".
- **Normalspannet:** den beräkning vars `docKeys` innehåller `normalSpanDocKey(Wire::Phase, Stage::After)`. Den används till två saker:
  - Antal spann med källan Normalspannet: `calculateSpan(ns)` ger `SpanResult::spanCount`.
  - Kontrollen att spannet ligger i normalspannet. Båda stolparnas Stolpnr ska stå intill varandra bland normalspannets stolpar. Annars visas en varning (1.2, fråga 4).
- **Spannets längd:** "Spannlängd föreg." på den andra raden (`poletable::numberValue`), eller annars `automode::coordinateSpans(rows)` för den raden. Det är samma tal som normalspannet och Stolptabell efter visar.
- **Kedjan:** ur `clash_pole` för spannets två rader (6.4).
- **Lokal islast i Dokumentation (ByggPM):** raden med nyckeln `kLocalIceDocKey` i `docs.values` (10.4). Projektdatabasen lägger texten som den står i `Linked::byggPmIceText`, och biblioteket kontrollerar den (6.3). En manuell beräkning får tom text.

### 6.3 Fälten och källorna

Varje fält i Indata har ett värde och en källa. Tom egen text betyder att källan gäller. Ett skrivet värde blir Eget, och Delete tömmer det egna värdet så att källan gäller igen.

| Fält | Automatisk: källor (förval först) | Manuell: källor | Tom egen text betyder |
|---|---|---|---|
| Isolatorkedjans längd (m) | Sammanslagningen, Eget | Eget | auto: Sammanslagningen; manuell: saknas |
| Isolatorkedjans vikt (kg) | Sammanslagningen, Eget | Eget | som längden |
| Minsta isspann (m) | Spannet, Eget | Eget | auto: spannets längd; manuell: saknas |
| Största isspann (m) | Spannet, Eget | Eget | som minsta |
| Intervall, spann (m) | 5 m (förval), Eget | 5 m (förval), Eget | 5 |
| Lokal islast per lina (N/m) | ByggPM (bara när Lokal islast i Dokumentation är ifylld), 10 N/m (förval), 20 N/m, 30 N/m, Eget | 10 N/m (förval), 20 N/m, 30 N/m, Eget | auto: ByggPM-värdet när det är ifyllt, annars 10; manuell: 10 |
| Antal spann mellan spännstolpar (st) | 11 (förval), Normalspannet, Eget | 11 (förval), Eget | 11, eller normalspannets antal när Normalspannet är valt |

- **Lokal islast, ByggPM** (1.1, punkt 15 och 16):
  - En automatisk beräkning med tom egen islast använder Lokal islast i Dokumentation när raden är ifylld. Källan är ByggPM, och värdet visas dämpat, som andra värden som inte är egna.
  - En manuell beräkning använder aldrig ByggPM-värdet (`hasByggPmIce` är falsk), och valet ByggPM finns inte.
  - ByggPM-värdet kontrolleras med `acceptField(Field::Ice, …)`. Ett värde som inte passar (negativt, eller inget tal) ger tom text och Missing med texten i 7.7. Beräkningen räknar alltså inte tyst med ett annat värde.
  - Ändras värdet i Dokumentation följer varje automatisk beräkning utan egen islast med vid nästa omräkning. Egna värden står kvar.
- **Valen för islasten:**
  - "20 N/m" och "30 N/m" skriver den egna texten "20" och "30".
  - "10 N/m (förval)" tömmer den egna texten när ByggPM saknas. När ByggPM är ifyllt skriver valet "10", så att 10 N/m går före ByggPM-värdet.
  - "ByggPM" tömmer den egna texten.
  - Egen text "10", "20" eller "30" visas som det valet (`Source::Preset`), och annan egen text visas som Eget.
  - Den lokala islasten läggs på linans egentyngd i isspannet (q₁ = qₑ + q_l).
- **Återställningen:** Delete i Värde och valet ByggPM ger ByggPM-värdet tillbaka när det är ifyllt. Saknas det ger Delete förvalet 10 N/m.
- **Normalspannet** är en flagga (`span_count_from_normal_span`), eftersom den egna texten då är tom.
- **Eget i kolumnen Källa** gör det värde som gäller till eget och öppnar cellen. Tomt förblir tomt (Missing).

### 6.4 Kedjan ur Sammanslagningen

- **Underlaget:** posterna i `clash_pole` för spannets två rader. Bara stolpar med Kedja = Häng räknas, och bara faser där både längd och vikt är ifyllda. `chainFromPoles` får dem som `PoleChains`, ett par per fas.
- **Regeln (1.2, fråga 3):**
  - Inga par ger inget värde. I automatiskt läge visas då "Fyll i ”Isolatorkedjans längd (m)” här eller i Sammanslagningen.".
  - Alla par lika ger det paret.
  - Olika par ger det med kortast längd, eftersom en kort kedja ger störst skillnadskraft. Vikten följer med paret, och en varning visas.
  - En spännstolpe i spannet ger en varning. Arket antar hängkedjor på båda sidor om isspannet.
- **Kolumnen Källa** har "Sammanslagningen" med ett verktygstips som visar stolparna och faserna, eller spannet av längder när de skiljer sig.
- **Steg 1** har en längd och en vikt, som arket. Olika kedjor vid de två stolparna utreds i avsnitt 17.

### 6.5 Spannet och isspannen

- Med Spannet som källa är minsta och största isspann spannets längd. Tabellen får då en rad med spannets kraft och mall (1.2, fråga 2).
- I läget Ny räknas längden exakt (187,3). I läget Excel avrundar arket till heltal (187), med varningen "Arket avrundar …" (I7).
- Saknar spannet längd visas "Spannet saknar spannlängd i Stolptabell efter. Fyll i ”Minsta isspann (m)” och ”Största isspann (m)”.".

### 6.6 Manuellt läge

- Användaren skriver kedjan och isspannen själv, och väljer en linberäkning i rullistan (Missing "Välj en linberäkning." utan val).
- Intervallet och antalet spann har samma förval som i automatiskt läge, men inte Normalspannet.
- Islasten har förvalet 10 N/m och använder aldrig ByggPM-värdet (1.1, punkt 15).
- En ny manuell beräkning får faslinans linberäkning efter (6.2) som förval när den finns.

### 6.7 Kopiera

- En manuell beräkning kopieras med alla fält, läget och linberäkningen. Anteckningen blir "{anteckning} (kopia)".
- En automatisk beräkning blir en manuell kopia (1.2, fråga 5):
  - alla värden som gäller skrivs in som egna, också ett ByggPM-värde för islasten;
  - Normalspannet blir antalet som eget värde;
  - linberäkningen blir den som användes;
  - anteckningen blir "Kopia av {Stolpnr a}–{Stolpnr b}".

---

## 7. Fliken

### 7.1 Placering

- `lisSida`, med texten "Lokal islast", adopteras sist i `flikar`, efter `smslSida`.
- Koden använder `flikar.pageIndex(...)` och inga fasta index.

### 7.2 Skiss

```
┌ Lokal islast ──────────────────────────────────────────────────────────────────────────────────┐
│ Lokal islast  [Spann ▼ ST0102–ST0103 (187,30 m)] [+ Lägg till spannet] [+ Ny manuell]           │
│               [Kopiera] [Ta bort]                                                              │
│ ┌ lisLista ──────────────────────────────────────────────────────────────────────────────────┐ │
│ │ Spann │ Läge │ Linberäkning │ Isspann m │ Islast N/m │ Antal spann │ F N │ Mall nr │ Antecknin │ │
│ └────────────────────────────────────────────────────────────────────────────────────────────┘ │
│ ┌ Indata ────────────────────────────────────────┐ ┌ Underlag ─────────────────────────────────┐│
│ │ Linberäkning [▼ Faslinan efter (automatisk)  ] │ │ Spann                       ST0102–ST0103 ││
│ │ (•) Ny  ( ) Excel  (i)                         │ │ Spannlängd (m)                     187,30 ││
│ │ ┌ lisIndataGrid ─────────────────────────────┐ │ │ …                                         ││
│ │ │ Uppgift                     Värde  Källa   │ │ │ Utgångsläge   Lastfall 11 i Ep: Vindstilla,││
│ │ │ Isolatorkedjans längd (m)     3,6  Sammans.│ │ │               0 °C, islast 0,00 N/m       ││
│ │ │ Lokal islast per lina (N/m)    30  ByggPM  │ │ │ Linkraft i lastfall 11, H₀ (N)      19000 ││
│ │ └────────────────────────────────────────────┘ │ └───────────────────────────────────────────┘│
│ │                             [(i) Islastkarta]  │                                               │
│ │ Anteckning [                                ]  │                                               │
│ └────────────────────────────────────────────────┘                                               │
│ Resultat   1 spannlängd i läget Ny.                                                              │
│ ┌ lisResultatGrid ─────────────────────────────────────────────────────────────┐                │
│ │ Spannlängd m │ Skillnadskraft F N │ Nedhäng vertikal projektion b m │ Mall nr │ Anmärkning │    │
│ └──────────────────────────────────────────────────────────────────────────────┘                │
│ (lisInfo, dämpad text)                                                                           │
└──────────────────────────────────────────────────────────────────────────────────────────────────┘
```

### 7.3 Kontrollerna

Namnen följs ordagrant. Prefixet är `lis`.

- **`lisTopPanel`** (Dock Top):
  - `lisRubrik` (Heading) "Lokal islast";
  - `lisSpannDrop`: alla spann i Stolptabell efter (`lineheight::afterSpans`) i tabellens ordning, med texten "{a}–{b} ({längd} m)" (U+2013, längden med två decimaler eller utan längd);
  - `lisLaggTillBtn` "Lägg till spannet" (`StockIcon::Add`): skapar en automatisk beräkning för spannet, eller väljer den som redan finns;
  - `lisNyManuellBtn` "Ny manuell beräkning";
  - `lisKopieraBtn` "Kopiera" och `lisTaBortBtn` "Ta bort", som i listan Linberäkningar;
  - `lisLista` (DataGrid, cirka 130 px hög).
- **Listans ordning:** först de automatiska i Stolptabell efters ordning, sedan de manuella efter id.
- **Listans kolumner:**
  - "Spann" (130): "{a}–{b}" eller "Manuell";
  - "Läge" (60);
  - "Linberäkning" (240);
  - "Isspann" / "m" (110): "187,3" eller "165–225";
  - "Islast" / "N/m" (70), det värde som gäller, och "Antal spann" (80);
  - "F" / "N" (80): `maxForceText`;
  - "Mall" / "nr" (90): `mallRangeText`;
  - "Anteckning" (autosize).

  Snedstrecket betyder en andra rubrikrad, `setHeaderLines(2)`.
- **`lisIndataGrp`** (GroupBox "Indata"):
  - `lisLinLbl` "Linberäkning" med `lisLinDrop`.
    - I manuellt läge har den "Välj linberäkning" och alla linberäkningar, med samma text som i listan Linberäkningar.
    - I automatiskt läge är den avstängd och visar "Faslinan efter ombyggnad: {linberäkningens text}".
  - `lisNyRadio` "Ny" och `lisExcelRadio` "Excel" (gruppen `lisLage`), och `lisLageInfoBtn` (`StockIcon::Information`, tooltip "Avstegen från Excel-arket").
  - `lisNyRadio` har tooltipen "Ny rättar felen i Excel-arket och löser jämvikten exakt. Excel räknar som arket. Båda utgår från lastfall 11."
  - `lisIndataGrid`: tre kolumner och sju rader i `kInputFields`-ordning.
    - "Uppgift" (240, låst, `fieldLabel`).
    - "Värde" (80, högerställd, Text). Ett värde som inte är eget visas med dämpad text (`setCellColor`), också ByggPM-värdet.
    - "Källa" (150, Choice med `sourceChoices(field, kind, hasByggPmIce(kind, linked))`). Choice-cellen låses när fältet bara har ett val. Valen byggs om vid varje omräkning, så att ByggPM kommer och går med Dokumentation.
    - `SheetGrid` ger klistra in, kopiera och Delete i kolumnen Värde, så ett block G3:G9 från Excel går att klistra in. Inklistring ger egna värden.
    - Islastens rad har verktygstipsen i 7.7, och snabbmenyn har där också posten "Islastkarta…" (7.8).
  - **`lisIslastInfoBtn`** (Button med `StockIcon::Information` och texten "Islastkarta") under `lisIndataGrid`, högerställd under kolumnen Källa. Tooltipen står i 7.7. Knappen öppnar islastkartan (7.8) och är tänd också i ett skrivskyddat projekt och utan vald beräkning.
  - `lisAnteckningLbl` "Anteckning" och `lisAnteckning` (TextInput).
- **`lisUnderlagGrp`** (GroupBox "Underlag"):
  - `lisUnderlagGrid`, skrivskyddad med "Uppgift" och "Värde", och raderna ur `infoRows`.
  - Raderna visar också utgångsläget: raden "Utgångsläge" med "Lastfall 11 i Ep: {namn}, {temperatur} °C, islast {I} N/m", och raden "Linkraft i lastfall 11, H₀ (N)". Båda finns i båda lägena.
- **`lisResultatRubrik`** (Heading) "Resultat" och **`lisStatus`** (elide).
- **`lisResultatGrid`** (Fill, skrivskyddad `SheetGrid`):
  - kolumnerna "Spannlängd" / "m" (90), "Skillnadskraft F" / "N" (120), "Nedhäng vertikal projektion b" / "m" (200) och "Mall" / "nr" (70), alla högerställda, och "Anmärkning" (autosize);
  - färgerna som i 3.2: kolumn 1 grå (217, 217, 217), och de andra orange (252, 213, 180) på rad 0, 2, 4 … och vita på rad 1, 3, 5 …;
  - i mörkt läge samma regel som Linberäkningens formulär;
  - i läget Ny har F verktygstipset "Vänster sida: {F_L} N, höger sida: {F_R} N".
- **`lisInfo`** (Dim, wrap), ordagrant: "Skillnadskraften på hängkedjan intill ett isbelagt spann när bara det spannet får den lokala islasten (lastfall III, lokal islast), enligt arket Lokal islast i Linberäkning.xlsm. Isspannet ligger mitt i sträckan mellan två spännstolpar, de andra spannen är lika långa som normalspannet och alla hängkedjor är lika. Beräkningen utgår från linkraften i lastfall 11 i linberäkningen, som arket. En automatisk beräkning hämtar islasten ur Dokumentation (ByggPM) när den är ifylld där, och annars gäller 10 N/m."

### 7.4 Redigeringen

- Ändringar sparas när de görs (commit), som i Sammanslagning, och fliken räknas sedan om.
- **Värde:** `setOwn` (`acceptField`) och `saveLocalIceCalc`. En text som inte passar ger rutan "Klistra in" eller statusraden, och sparas inte.
- **Källa:** `chooseSource` och `saveLocalIceCalc`.
- **Islasten** (6.3):
  - Valen i Källa sparas direkt. "ByggPM" tömmer den egna texten. "10 N/m (förval)" tömmer den utan ByggPM men skriver "10" med ByggPM. "20 N/m" och "30 N/m" skriver "20" och "30".
  - Ett skrivet värde blir eget, också när ByggPM är ifyllt.
  - Delete i Värde tömmer det egna värdet. ByggPM-värdet gäller då igen när det är ifyllt, och annars förvalet 10 N/m.
  - Ett ändrat värde i Dokumentation syns nästa gång fliken visas (8).
- **Läget, linberäkningen och anteckningen** sparas direkt.
- **Lägg till spannet:** finns spannet redan väljs dess beräkning. Annars skapas en automatisk beräkning med läget Ny och alla egna fält tomma.
- **Ny manuell beräkning** följer 6.6. **Kopiera** följer 6.7. **Ta bort** frågar som Linberäkningens Ta bort.
- **Islastkarta** och snabbmenyns "Islastkarta…" öppnar kartan (7.8).
- **Ett skrivskyddat projekt** ger skrivskyddade tabeller och stänger av knappar, radioknappar, rullistor och anteckningen. Islastkarta och i-knappen vid läget fungerar.

### 7.5 Stolptabell efter

- **Snabbmenyn** får posten "Lokal islast för spannet {a}–{b}" (`addRangeMenuItems` för skedet efter, 1.2, fråga 6).
  - Spannet är raden och nästa rad som inte är helt tom.
  - Posten skapar eller väljer spannets beräkning och visar fliken.
  - Den syns inte på sista raden eller utan granne.
- **Frågan Radera** (`rangeNote`) får raden "Lokal islast för {n} spann tas också bort." när de valda raderna bär automatiska beräkningar.
- Lokal islast syns inte annars i Stolptabell efter.

### 7.6 Förhandsgranskning

- Paket 4 bygger med `-DGLAZE_TOOLS=ON` och kör `glaze-render` på `src/windows/main_window.h`. Bilden läggs i scratchpad, inte i repot, och granskas med Read.
- En kopia med fliken vald visar fliken.
- Dokumentationens rader byggs i kod och syns inte i förhandsbilden. Raden Lokal islast prövas i handtestet.
- Islastkartan sätts i kod och syns inte i förhandsbilden av `LineCalcInfoDialog`. glaze-render hittar inte heller `res/assets.bin`, eftersom `res/` inte ligger ovanför `src/windows`. Paket 2 granskar PNG:en med Read (12.6), och handtestet visar dialogen.

### 7.7 Texterna (ordagrant)

**Hela beräkningen.** Den första upplysningen visas i `lisStatus`, och fältet markeras i Indata.

| Slag | Text | När |
|---|---|---|
| Missing | Dokumentation visar ingen linberäkning för faslinan efter ombyggnad. | automatisk |
| Missing | Välj en linberäkning. | manuell utan val |
| Error | Linberäkningen finns inte längre. Välj en annan. | manuell, id:t saknas |
| Missing/Error | Linberäkningen räknas inte: {första upplysningen} | |
| Error | Lastfall 11 används inte i linberäkningen. Arket räknar från linkraften där. | båda lägena: lastfall 11 saknar namn, eller Y i lastfall 11 ≤ 0 |
| Missing | Dokumentation visar inget normalspann för faslinan efter ombyggnad. | Normalspannet valt |
| Missing/Error | Normalspannet räknas inte: {första upplysningen} | Normalspannet valt |
| Warning | Spannet ligger inte i faslinans normalspann ({från}–{till}). | automatisk |
| Missing | Spannet saknar spannlängd i Stolptabell efter. Fyll i ”Minsta isspann (m)” och ”Största isspann (m)”. | automatisk |
| Missing | Fyll i ”{rubrik}” här eller i Sammanslagningen. | automatisk, kedjan saknas |
| Warning | Kedjorna i Sammanslagningen skiljer sig ({min}–{max} m). Beräkningen använder den kortaste, {l} m och {m} kg. | automatisk |
| Warning | {Stolpnr} är en spännstolpe i Sammanslagningen. Arket antar hängkedjor på båda sidor om isspannet. | automatisk |
| Missing | Lokal islast i Dokumentation är inget giltigt tal. Rätta värdet där eller välj en islast här. | automatisk, tom egen islast och ett ByggPM-värde som `acceptField` inte godtar |
| Missing | Fyll i ”{rubrik}”. | tomt fält utan källa |
| Error | Isolatorkedjans längd måste vara större än 0. | l_k ≤ 0 |
| Error | Minsta isspann måste vara större än 0. | min ≤ 0 |
| Error | Största isspann får inte vara mindre än minsta isspann. | max < min |
| Error | Intervallet måste vara större än 0. | steg ≤ 0 |
| Error | Antal spann mellan spännstolpar måste vara ett heltal, minst 1. | N |
| Error | Det blir {n} spannlängder. Högst 1000 går att räkna, öka intervallet. | I10 |
| Error (Excel) | Arket räknar isspann och intervall som heltal upp till 32767. ”{rubrik}” är för stort. | min, max eller max + steg > 32767 |
| Error (Excel) | Intervallet blir 0 när arket avrundar det till heltal. | I7 |
| Warning (Excel) | Arket avrundar ”{rubrik}” till {n}. | heltalet skiljer från texten |

**Per rad.** Texten visas i Anmärkning.

| Slag | Text | När |
|---|---|---|
| Warning (Excel) | Felaktigt värde: arket når inte 0,0005 m. | I12 |
| Error (Excel) | Arket fastnar här och räknar utan slut. | I4 |
| Error (Excel) | Kedjan står rakt ut, och arket delar med noll. | abs(u0) = l_k |
| Error (Ny) | Ingen lösning: kedjorna når inte jämvikt. | 5.5 |

**Statusraden med resultat:**
- "{n} spannlängder i läget Ny." och "{n} spannlängder i läget Excel.";
- "1 spannlängd i läget …" vid en rad;
- " {k} med anmärkning." läggs till när det finns anmärkningar.

**Verktygstipsen för islasten:**
- Källa med källan ByggPM: "Värdet kommer ur Dokumentation, raden Lokal islast (ByggPM)."
- Värde när islasten är egen och ByggPM är ifyllt: "ByggPM anger {v} N/m. Delete eller valet ByggPM återställer det värdet." Här är {v} ByggPM-värdet med decimalkomma.
- `lisIslastInfoBtn`: "Lokal islast enligt SS-EN 50341-2-18, 4.5.2/SE.2, med en karta över områdena."

### 7.8 Islastkartan (knappen `lisIslastInfoBtn`)

- **Visningen:** `lisIslastInfoBtnClicked` och snabbmenyns "Islastkarta…" öppnar `LineCalcInfoDialog` med `setDocument("Lokal islast per lina", kalkyl::res::kLocalIceMapMd)` och `run(*this)`.
  - Inget nytt fönster och ingen bildkod. MarkdownView slår upp `![…](karta/islast)` som tillgången `karta`/`islast` i `assets.bin`, som `main` redan läser för ikonen.
  - Bildens storlek är dess pixlar delat med skalningen, krympt till vyns bredd med proportionerna kvar. Dialogen rullar.
- **Varför så:** GlazeUI avkodar bara PNG, inte SVG. En PNG i `assets.bin` går samma väg som programikonen, och en md-text med bild behöver ingen kod. En ritning på en Canvas (som `ClashGeometryView`) hade krävt ett nytt OBJECT-bibliotek och en widget.
- **Texten** `res/lokal_islast_karta.md`, ordagrant nedan:
  - byggs in som `kalkyl::res::kLocalIceMapMd` i `generated/res/lokal_islast_karta.h` av `src/CMakeLists.txt`, som `kClashExcelMd`;
  - får inte innehålla `)md"` eller `@`.
- **Bilden** `res/islastkarta.png` ritas av `res/rita_islastkarta.ps1`:
  - Windows PowerShell 5.1 och System.Drawing (GDI+), som `rita_ikon.ps1`.
  - 760 × 960 enheter ritade i dubbel upplösning: 1520 × 1920 px, `ScaleTransform(2, 2)`, kantutjämning och `TextRenderingHint.AntiAliasGridFit`. Bakgrunden är vit och ogenomskinlig, så att kartan går att läsa i både ljust och mörkt läge.
  - Projektionen och koordinaterna står i bilaga 19 (samma som utkastet `islastkarta.py`).
  - **Ritordningen:**
    1. vit bakgrund och rubriken;
    2. Sverige fyllt med #eef4fb;
    3. zonerna, klippta mot Sveriges kontur (`SetClip`):
       - över 30 N/m med #f4b183;
       - kalfjäll snedstreckat: linjer var 8:e enhet i 45°, 2,2 enheter breda, #555555 på #e8e8e8. Linjerna ritas inom zonen, eftersom en HatchBrush inte följer skalningen;
       - kustbältet med #9dc3e6;
    4. konturerna av Sverige (svart, 1,6), Öland och Gotland (fyllda med #eef4fb, svart 1,2);
    5. Dalälven streckad (#1f5fbf, 2, streck 6 och mellanrum 3) med namnet i kursiv #1f5fbf;
    6. de 16 orterna, med en röd prick (#c00000, radie 3,5) och namnet till höger;
    7. teckenförklaringen i en vit ruta med grå ram (#999999) nere till höger, x från 420, bredd 330, med höjden efter texten;
    8. två rader längst ned i #444444.
  - **Typsnittet** är Segoe UI i px (`GraphicsUnit.Pixel`):
    - rubriken 18 fet;
    - orterna 13 fet;
    - teckenförklaringens rubrik 15 fet och värdena 14 fet;
    - förklaringarna 12 och raderna längst ned 12.

    Förklaringarna radbryts efter uppmätt bredd (`MeasureString`, högst 290 enheter). Ingen text får överlappa en annan eller kartans kontur.
  - **Kodningen:** Windows PowerShell 5.1 läser en fil utan BOM som ANSI, så å, ä och ö blir fel.
    - Skriptet börjar med en kontroll som stoppar när `'å'.Length` inte är 1. Felmeddelandet är skrivet utan å, ä och ö.
    - Skriptet körs med `Get-Content -Raw -Encoding UTF8` (res/CLAUDE.md).
  - Skriptet skriver bara `islastkarta.png` i sin egen katalog. Med tom `$PSScriptRoot` använder det `res` under aktuell katalog, som `rita_ikon.ps1`. Bilden checkas inte in (`.gitignore`), bara `assets.bin`.
- **Tillgången:** `res/assets.txt` får listan sist:
  ```text
  list karta 760
  img  islast islastkarta.png
  ```
  - Packningen är `glazeassets pack res/assets.txt res/assets.bin`, och sedan körs `verify`.
  - Ikonens poster (`app` och `app32`) ska bli byte-identiska med de gamla. Därför tas `ikon-256.png` och `ikon-32.png` ur den gamla filen med `glazeassets extract`, inte ur en ny körning av `rita_ikon.ps1`.
  - `kalkyl.ico` rörs inte.
- **Texterna på kartan (ordagrant):**
  - Rubriken: "Lokal islast per lina, SS-EN 50341-2-18, 4.5.2/SE.2"
  - Floden: "Dalälven"
  - Orterna: Kiruna, Haparanda, Luleå, Skellefteå, Umeå, Lycksele, Östersund, Sundsvall, Sveg, Mora, Falun, Gävle, Stockholm, Göteborg, Jönköping och Malmö.
  - Teckenförklaringens rubrik: "Teckenförklaring". Varje post har ett värde och en förklaring:

    | Värde | Förklaring |
    |---|---|
    | "10 N/m" | "Sverige i allmänhet" |
    | "minst 20 N/m" | "Kusten mellan Gävle och Haparanda, en zon några mil bred i öppen terräng mot havet. Ledningar i klass A och spann med korsning av ledningar i klass B." |
    | "minst 30 N/m" | "Norr om Dalälven, höglänt terräng från ungefär 400 m ö.h. Ledningar i klass A och spann med korsning av ledningar i klass B." |
    | "fall till fall" | "Kalfjäll ovanför skogsgränsen. Islasten kan bli betydligt större och bestäms för varje fall." |

  - Raderna längst ned:
    - "Schematisk karta, ritad efter texten i standarden. Gränserna är ungefärliga."
    - "Där större islast kan väntas måste högre värden övervägas. Ett värde i ByggPM går före kartan."
- **`res/lokal_islast_karta.md` (ordagrant):**

  ```markdown
  # Lokal islast per lina

  Lokal islast är islasten i ett enda spann medan grannspannen är isfria. Vindstilla kan antas. Värdet anges i N/m lina och läggs på linans egentyngd i isspannet.

  ## Värdet i ByggPM går först

  Är Lokal islast ifylld i Dokumentation (de gula raderna, Enligt ByggPM) använder en automatisk beräkning det värdet, före kartan och förvalet. Det går att välja ett annat värde, och Delete i Värde eller valet ByggPM återställer det. En manuell beräkning använder inte ByggPM-värdet. Där är förvalet 10 N/m.

  ## Standarden

  SS-EN 50341-2-18, avsnitt 4.5.2/SE.2, anger:

  - **10 N/m** i Sverige i allmänhet. För ledningar i områden där större lokal islast kan väntas måste högre värden övervägas.
  - **Minst 20 N/m** inom en zon som är några mil bred, i öppen terräng mot havet längs kusten mellan Gävle och Haparanda. Där ska ledningar i klass A, och spann med korsning av ledningar i klass B, dimensioneras för minst 20 N/m.
  - **Minst 30 N/m** norr om Dalälven, i höglänt terräng från ungefär 400 m ö.h. och uppåt. Där ska ledningar i klass A, och spann med korsning av ledningar i klass B, dimensioneras för minst 30 N/m.
  - **Kalfjäll** ovanför skogsgränsen. Där kan den lokala islasten bli betydligt större än värdena ovan. Inget värde kan anges i förväg, och islasten bestäms för varje fall. Välj Eget.

  ## Karta

  ![Schematisk karta över områdena för lokal islast](karta/islast)

  Kartan är schematisk och ritad efter standardens text. Standarden anger områdena i text, inte som karta, och gränserna på kartan är ungefärliga. Standardens "some tenths of km" läses som några mil (tiotals kilometer).
  ```

### 7.9 Raden Lokal islast i Dokumentation

- `kByggPmRows` i `src/windows/main_window.cpp` får raden sist bland de gula, direkt efter Min temp:
  ```cpp
  {"Lokal islast", nullptr, &kAmber, Side::Both, Unit::NPerM, "local_ice", "", std::nullopt, std::nullopt},
  ```
- `enum class Unit` får `NPerM`, och kommentaren nämner N/m. `numberEditor` får `case Unit::NPerM: spec.suffix = " N/m"; break;`. Cellen visar "30 N/m", som Max temp visar "50 °C".
- Nyckeln `"local_ice"` är samma text som `kalkyl::projectdb::kLocalIceDocKey` (10.4). En kommentar vid raden säger det.
- Förvalet är tomt, också i ett nytt projekt. Raden läggs inte i `kNewProjectDefaults`.
- Sparningen går genom `byggPmGridCommitted` och `saveDocValue`, som för Max temp. Det behövs ingen ny kod för sparningen, och Referens fungerar som på de andra raderna.
- Rubriken "Projekt ■ Enligt ByggPM ■■■ Före ■ Efter ■" ändras inte. Den gula rutan gäller redan Enligt ByggPM, och radtonen växlar inom gruppen av sig själv (`rowTone`).
- Raden hittas på nyckeln, aldrig på ett radnummer (`defIndexForKey`).

---

## 8. Omräkning

- `refreshLocalIce()` läser `localIceSources` en gång och kör `evaluateLocalIce` för varje beräkning, så att listan blir aktuell. Sedan fylls Indata, Underlag och resultatet för den valda beräkningen, med Källa-valen ur `hasByggPmIce`.
- **Omräkningen körs:**
  - när fliken visas (`flikarChanged`, med `localIceTabShown()`);
  - efter varje egen ändring;
  - efter `refreshLineCalcs`, `reloadAfterChange` och `refreshAutomatic` när fliken visas.
- Ändringar i Stolptabell efter, Dokumentation (också Lokal islast), Sammanslagning, Normalspann och linberäkningens lastfall syns därför nästa gång fliken visas.
- Ingen signatur behövs, eftersom 1000 rader tar några tiotals millisekunder. Resultatet lagras inte.

---

## 9. Excel-läget i detalj (för paket 1)

- **Heltalen:** `detail::vbaInteger` avrundar som VBA:s tilldelning till Integer: halvvägs till jämnt. Utanför −32768..32767 blir svaret tomt, vilket ger Error. Regeln gäller min, max och steg. `isspann` går i heltalssteg som `For`-slingan: min, min + steg, … ≤ max. max + steg > 32767 ger overflow och Error (7.7).
- **Antalet spann:** heltalet används med `Int((N − 1) / 2)`.
- **Utgångsläget:** H₀ = `basis.case11ForceN`, och lasten i längdändringen och de vertikala lasterna är qₑ (`basis.weightNPerM`), som arket. Ingen upplysning ges om lastfall 11:s temperatur, is eller vind (I2).
- **YMax** = `stateTensionN(basis, 0, q₁, Excel)`, som räknar K1, c och D som rad 151–153 med `basis.pi` och sigmaRef = σₚ₀.
- **Slingan:** den skrivs som en yttre slinga med `gwd` som `continue`. Varje varv genom `gwd` räknas mot `kExcelPassLimit`. Int är `std::floor`.
- **Resultaten:**
  - `forceN` = deltay0, och `forceLeftN` = `forceRightN` = deltay0;
  - `tensionN` = ymedel;
  - `sagM` och `mall` är uttrycken utan Int;
  - `excelEndGapM` = u0 vid slutet;
  - abs(u0) > avbrott ger Warning.
- **Texterna:**
  - `forceText` = Int(deltay0) som heltal;
  - `sagText` = Int(q₁·L²/8/ymedel·100)/100 med två decimaler;
  - `mallText` = Int((2000/L)²·q₁·L²/8/ymedel).

  Uttrycken räknas i exakt den ordningen.
- **`std::pow`:** `^` blir `std::pow`, också för `^ 2`, i samma ordning som VBA. Facit i 12.1 räknades så.

---

## 10. Lagring och migrering

### 10.1 Steg 13 (`dev::kStep13` sist i `libs/projectdb/dev_migration.h`)

```sql
-- Steg 13 (user_version 12 -> 13): Lokal islast (arket Lokal islast i Linberäkning.xlsm), en rad per
-- beräkning. En automatisk beräkning gäller spannet mellan raderna row_a < row_b i Stolptabell efter
-- (pole_after.row_id), en per spann; den tas bort när raderna inte längre är grannar (pruneLocalIceCalcs)
-- och när Kopiera från Stolptabell före ersätter raderna. En manuell har inga rader och pekar på
-- line_calc.id utan främmande nyckel (automatiska linberäkningar återskapas med samma id); NULL = ingen
-- vald. De sju talen är användarens egna värden som kanonisk decimaltext, NULL = källan eller förvalet
-- gäller. Resultatet sparas inte. Tabellen börjar tom.
CREATE TABLE IF NOT EXISTS local_ice_calc (
    id             INTEGER PRIMARY KEY,
    kind           TEXT    NOT NULL CHECK (kind IN ('automatic', 'manual')),
    row_a          INTEGER,
    row_b          INTEGER,
    line_calc_id   INTEGER,
    mode           TEXT    NOT NULL DEFAULT 'new' CHECK (mode IN ('excel', 'new')),
    note           TEXT    NOT NULL DEFAULT '',
    chain_length_m TEXT,
    chain_mass_kg  TEXT,
    min_span_m     TEXT,
    max_span_m     TEXT,
    step_m         TEXT,
    ice_n_per_m    TEXT,
    span_count     TEXT,
    span_count_from_normal_span INTEGER NOT NULL DEFAULT 0 CHECK (span_count_from_normal_span IN (0, 1)),
    created_utc    TEXT    NOT NULL,
    modified_utc   TEXT    NOT NULL,
    CHECK ((kind = 'automatic' AND row_a > 0 AND row_a < row_b AND line_calc_id IS NULL)
        OR (kind = 'manual' AND row_a IS NULL AND row_b IS NULL AND span_count_from_normal_span = 0))
);
CREATE UNIQUE INDEX IF NOT EXISTS local_ice_calc_span ON local_ice_calc(row_a, row_b);
```

- `kSchemaVersion` blir 13. `kExpectedTablesSql` får `'local_ice_calc'`, och `kExpectedTableCount` blir 23.
- `libs/projectdb/CMakeLists.txt` länkar `kalkyl_localicecalc`.
- `ice_n_per_m` NULL betyder ByggPM-värdet eller förvalet 10 (6.3). Valet "10 N/m (förval)" med ByggPM lagras som "10".

### 10.2 Att posterna följer raderna

- **`pruneLocalIceCalcs(d)`** tar bort de automatiska beräkningar vars (row_a, row_b) inte finns bland `lineheight::afterSpans(rows)`. Det är samma regel som `pruneClashSpans` och `pruneLineHeights`.
  - Den körs i `setPoles` för efter, efter `pruneClashSpans`, i samma transaktion.
  - Kvarvarande poster skrivs aldrig om.
- **`copyBeforeToAfter`** kör `DELETE FROM local_ice_calc WHERE kind = 'automatic'` i samma transaktion som de andra raderna där. De manuella står kvar.
- **`pruneLocalIceLinks(d)`** kör `UPDATE local_ice_calc SET line_calc_id = NULL WHERE line_calc_id IS NOT NULL AND line_calc_id NOT IN (SELECT id FROM line_calc)`.
  - Den körs sist i varje transaktion som kan ta bort rader i `line_calc`, till exempel `removeLineCalc` och synkningen av de automatiska.
  - En automatisk linberäkning som återskapas med samma id i samma transaktion behåller länken.
- **`saveLocalIceCalc`** för en automatisk beräkning kräver att raderna är grannar. Annars blir svaret NotFound med texten "Spannet finns inte längre i Stolptabell efter.". Ett spann som redan har en beräkning ger Invalid med texten "Spannet har redan en Lokal islast.".

### 10.3 Migreringstestet (`testMigrateFromStep12` i `tests/projectdb_test.cpp`)

- Testet följer `testMigrateFromStep11`.
  1. Ett v0.4.0-projekt skrivs.
  2. `kStep5`–`kStep12` körs.
  3. `PRAGMA user_version = 12` sätts.
  4. Rader läggs in i `pole_after` (med `row_id`), `line_calc`, `clash_settings`, `clash_pole`, `clash_span` och `line_height_span`.
- Projektet öppnas sedan med den nya koden. Testet kontrollerar:
  - att user_version är 13;
  - att alla gamla rader finns kvar orörda;
  - att `local_ice_calc` finns och är tom;
  - att en automatisk beräkning på två grannrader och en manuell går att spara och läsa på det migrerade projektet;
  - att `docValues` saknar nyckeln `local_ice`, och att `evaluateLocalIce` för den automatiska beräkningen ger tom `linked.byggPmIceText` och islasten "10" med `Source::Default`;
  - att `setDocValue` med `local_ice` = "30" går att spara, finns kvar efter publicering och omöppning, och ger `linked.byggPmIceText` "30" och islasten "30" med `Source::ByggPm`.

### 10.4 Lokal islast i Dokumentation

- Värdet ligger i `doc_value` med nyckeln `local_ice` (`kLocalIceDocKey`), som Projektnamn och Projektnummer. Det är en fri nyckel: ingen ny tabell, ingen kolumn och ingen ändring i steg 13.
- Värdet är kanonisk decimaltext ur Dokumentationens talfält. Tomt värde och tom referens tar bort raden, som för alla uppgifter.
- `setDocValue` kontrollerar inte talet, eftersom övriga nycklar är fria. Lokal islast kontrollerar det när det används (6.3).
- Ett gammalt projekt saknar raden och får tom text, alltså förvalet 10 N/m (10.3).
- `setDocValue` med nyckeln kör ingen synkning. De automatiska beräkningarna lagrar inte islasten, och den hämtas vid varje omräkning.
- **Antagandet:** `libs/projectdb/CLAUDE.md` säger att `doc_value(key, value, reference)` har en rad per uppgift och att övriga nycklar är fria. Paket 3 bekräftar det i koden. Krävs ändå en schemaändring säger paket 3 till, och samordnaren beslutar.

---

## 11. API (bindande)

### 11.1 `libs/localIceCalc` (nytt bibliotek `kalkyl_localicecalc`, namnrymden `kalkyl::localicecalc`, paket 1)

Biblioteket beror på `lineCalc` (PUBLIC) och `tableText` (PRIVATE). Det har inget fönster och ingen databas. Typerna står i den ordning filen behöver dem.

```cpp
// libs/localIceCalc/local_ice_calc.h
#pragma once
#include "lineCalc/line_calc.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kalkyl::localicecalc {

using linecalc::CalcMode;
using IssueKind = linecalc::LineIssueKind;

inline constexpr int    kMaxRows        = 1000;     // I10, båda lägena
inline constexpr double kExcelTolerance = 0.0005;   // avbrott i arket, m
inline constexpr int    kExcelPassLimit = 100000;   // I4: varv genom gwd innan Error
inline constexpr int    kBaseCaseId     = 11;       // linkraft(2, 4): utgångsläget i båda lägena (I2)
inline constexpr std::string_view kDefaultStep = "5";        // m (planen 6.3)
inline constexpr std::string_view kDefaultIce = "10";        // N/m, standardens allmänna värde (planen 1.3)
inline constexpr std::array<std::string_view, 2> kPresetIce = {"20", "30"};  // N/m, valen utöver förvalet
inline constexpr std::string_view kDefaultSpanCount = "11";

// Indatafälten G3-G9, den valda linberäkningen (Line) och normalspannet (NormalSpan).
enum class Field { None, Line, NormalSpan, ChainLength, ChainMass, MinSpan, MaxSpan, Step, Ice, SpanCount };
inline constexpr std::array<Field, 7> kInputFields = {Field::ChainLength, Field::ChainMass,
    Field::MinSpan, Field::MaxSpan, Field::Step, Field::Ice, Field::SpanCount};

// Arkets rubrik för fältet, ordagrant ur C3-C9, t.ex. "Isolatorkedjans längd (m)".
// Line ger "Linberäkning" och NormalSpan "Normalspann".
std::string_view fieldLabel(Field field);

// En upplysning. row -1 gäller hela beräkningen, annars index i Result::rows. Texterna i planen 7.7.
struct Issue {
    IssueKind kind = IssueKind::Error;
    Field field = Field::None;
    int row = -1;
    std::string message;
};

// Sju texter i kInputFields-ordning: kanonisk decimaltext med punkt, tom = inte ifyllt.
struct InputText {
    std::string chainLengthM;   // G3
    std::string chainMassKg;    // G4
    std::string minSpanM;       // G5
    std::string maxSpanM;       // G6
    std::string stepM;          // G7
    std::string iceNPerM;       // G8
    std::string spanCount;      // G9
    bool operator==(const InputText&) const = default;
};
std::string& textOf(InputText& in, Field field);
const std::string& textOf(const InputText& in, Field field);

// Texten användaren skrev (decimalkomma eller punkt) som kanonisk text; tom text ger "" (töm).
// Tomt svar = passar inte: inget tal, negativt, eller inget heltal i SpanCount.
std::optional<std::string> acceptField(Field field, std::string_view text);

// Slaget av beräkning (planen 6.1).
enum class Kind { Automatic, Manual };

// En beräkning som den lagras (planen 10.1). own är användarens egna värden; tom text = källan
// eller förvalet i planen 6.3 gäller.
struct StoredCalc {
    std::int64_t id = 0;                       // 0 = ny, inte sparad
    Kind kind = Kind::Automatic;
    std::int64_t rowA = 0;                     // automatisk: spannets rader (row_id), rowA < rowB
    std::int64_t rowB = 0;
    std::optional<std::int64_t> lineCalcId;    // manuell: vald linberäkning
    CalcMode mode = CalcMode::New;
    std::string note;
    InputText own;
    bool spanCountFromNormalSpan = false;      // bara automatisk
    std::string createdUtc;                    // sätts vid sparning
    std::string modifiedUtc;
    bool operator==(const StoredCalc&) const = default;
};

// Linans och linberäkningens tal som arket läser ur VBA-globalerna (planen 3.4), och lastfall 11,
// som är utgångsläget i båda lägena (planen 5.7).
struct LineBasis {
    double weightNPerM = 0;     // qe, J17
    double areaMm2 = 0;         // linarea, J9
    double ePermanentMpa = 0;   // ep, J12
    double alphaPerC = 0;       // alfa, J15 räknad som lineCalc gör
    double normalSpanM = 0;     // an, J3
    double epRefStressMpa = 0;  // SIGMA099 = sigma_p0
    double epRefTempC = 0;      // t099 = T_tr
    double pi = 3.1416;         // O10, bara läget Excel (I13)
    double gravity = 9.81;      // O11
    std::string case11Name;     // H i lastfall 11; tom = används inte
    double case11TempC = 0;     // G som räkningen använde
    double case11IceNPerM = 0;  // U
    double case11ForceN = 0;    // Y = linkraft(2, 4) = H0 i båda lägena (I2)
};
// Talen ur en räknad linberäkning (input efter resolveLineInput). Samma uttryck som lineCalc,
// så att H0 och YMax blir bitlika med arket. Lastfall 11 ur input.cases[10] och result.cases[10].
LineBasis basisOf(const linecalc::LineInput& input, const linecalc::LineResult& result);

// En stolpes hängkedjor i Sammanslagningen (clash_pole), som text ur posten.
struct PoleChains {
    std::string pole;                          // Stolpnr
    bool suspension = true;                    // Kedja = Häng
    std::array<std::string, 3> lengthM;        // FAS1-FAS3
    std::array<std::string, 3> massKg;
};

// Kedjan ur Sammanslagningen enligt planen 6.4.
struct ChainChoice {
    std::optional<double> lengthM;             // tomt = inga par
    std::optional<double> massKg;
    bool differ = false;                       // paren skiljer sig; den kortaste är vald
    double minLengthM = 0;
    double maxLengthM = 0;
    std::vector<std::string> tensionPoles;     // spannets stolpar med Kedja = Spänn
    std::string detail;                        // verktygstipset i kolumnen Källa
};
ChainChoice chainFromPoles(const std::vector<PoleChains>& poles);

// Det en automatisk beräkning hämtar (planen 6.2). projectdb fyller den; en manuell får en tom.
struct Linked {
    std::string spanLabel;                     // "ST0102–ST0103"
    std::optional<double> spanM;               // spannets längd ur Stolptabell efter
    ChainChoice chain;
    std::optional<int> normalSpanCount;        // antal spann i faslinans normalspann
    std::string normalSpanLabel;               // "ST0100–ST0112"
    std::string normalSpanIssue;               // varför normalSpanCount saknas (texterna i 7.7)
    bool spanInNormalSpan = true;
    std::string byggPmIceText;                 // Lokal islast i Dokumentation som den står; tom = inte ifylld
};

// Varifrån ett fälts värde kommer (planen 6.3). ByggPm = Lokal islast i Dokumentation.
// Preset = 10, 20 eller 30 N/m som egen text.
enum class Source { Own, Span, Clash, NormalSpan, ByggPm, Default, Preset, None };
struct FieldValue {
    std::string text;                          // kanonisk; tom = saknas
    Source source = Source::None;
};

// Sant när islasten har källan ByggPM att välja: en automatisk beräkning och en ifylld
// linked.byggPmIceText. En manuell beräkning har den aldrig (planen 6.3).
bool hasByggPmIce(Kind kind, const Linked& linked);

// Värdena som gäller för varje fält, och upplysningarna om källorna (kedjan, spannet, normalspannet,
// ByggPM). Islasten: egen text, annars ByggPM-värdet (hasByggPmIce, kontrollerat med acceptField),
// annars kDefaultIce.
struct Effective {
    std::array<FieldValue, 7> fields;          // kInputFields-ordning
    std::vector<Issue> issues;
};
Effective effectiveInput(const StoredCalc& calc, const Linked& linked);
InputText textOf(const Effective& effective);

// Valen i kolumnen Källa för fältet och slaget, i ordningen i planen 6.3, och det val som gäller.
// byggPmIce är hasByggPmIce(kind, linked) och påverkar bara Ice.
std::vector<std::string> sourceChoices(Field field, Kind kind, bool byggPmIce);
int sourceIndex(const StoredCalc& calc, Field field, bool byggPmIce);
// Ett val i kolumnen Källa (planen 6.3). Ett annat val än Eget tömmer det egna värdet, utom att
// "20 N/m" och "30 N/m" skriver "20" och "30", "10 N/m (förval)" skriver "10" när byggPmIce är sann
// (så att 10 går före ByggPM), och Normalspannet sätter flaggan. Eget skriver det värde som gäller
// (current) som eget.
void chooseSource(StoredCalc& calc, Field field, int index, const FieldValue& current, bool byggPmIce);
// Ett skrivet värde: acceptField, och det blir eget (Normalspannet släpps). false = passar inte.
bool setOwn(StoredCalc& calc, Field field, std::string_view typed);
// Kolumnen Källa som text: "Eget", "Spannet", "Sammanslagningen", "Normalspannet", "ByggPM",
// "5 m (förval)", "10 N/m (förval)", "20 N/m" ... Preset "10" ger "10 N/m (förval)".
std::string sourceText(Field field, const FieldValue& value);
// Kopian enligt planen 6.7: alltid manuell, med samma läge. Värdena som gäller, också ByggPM-värdet,
// blir egna.
StoredCalc copyOf(const StoredCalc& calc, const Effective& effective, std::optional<std::int64_t> lineCalcId,
                  const Linked& linked);

// Indata som tal i beräkningens läge (Excel: min, max och steg som heltal enligt arket, I7).
struct LocalIceInput {
    double chainLengthM = 0;
    double chainMassKg = 0;
    double minSpanM = 0;
    double maxSpanM = 0;
    double stepM = 0;
    double iceNPerM = 0;
    int spanCount = 0;
};

// Indata efter reglerna i planen 7.7. input är tomt när någon upplysning är Missing eller Error.
struct ParsedInput {
    std::optional<LocalIceInput> input;
    std::vector<Issue> issues;
};
ParsedInput parseInput(const InputText& text, CalcMode mode);

// Spannlängderna: Excel heltalsstegen i For-slingan, Ny min + k * steg <= max (planen 5.3, 9).
std::vector<double> spanLengths(const LocalIceInput& in, CalcMode mode);

// En rad i resultatet. Talen är oavrundade; texterna nedan avrundar enligt läget.
struct Row {
    double spanM = 0;          // kolumn C, isspann
    bool computed = false;     // false = raden har Error och inga tal
    double forceN = 0;         // kolumn D, Excel deltay0, Ny max(forceLeftN, forceRightN)
    double forceLeftN = 0;     // Ny: sidan med floor((N-1)/2) isfria spann; Excel = forceN
    double forceRightN = 0;    // Ny: den andra sidan; Excel = forceN
    double tensionN = 0;       // H i isspannet (ymedel)
    double swingLeftM = 0;     // kedjans utslag vid isspannet, vänster och höger
    double swingRightM = 0;
    double sagM = 0;           // kolumn E, b
    double mall = 0;           // kolumn F
    double excelEndGapM = 0;   // Excel: u0 när slingan slutade (I12); Ny 0
};

struct Result {
    CalcMode mode = CalcMode::New;
    double h0N = 0;            // linkraften i lastfall 11 (basis.case11ForceN), båda lägena
    double upperN = 0;         // Excel: YMax; Ny: 0, varje rad har sin H_fix
    std::vector<Row> rows;
};

// result saknas vid Missing eller Error för hela beräkningen. Radernas upplysningar har row >= 0.
struct Calculation {
    std::optional<Result> result;
    std::vector<Issue> issues;
};

// Båda lägena utgår från lastfall 11 med lasten qe (planen 5.5 och 9). Lastfall 11 utan namn
// eller med case11ForceN <= 0 ger Error (planen 7.7).
Calculation calculateLocalIce(const LineBasis& basis, const LocalIceInput& in, CalcMode mode);
// parseInput och sedan beräkningen ovan.
Calculation calculateLocalIce(const LineBasis& basis, const InputText& text, CalcMode mode);

// Visade texter med decimalkomma och utan tusentalsavgränsare (planen 5.3 och 9).
std::string spanText(double spanM);                         // "165", "187,3"
std::string forceText(const Row& row, CalcMode mode);        // Excel "213", Ny "214"
std::string sagText(const Row& row, CalcMode mode);          // "5,17"
std::string mallText(const Row& row, CalcMode mode);         // Excel "759", Ny "760"
std::string remarkText(const Calculation& calc, int row);   // radens upplysningar, "; " emellan
std::string maxForceText(const Calculation& calc);          // största F som forceText, tom utan rader
std::string mallRangeText(const Calculation& calc);         // "760" eller "701–760", tom utan rader

// Raderna i blocket Underlag (planen 7.3), i ordning: (automatisk: Spann, Spannlängd (m), Normalspann),
// Lina, Normalspann aₙ (m), Uppspänning σ₀ (MPa), Referenstemperatur T₀ (°C), Linans egentyngd qₑ (N/m),
// Area (mm²), E-modul Eₚ (MPa), Längdutvidgning α (10⁻⁶/°C), Utgångsläge ("Lastfall 11 i Ep: Vindstilla,
// 0 °C, islast 0,00 N/m") och Linkraft i lastfall 11, H₀ (N). Manuell 10 rader, automatisk 13.
// H₀ utan decimaler, laster med två.
struct InfoRow { std::string label; std::string value; };
std::vector<InfoRow> infoRows(const linecalc::LineInput& input, const LineBasis& basis, const Linked* linked);

}  // namespace kalkyl::localicecalc
```

```cpp
// libs/localIceCalc/local_ice_detail.h (testerna använder den)
#pragma once
#include "localIceCalc/local_ice_calc.h"

namespace kalkyl::localicecalc::detail {

// VBA:s tilldelning till Integer: halvvägs till jämnt. Tomt svar utanför -32768..32767.
std::optional<int> vbaInteger(double value);
// Spannets längdändring x0 från (h0N, q0) till (hN, q) för ett spann spanM m (planen 3.5 och 5.5).
// Beräkningen anropar den med q0 = qe.
double slackChange(double spanM, double q0NPerM, double qNPerM, double h0N, double hN, double eaN);
// Linkraften i Ep vid tempC med lasten q, från (sigma_p0, T_tr) som rad 151-153 och TREDJEGRAD.
// Excel använder basis.pi, Ny exakt pi. Läget Excel använder den för YMax; testerna för H0 i S5 och S10.
double stateTensionN(const LineBasis& basis, double tempC, double qNPerM, CalcMode mode);
// Linkraften i isspannet med fasta ändar (slackChange = 0), övre gränsen i läget Ny (I3).
double fixedEndTensionN(double spanM, double q0NPerM, double q1NPerM, double h0N, double eaN);

}  // namespace kalkyl::localicecalc::detail
```

- **Filerna:**
  - `CMakeLists.txt` och `CLAUDE.md`
  - `local_ice_calc.h` och `local_ice_calc.cpp` (texter, validering och `basisOf`)
  - `local_ice_source.cpp` (källorna med ByggPM, kedjan och kopian)
  - `local_ice_detail.h`
  - `local_ice_solve.cpp` (Excel och Ny, `detail`)
- I `local_ice_solve.cpp` har varje avvikelse en kort kommentar med sitt nummer (I3, I4 …), och utgångsläget har en kommentar om I2.

### 11.2 `libs/projectdb/project_data.h` (paket 3)

Projektdatabasen beror på `localIceCalc`, som den beror på `clashCalc`.

```cpp
// Lokal islast i Dokumentation (gul rad, Enligt ByggPM): N/m som kanonisk text, tom = inte ifylld.
// Fri nyckel i doc_value utan schemaändring. En automatisk Lokal islast använder värdet som förval
// (planen Lokal islast 6.3 och 10.4).
inline constexpr std::string_view kLocalIceDocKey = "local_ice";

// Lokal islast (steg 13). Automatiska först i Stolptabell efters ordning, sedan manuella efter id. Fel: Sql.
core::Result<std::vector<localicecalc::StoredCalc>> localIceCalcs(ProjectDb& p);
// En beräkning, tomt svar om id saknas. Fel: Sql.
core::Result<std::optional<localicecalc::StoredCalc>> localIceCalc(ProjectDb& p, std::int64_t id);
// Sparar posten (id 0 = ny) och svarar med id:t. Sätter tiderna.
// Fel: AccessDenied, Invalid (ogiltigt tal, fel slag, "Spannet har redan en Lokal islast."),
// NotFound ("Spannet finns inte längre i Stolptabell efter."), Sql.
core::Result<std::int64_t> saveLocalIceCalc(ProjectDb& p, const localicecalc::StoredCalc& calc);
// Tar bort beräkningen. Saknat id är inget fel. Fel: AccessDenied, Sql.
core::Result<void> removeLocalIceCalc(ProjectDb& p, std::int64_t id);

// Ett spann i Stolptabell efter att välja (rullistan i fliken): radernas id, "ST0102–ST0103 (187,30 m)"
// och längden som i planen 6.2. Ren funktion över lineheight::afterSpans.
struct LocalIceSpanChoice {
    lineheight::SpanKey key;
    std::string label;
    std::optional<double> spanM;
};
std::vector<LocalIceSpanChoice> localIceSpanChoices(const std::vector<poletable::PoleRow>& after);

// Allt Lokal islast hämtar ur projektet, läst en gång per omräkning.
struct LocalIceSources {
    std::vector<poletable::PoleRow> after;
    std::vector<clashcalc::StoredPole> clashPoles;
    DocLineSources docs;
    std::vector<LineCalc> lineCalcs;
    std::vector<NormalSpan> normalSpans;
};
core::Result<LocalIceSources> localIceSources(ProjectDb& p);

// En beräkning räknad mot källorna (planen 6 och 8): det hämtade, fältens värden, linberäkningen som
// användes (upplöst och räknad i beräkningens läge), underlaget och resultatet.
// calculation.issues har kopplingens upplysningar först, sedan källornas och sist beräkningens. Ren.
struct LocalIceEvaluation {
    localicecalc::Linked linked;
    localicecalc::Effective effective;
    std::optional<LineCalc> lineCalc;
    std::optional<linecalc::LineInput> lineInput;
    std::optional<localicecalc::LineBasis> basis;
    localicecalc::Calculation calculation;
};
LocalIceEvaluation evaluateLocalIce(const LocalIceSources& s, const localicecalc::StoredCalc& calc);
```

- `kLocalIceDocKey` står bredvid `kProjectNameKey` och `kProjectNumberKey`.
- `pruneLocalIceCalcs` och `pruneLocalIceLinks` ligger internt i `project_data.cpp` (10.2).
- `localIceLinked` fyller `Linked` ur källorna och ligger också internt, i samma fil. För en automatisk beräkning fyller den också `byggPmIceText` med värdet för `kLocalIceDocKey` i `s.docs.values`, eller tom text när raden saknas. En manuell beräkning får en tom `Linked`.

### 11.3 Fönstret (paket 4)

- **Kontrollerna** i 7.3 med händelserna:
  - `lisSpannDropChanged`, `lisLaggTillBtnClicked`, `lisNyManuellBtnClicked`, `lisKopieraBtnClicked`, `lisTaBortBtnClicked` och `lisListaSelectionChanged`;
  - `lisLinDropChanged`, `lisLageChanged`, `lisLageInfoBtnClicked` och `lisIslastInfoBtnClicked`;
  - `lisIndataGridCommitted`, `lisIndataGridKeyDown`, `lisIndataGridMouseUp` och `lisIndataGridContextMenu`;
  - `lisAnteckningCommitted`;
  - `lisResultatGridKeyDown`, `lisResultatGridMouseUp` och `lisResultatGridContextMenu`.
- **Privata medlemmar:**
  - `refreshLocalIce()`, `localIceTabShown()`, `showLocalIceFor(lineheight::SpanKey)` (snabbmenyn) och `showLocalIceMap()` (knappen och snabbmenyn);
  - `localIceSources_`, `localIceCalcs_`, `localIceEvaluations_` och `localIceListIds_`;
  - två `SheetHost`-värdar (Indata och Resultat) och deras `SheetGrid`, som Sammanslagningens.
- **Stolptabell efter:** snabbmenyposten och noten i Radera (7.5), i `addRangeMenuItems` och `rangeNote`.
- **Dokumentation:** raden, `Unit::NPerM` och suffixet i `numberEditor` (7.9).
- **`src/CMakeLists.txt`** länkar `kalkyl_localicecalc` och bygger in båda PM:en: `kLocalIceExcelMd` (5.6) och `kLocalIceMapMd` (7.8), på samma sätt som `kClashExcelMd`. `main_window.cpp` inkluderar de genererade headrarna som den inkluderar Sammanslagningens.

---

## 12. Tester

### 12.1 Facit A: arkets sparade rader (`tests/localicecalc_facit.h`)

Facit kommer ur `ref/Linberäkning.xlsm`. Talen skrivs med punkt, som i C++.

**Linberäkningen:**
- **Linan:** 241 mm² FeAl ATLE med area 241, diameter 20.1, Eᵢ 91000, Eₚ 105000, gräns 170, k 75, α 15, krypning 0.2 ‰, krypningstemperatur 13, vikt 11 och brottlast 123.
- **Indata:** standardmallen (`newLineInput()`), läget Excel, aₙ 265, σ₀ 90, T₀ 0, min −50, max 50, linhöjd 25, O4 500, O5 800, och konstanterna med förval (π 3.1416, g 9.81, O17 5).

**Väntat ur `calculateLine` och `basisOf`**, relativt 1e−12:

| Värde | Tal |
|---|---|
| `cases[10].forceN` = `basis.case11ForceN` (H₀, lastfall 11) | 19000.004058867245 |
| `basis.case11Name`, `case11TempC` och `case11IceNPerM` | "Vindstilla", 0 och 0 |
| `epReferenceStressMpa` | 78.83819111562933 |
| `epReferenceTempC` | 0 |
| `cases[6].forceN` (Y29) | 21690.000000000633 |
| `cases[6].sagM` (W29) | 4.451792300599225 |
| `cases[6].mall` (Z29) | 253.57307514983125 |
| `transpositionModulusMpa` | 90268.98645181344 |
| YMax (`stateTensionN(basis, 0, 31, Excel)`) | 39587.078641862885 |

**Lokal islast:** G3–G9 = 3.6, 50, 165, 225, 5, 20, 11, med islasten 20 uttryckligen (arkets G8, inte förvalet). I läget Excel ska de visade texterna stämma exakt, och deltay0, ymedel och de oavrundade talen relativt 1e−12.

| L | F | b | Mall | deltay0 | ymedel (H) | b oavrundad | Mall oavrundad |
|---|---|---|---|---|---|---|---|
| 165 | 213 | 5.17 | 759 | 213.56873259475438 | 20397.271327927985 | 5.172107254147934 | 759.9055653477221 |
| 170 | 234 | 5.45 | 755 | 234.39062380937756 | 20517.89871806273 | 5.458039419085976 | 755.4379818804122 |
| 175 | 256 | 5.74 | 750 | 256.45032268855783 | 20641.039178825275 | 5.749316881377766 | 750.9311845064836 |
| 180 | 279 | 6.04 | 746 | 279.6718575482208 | 20769.205780843433 | 6.045007273017709 | 746.2971941997172 |
| 185 | 304 | 6.34 | 741 | 304.1486627555031 | 20899.885453489405 | 6.345579036551978 | 741.6308589103845 |
| 190 | 329 | 6.64 | 736 | 329.56599119110905 | 21040.617408646598 | 6.6484503416954635 | 736.6703979717968 |
| 195 | 356 | 6.95 | 731 | 356.32677820457565 | 21181.349363803798 | 6.956444203304482 | 731.7758530760798 |
| 200 | 384 | 7.26 | 726 | 384.2090555013077 | 21327.107460216605 | 7.267746003021536 | 726.7746003021535 |
| 205 | 413 | 7.58 | 721 | 413.18811406853774 | 21477.891697885032 | 7.582069846084373 | 721.6723232441997 |
| 210 | 443 | 7.89 | 716 | 443.23474451329895 | 21633.702076809073 | 7.8991334628384395 | 716.474690506888 |
| 215 | 474 | 8.21 | 711 | 474.31528531040453 | 21794.53859698873 | 8.218658734291747 | 711.1873431512598 |
| 220 | 506 | 8.54 | 705 | 506.5532588910846 | 21957.888187796183 | 8.541349623240958 | 705.8966630777653 |
| 225 | 539 | 8.86 | 700 | 539.764270070788 | 22126.26391985926 | 8.866018940681958 | 700.5249533378337 |

Ingen rad har Warning.

### 12.2 Läget Ny mot prototypen (samma `LineBasis` som 12.1)

- Talen kommer ur en Python-prototyp av 5.5 och är inget facit ur arket.
- Toleransen är 0,01 N för F, 1e−5 m för b och 1e−3 för mallnumret.
- `result.h0N` är `basis.case11ForceN` = 19000.004058867245 exakt. Lastfall 11 i standardmallen är vindstilla vid 0 °C utan is, så H₀ är densamma som i läget Excel (5.7).

| L | F | b | Mall |
|---|---|---|---|
| 165 | 213.513280 | 5.171623 | 759.834449 |
| 170 | 234.404072 | 5.458153 | 755.453637 |
| 175 | 256.459322 | 5.749390 | 750.940717 |
| 180 | 279.679575 | 6.045068 | 746.304652 |
| 185 | 304.062436 | 6.344927 | 741.554671 |
| 190 | 329.602777 | 6.648719 | 736.700185 |
| 195 | 356.292950 | 6.956205 | 731.750698 |
| 200 | 384.123022 | 7.267157 | 726.715728 |
| 205 | 413.080992 | 7.581360 | 721.604737 |
| 210 | 443.153025 | 7.898608 | 716.427064 |
| 215 | 474.323665 | 8.218711 | 711.191863 |
| 220 | 506.576053 | 8.541488 | 705.908058 |
| 225 | 539.892124 | 8.866770 | 700.584300 |

- H vid L 165 är 20399.180390, vid L 200 21328.835199 och vid L 225 22124.389613, inom 1e−3.
- H_fix (`fixedEndTensionN`) är 33687.099 vid L 165, 36050.141 vid L 200 och 37529.226 vid L 225, inom 1e−3.
- **Texterna:**
  - vid L 165 visar Ny "214", "5,17" och "760", och Excel "213", "5,17" och "759";
  - vid L 225 visar Ny "540", "8,87" och "701", och Excel "539", "8,86" och "700".

### 12.3 Syntetiska fall (`tests/localicecalc_test.cpp`)

Basen är 12.1 med l_k 3,6, m 50 och q_l 20 om inget annat sägs. Excel-talen är visade heltal och Ny-talen gäller inom 0,01 N.

- **S1, jämnt och litet N (I8, I9),** vid L = 200:

  | N | 1 | 2 | 3 | 4 | 5 | 10 | 11 | 12 |
  |---|---|---|---|---|---|---|---|---|
  | Excel F | 0 | 0 | 229 | 229 | 308 | 370 | 384 | 384 |
  | Ny F | 0 | 304.313 | 229.595 | 362.798 | 308.423 | 404.668 | 384.123 | 407.621 |

  - Vid N 4 i Ny är `forceLeftN` 188.751 och `forceRightN` 362.798.
  - Vid N 1 är b i Excel "4,29" och i Ny 4.2996 ("4,30"). Ny ger F = 0 exakt, och H = H_fix.
- **S2, isspann längre än aₙ (I3),** med N 3:
  - L 300: Excel 506, Ny 506.585.
  - L 400: Excel 802, Ny 803.457.
  - L 500: Excel 1381 med Warning och `tensionN` = YMax inom 1e−6. Ny 1101.951, med H 40779.77 inom 0,01.
  - L 600: Excel 3206 med Warning. Ny 1394.758.

  Med N 11 och L 300, 400, 500 och 600 ger Excel 1153, 2216, 3442 och 4739 utan Warning, och Ny ligger inom 2 N från Excel.
- **S3, kort kedja (I5, I12),** med L 225 och N 11:

  | l_k | 1.0 | 0.5 | 0.2 | 0.1 | 0.05 | 0.02 |
  |---|---|---|---|---|---|---|
  | Excel F | 1704 | 3115 | 6963 | 11050 | 14269 | 16672 |
  | Excel Warning | nej | nej | nej | ja | ja | ja |
  | Ny F | 1705.034 | 3115.100 | 6963.185 | 11052.799 | 14267.242 | 16672.823 |

- **S4, slingan som fastnar (I4),** med N 11:
  - (L, l_k) = (600; 0,2), (600; 1,0), (500; 0,3) och (400; 0,1): Excel ger Error på raden med texten i 7.7, och de andra raderna räknas.
  - Ny räknar alla utan Error.
  - (300; 0,05) ger ingen Error i Excel.
- **S5, lastfall 11 med annan temperatur (I2):** lastfall 11 i basen ersätts med ett varmt eller kallt vindstilla lastfall utan is (`case11TempC` och `case11ForceN` ändras). Båda lägena följer `case11ForceN` med lasten qₑ = 11, och ingen upplysning ges. YMax ändras inte, eftersom σₚ₀ är densamma.
  - **Excel vid 100 °C:** `case11ForceN` = 12605.750458566168, alltså `stateTensionN(basis, 100, 11, Excel)`.
    - F vid L 165, 200 och 225 är 442, 761 och 1038.
    - b är "7,44", "10,25" och "12,33".
    - Mall är 1094, 1025 och 974.
  - **Ny vid 100 °C:** `case11ForceN` = 12605.763414974399, alltså `stateTensionN(basis, 100, 11, New)` med exakt π, som linberäkningen i läget Ny.
    - F är 442.641243, 761.628139 och 1038.770867.
    - b är 7.448930, 10.252000 och 12.336359.
    - Mall är 1094.424950, 1025.199952 och 974.724646.
    - H är 14162.689, 15119.002 och 15901.927, inom 1e−3.
  - **Excel vid −40 °C:** `case11ForceN` = 24406.08729025079.
    - F är 134, 247 och 355.
    - b är "4,11", "5,84" och "7,19".
    - Mall är 604, 584 och 568.
  - **Ny vid −40 °C:** samma `case11ForceN` (Cardanos gren, så π spelar ingen roll).
    - F är 134.393416, 247.916791 och 355.192762.
    - b är 4.111532, 5.845286 och 7.194332.
    - Mall är 604.081810, 584.528602 och 568.441047.
    - H är 25658.776, 26517.094 och 27267.559, inom 1e−3.
  - **Lastfall 11 som inte används:** tomt `case11Name`, eller `case11ForceN` = 0, ger Error med texten i 7.7 i båda lägena, och inget resultat.
- **S6, heltalen (I7):** `vbaInteger`:
  - 166.5 ger 166, 167.5 ger 168, 2.5 ger 2 och −2.5 ger −2;
  - 32767.4 ger 32767, och 32767.5 ger tomt svar.

  I läget Excel:
  - min 165.4 / max 175.6 / steg 5 ger 165, 170 och 175, med Warning för min och max;
  - steg 0.4 ger Error;
  - max 40000 ger Error;
  - min = max = 187.3 ger raden 187 med Warning.

  Ny räknar 167.5, 170 och 172.5 med min 167.5, max 172.5 och steg 2.5, och 187.3 exakt.
- **S7, valideringen (I10):**
  - Tomma fält utan källa ger Missing i ordningen G3–G9.
  - l_k 0, min > max, steg 0 och N 0 och 2.5 ger texterna i 7.7.
  - min 1, max 1000, steg 1 ger 1000 rader. max 1001 ger Error.
  - q_l 0 ger F = 0 i båda lägena.
  - `acceptField`: "3,6" ger "3.6", "-1" ger tomt svar, och "11,0" i SpanCount ger "11".
  - `fieldLabel` stämmer ordagrant.
- **S8, källorna (6.3):** `effectiveInput` med tomma egna värden.
  - **Automatisk utan ByggPM** (tom `byggPmIceText`):
    - kedjan ur `Linked.chain`;
    - min och max = spannets längd med `Source::Span`;
    - steg "5", islast "10" och N "11" med `Source::Default`;
    - Normalspannet ger `normalSpanCount` med `Source::NormalSpan`.
  - **Automatisk med ByggPM** (`byggPmIceText` "30"): islasten "30" med `Source::ByggPm`, och `hasByggPmIce` är sann. "25.5" ger "25.5", och "0" ger "0".
  - **Manuell:** kedjan och isspannen är tomma (Missing), och resten har förvalen. Islasten är "10" med `Source::Default`, också när `byggPmIceText` är "30" (`hasByggPmIce` är falsk).
  - **Ogiltigt ByggPM-värde** ("-5" och "abc") i en automatisk beräkning utan egen islast ger tom text med `Source::ByggPm` och Missing med texten i 7.7. Med egen islast "20" ges ingen upplysning.
  - Utan `spanM` ger isspannen Missing med texten om spannlängd.
  - Normalspannet utan antal ger `normalSpanIssue`.
  - `spanInNormalSpan` false ger Warning.
  - **Källvalen:**
    - `sourceChoices` för alla fält, båda slagen och med och utan ByggPM är som 6.3. Islasten med ByggPM ger {"ByggPM", "10 N/m (förval)", "20 N/m", "30 N/m", "Eget"} och utan ByggPM {"10 N/m (förval)", "20 N/m", "30 N/m", "Eget"}.
    - **Utan ByggPM:**
      - `chooseSource` för Ice med index 1 ("20 N/m") ger egen text "20" och `sourceIndex` 1;
      - index 2 ("30 N/m") ger "30" och `sourceIndex` 2;
      - index 0 ("10 N/m (förval)") tömmer den egna texten och ger "10" med `Source::Default` och `sourceIndex` 0;
      - egen text "10" ger också `sourceIndex` 0;
      - egen text "15" och sedan Delete (`setOwn` med tom text) ger "10" med `Source::Default`.
    - **Med ByggPM "30" (automatisk):**
      - index 1 ("10 N/m (förval)") ger egen text "10", `Source::Preset` och `sourceIndex` 1;
      - index 2 ger "20" och `sourceIndex` 2, och index 3 ger "30" och `sourceIndex` 3;
      - `setOwn` med "15" ger `Source::Own` och `sourceIndex` 4;
      - Delete ger tillbaka "30" med `Source::ByggPm` och `sourceIndex` 0;
      - index 0 ("ByggPM") efter "15" tömmer den egna texten och ger "30".
    - "Eget" kopierar det som gäller, också ByggPM-värdet ("30" som egen text);
    - Normalspannet sätter flaggan och tömmer den egna texten;
    - `setOwn` släpper flaggan;
    - `sourceText` ger texterna, bland dem "ByggPM" och "10 N/m (förval)".
  - `copyOf` av en automatisk beräkning ger en manuell med de värden som gällde, N som eget, samma läge och anteckningen "Kopia av ST0102–ST0103". Med ByggPM "30" och tom egen islast får kopian den egna islasten "30".
- **S9, kedjan (6.4):** `chainFromPoles`:
  - sex lika par ger det paret utan `differ`;
  - 3,6/50 och 4,0/60 ger 3,6/50 med `differ` och 3,6–4,0;
  - ett par med bara längd räknas inte;
  - en Spänn-stolpe står i `tensionPoles` och räknas inte;
  - inga par ger tomt.

  Texterna i 7.7 för varningarna stämmer.
- **S10, detaljerna:**
  - `slackChange` med h = h0 och q = q0 ger 0;
  - `stateTensionN(basis, 0, 11, Excel)` och `stateTensionN(basis, 0, 11, New)` = `basis.case11ForceN` inom 1e−9;
  - `infoRows` har 10 rader för manuellt och 13 för automatiskt läge, med "Utgångsläge" = "Lastfall 11 i Ep: Vindstilla, 0 °C, islast 0,00 N/m" och "Linkraft i lastfall 11, H₀ (N)" = "19000";
  - `spanLengths`, `remarkText`, `maxForceText` och `mallRangeText`.

Testet skriver tiden för 1000 rader i läget Ny men kräver ingen gräns.

### 12.4 `tests/projectdb_test.cpp` (paket 3)

- **`testLocalIceCalcs`:**
  - spara, läsa och ändra båda slagen;
  - ordningen (automatiska i tabellens ordning, sedan manuella);
  - läget, NULL och tom text och flaggan;
  - ett spann till för samma rader ger Invalid, och rader som inte är grannar ger NotFound;
  - `removeLocalIceCalc`;
  - ett skrivskyddat projekt ger AccessDenied.
- **`testLocalIceFollowsRows`:**
  - Raderna har id 1–8 och en automatisk beräkning på (4, 5), en på (6, 7) och en manuell.
  - `setPoles` utan rad 5 tar bort (4, 5).
  - En ny rad mellan 6 och 7 tar bort (6, 7).
  - Ändrade tal och Stolpnr behåller beräkningen.
  - `copyBeforeToAfter` tar bort alla automatiska, och den manuella står kvar.
  - Allt sker i samma transaktion som ändringen.
- **`testLocalIceLinks`:**
  - `removeLineCalc` nollar den manuella länken.
  - En automatisk linberäkning som återskapas med samma id behåller länken.
- **`testLocalIceEvaluate`:** facit A genom ett helt projekt.
  - **Projektet:**
    - Stolptabell efter har tolv rader med samma höjd och Spannlängd föreg. 265;
    - automatiskt läge är på för faslinan över alla tolv;
    - faslinan efter i Dokumentation är ATLE med σ₀ 90;
    - Lokal islast i Dokumentation (`kLocalIceDocKey`) är "20", arkets G8;
    - Sammanslagningen har `clash_pole` för rad 6 och 7 med Häng och kedjan 3.6/50 i alla faser.
  - **Automatisk beräkning på (6, 7), läget Excel**, med egna värden min 165 och max 225:
    - `lineCalc` är den automatiska faslinans;
    - `basis.case11ForceN` = 19000.004058867245 relativt 1e−12;
    - kedjan kommer ur Sammanslagningen, steg och N är förvalen, och islasten "20" kommer ur Dokumentation med `Source::ByggPm` (`linked.byggPmIceText` "20");
    - raderna är exakt de 13 i 12.1.
  - **Samma beräkning i läget Ny:**
    - `result.h0N` är `cases[10].forceN` ur linberäkningen räknad i läget Ny, bit för bit.
    - Den ligger nära 19000.004058867245, relativt 1e−5, men behöver inte vara exakt. Läget Ny räknar islasten i transponeringslastfallet med exakt π (D10, 5.7).
    - Raderna stämmer med 12.2 inom 0,01 N för F, 1e−4 m för b och 0,01 för mallnumret.
    - Raderna är bitlika med `calculateLocalIce(*basis, textOf(effective), New)`.
    - Avviker H₀ mer än 1e−5 rapporteras talet.
  - **Islasten och ByggPM:**
    - egen islast "30" går före ByggPM (`Source::Preset`, 30), och tom egen text ger 20 med `Source::ByggPm` igen;
    - Lokal islast borttagen ur Dokumentation (tomt värde och tom referens) ger "10" med `Source::Default`;
    - "-5" i Dokumentation ger Missing-texten i 7.7 och inget resultat;
    - en manuell beräkning med samma linberäkning får "10" med `Source::Default` medan Dokumentation har "20", och dess `linked.byggPmIceText` är tom.
  - **Utan egna isspann:** en rad med L 265.
  - **N = Normalspannet** ger 11.
  - **Spannets längd ur koordinaterna** när Spannlängd föreg. är tom.
  - **Ett spann utanför normalspannet** ger Warning.
  - **Utan faslinans linberäkning i Dokumentation** visas Missing-texten.
- **`testMigrateFromStep12`** enligt 10.3, med kontrollerna av Lokal islast i Dokumentation.
- De befintliga kontrollerna av tabellantalet och `kSchemaVersion` uppdateras till 23 och 13.

### 12.5 Det som kräver fönster

- Inga fönstertester. Paket 4 granskar förhandsbilden (7.6).
- Handtestet i avsnitt 15 täcker redigeringen, Underlag, snabbmenyn, raden i Dokumentation, ByggPM-källan och islastkartan.

### 12.6 Islastkartan och PM-texterna (paket 2)

- `rg -n '[)]md"|@' res/lokal_islast_excel.md res/lokal_islast_karta.md` ger ingen träff.
- `res/lokal_islast_karta.md` är ordagrant texten i 7.8.
- `glazeassets verify res/assets.bin` går igenom, och `glazeassets list res/assets.bin` visar listorna `app`, `app32` och `karta`, med posten `islast` i `karta`.
- `glazeassets extract` av den nya och den gamla filen (den gamla ur `git show HEAD:res/assets.bin` till scratchpad) ger byte-identiska `ikon-256.png` och `ikon-32.png` (`cmp`).
- Paket 2 läser `res/islastkarta.png` med Read och kontrollerar:
  - texterna mot 7.8;
  - att ingen text överlappar;
  - att zonerna ligger som i 1.3: kustbältet längs Norrlandskusten från Gävle till Haparanda, det höglänta området norr om Dalälven och kalfjället längs fjällkedjan;
  - att bilden är 1520 × 1920 px.
- `git check-ignore res/islastkarta.png` svarar med filen.

---

## 13. Arbetspaket

Fyra Sonnet-agenter arbetar samtidigt, och varje fil har exakt en ägare. Samordnaren gör avsnitt 14 och 16.

### Gemensamt för alla paket

- **Byggkatalogen** `build-<paket>` ligger i repots rot och konfigureras med MSYS2:s cmake (`C:/msys64/ucrt64/bin/cmake.exe`):
  ```sh
  cmake -S . -B build-<paket> -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=C:/msys64/ucrt64/bin/gcc.exe -DCMAKE_CXX_COMPILER=C:/msys64/ucrt64/bin/g++.exe -DKALKYL_TESTS=ON -DFETCHCONTENT_SOURCE_DIR_GLAZEUI=C:/Users/sehoer/Source/Kalkyl/build/_deps/glazeui-src -DFETCHCONTENT_SOURCE_DIR_MINIZ=C:/Users/sehoer/Source/Kalkyl/build/_deps/miniz-src
  ```
  Paket 2 och paket 4 lägger till `-DGLAZE_TOOLS=ON`.
- **Städning:** `build-<paket>` tas alltid bort när agenten är klar. `build/` rörs aldrig.
- **Fel i ett annat pakets fil:** agenten väntar och försöker igen, och ändrar aldrig filen. Kvarstår felet säger agenten till i rapporten.
- **Steg 0, kontraktsfilerna:** inom några minuter skriver varje paket sina headrar ordagrant ur avsnitt 11, med kroppar som kompilerar. Ordningen är:
  1. Paket 1: `libs/localIceCalc/` med headrarna och stubbar, och `add_subdirectory(localIceCalc)` efter `lineCalc` i `libs/CMakeLists.txt`.
  2. Paket 2: stubben `tests/localicecalc_test.cpp` som svarar 0, `kalkyl_add_test(localicecalc localicecalc_test.cpp kalkyl_localicecalc kalkyl_linecalc)` i `tests/CMakeLists.txt`, och `res/lokal_islast_excel.md` och `res/lokal_islast_karta.md` med rubrikerna.
  3. Paket 3: tilläggen i `project_data.h` (med `kLocalIceDocKey`), `kalkyl_localicecalc` i `libs/projectdb/CMakeLists.txt`, och `kStep13` med `kSchemaVersion` 13.
  4. Paket 4: regionen, `.glazeui`, tomma handlers och inbyggnaden av båda PM:en i `src/CMakeLists.txt`.
- **Bara syntetiska data.** Öppna, läs, kopiera aldrig användarens projektfiler (`.kalkyl`), `system.db` under `%LOCALAPPDATA%`, filer på skrivbordet eller i Dokument, eller listor över senaste projekt. Enda undantagen är filer i projektets `ref/`-mapp och standarden i `C:/Users/sehoer/Source/PDF/SS_EN_50341_2_18_2023/`, som får läsas. Testerna skapar sina egna projekt.
- **Arbetsboken:** behöver en agent läsa `.xlsm` görs det med Python (`python -I`) via Bash. Skripten ligger i scratchpad, `C:/Users/sehoer/AppData/Local/Temp/claude/s/317019032061/scratchpad`, och skriver aldrig i repot.
- **Versionen** rörs inte. Inga commits.

### Paket 1: biblioteket (`build-lokal`)

- **Äger:**
  - `libs/localIceCalc/` (ny): `CMakeLists.txt`, `CLAUDE.md`, `local_ice_calc.h/.cpp`, `local_ice_source.cpp`, `local_ice_detail.h` och `local_ice_solve.cpp`;
  - `libs/CMakeLists.txt` och `libs/CLAUDE.md`.
- **Arbete:** avsnitten 3.4, 3.5, 5, 6.3–6.7, 9 och 11.1.
  - Läget Excel porteras rad för rad ur `variationskurvor`, som läses i sin helhet.
  - `basisOf` tar α, Eₚ och vikten med samma uttryck som `libs/lineCalc`, och lastfall 11 ur `input.cases[10]` (namnet) och `result.cases[10]` (temperaturen, islasten och linkraften).
  - Källorna för islasten följer 6.3 exakt: `hasByggPmIce`, ByggPM-källan, förvalet `kDefaultIce` "10", valen och återställningen.
- **Bygg och kör:** `ctest -R "localicecalc|linecalc"`. Testerna kommer från paket 2.
- **CLAUDE.md:**
  - `libs/localIceCalc/CLAUDE.md`: filerna, lägena, utgångsläget (lastfall 11 i båda lägena), slagen och källorna (också ByggPM och förvalet 10 N/m), modellen i 5.5, toleranserna och vem som använder biblioteket.
  - `libs/CLAUDE.md`: raden `localIceCalc/` och beroendet "`localIceCalc` beror på `lineCalc` (PUBLIC) och `tableText`, och `projectdb` beror också på `localIceCalc`".

### Paket 2: testerna, PM:en och islastkartan (`build-lokaltest`, med `-DGLAZE_TOOLS=ON`)

- **Äger:**
  - `tests/localicecalc_test.cpp` och `tests/localicecalc_facit.h` (nya), och `tests/CMakeLists.txt`;
  - `res/lokal_islast_excel.md` och `res/lokal_islast_karta.md` (nya);
  - `res/rita_islastkarta.ps1` (ny) och bilden den skriver, `res/islastkarta.png`, som inte checkas in;
  - `res/assets.txt`, `res/assets.bin` och `res/CLAUDE.md`;
  - `.gitignore` i roten (raden för islastkartans bild).
- **Arbete:** avsnitten 12.1–12.3, 12.6, 5.6, 7.8 och bilaga 19.
  - Varje avvikelse I1 och I3–I13 som går att testa har ett eget testfall med numret i namnet. I2 testas i S5.
  - PM:et skrivs ur avsnitt 4 och 5, med I2 som notering enligt 5.6.
  - Kartans text skrivs ordagrant ur 7.8.
  - Skriptet ritar kartan ur bilaga 19 och 7.8. Det körs med `powershell -NoProfile -Command "Invoke-Expression (Get-Content -Raw -Encoding UTF8 res/rita_islastkarta.ps1)"`.
  - **Packningen:**
    - `glazeassets` byggs i `build-lokaltest` (målet `glazeassets`).
    - Ikonens mellanbilder tas ur den gamla `assets.bin` med `glazeassets extract` till scratchpad och kopieras till `res/`, så att ikonens poster blir byte-identiska.
    - Sedan körs `pack` och `verify` (12.6).
  - `.gitignore` får efter ikonens rad:
    ```text
    # Islastkartans bild: skapas om med res/rita_islastkarta.ps1
    /res/islastkarta.png
    ```
- **Bygg och kör:** `ctest -R localicecalc`. Ett fel i biblioteket rapporteras med fallet och talen, och biblioteket ändras inte.
- **CLAUDE.md:**
  - `res/CLAUDE.md` får raderna för de två PM:en, `rita_islastkarta.ps1` och `islastkarta.png` (nej, `.gitignore`).
  - Raderna för `assets.txt` (listan `karta` med nyckeln `islast`) och `assets.bin` (också islastkartan) ändras.
  - Avsnittet "Göra om islastkartan" får kommandona: skriptet med UTF-8-läsningen, ikonens mellanbilder ur den gamla filen, `pack` och `verify`. Där står också att `kalkyl.ico` inte rörs.
  - Rapporten har texten till `tests/CLAUDE.md`.

### Paket 3: projektdatabasen (`build-lokalprojekt`)

- **Äger:** `libs/projectdb/` (`dev_migration.h`, `project_db.h/.cpp`, `project_data.h/.cpp`, `CMakeLists.txt` och `CLAUDE.md`) och `tests/projectdb_test.cpp`.
- **Arbete:** avsnitten 6.1, 6.2, 10, 11.2 och 12.4.
  - `pruneLocalIceCalcs` körs i `setPoles` för efter och i `copyBeforeToAfter`.
  - `pruneLocalIceLinks` körs i alla transaktioner som kan ta bort linberäkningar.
  - `kLocalIceDocKey` och `byggPmIceText` i `localIceLinked` (11.2). Antagandet i 10.4 bekräftas i koden.
  - Projektet i `testLocalIceEvaluate` byggs med de befintliga testhjälparna.
- **Bygg och kör:** `ctest -R "projectdb|poleimport_flow"`.
- **CLAUDE.md:** steg 13, tabellen, API:t, `kLocalIceDocKey` (fri text i `doc_value` utan schemaändring, i raden för `project_data.h`), regeln att posterna följer raderna, städningen av länkarna och 23 tabeller. Rapporten har texten till `tests/CLAUDE.md`.

### Paket 4: fönstret (`build-lokalflik`, med `-DGLAZE_TOOLS=ON`)

- **Äger:** `src/windows/main_window.h/.glazeui/.cpp`, `src/CMakeLists.txt`, `src/windows/CLAUDE.md` och `src/CLAUDE.md`.
- **Arbete:** avsnitten 7 (utom texten och bilden i 7.8, som paket 2 gör), 8 och 11.3. Fliken byggs mot API:erna i 11.1 och 11.2 och fungerar när paket 1 och 3 är klara.
  - Raden i Dokumentation enligt 7.9.
  - `lisIslastInfoBtn`, snabbmenyns "Islastkarta…" och `showLocalIceMap()` enligt 7.8.
  - `LineCalcInfoDialog` ändras inte.
- **Förhandsgranskning** enligt 7.6.
- **CLAUDE.md:**
  - I raden för `main_window.*` i `src/windows/CLAUDE.md`: fliken, snabbmenyposten, knappen Islastkarta, och den gula gruppen "temperatur och lokal islast" med `Unit::NPerM` (N/m).
  - I `src/CLAUDE.md`: båda PM:en.

### Regler för alla implementeringsagenter

- **Kommentarer:** varje funktion och klass har en kommentar på 2–5 rader. Inline-kommentarer är korta, och ingen historik står i kommentarerna.
- **Fönster:**
  - Fönster görs bara med GlazeUI:s 3-filsmetod.
  - Layouten står bara i `.glazeui`, och `.glazeui` har ingen logik.
  - Klassen ligger utanför namespace, och designraden står kvar.
  - Från GlazeUI inkluderas bara `<glaze/glaze.h>` och `<glaze_threads/threads.h>`.
- **Filredigering:**
  - Filer ändras bara med verktygen Edit och Write, aldrig med Python- eller sed-skript.
  - Skalet används bara för bygge, körning, test och läsning, och för kartans skript och packningen i paket 2.
- **Hooken:** en hook stoppar verktygsanrop som innehåller två bakvända snedstreck i rad, ett bakvänt snedstreck följt av en bokstav efter skiljetecken eller blanksteg och före citattecken eller slut, och andra enhetsbokstäver än C följda av kolon. Hooken granskar också filinnehållet. Därför:
  - snedstreck framåt i alla sökvägar;
  - råa strängliteraler `R"(...)"` eller `R"sql(...)sql"` för SQL och text med specialtecken;
  - `char{10}` för radbrytning och `char{34}` för citattecken;
  - teckenklasser som `[.]` i reguljära uttryck i stället för ett bakvänt snedstreck;
  - ingen ensam bokstav före kolon i text eller kommentarer, till exempel en cellkolumn eller en etikett (skriv "kolumn D, …");
  - i PowerShell-skriptet sökvägar med `Join-Path` eller snedstreck framåt. Escape-tecknet där är backtick och behövs inte;
  - raderna med `setColumns` i `main_window.glazeui` tas aldrig med i en Edit, eftersom de innehåller radbrytningar i rubrikerna.
- **Varningar:** bygget är fritt från varningar (`-Wall -Wextra`).

---

## 14. Integration (samordnaren)

1. **Bygget utan varningar** i `build/`: `cmake --build --preset debug 2>&1 | grep -i warning` ger ingen utdata.
2. **Testerna** i en tillfällig `build-verify`, konfigurerad som i 13 med `-DGLAZE_TOOLS=ON`: `cmake --build build-verify && ctest --test-dir build-verify --output-on-failure`. Alla går igenom, också:
   - `localicecalc`;
   - `testLocalIceEvaluate`, `testLocalIceFollowsRows` och `testMigrateFromStep12`;
   - de befintliga Linberäknings-, Linhöjds- och Sammanslagningstesterna.
3. **Bilden:** glaze-render på `main_window.h` ger exit 0, och kopian med fliken vald visar fliken längst till höger.
4. **Kontroller:**
   - `kSchemaVersion` är 13, det finns 23 tabeller, och versionen är oförändrad;
   - kontrollerna i 12.6: PM-texterna, `assets.bin` med `karta` och oförändrad ikon, och `.gitignore`;
   - `res/assets.bin` kopieras till `kalkyl.exe`:s katalog som förut.
5. **Städning:** inga `build-*` utom `build/` finns kvar.
6. **CLAUDE.md och `TODO.md`** enligt avsnitt 16. Användaren får handtestet i avsnitt 15.

---

## 15. Handtest (användaren)

1. **Arkets exempel som manuell beräkning:**
   - Gör en manuell linberäkning med 241 mm² FeAl ATLE, aₙ 265, σ₀ 90, T₀ 0 och standardmallen.
   - Skapa "Ny manuell beräkning" i Lokal islast, välj linberäkningen och läget Excel, och skriv 3,6 / 50 / 165 / 225.
   - Islasten visar förvalet 10 N/m. Välj 20 N/m i kolumnen Källa, som arkets G8. Intervallet 5 och 11 spann är förval.
   - Tabellen ska vara exakt arkets C13:F25 (12.1), med orange och vita rader och grå spannlängd.
   - Underlag visar "Lastfall 11 i Ep: Vindstilla, 0 °C, islast 0,00 N/m" och "Linkraft i lastfall 11, H₀ (N)" 19000.
2. **Ny:** byt till Ny. Raderna ändras enligt 12.2 (till exempel 214 / 5,17 / 760 vid 165). Underlag visar samma lastfall 11 och H₀ 19000.
3. **I-knappen vid läget** visar PM:et, med I2 som notering om lastfall 11.
4. **Automatisk beräkning:**
   - I ett projekt med automatiskt läge för faslinan i Stolptabell efter, och utan Lokal islast i Dokumentation, högerklicka på en rad och välj "Lokal islast för spannet …".
   - Fliken visas. Linberäkningen är faslinans, och isspannet är spannets längd (en rad).
   - Kedjan kommer ur Sammanslagningen när den finns, med källan i kolumnen Källa.
   - Islasten är 10 N/m (förval), och rullistan har inget ByggPM.
5. **Källorna:**
   - Välj Normalspannet för antal spann. Antalet blir normalspannets, och raden ändras.
   - Välj 20 N/m och sedan Eget, och skriv 15.
   - Delete i Värde ger tillbaka förvalet 10 N/m.
6. **ByggPM:**
   - Fyll i 30 i raden Lokal islast i Dokumentation. Raden är gul, står sist bland de gula och visar "30 N/m".
   - Visa Lokal islast. Den automatiska beräkningen har islasten 30 med källan ByggPM, dämpad, och verktygstipset i Källa nämner Dokumentation. Rullistan har ByggPM, 10 N/m (förval), 20 N/m, 30 N/m och Eget.
   - Välj 10 N/m (förval). Islasten blir 10, och tipset i Värde säger att ByggPM anger 30 N/m. Delete i Värde ger 30 med källan ByggPM igen.
   - Skriv 25 och välj sedan ByggPM i Källa. Islasten blir 30.
   - Den manuella beräkningen från steg 1 har kvar 20 N/m. En ny manuell beräkning får 10 N/m, och ingen manuell beräkning erbjuder ByggPM.
   - Töm raden i Dokumentation. Den automatiska beräkningen får 10 N/m (förval), och ByggPM finns inte längre i rullistan.
7. **Islastkartan:**
   - Knappen Islastkarta under Indata visar texten och kartan, och snabbmenyn på islastens rad gör samma sak.
   - Texten stämmer med 4.5.2/SE.2 och säger att ByggPM-värdet går före kartan.
   - Kartan går att läsa i fönstrets skalning. Pröva 100 % och 150 % om det går.
8. **Rullistan** med spann och "Lägg till spannet" skapar en automatisk beräkning. Samma spann en gång till väljer den som finns.
9. **Kopiera** en automatisk beräkning. Kopian är manuell och har samma tal. Med ByggPM 30 och tom egen islast får kopian 30 N/m som eget värde.
10. **Raderna i Stolptabell efter:**
    - Radera en rad i spannet. Frågan nämner Lokal islast, och beräkningen försvinner.
    - Infoga en rad mellan spannets stolpar. Beräkningen försvinner.
    - Ändra ett tal i en rad. Beräkningen står kvar.
11. **Valideringen:** töm kedjan i en manuell beräkning och skriv ett större minsta än största isspann. Statusraden säger vad som är fel, och inga rader visas.
12. **Linberäkningen:** ta bort den manuellt valda linberäkningen. Fliken visar "Välj en linberäkning.".
13. **Sparningen:** spara, stäng och öppna projektet. Beräkningarna, lägena, källorna, indata och Lokal islast i Dokumentation finns kvar.
14. **Ett projekt från 0.9.0** öppnas utan fel. Fliken är tom, och raden Lokal islast i Dokumentation är tom.

---

## 16. CLAUDE.md och TODO.md

- **Rotens `CLAUDE.md`:**
  - under Data: "Lokal islast sparas per beräkning i `local_ice_calc`. En automatisk beräkning sparas på spannets två rader i Stolptabell efter (`row_id`), följer raderna och tas bort med dem. En manuell har en vald linberäkning. Läget och egna värden sparas, och resultatet räknas om från lastfall 11 i linberäkningen. Lokal islast i Dokumentation (`local_ice` i `doc_value`) är islastens förval i de automatiska beräkningarna, annars gäller 10 N/m.";
  - i regeln om PM:en: `res/lokal_islast_excel.md` och `res/lokal_islast_karta.md`;
  - om roten nämner `assets.bin`: att den också har islastkartan.
- **Övriga CLAUDE.md:**
  - `libs/CLAUDE.md`, `libs/localIceCalc/CLAUDE.md`, `libs/projectdb/CLAUDE.md`, `res/CLAUDE.md`, `src/CLAUDE.md` och `src/windows/CLAUDE.md` enligt paketen;
  - `tests/CLAUDE.md` får raderna för `localicecalc_test.cpp` och `localicecalc_facit.h`, och den ändrade raden för `projectdb_test.cpp`, ur paketens rapporter.
- **`TODO.md`:**
  - punkten 📝 Lokal islast bockas av efter handtestet;
  - nya 💡: Lokal islast steg 2 (avsnitt 17), utskriften och topplinorna i automatiskt läge.

---

## 17. Steg 2: kedjan vid isspannets båda stolpar (utredning, inte i steg 1)

### 17.1 Vad arket antar

- Det finns en kedja, med längden l_k och vikten m, och den gäller för varje hängkedja i sträckan.
- Isspannets förkortning delas lika på de två närmaste kedjorna (u = −x₀/2). Det håller bara när kedjorna och sidorna är lika.
- Kedjans vikt ingår som m·g/2 vid varje kedja (pendelns tyngdpunkt). Det är inget medel över spannen.
- Det som är ett medel av de angränsande spannen är linvikten i den vertikala lasten:
  - vid isspannet halva det isfria grannspannet och halva isspannet (aₙ/2·qₑ + L/2·q₁);
  - vid de andra kedjorna två halva isfria spann (aₙ·qₑ).

### 17.2 Olika kedjor vid de två stolparna

- Med olika kedjor blir sidorna olika styva. Den kortare eller lättare kedjan tar en större kraft, och förkortningen delas inte längre lika.
- **Läget Ny** klarar det med samma modell (5.5). Sidorna löses redan var för sig med villkoret u_L + u_R = −x₀, och `side(H, n)` kan få kedjans längd och vikt för varje kedja som listor. F räknas vid varje stolpe och visas för båda.
- **Läget Excel** klarar det inte, eftersom arket har en kedja. Där gäller arkets värde. I automatiskt läge kan det vara den kortaste (6.4).

### 17.3 Den verkliga sträckan

- I automatiskt läge är sträckan känd genom normalspannets stolpar. Läget Ny kan därför räkna med:
  - isspannets verkliga läge (n_L och n_R) i stället för mitten;
  - de verkliga spannlängderna i stället för aₙ;
  - kedjan vid varje stolpe ur Sammanslagningen, och spännstolparna som ändar.
- Det ger det verkliga svaret för just det spannet. Excel kan inte jämföras med det.

### 17.4 Vad som behövs

- **Lagringen:** kedjan per stolpe, ur `clash_pole` eller egen. Steg 1 sparar redan beräkningen på spannets rader, så en senare migrering kan lägga till fält.
- **Modellen:** `side()` får en lista med (spannlängd, l_k, m) per sida.
- **Tester:** symmetriska listor ska ge samma svar som steg 1.
- **Svaret till användaren:** det går i läget Ny, och arket använder inget medel för kedjan. 💡 "Lokal islast steg 2: olika kedjor vid isspannets stolpar och den verkliga sträckan (läget Ny)".

---

## 18. Risker och luckor

- **Ny-talen** i 12.2 och 12.3 kommer ur en prototyp, inte ur arket. En avvikelse över toleransen rapporteras med mellanvärdena (H, u_L, u_R), och samordnaren avgör.
- **H₀ i läget Ny genom projektet** kommer ur linberäkningen räknad i läget Ny (exakt π, D10). Den kan skilja sig något från arkets 19000.004058867245. `testLocalIceEvaluate` har därför vidare toleranser i läget Ny (12.4). Biblioteket testas med det fasta underlaget i 12.1, så det berörs inte.
- **Bitlikheten i Excel** kräver att `basisOf` och `stateTensionN` räknar α och K1 exakt som lineCalc och VBA.
- **Excel-läget ärver lineCalc:** stämmer `calculateLine` för ATLE inte med 12.1 är felet lineCalc:s och rapporteras. Paket 1 ändrar inte `libs/lineCalc`.
- **`testLocalIceEvaluate`** bygger på att normalspannet ger aₙ = 265 exakt med tolv lika spann och lika höjder, och att den automatiska linberäkningen har standardmallens förval. Avviker något rapporteras det.
- **En annan mall för lastfall 11** ger ett annat utgångsläge utan varning (I2). Det är beslutat, och PM:et säger det.
- **Prune-reglerna:** `pruneLocalIceCalcs` och `pruneLocalIceLinks` måste finnas i varje berörd transaktion. Testerna i 12.4 täcker `setPoles`, `copyBeforeToAfter`, `removeLineCalc` och de automatiska.
- **Ett spann som tas bort** när en rad infogas mellan stolparna försvinner, som linhöjderna. Användaren varnas i frågan Radera men inte vid infogning.
- **ByggPM-värdet ändrar automatiska beräkningar** utan fråga när det ändras i Dokumentation. Det är beslutat (1.1, punkt 15), och kolumnen Källa visar ByggPM.
- **Kartans skärpa:** MarkdownView krymper bilden till vyns bredd. Vid 100 % skalning blir 1520 px ungefär 730, och tunna linjer och liten text kan bli mjuka. Handtestet prövar 100 % och 150 %. Blir texten svår att läsa ritas bilden i 1,5 gångers upplösning (1140 × 1440) i stället. Det är en ändring i skriptet och en ny packning.
- **`assets.bin` packas om:** ikonens poster måste vara byte-identiska (12.6), annars ändras programikonen.
- **PowerShell och UTF-8:** utan UTF-8-läsningen blir å, ä och ö fel i kartan. Kontrollen i skriptet stoppar då (7.8).
- **`main_window.cpp`** är stor (cirka 4100 rader). Paket 4 håller flikens kod samlad i ett eget avsnitt.

### Kritiska filer för implementeringen

- `ref/vba/5420_Verktyg/Linber_Lokalislast_20151109.bas`
- `libs/lineCalc/line_calc.h` och `libs/lineCalc/load_cases.cpp` (standardmallens lastfall 11)
- `libs/projectdb/project_data.h` och `libs/projectdb/project_data.cpp` (`setPoles`, `pruneClashSpans`, `syncAutoCalcs`, `docLineSources`, `kProjectNameKey`)
- `libs/projectdb/dev_migration.h`
- `src/windows/main_window.glazeui` och `main_window.cpp` (`kByggPmRows`, `numberEditor`, `addRangeMenuItems`, `rangeNote`)
- `src/windows/line_calc_info_dialog.cpp` och `src/CMakeLists.txt` (PM:en)
- `res/rita_ikon.ps1`, `res/assets.txt` och `res/CLAUDE.md` (bildvägen)

---

## 19. Bilaga: islastkartans projektion och koordinater

Koordinaterna är ungefärliga (longitud, latitud) och kommer ur utkastet `islastkarta.py`. Index räknas från 0.

```text
Projektionen, i bildens 760 x 960 enheter (ritas i dubbel upplösning):
  K = 60, CX = cos(62 grader), LON0 = 10.6, LAT0 = 69.4, MX = 20, MY = 40
  bildens x = MX + (lon - LON0) * K * CX
  bildens y = MY + (LAT0 - lat) * K

finland     = (20.55, 69.06) (21.3, 68.9) (22.5, 68.45) (23.4, 67.95) (23.65, 67.2) (23.9, 66.6) (24.14, 65.83)
coast_n     = (24.14, 65.83) (22.15, 65.58) (21.5, 65.3) (21.2, 64.75) (20.3, 63.8) (18.7, 63.3) (17.95, 62.6)
              (17.4, 62.4) (17.1, 61.73) (17.1, 61.3) (17.15, 60.67)
coast_s     = (17.15, 60.67) (18.45, 60.34) (18.7, 59.76) (18.9, 59.3) (17.95, 58.9) (16.9, 58.55) (16.65, 57.75)
              (16.37, 56.66) (15.6, 56.15) (14.6, 56.05) (14.35, 55.55) (13.82, 55.43) (13.16, 55.37) (13.0, 55.6)
              (12.7, 56.05) (12.85, 56.67) (12.25, 57.1) (11.9, 57.7) (11.6, 58.35) (11.17, 58.94)
norway      = (11.17, 58.94) (11.8, 59.85) (12.5, 60.5) (12.6, 61.0) (12.2, 61.6) (12.3, 62.1) (12.1, 63.0)
              (12.15, 63.4) (13.0, 64.0) (14.0, 64.5) (14.5, 65.3) (15.6, 66.0) (16.4, 66.7) (17.3, 67.5)
              (18.1, 68.4) (19.0, 68.5) (20.0, 68.9) (20.55, 69.06)
sverige     = finland, sedan coast_n, coast_s och norway utan sina första punkter (sluten)
oland       = (16.4, 56.2) (16.95, 56.9) (17.1, 57.35) (16.55, 56.45)
gotland     = (18.1, 56.9) (18.1, 57.4) (18.7, 57.9) (19.3, 57.95) (18.8, 57.3) (18.4, 56.95)

Kustbältet Gävle-Haparanda, några mil in från kusten:
belt_inner  = (23.9, 66.1) (21.6, 65.85) (21.0, 65.5) (20.6, 64.9) (19.7, 64.0) (18.2, 63.5) (17.5, 62.85)
              (16.9, 62.5) (16.6, 61.8) (16.6, 61.3) (16.7, 60.6)
belt        = coast_n och sedan belt_inner baklänges

Dalälven, öppen linje:
dal         = (12.6, 61.95) (13.6, 61.5) (14.55, 61.0) (15.0, 60.7) (15.7, 60.5) (16.2, 60.15) (16.8, 60.3) (17.4, 60.63)
namnet "Dalälven" vid (15.3, 60.35)

Höglänt terräng norr om Dalälven, ungefär över 400 m ö.h.:
high_east   = (13.6, 61.5) (14.6, 62.0) (15.0, 62.6) (15.3, 63.5) (15.8, 64.2) (16.8, 64.8) (18.0, 65.5)
              (19.5, 66.3) (20.8, 67.2) (22.0, 68.0) (22.9, 68.15)
high        = high_east, sedan (22.5, 68.45) (21.3, 68.9) (20.55, 69.06),
              sedan (20.0, 68.9) (19.0, 68.5) (18.1, 68.4) (17.3, 67.5) (16.4, 66.7) (15.6, 66.0) (14.5, 65.3)
              (14.0, 64.5) (13.0, 64.0) (12.15, 63.4) (12.1, 63.0) (12.3, 62.1), och sist (12.6, 61.95)

Kalfjäll längs fjällkedjan, ovanför skogsgränsen:
fjall_inner = (12.8, 62.2) (12.75, 63.2) (13.6, 64.0) (14.6, 64.6) (15.2, 65.4) (16.2, 66.0) (17.0, 66.8)
              (17.9, 67.6) (18.8, 68.1) (20.0, 68.5) (20.8, 68.85)
fjall       = (12.3, 62.1), sedan fjall_inner, sedan (20.55, 69.06),
              sedan (20.0, 68.9) (19.0, 68.5) (18.1, 68.4) (17.3, 67.5) (16.4, 66.7) (15.6, 66.0) (14.5, 65.3)
              (14.0, 64.5) (13.0, 64.0) (12.15, 63.4) (12.1, 63.0) (12.3, 62.1)

Orterna (namn, lon, lat):
Kiruna 20.23 67.86; Haparanda 24.14 65.83; Luleå 22.15 65.58; Skellefteå 20.95 64.75; Umeå 20.26 63.83;
Lycksele 18.67 64.6; Östersund 14.64 63.18; Sundsvall 17.3 62.39; Sveg 14.36 62.03; Mora 14.55 61.0;
Falun 15.63 60.6; Gävle 17.14 60.67; Stockholm 18.07 59.33; Göteborg 11.97 57.71; Jönköping 14.16 57.78;
Malmö 13.0 55.6
```

- Konturen hamnar inom x 31–401 och y 60–882 i bildens enheter. Teckenförklaringen till höger (x från 420) och raderna längst ned (under y 900) ligger därför fritt. Namnet Haparanda når ungefär x 480 vid y 254, så förklaringen börjar nedanför det.
- Zonerna fylls i ordningen high, fjall och belt, klippta mot `sverige`.
