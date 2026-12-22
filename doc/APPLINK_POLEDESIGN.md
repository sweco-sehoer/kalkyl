# PoleDesign genom AppLink — manual för klientbyggare

PoleDesign (modul-id `com.polemate.poledesign`) erbjuder AppLink-klienter åtta verktyg: katalogen, fackverkstyperna, sträckans stolpar och linor, revisionerna, beräkningen och resultaten. Den här manualen beskriver varje verktyg med argument, svar och fel, reglerna PoleDesign följer, revisionerna och händelserna. Vägen till en modul i allmänhet (kuvertet, `objectKey`, felen som PoleMate själv ger, väntan, prenumerationen) står i PoleMates AppLink-manual, avsnitt 17 "Modulerna", och den här manualen förutsätter den.

## Innehåll

1. [Förutsättningar](#1-förutsättningar)
2. [Ord, ram och mått](#2-ord-ram-och-mått)
3. [Verktygen i korthet](#3-verktygen-i-korthet)
4. [applink.catalog](#4-applinkcatalog)
5. [Fackverkstyperna: applink.latticeTypes.sync och .remove](#5-fackverkstyperna)
6. [Sträckan: applink.route.sync och applink.route.get](#6-sträckan)
7. [applink.state och revisionerna](#7-applinkstate-och-revisionerna)
8. [Beräkningen: applink.calculate och applink.results](#8-beräkningen)
9. [Händelserna](#9-händelserna)
10. [Felen](#10-felen)
11. [Det PoleDesign gör med det klienten skickar](#11-det-poledesign-gör-med-det-klienten-skickar)
12. [Ett genomgånget prov](#12-ett-genomgånget-prov)

---

## 1. Förutsättningar

- PoleMate med AppLink och förmågorna `modules.mcp` och `modules.events` i `hello`.
- Licenskoderna LNK (AppLink) och PDG (PoleDesign). Utan PDG svarar PoleMate `license_missing` och PoleDesign anropas aldrig.
- Ett öppet projekt där modulerna har startat (`modulesReady: true`).
- Sträckorna är luftledningar (`kind: "overheadLine"`) som klienten skapat med `object.sync`, med en profil. PoleDesign arbetar bara med luftledningar.
- Verktygens beskrivningar och JSON Schema för argumenten ger PoleMates `module.describe`. Skicka inga fält utöver dem manualen nämner.

## 2. Ord, ram och mått

**Sträcka** — en luftledning i PoleMate, utpekad med klientens `objectKey`.

**Sektion** — `sectionM`, sträckans horisontella längd i m från första punkten, samma mått som `sections` i `object.get`.

**Stolpe** — en trästolpe (en konstruktion ur PoleDesigns bibliotek, se katalogen) eller en fackverksstolpe (en fackverkstyp som klienten lämnat).

**Lingrupp** — konstruktionens grupp av fästen som en lina läggs i (`group` ≥ 1). En grupp med avspänning åt båda hållen har två positioner (1 och 2), annars position 0. En lingrupp utan fasfäste (bara `earth`-fästen) är en **jordlinegrupp**.

**Lina** — en ledare i en lingrupp, från första till sista stolpen i gruppen. Normalspännvidden a_n, σ0 och mallnumret gäller hela linan och sätts därför per lina, inte per spann. En lina i en jordlinegrupp är en **topplina**.

**Fäste** — upphängningspunkten, kedjans övre ände. Utan kedja sitter ledaren i fästet (en stödisolator).

**Kedja** — hängkedjan (`suspension`) eller spännkedjan (`tension`) i ett fäste. Kedjan hör till stolpen, inte till typen: samma typ kan ha olika kedjor på varje stolpe. En **fri kedja** får sitt läge av beräkningen. En **låst kedja** räknas inte: dess läge är klientens.

**Multipelledare** — fasens ledare tillsammans: enkel, duplex eller triplex (`conductorsPerPhase` 1–3). En **lina i multipelledare** är en av ledarna.

**Längdklass** — ett namn och ett mått i mm, till exempel `LKL467` = 46785. Måttet är längden från marken till origo.

**Origo** — fackverkstypens nollpunkt. Origo ligger längdklassens värde över mark: LKL467 ger origo 46,785 m över mark. Allt i en typ och i kedjornas lägen står i meter relativt origo, utom längdklassernas och fundamentets mm.

**Fundament** — `foundationHeightMm`, var stålet börjar över mark. Det lägger inget till origo.

**RUK** — regel underkant: linjer i typens ram.

**Mallarna** — linans tillstånd för höjder och lägen: `ice` (islastmallen, 0 °C islast vindstilla efter töjning), `staking` (stakningsmallen, högsta temperatur vindstilla efter töjning) och `cold` (köldmallen, lägsta temperatur vindstilla före töjning).

**Mallnummer** — M = b·(2000/a_n)², där b är nedhängningen i normalspännvidden a_n: nedhängningen i ett 2000 m spann. `templateNo` på en lina är stakningsmallens mallnummer.

**a_h** — horisontellt belastad linlängd, (a1 + a2)/2, där a1 och a2 är spannen på var sida om stolpen.

**a_v** — vertikalt belastande linlängd: avståndet mellan linbågarnas lägsta punkter på var sida om stolpen. Den beror på mallen.

**Linhöjd** — linans höjd i ett spann, i stakningsmallen. Kordan dras mellan ledarändarna (kedjornas nedre ände, eller fästet där det inte finns någon kedja). Mitt på kordan mäts d, avståndet ned till linbågen; punkten ligger på nedre tredjedelen, 2/3·d under kordan, och linhöjden är punktens höjd över marken mitt i spannet: h = z_korda − 2/3·d − z_mark. För en lina med flera ledare (faserna) är det medel över ledarna.

**Belastningsfall** — beräkningens lastfall, med namn och text i resultaten.

### Stolpens ram

- x åt höger sett i sektionens riktning (mot växande `sectionM`), y framåt längs ledningen, z upp. Vinklar räknas moturs från +x sett uppifrån.
- Ramen vrids med stolpen till dess bäring. Grannarna är stolparna före och efter längs linorna i lingrupp 1 i stolpen, och längs sträckan när stolpen inte har någon lina i lingrupp 1.
- **Fackverksstolpe:** i linans första och sista stolpe går y längs spannet mot växande sektion. I en inre stolpe står ramen vinkelrätt mot bisektrisen, och y pekar framåt. En fackverksstolpe vänds inte i en högersväng eller i linans sista stolpe: +x är höger sett i sektionens riktning, så att ett fäste står på samma sida längs hela ledningen. Det gäller också en inre stolpe vars grannar ligger exakt på en rät linje: y pekar alltid framåt längs ledningen. `bearingDeg` i resultaten visar hur ramen står.
- **Trästolpe:** ramen följer konstruktionens bäring i PoleDesign: i linans sista stolpe och i en vinkelstolpe i högersväng pekar y bakåt. Resultaten har inga kedjor för en trästolpe.
- `bearingDeg` i `applink.results` är stolpens bäring efter beräkningen: riktningen för +y, i grader från nord medurs, i projektets koordinatsystem. En punkt (x, y, z) i stolpens ram ligger i världen på
  (e, n) + x · (cos b, −sin b) + y · (sin b, cos b), höjden `groundZ` + `originHeightM` + z, med b = `bearingDeg`.
- Resultatens lägen, vinklar och krafter står i stolpens ram.

### Måtten och formerna

- Meter (m); millimeter där namnet slutar på `Mm`; kilogram (`massKg`); newton (N); newton per meter (`NPerM`); megapascal (`MPa`); grader (`Deg`); kvadratmillimeter (`Mm2`); kilovolt (`Kv`).
- Tal med decimalpunkt i JSON. `null` = värdet finns inte.
- `e`, `n` och `groundZ` står i **projektets koordinatsystem** (`project.epsg` i `project.info`), inte i klientens `crs`: PoleMate räknar inte om modulens svar.

### Nycklarna

- Klientens nycklar för stolpar och linor är text, inte tom, och unika inom anropet.
- Prefixet `pdg-` är PoleDesigns. En stolpe eller lina som användaren lagt till i PoleDesign får nyckeln `pdg-<n>` första gången AppLink läser sträckan, och står med den i svaren. Klienten får skicka tillbaka en sådan nyckel men aldrig hitta på en ny `pdg-`-nyckel.

## 3. Verktygen i korthet

| Verktyg | Gör | Skriver | Väntar (pending) | Jobb |
|---|---|---|---|---|
| `applink.catalog` | Trästolparna, längdgränserna, fackverkstyperna och linorna | nej | första gången | nej |
| `applink.latticeTypes.sync` | Skapar och ändrar fackverkstyper | ja | ja | nej |
| `applink.latticeTypes.remove` | Tar bort fackverkstyper | ja | nej | nej |
| `applink.route.sync` | Sätter sträckans stolpar och linor (hela tillståndet) | ja | när trästolpar hämtas | nej |
| `applink.route.get` | Sträckan som PoleDesign har den | nej | nej | nej |
| `applink.state` | Revisionerna, billigt | nej | nej | nej |
| `applink.calculate` | Startar beräkningen | ja | nej | ja: händelsen `calculated` |
| `applink.results` | Resultaten | nej | nej | nej |

Gäller alla verktyg:

- **Läget prövas först.** Medan PoleDesign kontrollerar eller läser projektets data svarar varje verktyg `busy` med `retryAfterMs` 500. Vilar PoleDesign (projektets data är äldre och har inte uppgraderats, är nyare än PoleDesign eller gick inte att läsa) svarar varje verktyg `invalid_state` med texten.
- **Bara titta:** de fyra verktyg som skriver (`latticeTypes.sync`, `latticeTypes.remove`, `route.sync`, `calculate`) svarar `view_only` när projektet är öppnat med Bara titta, eller när PoleMate nekat en skrivning. Läsverktygen svarar som vanligt.
- **Väntan:** ett verktyg som svarar att det inte är klart frågas igen av PoleMate, var 200:e ms i högst 60 s. Klienten ser bara det färdiga svaret, eller `module_error` med `details.reason` `"timeout"`.
- **Storleken:** ett anrop och ett svar är vardera högst 4 MiB. Ett svar som blir större ger `limit_exceeded` med `details.bytes`. En stor mesh skickas i ett eget anrop, en typ i taget, eller utan mesh.
- **Pekarna:** felets `path` pekar på fältet i anropet, med `/body` först, till exempel `/body/poles/2/chains/0/end`. Pekarna i manualen står så som klienten får dem.

## 4. applink.catalog

Argument: inga (`{}`).

```json
{"type":"request","id":1,"to":"module:com.polemate.poledesign","op":"applink.catalog","body":{}}
```

Svaret:

```json
{
  "woodPoles": [
    {"name": "Bärlinestolpe 24 kV", "umKv": 24.0, "supportClass": "A", "conductorTypes": ["Belagd", "Obelagd"], "defaultLengthM": 12.0}
  ],
  "woodPoleLengthM": {"min": 8.0, "max": 30.0},
  "latticeTypes": [
    {"name": "B1", "revision": 3, "lengthClasses": [{"name": "LKL467", "mm": 46785}, {"name": "LKL456", "mm": 45623}], "foundationHeightMm": 300}
  ],
  "cables": [
    {"name": "593 mm² FeAl CURLEW", "areaMm2": 593.0, "diameterMm": 31.7, "weightNPerM": 19.4}
  ]
}
```

| Fält | Typ | Innehåll |
|---|---|---|
| `woodPoles[]` | lista | Trästolparna i PoleDesigns bibliotek |
| `woodPoles[].name` | text | Konstruktionens namn: det som anges i `construction` |
| `woodPoles[].umKv` | tal eller null | Konstruktionsspänningen i kV |
| `woodPoles[].supportClass` | text eller null | `"A"` eller `"B"` |
| `woodPoles[].conductorTypes` | lista med text, eller null | Ledartyperna konstruktionen är gjord för: `"Belagd"`, `"Obelagd"` |
| `woodPoles[].defaultLengthM` | tal eller null | Konstruktionens förvalda längd i m |
| `woodPoleLengthM` | `{min, max}` | Trästolparnas kortaste och längsta längd i m (användarens inställning i PoleDesign) |
| `latticeTypes[]` | lista | Fackverkstyperna i projektet, i namnordning |
| `latticeTypes[].revision` | heltal | Typens revision |
| `latticeTypes[].lengthClasses` | lista med `{name, mm}` | Längdklasserna som de står i PoleDesign (användaren kan ha ändrat dem) |
| `latticeTypes[].foundationHeightMm` | heltal | Fundamentets höjd |
| `cables[]` | lista | Linorna. En lina anges med exakt `name` |
| `cables[].areaMm2`, `.diameterMm`, `.weightNPerM` | tal | Arean, diametern och egentyngden per meter |

Första anropet kan ta några sekunder medan PoleDesign läser biblioteket; anropet väntar då (pending).

Fel: bara läget (avsnitt 3).

## 5. Fackverkstyperna

Fackverkstyperna hör till projektet. Klienten skapar, ändrar och tar bort dem. I PoleDesign blir en typ en konstruktion i projektet med typens namn: den syns i profilen, på kartan, i utskriften och i beräkningen som andra konstruktioner, och användaren kan ändra dess längdklasser där.

### applink.latticeTypes.sync

```json
{
  "types": [
    {
      "name": "B1",
      "lines": [[-8.0, 0.0, 0.0, 8.0, 0.0, 0.0], [0.0, 0.0, 0.0, -4.2, 0.0, -46.485], [0.0, 0.0, 0.0, 4.2, 0.0, -46.485]],
      "mesh": {"positions": [0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0], "indices": [0, 1, 2]},
      "lengthClasses": [{"name": "LKL467", "mm": 46785}, {"name": "LKL456", "mm": 45623}],
      "foundationHeightMm": 300,
      "ruk": [[-8.0, 0.0, 0.0, 8.0, 0.0, 0.0]],
      "attachments": [
        {"id": "f1", "group": 1, "position": 0, "role": "phase", "x": -8.0, "y": 0.0, "z": 0.0},
        {"id": "f2", "group": 1, "position": 0, "role": "phase", "x": 0.0, "y": 0.0, "z": 0.0},
        {"id": "f3", "group": 1, "position": 0, "role": "phase", "x": 8.0, "y": 0.0, "z": 0.0},
        {"id": "t1", "group": 2, "position": 0, "role": "earth", "x": -4.0, "y": 0.0, "z": 4.0},
        {"id": "t2", "group": 2, "position": 0, "role": "earth", "x": 4.0, "y": 0.0, "z": 4.0}
      ]
    }
  ]
}
```

| Fält | Typ | Krav | Innehåll |
|---|---|---|---|
| `types` | lista | obligatorisk | Typerna. Tom lista = inget ändras |
| `name` | text | obligatorisk, inte tom | Typens namn, unikt i anropet. Får inte vara namnet på en konstruktion i PoleDesigns bibliotek, eller på en annan konstruktion i projektet som inte är en fackverkstyp ur AppLink. Får inte sluta på `" kedja"` eller `" mesh"`: typens egna recept heter `"<namn> kedja"` och `"<namn> mesh"`, och de namnen får inte heller vara en annan konstruktion |
| `lines` | lista med `[x1, y1, z1, x2, y2, z2]` | valfri, förval `[]` | Linjebilden (ben, strävor, reglar) i m relativt origo, sex ändliga tal per linje |
| `mesh` | `{positions, indices}` | valfri | Trianglar: `positions` tre tal per hörn (m relativt origo), `indices` tre heltal ≥ 0 per triangel, minst en triangel, varje index under antalet hörn |
| `lengthClasses` | lista med `{name, mm}` | obligatorisk, minst en | Namnen inte tomma och unika, `mm` ett heltal > 0. Den första är typens förval |
| `foundationHeightMm` | heltal | valfri, förval 0 | Var stålet börjar över mark, ≥ 0 |
| `ruk` | lista som `lines` | valfri, förval `[]` | Regel underkant |
| `attachments` | lista | valfri, förval `[]` | Fästena, se nedan |

**`attachments[]`:**

| Fält | Typ | Krav | Innehåll |
|---|---|---|---|
| `id` | text | obligatorisk, inte tom | Unikt i typen. Stolparnas kedjor och beräkningens urval pekar på fästet med det |
| `group` | heltal | obligatorisk | Lingruppen, ≥ 1 |
| `position` | heltal | valfri, förval 0 | 0, 1 eller 2. En lingrupp har antingen bara position 0, eller både 1 och 2 |
| `role` | text | obligatorisk | `"phase"` (fasledare) eller `"earth"` (topplina) |
| `x`, `y`, `z` | tal | obligatoriska | Fästets läge i m relativt origo, ändliga tal |

Typen bär inga kedjor: de anges per stolpe (avsnitt 6). En lingrupp med minst ett `phase`-fäste är en fasgrupp, annars en jordlinegrupp.

**Hur typen följer längdklassen.** Fästena, RUK, meshen och linjebilden står relativt origo och flyttar med den: en stolpe med LKL456 i stället för LKL467 har alla fästen 1,162 m lägre. Undantaget är linjebildens fötter: en ändpunkt i `lines` som ligger på fundamentets nivå för någon av typens längdklasser, alltså z = −(mm − foundationHeightMm)/1000 inom 1 mm, står kvar på fundamentet. Benen sträcks eller kortas därmed så att de alltid når fundamentet. I exemplet står benens fötter på z = −46,485 = −(46785 − 300)/1000 och följer därför fundamentet också vid LKL456. RUK följer alltid origo, också en ändpunkt på fundamentets nivå. Meshen är stel: den flyttar med origo och sträcks inte. En mesh med ben ritas därför utan benen, eller för en längdklass i taget.

Svaret: typerna i anropets ordning med sin revision.

```json
{"types": [{"name": "B1", "revision": 3}]}
```

**Regler:**

- Upsert på namnet: typer som inte står med lämnas.
- Allt eller inget. Ett fel ändrar ingenting.
- Anropet väntar (pending) medan typerna byggs.
- En typ som inte ändrats skrivs inte och behåller sin revision. Har användaren ändrat typens längdklasser i PoleDesign står de då kvar. En ändrad typ skrivs med klientens längdklasser.
- En ändrad typ höjer typens revision och revisionen på varje sträcka med en stolpe av typen (stolparnas egna revisioner står kvar), och varje sådan sträcka som PoleDesign följer får händelsen `changed` (avsnitt 7 och 9).

**Fel** (`invalid_argument` om inget annat står):

| När | Pekaren |
|---|---|
| `types` saknas eller är inte en lista | `/body/types` |
| Ett fält har fel sort: text, tal, heltal, lista eller objekt (`"Värdet ska vara ett heltal"` och liknande), eller ett obligatoriskt fält saknas (`"Fältet lengthClasses saknas"`) | fältet, till exempel `/body/types/0/lengthClasses/0/mm` |
| En linje har inte sex tal | `/body/types/<i>/lines/<j>` |
| Typens innehåll bryter en regel: tomt namn, ett namn som slutar på `" kedja"` eller `" mesh"`, ingen längdklass, ett klassnamn som saknas eller finns två gånger, `mm` ≤ 0, `foundationHeightMm` < 0, ett fästes `id` som saknas eller finns två gånger, `group` < 1, `position` utanför 0–2, `role` som inte är `phase` eller `earth`, ett tal som inte är ändligt, en lingrupp som blandar position 0 med 1 eller 2 eller har bara en av 1 och 2, en mesh med fel antal tal, utan trianglar eller med ett index utanför hörnen. Texten börjar med typens namn, till exempel `"Typen 'B1': Lingrupp 1 blandar position 0 med position 1 eller 2."` | `/body/types/<i>` |
| Samma namn två gånger i anropet | `/body/types/<i>/name` |
| Namnet finns i PoleDesigns bibliotek | `/body/types/<i>/name` |
| Namnet är redan en annan konstruktion i projektet | `/body/types/<i>/name` |
| Typens kedje- eller meshrecept (`"<namn> kedja"`, `"<namn> mesh"`) är en konstruktion i biblioteket eller en annan konstruktion i projektet | `/body/types/<i>/name` |
| Typen går inte att bygga | `/body/types/<i>` |

### applink.latticeTypes.remove

```json
{"names": ["B3", "B4"]}
```

| Fält | Typ | Krav | Innehåll |
|---|---|---|---|
| `names` | lista med text | obligatorisk | Fackverkstypernas namn. Tom lista = inget tas bort |

Svaret: namnen i anropets ordning, utan dubbletter.

```json
{"removed": ["B3", "B4"]}
```

Allt eller inget. Felen prövas i den här ordningen, och inget tas bort:

| Kod | När | Pekaren | `details` |
|---|---|---|---|
| `invalid_argument` | `names` saknas eller är inte en lista | `/body/names` | — |
| `invalid_argument` | Ett namn är inte text | `/body/names/<i>` | — |
| `invalid_argument` | Ett eller flera namn är inte en fackverkstyp ur AppLink i projektet | `/body/names/<i>` (det första) | `{"unknown": [...]}` |
| `invalid_argument` | Ett namn finns i PoleDesigns bibliotek | `/body/names/<i>` (det första) | — |
| `invalid_state` | En typ används av någon stolpe, på någon sträcka och i någon designversion, också en stolpe som användaren placerat i PoleDesign | `/body/names/<i>` (det första) | `{"inUse": [...]}` |

## 6. Sträckan

### applink.route.sync

Anropet bär sträckans hela tillstånd i den aktiva designversionen. Det som står med blir sträckan, och en stolpe eller lina som inte står med tas bort.

```json
{
  "objectKey": "ledning-400",
  "baseRevision": 0,
  "poles": [
    {
      "key": "P1", "sectionM": 0.0, "construction": "B1", "lengthClass": "LKL467",
      "chains": [
        {"attachment": "f1", "kind": "tension", "lengthM": 5.2, "massKg": 310.0, "locked": false},
        {"attachment": "f2", "kind": "tension", "lengthM": 5.2, "massKg": 310.0, "locked": false},
        {"attachment": "f3", "kind": "tension", "lengthM": 5.2, "massKg": 310.0, "locked": false}
      ]
    },
    {
      "key": "P2", "sectionM": 412.5, "construction": "B1", "lengthClass": "LKL456",
      "chains": [
        {"attachment": "f1", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": false},
        {"attachment": "f2", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": true, "swingDeg": {"transverse": 5.0}},
        {"attachment": "f3", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": true, "end": {"x": 8.0, "y": 0.0, "z": -4.05}},
        {"attachment": "t1", "kind": "suspension", "lengthM": 0.2, "massKg": 4.0, "locked": true},
        {"attachment": "t2", "kind": "suspension", "lengthM": 0.2, "massKg": 4.0, "locked": true}
      ]
    },
    {"key": "P3", "sectionM": 810.0, "construction": "B1"},
    {"key": "T4", "sectionM": 1150.0, "construction": "Bärlinestolpe 24 kV", "lengthM": 12.0}
  ],
  "lines": [
    {
      "key": "fas", "group": 1, "fromPole": "P1", "toPole": "P3",
      "cable": "593 mm² FeAl CURLEW", "templateNo": 500, "sigma0MPa": null, "anM": null,
      "clearanceM": [7.0], "localIce": [{"fromPole": "P1", "toPole": "P2", "templateNo": 450}],
      "conductorsPerPhase": 3, "spacingMm": 450
    },
    {
      "key": "topp", "group": 2, "fromPole": "P1", "toPole": "P3",
      "cable": "593 mm² FeAl CURLEW", "templateNo": 520
    }
  ]
}
```

| Fält | Typ | Krav | Innehåll |
|---|---|---|---|
| `objectKey` | text | obligatorisk | Sträckan |
| `baseRevision` | heltal ≥ 0 | valfri, förval 0 | Sträckans revision i klientens senaste svar från PoleDesign (se Regler) |
| `poles` | lista | obligatorisk, också tom | Stolparna |
| `lines` | lista | obligatorisk, också tom | Linorna |

**`poles[]`:**

| Fält | Typ | Krav | Innehåll |
|---|---|---|---|
| `key` | text | obligatorisk | Klientens nyckel |
| `sectionM` | tal | obligatorisk | Sektionen i m. Inom sträckan, med 0,01 m marginal i ändarna. Två stolpar i anropet får inte stå på samma sektion |
| `construction` | text | obligatorisk | Trästolpens namn ur katalogen, eller fackverkstypens namn |
| `lengthClass` | text | fackverk, valfri | Längdklassens namn i typen. Utelämnad: typens första klass för en ny stolpe och när stolpen byter konstruktion, annars oförändrad |
| `lengthM` | tal > 0 | trästolpe, valfri | Längden i m. Utelämnad: konstruktionens längd (minst `woodPoleLengthM.min`) för en ny stolpe och när stolpen byter konstruktion, annars oförändrad. Längden prövas inte mot `woodPoleLengthM` |
| `chains` | lista | fackverk, valfri | Kedjorna, högst en per fäste. Ett fäste utan kedja har ledaren i fästet. Listan ersätter stolpens kedjor: utelämnad eller tom = inga kedjor |

En trästolpe har sina kedjor i konstruktionen: `chains` och `lengthClass` anges inte för den. En fackverksstolpe har ingen `lengthM`.

**`chains[]`:**

| Fält | Typ | Krav | Innehåll |
|---|---|---|---|
| `attachment` | text | obligatorisk | Fästets `id` i typen |
| `kind` | text | obligatorisk | `"suspension"` (hängkedja) eller `"tension"` (spännkedja) |
| `lengthM` | tal ≥ 0 | obligatorisk | Kedjans längd, från fästet till ledaren |
| `massKg` | tal ≥ 0 | obligatorisk | Kedjans massa |
| `locked` | sant/falskt | valfri, förval `false` | `false` = fri kedja: beräkningen ger dess läge. `true` = låst kedja: den räknas inte, och läget är klientens |
| `end` | `{x, y, z}` | bara låst kedja, valfri | Ledarens läge vid kedjans nedre ände, i stolpens ram, m relativt origo. Avståndet \|end − fästets läge\| ska vara `lengthM` inom 0,01 m |
| `swingDeg` | `{transverse, longitudinal}` | bara låst kedja, valfri | Lutningen från lodlinjen i grader: `transverse` (obligatorisk i objektet) positiv mot +x, `longitudinal` (förval 0) positiv mot +y. Änden = fästet + lengthM · v/‖v‖ med v = (tan transverse, tan longitudinal, −1) |

En låst kedja utan `end` och `swingDeg` hänger lodrätt. Beräkningen räknar en låst kedja som en stödisolator i kedjans nedre ände, med kedjans tyngd kvar.

En kedja i ett fäste med role `"earth"` (jordlinefäste) är högst 0,2 m lång: `lengthM`, eller avståndet till `end` när `end` är givet.

**`lines[]`:** en post per lina.

| Fält | Typ | Krav | Innehåll |
|---|---|---|---|
| `key` | text | obligatorisk | Klientens nyckel |
| `group` | heltal ≥ 1 | obligatorisk | Lingruppen. Den ska finnas i varje stolpe som linan går genom, och gäller i alla dem |
| `fromPole`, `toPole` | text | obligatoriska | Linans första och sista stolpe (klientens nycklar), två olika stolpar i `poles`. Linan går genom alla stolpar vars sektion ligger mellan dem |
| `cable` | text | obligatorisk | Linans namn, exakt som i katalogen |
| `templateNo` | tal > 0 | obligatorisk | Stakningsmallens mallnummer. Används som det är och går före σ0 |
| `sigma0MPa` | tal > 0 eller null | valfri | σ0, jämviktspåkänningen. Används inte när mallnumret är angivet, och `templateNo` är alltid angivet genom AppLink: beräkningen räknar fram σ0 ur mallen, och `applink.results` ger den. Värdet sparas på linan och gäller om användaren sätter linans mall på automatisk i PoleDesign. Utelämnad eller null = inget värde sparas |
| `anM` | tal > 0 eller null | valfri | Normalspännvidden a_n. Utelämnad eller null = beräkningen räknar fram den |
| `clearanceM` | lista med tal ≥ 0 | valfri | Frihöjderna i m. Profilen ritar en kurva under stakningsmallen per värde. Utelämnad: `[5.0]` för en ny lina, oförändrad för en befintlig; `[]` tömmer. En topplina har inga frihöjder (se nedan) |
| `localIce` | lista | valfri | De lokala islastmallarna per spann (se nedan). Utelämnad: inga för en ny lina, oförändrade för en befintlig; `[]` tömmer |
| `conductorsPerPhase` | 1, 2, 3 eller `"single"`, `"duplex"`, `"triplex"` | valfri, förval 1 | Multipelledaren. Utelämnad = 1, också för en befintlig lina |
| `spacingMm` | tal | valfri, förval 300 | Avståndet mellan linorna i multipelledaren. Ska vara > 0 när `conductorsPerPhase` > 1; vid en ledare godtas vilket värde som helst, och ett värde ≤ 0 lämnar linans. Utelämnat = 300, också för en befintlig lina. Värdet sparas och visas i PoleDesign; beräkningen använder det inte |

**`localIce[]`:** `{"fromPole", "toPole", "templateNo"}`, alla obligatoriska: två stolpar som följer på varandra på linan (i vilken ordning som helst) och spannets mallnummer M (> 0). Profilen och utskriften ritar på varje sådant spann en extra båge, mallens parabel med M genom stakningsbågens ändar. Beräkningen räknar ingenting för den lokala islastmallen, och `applink.results` har inget om den. Ett spann får stå en gång.

**Topplinor.** En lina vars grupp är en jordlinegrupp i alla stolpar den går genom är en topplina. Den får spänningsnivån Jordlina i PoleDesign, och den har inga frihöjder och inga lokala islastmallar: `clearanceM` utelämnad eller `[]` tömmer frihöjderna, och en lista med värden nekas; `localIce` med poster nekas. En faslina som tidigare var en topplina får ledningens spänningsnivå.

**Regler:**

- Allt eller inget. Ett fel ändrar ingenting.
- `poles` och `lines` är obligatoriska, också tomma, så att en utelämnad lista aldrig tömmer sträckan av misstag. En sync med tomma `poles` och `lines` tömmer sträckans aktiva designversion. Andra designversioner rörs inte.
- Argumenten prövas före `baseRevision`: ett fel i argumenten ger `invalid_argument` också när revisionen är gammal.
- `baseRevision` är sträckans revision i klientens senaste svar från PoleDesign. Utelämnad eller 0 betyder att klienten inte sett någon PoleDesign-data på sträckan. Har PoleDesign stolpar eller linor på sträckans aktiva designversion och `baseRevision` är 0, eller är PoleDesigns revision högre än `baseRevision`, blir det `conflict`: hämta med `applink.route.get`, slå ihop och synka igen med den nya revisionen. En sträcka utan stolpar och linor ger aldrig `conflict`.
- En sync som inte ändrar något behåller revisionen och ger inget `changed`. Svaret bär den revision sträckan redan har.
- Klienten placerar stolparna. PoleDesign flyttar dem inte till en brytpunkt.
- En lina får inte gå genom en stolpe där dess grupp har två positioner (linan ska sluta där).
- En trästolpe ur biblioteket som inte finns i projektet hämtas till projektet först; anropet väntar (pending) under tiden. En kabel ur katalogen kopieras till projektet.
- Har sträckan ingen designversion skapas standardversionen (Rev 1).
- En stolpe som användaren gett en konstruktion som varken är en trästolpe eller en fackverkstyp ur AppLink kan inte skickas tillbaka: den ger `invalid_argument`. Utelämnas den tas den bort.

Svaret: sträckans revision, designversionen och revisionen per stolpe (efter sektion) och lina.

```json
{"objectKey": "ledning-400", "revision": 18, "designRevision": 1,
 "poles": [{"key": "P1", "revision": 18}, {"key": "P2", "revision": 18}, {"key": "P3", "revision": 18}, {"key": "T4", "revision": 18}],
 "lines": [{"key": "fas", "revision": 18}, {"key": "topp", "revision": 18}]}
```

**Fel** (`invalid_argument` om inget annat står). Formen prövas först, i fältens ordning; sedan reglerna, stolparna i anropets ordning före linorna.

| När | Pekaren |
|---|---|
| `objectKey` saknas | `/body/objectKey` |
| Sträckan är ingen luftledning | `/body/objectKey` |
| `baseRevision` är inte ett heltal, eller är negativ | `/body/baseRevision` |
| `poles` eller `lines` saknas eller är inte en lista | `/body/poles`, `/body/lines` |
| En post är inte ett objekt, ett obligatoriskt fält saknas eller ett fält har fel sort | fältet, till exempel `/body/poles/1/sectionM` |
| `kind` är inte `suspension` eller `tension` | `/body/poles/<i>/chains/<j>/kind` |
| `conductorsPerPhase` är inte 1–3 eller `single`, `duplex`, `triplex` | `/body/lines/<i>/conductorsPerPhase` |
| En nyckel saknas (tom), finns två gånger, eller börjar med `pdg-` utan att finnas på sträckan | `/body/poles/<i>/key`, `/body/lines/<i>/key` |
| Sektionen är inte ändlig eller ligger utanför sträckan | `/body/poles/<i>/sectionM` |
| Konstruktionen finns inte som trästolpe eller fackverkstyp, eller är varken det ena eller andra | `/body/poles/<i>/construction` |
| `lengthClass` eller `chains` på en trästolpe | `/body/poles/<i>/lengthClass`, `.../chains` |
| `lengthM` ≤ 0 på en trästolpe, eller `lengthM` på en fackverksstolpe | `/body/poles/<i>/lengthM` |
| En längdklass som inte finns i typen | `/body/poles/<i>/lengthClass` |
| Ett fäste som inte finns i typen, eller två kedjor i samma fäste | `/body/poles/<i>/chains/<j>/attachment` |
| `lengthM` eller `massKg` negativ eller inte ändlig | `.../chains/<j>/lengthM`, `.../massKg` |
| `end` och `swingDeg` på samma kedja | `/body/poles/<i>/chains/<j>` |
| `end` eller `swingDeg` på en fri kedja, eller inte ändliga tal | `.../chains/<j>/end`, `.../swingDeg` |
| \|end − fästets läge\| skiljer sig mer än 0,01 m från `lengthM` | `.../chains/<j>/end` |
| En kedja över 0,2 m i ett jordlinefäste | `.../chains/<j>/lengthM`, eller `.../end` när `end` är givet |
| `fromPole` eller `toPole` finns inte i `poles` | `/body/lines/<i>/fromPole`, `.../toPole` |
| `fromPole` och `toPole` är samma stolpe | `/body/lines/<i>/toPole` |
| `group` < 1, gruppen finns inte i en stolpe linan går genom, eller har två positioner i en inre stolpe av linan | `/body/lines/<i>/group` |
| Kabeln finns inte i katalogen | `/body/lines/<i>/cable` |
| `templateNo` ≤ 0, `sigma0MPa` ≤ 0 eller `anM` ≤ 0 | fältet |
| `spacingMm` ≤ 0 när `conductorsPerPhase` > 1 | `/body/lines/<i>/spacingMm` |
| En frihöjd som inte är ett tal ≥ 0 | `/body/lines/<i>/clearanceM/<k>` |
| Frihöjder på en topplina | `/body/lines/<i>/clearanceM` |
| Lokala islastmallar på en topplina | `/body/lines/<i>/localIce` |
| Ett par i `localIce` som inte är ett spann på linan, eller samma spann två gånger | `/body/lines/<i>/localIce/<j>` |
| `localIce[].templateNo` saknas eller ≤ 0 | `/body/lines/<i>/localIce/<j>/templateNo` |
| `conflict` (klienten får `module_error` med `details.code` `"conflict"`, utan pekare): `baseRevision` är 0 när PoleDesign har stolpar eller linor på sträckan, eller lägre än PoleDesigns revision | — |
| `invalid_state`: sträckan har ingen profil i PoleMate | — |
| `invalid_state`: sträckans aktiva designversion är låst i PoleDesign | — |
| `invalid_state`: en trästolpe gick inte att hämta ur biblioteket, eller en kabel gick inte att kopiera till projektet | — |

### applink.route.get

```json
{"objectKey": "ledning-400"}
```

| Fält | Typ | Krav |
|---|---|---|
| `objectKey` | text | obligatorisk |

Svaret är sträckan som PoleDesign har den i den aktiva designversionen, i samma form som `applink.route.sync` med `revision` på sträckan och på varje stolpe och lina. Ändringar som användaren gjort i PoleDesign finns med.

```json
{
  "objectKey": "ledning-400", "revision": 19, "designRevision": 1,
  "poles": [
    {"key": "P1", "revision": 18, "sectionM": 0.0, "construction": "B1", "lengthClass": "LKL467",
     "chains": [{"attachment": "f1", "kind": "tension", "lengthM": 5.2, "massKg": 310.0, "locked": false},
                {"attachment": "f2", "kind": "tension", "lengthM": 5.2, "massKg": 310.0, "locked": false},
                {"attachment": "f3", "kind": "tension", "lengthM": 5.2, "massKg": 310.0, "locked": false}]},
    {"key": "P2", "revision": 18, "sectionM": 412.5, "construction": "B1", "lengthClass": "LKL456",
     "chains": [{"attachment": "f1", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": false},
                {"attachment": "f2", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": true,
                 "swingDeg": {"transverse": 5.0, "longitudinal": 0.0}},
                {"attachment": "f3", "kind": "suspension", "lengthM": 4.05, "massKg": 220.0, "locked": true,
                 "end": {"x": 8.0, "y": 0.0, "z": -4.05}},
                {"attachment": "t1", "kind": "suspension", "lengthM": 0.2, "massKg": 4.0, "locked": true},
                {"attachment": "t2", "kind": "suspension", "lengthM": 0.2, "massKg": 4.0, "locked": true}]},
    {"key": "pdg-7", "revision": 19, "sectionM": 600.0, "construction": "B1", "lengthClass": "LKL467", "chains": []},
    {"key": "P3", "revision": 18, "sectionM": 810.0, "construction": "B1", "lengthClass": "LKL467", "chains": []},
    {"key": "T4", "revision": 18, "sectionM": 1150.0, "construction": "Bärlinestolpe 24 kV", "lengthM": 12.0}
  ],
  "lines": [
    {"key": "fas", "revision": 19, "group": 1, "fromPole": "P1", "toPole": "P3", "cable": "593 mm² FeAl CURLEW",
     "sigma0MPa": null, "anM": null, "templateNo": 500.0, "clearanceM": [7.0],
     "localIce": [{"fromPole": "P1", "toPole": "P2", "templateNo": 450.0}], "conductorsPerPhase": 3, "spacingMm": 450.0},
    {"key": "topp", "revision": 19, "group": 2, "fromPole": "P1", "toPole": "P3", "cable": "593 mm² FeAl CURLEW",
     "sigma0MPa": null, "anM": null, "templateNo": 520.0, "clearanceM": [], "localIce": [],
     "conductorsPerPhase": 1, "spacingMm": 300.0}
  ]
}
```

- Stolparna står efter sektion, linorna i den ordning de skapades.
- `designRevision`: numret på den aktiva designversionen, `null` när sträckan ännu inte har någon (den skapas av första `applink.route.sync`). Då är `revision` 0 och listorna tomma.
- En fackverksstolpe har `lengthClass` (`null` när stolpen ingen klass har; en klass som tagits bort ur typen står som `"LKL"` följt av mm/100) och `chains`, med `end` eller `swingDeg` bara på en låst kedja som har dem. En låst kedja med `end` har `lengthM` = avståndet från fästet till `end`, och en kedja på ett fäste som inte längre finns i typen står inte med. En trästolpe har `lengthM`.
- Svaret är det PoleDesign har. Det användaren ändrat i PoleDesign kan ligga utanför `applink.route.sync`:s regler: en klass som tagits bort ur typen, eller en topplinekedja längre än 0,2 m. Skickas en sådan stolpe tillbaka oförändrad nekas den med `invalid_argument` och pekaren till fältet.
- En stolpe av en fackverkskonstruktion som inte kommer ur AppLink (användaren har valt den i PoleDesign) har `lengthClass` men inga `chains`.
- På en linje: `cable` är `null` när linan saknar kabel. `sigma0MPa` är `null` när inget σ0 är sparat, `anM` `null` när beräkningen räknar fram a_n. `templateNo` är linans mallnummer i PoleDesign: det givna, eller det senast räknade för en lina som användaren satt på automatisk mall (0 när den aldrig räknats); skickar klienten tillbaka linan blir talet givet, och 0 nekas. `clearanceM` och `localIce` är alltid listor (tomma för en topplina). `localIce` har bara de spann som fortfarande är spann på linan.
- `group` är gruppen i linans första stolpe. En lina vars grupp skiljer sig mellan stolparna (användaren har bytt konstruktion i PoleDesign) har dessutom `groupPerPole`: `{"<stolpens nyckel>": grupp}` för varje stolpe linan går genom.
- `applink.route.get` fungerar också på en sträcka som aldrig synkats med PoleDesign: då kan klienten ta över en sträcka som byggts i PoleDesign. Stolpar och linor utan nyckel får `pdg-<n>` (avsnitt 2).

Fel: `objectKey` saknas eller sträckan är ingen luftledning (`invalid_argument`, `/body/objectKey`), och läget (avsnitt 3).

## 7. applink.state och revisionerna

```json
{"objectKey": "ledning-400"}
```

| Fält | Typ | Krav |
|---|---|---|
| `objectKey` | text | valfri |

```json
{
  "routes": [
    {"objectKey": "ledning-400", "revision": 19, "designRevision": 1,
     "poles": [{"key": "P1", "revision": 18}, {"key": "P2", "revision": 18}, {"key": "pdg-7", "revision": 19},
               {"key": "P3", "revision": 18}, {"key": "T4", "revision": 18}],
     "lines": [{"key": "fas", "revision": 19}, {"key": "topp", "revision": 19}]}
  ],
  "latticeTypes": [{"name": "B1", "revision": 3}]
}
```

- Med `objectKey` svarar verktyget för den sträckan, också om den aldrig synkats (`revision` 0 och `designRevision` `null` när PoleDesign inte har någon designversion där).
- Utan `objectKey` listas de sträckor som fått en `applink.route.sync`.
- `latticeTypes`: alla fackverkstyper ur AppLink i projektet med sin revision.

Fel: sträckan är ingen luftledning (`invalid_argument`, `/body/objectKey`), och läget (avsnitt 3).

### Revisionerna

- `revision` är PoleDesigns ändringsräknare. Den sparas med projektet. Ett nytt revisionsnummer är det största i projektet plus ett, så en sträckas revision kan hoppa mer än ett steg. Det som ändras i samma varv får samma nummer: sträckan och de stolpar och linor som ändrats.
- **Stolpen** får ny revision när något av det här ändras: nyckeln (inte när PoleDesign ger en `pdg-`-nyckel), sektionen, konstruktionen, längden eller längdklassen, kedjorna.
- **Linan:** nyckeln, gruppen i någon stolpe, första och sista stolpen, kabeln, σ0, ett givet a_n, ett givet mallnummer, frihöjderna (inte för en topplina), de lokala islastmallarna, antalet ledare i multipelledaren och avståndet mellan dem.
- **Fackverkstypen:** typens innehåll och längdklasserna.
- **Sträckan:** när en stolpe eller lina ändras, läggs till eller tas bort, när den aktiva designversionen byts, och när en fackverkstyp som någon stolpe på sträckan använder ändras.
- Annat användaren ändrar i PoleDesign (till exempel stagen) syns inte för klienten och höjer ingen revision. En beräkning höjer ingen revision: att den är klar säger händelsen `calculated`.
- PoleDesign följer en sträcka (höjer dess revision och skickar `changed` när användaren ändrar den) från det att klienten första gången anropat ett verktyg med sträckans `objectKey`.
- `designRevision` är numret på PoleDesigns designversion (Rev 1, Rev 2 … i profilen). AppLink arbetar alltid mot sträckans aktiva designversion. Byter användaren aktiv version ändras allt på sträckan, och revisionen växer.
- Klienten minns sträckans revision ur sitt senaste svar och jämför med `applink.state` när den ansluter, när `project.changed` kommer med `modulesReady: true` och efter `module.eventsDropped`. Skiljer sig revisionen hämtar den med `applink.route.get`.
- Stänger användaren projektet utan att spara rullas PoleDesigns data tillbaka med resten av projektet, och revisionerna med den. Samma nummer kan då komma igen för ett annat innehåll. Jämför därför efter `project.changed` och hämta när revisionen skiljer sig, också när den är lägre än klientens.

## 8. Beräkningen

### applink.calculate

```json
{"objectKey": "ledning-400", "chains": "all"}
```

```json
{"objectKey": "ledning-400", "chains": [{"pole": "P2", "attachment": "f1"}, {"pole": "P2", "attachment": "f2"}]}
```

| Fält | Typ | Krav | Innehåll |
|---|---|---|---|
| `objectKey` | text | obligatorisk | Sträckan |
| `chains` | `"all"` eller lista med `{pole, attachment}` | valfri, förval `"all"` (också `null`) | Kedjorna som får nya lägen och resultat. `pole` är stolpens nyckel, `attachment` fästets id i stolpens fackverkstyp |

Svaret kommer direkt:

```json
{"objectKey": "ledning-400", "revision": 19, "started": true}
```

`revision` är sträckans revision när beräkningen startade. Beräkningen går i bakgrunden, och händelsen `calculated` säger när den är klar (avsnitt 9). Hämta sedan med `applink.results`. Startar klienten en ny beräkning för samma sträcka medan en pågår slås urvalen ihop (`"all"` vinner) och beräkningen börjar om; bara den sista ger `calculated`. Ändras sträckan medan den räknas (av klienten eller användaren) börjar beräkningen om av sig själv, högst fem gånger i följd.

**Vad som räknas:**

- Linorna räknas alltid genom hela sträckan.
- De kedjor som pekas ut, eller alla fria kedjor med `"all"`, får nya lägen och resultat.
- Övriga fria kedjor står kvar i sitt läge från förra beräkningen (lodrätt om de aldrig räknats), och deras resultat ändras inte: lägena och krafterna är de från den senaste beräkningen där kedjan räknades. Har kedjan inte räknats sedan PoleMate startade är dess `forces` `null` (avsnitt 8, När lägen eller krafter saknas). En stolpe där ingen kedja pekats ut får inga nya resultat. En trästolpe har inga kedjor och får inga nya resultat när en lista anges.
- Låsta kedjor räknas aldrig: deras läge är klientens. Beräkningen ser en låst kedja som en stödisolator i kedjans nedre ände, med kedjans tyngd kvar. Vinden på själva kedjan ingår då inte i krafterna per kedja (vinden på ledaren gör det). Är alla kedjor låsta räknas bara linorna: nedhängningen, linhöjden, a_h, a_v och krafterna per kedja vid de givna lägena.
- Ett fäste utan kedja är en stödisolator: ledaren sitter i fästet.
- Fackverk dimensioneras inte. Bara lasterna räknas. Trästolpar dimensioneras som i PoleDesign.
- **Mallnumret går före σ0.** Linans `templateNo` är givet, så beräkningen räknar fram σ0 ur mallen; ett sparat `sigma0MPa` används inte. `anM` null = a_n räknas fram.
- **Ändarna:** en låst hängkedja på linans första eller sista stolpe, där ingen annan lina i samma lingrupp fortsätter, räknas som raklinje, som om linan fortsätter: ledarens dragkraft tar ut sig längs ledningen, och i krafterna per kedja står bara tyngden och vinden kvar. Tyngden och vinden kommer ur det spann PoleDesign har (ett spann vid änden). En spännkedja, och en fri hängkedja, i en ände räknas med linans dragkraft från spannet.
- **Multipelledare:** beräkningen räknar en lina i multipelledaren och multiplicerar krafterna per kedja med antalet, och kedjans egen tyngd räknas en gång. a_h, a_v, nedhängningen, mallen och linhöjden är desamma som för en ledare. Avstånden mäts till fasens mitt. Det gäller fackverkstyperna ur AppLink: en trästolpe räknas med en ledare per fäste.
- **Topplinor** räknas som jordlinor. Frihöjderna och de lokala islastmallarna påverkar inte beräkningen.
- En beräkning som användaren gör i PoleDesign räknar alla fria kedjor och ger inget `calculated`. `applink.results` ger då användarens resultat.

**Fel:**

| Kod | När | Pekaren |
|---|---|---|
| `view_only` | Projektet är öppnat med Bara titta | — |
| `invalid_argument` | `objectKey` saknas, eller sträckan är ingen luftledning | `/body/objectKey` |
| `invalid_argument` | `chains` är varken `"all"` eller en lista | `/body/chains` |
| `invalid_argument` | En post i listan är inte ett objekt, eller saknar `pole` eller `attachment` | `/body/chains/<i>`, `.../pole`, `.../attachment` |
| `invalid_state` | Sträckan har ingen profil i PoleMate | — |
| `invalid_state` | Sträckan har ingen designversion i PoleDesign | — |
| `invalid_state` | Sträckan har inga stolpar i PoleDesign | — |
| `invalid_argument` | Listan är tom | `/body/chains` |
| `invalid_argument` | Stolpen finns inte på sträckan, eller dess konstruktion är ingen fackverkstyp ur AppLink | `/body/chains/<i>/pole` |
| `invalid_argument` | Fästet finns inte i stolpens fackverkstyp | `/body/chains/<i>/attachment` |

### applink.results

```json
{"objectKey": "ledning-400"}
```

| Fält | Typ | Krav |
|---|---|---|
| `objectKey` | text | obligatorisk |

```json
{
  "objectKey": "ledning-400",
  "revision": 19,
  "poles": [
    {
      "key": "P2",
      "e": 674385.20, "n": 6580962.40, "groundZ": 45.20, "originHeightM": 45.623, "bearingDeg": 64.3,
      "computed": true,
      "reasons": ["Fäste t1 (topp): lyftkraft 120 N i köldmallen, tillåten 20 N, kedjans största utslag 35°."],
      "ahM": [{"line": "fas", "ahM": 405.0}, {"line": "topp", "ahM": 405.0}],
      "avM": {"ice": 331.2, "staking": 329.8, "cold": 330.4},
      "chains": [
        {
          "attachment": "f1", "line": "fas", "kind": "suspension", "locked": false,
          "templates": {
            "ice":     {"avM": 331.2, "angleDeg": 3.1, "axisDeg": 180.0, "offsetM": 0.22, "dropM": 4.04, "end": {"x": -8.22, "y": 0.0, "z": -4.04}},
            "staking": {"avM": 329.8, "angleDeg": 3.4, "axisDeg": 180.0, "offsetM": 0.24, "dropM": 4.04, "end": {"x": -8.24, "y": 0.0, "z": -4.04}},
            "cold":    {"avM": 330.4, "angleDeg": 3.2, "axisDeg": 180.0, "offsetM": 0.23, "dropM": 4.04, "end": {"x": -8.23, "y": 0.0, "z": -4.04}}
          },
          "forces": [
            {"loadCase": "2a", "text": "…", "windDirectionDeg": 0.0, "verticalN": 37500.0, "transverseN": 7200.0, "longitudinalN": 0.0},
            {"loadCase": "2a", "text": "…", "windDirectionDeg": 180.0, "verticalN": 37500.0, "transverseN": -7200.0, "longitudinalN": 0.0}
          ],
          "forcesReason": null
        }
      ]
    }
  ],
  "spans": [
    {
      "line": "fas", "fromPole": "P1", "toPole": "P2",
      "lineHeightM": 21.4,
      "heightAboveGround": {
        "ice": {"heightM": 18.9, "requiredM": 7.0},
        "staking": {"heightM": 19.8, "requiredM": 7.0},
        "cold": null
      }
    }
  ],
  "lines": [
    {"key": "fas", "computed": true, "reasons": [], "sigma0MPa": 58.6, "anM": 405.0,
     "templateNo": {"ice": 520.0, "staking": 500.0, "cold": 470.0}}
  ]
}
```

`revision` är sträckans revision nu, inte när resultaten räknades; den revisionen står i `calculated`. Resultaten är de senast räknade: har sträckan ändrats sedan dess finns de kvar tills nästa beräkning. Ett värde som inte räknats är `null`. På en sträcka utan designversion är listorna tomma, och `revision` säger då ingenting (`applink.state` ger 0).

**Per stolpe** (`poles[]`, efter sektion):

| Fält | Typ | Innehåll |
|---|---|---|
| `key` | text | Stolpens nyckel |
| `e`, `n` | tal eller null | Stolpens läge i projektets koordinatsystem: punkten på sträckan vid `sectionM`, eller det läge beräkningen satt ut en vinkelstolpe i (en trästolpe med vinkelkonstruktion; en fackverksstolpe sätts inte ut) |
| `groundZ` | tal eller null | Markhöjden vid stolpen |
| `originHeightM` | tal eller null | Origos höjd över mark (fackverk: längdklassens värde). För en trästolpe stolptoppens höjd över mark |
| `bearingDeg` | tal eller null | Stolpens bäring: riktningen för +y, grader från nord medurs (avsnitt 2). `null` innan stolpen räknats |
| `computed` | sant/falskt | Om stolpen räknades. En fackverksstolpe ur AppLink, vars laster räknas men som inte dimensioneras, är räknad. En trästolpe som PoleDesign inte kan dimensionera (till exempel en konstruktion utan stolpben) är inte räknad, och orsaken står i `reasons` |
| `reasons` | lista med text | Varför stolpen inte räknades (`"Beräkningen har inte körts."` när den aldrig räknats). För en fackverksstolpe ur AppLink står också lyftkraften här, också när `computed` är `true`: en text per fäste med en lyftkraft över 0 i köldmallen, med den tillåtna lyftkraften och kedjans största utslag när de finns, till exempel `"Fäste t1 (topp): lyftkraft 120 N i köldmallen, tillåten 20 N, kedjans största utslag 35°."` |
| `ahM` | lista med `{line, ahM}` | a_h per lina genom stolpen |
| `avM` | `{ice, staking, cold}` | Minsta a_v per mall bland fästena |
| `chains` | lista | Fackverk ur AppLink: kedjeposterna (nedan). Annars `[]` |

**Kedjeposterna** (`chains[]`), en per fäste och lina genom fästet, i typens ordning:

| Fält | Typ | Innehåll |
|---|---|---|
| `attachment` | text | Fästets id |
| `line` | text eller null | Linans nyckel |
| `kind` | text eller null | `"suspension"`, `"tension"`, eller `null` när fästet inte har någon kedja (ledaren i fästet) |
| `locked` | sant/falskt | Kedjan är låst (`false` utan kedja) |
| `templates` | `{ice, staking, cold}` | Kedjans läge per mall; en mall som inte räknats är `null` |
| `forces` | lista eller null | Krafterna i fästet per belastningsfall och vindriktning |
| `forcesReason` | text eller null | Varför `forces` är `null` |

**Kedjans läge i en mall** (`templates.ice`, `.staking`, `.cold`), varje fält tal eller null:

- `avM`: a_v i fästet.
- `angleDeg`: kedjans vinkel från lodlinjen. Kan vara negativ: lutningen åt motsatt håll mot `axisDeg`.
- `axisDeg`: planet kedjan lutar i, i stolpens ram, moturs från +x.
- `offsetM`: änden åt `axisDeg`. `dropM`: änden under fästet.
- `end`: `{x, y, z}`, ledarens läge vid kedjans nedre ände, i stolpens ram relativt origo: end = fästet + offsetM · (cos axisDeg, sin axisDeg, 0) − (0, 0, dropM).
- En hängkedja lutar i bisektrisens plan, en spännkedja ligger längs ledarens kraft.
- En låst kedja har sitt givna läge i alla tre mallarna (`angleDeg` ≥ 0, `axisDeg` 0 när den hänger lodrätt) och a_v ur beräkningen när den finns.

**Krafterna per kedja** (`forces[]`): en post per belastningsfall och vindriktning.

| Fält | Typ | Innehåll |
|---|---|---|
| `loadCase` | text | Belastningsfallets namn |
| `text` | text | Belastningsfallet i klartext |
| `windDirectionDeg` | tal eller null | Vindens riktning i stolpens ram, moturs från +x; `null` i ett fall utan vind |
| `verticalN` | tal | Lodrätt, positiv nedåt |
| `transverseN` | tal | Tvärs, positiv mot +x |
| `longitudinalN` | tal | Längs, positiv mot +y |

Krafterna har lastfaktorerna och gäller hela fasen (alla linor i multipelledaren).

**När lägen eller krafter saknas:** krafterna ligger i PoleDesigns minne, inte i projektet. Efter en omstart av PoleMate, och när den aktiva designversionen bytts, är `forces` `null` med `forcesReason` `"Krafterna finns inte i minnet. Räkna om."` tills nästa beräkning. Då finns bara fästen med kedja med, med `line` `null`; en fri kedjas lägen finns kvar från förra beräkningen, och en låst kedja har sitt givna läge. Ett fäste med kedja men utan lina har `forces` `null` med `"Fästet har ingen lina."`. En kedja som inte pekades ut i den senaste beräkningen har krafterna från den senaste beräkningen där den räknades; finns ingen sådan i minnet är `forces` `null` med `"Kedjan pekades inte ut i den senaste beräkningen och har inga krafter i minnet. Räkna den."`.

**Per spann** (`spans[]`), per lina och spann:

| Fält | Typ | Innehåll |
|---|---|---|
| `line` | text | Linans nyckel |
| `fromPole`, `toPole` | text | Spannets stolpar |
| `lineHeightM` | tal eller null | Linhöjden (avsnitt 2) |
| `heightAboveGround` | `{ice, staking, cold}` | Per mall `{heightM, requiredM}`: höjden över mark i den kontroll som har minst marginal, och kravet. `null` när mallen inte prövats; köldmallen prövas inte mot marken och är alltid `null` |

**Per lina** (`lines[]`):

| Fält | Typ | Innehåll |
|---|---|---|
| `key` | text | Linans nyckel |
| `computed`, `reasons` | sant/falskt, lista med text | Om linan räknades, och annars varför |
| `sigma0MPa` | tal eller null | σ0 som beräkningen använde |
| `anM` | tal eller null | a_n som beräkningen använde |
| `templateNo` | `{ice, staking, cold}` | Mallnumret per mall |

Fel: `objectKey` saknas eller sträckan är ingen luftledning (`invalid_argument`, `/body/objectKey`), ett svar över 4 MiB (`limit_exceeded`), och läget (avsnitt 3).

## 9. Händelserna

Prenumerera med `module:com.polemate.poledesign/*` (eller `/changed`, `/calculated`).

| Händelse | Body | När |
|---|---|---|
| `changed` | `{"objectKey", "revision"}` | Sträckans revision har höjts: av en sync, av användaren i PoleDesign, av en ändrad fackverkstyp eller ett byte av designversion. `revision` är sträckans revision när händelsen skickas |
| `calculated` | `{"objectKey", "revision", "ok"}`, och `"message"` när `ok` är `false` | En beräkning som klienten startat är klar. `revision` är sträckans revision när beräkningen startade. `ok: true` = resultaten är skrivna. `ok: false` = beräkningen gick inte att göra eller gavs upp för att sträckan ändrades hela tiden; `message` säger varför, och resultaten är de förra |

```json
{"type":"event","from":"module:com.polemate.poledesign","event":"changed","seq":17,"body":{"objectKey":"ledning-400","revision":19}}
```

```json
{"type":"event","from":"module:com.polemate.poledesign","event":"calculated","seq":18,"body":{"objectKey":"ledning-400","revision":19,"ok":true}}
```

- PoleDesign skickar händelser först när klienten anropat ett av verktygen i den här projektsessionen. Anropa till exempel `applink.state` när projektet öppnats.
- `changed` kommer en gång per sträcka efter en halv sekunds tystnad, så flera ändringar i följd blir en händelse.
- `changed` kommer också efter klientens egen sync: klienten känner igen sin egen revision ur svaret.
- Användarens ändring kan synas i ett svar (en högre revision i `applink.state` eller `applink.route.get`, eller ett `conflict`) innan PoleDesign hunnit jämföra. Då kommer inget `changed` för den. Klienten litar därför på revisionen i svaren, inte bara på händelserna.
- `changed` kommer bara för sträckor som PoleDesign följer (avsnitt 7).
- Inget `calculated` kommer när projektet byts eller stängs, när den aktiva designversionen byts eller när sträckan raderas medan den räknas. Inget `changed` kommer för en raderad sträcka.
- En händelse är högst 16 KiB; `message` är högst 1000 byte.

## 10. Felen

PoleDesigns felkoder och vad klienten får (PoleMates manual, avsnitt 17, Felen):

| Kod | Klienten får | När |
|---|---|---|
| `invalid_argument` | samma, med `path` och ibland `details` | Ett fält saknas, har fel sort eller fel värde, pekar på något som inte finns, eller bryter en regel. Se felen under varje verktyg |
| `invalid_state` | samma, med `details` för `inUse` | PoleDesign vilar, sträckan saknar profil eller designversion eller stolpar, designversionen är låst, en typ används (`inUse`), en trästolpe eller kabel gick inte att hämta, projektet stängdes medan typerna byggdes |
| `busy` | samma, med `retryAfterMs` 500 | PoleDesign kontrollerar eller läser projektets data |
| `view_only` | samma | Ett skrivande verktyg när projektet är öppnat med Bara titta |
| `limit_exceeded` | samma, med `details.bytes` | Svaret blir större än 4 MiB |
| `conflict` | `module_error` med `details.code` `"conflict"`, utan `path` | `applink.route.sync` med en `baseRevision` som är 0 när PoleDesign har data på sträckan, eller äldre än PoleDesigns revision. Hämta först |

## 11. Det PoleDesign gör med det klienten skickar

- En fackverkstyp blir en konstruktion i projektet med typens namn. En trästolpe hämtas ur biblioteket till projektet första gången den används, och en kabel kopieras till projektet.
- Stolparna och linorna blir vanliga stolpar och linor i PoleDesign. Användaren kan ändra allt, och PoleDesign har ingen spärr på det klienten skapat. En ändring som klienten kan se höjer revisionen och ger `changed`.
- En ny lina får ledningsklass A och Tmin/Tmax −40/+50 °C, som i PoleDesign. Linans mall är given (`templateNo`).
- Stolparna numreras om efter sektion efter varje sync.
- Sträckans standardversion (Rev 1) skapas om den saknas.
- Raderas sträckan i PoleMate tar PoleDesign bort allt den har på sträckan, i alla designversioner, kastar en beräkning som pågår, och sträckan försvinner ur `applink.state`. Fackverkstyperna står kvar.

## 12. Ett genomgånget prov

Sträckan `ledning-400` är 1200 m lång. Klienten bygger den med typen B1 och en trästolpe, räknar och hämtar resultaten.

1. `hello` med förmågorna och prenumerationen:

   ```json
   {"type":"request","id":1,"to":"host","op":"hello","body":{
     "client":"exempelklient","protocol":{"min":1,"max":1},"crs":3006,
     "subscribe":["project.*","object.*","module:com.polemate.poledesign/*"]}}
   ```

   Kontrollera `modules.mcp` och `modules.events` i svarets `capabilities` och att `project.modulesReady` är `true` (annars vänta på `project.changed`).

2. `object.sync` med `"key":"ledning-400"`, `"kind":"overheadLine"` och `"updateProfile":true`. Vänta på `object.profileReady`.

3. `applink.catalog`: trästolparnas namn, kablarna och fackverkstyperna som finns.

4. `applink.latticeTypes.sync` med typen B1 (avsnitt 5). Svaret `{"types":[{"name":"B1","revision":3}]}`.

5. `applink.state` med `{"objectKey":"ledning-400"}`: `revision` 0 och `designRevision` `null`, PoleDesign har inget på sträckan. Anropet startar också händelserna.

6. `applink.route.sync` med `baseRevision` 0 och stolparna och linorna (exemplet i avsnitt 6). Svaret har `revision` 18. Strax efter kommer `changed` med revision 18: klientens egen, ingen hämtning behövs.

7. `applink.calculate` med `{"objectKey":"ledning-400","chains":"all"}`. Svaret `{"objectKey":"ledning-400","revision":18,"started":true}` kommer direkt, och kön är fri.

8. Händelsen `calculated` med `{"objectKey":"ledning-400","revision":18,"ok":true}`. Klienten hämtar med `applink.results`.

9. Användaren lägger till en stolpe i PoleDesign. `changed` kommer med revision 19. Klienten hämtar med `applink.route.get`: stolpen står med nyckeln `pdg-7` (exemplet i avsnitt 6), slår ihop med sitt eget och synkar med `baseRevision` 19. Utelämnar klienten `pdg-7` tas stolpen bort.

10. Hade klienten synkat med `baseRevision` 18 efter användarens ändring hade svaret varit:

    ```json
    {"type":"response","id":40,"ok":false,"error":{"code":"module_error","message":"PoleDesigns revision av sträckan är nyare än baseRevision: hämta den med applink.route.get.","retryAfterMs":null,"path":null,"details":{"reason":"tool","moduleId":"com.polemate.poledesign","code":"conflict"}}}
    ```

11. En kedja som ska räknas om för sig: `applink.calculate` med `{"objectKey":"ledning-400","chains":[{"pole":"P2","attachment":"f1"}]}`. Bara kedjan i fäste f1 på P2 får nytt läge; linorna räknas genom hela sträckan.
