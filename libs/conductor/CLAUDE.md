# libs/conductor

Linan som typ och reglerna för den. Biblioteket beror bara på standardbiblioteket, så att både `systemdb` (linregistret)
och `projectdb` (projektets linkopior) kan använda det. Reglerna står i `doc/plans/archive/2026-11-23_Lindata.md` (2.9)
och `doc/plans/archive/2026-11-23_Normalspann.md` (3.9–3.10).

- **Validering:** `validateConductor` kontrollerar inte att namnet är unikt.
- **Namn:** `sameConductorName` jämför som SQLite NOCASE (bara ASCII-versaler viks).
- **Samma lina:** `sameConductorValues` jämför namn, typ och värden. `sameConductorData` jämför bara typ och värden (D–N),
  och används för att se om projektets kopia skiljer sig från registret.
- **Sortering:** `compareNames` sorterar som tabellerna i GlazeUI: tal jämförs som tal.
