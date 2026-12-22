# doc/plans/archive

Avklarade planer, flyttade hit från `doc/plans/` när deras sista punkt i `TODO.md` blivit klar.
Filnamnen behålls (`ÅÅÅÅ-MM-DD_<Namn>.md`). Planerna ändras inte efter flytten.

## Filer

| Fil | Innehåll |
|---|---|
| `2026-11-20_Grunder.md` | System- och projektdatabas (SQLite, nätverkssäker arbetskopia), programikon, filassociation `.kalkyl`, projektväljare och startflöde |
| `2026-11-23_Lindata.md` | Linregistret i systemdatabasen (129 linor som startdata), fönstret Inställningar > Lindata, och fliken Dokumentation med rullistor för fas- och topplina (avsnitt 15: ändringarna efter handtestet) |
| `2026-11-23_Normalspann.md` | Normalspannsberäkning enligt Normalspannberäkning.xlsm (`libs/anCalc`), formuläret med Excel-urklipp, högerklick i Dokumentation, fliken Normalspann och Dokumentationens värden i projektdatabasen; ändringarna under handtestet (medelspann, migrering, ingen lina) |
| `2026-11-25_Linberakning.md` | Linberäkning fas 1: arket Linberäkning ur VBA, lägena Excel och Ny (D1–D11), biblioteken `lineCalc`, `anCalc` och `tableText`, testfall och facit |
| `2026-11-25_Linberakning_fas_2.md` | Linberäkning fas 2–3: fliken Linberäkning, formuläret som Excel-arket, lagringen i projektet och kopplingen från Dokumentation |
| `2026-11-26_Stolptabell_fore.md` | Stolptabell före: Excel-inklistring, redigering, papperskorg med fråga, decimaler som de skrevs (`libs/poleTable`), `sheetGrid` med växande rader och sparning i projektet (steg 4) |
| `2026-11-26_Automatiskt_lage.md` | Version 0.5.0: Stolptabell efter, automatiskt läge med sträckor per lina, lagrade automatiska beräkningar (steg 5), spannlängd ur koordinaterna, kolumnordningen Stolpnr/N/E/H/Avstånd föregående/Ah/Av/LKL och LKL "227/262" (avsnitt 19) |
| `2026-11-27_Filter_stolptabell_efter.md` | Version 0.6.0: filtret Förändrade ±2/Alla i Stolptabell efter med grå rader för dolda stolpar (ett enda synligt område, F8), Visa förändrade, snabbmenyns Kopiera från Stolptabell före per cell, inklistring över grå rader, Av Fas1–3 i efter (steg 7) och spannlängd ur koordinaterna med två decimaler (avsnitt 16) |
| `2026-11-26_Import_stolptabell.md` | Version 0.5.0: Importera stolptabell… i Stolptabell före, xlsx med miniz, kolumnigenkänning på rubrikerna, dialog med Från–Till och importens rådata (steg 6) |
| `2026-11-27_Linhojder.md` | Version 0.7.0: fliken Linhöjder (linhöjder per spann för det ändrade området ±1 som Excel-förlagan, egen widget `LineHeightSheet`), radernas id i Stolptabell efter och linhöjderna i projektet (steg 8); ändringarna efter handtestet i avsnitt 1 (H1–H6) |
| `2026-11-30_Koordinat_Z_fas2.md` | Version 0.8.0: Koordinat H heter Koordinat Z mark, och Stolptabell efter får Koordinat Z FAS2 (kedjeinfästning, steg 9) med höjden över mark i mm som tooltip; ändringarna efter handtestet i avsnitt 0 |
| `2026-12-01_Sammanslagning_visa_spann.md` | Version 0.9.0: Visa spannet… med flikarna Redovisning (som Excel-utskriften 379–380, `ClashReportSheet`) och 3D (`ClashSceneView` på GlazeUI:s Canvas: kedjor, linbågar per lastfall och minsta avståndet i gult) och gruppen Projekt i Dokumentation |
| `2026-12-15_Lokal_islast.md` | Version 0.10.0: fliken Lokal islast efter arket i Linberäkning.xlsm (skillnadskraften på hängkedjan intill ett isbelagt spann, lägena Excel och Ny med I1–I13, automatiskt på ett spann i Stolptabell efter eller manuellt), Lokal islast i Dokumentation, islastkartan och tabellen `local_ice_calc` (steg 13); ändringarna efter handtestet i avsnitt 0 |
| `2026-12-16_PoleMate_synk.md` | Version 0.11.0: synkglyfen i namnlisten och kopplingen till PoleMates projekt via AppLink (`libs/appLink`, `libs/poleMateSync`, steg 14), stolparna ±2 som punktlager med etikett, luftledningen med profil och skuggning, och Koordinat Z mark hämtad ur profilen (steg 15, avsnitt 10); avvikelserna i avsnitt 11 |
| `2026-11-30_Brytvinkel.md` | Version 0.8.0: den låsta, uträknade Brytvinkeln (gon) i Stolptabell efter med Σ, och koordinaterna med minst tre decimaler; ändringarna efter handtestet i avsnitt 0 |
