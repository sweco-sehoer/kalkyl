---
name: gor-om-ikonen
description: Ritar om Kalkyls programikon ur res/rita_ikon.ps1 och packar om res/assets.bin och res/kalkyl.ico. Används när ikonen har ändrats.
disable-model-invocation: true
---

# Göra om ikonen

Ikonen visar tre mörka fackverksstolpar i perspektiv mot en kvällshimmel över grön mark. Ledningen vinklar vid mittstolpen,
och varje stolpes sex linor går till samma fästpunkt på nästa stolpe. I 32 px utelämnas fackverket och linorna tonas.

Ändra `res/rita_ikon.ps1` och kör sedan kommandona från projektets rot i Git Bash. Skriptet kräver bara Windows PowerShell 5.1.

```sh
cmake --preset tools && cmake --build --preset tools     # en gång, ger glazeassets
powershell -NoProfile -ExecutionPolicy Bypass -File res/rita_ikon.ps1
G=$(find build-tools -name glazeassets.exe | head -1)
$G pack res/assets.txt res/assets.bin
$G verify res/assets.bin
$G icon res/assets.bin app:kalkyl --small app32:kalkyl build-tools/ikon kalkyl
cp build-tools/ikon/kalkyl.ico res/kalkyl.ico
```

- `pack` tar med islastkartan. `res/islastkarta.png` måste därför finnas. Saknas den, hämta den ur den gamla `assets.bin` med `glazeassets extract` före `pack`.
- Blockeras skript: `powershell -NoProfile -Command "Invoke-Expression (Get-Content -Raw res/rita_ikon.ps1)"`.
- `assets.bin` och `kalkyl.ico` ska checkas in. PNG-filerna ligger i `.gitignore`.
