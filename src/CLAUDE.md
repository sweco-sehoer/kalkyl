# src

- En projektfil som argument öppnas direkt av en dold väljare. Väljaren visas först om öppningen drar ut på tiden eller misslyckas.
- PM:en i `res/*.md` byggs in som strängkonstanter (`kalkyl::res::k…Md`) i `<build>/generated/res/`. Ändra md-filen, aldrig den genererade headern.
- `polemate_icons.cpp` ligger i `kalkyl` och inte i ett bibliotek, så att registreringen (`GLAZE_REGISTER_ICON`) följer med in i exe-filen.
  - glaze-render känner inte ikonerna och ritar `StockIcon::Image` i deras ställe.
  - Granska dem med `glaze-icons src/polemate_icons.cpp -o ark.png --big 96` (byggs med `GLAZE_TOOLS=ON`).
