---
name: gor-om-islastkartan
description: Ritar om islastkartan ur res/rita_islastkarta.ps1 och packar in den i res/assets.bin utan att ändra ikonen. Används när kartan har ändrats.
disable-model-invocation: true
---

# Göra om islastkartan

Texterna och koordinaterna står i `doc/plans/archive/2026-12-15_Lokal_islast.md`, bilaga 19.
Ändra `res/rita_islastkarta.ps1` och kör sedan kommandona från projektets rot i Git Bash.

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
- Ikonens poster ska vara byte-identiska med de gamla. Därför tas PNG-filerna ur den gamla `assets.bin`, inte ur en ny körning av `rita_ikon.ps1`. Kontrollera med `glazeassets extract` av båda filerna och `cmp`.
- `kalkyl.ico` rörs inte.
- MarkdownView visar bilden ur `lokal_islast_karta.md` som `karta/islast` och krymper den till vyns bredd. Texten ska vara läsbar också vid 100 % skalning. Annars ritas bilden i 1,5 gångers upplösning.
