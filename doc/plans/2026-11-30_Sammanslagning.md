# Sammanslagning: avstånden fas–fas och fas–topp per spann i Stolptabell efter

- **Datum:** 2026-11-30.
- **Status:** ⬜ beslutad. Användaren svarade på frågorna 2026-11-30, och svaren står i avsnitt 18. Två nya frågor står i 18.2. Förslagen där gäller tills användaren säger annat.
- **Version:** planen ändrar inte versionen (nu 0.8.0). Samordnaren sätter den när användaren säger till.
- **Grund:** commit f3b3d25 (0.8.0). Projektdatabasen har steg 1–9, alla committade. Sammanslagningen blir steg 10.
- **Rapporten:** genomgången av beräkningen i Excel, alla fel och märkligheter med bedömning och frågorna till sakkunnig står i [doc/research/2026-11-30_Sammanslagning_berakning.md](../research/2026-11-30_Sammanslagning_berakning.md).
- **Underlag (bara `ref/`):**
  - `ref/Sammanslagning.xlsm`: bladen, cellerna, kontrollerna och de sparade värdena;
  - `ref/vba/Sammanslagning/`: arkmodulerna, främst `Blad6.cls` (bladet Sammanslagning) och `Blad7.cls` (resultatet);
  - `ref/vba/5420_Verktyg/Smsl_Blad_20160421.bas` (arkens händelser), `Linber_Smsl_20160421.bas` (beräkningen) och `Linber_Modul1–3_20160421.bas` (linberäkningens kärna);
  - `ref/Beräkningar och indata.xlsx`, förlagan till fliken Linhöjder med "Linhöjd faslina för beräkning av sammanslagning";
  - facit som användaren tar fram i Excel, i `ref/facit/sammanslagning/` (12.6).
- **Radnummer:** ett radnummer utan filnamn gäller `Linber_Smsl_20160421.bas`. "Modul2" är `Linber_Modul2_20160421.bas` och "Blad" är `Smsl_Blad_20160421.bas`.
- **Bindande:** API:t i avsnitt 11, lagringen i 10, avstegen och modellerna i 7 och texterna i 9.8. Namn och signaturer följs ordagrant. Behöver ett paket ändra en signatur säger det till i rapporten, och samordnaren beslutar.

---

## 0. Sammanfattning

- **Excel kontrollerar ett spann åt gången:** Stolpe 1, Stolpe 2, faslinan och topplinan.
  - Båda linorna räknas i 23 lastfall i Ei och Ep.
  - Isolatorkedjans utslag räknas vid båda stolparna.
  - Linornas läge räknas i 20 punkter längs spannet.
  - Det minsta 3D-avståndet fas–fas och fas–topp jämförs med kraven 0,007·Um och 0,006·Um, och svaret är OK eller EJ OK.
- **Kalkyl gör samma sak** för de spann i Förändrade ±2 där användaren har fyllt i båda stolparna.
  - Det mesta indatat finns redan: koordinaterna, Koordinat Z FAS2, Ah, Av Fas1–3 och Brytvinkel i Stolptabell efter, linorna, uppspänningen, normalspannet och max temp i Dokumentation, och linhöjderna och topplinans Av i fliken Linhöjder.
  - Per stolpe fyller användaren i stolptyp, geometrin (FAS1, FAS3, TOPP1 och TOPP2, relativt FAS2), häng eller spänn, tillsatsvikt och kedjans längd och vikt **per fas**.
  - Gemensamt fyller användaren i spänningsnivån, topplinehållaren och faskonfigurationens två avstånd.
  - Varje spann och varje stolpe som inte räknas visar varför.
- **Beräkningen är rena funktioner** i ett nytt bibliotek, `libs/clashCalc`.
  - Linberäkningens motor i `libs/lineCalc` bryts ut, så att sammanslagningens lastfall räknas med samma kod.
  - Kärnan 20160421 är samma räkning som 20151109, som Kalkyl redan har.
- **Lägena:**
  - **Excel** räknar som arket.
  - **Ny** rättar felen och räknar dessutom:
    - en riktig vindlast på isolatorkedjan (7.6);
    - det exakta minsta avståndet mellan linbågarna inom 0,001 mm (7.7);
    - topplinans utslag med topplinans Av ur Linhöjder.
  - PM:et `res/sammanslagning_excel.md` visas med i-knappen. Kedjan per fas gäller i båda lägena.
- **Linhöjden** som saknas i Linhöjder blir 25,0 m i båda lägena, och spannet visar det.
- **Resultatet lagras inte.**
  - Det räknas om när indata ändras, och programmet vet genom en signatur över indatat vilka spann som är aktuella.
  - Knappen Beräkna räknar alla spann direkt och visar godkänt eller inte godkänt.
- **Facit för slutavstånden** tar användaren fram i Excel (sex fall, 12.6). Mellanstegen testas redan nu mot arket.
- **Fliken** ligger sist, till höger om Linberäkning.

---

## 1. Användarens önskemål

- Sammanslagningen ska byggas. Mycket av datat finns redan i fliken Dokumentation och i fliken Stolptabell efter.
- Användaren väljer stolparna, så det behövs en lista med stolpar. Listan är de förändrade ±2, samma urval som filtret Förändrade ±2 i Stolptabell efter (`libs/poleView`).
- Tre skärmbilder ur arket visar vad som förs in:
  - blocket "Stolpe 1" (Geometri och Indata);
  - Avståndskrav (spänningsnivå, Uk och de erforderliga avstånden);
  - INDATA/FASKONFIGURATION (topplinehållare, spannlängd, raklinjestolpar, Simplex–Quadruplex och de två avstånden).
- Per stolpe fyller användaren bara i stolptyp, geometrierna, tillsatsvikt och isolatorkedjans längd och vikt.
- **Fel i dagens Excel:** kedjans längd och vikt kan bara anges en gång för alla faser. De kan vara olika per fas, och Kalkyl ska klara olika längd och vikt på alla faser. I 95 % av fallen är de lika.
- Användaren vet om kedjan är häng- eller spännkedja och anger det.
- Avståndskravet gäller alla stolpar. Indata för topplinehållaren och faskonfigurationen anges också.
- Inget nytt ska göras. Förfarandet ska automatiseras, och olika kedjelängd och kedjevikt per fas ska stödjas. Allt annat ska vara identiskt med Excel.
- Knappen Beräkna visar direkt om det är godkänt eller inte.
- Programmet ska veta om beräkningen är aktuell. När data ändras i de andra flikarna ska den räknas om.
- **Förtydligande 2026-11-30:** geometrin har FAS1 och FAS3, inte FAS1 och FAS2. FAS2 är origo i stolpens koordinatsystem och har ingen egen X/Z. Per stolpe anges FAS1 X/Z, FAS3 X/Z, TOPP1 X/Z och TOPP2 X/Z, som på bilden. Arket och VBA:n bekräftar det (3.3).
- **Svaren 2026-11-30** står i avsnitt 18.

---

## 2. Mål och avgränsning

### Krav

| # | Krav | Var |
|---|---|---|
| A1 | En ny flik "Sammanslagning" sist i huvudfönstret, till höger om Linberäkning. | 9.1 |
| A2 | En lista med stolparna i det ändrade området ±2 (`poleview::changedArea` med `kMargin`), samma urval som filtret. | 9.3 |
| A3 | Per stolpe: stolptyp, FAS1/FAS3/TOPP1/TOPP2 X och Z relativt FAS2, häng eller spänn, tillsatsvikt, och kedjans längd och vikt per fas. | 9.4 |
| A4 | Gemensamt: spänningsnivån (kraven), topplinehållarens längd och vikt, faskonfigurationens två avstånd och "Hängkedja antas ha samma utslag som linan". | 9.5 |
| A5 | Allt annat hämtas ur Dokumentation, Stolptabell efter och Linhöjder. | 5 |
| A6 | Bara spann där båda stolparna är ifyllda räknas. Övriga spann är inte med, och det syns varför. Varje spann och stolpe som inte räknas visar varför. | 6 (K3), 9.8 |
| A7 | Läget Excel räknar som arket, utom kedjan per fas. Läget Ny rättar felen och räknar kedjans vindlast, det exakta minsta avståndet och topplinans Av. Ett PM med i-knapp beskriver avstegen. | 7 |
| A8 | Beräkna visar godkänt eller inte godkänt direkt. | 9.6 |
| A9 | Programmet vet om resultatet är aktuellt, och spannen räknas om när indata ändras i andra flikar. | 8 |
| A10 | Indatat sparas i projektet (steg 10), och ett migreringstest visar att inget går förlorat. | 10 |
| A11 | Facittester: mellanstegen ur arket nu, och slutavstånden ur användarens körningar i Excel. | 12 |

### Ingår

- **`libs/lineCalc`:** motorn (Ei, Eiv, transponeringen och Ep) bryts ut ur `Calculator` till `calculateStaged`, och sammanslagningens 23 lastfall läggs till (`calculateClashLine`). Linberäkningen räknar som förut.
- **`libs/clashCalc` (nytt, rena funktioner):**
  - bäringen, isolatorutslaget (med kedjans vindlast i läget Ny), linornas bågar och punkter och avståndskontrollen (20 punkter i läget Excel, exakt i läget Ny);
  - listan, stolparnas status, spannen och indatat ur projektets data;
  - signaturen, de sparade typerna och SvK-geometrierna.
- **`libs/projectdb`:** steg 10 med `clash_settings` och `clash_pole`, läsningen och skrivningen, städningen när rader i efter försvinner, och linornas upplösning ur Dokumentation (`clashLines`).
- **Fönstret:** fliken Sammanslagning, detaljfönstret för ett spann (`ClashSpanDialog`), i-knappen med PM:et och PM:et `res/sammanslagning_excel.md`.
- **Tester** i `tests/`.
- **Rapporten** `doc/research/2026-11-30_Sammanslagning_berakning.md`, som redan är skriven.

### Ingår inte (💡 i `TODO.md`)

- Dubbel, en kontroll mellan två ledningar (3.9).
- Utskrifterna: resultatet, lastfallen, isolatorutslaget och linutsvängningen.
- Microstation-filen med linpunkterna.
- Visning av isolatorutslaget och linutsvängningen per lastfall (ark 6 och 7). De räknas, men visas inte.
- Konstanter som går att ändra.
- En stakningslinje skild från FAS2.
- Sammanslagningens svar i Dokumentation.
- Sammanslagning för Stolptabell före (ingen 💡; den behövs inte för ombyggnaden).

---

## 3. Förlagan: arbetsboken och VBA:n

Rapporten i doc/research beskriver beräkningen steg för steg och bedömer varje fel. Här står det som planen bygger på.

### 3.1 Bladen

| Ark | Namn | Innehåll | I Kalkyl |
|---|---|---|---|
| 1 | Sammanslagning (synligt) | Indata, linornas linberäkning med lastfallstabellen F23:AA75 och knapparna | Fliken |
| 2 | Sammanslagning resultat | Avstånden per par, lastfallskombination och vind, och OK/EJ OK | Spannlistan och detaljfönstret |
| 3 | Lindata | Linregistret | Finns (Inställningar > Lindata) |
| 4 | Sammanslagning utskrift | Indata och resultat för utskrift (sidfoten säger "Version 2.4") | 💡 |
| 5 | Sammanslagning lastfallutskrift | Kopia av lastfallstabellen | 💡 |
| 6 | Sammanslagning utslagsutskrift | Isolatorutslaget per lastfall och stolpe. Räknas här och läses tillbaka av beräkningen | Räknas, visas inte (💡) |
| 7 | Sammanslagning linutslag | Utsvängning, nedhäng och mall per lastfall. Räknas här och läses tillbaka | Räknas, visas inte (💡) |
| 8–10 | Sammanslagning dubbel, resultat dubbel, dubbel utskrift | Två ledningar ur två textfiler | 💡 |

- Utskrift av blad 1 och 2 är spärrad, och utskriftsbladet kräver stolptyp ("Glöm ej att fylla i stolptyp!"). Stolptypen påverkar inte beräkningen.
- `Workbook_Open` kontrollerar domänen och lösenordet och låser bladen. Det rör inte Kalkyl.
- Arbetsboken sparar inget resultat av sig själv. Användaren klickar Beräkna och skriver ut. **De sparade värdena i `ref/Sammanslagning.xlsm` är därför inte säkert aktuella** (12.1).

### 3.2 Indatat på bladet Sammanslagning

**Linorna.** Lina 1 är TOPP (kolumn F–O) och lina 2 är FAS (kolumn R–AA), på samma rader.

| Fält | Lina 1 | Lina 2 | Enhet | Provet topp / fas | Anmärkning |
|---|---|---|---|---|---|
| Lina | J2 | V2 | | Dotterel / CURLEW | Rullistan ur Lindata |
| Normalspann aₙ | J3 | V3 | m | 314,6 / 343,1 | |
| Uppspänning σ₀ | J4 | V4 | MPa | 90 / 50 | |
| Referenstemperatur T₀ | J5 | V5 | °C | 0 / 0 | |
| Stakningstemperatur | J6 | V6 | °C | 50 / 50 | Lagras som `Integer` (Modul2 rad 632) |
| Mallnr vid stakningstemperatur | J7 | V7 | | 353,0588 / 428,7858 | Räknad (3.4) |
| A, d, Eik, Ep, σp, k, α, Tp, qe, fu | J9–J19 | V9–V19 | | | Ur Lindata. qe står på rad 18 och fu på rad 19 |
| Höjd | O3 | AA3 | m | 25 / 25 | Vindtrycket |
| Karakteristiskt vindtryck | O4 | AA4 | N/m² | 500 | |
| Referenshöjd | O5 | AA5 | m | 25 | |
| Vindtrycksgradient dqh | O6 | AA6 | N/m³ | 6 | |
| Högsta utnyttjandegrad | O7 | AA7 | % | 55 | Färgar bara cellen |
| Istjocklek | O9 | AA9 | mm | 18 | |
| Isdensitet | O10 | AA10 | kg/m³ | 917,4 | |
| π | O11 | AA11 | | 3,1416 | |
| g | O12 | AA12 | m/s² | 9,81 | |
| Gq, Gc | O13, O14 | AA13, AA14 | | 1; 0,5 | |
| Minsta islast | O15 | AA15 | N/m | 20 | |
| Cc | O16 | AA16 | | 1 | |
| Transponeringslastfall | O17 | AA17 | | 1 | 101-G |

**Stolparna.** Stolpe 1 står på rad 3–10 och Stolpe 2 på rad 13–20.

| Fält | Stolpe 1 | Stolpe 2 | Enhet, format | Provet 1 / 2 |
|---|---|---|---|---|
| FAS1 kedjeinfästning X, Z | AE3, AE4 | AE13, AE14 | m, tre decimaler | −13,7; −1 / −6,5; 0 |
| FAS3 kedjeinfästning X, Z | AE5, AE6 | AE15, AE16 | m | 11; −1 / 6,5; 0 |
| TOPP1 infästning X, Z | AE7, AE8 | AE17, AE18 | m | −6,85; 5 / −4,4; 3,81 |
| TOPP2 infästning X, Z | AE9, AE10 | AE19, AE20 | m | 6,85; 5 / 4,4; 3,81 |
| Stolpnummer | AH3 | AH13 | text | 379 / 380 |
| Isolatorkedjans längd | AH4 | AH14 | m, två decimaler | 4,195 / 4,085 |
| Isolatorkedjans vikt | AH5 | AH15 | kg | 400 / 220 |
| ah | AH6 | AH16 | m | 354,24 / 345,39 |
| av vid maxtemp | AH7 | AH17 | m | 273,29 / 369,16 |
| Bryt.vinkel (stakningslinje) | AH8 | AH18 | enheten i AI8/AI18: Gon, Grader eller Radianer | −9,8 / −0,2 gon |
| Tillsatsvikt | AH9 | AH19 | kg | 0 / 0 |
| Stolptyp (valfritt) | AH10 | AH20 | text | tom / B1 |
| Häng eller spänn | `Stp1_Häng`, `Stp1_Spänn` | `Stp2_…` | ActiveX | Häng / Häng |
| Hämta geometri (SvK) | `getSvK_geometri_stp1` | `…_stp2` | rullista, 3.2.1 | |
| ah, av och brytvinkel per fas (valfritt, bara häng) | AO7–AO9, AO12–AO14, AO17–AO19 | AS, samma rader | `otp_stp*_fas_ah_av_aktiverad` | Av i provet |
| FAS2:s koordinater N, E och Z (plushöjd) | AE23, AE24, AE25 | AE34, AE35, AE36 | m | 152,18 / 158,218 i Z |
| Stakningslinjens N, E | AI23, AI24 | AI34, AI35 | m | Kryssrutan "Samma som FAS2" kopierar AE |
| Bisektrisens bäring | AE27 | AE38 | gon, 0 = norr | 101,78 / 96,78, räknad av `calcBaring` |

**Gemensamt.**

| Fält | Cell eller kontroll | Enhet | Provet | Anmärkning |
|---|---|---|---|---|
| Topplinehållare, längd | AD47 | m | 0,1 | Bara hängstolpar. `checkIndata` kräver 0 < längd ≤ 1. Ett klick på Häng skriver 0,25 (Blad 994–995) |
| Topplinehållare, vikt | AD50 | kg | 1 | Ett klick på Häng skriver 20 |
| Spannlängd | AD53 | m | 340 | Används inte i beräkningen (3.6) |
| Spannlängd manuellt eller via koordinater | `spannlangd_manuellt`, `…_via_koord` | | manuellt | Manuellt skriver fiktiva koordinater med höjdskillnaden 0 (Blad 89–152) |
| Hängkedja antas ha samma utslag som linan | `blad1_hangkedja_same_utsvangning` | kryssruta | av | Bara stolpar med brytvinkeln 0 |
| Faskonfiguration | `Faskonfiguration_simplex/duplex/triplex/quadruplex` | | Triplex | Quadruplex är släckt |
| Horisontellt avstånd, kedjecentrum till linhållare | AG51 | m | 0,39 | Förval duplex 0,225 och triplex 0,3 (Blad 53–86) |
| Vertikalt avstånd, nedre lina till övre lina | AG55 | m | 0,45 | Förval duplex "-" och triplex 0,52 |
| Spänningsnivå Um | `Um70` … `Um420` | kV | 420 | 72,5, 145, 170, 245 eller 420. Knappen `Um70` ger 72,5 |
| Uk | AF70 | kV | 420 | = Um |
| Erf. avstånd fas–fas | AF72 | m | 2,94 | `0.007 * Um` (Blad 1208–1251) |
| Erf. avstånd fas–topp | AF73 | m | 2,52 | `0.006 * Um` |

#### 3.2.1 SvK-geometrierna (rad 2611–2888)

Rullistan fyller i AE (X och Z i ordningen FAS1, FAS3, TOPP1, TOPP2) och stolptypen. Värdena i meter:

| Typ | FAS1 X | FAS1 Z | FAS3 X | FAS3 Z | TOPP1 X | TOPP1 Z | TOPP2 X | TOPP2 Z |
|---|---|---|---|---|---|---|---|---|
| A1, A1X, B1 | −9 | 0 | 9 | 0 | −4,4 | 3,81 | 4,4 | 3,81 |
| A2, B2 | −12 | 0 | 12 | 0 | −6,3 | 3,81 | 6,3 | 3,81 |
| A3, B3 | −13,1 | 0 | 13,1 | 0 | −6,5 | 4,81 | 6,5 | 4,81 |
| AV1, AV1X | −13,1 | 0 | 13,1 | 0 | −6,5 | 3,91 | 6,5 | 3,91 |
| AV2 H, AV2X H, BV2 H | −12,1 | 0 | 14,1 | 0 | −5,5 | 3,91 | 7,5 | 3,91 |
| AV2 V, AV2X V, BV2 V | −14,1 | 0 | 12,1 | 0 | −7,5 | 3,91 | 5,5 | 3,91 |
| HV3 H | −10,7 | 0 | 13,5 | 0 | −3,4 | 6,4 | 10,1 | 6,4 |
| HV3 V | −13,5 | 0 | 10,7 | 0 | −10,1 | 6,4 | 3,4 | 6,4 |
| BV4 H | −12,5 | 0 | 12,5 | 0 | −1,9 | 5,5 | 10,6 | 5,5 |
| BV4 V | −12,5 | 0 | 12,5 | 0 | −10,6 | 5,5 | 1,9 | 5,5 |
| HV5-1, HV5-2 | −13,5 | 0 | 13,5 | 0 | −13,5 | 7,27 | 13,5 | 7,27 |
| SEKT | −11 | 0 | 11 | 0 | −5,5 | 6 | 5,5 | 6 |
| STUBBE | −13 | 0 | 13 | 0 | −8,1 | 7,5 | 8,1 | 7,5 |
| C4R | −10,7 | 4,47 | 0 | 9 | −7,5 | 13,51 | 0,5 | 13,51 |

Listans ordning: A1, A1X, A2, A3, AV1, AV1X, AV2 H, AV2 V, AV2X H, AV2X V, B1, B2, B3, BV2 H, BV2 V, HV3 H, HV3 V, BV4 H, BV4 V, HV5-1, HV5-2, SEKT, STUBBE och C4R (`addStolpgeometrier_Smsl`, rad 2890).

### 3.3 Koordinatsystemet

- **FAS2 är origo.**
  - Kommentaren "Koordinater FAS2 (origo)" står på rad 7207 och 7618.
  - FAS2 (`phaseID` 2) använder stolpens koordinater utan förskjutning (7397–7403) och ritas i origo (953, 996).
  - Arket har ingen X/Z för FAS2.
- **X ligger längs bisektrisen, med plus åt höger sett från stolpe 1 mot stolpe 2.**
  - En punkt med förskjutningen x ligger i N₀ + x·cos b och E₀ + x·sin b, där b är bisektrisens bäring.
  - Kvadrantgrenarna på rad 7230–7305 och 7311–7386 är detta skrivet med `Abs`.
- **Z är uppåt:** Z = Z₀ + z, där Z₀ är FAS2:s kedjeinfästning (AE25/AE36, rad 7393).
- **Bisektrisens bäring** (`calcBaring`, rad 9773–10110):
  - θ är bäringen från stolpe 1 till stolpe 2, medurs från norr.
  - Vid stolpe 1 är b₁ = θ + 100 − β₁/2 gon, och vid stolpe 2 är b₂ = θ + 100 + β₂/2 gon.
  - β är brytvinkeln, och plus betyder högersväng.
  - Bisektrisen pekar alltså åt höger i färdriktningen.
  - Kontroll mot provet: AI-koordinaterna ger θ = 396,88 gon, b₁ = 101,78 (AE27) och b₂ = 96,78 (AE38).
- **Höjdskillnaden** kommer bara ur Z-koordinaterna. Höjden O3/AA3 gäller bara vindtrycket.
- **Hur Kalkyl förhåller sig till detta:**
  - Koordinat N och E i Stolptabell efter är FAS2:s läge och stakningslinjen (AE23/AE24 och AI23/AI24, "Samma som FAS2").
  - Koordinat Z FAS2 ("Kedjeinfästning FAS2") är AE25/AE36. Koordinat Z mark används inte.
  - Geometrin i fliken anges relativt FAS2 som i arket: X åt höger i tabellens riktning och Z uppåt.
  - Av Fas1, Fas2 och Fas3 är viktspannet vid max temp för respektive fas. Det motsvarar arkets "av maxtemp" per fas (AO8, AO13 och AO18 när "per fas" är påslaget).
  - Ah är arkets ah. Den hör till stolpen, inte till ett spann, och används i båda spannen som stolpen ingår i.
  - Brytvinkel (gon, plus = högervinkel i tabellens ordning) är arkets AH8/AH18 med enheten gon. Tecknen stämmer.

### 3.4 Linberäkningen i sammanslagningen

- **Kärnan 20160421 är samma räkning som 20151109** (`Linber_Modul1–3`, jämförda rad för rad):
  - K1, tillståndsekvationen, Eiv, transponeringen och rotvalet är identiska.
  - Det som skiljer är cellerna, `lastfallsamman_160421` (Modul2 rad 620–765) och att `RESUT` skriver 48 lastfall (rad 23–48 och 50–75).
- **De 23 lastfallen** är hårdkodade i VBA:n, utom faktorerna, som står på bladet i kolumn L (islast) och M (vindlast):

| Nr | Lastfall | Islastfaktor L | Vindlastfaktor M |
|---|---|---|---|
| 1 | 101-G | specialfall | 0 |
| 2–6 | 102-E, 103-E8B2, 104-E6B4, 105-E4B6, 106-E2B8 | 1 | 0; 0,2; 0,4; 0,6; 0,8 |
| 7–12 | 107-B, 108-B8A2, 109-B6A4, 110-B4A6, 111-B2A8, 112-A | 1; 0,8; 0,6; 0,4; 0,2; 0 | 1 |
| 13–18 | 201-F, 202-F8C2, 203-F6C4, 204-F4C6, 205-F2C8, 206-C | 0 | 0; 0,14; 0,28; 0,42; 0,56; 0,7 |
| 19–23 | 207-C8D2, 208-C6D4, 209-C4D6, 210-C2D8, 211-D | 0,2; 0,4; 0,6; 0,8; 1 | 0,7 |

- **Lasterna** (t = O9 = 18 mm, d = diametern, π = O11 i Excel):
  - Vindtrycket är q = (O4 + O6·(max(O3, O5) − O5))·Gc·Gq·Cc. Med förvalen blir det 500 · 0,5 = 250 N/m².
  - Vindlasten är QWc = q·M·(d + 2·t·L)/1000 N/m.
  - Islasten är I = ρ·g·π/4·((d + 2·t·L)² − d²)·10⁻⁶ N/m. Islastfaktorn skalar alltså istjockleken, inte islasten (E28). Så räknar båda lägena (beslut 6).
  - 101-G har ingen vind och islasten I = max(√(QWc₇² + (qe + I₇)²) − qe, Imin), alltså lasten i 107-B lagd lodrätt.
- **Stadierna:**
  - Ei och Ep har samma laster, och temperaturen är 0 °C i alla lastfall (kolumn G läses inte).
  - T₀ = J5. Transponeringen sker i lastfall O17 = 1 (101-G).
- **Lastfall 24** är dolt: stakningstemperaturen J6 utan tilläggslast. Mallen i Ep är "Mallnr vid stakningstemperatur" J7/V7.
- **Lastfall 25–48** räknar VBA också, tomma (0 °C, bara egentyngd). De påverkar D1 (E6).
- **Verifierat under planeringen:** en oberoende omräkning formel för formel gav alla 644 värden i F23:AA75 (2 linor × 2 stadier × 23 lastfall × 7 kolumner) och J7/V7 med största relativa avvikelse 1,3·10⁻¹⁵.
- **Kopplingen till Linberäkningen:**
  - Med D1 rättad blir Ep-stadiet för Dotterel exakt Linberäkningens T1: σp0 = 75,045064643665, σ i 107-B Ep = 238,06864262048742 och stakningsmallen 353,71610854541211.
  - Excel visar 353,0588. D1 flyttar alltså stakningsmallen 0,19 % och σ i Ep upp till 0,25 %.
  - CURLEW med σ₀ = 50 får ingen Eiv, så D1 påverkar inte den.

### 3.5 Isolatorutslaget (`redovisaIsolatorutslag`, rad 1391–2337, ark 6)

Utslaget räknas per lina, stolpe, vindriktning, stadium och lastfall.

- **Beteckningar:**
  - TECKEN är +1 vid vänster vind ("Vänster vind (→)", vindindex 0) och −1 vid höger vind.
  - n är antalet delledare, 1 för toppen.
  - QWc, I, F och mall kommer ur lastfallstabellen och qe ur rad 18.
  - Brytvinkeln β är i stolpens enhet, och GENHET = π/200 för gon, med π = O11.
- **Fasen** (rad 1714–1730):
  - H = TECKEN·QWc·ah·n + 2·n·F·sin(β·GENHET/2) + Lk·2·qvind·0,16
  - av_lf = ah − stakmall/mall_lf·(ah − av)
  - V = (I + qe)·av_lf·n + Gk·g + Gt·g, där Gk är kedjans vikt, Gt tillsatsvikten och Lk kedjans längd.
  - tan φ = ((H − Lk·qvind·0,16·2)·Lk + qvind·0,16·Lk²) / ((V − Gk·g)·Lk + Gk·g·Lk/2). φ uttrycks i stolpens enhet.
  - Vid lyft (V < 0) läggs π till i enheten.
  - qvind är alltid 0 (E1), så φ = atan(H / (V − Gk·g/2)).
- **Kedjans vindlast som VBA:n avser:**
  - 2·0,16 m = 0,32 m är isolatorskivans diameter. Kedjans vindlast blir då W = q·0,32·Lk.
  - H innehåller hela W, och vinkeln får W/2 som hävarm i mitten av kedjan: tan φ = (H_lina + W/2)/(V_lina + Gk·g/2).
  - Det är den vanliga formeln. Felet är bara att qvind aldrig får något värde, och att termen saknar vindriktning och vindfaktor. Läget Ny räknar den (7.6).
- **Toppen** (rad 1622–1641):
  - Formlerna är desamma med n = 1, Lk = topplinehållarens längd (AD47), Gk = dess vikt (AD50) och ingen tillsatsvikt.
  - ah och av är stolpens (AH6/AH7), och med "per fas" påslaget FAS2:s.
- **Spänn** (rad 1537–1544):
  - ah = av = 1 och kedjelängden 0,00001 (stolpe 1) eller 0,01 (stolpe 2).
  - `calcLindata` hoppar över kedjan, så linan fäster i kedjeinfästningen.
- **"Hängkedja antas ha samma utslag som linan":** vid β = 0 är φ = atan(TECKEN·QWc/(I + qe)), och kedjans krafter används inte (rad 1633, 1723).
- **Stakningsmallen** stakmall_topp och stakmall_fas är `Integer` (rad 14), så J7/V7 avrundas till heltal (E2).
- **Fasens φ** skrivs som text med två decimaler och läses tillbaka (rad 1743, 7458). Toppens φ har full precision (E4).
- **Kontroll mot provet** (107-B, stolpe 1, vänster vind):
  - Toppen: H = −252,709 (N15), V = 6063,597 (O15) och φ = −2,6538 gon (Q15), med stakmall_topp = 353.
  - Fasen: H = −9724, V = 39118 och φ = "−16,30" (S15–V15), med stakmall_fas = 429.
- **Jämfört med Linberäkningens isolatorutslag** (`Linber_Isolatorutslag_20151109.bas` rad 261–273): där har linans vindlast faktorn cos³(β/2) enligt SS-EN 50341-1 4.4.1.1, och kedjans vindlast faktorn för lastfallets vind. Sammanslagningen har ingen av dem (E31).

### 3.6 Linornas läge längs spannet (`calcLindata`, rad 7873–9182)

- **Infästningen** (rad 7907–8004): linans punkt är kedjans fäste plus Lk·sin|φ| längs ±bisektrisen (tecknet följer φ) och minus Lk·cos φ i Z.
- **Delledarna:**
  - Duplex: ±AG51 längs oket, vridet med φ (rad 8021–8103).
  - Triplex häng: den nedre linan sitter i kedjeänden, och de två övre på radien (Lk − AG55) vid vinkeln φ ± atan(AG51/(Lk − AG55)) (rad 8115–8320).
  - Spänn (rad 8335–8374): ±AG51 längs bisektrisen, och triplexens övre linor + AG55 i Z.
  - Topplinorna är alltid simplex.
- **Spannet:**
  - L är den vågräta sträckan mellan infästningarna efter förskjutning och utslag (rad 8895). AD53 används inte.
  - Spannet delas i 20 punkter, index 0–19, på lika avstånd i vågrät led (rad 7423, 7837).
- **Bågen:**
  - Mall_2D = (2000/aₙ)²·b, där b är "nedhäng vertikal projektion" ur lastfallstabellen.
  - Vertex_X = 5·10⁵·Δh/(L·Mall_2D) + L/2, Vertex_Y = Mall_2D·Vertex_X²/10⁶, och höjden i x är E(x) = E₀ − (Vertex_Y − Mall_2D·(x − Vertex_X)²/10⁶).
  - Mall_3D (ark 7 kolumn V) räknas men används aldrig.
- **Utsvängningen:**
  - utsv = atan(QWc/(I + qe)), räknad till gon med 200/O11 och tillbaka med 3,1415/200 (rad 2380, 7444, 7844).
  - Varje inre punkt flyttas vågrätt, vinkelrätt mot kordan, med tan(utsv) gånger nedhänget under kordan (rad 8973–8974). Höjden ändras inte.
  - Riktningen följer vinden (rad 9040–9046).
  - Det är riktigt, eftersom b är nedhängets lodräta projektion: b·tan(utsv) är det lutande nedhängets vågräta del.
- **Bågen är en andragradskurva:**
  - Nedhänget under kordan är (Mall_2D/10⁶)·x·(L − x), och utsvängningen är samma tal gånger tan(utsv).
  - Linan är alltså exakt P(u) = start + u·korda + u·(1 − u)·båge för u i [0, 1], en plan parabel i 3D. Läget Ny mäter på den (7.7).
- **Linorna:**
  - Faserna (`phaseID` 1–3) använder lina 2, och TOPP1 och TOPP2 (`phaseID` 4–5) lina 1.
  - Punkterna lagras i `Lina_Koordinater(lina 1–5, Ei/Ep, lastfall 1–23, vind 0–1, punkt 0–19, delledare 0–2, N/E/Z)` (rad 30).
- **Toppen finns** bara när X och Z är ifyllda på båda stolparna, per topplina (rad 816–825). Annars räknas varken den eller dess par.

### 3.7 Avståndskontrollen (`Smsl_Avstand`, rad 3102–5054)

- **Paren:**
  - fas–fas: FAS1–FAS2, FAS1–FAS3 och FAS2–FAS3;
  - fas–topp: FAS1–3 mot TOPP1 och mot TOPP2;
  - topp–topp: TOPP1–TOPP2.
- **Avståndet** är 3D-euklidiskt mellan varje punkt j på den ena linan och varje punkt m på den andra (20 × 20 par).
  - Begränsningen `If Abs(j-m) < 4` är bortkommenterad (rad 3246).
  - Det är punkt mot punkt, och resultatbladet varnar för det (cell Z3).
- **Lovart och lä:** per par och vindriktning får lovartslinan 100 % (vindlastfaktorn 1) och lälinan 70 % (vindlastfaktorn 0,7).
  - En referenspunkt läggs 100 m till höger om spannet, vinkelrätt mot spannets bäring. Den utgår från mittpunkten (punkt 10) på parets andra lina i lastfall 12 (rad 3180–3207).
  - Mittpunkterna i 201-F jämförs med referenspunkten. Vid vänster vind får linan längst från punkten 100 % (rad 3259–3276), och vid höger vind linan närmast (rad 4183–4200).
  - Bara den rollfördelningen räknas. Den omvända räknas aldrig.
- **Case 1** körs alltid (rad 3237–3243):
  - 100 %-linan i lastfall 7–12 (107-B till 112-A) och 70 %-linan i lastfall 18–23 (206-C till 211-D).
  - Alla 36 kombinationer räknas, gånger alla delledare på båda linorna.
- **Case 2** körs bara när `caseB` är sant (rad 3685, 4597):
  - 100 %-linan i lastfall 1–7 och 70 %-linan i lastfall 13–18.
  - `caseB` räknas i plan (rad 3294–3408). alpha är vinkeln vid stolpe 2 mellan punkt j på 100 %-linan (107-B) och stolpe 1, och beta motsvarande vinkel till punkt m > j på 70 %-linan (206-C). `beta < alpha` för någon kombination betyder att 100 %-linan slår förbi 70 %-linan.
  - Cellen får "x,x | y,y" med Case 2 efter strecket, och det större värdet grås.
- **Stadierna:** fas–fas och topp–topp räknas bara i Ei/Ei och Ep/Ep, fas–topp i alla fyra kombinationerna (rad 3222–3228).
- **Minsta avstånden:**
  - `min_avstand_fas_fas` och `min_avstand_fas_topp` är minsta värdet över par, vind, stadier, Case 1 och 2 och delledare.
  - Lastfallen och punkterna sparas.
  - Topp–topp får ett värde i tabellen men prövas aldrig mot något krav (E22).
- **Godkänt** (rad 1258–1310):
  - W20 (fas–topp) är "EJ OK" när min < AF73, annars "OK". Exakt lika med kravet är OK.
  - W23 (fas–fas) prövas likadant mot AF72.
  - Utan topplina skrivs "-".
  - Det finns ingen varning och ingen sammanvägd dom.

### 3.8 Resultatbladet (ark 2)

- **Blocken:** vänster vind står i C–K ("VÄNSTER VIND →") och höger vind i P–X ("HÖGER VIND ←"), med "(5.8/SE.3)" i rubriken.
- **Kolumnerna** FALL 1–8 är stadium och vindandel för lina 1 (topp, rad 4) och lina 2 (fas, rad 5):

| Fall | Kolumn | Topp | Fas |
|---|---|---|---|
| 1 | D / Q | Ei 1,0 | Ei 0,7 |
| 2 | E / R | Ei 0,7 | Ei 1,0 |
| 3 | F / S | Ei 1,0 | Ep 0,7 |
| 4 | G / T | Ei 0,7 | Ep 1,0 |
| 5 | H / U | Ep 1,0 | Ei 0,7 |
| 6 | I / V | Ep 0,7 | Ei 1,0 |
| 7 | J / W | Ep 1,0 | Ep 0,7 |
| 8 | K / X | Ep 0,7 | Ep 1,0 |

- **Raderna:**
  - Rad 7–12 är FAS1–TOPP1, FAS1–TOPP2, FAS2–TOPP1, FAS2–TOPP2, FAS3–TOPP1 och FAS3–TOPP2.
  - Rad 14–16 är FAS1–FAS2, FAS1–FAS3 och FAS2–FAS3 (bara fall 1, 2, 7 och 8), och rad 18 är TOPP1–TOPP2.
  - Cellerna är text med en decimal. Kolumnen väljs ur stadierna (fas, topp) = (Ei, Ei) → fall 1/2, (Ei, Ep) → 5/6, (Ep, Ei) → 3/4 och (Ep, Ep) → 7/8, med det udda fallet när toppen (fas–topp) eller parets första lina (fas–fas, topp–topp) har 100 %.
- **Sammanfattningen:**
  - Rad 20 (fas–topp): E20 är min med full precision, G20/G21 "Lastfall topp: …" och "Lastfall fas: …", J20 "(Case n)", U20 texten "x,x m > krav m" och W20 OK/EJ OK.
  - Rad 23 (fas–fas) är likadan.
- **Informationen i Z3:** "Spannen är uppdelade i 20 punkter som tillämpas för att mäta minsta avstånd mellan två linbågar. I vissa fall kan det verkliga minsta avståndet mellan linbågarna vara mindre än vad som redovisas här."
- **Provets sparade resultat** (inte säkert aktuella, 3.1):
  - fas–fas E23 = 6,0147373298908544 (107-B / 208-C6D4, Case 1), OK;
  - fas–topp E20 = 5,234268102558354 (topp 104-E6B4, fas 206-C, Case 2), OK;
  - spannlängden 332,24695526357056 m (ark 7 Z8) och höjdskillnaden 6,038 m.

### 3.9 Dubbel, utskrifterna och Microstation

- **Microstation-knappen** (`Blad7.cls`) skriver den globala `Line` till en textfil:
  - huvudraden "stp1,stp2,bäring,antal delledare,Uk";
  - per lastfall "NEWCASE,Ei/Ep,Left__Wind/Right_Wind,FAS_n/TOPPn,Lina_k,lastfall" och punkterna;
  - två block "DISTANCE" med punktparen för minsta avstånden.
- **Dubbel** (`beraknaFall_Dubbel` rad 45, `read_Smsl_Dubbelledning` rad 290, `Smsl_Avstand_Dubbel` rad 5054):
  - Kontrollen gäller två olika ledningar, till exempel parallella, ur två sådana textfiler.
  - Paren är fas mot fas (3 × 3), topp mot fas och topp mot topp.
  - Kravet räknas på den högre spänningen och avrundas till två decimaler.
  - Det behöver data från två beräkningar och hör till 💡.
- **Utskriftsbladen** kopierar och formaterar. Ark 6 och 7 räknar mellanleden som beräkningen läser tillbaka, och Kalkyl räknar dem i minnet.

### 3.10 Fel och märkligheter i VBA:n

Kortlistan. Rapporten i doc/research har varje punkt med vad Excel gör, varför det är fel och hur Kalkyl hanterar den i båda lägena. Hur planen hanterar dem står i avsnitt 7.

**Påverkar resultatet:**

- **E1. Kedjans vindlast blir alltid 0.** Den globala `qvind_160421` skuggas av en lokal `Dim` i `lastfallsamman_160421` (Modul2 rad 625) och tilldelas aldrig. Termen saknar dessutom vindriktning och vindfaktor.
- **E2. Stakningsmallen avrundas till heltal:** `stakmall_topp/fas As Integer` (rad 14).
- **E3. Stakningstemperaturen avrundas till heltal:** `Dim maxtemp As Integer` (Modul2 rad 632).
- **E4. Fasens utslag har två decimaler:** det går som text `Format(…, "#0.00")` via ark 6 (rad 1743, 7450–7539), och toppens gör det inte.
- **E5. Olika π:** 3,1416 (O11) i GENHET, lasterna och utsvängningen till gon; 3,1415 i `calcBaring`, bäringen (rad 7191, 7200) och utsvängningens återläsning (rad 7444, 7844); π/2 med O11 i kvadrant 1 men 3,1415/2 i kvadrant 2–4 (rad 8973 jämfört med 9003, 9034 och 9069).
- **E6. D1 i kärnan:** E4 kommer ur det sista Ei-lastfallet med Eiv, också ur de tomma lastfallen 25–48 (Modul2 rad 585, 762).
- **E7. D4, D5 och D6** som i Linberäkningen.
- **E8. Triplex med hängkedja:** de övre linorna ligger på radien (Lk − AG55) i stället för √((Lk − AG55)² + AG51²) (rad 8127 och framåt).
- **E9. Duplex vid lyft (V < 0):** `Abs(cos φ)` och `Abs(sin φ)` spegelvänder okets lutning (rad 8028–8101).
- **E10. En bäring utanför [0, 400) gon** träffar ingen kvadrantgren, och förskjutningen blir 0 (rad 7230, 7909). `calcBaring` kan ge sådana värden.
- **E11. Lovartslinan:** referenspunkten tar lastfall 12 i stället för 201-F (rad 3181–3203). Vid höger vind läses X ur lastfall n respektive i inne i slingan (rad 4177, 4180), och vid lika avstånd ur 12 (rad 4189).
- **E12. `caseB` gäller bara den sista stadiekombinationen** (Ep/Ep) efter slingan (rad 3218–3219, 3685).
- **E13. Etiketten "Case 2"** kan sättas på ett minimum från Case 1 (rad 3437, 3460).
- **E14. Toppen med "per fas" påslaget:** `brytvinkel_stp1/2` sätts inte, så ett gammalt globalt värde används (rad 1615–1619, 1789–1793, 1968–1972).
- **E15. "Samma utslag" tillsammans med "per fas"** skriver över flerradscellen i ark 6 (rad 1725, 1901).
- **E16. Quadruplex saknas:** arrayen har delledare 0–2, och knappen är släckt.

**Påverkar inte resultatet, eller bara indata och visning:**

- **E17. Inklistring av ett block** hoppar över kopieringen till AI och omräkningen av bäringen (Blad 1500–1542). Provet är drabbat: AE27/AE38 är räknade ur gamla AI-koordinater, och bisektrisen ligger nästan längs spannet.
- **E18. Vinkelenheten:** byte av enhet räknar inte om bäringen, och `Smsl_Stp1_Vinkelenhet`/`…Stp2…` saknas i tillägget.
- **E19. `checkIndata`:** kedjevikten för stolpe 1 kontrolleras mot längdcellen (rad 9303, 9331); `IsNumeric(AD47 = 0)` är alltid sant (rad 9276); stolpe 2 valideras bara när AH18 ≠ 0 (rad 9436); koordinatkontrollen gäller AI och inte AE.
- **E20. Häng-knapparna:** `Stp2_Häng` sätter stolpe 1:s per fas-knapp (Blad 1087), och ett klick på Häng skriver över AD47/AD50 (Blad 994–995, 1119–1120).
- **E21. Spänn:** kedjelängden 0,00001 för stolpe 1 men 0,01 för stolpe 2 (rad 1538, 1585). Ingen verkan.
- **E22. Topp–topp:** `min_avstand_topp_topp` initieras aldrig, och topp–topp prövas inte.
- **E23. Död kod och felsökning:** `SMSL()` (rad 591), `MsgBox` på rad 8491, en tom `If` på rad 9170, B2/B3/B7 på bladet, Mall_3D och `MsgBox ""` i Dubbel (rad 77).
- **E24. Meddelandet säger "FAS3"** för stolpe 2:s FAS1 (rad 774).
- **E25. Visningen:** U20/U23 säger alltid ">"; den orange markeringen söker på delsträng (rad 1317–1344); linutslagsbladets kolumn AA tar `bn(1, …)` (rad 2410, 2471, 2474); vindriktningens namn motsäger varandra (rad 30–31, 1602, 3017); Microstation-knappen skapar filen "False" vid avbrott.
- **E26. En handskriven stakningsmall för lina 1** skrivs över vid nästa omräkning (Modul2 rad 473 läser G6 i stället för J6).
- **E27. 101-G räknar med Gq·Gc·Cc** (Modul2 rad 757), Linberäkningens is vid vindstilla bara med Gc. Med förvalen blir det samma tal.
- **E28. Islastfaktorn skalar istjockleken och inte islasten** (Modul2 rad 688–689, 714–715, 737–738). Faktorn 0,8 ger 71 % av lasten.
- **E29. Temperaturen är 0 °C i alla lastfall,** och kolumn G läses inte.
- **E30. Koordinaterna i AE23/AE34 är text med decimalkomma** och fungerar bara med svenska inställningar.
- **E31. Ingen vinkelkorrektion av linans vindlast** vid en vinkelstolpe. Linberäkningens isolatorutslag har cos³(β/2) (3.5).

---

## 4. Nuläge i Kalkyl

- **Stolptabell efter** (`libs/poleTable`):
  - Fälten är Stolpnr, Koordinat N, E, Z mark, Avstånd föregående, Ah, Av (Fas1), LKL, Av Fas2, Av Fas3 och Koordinat Z FAS2 (`kZFas2`).
  - Brytvinkel är en uträknad kolumn (`kBreakAngle`, `automode::breakAngles`, gon, två decimaler, plus = höger i tabellens ordning). Den saknas för första och sista stolpen och när en granne saknar N eller E.
  - Raderna har ett stabilt id (`PoleRow::id`, `pole_after.row_id`).
- **Filtret** (`libs/poleView`): `kMargin = 2`, `filterMarks(before, after)`, `changedArea(count, marks, margin)` och `rowLabel` ("rad {n}" utan Stolpnr).
- **Linhöjder** (`libs/lineHeight`, steg 8):
  - Spannen lagras på radernas id (`line_height_span`: `outer_m`, `middle_m`, `top_m`), och topplinans Av per rad (`line_height_pole`, `projectdb::setTopAv`).
  - "Linhöjd faslina för beräkning av sammanslagning" är mittfasens spannvärden bak och fram (beslut B4 i den planen). I dag visas de bara, utan koppling.
  - Blocken är ±1, och ytterblockens spann når ±2. Varje spann i listan ±2 har alltså sina linhöjder i fliken.
  - Topplinans Av går bara att skriva för blocken, alltså ±1. Stolparna i ytterkanten (±2) har inget fält (18.2, N1).
- **Dokumentation:**
  - Nycklarna: `phase_conductor`, `configuration` (Singel, Duplex eller Triplex, förval Triplex i ett nytt projekt), `top_conductor_left`, `top_conductor_right` ("Samma" eller en lina), `tension_phase`, `tension_top_left`, `tension_top_right`, `normal_span_*` och `temp_max`/`temp_min`.
  - Normalspanns- och linberäkningsraderna har lina och skede.
  - `docLineSources` och `resolveLineInput` löser upp lina, aₙ, σ₀, min och max för en linberäkningsnyckel.
- **`libs/lineCalc`:**
  - `calculateLine` är låst till de 15 lastfallen. Motorn (Eiv, transponeringen och Ep) ligger privat i `Calculator` i `line_calc.cpp`.
  - `solveStateCubic`, `vbaAcos`, `LoadCaseResult` och `CalcMode` är publika.
  - Avvikelserna D1–D11 och `ModeRules` finns med tester (T1, E1–E10).
- **`libs/projectdb`:**
  - Steg 1–9 är committade (0.8.0). `kSchemaVersion` = 9, och schemat har 19 tabeller.
  - `libs/projectdb/CLAUDE.md` säger felaktigt att steg 9 inte är committat.
  - `setPoles(After)` kör `pruneLineHeights` och `syncAutoCalcs`, och `copyBeforeToAfter` tömmer linhöjderna.
- **Huvudfönstret:**
  - Flikarna i ordning: Dokumentation, Stolptabell före, Stolptabell efter, Linhöjder, Normalspann och Linberäkning.
  - `refreshAutomatic` körs efter varje sparad ändring i stolptabellerna och slutar med `refreshLineHeights`.
  - `refreshLineCalcs` körs efter varje sparad cell i Dokumentation, och `linBladCommitted` efter en ändrad linhöjd.
- **PM:et:** `src/CMakeLists.txt` bygger in `res/linberakning_excel.md` som `kalkyl::res::kLineCalcExcelMd`. `LineCalcInfoDialog` visar bara den.

---

## 5. Kopplingstabellen

### 5.1 Linorna (för varje spann)

| Excel | Kalkyl | Anmärkning |
|---|---|---|
| Lina 2 (FAS), V2 och V9–V19 | Dokumentation **Faslina** (`phase_conductor`), projektets linkopia | Tp = `creepTempC`, qe = `weightNPerM`, fu = `breakingLoadKn` |
| Lina 1 (TOPP) för TOPP1, J2 och J9–J19 | Dokumentation **Topplina vänster** (`top_conductor_left`) | Tom = ingen topplina |
| Lina 1 för TOPP2 | **Topplina höger** när den är en egen lina, annars Topplina vänster ("Samma") | Beslut 12 |
| aₙ, J3/V3 | aₙ efter ombyggnad för linan, upplöst som för en kopplad linberäkning efter ombyggnad: kopplad eller automatisk normalspannsberäkning på raden, annars radens manuella värde, annars den gröna raden Normalspann faslina/topplina | `resolveLineInput(newLineInput(), lineCalcDocKey(wire, Stage::After), docs)` |
| σ₀, J4/V4 | Uppspänning fas / topp vänster / topp höger | |
| T₀, J5/V5 | 0 °C (`LineInput::refTempC`) | Som arket |
| Stakningstemperatur, J6/V6 | Dokumentation **Max temp** (`temp_max`) | |
| Mallnr vid stakningstemperatur, J7/V7 | Räknas | |
| Höjd, O3/AA3 | **Linhöjder**: topplinans värde (`top_m`) för topplinorna och mittfasens (`middle_m`) för faslinan, i spannet | Saknas värdet används 25,0 m i båda lägena, och spannet visar det (beslut 9) |
| O4–O7, O9–O17 | Arkets förval (3.2), fasta | Beslut 10 |
| Faskonfiguration | Dokumentation **Konfiguration**: Singel = Simplex, Duplex och Triplex | Quadruplex finns varken i arket eller i Dokumentation |

### 5.2 Stolparna

Stolpe 1 är den övre raden i Stolptabell efter och Stolpe 2 den undre.

| Excel | Kalkyl | Anmärkning |
|---|---|---|
| Stolpnummer, AH3 | Stolpnr (`poleview::rowLabel`) | "rad {n}" när tom |
| FAS1, FAS3, TOPP1 och TOPP2, X och Z | **Ny per stolpe** (`clash_pole`) | m, relativt FAS2. X åt höger i tabellens riktning, Z uppåt. TOPP1 hör till topplina vänster och TOPP2 till topplina höger |
| Kedjans längd och vikt, AH4/AH5 | **Ny per stolpe och fas** | Användarens krav |
| Häng/Spänn | **Ny per stolpe** | Förval Häng |
| Tillsatsvikt, AH9 | **Ny per stolpe** | kg, bara faserna. Tom = 0 |
| Stolptyp, AH10 | **Ny per stolpe** (text) | Rullistan "Hämta geometri (SvK)" fyller i den |
| ah, AH6 | **Ah** (`kAh`) | Hör till stolpen |
| av vid maxtemp, AH7 | **Av Fas1, Fas2, Fas3** (`kAv`, `kAv2`, `kAv3`) | Som arkets läge "per fas" (AO8, AO13, AO18) |
| av för toppen | Excel: **Av Fas2**. Ny: **topplinans Av** ur Linhöjder (`line_height_pole`) | Saknas topplinans Av använder Ny Av Fas2, och spannet visar det (beslut 8) |
| Bryt.vinkel, AH8 med enheten AI8 | **Brytvinkel** (`automode::breakAngles`) | gon, två decimaler som tabellen visar, plus = höger. Ingen enhet att välja |
| ah, av och brytvinkel per fas | Av per fas ur Av Fas1–3, Ah och Brytvinkel per stolpe | Lika Av i alla faser ger samma svar som arkets vanliga läge |
| FAS2:s N och E, AE23/AE24 | **Koordinat N, E** (`kNorth`, `kEast`) | |
| FAS2:s Z, AE25 | **Koordinat Z FAS2** (`kZFas2`) | Koordinat Z mark används inte |
| Stakningslinjen, AI23/AI24 | Samma som FAS2 | En egen stakningslinje blir en 💡 |
| Bäringen, AE27 | **Räknas** ur N, E och Brytvinkel (`bisectorBearings`) | Excel: port av `calcBaring`. Ny: exakt formel (S7) |

### 5.3 Gemensamt

| Excel | Kalkyl | Anmärkning |
|---|---|---|
| Topplinehållare längd och vikt, AD47/AD50 | **Ny gemensam** (`clash_settings`) | Bara hängstolpar |
| Faskonfigurationens avstånd, AG51/AG55 | **Ny gemensam** | Tomt fält = arkets förval för konfigurationen, som platshållare |
| Spänningsnivå Um | **Ny gemensam**, i fliken | Beslut 11 |
| Hängkedja samma utslag som linan | **Ny gemensam** | |
| Spannlängd, AD53, manuellt eller via koordinater | Används inte. Spannet räknas alltid ur N och E | Beslut 14 |
| Vinkelenhet | Alltid gon | |

---

## 6. Beslut med motivering

| # | Beslut | Motivering |
|---|---|---|
| K1 | En ny flik **Sammanslagning** (`smslSida`) **sist**, till höger om Linberäkning. | Beslut 1. |
| K2 | **Listan** är raderna i `changedArea(after.size(), filterMarks(before, after), poleview::kMargin)` som inte är helt tomma, i tabellens ordning. | Samma urval som filtret Förändrade ±2. |
| K3 | **Spannen** är varje par av grannrader i listan (närmaste rad nedanför som inte är helt tom). Ett spann är **med** när båda stolparna är **ifyllda** enligt 9.4.1. Övriga spann är **inte med** och visar varför. Ett spann som är med men saknar något utanför formuläret **kan inte räknas** och visar varför. | Beslut 2 och 14. |
| K4 | **Stolpe 1** är den övre raden och **Stolpe 2** den undre. X är plus åt höger i tabellens riktning. | Samma riktning som Brytvinkel. Geometrin gäller i båda spannen som stolpen ingår i. |
| K5 | **Per stolpe-indatat** sparas på radens id (`clash_pole.row_id`), som linhöjderna. | Stolpnr är inget id (Linhöjder B13). |
| K6 | **Linorna** löses upp ur Dokumentation som en kopplad linberäkning efter ombyggnad (`projectdb::clashLines`). | Beslut 10. En väg och samma värden som linberäkningsraderna. |
| K7 | **Linhöjden** för ett spann tas ur Linhöjder: mittfasen för faslinan och topplinan för topplinorna. Saknas den används **25,0 m** i båda lägena, och spannet visar det i Anmärkning. | Beslut 9. |
| K8 | **Av per fas** ur Av Fas1–3. Toppen använder i läget Excel Av Fas2 och i läget Ny topplinans Av ur Linhöjder. Saknas topplinans Av använder Ny Av Fas2, och spannet visar det. | Beslut 8. |
| K9 | **Bäringen:** läget Excel porterar `calcBaring` med π = 3,1415 och kvadrantgrenarna, och läget Ny räknar exakt (S7). | Excel ska räkna som arket. |
| K10 | **Brytvinkeln** är `automode::breakAngles` med två decimaler, som tabellen visar. Vid spänn används den inte. | Användaren hade skrivit in samma tal i Excel. |
| K11 | **Faskonfigurationen** tas ur Dokumentation (Singel = Simplex). Avstånden AG51/AG55 fylls i i fliken, och tomt är arkets förval. | Konfigurationen finns redan i Dokumentation. |
| K12 | **Lägena Excel och Ny** per projekt i `clash_settings.mode`, förval Ny. PM och i-knapp. | Beslut 4. |
| K13 | **Kedjans längd och vikt per fas** gäller i båda lägena. Med lika värden räknar läget Excel exakt som arket. | Användarens krav. |
| K14 | **Resultatet lagras inte.** Det räknas i en arbetstråd och sparas i minnet på spannets signatur. | Beslut 13. Samma regel som resten av Kalkyl. |
| K15 | **Biblioteken:** `libs/lineCalc` får motorn och lastfallen, `libs/clashCalc` (nytt) resten, och `libs/projectdb` steg 10. | Rena, testbara funktioner. Fyra paket utan delade filer. |
| K16 | **Detaljfönstret** `ClashSpanDialog` visar ett spanns tabell som resultatbladet. | Arkets resultat ska gå att jämföra. |
| K17 | **Konstanterna** (O4–O17) är fasta med arkets förval och visas i detaljfönstret. | Beslut 10. Redigerbara blir 💡. |
| K18 | **Spännkedja** som arket: linan fäster i kedjeinfästningen, och Ah, Av, kedjan och brytvinkeln används inte. | Beslut 16. |
| K19 | **SvK-geometrierna** (24 typer) finns som rullista. | Beslut 12. |
| K20 | **Spänningsnivån** väljs i fliken. | Beslut 11. |
| K21 | **Allt som inte räknas syns:** stolpens status i listan, och för spannet "Inte med" eller "Kan inte räknas" med orsaken (9.8). | Beslut 2 och 14. |
| K22 | **Svaret per spann:** Godkänd när fas–fas ≥ krav och, med topplina, fas–topp ≥ krav. Topp–topp visas men prövas inte. | Arket |
| K23 | **TOPP1 är topplina vänster och TOPP2 topplina höger.** Topplina höger används för TOPP2 när den är en egen lina. | Beslut 12. |
| K24 | **En topplina som bara är ifylld på den ena stolpen** gör att spannet inte kan räknas, med orsaken. | Beslut 14. |
| K25 | **Facit:** mellanstegen ur `ref/Sammanslagning.xlsm` nu, och slutavstånden ur användarens körningar F1–F6 i `ref/facit/sammanslagning/`. Koordinaterna förskjuts och Stolpnr är påhittade i `tests/`. | Beslut 17. |
| K26 | **Kedjans vindlast** räknas i läget Ny med modellen i 7.6. Läget Excel räknar den som 0, som arket. | Beslut 5. |
| K27 | **Minsta avståndet** mäts i läget Excel med 20 punkter, som arket, och i läget Ny exakt på linbågarna inom 1·10⁻⁶ m (7.7). | Beslut 7. |
| K28 | **Topplinans Av** går att skriva också i stolpformuläret, i samma lagring som Linhöjder (`setTopAv`), så att stolparna i ytterkanten (±2) får ett fält. | Förslaget i N1 (18.2). |

---

## 7. Avsteg från Excel och lägena

### 7.1 Lägena

- **Excel** räknar exakt som arket och makrona, också felen i 7.3.
- **Ny** rättar felen i 7.3 och är förvalt. Läget gäller hela projektets sammanslagning (`clash_settings.mode`).
- Bytet sker med två radioknappar i fliken. i-knappen (`StockIcon::Information`) efter Ny öppnar PM:et.
- Läget följer med till sammanslagningens linberäkning (`ClashLineInput::mode`). Linberäkningens D1–D11 gäller alltså också här.
- Precis som i `libs/lineCalc` ska läget Excel gå att ta bort utan att Ny ändras: grenarna står på ett ställe (`ClashRules` i `clash_calc.cpp`) med avvikelsens nummer i en kommentar.

### 7.2 Avsteg i båda lägena

| # | Excel | Kalkyl | Varför |
|---|---|---|---|
| A1 | Kedjans längd och vikt per stolpe | Per stolpe och fas | Användarens krav. Lika värden ger arkets tal |
| A2 | ah, av och brytvinkel skrivs in. "Per fas" är valfritt | Ah, Av Fas1–3 och Brytvinkel ur Stolptabell efter. Av är alltid per fas, med stolpens Ah och brytvinkel | Indatat finns redan. Lika Av ger arkets vanliga läge |
| A3 | Toppen med "per fas" påslaget använder en gammal brytvinkel (E14) | Stolpens brytvinkel | Arkets värde beror på förra körningen och kan inte återges |
| A4 | "Samma utslag" och "per fas" skriver över varandra (E15) | Varje fas för sig | Arket ger fel värde eller körfel |
| A5 | En höjd per lina | Linhöjden per spann ur Linhöjder. Saknas den används 25,0 m, och spannet visar det | Spannen räknas ett och ett |
| A6 | Manuell spannlängd ger höjdskillnaden 0 | Spannet ur N och E, höjden ur Z FAS2. Utan koordinater kan spannet inte räknas | Beslut 14 |
| A7 | TOPP2 räknas med lina 1 | Topplina höger när den är en egen lina | Beslut 12 |
| A8 | En topplina som bara är ifylld på ena stolpen hoppas tyst över | Spannet kan inte räknas, med orsaken | Beslut 14 |
| A9 | `checkIndata` med sina fel (E19) | Kalkyls kontroller och texter (9.8) | |
| A10 | Stakningslinjen kan skilja sig från FAS2 (AI) | Alltid FAS2 | Beslut 15 |
| A11 | Varje spann räknas för sig när användaren matar in det | Bara spann där båda stolparna är ifyllda räknas | Beslut 2 |

### 7.3 Rättat i läget Ny

| # | Excel (läget Excel räknar likadant) | Ny | Fel |
|---|---|---|---|
| S1 | D1: E4 ur det sista Ei-lastfallet med Eiv, också de tomma 25–48 | Transponeringslastfallets E | E6 |
| S2 | D4, D5 och D6 som i Linberäkningen | Som Linberäkningens Ny | E7 |
| S3 | π = 3,1416 och 3,1415 på olika ställen | Exakt π | E5 |
| S4 | Stakningsmallen avrundas till heltal (jämnt) i viktspannet | Oavrundad | E2 |
| S5 | Stakningstemperaturen avrundas till heltal (jämnt) | Oavrundad | E3 |
| S6 | Fasens utslag avrundas till två decimaler (halvt bort från noll, som `Format`) | Full precision | E4 |
| S7 | Bäringen enligt `calcBaring`: π = 3,1415, kvadrantgrenarna och arkets omräkning, som kan lämna [0, 400). En bäring utanför ger ingen förskjutning | θ + 100 ∓ β/2 exakt, normerad till [0, 400) | E5, E10 |
| S8 | Triplex med hängkedja: radien Lk − AG55 | Radien √((Lk − AG55)² + AG51²) | E8 |
| S9 | Duplex vid lyft: `Abs` på cos och sin | Okets riktiga vridning | E9 |
| S10 | Lovartslinan ur lastfall 12, och vid höger vind ur fel lastfall i slingan | Ur mittpunkterna i 201-F i samma stadium, en gång per par, stadium och vind. Lika (inom 1 mm): båda rollfördelningarna räknas | E11 |
| S11 | `caseB` ur den sista stadiekombinationen | Per stadiekombination | E12 |
| S12 | Etiketten "Case 2" kan stå på ett Case 1-minimum | Minimumets riktiga fall | E13 |
| S13 | Kedjans vindlast är 0 | Vindlasten enligt 7.6 | E1 |
| S14 | Minsta avståndet mellan 20 × 20 punkter | Exakt minsta avstånd mellan linbågarna inom 1·10⁻⁶ m (7.7) | Z3 |
| S15 | Topplinans utslag med FAS2:s av | Topplinans Av ur Linhöjder, annars Av Fas2 med anmärkning | Beslut 8 |
| S16 | Kedjan vänds uppåt när V < 0 | När V − Gk·g/2 < 0 | Granskningen 2026-12-02 |

### 7.4 Behållet som i arket (båda lägena)

| # | Vad | Varför |
|---|---|---|
| B1 | Islastfaktorn skalar istjockleken (E28) | Beslut 6. Frågan går till sakkunnig (rapporten) |
| B2 | Lovart 100 % och lä 70 %, en rollfördelning per par och vind (utom vid lika, S10) | Arkets metod |
| B3 | Topp–topp prövas inte mot något krav (E22) | Arket har inget krav |
| B4 | 101-G med Gq·Gc·Cc (E27) och 0 °C i alla lastfall (E29) | Lika med förvalen. Konstanterna är fasta |
| B5 | Kraven är `0.007 * Um` och `0.006 * Um` som double, och exakt lika med kravet är godkänt | Samma gräns som arket |
| B6 | Ingen cos³(β/2) på linans vindlast vid vinkelstolpe (E31) | Arkets modell. Frågan går till sakkunnig (rapporten) |
| B7 | Linbågen är en parabel (mallmetoden), ingen kedjelinje | Arkets modell |

### 7.5 PM:et `res/sammanslagning_excel.md`

- Formen är som `res/linberakning_excel.md`: kortfattat, utan exempel, och för varje punkt vad Excel gör, vad Kalkyl gör och varför.
- Rubrikerna:
  - "# PM: Sammanslagningen och fel i Excel-arket";
  - "## Sammanfattning": de två lägena; att läget Excel stämmer med arket; att läget Ny rättar S1–S12 och dessutom räknar kedjans vindlast, det exakta minsta avståndet och topplinans Av; och att Ny därför oftast ger något större utslag (kedjans vind) och något mindre minsta avstånd (exakt mätning) än Excel;
  - "## S1. …" till "## S16. …" ur 7.3, där S13 sammanfattar modellen i 7.6 och S14 metoden och toleransen i 7.7;
  - "## Avsteg i båda lägena" med A1–A11;
  - "## Behållet som i arket" med B1–B7.
- PM:et visas med i-knappen vid Ny i fliken. `LineCalcInfoDialog` får visa en annan text (11.4).
- Ett nytt eller ändrat avsteg uppdaterar PM:et i samma ändring.

### 7.6 Kedjans vindlast i läget Ny (S13)

**Modellen** följer det VBA:n avser (3.5) och rättar de tre felen: värdet saknas, vindriktningen saknas och lastfallets vindfaktor saknas.

- **Kraften:** W = TECKEN · M · q · D · Lk
  - **Tecken:** TECKEN = +1 vid vänster vind och −1 vid höger vind, samma som linans vindlast.
  - **Lastfall:** M är lastfallets vindlastfaktor (3.4). Lastfall utan vind (101-G, 102-E och 201-F) ger W = 0.
  - **Vindtrycket:** q är spannets vindtryck för linan, (O4 + O6·(max(O3, O5) − O5))·Gq·Gc·Cc.
  - **Höjd:** O3 är linhöjden i spannet. Det är samma q som linans vindlast QWc = q·M·(d + 2·t·L)/1000, som VBA:ns `qvind`.
  - **Bredd:** D = 0,32 m, kedjans projicerade bredd (2 · 0,16 m i VBA:n, isolatorskivans diameter). Konstant `kChainWindWidthM`.
  - **Längd:** Lk är kedjans längd för fasen. För topplinan är det topplinehållarens längd (AD47), och då är bredden densamma.
  - **Is:** is på kedjan räknas inte (som i arket).
- **Utslaget:**
  - H = TECKEN·QWc·ah·n + 2·n·F·sin(β/2) + W
  - V = (I + qe)·av_lf·n + Gk·g + Gt·g (som arket)
  - tan φ = (H − W/2) / (V − Gk·g/2). När V − Gk·g/2 < 0 läggs π till (S16, granskningen 2026-12-02). Läget Excel prövar V < 0, som arket.
  - Kraften verkar i kedjans mitt, så hävarmen är Lk/2. Det är VBA:ns formel med qvind satt.
- **Undantag:**
  - "Hängkedja antas ha samma utslag som linan" (β = 0 och kryssrutan): φ = atan(TECKEN·QWc/(I + qe)) som arket, utan kedjans vind.
  - Spänn: ingen kedja och ingen vindlast.
- **Läget Excel:** W = 0.
- **Frågor till sakkunnig** (rapporten, avsnitt 5, F2): bredden D per kedjetyp, om Gc (spannfaktorn för linan) ska gälla kedjan eller SS-EN 50341-1:s faktorer för isolatorer, om höjden ska vara infästningens höjd över mark i stället för linhöjden, och om is på kedjan ska räknas.
- **Tester** (12.3): W = 0 i Excel och vid M = 0; tecknet följer vinden; ett handräknat utslag med W; och kedjan per fas med olika längd.

### 7.7 Exakt minsta avstånd i läget Ny (S14)

- **Bågen:** varje lina (fas, delledare eller topplina) i ett lastfall, stadium och vindriktning är exakt
  P(u) = S + u·C + u·(1 − u)·B, u ∈ [0, 1] (3.6).
  - S är infästningen vid stolpe 1, och C är kordan till infästningen vid stolpe 2.
  - B = (Mall_2D/10⁶)·L²·(s·tan(utsv)·n̂ − ẑ), där n̂ är den vågräta normalen till kordan åt höger, ẑ uppåt och s vindens tecken.
  - Det är samma båge som arkets 20 punkter ligger på.
- **Avståndet** mellan två bågar P och Q är minimum av |P(u) − Q(v)| över [0, 1] × [0, 1], räknat med gren och gräns (branch and bound):
  1. Koordinaterna räknas relativt stolpe 1:s FAS2-punkt, så att inga stora tal tar ut varandra.
  2. En ruta [u₀, u₁] × [v₀, v₁] har bågarnas kordor mellan ändpunkterna. Varje punkt på bågen ligger högst eP = |B|·(u₁ − u₀)²/4 från sin korda (andragradskurvans största avvikelse), och likadant eQ för Q.
  3. **Undre gräns:** avståndet mellan de två kordsträckorna (exakt sträcka mot sträcka i 3D, också parallella sträckor) minus eP minus eQ. Det verkliga minsta avståndet i rutan kan inte vara mindre.
  4. **Övre gräns:** bågarnas avstånd i punkterna som svarar mot kordornas närmaste punkter. Det minsta värdet hittills är `best`.
  5. En ruta vars undre gräns är ≥ best − tolerans kastas. Annars delas den på mitten längs den båge vars korda är längst, och båda halvorna prövas.
  6. När inga rutor finns kvar ligger det verkliga minsta avståndet i [best − tolerans, best]. Svaret är `best` med u och v.
- **Toleransen** är `kExactToleranceM` = 1·10⁻⁶ m (0,001 mm). Felet är alltid uppåt och högst toleransen. Avvikelsen från bågen minskar med kvadraten på rutans storlek, så det behövs några tiotal rutor per bågpar.
- Ett tak på 100 000 rutor per bågpar ger ett Error ("Det minsta avståndet gick inte att bestämma.") i stället för en hängning. Det ska aldrig nås.
- **Resten är som arket:** paren, lovart och lä (S10), Case 1 och 2, stadierna, delledarna och tabellen. Bara mätningen per bågpar byts.
- **Tester** (12.3):
  1. Två parallella raka bågar på avståndet d ger d på 1·10⁻¹².
  2. Två snedställda raka sträckor med känd närmaste punkt mitt mellan rutnätets punkter ger det analytiska avståndet på 1·10⁻⁹. 20 punkter ger mer.
  3. En parabel med nedhänget s mot en vågrät rak linje under den, parallell med kordan, ger det analytiska avståndet vid u = 0,5 på 1·10⁻⁶. 20 punkter har ingen punkt där och ger mer.
  4. Minsta avståndet i en bågs ände (u = 0 eller 1).
  5. 200 slumpade bågpar med fast frö: svaret ligger inom 2·10⁻⁶ m från en oberoende referens (tät sampling 1001 × 1001 följd av Newton på den bästa rutan) och är aldrig större än minimum av 20 × 20 punkter.
  6. Toleransen 1·10⁻³ och 1·10⁻⁹ ger svar som skiljer högst 1·10⁻³.

---

## 8. Aktualitet och omräkning

Beslut 13: inget resultat sparas, omräkning med signatur, och Beräkna räknar alla direkt.

### 8.1 Hur programmet vet att resultatet är aktuellt

- **Indata per spann:**
  - För varje spann som är med bygger `clashcalc::planSpans` hela indatat (`SpanInput`) ur projektets data. Det omfattar linornas lastfallstabeller, som räknas med `linecalc::calculateClashLine` för spannets linhöjd.
  - Det tar under en millisekund per spann och görs i UI-tråden.
- **Signaturen** (`clashcalc::signatureOf`) är indatat i kanonisk text: varje tal med `std::to_chars` (kortaste exakta form), läget, alla flaggor och texter. Två lika signaturer betyder exakt samma beräkning.
- **Resultaten** sparas i minnet i en tabell från signatur till svar (`clashCache_`). Ett spann visar ett svar bara när dess nuvarande signatur finns i tabellen, så det som visas är alltid aktuellt.
- **Ett spann vars signatur saknas** visar "Räknar…" medan arbetstråden räknar, eller "Inte beräknat" när fliken inte är framme.
- **Jämfört med `auto_calc`:**
  - De automatiska beräkningarna lagrar sitt indata (stolparna) och håller det lika med stolptabellen i samma transaktion (`syncAutoCalcs`). Resultatet räknas vid läsningen.
  - Sammanslagningen behöver ingen synkning: dess indata byggs vid varje läsning ur stolptabellerna, Linhöjder och Dokumentation. Bara per stolpe-värdena lagras, och de följer raderna med `pruneClashPoles`, som linhöjderna.
  - Resultatet lagras inte, precis som normalspannets och linberäkningens.

### 8.2 När spannen räknas om

- **`refreshClash()`** bygger listan, stolparnas status, spannen och signaturerna och uppdaterar fliken. Det körs:
  - sist i `refreshAutomatic` (Stolptabell före och efter, Kopiera från Stolptabell före…, importen, sträckorna och läget);
  - efter varje sparad cell i Dokumentation och efter Uppdatera från linregistret, eftersom linor, uppspänning, normalspann, max temp och konfigurationen kan ha ändrats;
  - efter att Normalspann- och Linberäkningsfönstren sparat, eftersom aₙ kan ha ändrats;
  - efter `linBladCommitted`, eftersom linhöjderna och topplinans Av ändrats;
  - efter varje ändring i fliken Sammanslagning;
  - när fliken visas.
- **Arbetstråden:**
  - När fliken är framme startar `refreshClash` beräkningen av de spann vars signatur saknas i `clashWorker_` (`glaze::threads::Worker`).
  - Svaret läggs in på sin signatur. Har indatat ändrats under tiden gäller svaret fortfarande sin signatur och används när den kommer tillbaka.
  - När fliken inte är framme markeras bara spannen. De räknas när fliken visas, så att en ändring i en stor tabell aldrig räknar i onödan.
- **Beräkna** tömmer `clashCache_` för spannen i listan och räknar alla spann som är med direkt. När allt är klart visar statusraden svaret i grönt eller rött (9.6).
- **Tiden:**
  - Läget Excel: ett spann är cirka 8 miljoner punktavstånd (Case 1 och 2, stadier, vind, delledare och 20 × 20 punkter), cirka 50 ms.
  - Läget Ny ersätter 400 punktavstånd per bågpar med några tiotal rutor, och tiden blir ungefär densamma.
  - Tio spann tar under en sekund i arbetstråden.

---

## 9. Fönstret

### 9.1 Fliken

- **Placering:** `smslSida` adopteras sist, efter `lcSida`, och heter "Sammanslagning". `showPoleTab` använder `flikar.pageIndex(...)`, så inga index flyttas.
- **3-filsmetoden:** allt står i `main_window.h` (regionen), `main_window.glazeui` och `main_window.cpp`.
  - Designraden står kvar, och fliken går att förhandsgranska med glaze-render.
  - Layouten står bara i `.glazeui` och logiken bara i `.cpp`.

### 9.2 Skiss

```
+--------------------------------------------------------------------------------------------------+
| Sammanslagning efter ombyggnad   [Beräkna]  (o) Ny ( ) Excel (i)   Aktuell: 3 spann räknade ...    |
| smslInfo: Avstånd fas–fas och fas–topp per spann enligt Sammanslagning.xlsm ...                    |
| +- Gemensamt ------------------------------------------------------------------------------------+ |
| | Spänningsnivå [420 kV v]  Erf. avstånd fas–fas 2,94 m, fas–topp 2,52 m (k · Uk)                | |
| | Topplinehållare, längd [0,1  ] m  vikt [1   ] kg   (gäller hängstolpar)                        | |
| | Faskonfiguration Triplex (Dokumentation)  Horisontellt [0,39 ] m  Vertikalt [0,45 ] m           | |
| | [ ] Hängkedja antas ha samma utslag som linan (raklinjestolpar, brytvinkel 0)                  | |
| | Faslina 593 mm² FeAl CURLEW · aₙ 343,1 m · σ₀ 50 MPa · max temp 50 °C · Topplina …              | |
| +------------------------------------------------------------------------------------------------+ |
| +- Stolpar (förändrade ±2) -------+ +- Stolpe ST0379 --------------------------------------------+ |
| | Stolpnr | Kedja | Typ | Status  | | Geometri (m, relativt FAS2)       Indata                    | |
| | ST0377  | Häng  | B2  | Ifylld  | |  FAS1  X [-12   ] Z [0    ]       Stolptyp [B2  ] SvK [B2 v] | |
| | ST0378  | Häng  | B2  | Ifylld  | |  FAS3  X [12    ] Z [0    ]       (o) Häng ( ) Spänn       | |
| | ST0379  | Häng  |     | Saknar …| |  TOPP1 X [-6,3  ] Z [3,81 ]       Tillsatsvikt [0   ] kg   | |
| | ST0380  |       |     | Tom     | |  TOPP2 X [6,3   ] Z [3,81 ]       Topplinans Av [    ] m   | |
| |                                 | |  Isolatorkedja  [x] Samma för alla faser                    | |
| |                                 | |         FAS1    FAS2    FAS3                               | |
| |                                 | |  Längd  [4,2 ]  [4,2 ]  [4,2 ] m                            | |
| |                                 | |  Vikt   [400 ]  [400 ]  [400 ] kg                           | |
| |                                 | |  Ur Stolptabell efter: N … E … Z FAS2 … Ah … Av … β …       | |
| +---------------------------------+ +-----------------------------------------------------------+ |
| +- Spann ------------------------------------------------------------------------ [Visa spannet…] + |
| | Spann         | Längd  | Fas–fas | Krav | Fas–topp | Krav | Resultat     | Anmärkning           | |
| | ST0377–ST0378 | 300,12 | 6,21    | 2,94 | 5,02     | 2,52 | Godkänd      |                      | |
| | ST0378–ST0379 |        |         |      |          |      | Inte med: ST0379 är inte ifylld    | |
| | ST0379–ST0380 |        |         |      |          |      | Inte med: ST0379 och ST0380 …      | |
| +-------------------------------------------------------------------------------------------------+ |
+--------------------------------------------------------------------------------------------------+
```

- Den övre delen (rubriken och Gemensamt) är dockad Top och spannlistan Bottom (cirka 200 px).
- Stolplistan är dockad Left (cirka 320 px), och stolpformuläret fyller resten i en rullande panel.

### 9.3 Listan med stolpar (`smslStolpLista`, `ListView`)

- **Raderna:** en per post i `clashcalc::poleList(before, after, poles)`, i tabellens ordning.
- **Kolumnerna:**
  - Stolpnr (`rowLabel`);
  - Kedja ("Häng" eller "Spänn", tomt för en tom stolpe);
  - Stolptyp;
  - Status: "Ifylld" (grön), "Saknar …" (orange) eller "Tom" (grå), med texterna i 9.8.1. Tooltipen listar allt som saknas.
- **Ingen ändrad stolpe:** listan är tom, och formuläret och spannlistan döljs. `smslInfo` visar texten i 9.8.
- **Valet:**
  - Ett val visar stolpens formulär.
  - Valet följer radens id när listan byggs om. Finns raden inte längre väljs den första.
- **Stolpar som lämnar eller kommer in i listan:** de sparade värdena står kvar på radens id. En stolpe som kommer tillbaka visar dem igen. En stolpe som aldrig haft värden visar tomt formulär med Häng förvalt.

### 9.4 Stolpformuläret (`smslStolpGrp`)

- **Rubriken** är "Stolpe {Stolpnr}".
- **Geometri (m, relativt FAS2):** åtta `TextInput` i två kolumner (X, Z) för FAS1, FAS3, TOPP1 och TOPP2.
  - Talen visas som de skrevs, med decimalkomma (`tabletext::formatDecimalText`).
  - X och Z får vara negativa. TOPP1 eller TOPP2 med både X och Z tomma betyder ingen sådan topplina vid stolpen.
- **Indata:**
  - Stolptyp (`TextInput`, fri text) och rullistan "Hämta geometri (SvK)" med de 24 typerna (3.2.1). Ett val skriver de åtta geometrivärdena och stolptypen i en skrivning.
  - Häng och Spänn (`Radio`).
  - Tillsatsvikt (kg). Tom betyder 0.
  - **Topplinans Av (m)**, samma värde som i fliken Linhöjder (`line_height_pole`, `projectdb::setTopAv`). Används bara i läget Ny. Tooltipen säger det (K28).
- **Isolatorkedja:**
  - Kryssrutan "Samma för alla faser" och en rad Längd (m) och en rad Vikt (kg) med tre fält för FAS1, FAS2 och FAS3.
  - Kryssrutan är ikryssad när de tre längderna och de tre vikterna är lika, också tomma.
  - Ikryssad är FAS2- och FAS3-fälten låsta och visar FAS1:s värden, och en ändring i FAS1 skriver alla tre.
  - Avkryssad går alla sex att ändra. Kryssas rutan i igen skrivs FAS1:s värden till FAS2 och FAS3.
  - Vid Spänn är kedjans fält och tillsatsvikten låsta med tooltipen i 9.8.
- **Ur Stolptabell efter** (`smslEfterLbl`, skrivskyddat): Koordinat N, E och Z FAS2, Ah, Av Fas1/Fas2/Fas3 och Brytvinkel med enheten, som tabellen visar dem. Det som saknas står som "–".
- **Sparningen:**
  - Varje fält sparar vid `onCommit` med `clashcalc::acceptValue` och `projectdb::setClashPole` (topplinans Av med `lineheight::acceptAv` och `setTopAv`). Därefter körs `refreshClash`.
  - Ogiltig text ger statusradens text (9.8), och fältet får tillbaka det sparade värdet.
- **Tangenterna:** Tab går i läsordning.

#### 9.4.1 Ifylld stolpe och spann som är med (regeln, `clashcalc::poleStatus` och `planSpans`)

- **En stolpe är ifylld** när dess sparade post uppfyller allt detta:
  1. FAS1 X, FAS1 Z, FAS3 X och FAS3 Z är ifyllda.
  2. TOPP1 har antingen både X och Z eller ingetdera, och likadant TOPP2.
  3. Vid Häng är kedjans längd och vikt ifyllda för FAS1, FAS2 och FAS3, alltså sex tal. Med "Samma för alla faser" räcker FAS1, eftersom den skriver alla tre.
  4. Vid Spänn krävs ingen kedja.
- **Inte nödvändigt:** stolptyp, tillsatsvikt (tom = 0) och topplinans Av.
- **En stolpe är tom** när posten saknas eller är tom (`isEmptyPole`: Häng, ingen stolptyp och inga tal). Annars, om den inte är ifylld, **saknar** den något, och listan säger vad.
- **Ett spann är med** när båda stolparna är ifyllda.
- **Ett spann är inte med** när någon av dem är tom eller saknar något. Det är inget fel. Spannlistan visar "Inte med: {stolpe} är inte ifylld." (eller båda stolparna) i grått, och tooltipen säger vad som saknas.
- **Ett spann som är med kan inte räknas** när något utanför formuläret saknas: spänningsnivån, Dokumentation, Stolptabell efter, topplinan på bara ena stolpen och så vidare (9.8.3). Det visas i orange med orsaken.
- **Ett spann som räknas** visar Godkänd eller Inte godkänd. Användes ett förval (linhöjd 25,0 m, Av Fas2 för topplinan) står det i Anmärkning.

### 9.5 Gemensamt (`smslGemGrp`)

- **Spänningsnivå** (`Dropdown`): "72,5 kV", "145 kV", "170 kV", "245 kV" och "420 kV", tom tills ett val görs.
  - Bredvid står "Erf. avstånd fas–fas 2,94 m, fas–topp 2,52 m (k · Uk)" med två decimaler, eller "–" utan val.
- **Topplinehållare, längd (m) och vikt (kg),** med texten "Gäller hängstolpar".
- **Faskonfiguration:**
  - "Faskonfiguration: Triplex (ur Dokumentation)" som text.
  - Fälten Horisontellt avstånd, kedjecentrum till linhållare (m), och Vertikalt avstånd, nedre lina till övre lina (m).
  - Tomt fält visar arkets förval som platshållare (`setPlaceholder`): duplex 0,225 och "–", triplex 0,3 och 0,52.
  - Vid Singel är båda låsta. Vid Duplex är det vertikala låst, eftersom arket har "-".
- **Kryssrutan** "Hängkedja antas ha samma utslag som linan (raklinjestolpar)".
- **Linorna** (`smslLinorLbl`): faslinan, topplina vänster (TOPP1) och topplina höger (TOPP2, eller "som vänster") med aₙ, σ₀ och max temp, eller vad som saknas i Dokumentation.
- **Sparningen:** allt sparas direkt med `setClashSettings` och följs av `refreshClash`.

### 9.6 Spannen och Beräkna

- **Spannlistan** (`smslSpannLista`, `ListView`): en rad per spann mellan grannrader i listan, också de som inte är med. Kolumnerna:
  - Spann ("ST0378–ST0379", U+2013);
  - Längd (m, två decimaler);
  - Fas–fas (m, två decimaler);
  - Krav;
  - Fas–topp, eller "–" utan topplina;
  - Krav;
  - Resultat;
  - Anmärkning.
- **Resultatet:**
  - "Godkänd" (grön text) eller "Inte godkänd" (röd text);
  - "Inte med: …" (grå) eller "Kan inte räknas: …" (orange), med orsaken;
  - "Räknar…" eller "Inte beräknat".
- **Anmärkningen** listar förvalen som användes (9.8.4), kort i cellen och hel i tooltipen.
- **Tooltipen på en rad:** minsta avstånden med full precision, lastfallen, fallet, vinden, stadierna och läget.
- **Detaljerna:** dubbelklick eller "Visa spannet…" öppnar `ClashSpanDialog` för ett beräknat spann.
- **Statusraden** (`smslStatus`):
  - "Aktuell: 3 spann räknade, 3 godkända · 2 inte med" i grönt;
  - "Aktuell: 3 spann räknade, 2 godkända, 1 inte godkänt · 2 inte med · 1 kan inte räknas" i rött;
  - "Räknar 2 av 3 spann…";
  - "Inga spann är med. Fyll i stolparna i listan." i grått.
- **Beräkna:** räknar alla spann som är med direkt (8.2). Medan arbetstråden räknar är knappen släckt.

### 9.7 Detaljfönstret `ClashSpanDialog` (`src/windows/clash_span_dialog.*`)

- **Modal dialog med 3-filsmetoden.** Den har bara knappen Stäng (accept och avbryt) och läser inget ur projektet.
- **Före `run(owner)`:** `setSpan(const kalkyl::clashcalc::PlannedSpan&, const kalkyl::clashcalc::SpanCalculation&)`.
- **Innehållet:**
  - rubriken "Spann ST0378–ST0379" och läget;
  - indatat i korthet: spannlängden, höjdskillnaden, linorna med aₙ, σ₀, mall och linhöjd, bäringarna, kraven, konstanterna (K17), kedjans vindbredd i läget Ny, toleransen i läget Ny och anmärkningarna;
  - två tabeller (`ListView`), Vänster vind (→) och Höger vind (←), med paret och FALL 1–8.
    - Rubrikerna har tre rader, till exempel "FALL 1", "topp Ei 1,0" och "fas Ei 0,7".
    - Cellerna har en decimal, Case 2 efter " | " och "–" för det som inte räknas.
  - sammanfattningen för fas–topp och fas–fas: minsta avståndet med tre decimaler, lastfallen, "(Case n)", kravet och OK eller EJ OK;
  - informationstexten: i läget Excel arkets text om de 20 punkterna (Z3), och i läget Ny "Minsta avståndet är exakt mellan linbågarna, inom 0,001 mm."

### 9.8 Texterna (ordagrant)

**Rubriker och fält:**

- Flikens rubrik: "Sammanslagning efter ombyggnad".
- `smslInfo`: "Avstånd fas–fas och fas–topp per spann enligt Sammanslagning.xlsm (SS-EN 50341-2-18, 5.8/SE.3). Stolparna är de förändrade ±2 i Stolptabell efter. Ett spann räknas när båda stolparna är ifyllda. Geometrin anges i meter relativt FAS2:s kedjeinfästning, X åt höger i tabellens riktning och Z uppåt."
- Utan ändrade stolpar: "Inga stolpar i Stolptabell efter är ändrade. Sammanslagningen räknar spannen kring de ändrade stolparna."
- Grupperna: "Gemensamt", "Stolpar (förändrade ±2)", "Stolpe {Stolpnr}", "Geometri (m, relativt FAS2)", "Indata", "Isolatorkedja" och "Spann".
- Fälten: "FAS1 kedjeinfästning", "FAS3 kedjeinfästning", "TOPP1 infästning", "TOPP2 infästning", "Stolptyp (valfritt)", "Hämta geometri (SvK)", "Häng", "Spänn", "Tillsatsvikt (kg)", "Topplinans Av (m)", "Samma för alla faser", "Längd (m)" och "Vikt (kg)".

**Tooltips:**

- X: "Avstånd från FAS2 längs bisektrisen i meter. Plus åt höger i Stolptabell efters riktning."
- Z: "Höjd över FAS2:s kedjeinfästning i meter."
- TOPP1: "Hör till Topplina vänster i Dokumentation." TOPP2: "Hör till Topplina höger i Dokumentation, eller vänster när de är samma."
- Topplinans Av: "Viktspannet för topplinan. Samma värde som i fliken Linhöjder. Används bara i läget Ny; läget Excel använder Av Fas2 som arket."
- Kedjan vid Spänn: "Spännkedja: linan fäster i kedjeinfästningen. Kedjans längd och vikt, Ah, Av och brytvinkeln används inte."
- i-knappen: "Avstegen från Excel-arket".
- Lägena: "Ny rättar felen i Excel-arket, räknar vind på isolatorkedjan och mäter det exakta minsta avståndet. Excel räknar som arket."

#### 9.8.1 Stolpens status (listan)

- "Ifylld"
- "Tom"
- "Saknar {fält}, {fält} och {fält}", där fälten heter "FAS1 X", "FAS1 Z", "FAS3 X", "FAS3 Z", "TOPP1 X", "TOPP1 Z", "TOPP2 X", "TOPP2 Z", "kedjans längd FAS{n}" och "kedjans vikt FAS{n}".

#### 9.8.2 Spann som inte är med

- "Inte med: {stolpe} är inte ifylld."
- "Inte med: {stolpe} och {stolpe} är inte ifyllda."

#### 9.8.3 Spann som är med men inte kan räknas

Texterna kommer i den här ordningen, och den första visas i cellen. Alla står i tooltipen.

1. "Välj spänningsnivå."
2. "{text ur Dokumentation}" (upplösningens Missing-texter för faslinan och topplinorna).
3. "Konfiguration i Dokumentation ska vara Singel, Duplex eller Triplex."
4. "{stolpe}: Koordinat N eller E saknas i Stolptabell efter."
5. "{stolpe}: Koordinat Z FAS2 saknas i Stolptabell efter."
6. "{stolpe} och {stolpe} har samma koordinater."
7. "TOPP1 är ifylld på {stolpe} men inte på {stolpe}." (och TOPP2)
8. "TOPP1 är ifylld, men Topplina vänster saknas i Dokumentation." (och "TOPP2 är ifylld, men topplinan saknas i Dokumentation.")
9. "{stolpe}: Brytvinkel saknas (första eller sista stolpen, eller en granne utan koordinater)." (bara häng)
10. "{stolpe}: Ah saknas i Stolptabell efter." / "{stolpe}: Av Fas{n} saknas i Stolptabell efter." (bara häng)
11. "Ange topplinehållarens längd och vikt." (häng och topplina)
12. "{texten ur linberäkningen}" (Error ur `calculateClashLine`, till exempel ingen rot)
13. "Det minsta avståndet gick inte att bestämma." (taket i 7.7)

#### 9.8.4 Anmärkningar för ett spann som räknas

- "Linhöjd för mittfasen saknas i fliken Linhöjder. Förvalet 25,0 m används." Kort: "Linhöjd fas 25,0 m (förval)".
- "Linhöjd för topplinan saknas i fliken Linhöjder. Förvalet 25,0 m används." Kort: "Linhöjd topp 25,0 m (förval)".
- Bara läget Ny: "Topplinans Av saknas för {stolpe}. Av Fas2 används." Kort: "Av topp = Av Fas2 ({stolpe})".

#### 9.8.5 Statusraden

- Ogiltigt tal: "Talet är ogiltigt och sparades inte."
- Negativ längd eller vikt: "Kedjans längd och vikt kan inte vara negativa."
- En försvunnen rad (`NotFound`): "Raden finns inte längre i Stolptabell efter."

### 9.9 Skrivskyddat projekt

Fälten är skrivskyddade (`setReadOnly`), rullistorna, radioknapparna och kryssrutorna är släckta och lägesknapparna låsta. Beräkna, listan, spannen och detaljfönstret fungerar.

### 9.10 Förhandsgranskningen

- glaze-render på `main_window.h` ger exit 0.
- En kopia med `flikar.setSelectedIndex(6);` i scratchpad visar fliken med grupperna, listorna och formuläret.
- `clash_span_dialog.h` förhandsgranskas också.

---

## 10. Lagring och migrering

### 10.1 Steg 10 (`dev::kStep10` sist i `libs/projectdb/dev_migration.h`)

```sql
-- Sammanslagningens gemensamma indata: en rad (id = 1). Talen är kanonisk decimaltext och NULL när
-- de inte är ifyllda. Saknas raden gäller förvalen: läget Ny, ingen spänningsnivå, tomma fält och
-- kryssrutan av.
CREATE TABLE IF NOT EXISTS clash_settings (
    id         INTEGER PRIMARY KEY CHECK (id = 1),
    mode       TEXT    NOT NULL DEFAULT 'new' CHECK (mode IN ('excel', 'new')),
    voltage_kv TEXT    CHECK (voltage_kv IS NULL OR voltage_kv IN ('72.5', '145', '170', '245', '420')),
    holder_m   TEXT,
    holder_kg  TEXT,
    bundle_h_m TEXT,
    bundle_v_m TEXT,
    same_swing INTEGER NOT NULL DEFAULT 0 CHECK (same_swing IN (0, 1))
);
-- Sammanslagningens indata per rad i Stolptabell efter (pole_after.row_id), skrivna av användaren.
-- Geometrin är meter relativt FAS2, kedjan per fas. Talen är kanonisk decimaltext, NULL = tomt.
-- En rad tas bort i samma transaktion som raden i efter tas bort eller töms (pruneClashPoles), och
-- Kopiera från Stolptabell före… tömmer tabellen. Topplinans Av ligger i line_height_pole.
CREATE TABLE IF NOT EXISTS clash_pole (
    row_id    INTEGER PRIMARY KEY CHECK (row_id > 0),
    chain     TEXT    NOT NULL DEFAULT 'suspension' CHECK (chain IN ('suspension', 'tension')),
    pole_type TEXT    NOT NULL DEFAULT '',
    fas1_x    TEXT, fas1_z    TEXT, fas3_x    TEXT, fas3_z    TEXT,
    top1_x    TEXT, top1_z    TEXT, top2_x    TEXT, top2_z    TEXT,
    extra_kg  TEXT,
    chain1_m  TEXT, chain2_m  TEXT, chain3_m  TEXT,
    chain1_kg TEXT, chain2_kg TEXT, chain3_kg TEXT
);
```

- `kSchemaVersion` = 10. Schemat får 21 tabeller: `kExpectedTablesSql` och `kExpectedTableCount` (21) i `project_db.cpp`.
- Steg 1–9 ändras aldrig.
- Steg 10 är okommitterat tills användaren committar och kan ändras fritt fram till dess. Har användaren redan öppnat projekt med det efter handtestet utökas det inte: en senare ändring blir steg 11.
- Migreringen lägger bara till två tomma tabeller. Inget befintligt data rörs, och ingen synkning körs.

### 10.2 Skrivningarna och städningen

- **`setClashSettings`** skriver hela raden (`INSERT OR REPLACE`, id = 1) och kontrollerar talen (`clashcalc::acceptValue` med fältets regel) och spänningsnivån.
- **`setClashPole`** skriver hela posten för en rad.
  - En post med Häng, ingen stolptyp och bara tomma tal tas bort.
  - `NotFound` när raden inte finns i efter eller är helt tom.
  - `Invalid` för id ≤ 0 och för ogiltiga tal.
- **Topplinans Av** skrivs med den befintliga `setTopAv`, samma som fliken Linhöjder.
- **`pruneClashPoles`** (intern, sist i `setPoles(After)` efter `pruneLineHeights`): `clashcalc::keptPoles(stored, rowsEfter)` behåller poster vars rad finns och inte är helt tom, och resten tas bort.
- **`copyBeforeToAfter`** tömmer `clash_pole`, eftersom raderna i efter blir nya med id = position + 1. `clash_settings` står kvar.
- **Orörda:** `setPolesBefore`, `importPolesBefore`, `setAutoSettings`, Dokumentation och linhöjderna rör aldrig `clash_*`.
- **Regel** (läggs i `libs/projectdb/CLAUDE.md`): en ny skrivning av `pole_after` kör både `pruneLineHeights` och `pruneClashPoles`, och en skrivning som byter ut alla rader tömmer båda.

### 10.3 Vad som händer med de sparade värdena

| Händelse | Per stolpe-värdena | Spannen |
|---|---|---|
| Stolpen lämnar listan (inte längre ändrad) | Står kvar på radens id, syns inte | Räknas inte |
| Stolpen kommer in i listan | Visas igen, eller tomt med Häng | Med när båda stolparna är ifyllda |
| Raden raderas i efter | Tas bort (`pruneClashPoles`), också topplinans Av (`pruneLineHeights`) | Grannarna bildar ett nytt spann |
| Raden töms helt | Tas bort, som linhöjderna | Som ovan |
| Nytt Stolpnr på raden | Inget ändras | Etiketten följer |
| En rad infogas mellan två | Grannarnas värden står kvar, eftersom de hör till stolpen | Ett spann blir två. Den nya stolpen är tom, så de nya spannen är inte med förrän den fylls i |
| Inklistring eller Delete i enskilda celler | Står kvar | Räknas om |
| Klipp ut en hel rad och klistra in på en annan | Följer inte med: den tömda raden tas bort, och den nya raden är tom | |
| Kopiera från Stolptabell före… | Alla tas bort, och frågan säger det | |
| Import till Stolptabell före | Inget ändras, men listan kan ändras genom jämförelsen | |

Frågan i Kopiera från Stolptabell före… får tillägget "Sammanslagningens indata per stolpe tas bort." när `clash_pole` har rader, efter meningen om linhöjderna.

### 10.4 Migreringstestet

- **`testMigrateFromStep9`** bygger en fil med steg 1–9 och user_version 9: tre rader i `pole_after` med `row_id` 1–3 och `coord_z_fas2` på en, ett spann i `line_height_span` och en topplinans Av.
- Det kontrollerar efter öppningen:
  - user_version 10 och 21 tabeller;
  - tomma `clash_settings` och `clash_pole`, och att `clashSettings` ger förvalen;
  - att alla rader, id, Koordinat Z FAS2 och linhöjder är oförändrade;
  - att en `setClashSettings` och en `setClashPole` finns kvar efter publicering och omöppning.
- Alla befintliga migreringstest räknar 21 tabeller (`kTwentyOneTablesSql` ersätter `kNineteenTablesSql`).

---

## 11. API (bindande)

### 11.1 `libs/lineCalc` (paket 1)

**`staged_calc.h` (ny):** motorn ur `Calculator`.

```cpp
#pragma once
#include <cstddef>
#include <optional>
#include <vector>

#include "lineCalc/line_calc.h"

namespace kalkyl::linecalc {

// En last i ett stadium: temperaturen och tilläggslasterna, färdigräknade av anroparen
// (Linberäkningens laster eller sammanslagningens).
struct StageLoad {
    double tempC = 0;
    double iceNPerM = 0;    // I
    double windNPerM = 0;   // Qwc
};

// Motorn i arket Linberäkning (planen 2026-11-25_Linberakning avsnitt 3): Ei-stadiet med Eiv,
// transponeringen och Ep-stadiet för en lina, i mode med ModeRules (D1, D4-D6, D10). ei och ep räknas
// i listornas ordning. I läget Excel räknas D1 och D4 på listorna som de är: D4:s tomma lastfall är
// platsen efter den sista i ei (0 °C, ingen tilläggslast).
struct StagedInput {
    CalcMode mode = CalcMode::New;
    conductor::Conductor conductor;
    double normalSpanM = 0;
    double tensionMpa = 0;                 // sigma0 vid refTempC utan tilläggslast
    double refTempC = 0;
    double pi = 3.1416;                    // bara läget Excel (D10)
    double maxUtilizationPercent = 55;
    std::vector<StageLoad> ei;
    std::size_t transpositionIndex = 0;    // plats i ei
    std::vector<StageLoad> ep;
};

// Svaret: ett LoadCaseResult per last (id = plats + 1, stage satt; heightM, pressureNPerM2 och
// iceEquivalentMm tomma) och transponeringens mellanvärden.
struct StagedResult {
    std::vector<LoadCaseResult> ei;
    std::vector<LoadCaseResult> ep;
    double k1 = 0;
    double unloadedTranspositionStressMpa = 0;
    int transpositionEivIndex = -1;        // platsen i ei som gav E4; -1 = Ei eller D4
    double transpositionModulusMpa = 0;
    double transpositionStressMpa = 0;
    double epReferenceStressMpa = 0;
    double epReferenceTempC = 0;
};

// Upplysningarnas caseId: 0 för hela beräkningen, plats + 1 i ei, och ei.size() + plats + 1 i ep.
struct StagedCalculation {
    std::optional<StagedResult> result;
    std::vector<LineIssue> issues;
};

// Räknar motorn. Ren och kastar inte. calculateLine är lasterna följda av calculateStaged.
StagedCalculation calculateStaged(const StagedInput& input);

} // namespace kalkyl::linecalc
```

- `calculateLine` skrivs om till Linberäkningens laster följda av `calculateStaged` (7 Ei, transponeringen och 8 Ep).
- Alla befintliga tester (`linecalc`, `load_cases`, `linecalc_facit` med T1 och `linecalc_excel` med E1–E10 och D1–D11) går igenom utan ändring.
- `ModeRules` står kvar som enda stället för Excels grenar.

**`clash_cases.h` (ny):** sammanslagningens lastfall.

```cpp
#pragma once
#include <array>
#include <optional>
#include <string_view>
#include <vector>

#include "conductor/conductor.h"
#include "lineCalc/line_calc.h"

namespace kalkyl::linecalc {

inline constexpr int kClashCaseCount = 23;

// Ett av sammanslagningens lastfall (Modul2 lastfallsamman_160421): namnet, islastfaktorn (L, som
// skalar istjockleken) och vindlastfaktorn (M). Nr 1, 101-G, har lasten i 107-B lagd lodrätt.
struct ClashCase {
    std::string_view name;
    double iceFactor = 0;
    double windFactor = 0;
};
const std::array<ClashCase, kClashCaseCount>& clashCases();

// Indata för en lina i sammanslagningen: arkets J2-J19 och O3-O17 för lina 1 (V och AA för lina 2).
struct ClashLineInput {
    CalcMode mode = CalcMode::New;
    std::optional<conductor::Conductor> conductor;   // J2, J9-J19
    std::optional<double> normalSpanM;               // J3
    std::optional<double> tensionMpa;                // J4
    double refTempC = 0;                             // J5
    double stakingTempC = 50;                        // J6, Excel avrundar till heltal (E3)
    double lineHeightM = 25;                         // O3
    double normalWindNPerM2 = 500;                   // O4
    double refHeightM = 25;                          // O5
    double pressureGradientNPerM3 = 6;               // O6
    double maxUtilizationPercent = 55;               // O7
    double iceThicknessMm = 18;                      // O9
    double iceDensityKgM3 = 917.4;                   // O10
    double pi = 3.1416;                              // O11, bara läget Excel
    double gravity = 9.81;                           // O12
    double gustFactor = 1;                           // O13, Gq
    double resonanceFactor = 0.5;                    // O14, Gc
    double minIceNPerM = 20;                         // O15
    double dragFactor = 1;                           // O16, Cc
    int transpositionCase = 1;                       // O17, lastfall 1-23
};

// Svaret: de 23 lastfallen i Ei och Ep (arkets N-T respektive U-AA), mallen vid
// stakningstemperaturen (J7) och vindtrycket q = (O4 + O6·(max(O3, O5) − O5))·Gq·Gc·Cc.
struct ClashLineResult {
    std::array<LoadCaseResult, kClashCaseCount> ei{};
    std::array<LoadCaseResult, kClashCaseCount> ep{};
    double stakingMall = 0;
    double windPressureNPerM2 = 0;
};
struct ClashLineCalculation {
    std::optional<ClashLineResult> result;
    std::vector<LineIssue> issues;
};

// Räknar en lina i sammanslagningen (3.4). Läget Excel räknar som makrot: 48 lastfall i Ei och Ep
// (de 23, stakningstemperaturen som nr 24 och 24 tomma vid 0 °C), stakningstemperaturen avrundad
// till heltal och π ur input. Läget Ny: de 23 och stakningsfallet, exakt π, D1-D6 rättade.
ClashLineCalculation calculateClashLine(const ClashLineInput& input);

} // namespace kalkyl::linecalc
```

### 11.2 `libs/clashCalc` (nytt bibliotek `kalkyl_clashcalc`, namnrymden `kalkyl::clashcalc`, paket 2)

**Beroenden:**

- `lineCalc`, `lineHeight` och `poleTable` (PUBLIC, eftersom headrarna använder deras typer);
- `poleView`, `autoMode` och `tableText` (PRIVATE).

**Filerna:**

- `clash_calc.h/.cpp`: beräkningen och `ClashRules`;
- `clash_parts.h`: delarna som testerna når (bäringen, utslaget, bågarna och avståndet);
- `clash_distance.cpp`: `arcDistance` och sträcka mot sträcka;
- `clash_input.h/.cpp`: listan, stolparnas status, spannen, de sparade typerna och signaturen;
- `svk_geometry.h/.cpp`: SvK-tabellen.

**`clash_calc.h`:**

```cpp
#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>

#include "lineCalc/line_calc.h"

namespace kalkyl::clashcalc {

using linecalc::CalcMode;

inline constexpr int kCaseCount = 23;                 // lastfall per stadium
inline constexpr int kPointCount = 20;                // punkter per lina och spann i läget Excel
inline constexpr double kChainWindWidthM = 0.32;      // kedjans bredd för vindlasten i läget Ny (7.6)
inline constexpr double kExactToleranceM = 1e-6;      // toleransen för det exakta avståndet i läget Ny (7.7)
inline constexpr double kDefaultLineHeightM = 25.0;   // linhöjden när Linhöjder saknar värdet

enum class Chain { Suspension, Tension };                 // Häng, Spänn
enum class Bundle { Simplex, Duplex, Triplex };           // Dokumentationens Singel, Duplex, Triplex
enum class Wire { Phase1, Phase2, Phase3, Top1, Top2 };   // arkets linaID 1-5
enum class Wind { Left, Right };                          // Left = "Vänster vind (→)", TECKEN +1
enum class Stage { Ei, Ep };

// Ett läge relativt FAS2:s kedjeinfästning: x längs bisektrisen, plus åt höger i tabellens
// riktning, och z uppåt, i meter.
struct Offset {
    double xM = 0;
    double zM = 0;
    bool operator==(const Offset&) const = default;
};

// En stolpe i spannet, med allt som beräkningen läser.
struct PoleInput {
    std::string label;                  // Stolpnr som det står, eller "rad n"
    double northM = 0;                  // Koordinat N (FAS2)
    double eastM = 0;                   // Koordinat E (FAS2)
    double zFas2M = 0;                  // Koordinat Z FAS2
    double bisectorGon = 0;             // bisektrisens bäring, gon, 0 = norr, medurs
    double breakAngleGon = 0;           // Brytvinkel, plus = höger
    double ahM = 0;
    std::array<double, 3> avM{};        // Av Fas1-3, viktspannet vid max temp
    double topAvM = 0;                  // av för topplinorna: Excel Av Fas2, Ny topplinans Av eller Av Fas2
    Chain chain = Chain::Suspension;
    std::array<double, 3> chainLengthM{};
    std::array<double, 3> chainWeightKg{};
    double extraWeightKg = 0;           // tillsatsvikt, bara faserna
    Offset phase1;
    Offset phase3;
    std::optional<Offset> top1;
    std::optional<Offset> top2;
};

// Det beräkningen läser ur linberäkningen för ett lastfall.
struct CaseLoad {
    double iceNPerM = 0;     // I
    double windNPerM = 0;    // QWc
    double windFactor = 0;   // M, lastfallets vindlastfaktor
    double sagM = 0;         // b, nedhäng vertikal projektion vid aₙ
    double forceN = 0;       // F
    double mall = 0;
};

// En linas lastfallstabell i Ei och Ep, egentyngden, aₙ, mallen vid stakningstemperaturen och
// spannets vindtryck q (för kedjans vindlast i läget Ny).
struct LineLoads {
    double selfWeightNPerM = 0;     // qe
    double normalSpanM = 0;         // aₙ
    double stakingMall = 0;         // J7/V7
    double windPressureNPerM2 = 0;  // q
    std::array<CaseLoad, kCaseCount> ei{};
    std::array<CaseLoad, kCaseCount> ep{};
};

// Det gemensamma indatat.
struct Settings {
    CalcMode mode = CalcMode::New;
    double voltageKv = 0;               // Um
    double topHolderLengthM = 0;        // AD47
    double topHolderWeightKg = 0;       // AD50
    Bundle bundle = Bundle::Simplex;
    double bundleHorizontalM = 0;       // AG51
    double bundleVerticalM = 0;         // AG55
    bool sameSwingAsConductor = false;
    double gravity = 9.81;              // O12
    double pi = 3.1416;                 // O11, bara läget Excel
};

// Ett spann: stolpe 1 är den övre raden i tabellen. top1 (topplina vänster) och top2 (topplina
// höger, eller samma tabell som top1 när höger är Samma) är tomma utan topplina.
struct SpanInput {
    Settings settings;
    PoleInput pole1;
    PoleInput pole2;
    LineLoads phase;
    std::optional<LineLoads> top1;
    std::optional<LineLoads> top2;
};

// Kraven, 0.007 * Um och 0.006 * Um som i arket.
double requiredPhasePhaseM(double voltageKv);
double requiredPhaseTopM(double voltageKv);

// Ett minsta avstånd: värdet, linorna, lastfallens namn för a och b, fallet, vinden, stadierna och
// punkterna (N, E, Z).
struct Closest {
    double distanceM = 0;
    Wire a = Wire::Phase1;
    Wire b = Wire::Phase2;
    std::string caseA;
    std::string caseB;
    int caseNo = 1;
    Wind wind = Wind::Left;
    Stage stageA = Stage::Ei;
    Stage stageB = Stage::Ei;
    std::array<double, 3> pointA{};
    std::array<double, 3> pointB{};
};

// En cell i resultattabellen: Case 1 och, när det räknades, Case 2.
struct TableCell {
    std::optional<double> case1;
    std::optional<double> case2;
};

// En rad i resultattabellen (arkets rad 7-18): paret och cellerna, [vind][FALL 1-8].
struct PairRow {
    Wire a = Wire::Phase1;
    Wire b = Wire::Top1;
    std::array<std::array<TableCell, 8>, 2> cells{};
};

struct SpanResult {
    double spanLengthM = 0;             // vågrätt mellan FAS2:s kedjeinfästningar
    double heightDifferenceM = 0;       // Z FAS2 stolpe 2 − stolpe 1
    std::array<double, 2> bisectorGon{};
    std::vector<PairRow> rows;          // arkets ordning; par med en topplina som saknas utelämnas
    Closest phasePhase;
    std::optional<Closest> phaseTop;    // tom utan topplina
    double requiredPhasePhaseM = 0;
    double requiredPhaseTopM = 0;
    bool phasePhaseOk = false;
    std::optional<bool> phaseTopOk;
    bool ok = false;                    // phasePhaseOk och phaseTopOk när den finns
};

enum class IssueKind { Missing, Error };
struct Issue {
    IssueKind kind = IssueKind::Error;
    std::string message;
};
struct SpanCalculation {
    std::optional<SpanResult> result;
    std::vector<Issue> issues;
};

// Sammanslagningen för ett spann (avsnitt 3.5-3.7) i settings.mode med avstegen och modellerna i 7.
// Ren och kastar inte. Missing och Error ger inget resultat.
SpanCalculation calculateSpan(const SpanInput& input);

// Namnet på lastfall nr 1-23 ("101-G" … "211-D") och linans namn ("FAS1" … "TOPP2").
std::string caseName(int caseNo);
std::string wireName(Wire wire);

} // namespace kalkyl::clashcalc
```

**`clash_parts.h`:** delarna som testerna når. Namnen är bindande, men paketet får lägga till parametrar om testerna i 12.3 täcks.

```cpp
// Bisektrisens bäring vid stolpe 1 och 2 i gon. Ny: θ + 100 − β₁/2 och θ + 100 + β₂/2, normerat till
// [0, 400). Excel: calcBaring (rad 9773-10110) med π = 3,1415, kvadrantgrenarna och arkets omräkning.
std::array<double, 2> bisectorBearings(CalcMode mode, double north1, double east1, double beta1Gon,
                                       double north2, double east2, double beta2Gon);

// Isolatorutslaget (ark 6) för linan wire vid stolpe pole (0 eller 1) i ett lastfall: H, V, kedjans
// kraft, vinkeln i gon, av för lastfallet och kedjans vindlast W (0 i läget Excel, 7.6).
struct Swing {
    double horizontalN = 0;
    double verticalN = 0;
    double chainForceN = 0;
    double angleGon = 0;
    double avM = 0;
    double chainWindN = 0;
};
Swing chainSwing(const SpanInput& in, int pole, Wire wire, Stage stage, int caseNo, Wind wind);

// Linans utsvängning i gon (ark 7 kolumn Q) och punkterna för delledaren sub (0-2) i läget Excel.
double conductorSwingGon(const SpanInput& in, Wire wire, Stage stage, int caseNo);
std::array<std::array<double, 3>, kPointCount> wirePoints(const SpanInput& in, Wire wire, int sub,
                                                          Stage stage, int caseNo, Wind wind);

// En linbåge: P(u) = start + u·chord + u·(1 − u)·bow för u i [0, 1], i N, E, Z relativt origin.
struct Arc {
    std::array<double, 3> start{};
    std::array<double, 3> chord{};
    std::array<double, 3> bow{};
};
Arc wireArc(const SpanInput& in, Wire wire, int sub, Stage stage, int caseNo, Wind wind);

// Minsta avståndet mellan två bågar med gren och gräns (7.7): svaret ligger i [sant, sant + tolerans],
// med parametrarna för de närmaste punkterna. Tomt svar när taket på rutor nås.
struct ArcDistance {
    double distanceM = 0;
    double u = 0;
    double v = 0;
};
std::optional<ArcDistance> arcDistance(const Arc& a, const Arc& b, double toleranceM = kExactToleranceM);

// Minsta avståndet mellan två sträckor i 3D (också parallella), med parametrarna i [0, 1].
ArcDistance segmentDistance(const std::array<double, 3>& p0, const std::array<double, 3>& p1,
                            const std::array<double, 3>& q0, const std::array<double, 3>& q1);
```

**`clash_input.h`:**

```cpp
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "clashCalc/clash_calc.h"
#include "lineCalc/line_calc.h"
#include "lineHeight/line_height.h"
#include "poleTable/pole_table.h"

namespace kalkyl::clashcalc {

// Per stolpe-indatat som det sparas (clash_pole): kanonisk decimaltext, tom = inte ifyllt.
struct StoredPole {
    std::int64_t rowId = 0;
    Chain chain = Chain::Suspension;
    std::string poleType;
    std::string phase1X, phase1Z, phase3X, phase3Z;
    std::string top1X, top1Z, top2X, top2Z;
    std::string extraWeightKg;
    std::array<std::string, 3> chainLengthM;
    std::array<std::string, 3> chainWeightKg;
    bool operator==(const StoredPole&) const = default;
};

// Det gemensamma som det sparas (clash_settings). voltageKv är "72.5", "145", "170", "245", "420" eller tom.
struct StoredSettings {
    CalcMode mode = CalcMode::New;
    std::string voltageKv;
    std::string topHolderLengthM;
    std::string topHolderWeightKg;
    std::string bundleHorizontalM;
    std::string bundleVerticalM;
    bool sameSwingAsConductor = false;
    bool operator==(const StoredSettings&) const = default;
};

// Ett fält med tal i StoredPole eller StoredSettings och dess regel.
enum class Field {
    PhaseX, PhaseZ, TopX, TopZ,                 // får vara negativa
    ExtraWeight, ChainLength, ChainWeight,      // >= 0
    HolderLength, HolderWeight, BundleDistance  // >= 0
};
// tabletext::normalizeDecimal med fältets regel. Tom text ger "". Tomt svar = ogiltigt.
std::optional<std::string> acceptValue(Field field, std::string_view text);

// En tom post: Häng, ingen stolptyp och inga tal. Den sparas inte.
bool isEmptyPole(const StoredPole& pole);

// Stolpens status enligt planen 9.4.1: tom, saknar något (missing i formulärets ordning, med
// fältnamnen i 9.8.1) eller ifylld.
enum class PoleState { Empty, Incomplete, Filled };
struct PoleStatus {
    PoleState state = PoleState::Empty;
    std::vector<std::string> missing;
    bool operator==(const PoleStatus&) const = default;
};
PoleStatus poleStatus(const StoredPole& pole);

// De poster vars rad finns i after och inte är helt tom (projectdb tar bort resten).
std::vector<StoredPole> keptPoles(const std::vector<StoredPole>& stored,
                                  const std::vector<poletable::PoleRow>& after);

// Listan: raderna i changedArea med poleview::kMargin som inte är helt tomma, i tabellens ordning,
// med stolpens status ur poles (en rad utan post är tom).
struct ListPole {
    int row = -1;
    std::int64_t rowId = 0;
    std::string label;
    PoleStatus status;
    bool operator==(const ListPole&) const = default;
};
std::vector<ListPole> poleList(const std::vector<poletable::PoleRow>& before,
                               const std::vector<poletable::PoleRow>& after,
                               const std::vector<StoredPole>& poles);

// Linorna ur Dokumentation, upplösta av projectdb::clashLines. top1 är topplina vänster och top2
// topplina höger (top1 när höger är Samma); båda är tomma utan topplina. missing är upplösningens texter.
struct DocLines {
    std::optional<linecalc::LineInput> phase;
    std::optional<linecalc::LineInput> top1;
    std::optional<linecalc::LineInput> top2;
    std::optional<Bundle> bundle;        // tom när Konfiguration har ett okänt värde
    std::vector<std::string> missing;
};

// Ett spann i listan: raderna, etiketten ("ST0378–ST0379"), läget (med, inte med eller kan inte
// räknas), orsakerna (9.8.2 eller 9.8.3, i ordning), anmärkningarna (9.8.4), indatat när spannet
// kan räknas och signaturen (tom utan indata).
enum class SpanState { Ready, NotIncluded, Blocked };
struct PlannedSpan {
    int row1 = -1;
    int row2 = -1;
    std::int64_t rowId1 = 0;
    std::int64_t rowId2 = 0;
    std::string label;
    SpanState state = SpanState::NotIncluded;
    std::vector<std::string> reasons;
    std::vector<std::string> notes;
    std::optional<SpanInput> input;
    std::string signature;
};

// Spannen mellan grannraderna i listan, med indatat ur stolptabellerna, det sparade, linhöjderna och
// topplinans Av (heights) och linorna. Räknar linornas lastfall med linecalc::calculateClashLine för
// spannets linhöjd (25,0 m när den saknas, med anmärkning).
std::vector<PlannedSpan> planSpans(const std::vector<poletable::PoleRow>& before,
                                   const std::vector<poletable::PoleRow>& after,
                                   const std::vector<StoredPole>& poles,
                                   const StoredSettings& settings,
                                   const lineheight::StoredHeights& heights,
                                   const DocLines& lines);

// Indatat i kanonisk text: varje tal med std::to_chars, läget, flaggorna och texterna.
std::string signatureOf(const SpanInput& input);

} // namespace kalkyl::clashcalc
```

**`svk_geometry.h`:**

```cpp
namespace kalkyl::clashcalc {
// En stolptyp ur arkets rullista "Hämta geometri (SvK)" (rad 2611-2888): namnet och geometrin.
struct SvkGeometry { std::string_view name; Offset phase1, phase3, top1, top2; };
// De 24 typerna i rullistans ordning (planen 3.2.1).
const std::vector<SvkGeometry>& svkGeometries();
}
```

### 11.3 `libs/projectdb/project_data.h`, tillägg sist i namnrymden (paket 3)

```cpp
// Sammanslagningens gemensamma indata. Utan rad: förvalen i StoredSettings. Fel: Sql.
core::Result<clashcalc::StoredSettings> clashSettings(ProjectDb& p);
// Skriver hela raden. Fel: AccessDenied, Invalid (ogiltigt tal eller spänningsnivå), Sql.
core::Result<void> setClashSettings(ProjectDb& p, const clashcalc::StoredSettings& s);

// Per stolpe-indatat för raderna i Stolptabell efter, i row_id-ordning. Fel: Sql.
core::Result<std::vector<clashcalc::StoredPole>> clashPoles(ProjectDb& p);
// Skriver hela posten för raden pole.rowId; en tom post (clashcalc::isEmptyPole) tas bort.
// Fel: AccessDenied, Invalid (id <= 0, ogiltigt tal), NotFound (raden finns inte i efter eller är
// helt tom: "Raden finns inte längre i Stolptabell efter."), Sql.
core::Result<void> setClashPole(ProjectDb& p, const clashcalc::StoredPole& pole);

// Linorna för sammanslagningen ur Dokumentation: faslinan, topplina vänster och höger upplösta med
// resolveLineInput(newLineInput(), lineCalcDocKey(wire, Stage::After), docs), och konfigurationen.
// Topplina vänster tom ger ingen topplina, och höger Samma eller tom ger top2 = top1. Ren.
clashcalc::DocLines clashLines(const DocLineSources& docs);
```

- `libs/projectdb/CMakeLists.txt` länkar `kalkyl_clashcalc` PUBLIC.
- `pruneClashPoles` är intern i `project_data.cpp`, som `pruneLineHeights`.
- Topplinans Av skrivs med den befintliga `setTopAv` och läses med `lineHeights`.

### 11.4 Fönstren (paket 4)

- **`main_window.h`, regionen:**
  - `glaze::TabPage smslSida;`
  - `glaze::Label smslRubrik, smslInfo, smslStatus;`
  - `glaze::Button smslBeraknaBtn, smslLageInfoBtn, smslVisaBtn;`
  - `glaze::Radio smslNyRadio, smslExcelRadio;`
  - `glaze::GroupBox smslGemGrp, smslStolpGrp;`
  - `glaze::Dropdown smslUmDrop, smslSvkDrop;`
  - `glaze::TextInput` för `smslHallareLangd`, `smslHallareVikt`, `smslPlexH`, `smslPlexV`, `smslTyp`, `smslF1X`, `smslF1Z`, `smslF3X`, `smslF3Z`, `smslT1X`, `smslT1Z`, `smslT2X`, `smslT2Z`, `smslTillsats`, `smslTopAv`, `smslKL1`–`smslKL3` och `smslKV1`–`smslKV3`;
  - `glaze::Checkbox smslSammaUtslagChk, smslKedjaSammaChk;`
  - `glaze::Radio smslHangRadio, smslSpannRadio;`
  - `glaze::ListView smslStolpLista, smslSpannLista;`
  - och etiketterna.
- **Efter regionen:**
  - handlers `smslBeraknaBtnClicked`, `smslLageChanged`, `smslLageInfoBtnClicked`, `smslUmDropChanged`, `smslGemCommitted`, `smslSammaUtslagChkChanged`, `smslStolpListaChanged`, `smslFaltCommitted`, `smslTopAvCommitted`, `smslSvkDropChanged`, `smslKedjaChanged`, `smslKedjaSammaChkChanged`, `smslSpannListaActivated` och `smslVisaBtnClicked`;
  - funktionerna `refreshClash`, `fillClashForm`, `fillClashLists`, `startClashCalc` och `updateClashStatus`;
  - medlemmarna `clashPlan_`, `clashPoles_`, `clashSettings_`, `clashLines_`, `clashHeights_`, `clashCache_` (`std::map<std::string, kalkyl::clashcalc::SpanCalculation>`), `clashSelected_` (radens id) och sist `clashWorker_`.
- **`ClashSpanDialog`** (`clash_span_dialog.h/.glazeui/.cpp`, ny), som i 9.7.
- **`LineCalcInfoDialog`** får `void setDocument(std::string title, std::string_view markdown);` före `run`. Utan anrop visar den Linberäkningens PM som i dag.
- **`src/CMakeLists.txt`:**
  - bygger in `res/sammanslagning_excel.md` som `kalkyl::res::kClashExcelMd` i `generated/res/sammanslagning_excel.h`, på samma sätt som det första PM:et;
  - lägger till `glaze_add_window(clash_span_dialog)`;
  - länkar `kalkyl_clashcalc`.

---

## 12. Tester

### 12.1 Två slags facit

- **Mellanstegen ur `ref/Sammanslagning.xlsm`** testas direkt:
  - lastfallstabellen F23:AA75 och J7/V7 (ark 1);
  - isolatorutslaget (ark 6);
  - linutsvängningen (ark 7).
  - De stämmer med bladets indata, kontrollerat under planeringen (3.4, 3.5).
- **Slutavstånden** (ark 2) testas mot facit F1–F6, som användaren tar fram i Excel (12.6).
  - Provets sparade avstånd (E20, E23 och tabellen) är kanske inte aktuella, eftersom arket inte sparar resultat (3.1).
  - De används bara som en preliminär kontroll under utvecklingen (`clashcalc_sample`, 12.3) och grindar inte.
- **Facitvärdena** tas ur filerna (zip, `xl/worksheets/sheet1.xml`, `sheet2.xml`, `sheet6.xml` och `sheet7.xml`, värdena i `<v>` med full precision, de delade strängarna i `xl/sharedStrings.xml`).
  - Ett paket packar upp filen i sin scratchpad, läser värdena med ett läsande skript och skriver facitfilen med Write. Inget skript skriver i projektet.
- **I `tests/`:**
  - Koordinaterna förskjuts med (−6 933 000, −547 000) för provets AE, (−7 201 000, −539 000) för dess AI och (−6 600 000, −600 000) för F1–F6.
  - Stolpnr är påhittade: "ST9001" och "ST9002".
  - Avstånden och bäringarna beror bara på skillnader, så förskjutningen ändrar bara avrundningen i tionde decimalen. Toleransen är 1·10⁻⁸ m på avstånd och 1·10⁻⁹ gon på bäringar.

### 12.2 `tests/clash_cases_test.cpp` (ny, ctest `clash_cases`, paket 1) med `tests/clash_cases_facit.h`

- **F1-tabellen, läget Excel:**
  - Indata som provets J2–J19, O3–O17 (lina 1, Dotterel) och V2–V19, AA3–AA17 (lina 2, CURLEW). Linornas data tas ur provets celler (J9–J19 och V9–V19), inte ur linregistret, så att facit stämmer exakt.
  - Alla 46 rader × 7 kolumner (N–T och U–AA) och J7/V7 ska stämma med relativ tolerans 1·10⁻¹².
- **Lasterna:** 101-G ger 20,147407460770967 N/m (N23) och 108-B8A2 11,929129243815169 N/m (N31) och 10,925 N/m (O31).
- **Vindtrycket:** `windPressureNPerM2` = 500 · 0,5 = 250 med förvalen, och (500 + 6·(32 − 25))·0,5 = 271 vid linhöjden 32 m.
- **Ny mot Linberäkningen:** Dotterel i läget Ny ger σp0 = 75,045064643665356, σ i 107-B Ep = 238,06864262048742 och stakningsmallen 353,71610854541211, samma som T1 i `linecalc_facit`.
- **CURLEW:** Excel och Ny skiljer bara genom π, med relativt högst 4·10⁻⁶.
- **Stakningstemperaturen:** 50,5 avrundas till 50 och 51,5 till 52 i läget Excel (jämnt), och räknas oavrundad i läget Ny.
- **`calculateStaged`:** samma svar som `calculateLine` för T1 när den får Linberäkningens laster.
- **De befintliga testerna** `linecalc`, `load_cases`, `linecalc_facit` och `linecalc_excel` går igenom oförändrade.
- **Efter facit F1–F6** (paket 2b): lastfallstabellen för ATLE och CURLEW ur F1 och F3 (linhöjden 32 m) läggs till.

### 12.3 `tests/clashcalc_test.cpp` (ny, ctest `clashcalc`, paket 2) med `tests/clashcalc_facit.h`

- **Indata:** `LineLoads` byggs ur ark 1-facit (`tests/clash_cases_facit.h`), så att testet inte beror på paket 1:s beräkning.
- **Bäringen:**
  - Läget Excel med provets AI-koordinater (förskjutna) och β = −9,8 och −0,2 gon ger 101,78131454121885 och 96,78131454121899.
  - Läget Ny ger samma tal inom 1·10⁻³ gon.
  - Ny ger dessutom: rak linje norrut (β = 0) b = 100, högersväng β = +10 vid stolpe 1 b₁ = 95, och en linje mot 399,99 gon normeras till [0, 400).
- **Isolatorutslaget (ark 6), läget Excel, provets bäringar AE27/AE38 som indata:**
  - Fyra block: stolpe 1 vänster vind (rad 8–60), stolpe 1 höger (66–118), stolpe 2 vänster (126–178) och stolpe 2 höger (184–236). Raderna matchas på lastfall-ID i kolumn F.
  - Toppen (N–R) jämförs med full precision.
  - Fasen (S–W) är text: H, V och kedjekraften med noll decimaler, vinkeln med två och av med noll. Den jämförs mot `Format`-avrundningen.
  - Exempel: N8 = −4760,4128883057338, O8 = 7269,3866433568191, Q8 = −36,92970784068239 och V8 = "−38,25".
- **Linutsvängningen (ark 7):** utsvängning, nedhäng och mall (Q, S och T) för toppen (rad 8–60) och fasen (rad 66–118), och spannlängden Z8 = 332,24695526357056.
- **Kedjans vindlast (7.6), läget Ny:**
  - W = 0 i läget Excel och i lastfall utan vind;
  - tecknet följer vinden;
  - ett handräknat utslag: q = 250, M = 1, D = 0,32, Lk = 4 ger W = 320 N, och tan φ = (H − 160)/(V − Gk·g/2);
  - kedjan per fas med olika längd ger olika W och utslag.
- **Det exakta avståndet (7.7):** testerna 1–6 i 7.7, och i ett helt spann att Ny-avståndet aldrig är större än 20-punktsavståndet på samma bågar.
- **Syntetiska fall i läget Ny** (förväntade värden räknas för hand i testet):
  - **Vindstilla och rak linje:** β = 0, simplex, häng, lika stolpar och 201-F i båda linorna ger φ = 0. Kedjeänden ligger rakt under fästet (z − Lk), och FAS1–FAS2 i 201-F/201-F är |x|.
  - **Bågen:** Δh = 0 ger lägsta punkten mitt i spannet med nedhänget (L/aₙ)²·b, och Δh ≠ 0 flyttar den enligt Vertex_X. `wireArc` och `wirePoints` ger samma punkter för u = j/19.
  - **Kraven:** 72,5 kV ger 0,5075 och 0,435 m, och 420 kV ger 2,94 och 2,52 m. Exakt lika med kravet är godkänt.
  - **Spänn:** linan fäster i kedjeinfästningen, och Ah, Av och kedjan används inte.
  - **Samma utslag:** kryssrutan och β = 0 ger φ = atan(TECKEN·QWc/(I + qe)). Med β ≠ 0 används kedjans krafter.
  - **Kedjan per fas:** olika längd på FAS1 och FAS3 ger olika utslag. Lika längder ger samma svar som en kedja för alla.
  - **Topplinans Av:** i läget Ny ändrar `topAvM` toppens utslag, i läget Excel inte.
  - **Avstegen:** ett test per avsteg S1–S16, som D-testerna i `linecalc` (testet visar Excels värde och Nys värde).
- **Topplinorna:** utan topplina blir `phaseTop` tom och raderna 7–12 och 18 saknas. Med bara TOPP1 finns FAS–TOPP1 men inte TOPP1–TOPP2.
- **`clashcalc_sample` (egen ctest, etiketten `preliminar`, grindar inte):**
  - provets slutavstånd, läget Excel, med AE27/AE38 som indata;
  - fas–fas 6,0147373298908544 (107-B / 208-C6D4, Case 1) och fas–topp 5,234268102558354 (topp 104-E6B4, fas 206-C, Case 2), båda OK;
  - tabellens celler med en decimal:
    - vänster vind: FAS1–TOPP1 D 6,9 · F 7,2 · H 6,5 · J 7,2; FAS1–TOPP2 D, F, H och J 12,0; FAS2–TOPP1 E 8,5 · G 8,9 · I 8,3 · K 8,8; FAS2–TOPP2 D 7,0 · F 7,8 · H 6,5 · J 7,5; FAS3–TOPP1 E, G, I och K 13,7; FAS3–TOPP2 E 7,3 · G 7,8 · I 7,0 · K 7,7;
    - höger vind: FAS1–TOPP1 R 7,7 · T 7,8 · V 7,6 · X 7,8; FAS1–TOPP2 R, T, V och X 13,8; FAS2–TOPP1 Q 6,2 · S 7,4 · U 5,7 · W 6,9; FAS2–TOPP2 R 8,9 · T 8,9 · V 8,8 · X 8,9; FAS3–TOPP1 Q 10,9 · S 11,7 · U 10,5 · W 11,3; FAS3–TOPP2 Q "6,8 | 5,8" · S "7,2 | 6,9" · U "6,5 | 5,2" · W "7,1 | 6,4";
    - fas–fas och topp–topp i båda vindarna: FAS1–FAS2 6,0, FAS1–FAS3 12,5, FAS2–FAS3 6,0 och TOPP1–TOPP2 8,4.
  - Paketet rapporterar utfallet. Stämmer det inte felsöks det med mellanstegen.
- **`clashcalc_facit` (egen ctest, grindar när facit finns):**
  - F1–F6 i läget Excel ur `tests/clashcalc_facit.h`, med bäringen räknad ur koordinaterna (hela kedjan);
  - alla celler i ark 2, ark 6 och ark 7 och J7/V7 och AE27/AE38.
  - Utan facit svarar testet 77 (hoppas över, `SKIP_RETURN_CODE 77` i `tests/CMakeLists.txt`).

### 12.4 `tests/clash_input_test.cpp` (ny, ctest `clash_input`, paket 2)

- **`poleList`:** 801 rader där rad 400 är ändrad ger rad 398–402. Tomma rader i området hoppas över, och utan ändring blir listan tom.
- **`poleStatus` (9.4.1):**
  - tom post är tom;
  - Spänn med FAS1 och FAS3 är ifylld utan kedja;
  - Häng utan kedjans vikt för FAS3 saknar "kedjans vikt FAS3";
  - TOPP1 med bara X saknar "TOPP1 Z";
  - tillsatsvikt och stolptyp krävs inte.
- **`planSpans`:**
  - spannen mellan grannraderna, alltid i tabellens ordning;
  - etiketten med U+2013 och "rad {n}" utan Stolpnr;
  - inte med när en stolpe är tom eller saknar något, med texterna i 9.8.2;
  - kan inte räknas med varje text i 9.8.3 i rätt ordning, en åt gången;
  - linhöjden ur rätt del, och 25,0 m med anmärkningen när den saknas;
  - topplinans Av i läget Ny, och Av Fas2 med anmärkningen när den saknas; i läget Excel alltid Av Fas2 utan anmärkning;
  - TOPP1 med topplina vänster och TOPP2 med topplina höger;
  - Av Fas1–3, Brytvinkel som tabellen visar (två decimaler), och Spänn utan Ah, Av, kedja och brytvinkel.
- **`signatureOf`:** ändras av varje fält i `SpanInput`, också den sista decimalen i ett tal. Samma indata ger samma text.
- **`acceptValue`:** "−1,5" går för X men inte för en kedjelängd, "abc" är ogiltigt och "" är tomt.
- **`keptPoles`:** en raderad rad, en tömd rad och ett nytt Stolpnr (står kvar).
- **`svkGeometries`:** 24 typer i rullistans ordning, och B1 och C4R stämmer med 3.2.1.

### 12.5 `tests/projectdb_test.cpp` (paket 3)

- **`testClashSettings`:** förvalen utan rad, att sparat läses tillbaka, `Invalid` för "abc" och för spänningsnivån 400, och `AccessDenied` skrivskyddat.
- **`testClashPoles`:** att sparat läses tillbaka, att en tom post tas bort, `NotFound` för en rad som inte finns och för en helt tom rad, och `Invalid` för id 0.
- **`testClashFollowAfter`:**
  - en raderad rad och en tömd rad tar sin post med sig;
  - ett nytt Stolpnr och en infogad rad låter posterna stå kvar;
  - `copyBeforeToAfter` tömmer `clash_pole` men inte `clash_settings`;
  - `setPolesBefore` och `importPolesBefore` rör ingenting.
- **`testClashLines`:**
  - faslinan med aₙ ur den automatiska normalspannsberäkningen;
  - en topplina vänster som saknas ger ingen topplina;
  - "Samma" ger top2 = top1, och en egen topplina höger ger sin egen top2;
  - Konfiguration Duplex ger `Bundle::Duplex` och "Quadruplex" ett tomt svar.
- **`testMigrateFromStep9`** (10.4).
- **Sammanslagningen i `testReadOnlyWrites`, `testRevision` och provprojektet.**

### 12.6 Facit som användaren tar fram i Excel (F1–F6)

**Var:** varje fall sparas i `ref/facit/sammanslagning/` som `F1.xlsm` … `F6.xlsm`. En PDF av utskriften (`F1.pdf` …) är bra men inte nödvändig.

**Förberedelser:**

1. Öppna `ref/Sammanslagning.xlsm` med tillägget 5420_Verktyg laddat. I programmappen på nätverket sparas inget, så använd kopian i `ref/`.
2. Gör inställningarna i ordningen nedan.
   - Klicka Häng eller Spänn **före** topplinehållaren, eftersom Häng skriver över den (E20).
   - Skriv koordinaterna **en cell i taget**. Klistra inte in ett block, eftersom AI och bäringen då inte följer med (E17).
3. Kryssa i "Samma som FAS2" för båda stolparna. Kontrollera att AI23/AI24/AI34/AI35 har samma värden som AE och att AE27 och AE38 visar en bäring, inte "-".
4. Tryck Beräkna. Arket växlar till resultatet.
5. Arkiv > Spara som `ref/facit/sammanslagning/F<n>.xlsm`. Skriv gärna ut "Sammanslagning utskrift" till `F<n>.pdf`.
6. Börja nästa fall från den sparade filen eller från `ref/Sammanslagning.xlsm`, och ändra bara det som står för fallet.

**Gemensamt för alla fall** (om fallet inte säger annat):

| Var | Värde |
|---|---|
| Lina 1 (TOPP), rullistan | 241 mm² FeAl ATLE |
| J3, J4, J5, J6 | 350; 90; 0; 50 |
| O3 (höjd), övriga O-celler | 25; orörda |
| Lina 2 (FAS), rullistan | 593 mm² FeAl CURLEW |
| V3, V4, V5, V6 | 350; 60; 0; 50 |
| AA3 (höjd), övriga AA-celler | 25; orörda |
| Stolpe 1: AH3, AH4, AH5, AH6, AH7, AH8, AH9 | 9001; 4,20; 400; 320; 300; −12,00; 0 |
| Stolpe 2: AH13, AH14, AH15, AH16, AH17, AH18, AH19 | 9002; 4,20; 400; 340; 360; 8,50; 0 |
| Vinkelenhet, båda stolparna | Gon |
| Häng eller Spänn, båda stolparna | Häng |
| Geometri, båda stolparna | Hämta geometri (SvK) "B2": FAS1 −12/0, FAS3 12/0, TOPP1 −6,3/3,81, TOPP2 6,3/3,81 |
| AD47, AD50 (topplinehållare) | 0,25; 20 |
| Spannlängd | Via koordinater |
| AE23, AE24, AE25 (stolpe 1) | 6600000; 600000; 150 |
| AE34, AE35, AE36 (stolpe 2) | 6600300; 600020; 155 |
| Faskonfiguration, AG51, AG55 | Triplex; 0,3; 0,52 |
| Spänningsnivå | 420 kV |
| Hängkedja antas ha samma utslag som linan | Av |
| Indata för respektive fas | Inaktiverad på båda |

**Fallen:**

| Fall | Ändringar mot det gemensamma | Täcker |
|---|---|---|
| F1 | Inga | Hängstolpar, triplex, TOPP1 och TOPP2, vinkelstolpar, 420 kV |
| F2 | Stolpe 2 Spänn; AH18 35,00 | Spännstolpe vid en större vinkel |
| F3 | Simplex. Geometri för båda: FAS1 −6/0, FAS3 6/0, TOPP1 0/4,5, TOPP2 X och Z tomma. AH8 och AH18 0,00. Kryssrutan "Hängkedja antas ha samma utslag som linan" i. O3 och AA3 32. 145 kV | Simplex, topplina utan TOPP2, raklinjestolpar, samma utslag, linhöjd över referenshöjden |
| F4 | Duplex, AG51 0,225 och AG55 tom. AH8 −3,00 och AH18 4,00. AH4, AH14 3,50 och AH5, AH15 250. 245 kV | Duplex med hängkedja |
| F5 | Geometri för båda: FAS1 −2,5/0, FAS3 2,5/0, TOPP1 −1,5/3, TOPP2 1,5/3 | EJ OK. Faserna står 2,5 m isär och kravet är 2,94 m. Blir det ändå OK, ändra till FAS1 −2/0 och FAS3 2/0 och notera det |
| F6 | TOPP1 och TOPP2 tomma på båda stolparna (efter "B2"). "Indata för respektive fas" aktiverad på båda: stolpe 1 ah 320 för alla faser, av FAS1 290, FAS2 300, FAS3 310, brytvinkel −12,00 för alla; stolpe 2 ah 340, av 350, 360, 370, brytvinkel 8,50 för alla | Av per fas, som Kalkyls Av Fas1–3. Utan topplina, eftersom toppen med per fas använder ett gammalt värde (E14) |

**Värdena vi behöver** (läses ur den sparade filen, inget skrivs av för hand):

- ark 1: F23:AA75, J7, V7, AE27 och AE38;
- ark 2: D7:X18, E20, G20, G21, J20, W20, E23, G23, G24, J23 och W23;
- ark 6: N8:W236;
- ark 7: N8:AA118, med spannlängden i Z8.

**Överföringen:** paket 2b (13) läser filerna och skriver `tests/clashcalc_facit.h` med koordinaterna förskjutna (12.1). Stolpnumren 9001 och 9002 är redan påhittade.

### 12.7 Det som kräver fönster

- glaze-render på `main_window.h` och `clash_span_dialog.h`, med fliken vald i en scratch-kopia.
- Röktestet `KALKYL_DATA_DIR=build-fonster/smoke timeout -k 2 3 ./build-fonster/src/kalkyl.exe` ger 124 eller 137.

---

## 13. Arbetspaket

Fyra Sonnet-agenter (high) arbetar samtidigt. Varje fil har exakt en ägare. Paket 2b körs när facit F1–F6 finns.

### Gemensamt för alla paket

- **Byggkatalogen** ligger i repots rot och konfigureras med MSYS2:s cmake (`C:/msys64/ucrt64/bin/cmake.exe`):
  ```sh
  cmake -S . -B build-<paket> -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=C:/msys64/ucrt64/bin/gcc.exe -DCMAKE_CXX_COMPILER=C:/msys64/ucrt64/bin/g++.exe -DKALKYL_TESTS=ON -DFETCHCONTENT_SOURCE_DIR_GLAZEUI=C:/Users/sehoer/Source/Kalkyl/build/_deps/glazeui-src -DFETCHCONTENT_SOURCE_DIR_MINIZ=C:/Users/sehoer/Source/Kalkyl/build/_deps/miniz-src
  ```
  Paket 4 lägger till `-DGLAZE_TOOLS=ON`.
- **Städning:** `build-<paket>` tas alltid bort när agenten är klar. `build/` rörs aldrig.
- **Fel i ett annat pakets fil:** agenten väntar och försöker igen, och ändrar aldrig filen.
- **Steg 0, kontraktsfilerna:** inom några minuter skriver varje paket sina headrar ordagrant ur avsnitt 11, med kroppar som kompilerar. Ordningen:
  1. paket 1: `staged_calc.h`, `clash_cases.h` och stubbar i `libs/lineCalc`, och stubben `tests/clash_cases_test.cpp` som svarar 0;
  2. paket 2: `libs/clashCalc/` med headrarna och stubbarna, `add_subdirectory(clashCalc)` i `libs/CMakeLists.txt` och alla nya testmål i `tests/CMakeLists.txt` (`clash_cases`, `clashcalc`, `clashcalc_sample`, `clashcalc_facit` och `clash_input`);
  3. paket 3: tilläggen i `project_data.h`, `kalkyl_clashcalc` i `libs/projectdb/CMakeLists.txt`, och `kStep10` med `kSchemaVersion` 10;
  4. paket 4: regionen, `.glazeui`, tomma handlers och `clash_span_dialog.*`.
- **Bara syntetiska data:** inga projektfiler (`.kalkyl`), ingen `system.db` och inga filer på skrivbordet eller i Dokument öppnas, läses, kopieras eller frågas. Det gäller också kopior och listor över senaste projekt. Testerna skapar sina egna projekt. Det enda undantaget är filerna i `ref/`.
- **Versionen** rörs inte. Inga commits.

### Paket 1: linberäkningen (`build-linje`)

- **Äger:**
  - `libs/lineCalc/` (`line_calc.h/.cpp`, nya `staged_calc.h/.cpp` och `clash_cases.h/.cpp`, `CMakeLists.txt` och `CLAUDE.md`);
  - `tests/clash_cases_test.cpp` (ny) och `tests/clash_cases_facit.h` (ny).
- **Arbete:** 3.4, 11.1 och 12.2. Motorn bryts ut utan att Linberäkningen ändras. Läget Excel följer `lastfallsamman_160421`, `berakning_160421`, `RESUT_160421` och `transp` formel för formel.
- **Bygg och kör:** `ctest -R "linecalc|load_cases|clash_cases"`.
- **CLAUDE.md:** `libs/lineCalc/CLAUDE.md` får `calculateStaged`, `clashCases` och `calculateClashLine`, och att sammanslagningens lastfall räknas med samma motor och samma `ModeRules`. Rapporten har texten till `tests/CLAUDE.md`.

### Paket 2: sammanslagningen (`build-smsl`)

- **Äger:**
  - `libs/clashCalc/` (ny: `CMakeLists.txt`, `clash_calc.h/.cpp`, `clash_parts.h`, `clash_distance.cpp`, `clash_input.h/.cpp`, `svk_geometry.h/.cpp` och `CLAUDE.md`);
  - `libs/CMakeLists.txt` och `libs/CLAUDE.md`;
  - `res/sammanslagning_excel.md` (ny) och `res/CLAUDE.md`;
  - `tests/clashcalc_test.cpp`, `tests/clashcalc_facit.h` (tom tills facit finns) och `tests/clash_input_test.cpp` (nya), och `tests/CMakeLists.txt`.
- **Arbete:** 3.3, 3.5–3.8, 7 (med modellerna i 7.6 och 7.7), 8.1 (signaturen), 9.4.1 och 9.8 (reglerna och texterna), 11.2, 12.3 och 12.4.
  - VBA:n porteras formel för formel i läget Excel (`ClashRules` med avvikelsens nummer i kommentaren).
  - `calcLindata`, `Smsl_Avstand`, `redovisaIsolatorutslag`, `redovisaLinutslag` och `calcBaring` läses i sin helhet.
  - PM:et skrivs enligt 7.5.
- **Bygg och kör:** `ctest -R "clashcalc|clash_input"`.
- **CLAUDE.md:**
  - `libs/clashCalc/CLAUDE.md`: filerna, koordinatsystemet, lägena och `ClashRules`, kedjans vindlast, det exakta avståndet och toleransen, signaturen, listan, stolparnas status och spannen, och vem som använder biblioteket.
  - `libs/CLAUDE.md`: raden `clashCalc/` och beroendena. `clashCalc` beror på `lineCalc`, `lineHeight` och `poleTable` (PUBLIC) och `poleView`, `autoMode` och `tableText`. `projectdb` beror också på `clashCalc`.
  - `res/CLAUDE.md`: PM:et.
  - Rapporten har texten till `tests/CLAUDE.md`.

### Paket 2b: facit (samma agent, när `ref/facit/sammanslagning/F1–F6` finns)

- **Äger:** `tests/clashcalc_facit.h` och `tests/clash_cases_facit.h`, och vid behov `tests/clashcalc_test.cpp` och `tests/clash_cases_test.cpp`.
- **Arbete:** värdena i 12.6 förs över med förskjutna koordinater, och `clashcalc_facit` grindar.
- **Avvikelser:** ett fel i beräkningen rättas med samordnarens direktiv. En avvikelse som kan bero på arket (E-listan) rapporteras med vad Excel gjorde.

### Paket 3: projektdatabasen (`build-projekt`)

- **Äger:** `libs/projectdb/` (`dev_migration.h`, `project_db.h/.cpp`, `project_data.h/.cpp`, `CMakeLists.txt` och `CLAUDE.md`) och `tests/projectdb_test.cpp`.
- **Arbete:** 10, 11.3 och 12.5, och rättelsen i `libs/projectdb/CLAUDE.md` (steg 9 är committat i 0.8.0).
- **Bygg och kör:** `ctest -R "projectdb|poleimport_flow"`.
- **CLAUDE.md:** steg 10, tabellerna, API:t, `pruneClashPoles` och regeln i 10.2, 21 tabeller och testerna.

### Paket 4: fönstren (`build-fonster`, med `-DGLAZE_TOOLS=ON`)

- **Äger:**
  - `src/windows/main_window.h/.glazeui/.cpp`;
  - `src/windows/clash_span_dialog.h/.glazeui/.cpp` (nya);
  - `src/windows/line_calc_info_dialog.h/.cpp`;
  - `src/windows/CLAUDE.md`, `src/CMakeLists.txt` och `src/CLAUDE.md`.
- **Arbete:** 8.2, 9 och 11.4, och frågan i Kopiera från Stolptabell före… (10.3).
- **Förhandsgranskning** som i 12.7. Granska PNG-bilderna med Read.
- **CLAUDE.md:** raderna för `main_window.*`, `clash_span_dialog.*` och `line_calc_info_dialog.*` i `src/windows/CLAUDE.md`, och länklistan och PM:et i `src/CLAUDE.md`.

### Regler för alla implementeringsagenter

- **Kommentarer:** varje funktion och klass har en kommentar på 2–5 rader. Inline-kommentarer är korta, och ingen historik står i kommentarerna.
- **Fönster:**
  - Fönster görs bara med GlazeUI:s 3-filsmetod.
  - Layouten står bara i `.glazeui`, och `.glazeui` har ingen logik.
  - Klassen ligger utanför namespace, och designraden står kvar.
  - Från GlazeUI inkluderas bara `<glaze/glaze.h>` och `<glaze_threads/threads.h>`.
- **Filredigering:**
  - Filer ändras bara med verktygen Edit och Write, aldrig med Python- eller sed-skript.
  - Skalet används bara för bygge, körning, test och läsning.
- **Hooken** granskar varje verktygsanrop, också filinnehållet. Den stoppar två bakvända snedstreck i rad, ett bakvänt snedstreck och en bokstav efter skiljetecken eller blanksteg och före citattecken eller slut, och andra enhetsbokstäver än C följda av kolon. Därför:
  - råa strängliteraler för SQL;
  - `char{10}` och `char{34}`;
  - snedstreck framåt i sökvägar;
  - raderna med `setColumns` i `main_window.glazeui` tas aldrig med i en Edit.
- **Varningar:** bygget är fritt från varningar (`-Wall -Wextra`).

---

## 14. Integration (samordnaren)

1. **Bygget utan varningar** i `build/`: `cmake --build --preset debug 2>&1 | grep -i warning` ger ingen utdata.
2. **Testerna** i en tillfällig `build-verify` (som i 13, med `-DGLAZE_TOOLS=ON`): `cmake --build build-verify && ctest --test-dir build-verify --output-on-failure`.
   - Alla går igenom, också `clash_cases`, `clashcalc`, `clash_input`, `testMigrateFromStep9` och de befintliga Linberäkningstesterna.
   - `clashcalc_facit` hoppas över tills facit finns.
   - Utfallet av `clashcalc_sample` rapporteras till användaren.
3. **Bilderna:** glaze-render på `main_window.h` och `clash_span_dialog.h` ger exit 0, och kopian med fliken vald visar fliken.
4. **Kontroller:** `kSchemaVersion` är 10, 21 tabeller, versionen är oförändrad, och `grep -rn "kNineteenTablesSql" tests` ger inga träffar.
5. **Röktest med provprojektet:** fliken Sammanslagning visar listan och räknar ett spann.
6. **Städning:** inga `build-*` utom `build/` finns kvar.
7. **Facit:** användaren får listan i 12.6. När filerna finns startar paket 2b, och `clashcalc_facit` ska grinda innan granskningen.
8. **CLAUDE.md och `TODO.md`** enligt avsnitt 16. Användaren får handtestet i avsnitt 15.

---

## 15. Handtest (användaren)

**Provdata:** tolv stolpar ur Excel, med en vinkel vid rad 6.

1. Skriv på rad 1 i ett tomt blad:
   - `="ST0"&(ROW()+373)` i A1,
   - `=6934000-ROW()*300` i B1,
   - `=548000+(ROW()=6)*40` i C1,
   - `=140` i D1,
   - ingenting i E1,
   - `=300` i F1,
   - `=270+ROW()` i G1.
2. Fyll ner till rad 12. Det ger ST0374–ST0385 med en brytpunkt vid ST0379.
3. Kopiera A1:G12 och klistra in på den tomma raden i Stolptabell före. Välj sedan "Kopiera från Stolptabell före…" i Stolptabell efter.
4. Skriv Koordinat Z FAS2 = 160 på ST0376–ST0382 i Stolptabell efter. Raderna blir ändrade.

**Listan, statusen och vilka spann som är med**

5. Fliken Sammanslagning står sist, till höger om Linberäkning.
   - Ändra tillbaka Z FAS2 utom på ST0379 med "Kopiera från Stolptabell före" i snabbmenyn. Listan blir ST0377–ST0381, alla med status Tom.
   - Skriv sedan 160 igen på ST0377–ST0381, så att alla spann har Z.
6. Spannlistan visar fyra spann, alla "Inte med: … är inte ifyllda." i grått, och statusraden säger att inga spann är med.
7. Välj ST0377 och välj "B2" i "Hämta geometri (SvK)". Status blir "Saknar kedjans längd FAS1 …". Skriv kedjans längd 4,2 och vikt 400 med "Samma för alla faser". Status blir "Ifylld". Gör likadant för ST0378.
8. Spannet ST0377–ST0378 är nu med. Utan spänningsnivå visar det "Kan inte räknas: Välj spänningsnivå." i orange.
9. Gemensamt: välj 420 kV. Kraven visar 2,94 och 2,52 m. Skriv topplinehållaren 0,1 m och 1 kg. Faskonfigurationen visar Triplex ur Dokumentation och förvalen 0,3 och 0,52 som platshållare.
10. ST0377–ST0378 räknas. Utan linhöjder i Linhöjder visar Anmärkning "Linhöjd fas 25,0 m (förval)" och "Linhöjd topp 25,0 m (förval)", och i läget Ny "Av topp = Av Fas2 …".
11. Fyll i mittfas och topplina för ST0377–ST0378 i Linhöjder, till exempel 20 och 26, och topplinans Av för ST0377 och ST0378. Anmärkningarna försvinner, och spannet räknas om.
12. Fyll i ST0379–ST0381 likadant. Topplinans Av för ST0381 (ytterkanten) skrivs i stolpformuläret, eftersom Linhöjder inte har något block där. Alla fyra spann räknas.

**Beräkna och svaret**

13. Tryck Beräkna. Spannen blir Godkänd i grönt, och statusraden säger "Aktuell: 4 spann räknade, 4 godkända".
14. Dubbelklicka på ST0378–ST0379. Detaljfönstret visar tabellerna för vänster och höger vind, minsta avstånden med lastfall och "(Case n)", kraven, OK och texten om det exakta avståndet.
15. Ändra FAS1 X på ST0379 till −2. Spannen ST0378–ST0379 och ST0379–ST0380 räknas om direkt och blir "Inte godkänd" i rött.
16. Ändra tillbaka till −12. Svaret kommer tillbaka direkt, eftersom indatat är detsamma som förut.
17. **Kedjan per fas:** avmarkera "Samma för alla faser" på ST0379 och sätt FAS3:s längd till 6. Svaret ändras. Kryssa i rutan igen: FAS1:s värden skrivs till alla.
18. **Spänn:** välj Spänn på ST0377. Kedjans fält låses med tooltipen, och spannet räknas utan Ah och Av.
19. **En stolpe som inte är ifylld:** töm FAS3 Z på ST0380. Status blir "Saknar FAS3 Z", och spannen ST0379–ST0380 och ST0380–ST0381 blir "Inte med". Skriv tillbaka värdet.
20. **TOPP på bara en stolpe:** töm TOPP2 X och Z på ST0378. ST0377–ST0378 och ST0378–ST0379 visar "Kan inte räknas: TOPP2 är ifylld på … men inte på …". Skriv tillbaka.

**Aktualitet**

21. Ändra Ah på ST0379 i Stolptabell efter och gå tillbaka till fliken. De berörda spannen räknas om när fliken visas.
22. Ändra Uppspänning fas i Dokumentation. Alla spann räknas om.
23. Ändra mittfasens linhöjd för ett spann i Linhöjder. Bara det spannet räknas om.

**Lägena**

24. Välj Excel. Avstånden ändras, oftast i andra eller tredje decimalen: Ny har vind på kedjan och mäter exakt. Anmärkningen om topplinans Av försvinner i Excel, och ändrad topplinans Av påverkar inte resultatet där. i-knappen vid Ny visar PM:et.
25. Jämför Ny och Excel på ett spann i detaljfönstret: Nys minsta avstånd är normalt något mindre (exakt mätning och större kedjeutslag).
26. Valfritt: mata in spannet ST0378–ST0379 i Sammanslagning.xlsm som i 12.6 (koordinaterna i AE, "Samma som FAS2", brytvinkeln ur Stolptabell efter, linhöjden ur Linhöjder) och jämför med Kalkyl i läget Excel. Avstånden ska vara lika.

**Raderna**

27. Döp om ST0379 till ST0379A. Värdena står kvar, och etiketterna följer.
28. Infoga en rad ovanför ST0380 och skriv ST0379B med koordinater och Z FAS2. Två nya spann visas som "Inte med", eftersom ST0379B är tom. Värdena på ST0379 och ST0380 står kvar.
29. Radera ST0379B. Spannet ST0379–ST0380 kommer tillbaka och räknas.
30. Radera en stolpe som har sammanslagningsvärden. Värdena försvinner med raden.
31. Kopiera från Stolptabell före…: frågan nämner sammanslagningens indata. Svara Ja. Alla per stolpe-värden är borta, men spänningsnivån och topplinehållaren står kvar.

**Övrigt**

32. Ctrl+S, stäng och öppna igen: allt indata finns kvar, och spannen räknas när fliken visas.
33. Skrivskyddat projekt: fälten går inte att ändra, men Beräkna och detaljfönstret fungerar.
34. Ett projekt från 0.8.0 öppnas och sparas. Inget försvinner, och fliken visar alla stolpar som tomma.
35. Mörkt och ljust läge: fliken och detaljfönstret är läsbara.
36. Formuläret: säg till om listan och formuläret ska bli en tabell i stället (beslut 3).

---

## 16. CLAUDE.md och TODO.md

| Fil | Vem | Ändring |
|---|---|---|
| `libs/lineCalc/CLAUDE.md` | paket 1 | 13, paket 1 |
| `libs/clashCalc/CLAUDE.md`, `libs/CLAUDE.md`, `res/CLAUDE.md` | paket 2 | 13, paket 2 |
| `libs/projectdb/CLAUDE.md` | paket 3 | 13, paket 3 |
| `src/windows/CLAUDE.md`, `src/CLAUDE.md` | paket 4 | 13, paket 4 |
| `tests/CLAUDE.md` | samordnaren | Raderna för `clash_cases`, `clashcalc`, `clashcalc_sample`, `clashcalc_facit` och `clash_input` och tilläggen för `projectdb`, med paketens text |
| `doc/plans/CLAUDE.md` | samordnaren | Raden för den här planen |
| `doc/research/CLAUDE.md` | planeringen (klart) | Raden för rapporten |
| `TODO.md` | samordnaren | ⬜ nu, 🔨 under implementeringen, och en rad om facit F1–F6 från användaren. De nya 💡 nedan |

**Rotens `CLAUDE.md`:**

- Huvudfönstrets rad får fliken "Sammanslagning (sist; de förändrade ±2 i Stolptabell efter, geometri och kedja per fas per stolpe, spann med när båda stolparna är ifyllda, spänningsnivå, topplinehållare och faskonfiguration gemensamt, avstånden fas–fas och fas–topp per spann i lägena Excel och Ny, Beräkna och detaljfönstret)".
- Nya rader för `libs/clashCalc` och `src/windows/clash_span_dialog.*`.
- Raden för `libs/lineCalc` får "och sammanslagningens lastfall".
- Raden för `libs/projectdb` och avsnittet Data får "sammanslagningens indata per rad (`clash_pole`) och gemensamt (`clash_settings`)".
- Under Arbetssätt nämns PM:et `res/sammanslagning_excel.md`.

**💡 i `TODO.md`:**

- Sammanslagning dubbel: två ledningar.
- Sammanslagningens utskrifter ur Sammanslagning.xlsm.
- Microstation-filen med linpunkterna ur sammanslagningen.
- Isolatorutslaget och linutsvängningen per lastfall (ark 6 och 7) i sammanslagningens detaljfönster.
- Redigerbara konstanter i sammanslagningen.
- Stakningslinje skild från FAS2 i sammanslagningen.
- Sammanslagningens svar i Dokumentation.

---

## 17. Risker och luckor

1. **Beroende: facit F1–F6 från användaren.**
   - Slutavstånden i läget Excel kan inte bekräftas förrän användaren har kört fallen i 12.6. Provets sparade avstånd är kanske inte aktuella.
   - **Innan dess kan implementeringen göra allt:**
     - lastfallen med facit ur arket;
     - isolatorutslaget och linutsvängningen med facit ur ark 6 och 7;
     - bäringen;
     - läget Ny med syntetiska tester och de analytiska avståndstesterna;
     - listan, spannen, lagringen och fönstret;
     - den preliminära kontrollen mot provets slutavstånd.
   - **Klart** är läget Excel först när `clashcalc_facit` grindar. Granskningen väntar på det.
2. **Provets bäringar är inkonsekventa** (E17). `clashcalc_sample` tar därför AE27/AE38 som indata. Hela kedjan från koordinaterna prövas i F1–F6.
3. **Excels avrundningar måste återges exakt i läget Excel:**
   - VBA:s tilldelning till `Integer` avrundar till jämnt (stakningsmallen och stakningstemperaturen);
   - `Format(…, "#0.00")` avrundar halvt bort från noll;
   - texten läses tillbaka som tal.
   Felaktig avrundning syns i testerna för ark 6.
4. **Linberäkningen kan gå sönder när motorn bryts ut.** Risken minskas av testerna T1, E1–E10 och D1–D11, som måste gå igenom oförändrade.
5. **Tiden:** cirka 50 ms per spann i arbetstråden. Spann räknas bara när de är med och fliken är framme, och cachen gör att bara ändrade spann räknas om.
6. **`calcBaring`:s kvadrantgrenar** kan lämna [0, 400) gon (E10). Läget Excel återger det, också att förskjutningen då blir 0, och Ny normerar.
7. **Brytvinkeln med två decimaler:** Kalkyl räknar med det avrundade värdet, som användaren skulle ha skrivit in. Ett oavrundat värde ger avstånd som skiljer sig i fjärde decimalen.
8. **Vindriktningens namn motsäger varandra i VBA:n** (E25). Kalkyl definierar `Wind::Left` som TECKEN = +1, "Vänster vind (→)", där linan svänger åt höger sett från stolpe 1. Testerna för ark 6 visar om tecknet stämmer.
9. **Kedjans vindlast i läget Ny bygger på VBA:ns avsikt** (D = 0,32 m, linans vindtryck och höjd). Parametrarna är frågor till sakkunnig (rapporten). Ändras de blir det en ny version av S13 i PM:et.
10. **Det exakta avståndet** förutsätter att linbågen är exakt andragradskurvan i 3.6. Byts linmodellen (till exempel kedjelinje) måste avvikelsegränsen i 7.7 räknas om.
11. **Paket 4 beror på alla.** Kontraktsfilerna i steg 0 gör att fönstret kompilerar, men fönstret fungerar först när paket 1–3 är klara.
12. **Fönstret har många fält.** Tab-ordningen och formulärets höjd måste provas i förhandsgranskningen och i handtestet. Användaren kan välja en tabell i stället efter handtestet (beslut 3).
13. **Topplinans Av i ytterkanten (±2)** har inget fält i Linhöjder. Planen lägger fältet i stolpformuläret (N1).
14. **Topp–topp prövas inte** (B3) och syns bara i tabellen.
15. **`libs/projectdb/CLAUDE.md` är fel om steg 9.** Paket 3 rättar texten.

---

## 18. Beslut 2026-11-30

### 18.1 Användarens svar

| # | Fråga | Beslut |
|---|---|---|
| 1 | Flikens plats | Sist, till höger om Linberäkning (K1). |
| 2 | Vilka spann | Listan visar de förändrade ±2. Bara spann där båda stolparna är ifyllda räknas (regeln i 9.4.1). Övriga spann är inte med och visar varför (K3, K21). |
| 3 | Formuläret | Lista med ett formulär per stolpe. Användaren provar det i handtestet och kan ändra sig. |
| 4 | Lägena | Excel och Ny, PM och i-knapp, Ny förvalt, och kedjan per fas i båda (K12, K13). |
| 5 | Kedjans vindlast | Excel räknar 0 som arket. Ny räknar en riktig vindlast (7.6, S13). Ingen 💡. |
| 6 | Islastfaktorn | Som Excel i båda lägena (B1). Rapporten i doc/research tar upp frågan till sakkunnig. |
| 7 | Avståndet | Excel mäter med 20 punkter. Ny mäter exakt inom 1·10⁻⁶ m (7.7, S14). Ingen 💡. |
| 8 | Topplinans av | Excel använder Av Fas2. Ny använder topplinans Av ur Linhöjder, och när den saknas Av Fas2 med en synlig anmärkning (K8, S15). |
| 9 | Linhöjden | Saknas den används 25,0 m i båda lägena, och spannet visar det (K7, 9.8.4). |
| 10 | Linorna och konstanterna | Linorna ur Dokumentation och fasta konstanter med arkets förval. Redigerbara konstanter blir 💡 (K6, K17). |
| 11 | Spänningsnivån | I fliken (K20). |
| 12 | Topplina höger och SvK | TOPP1 är vänster och TOPP2 höger, och topplina höger används för TOPP2 när den är en egen lina. SvK-listan med 24 typer är med (K19, K23). |
| 13 | Aktualiteten | A: inget resultat sparas, omräkning med signatur, och Beräkna räknar alla direkt (avsnitt 8). |
| 14 | Ofullständigt indata | Ja på alla tre. Varje spann eller stolpe som inte räknas visar varför (K21, K24, 9.8). |
| 15 | Kopplingen | Ja. En egen stakningslinje blir 💡. |
| 16 | Spänn och tillsatsvikt | Ja (K18). |
| 17 | Testdata | Förskjutna koordinater och påhittade Stolpnr i git. Facit för slutavstånden tar användaren fram i Excel (12.6), och det blir ett beroende (risk 1). |
| 18 | Avgränsningen | Dubbel, utskrifterna, Microstation, visningen av ark 6 och 7 och svaret i Dokumentation blir 💡. |

### 18.2 Nya frågor (förslagen gäller tills användaren säger annat)

- **N1. Topplinans Av i ytterkanten.**
  - Läget Ny använder topplinans Av ur Linhöjder. Där går den bara att skriva för blocken ±1, så stolparna ±2 får alltid Av Fas2 med anmärkning.
  - **Förslag:** stolpformuläret får fältet "Topplinans Av (m)", som skriver samma värde som Linhöjder (`setTopAv`) (K28).
  - **Alternativ:** Linhöjders block blir ±2 (`kBlockMargin = 2`).
- **N2. Kedjans vindlast, parametrarna.**
  - Modellen i 7.6 följer VBA:ns avsikt: D = 0,32 m, linans vindtryck med Gq·Gc·Cc och linhöjden.
  - **Förslag:** den gäller tills sakkunnig har svarat på frågorna i rapporten (avsnitt 5, F2). Ett ändrat svar blir en ändring av S13.

### 18.3 Ändringar efter handtestet 2026-12-01

- **Topplinehållaren och samma utslag per stolpe.** Topplinehållarens längd och vikt och kryssrutan "Hängkedjan har samma utslag som linan" flyttar från Gemensamt till stolpens Indata (`StoredPole`, `PoleInput`).
  `poleStatus` kräver hållaren för en hängstolpe med en topp, och orsaken "Ange topplinehållarens längd och vikt." finns inte längre. Steg 11 flyttar kolumnerna och kopierar de gemensamma värdena till varje post. PM:et har avsteget A12.
- **Ritning av geometrin.** Formuläret har en ritning av den valda stolpen i skala (`libs/clashGeometryView`, `smslGeoView` under Indata): tvärarmen, kedjorna per fas, delledarna, topplinehållarna och topplinorna med etiketter, axlar och skalstock.
- **Gemensamt** klipptes: faskonfigurationen står på spänningsnivåns rad, linorna en per rad och panelen är 268 px.
- **Linhöjder och Av länkade ur Linhöjder.** Gruppen Linhöjder och Av i stolpformuläret visar spannen till grannarna i listan (linhöjd fas och topp), Av FAS1–3 och topplinans Av.
  - Värdena är länkade, med en länksymbol: linhöjderna ur Linhöjder (fas = "Linhöjd faslina för beräkning av sammanslagning", alltså mittfasen; topp = topplinan), Av ur Stolptabell efter och topplinans Av ur Linhöjder. Saknas linhöjden gäller 25,0 m och saknas topplinans Av gäller Av FAS2, som förut.
  - Ett eget värde visas utan länksymbol och gäller bara sammanslagningen (användarens beslut). Tömt fält länkar igen. Sammanslagningen skriver aldrig i Linhöjder.
  - Kryssrutan Av FAS2 vid topplinans Av ger stolpens Av FAS2.
  - Båda lägena räknar varje fas med sitt eget Av, som arkets "per fas" (användarens beslut 2026-12-02, kontrollerat mot makrot `Linber_Smsl_20160421`, PM:et A2 och A13).
  - Steg 12 ger `clash_pole` de egna Av och kryssrutan och lägger till `clash_span` med de egna linhöjderna per spann.
- **Tabeller i stället för formulär (beslut 2026-12-01, förslag B).** Stolplistan, stolpformuläret och gruppen Linhöjder och Av ersätts av två tabeller med Excel-markering (`sheetGrid`):
  - **Stolptabellen** har en spalt per stolpe i listan (de förändrade ±2) och en rad per fält, som arket med Stolpe 379 och 380 bredvid varandra:
    status, stolptyp, kedja (rullista Häng/Spänn), geometrin (FAS1, FAS3, TOPP1, TOPP2, X och Z), kedjans längd och vikt per fas, tillsatsvikt,
    topplinehållarens längd och vikt, samma utslag (kryssruta), Av FAS1–3 och topplinans Av med ⟳ och kryssrutan Av FAS2, och låst Ah och brytvinkel ur Stolptabell efter.
    Rubrikrader delar in fälten. Spänn släcker kedjan, tillsatsvikten, hållaren, samma utslag och Av. Hämta geometri (SvK) ligger i snabbmenyn för de markerade spalterna.
    Samma för alla faser försvinner; kopiera och klistra in ersätter den. Ritningen visar stolpen i den aktuella spalten.
  - **Spanntabellen** har en rad per spann: Spann, Linhöjd fas och Linhöjd topp (redigerbara, ⟳ när länkade), Längd, Fas–fas, Krav, Fas–topp, Krav, Resultat och Anmärkning.
  - Beräkningen, databasen och de länkade värdena ändras inte.
- **Granskningen 2026-12-02.** Rättat:
  - Läget Ny vänder kedjan uppåt när V − Gk·g/2 < 0 (S16).
  - Läget Excel återger arkets hopp ur slingorna när lovartslinan växlar (`line_5`–`line_8`), och den sista rollen väljer FALL-kolumnen och Case 2.
  - Redovisningen visar spännstolpens egen brytvinkel (`SpanInfo::PoleInfo::breakAngleGon`).
  - Hela spalten från en hängstolpe går att klistra in i en spännstolpe (`SheetShape::opens`).
- **Utskrifterna 379–380.** Läget Excel ger samma värden som användarens två utskrifter ur Excel (topplina 124 mm² OPGW och 142 mm² FeAl DOTTEREL) i alla celler, med kedjans längd 4,195 och 4,085 m (utskriften visar två decimaler). De kan bli facit F1 och F2.

---

### Kritiska filer för implementeringen

- C:/Users/sehoer/Source/Kalkyl/libs/lineCalc/line_calc.cpp
- C:/Users/sehoer/Source/Kalkyl/libs/clashCalc/clash_calc.cpp (ny)
- C:/Users/sehoer/Source/Kalkyl/libs/clashCalc/clash_distance.cpp (ny)
- C:/Users/sehoer/Source/Kalkyl/libs/clashCalc/clash_input.cpp (ny)
- C:/Users/sehoer/Source/Kalkyl/libs/projectdb/project_data.cpp
- C:/Users/sehoer/Source/Kalkyl/libs/projectdb/dev_migration.h
- C:/Users/sehoer/Source/Kalkyl/src/windows/main_window.cpp
- C:/Users/sehoer/Source/Kalkyl/ref/vba/5420_Verktyg/Linber_Smsl_20160421.bas (källan, läses)
