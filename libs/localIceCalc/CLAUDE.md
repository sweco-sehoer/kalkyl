# libs/localIceCalc

Lokal islast som rena funktioner utan databas och GUI: arket Lokal islast i `ref/Linberäkning.xlsm`, skillnadskraften på hängkedjan intill ett spann med is när de andra spannen är isfria. Biblioteket heter `kalkyl_localicecalc`, namnrymden `kalkyl::localicecalc` och includes skrivs `"localIceCalc/local_ice_calc.h"`.
Det beror på `lineCalc` (`kalkyl_linecalc`, PUBLIC, eftersom headern använder `LineInput`, `LineResult` och `CalcMode`) och `tableText` (`kalkyl_tabletext`, PRIVATE, för talen i texterna). Planen är `doc/plans/archive/2026-12-15_Lokal_islast.md`.
Biblioteket används av `projectdb` (`evaluateLocalIce`, källorna och lagringen) och av fönstret (fliken Lokal islast).

| Fil | Innehåll |
|---|---|
| `CMakeLists.txt` | Biblioteket `kalkyl_localicecalc` (testet `localicecalc` och facit ligger i `tests/`) |
| `local_ice_calc.h` | API:t: indatafälten (`Field`, `InputText`), slagen (`Kind`), `StoredCalc`, `LineBasis`, källorna (`Linked`, `Source`, `Effective`), `ChainChoice`, `LocalIceInput`, `Row`, `Result`, `Calculation`, upplysningarna (`Issue`) och funktionerna |
| `local_ice_calc.cpp` | Rubrikerna, `acceptField`, `basisOf`, `parseInput` (valideringen i planen 7.7), `spanLengths`, de visade texterna och `infoRows` |
| `local_ice_source.cpp` | Källorna: kedjan ur Sammanslagningen (`chainFromPoles`), `effectiveInput`, `hasByggPmIce`, valen i kolumnen Källa (`sourceChoices`, `sourceIndex`, `chooseSource`, `setOwn`, `sourceText`) och `copyOf` |
| `local_ice_detail.h` | `detail`: `vbaInteger`, `slackChange`, `stateTensionN` och `fixedEndTensionN`, som testerna använder |
| `local_ice_solve.cpp` | Beräkningen i lägena Excel och Ny (`calculateLocalIce`) och funktionerna i `detail` |

## Regler

- **Utgångsläget** är linkraften i lastfall 11 i Ep (`LineBasis::case11ForceN`, H₀) med linans egentyngd qₑ, i båda lägena (I2).
  Med standardmallen är lastfall 11 vindstilla vid 0 °C utan is, så isen är bara den lokala islasten på isspannet. Lastfall 11 utan namn eller med H₀ ≤ 0 ger Error.
  Ändras lastfall 11 i mallen följer båda lägena utan varning.
- **Läget Excel** porterar `variationskurvor` rad för rad: samma uttryck i samma ordning, `^` är `std::pow`, `Int` är golv och minsta, största och intervall är VBA:s Integer (`detail::vbaInteger`, halvvägs till jämnt).
  Avstegen som gäller i båda lägena är I1 (inga globaler), I4 (taket `kExcelPassLimit` på varven genom `gwd`), I10 (indata kontrolleras, högst `kMaxRows` rader), I11 (Underlag visar utgångsläget) och I12 (anmärkning i stället för ruta). Varje avvikelse har en kort kommentar med sitt nummer i `local_ice_solve.cpp`.
- **Läget Ny** löser jämvikten exakt (planen 5.5): bisection på utslaget per sida och på H i isspannet mellan H₀ och H med fasta ändar (`fixedEndTensionN`), sidorna var för sig vid jämnt N (I8), tal oavrundade tills de visas (I6) och exakt π.
  Räknar H₀ ur `calculateLine` i läget Ny, som projektet gör, kan H₀ skilja sig något från Excel-värdet.
- **Toleranser:** Excel avbryter vid |u0| < `kExcelTolerance` (0,0005 m). Ny: bisection på utslaget tills intervallet är under 1e-13·l_k och på H tills det är under 1e-12·H, högst 200 varv. Facit i läget Ny gäller inom 0,01 N för F.
- **Slagen och källorna** (planen 6.1 och 6.3): en automatisk beräkning hämtar kedjan (Sammanslagningen), isspannet (Spannet), antal spann (Normalspannet) och islasten (ByggPM) ur `Linked`. En manuell har bara egna värden och förvalen.
  Tom egen text betyder att källan eller förvalet gäller. Förvalen är intervall 5 m, islast 10 N/m (`kDefaultIce`) och 11 spann.
  - **En automatisk beräkning räknar bara spannets längd:** minsta och största isspann är alltid spannets längd och intervallet förvalet. Egna värden där gäller inte, `setOwn` tar inte emot dem och `inputFields` ger bara kedjan, islasten och antal spann.
  - **Islasten:** egen text, annars ByggPM-värdet när `hasByggPmIce` (en automatisk beräkning och en ifylld `Linked::byggPmIceText`), annars 10. Ett ByggPM-värde som `acceptField` inte godtar ger tom text och Missing. En manuell beräkning använder aldrig ByggPM.
  - **Valen:** "20 N/m" och "30 N/m" skriver "20" och "30". "10 N/m (förval)" skriver "10" när ByggPM finns, annars töms texten. "ByggPM" och Delete (`setOwn` med tom text) ger ByggPM-värdet tillbaka, eller förvalet 10 N/m när det saknas.
  - **Kopian** (`copyOf`) är alltid manuell, och alla värden som gäller, också ByggPM-värdet, blir egna.
- **Upplysningar:** Missing och Error ger inget resultat, Warning ger resultat. Texterna står i planen 7.7. Raderna har `Issue::row` ≥ 0.
- **Rena funktioner:** inget tillstånd, ingen I/O. Resultatet lagras aldrig utan räknas om från indata.
