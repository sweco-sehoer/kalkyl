# res

Programikonen och texter som byggs in i programmet. Ikonen visar tre mörka fackverksstolpar i perspektiv mot en kvällshimmel över grön mark.
Ledningen vinklar vid mittstolpen, och varje stolpes sex linor går till samma fästpunkt på nästa stolpe.
Bygget genererar ingenting här. Filerna nedan checkas in och kopieras eller läses bara av bygget.

| Fil | Innehåll | Checkas in |
|---|---|---|
| `linberakning_excel.md` | PM:et om linberäkningen och felen i Excel-arket (D1–D10, avsteg och skäl). Byggs in i `kalkyl.exe` av `src/CMakeLists.txt` och visas med i-knappen i formuläret Linberäkning. Får inte innehålla `)md"` eller `@` | ja |
| `sammanslagning_excel.md` | PM:et om sammanslagningen och felen i Excel-arket (S1–S16, avsteg A1–A13, det som behålls B1–B7 och redovisningen i detaljfönstret V1–V7). Byggs in i `kalkyl.exe` av `src/CMakeLists.txt` och visas med i-knappen i fliken Sammanslagning vid läget Ny. Får inte innehålla `)md"` eller `@` | ja |
| `lokal_islast_excel.md` | PM:et om Lokal islast och felen i Excel-arket (I1–I13: I2 är en notering om utgångsläget, avstegen I1, I4, I10, I11 och I12 gäller i båda lägena, och det som behålls). Byggs in i `kalkyl.exe` av `src/CMakeLists.txt` (`kLocalIceExcelMd`) och visas med i-knappen vid lägena i fliken Lokal islast. Får inte innehålla `)md"` eller `@` | ja |
| `lokal_islast_karta.md` | Texten om lokal islast enligt SS-EN 50341-2-18, 4.5.2/SE.2, med bilden `karta/islast` ur `assets.bin`. Byggs in i `kalkyl.exe` av `src/CMakeLists.txt` (`kLocalIceMapMd`) och visas med knappen Islastkarta i fliken Lokal islast. Får inte innehålla `)md"` eller `@` | ja |
| `rita_ikon.ps1` | Ikonens källa. Ritar stolparna med System.Drawing (GDI+) och skriver `ikon-256.png` och `ikon-32.png`. 32 px utelämnar fackverket och tonar linorna | ja |
| `rita_islastkarta.ps1` | Islastkartans källa. Ritar en schematisk karta över områdena (kustbältet, höglandet norr om Dalälven och kalfjället) med System.Drawing (GDI+) och skriver `islastkarta.png`, 1520 × 1920 px. Stoppar om filen inte läses som UTF-8 | ja |
| `assets.txt` | Manifest för `glazeassets pack`: listorna `app` (256 px) och `app32` (32 px), nyckeln `kalkyl`, och `karta` (760 px) med nyckeln `islast` | ja |
| `assets.bin` | Bilderna som fönstret och `appIcon` läser: ikonen och islastkartan. Kopieras till `kalkyl.exe`:s katalog | ja |
| `kalkyl.ico` | Programfilens ikon (windres via `glaze_app_icon`) och ikon för `.kalkyl`-filer | ja |
| `ikon-256.png`, `ikon-32.png` | Mellanbilder ur skriptet | nej (`.gitignore`) |
| `islastkarta.png` | Bilden ur `rita_islastkarta.ps1`, som packas in i `assets.bin` | nej (`.gitignore`) |

## Göra om ikonen

Kommandona körs från projektets rot i Git Bash. Skriptet kräver bara Windows PowerShell 5.1.

```sh
cmake --preset tools && cmake --build --preset tools     # en gång, ger glazeassets
powershell -NoProfile -ExecutionPolicy Bypass -File res/rita_ikon.ps1
G=$(find build-tools -name glazeassets.exe | head -1)
$G pack res/assets.txt res/assets.bin
$G verify res/assets.bin
$G icon res/assets.bin app:kalkyl --small app32:kalkyl build-tools/ikon kalkyl
cp build-tools/ikon/kalkyl.ico res/kalkyl.ico
```

- Blockeras skript: `powershell -NoProfile -Command "Invoke-Expression (Get-Content -Raw res/rita_ikon.ps1)"`.
- Ändra ikonen genom att redigera `rita_ikon.ps1` och köra kommandona om. Checka in `assets.bin` och `kalkyl.ico`.
- Skriptet skriver i sin egen katalog och ändrar inga andra filer.
- GlazeBuilder och `glaze-render` letar `assets.bin` uppåt från fönstrets `.h`-fil, så förhandsgranskningen visar GlazeUI:s förvalda ikon.

## Göra om islastkartan

Kommandona körs från projektets rot i Git Bash. Kartan ritas av Windows PowerShell 5.1 och packas in i `assets.bin` utan att ikonen ändras.

```sh
cmake --preset tools && cmake --build --preset tools     # en gång, ger glazeassets
powershell -NoProfile -Command "Invoke-Expression (Get-Content -Raw -Encoding UTF8 res/rita_islastkarta.ps1)"
G=$(find build-tools -name glazeassets.exe | head -1)
git show HEAD:res/assets.bin > gammal.bin                # ikonens poster som de är
$G extract gammal.bin build-tools/gammal
cp build-tools/gammal/ikon-256.png build-tools/gammal/ikon-32.png res/
rm -r gammal.bin build-tools/gammal
$G pack res/assets.txt res/assets.bin
$G verify res/assets.bin
$G list res/assets.bin                                   # app, app32 och karta med posten islast
```

- Skriptet måste läsas som UTF-8, annars blir å, ä och ö fel. Det stoppar själv när `'å'.Length` inte är 1.
- Skriptet skriver bara `islastkarta.png` i sin egen katalog. Texterna och koordinaterna står i planen för Lokal islast, bilaga 19.
- Ikonens poster ska vara byte-identiska med de gamla. Därför tas `ikon-256.png` och `ikon-32.png` ur den gamla `assets.bin`, inte ur en ny körning av `rita_ikon.ps1`. Kontrollera med `glazeassets extract` av båda filerna och `cmp`.
- `kalkyl.ico` rörs inte.
- Bilden visas av MarkdownView ur `lokal_islast_karta.md` som `karta/islast`. Dialogen krymper den till vyns bredd, så texten ska vara läsbar också vid 100 % skalning. Blir den det inte ritas bilden i 1,5 gångers upplösning.
