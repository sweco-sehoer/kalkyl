# res

Bygget genererar ingenting här. Filerna checkas in och kopieras eller läses bara av bygget, utom PNG-filerna, som är mellanbilder och ligger i `.gitignore`.

- **Texterna** (`*_excel.md` och `lokal_islast_karta.md`) byggs in i `kalkyl.exe` som råa strängar av `src/CMakeLists.txt`. De får inte innehålla `)md"` eller `@`.
- **`assets.bin`** har ikonen (`app`, `app32`) och islastkartan (`karta/islast`), packade efter `assets.txt`. Den kopieras till exe-filens katalog.
- **`kalkyl.ico`** är ikonen för programfilen och för `.kalkyl`-filer.
- **Skripten** `rita_ikon.ps1` och `rita_islastkarta.ps1` är bildernas källa. Ändra dem, aldrig bilderna. Stegen står i `.claude/skills/gor-om-ikonen/SKILL.md` och `.claude/skills/gor-om-islastkartan/SKILL.md`.
- GlazeBuilder och `glaze-render` letar `assets.bin` uppåt från fönstrets `.h`-fil och hittar den inte här, så förhandsgranskningen visar GlazeUI:s förvalda ikon.
