# Brytvinkel i Stolptabell efter

- **Datum:** 2026-11-30.
- **Status:** rekommendationerna i avsnitt 0 och 6 gäller direkt (användaren vill inte få frågor nu).
- **Version:** 0.7.0 ändras inte. Ingen commit.
- **Grund:** arbetskatalogen med de okommitterade ändringarna för Koordinat Z FAS2 (`2026-11-30_Koordinat_Z_fas2.md`).
- **Användaren:** "Brytvinkel. Den sätts in mellan Avstånd föregående och Ah. Det den gör är att beräkna vinkeln som blir mellan stolparnas position N, E."

---

## 0. Beslut

**Ändring efter handtestet (2026-11-30), går före B8 och B10:** ett uträknat värde ska ha glyfen för det. En cell med en brytvinkel får Σ-bilden (`StockIcon::Sum`) och tooltipen "Räknad ur koordinaterna: …", som Spannlängd ur koordinaterna. En tom cell får ingen bild.

**Ändring efter handtestet (2026-11-30):** Koordinat N, E, Z mark och Z FAS2 visas och kopieras med minst tre decimaler i Stolptabell före och efter (`poletable::isCoordinateColumn`, `displayText`, `copyText`). Fler decimaler står kvar, och den lagrade texten ändras inte. En koordinat som bekräftas som den visas sparas inte om.

| # | Beslut | Motivering |
|---|---|---|
| B1 | Bara i Stolptabell efter, mellan Avstånd föregående och Ah. | Före behåller sina åtta kolumner i Excel-ordningen för inklistring och import från Banken. Efter används för sammanslagningen. |
| B2 | Uträknad kolumn, inget fält: `poletable::kBreakAngle` (11) står i `afterColumns()` men ligger utanför `kFieldCount`. `PoleRow` får inget nytt fält. | Allt som går till `kFieldCount` hoppar över kolumnen utan ny kod: `acceptField`, `applyEdits`, `isEmptyRow`, `compareAfter`, `restoreFromBefore`, `cellLook` och projektdatabasen. Bara `PoleGrid` behöver känna till den. |
| B3 | Sparas inte i projektet, och ingen migrering behövs. | Värdet räknas ur N och E. |
| B4 | Enheten är gon, med två decimaler. | Banken har enheten gon, och gon är förval i Sammanslagning. Stolptabell 130 kV avrundar till två decimaler. |
| B5 | Plus är höger och minus vänster, i tabellens ordning. | Banken har rubriken "-=V.V +=H.V". Stolptabell 130 kV skriver "VH=" för plus och "VV=" för minus. |
| B6 | Skrivskyddad: `Editor::None`, också i `setReadOnly`. Ingen inklistring, ingen Delete och ingen Kopiera från Stolptabell före. | Värdet är uträknat. |
| B7 | Räknas om vid varje ändring. `PoleGrid` räknar ur sina rader i `fill` och `applyLooks`, som `coordinateSpans`. | En ändrad N eller E ändrar vinkeln på stolpen och dess grannar. |
| B8 | Jämförs inte med före. Filtret, Visa förändrade och Linhöjder påverkas inte. Cellen får radens ton och ingen tooltip. | Ändrade N och E syns redan. Annars skulle en ändrad stolpe färga sina grannar. |
| B9 | Ctrl+C kopierar texten som den visas. Inklistring följer positionen, och kolumnen tar inte emot något (`isInput` är falskt). | Ett block ur efter kan klistras tillbaka på samma plats. |
| B10 | Rubriken är "Brytvinkel" / "(gon)" med en tooltip (2.4). Ingen Σ-bild och ingen egen färg. `efterInfo` ändras inte. | Enheten måste synas, eftersom gon och grader lätt förväxlas. |

---

## 1. Formel och enhet

### 1.1 Källor i `ref/`

- **`ref/Stolptabell.xlsm`** (Banken, version 6):
  - O13 och Y12 har rubriken "Brytvinkel -=V.V +=H.V" med enheten gon.
  - Kolumnerna I, J och K är N, E och H.
- **`ref/vba/5420_Verktyg/Dolda_vinklar_SvK_20131216.bas`:**
  - Rad 62–69 räknar vinkeln i gon ur koordinaterna: `TECKEN · (200 − 200/π · ArcCos(cosinussatsen)) · −1`. Tecknet blir plus vid högersväng.
  - Rad 97–111 ger "Saknas koordinater".
  - Rad 52 hoppar över den första och den sista stolpen.
- **`ref/vba/5420_Verktyg/Stolptabell_130kV_20150410.bas`:**
  - Rad 865–871 skriver plus som "VH=" och minus som "VV=", med `Round(…, 2)`.
- **`ref/vba/5420_Verktyg/Linber_Smsl_20160421.bas`:**
  - Rad 885–919 och 9787–9808 låter Sammanslagning visa gon, grader eller radianer. Gon är förvalt.

### 1.2 Formeln (`automode::breakAngles`)

Raderna gås igenom i tabellens ordning. För stolpen *i* är *p* och *n* de närmaste raderna ovanför och nedanför som inte är helt tomma (`poletable::isEmptyRow`).

- ΔN₁ = Nᵢ − Nₚ och ΔE₁ = Eᵢ − Eₚ.
- ΔN₂ = Nₙ − Nᵢ och ΔE₂ = Eₙ − Eᵢ.
- β = atan2(ΔN₁·ΔE₂ − ΔE₁·ΔN₂, ΔN₁·ΔN₂ + ΔE₁·ΔE₂) · 200/π gon.

β är bäringen *i→n* minus bäringen *p→i*, där bäringen räknas medurs från norr. Den ligger i (−200, 200]. β avrundas till två decimaler med `std::round(β·100)/100`, och −200 skrivs som 200.

Cellen är tom (`std::nullopt`) när:

- stolpen är den första eller den sista som inte är helt tom,
- stolpen, *p* eller *n* saknar N eller E eller har ogiltig text där (`poletable::numberValue`); en rad med bara Stolpnr bryter alltså kedjan,
- två av de tre punkterna sammanfaller,
- raden är helt tom.

Värdet visas med `polegrid::computedSpanText(β, group)`, med två decimaler och decimalkomma. Urklippet får samma text utan gruppering.

Kalkyl avviker på två ställen från Dolda vinklar. Avvikelserna står i `libs/autoMode/CLAUDE.md`, och inget PM behövs.

1. När föregående stolpe och stolpen har samma N delar Excel med noll. Kalkyl räknar ut vinkeln.
2. När linjen vänder helt ger Excel 0. Kalkyl ger 200.

---

## 2. Filändringar

### 2.1 `libs/poleTable`

- **`pole_table.h`:** efter `kFieldCount` kommer `inline constexpr int kBreakAngle = 11;` och `static_assert(kBreakAngle >= kFieldCount, …)`. Kommentarerna till konstanterna och till `afterColumns` får en mening om den uträknade kolumnen.
- **`pole_table.cpp`:** `afterColumns()` blir `{kPole, kNorth, kEast, kHeight, kZFas2, kSpan, kBreakAngle, kAh, kAv, kAv2, kAv3, kLkl}`. `columnName(kBreakAngle)` är fortfarande tom.

### 2.2 `libs/autoMode`

- **`auto_mode.h`:** `std::vector<std::optional<double>> breakAngles(const std::vector<poletable::PoleRow>& rows);` direkt efter `coordinateSpans`, med en kommentar på 2–5 rader.
- **`auto_mode.cpp`:** implementationen enligt 1.2, med `std::numbers::pi`.

### 2.3 `libs/poleGrid`

- **`PoleLooks`:** får `std::vector<std::optional<double>> breakAngles;`, som `PoleGrid` räknar själv i `fill` och `applyLooks`.
- **`baseShape()`:** `isInput` blir falskt för fält `>= kFieldCount`.
- **`setReadOnly()`:** en kolumn med fält `>= kFieldCount` får alltid `Editor::None`.
- **`fill()` och `applyLooks()`:** räknar `looks_.breakAngles` bredvid `coordinateSpans`. `applyLooks` skriver cellen i brytvinkelkolumnen för varje stolprad som inte är en grå rad.
- **`committed()`:** returnerar tidigt för fält `>= kFieldCount`.
- **`cellText()`:** för `kBreakAngle` ger den `computedSpanText(*v, group)`, eller tom text om värdet saknas.
- **Utan ändring:** `cellLook` (som redan ger bara radens ton utanför fälten), `copyText`, `baseColor` och `addMenuItems`.

### 2.4 `src/windows/main_window.glazeui`

- **`efterGrid`:** direkt före `{.text = "Ah"` kommer
  `{.text = "Brytvinkel\n(gon)", .width = 80, .align = glaze::Align::Right, .sizing = glaze::ColumnSizing::AutoMin, .toolTip = "Linjens brytvinkel vid stolpen i gon, räknad ur Koordinat N och E för föregående, denna och nästa stolpe. Plus är högervinkel och minus vänstervinkel i tabellens ordning. Tom för första och sista stolpen och när någon av de tre saknar koordinater. Kan inte ändras."},`
- **Redigerare:** 6 får `Editor::None`, 7–10 får `Text` och 12 får `Button`.
- **Index i efter:** 0 Stolpnr, 1 N, 2 E, 3 Z mark, 4 Z FAS2, 5 Avstånd föregående, 6 Brytvinkel, 7 Ah, 8–10 Av Fas1–3, 11 LKL, 12 radera.

### 2.5 Utan ändring

`main_window.cpp`, `main_window.h`, `stolpGrid`, `efterInfo`, `libs/projectdb`, `libs/poleView`, `libs/lineHeight`, `libs/sheetGrid`, `libs/poleImport` och `libs/tableText`.

---

## 3. Implementering

En Sonnet-agent räcker. Den äger:

- `libs/poleTable/*`, `libs/autoMode/*`, `libs/poleGrid/*` och `libs/CLAUDE.md`,
- `src/windows/main_window.glazeui` och `src/windows/CLAUDE.md`,
- `tests/poletable_test.cpp`, `tests/automode_test.cpp`, `tests/polegrid_test.cpp` och `tests/CLAUDE.md`.

Agenten bygger i `build-brytvinkel` med MSYS2:s cmake och tar bort katalogen efteråt.

### Testfall

**`automode_test.cpp`, `testBreakAngles()`:**

1. **Kedja** med (N, E):

   | Stolpe | N, E | Brytvinkel |
   |---|---|---|
   | A | 0, 0 | tom |
   | B | 100, 0 | 0 |
   | C | 200, 0 | +100 |
   | D | 200, 100 | +100 |
   | (helt tom rad) | | tom, hoppas över |
   | E | 100, 100 | −100 |
   | F | 100, 200 | −50 |
   | G | 200, 300 | tom |

2. **Avrundning:** (0, 0), (100, 0), (200, 1) ger 0,64.
3. **SWEREF:** (7047000, 588700), (7047300, 588700), (7047300, 589100) ger +100.
4. **Saknade koordinater:** när X saknar E (eller har N "abc") blir B, X, C och D tomma.
5. **Samma punkt två gånger:** (0, 0), (100, 0), (100, 0), (200, 0) ger tomma värden.
6. **Hel vändning:** (0, 0), (100, 0), (0, 0) ger 200.
7. **Storlek:** tom lista, en rad och två rader. Resultatet har alltid lika många värden som det finns rader.

**`poletable_test.cpp`:**

- `afterColumns()` och `beforeColumns()`.
- `acceptField`, `isNumberColumn` och `columnName` för `kBreakAngle`.
- `field` ger tom text, och `applyEdits` ändrar ingenting.

**`polegrid_test.cpp`, `testBreakAngleColumn()`:**

- Cellen får radens ton och ingen tooltip, också i en Changed-rad.
- `computedSpanText(-12.3456)` ger "-12,35", `computedSpanText(-0.004)` ger "0,00" och `computedSpanText(200)` ger "200,00".

---

## 4. CLAUDE.md

| Fil | Ändring |
|---|---|
| `libs/poleTable/CLAUDE.md` | `kBreakAngle` som uträknad kolumn, och ordningen i efter |
| `libs/autoMode/CLAUDE.md` | `breakAngles`: formel, gon, tecken, när cellen är tom, källor och avvikelser |
| `libs/poleGrid/CLAUDE.md` | Kolumnen Brytvinkel: låst, ingen inklistring, radens ton, jämförs inte |
| `libs/CLAUDE.md` | Raderna för poleTable och autoMode |
| `src/windows/CLAUDE.md` | `efterGrid` får tretton kolumner |
| `tests/CLAUDE.md` | De nya testerna |

Samordnaren uppdaterar `doc/plans/CLAUDE.md`, `TODO.md` och rotens `CLAUDE.md`.

---

## 5. Handtest

1. Stolptabell efter har kolumnen "Brytvinkel" / "(gon)" mellan Avstånd föregående och Ah, och rubriken har en tooltip. Stolptabell före är oförändrad.
2. (0, 0), (100, 0), (100, 100) ger 100,00 på mittraden. (100, −100) ger −100,00, och en rak linje ger 0,00. Den första och den sista raden är tomma.
3. När N på en stolpe ändras räknas vinkeln om direkt, på stolpen och på grannarna. När E töms blir stolpen och båda grannarna tomma.
4. Cellen går inte att ändra, och Delete tömmer den inte. Kopiera från Stolptabell före är släckt.
5. Ett block som kopieras och klistras in på samma plats hamnar rätt.
6. Brytvinkeln gör inte raden rosa. Filtret, Linhöjder, Infoga rad, Radera rader och de grå raderna fungerar som förut.

---

## 6. Öppna frågor (rekommendationen gäller)

| # | Fråga | Rekommendation |
|---|---|---|
| Ö1 | Ska kolumnen finnas också i före? | Nej (B1). Den kan läggas till senare. |
| Ö2 | Ska enheten gå att välja? | Nej, alltid gon (B4). |
| Ö3 | Hur många decimaler? | Två (B4). |
| Ö4 | Ska vinkeln jämföras med före och färgas? | Nej (B8). |
| Ö5 | Behövs ett PM? | Nej, avvikelserna står i `libs/autoMode/CLAUDE.md`. |
| Ö6 | Behövs en egen text i `efterInfo`? | Nej, rubrikens tooltip räcker. |
| Ö7 | Hoppas en rad med bara Stolpnr över? | Nej, den bryter kedjan. Bara helt tomma rader hoppas över. |
