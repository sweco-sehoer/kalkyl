---
paths:
  - "libs/{db,systemdb,projectdb}/**"
  - "tests/{db,systemdb,projectdb}_test.cpp"
---

# Migrering av databaserna

Databaser från den senaste commiten ska alltid gå att öppna med den nya koden, både systemdatabasen och projektdatabasen.
Inga data får gå förlorade. Det gäller hela vägen från `v0.1.0` (commit 8f4f3d5).

- **Räknaren** är `PRAGMA user_version`. Varje steg i `db::Schema::steps` höjer den med ett, och `db::migrate` kör de steg som saknas i en transaktion. En fil med högre nummer än programmet känner till vägras (`TooNew`).
- **Steg 1** är schemat i v0.1.0 och ändras aldrig.
- **Senare steg** ligger i `libs/<databas>/dev_migration.h` (namnrymden `…::dev`). `systemdb` har ingen sådan fil än, eftersom den bara har steg 1.
- **Ett committat steg ändras aldrig.** Fel rättas med ett nytt steg.
- **Ett okommitterat steg** får ändras fritt, men bara tills användaren har skapat eller sparat projekt med det, till exempel i ett handtest. Därefter behövs ett nytt steg sist. Annars får två filer samma `user_version` men olika tabeller, och den ena vägras som skadad.
- **Tabellistan** i schemakontrollen (`kExpectedTables…` och antalet) och `kSchemaVersion` hålls lika med schemat.
- **`ADD COLUMN` har ingen CHECK**, eftersom SQLite prövar den mot de befintliga raderna före `UPDATE`.
- **Startdata** (t.ex. lindata) läggs in av steget. Användarens egna ändringar skrivs aldrig över av en senare migrering.
- **Test:** varje schemaändring har ett test som skapar databasen som den såg ut i den förra commiten, öppnar den med den nya koden och kontrollerar att alla data finns kvar och att de nya delarna är på plats.
- **Vid 1.0.0** slås alla steg ihop till ett nytt steg 1, `dev_migration.h` töms och räknaren börjar om. Därefter gäller samma regler mellan släppta versioner.
