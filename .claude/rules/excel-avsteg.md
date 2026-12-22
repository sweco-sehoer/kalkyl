---
paths:
  - "libs/{anCalc,lineCalc,clashCalc,localIceCalc,clashReportSheet}/**"
  - "res/*_excel.md"
---

# Beräkningar mot Excel-underlaget

Beräkningarna ska vara korrekta, och varje avsteg från Excel-underlaget dokumenteras.

- En beräkning som återger ett Excel-ark har läget Excel, som räknar exakt som arket, och läget Ny, där felen är rättade.
- Varje avsteg beskrivs i ett PM i `res/`: vad Excel gör, vad Kalkyl gör och varför. Kortfattat och utan exempel.
- Ett nytt eller ändrat avsteg uppdaterar PM:et i samma ändring.
- PM:et visas i programmet med en i-knapp (`StockIcon::Information`) vid läget Ny.
- I läget Excel följs VBA:n uttryck för uttryck, i samma ordning. "Förbättra" aldrig numeriken där.
- Avvikelsens nummer (D, E, S, A, I, V) står i en kommentar vid grenen. Numren används i PM:en, planerna och testerna.

| Beräkning | PM |
|---|---|
| Linberäkning | `res/linberakning_excel.md` (D) |
| Sammanslagning | `res/sammanslagning_excel.md` (S, A, B och V) |
| Lokal islast | `res/lokal_islast_excel.md` (I) |
