# Kalkyl

Ett internt kalkylprogram för luftledningsberäkningar: normalspann, linberäkning, sammanslagning och lokal islast, med
stolptabeller före och efter en ombyggnad. Beräkningarna återger SWECO:s Excel-ark. C++20 och GlazeUI på Windows.

## Kommandon

```sh
cmake --preset debug && cmake --build --preset debug     # bygger i build/
./build/src/kalkyl.exe
cmake --preset test && cmake --build --preset test       # testerna, i build-test/
ctest --preset test                                      # alla, åtta parallellt
ctest --preset test -R '^projectdb$'                     # ett enskilt test
cmake --preset release && cmake --build --preset installer   # build-release/installer/Kalkyl-<version>-setup.exe
cmake --preset tools && cmake --build --preset tools     # glazeassets och glaze-render, i build-tools/
```

- Förhandsgranska ett fönster: `build-tools/_deps/glazeui-build/apps/glaze-render/glaze-render.exe src/windows/main_window.h -o bild.png`.
- Presetsen låser Ninja och UCRT64. VS Code (CMake Tools) använder samma presets.

## Struktur

Strukturen är fast. Nya filer läggs där de hör hemma.

| Katalog | Innehåll |
|---|---|
| `src` | Programmet: `main.cpp`, ikonerna för synken och `CMakeLists.txt` |
| `src/windows` | Alla fönster och dialoger, tre filer per fönster |
| `libs` | Stödbibliotek, ett per uppgift. Beräkningar och modeller är rena funktioner utan GUI och databas |
| `tests` | Alla tester och deras facit, aldrig bland källkoden |
| `res` | Ikon, islastkarta och texterna (PM) som byggs in i programmet |
| `installer` | setup.exe (NSIS) |
| `doc/plans`, `doc/plans/archive` | Pågående och avklarade planer |
| `doc/research` | Forskningsrapporter |
| `ref` | Användarens underlag (Excel, VBA, PDF). Checkas inte in |

## Beroenden

- MSYS2 UCRT64 (g++), CMake och Ninja. Allt länkas med `-static`, så `kalkyl.exe` går att köra utan MSYS2 i PATH.
- [GlazeUI](https://github.com/holmbom/glazeui), miniz och nlohmann/json hämtas med FetchContent på fasta taggar i rotens `CMakeLists.txt`. Uppgradera genom att byta taggen, aldrig till `main`.
- GlazeUI:s dokumentation är `MANUAL.md` i `build/_deps/glazeui-src/`. Läs den innan du skriver GUI-kod.
- SQLite tas statiskt ur MSYS2, se `libs/db`.
- Licenserna för tredjepartskod står i `installer/licens.txt`. Ett nytt beroende läggs till där.
- Egna mål länkar `kalkyl_warnings` (`-Wall -Wextra`).

## Data

- **Systemdatabasen** `system.db` ligger i `%LOCALAPPDATA%\Kalkyl` (eller `KALKYL_DATA_DIR`): inställningar, senaste projekt och linregistret.
- **Ett projekt** är en SQLite-fil med ändelsen `.kalkyl`, som kan ligga på en nätverksshare. Programmet arbetar i en lokal kopia och skriver tillbaka med ett atomärt namnbyte. En låsfil visar att projektet är öppet.
- **Tal i stolptabellerna**, linhöjderna, sammanslagningen och Lokal islast lagras som text med de decimaler som skrevs, aldrig som REAL.
- **Resultat lagras aldrig.** De räknas om från indata.
- Avinstallationen rör aldrig systemdatabasen, arbetskopiorna eller projektfilerna.
- `.kalkyl` associeras per användare med `kalkyl.exe --registrera` och `--avregistrera`.

## Konventioner

- **Versionen** står bara i `project(VERSION ...)` i rotens `CMakeLists.txt`. setup.exe och versionsresursen får den därifrån.
- **Bakgrundsarbete** körs med `glaze::threads::Worker` (målet `glaze_threads_ui`).
- **Beräkningar mot Excel** har lägena Excel och Ny, och varje avsteg dokumenteras i ett PM. Se `.claude/rules/excel-avsteg.md`.
- **Schemaändringar** kräver ett migreringssteg och ett test. Se `.claude/rules/migrering.md`.
- **Kommentarer** som inte följer den globala regeln rättas när koden runt dem ändras. Ingen separat städning.
- **Implementeringsagenternas byggkataloger** konfigureras med `-DFETCHCONTENT_SOURCE_DIR_GLAZEUI=C:/Users/sehoer/Source/Kalkyl/build/_deps/glazeui-src`, så att GlazeUI inte klonas igen.

## Fallgropar

- **`ld returned 1 exit status` utan andra fel** betyder oftast att användaren kör `kalkyl.exe`, som då är låst. Kontrollera med `tasklist`. Be användaren stänga programmet, och döda aldrig processen.
- **Bara MSYS2:s cmake** (`C:/msys64/ucrt64/bin/cmake.exe`) får konfigurera byggkatalogerna. En blandning med den i Program Files har gett en exe som kraschar före `main`.
- **Objektfiler som inte byggs om:** ninja kan sakna header-beroenden för enstaka filer i `build/`, och då kraschar programmet efter en ändrad struct. Kör `ninja -C build -t deps | grep "#deps 0" | grep -v _deps/` efter en ändring i en delad header, och bygg om filerna som träffas.
- **Byte av generator** i en befintlig byggkatalog kräver att hela katalogen tas bort, även `_deps/`.
- **Saknas `assets.bin`** bredvid exe-filen visas GlazeUI:s förvalda ikon, och ett fel loggas. Programmet går annars att köra med bara `kalkyl.exe` och `assets.bin` i samma mapp.

## Mer att läsa

- `doc/plans/archive/2026-11-20_Grunder.md`: arbetskopia, lås, publicering och felmodell. Läs före ändringar i `libs/projectdb`, `libs/systemdb` eller `libs/platform`.
- `doc/APPLINK_MANUAL.md`: protokollet mot PoleMate. Läs före ändringar i `libs/appLink` och `libs/poleMateSync`.
- Varje biblioteks `CLAUDE.md` länkar till planen för sin del.
