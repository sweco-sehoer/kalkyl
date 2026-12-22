# libs/anCalc

Normalspannsberäkningen enligt `ref/Normalspannberäkning.xlsm`. Planen är `doc/plans/archive/2026-11-23_Normalspann.md`, avsnitt 2 och 5.1–5.2.

## Regler

- **Rena funktioner:** inget tillstånd, ingen I/O. Resultatet lagras aldrig utan räknas om från indata.
- **Excels formler** står i planens avsnitt 2: aₙ = √(Σa³ / Σa) avrundat till 0,1 m, och aₙ,ΔH med lutande spannlängd.
  Spannet på första raden ingår inte i summorna.
- **Avvikelser från Excel** (planen 2.6):
  - medelspannet är `Σa / spanCount` (makrot delar med antalet stolpar, ett för många),
  - punkt 3 kontrolleras i båda riktningarna,
  - aₙ,ΔH räknas bara när alla stolpar har H,
  - helt tomma rader hoppas över.
- **Avrundning:** `roundTenth` avrundar halva bort från noll. Kontrollerna jämförs mot det avrundade aₙ, som i Excel.
