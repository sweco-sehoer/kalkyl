# tests

Alla tester är headless och körs med `ctest --preset test`. Varje testfil blir ett program `kalkyl_<namn>_test` och ett ctest-test `<namn>`.

- **Nytt test:** en rad `kalkyl_add_test(<namn> <fil> <bibliotek>...)` i `CMakeLists.txt`.
- **Skriv bara** i en egen temporär mapp eller i byggkatalogen, aldrig i `%LOCALAPPDATA%\Kalkyl`. Testerna körs parallellt.
- **Läs aldrig `ref/`.** Facit skrivs av till en `*_facit.h` med full precision, och xlsx-filer byggs i minnet med `xlsx_maker.h`.
- **Sökvägar** provas med å, ä och ö i namnet.
- **Fönstertester** ritar i ett dolt fönster, har TIMEOUT 30 och svarar 77 (hoppas över) utan skärm. Bilderna hamnar i `KALKYL_PROV_DIR` (`<build>/prov`).
- **`PoleGrid`** i ett fönster täcks inte av ctest, bara den rena `cellLook`. Resten provas med glaze-render, röktest och handtest.

## Facit

- `linecalc_facit.h`: sparade värden ur arket. Ett nytt testfall är en ny post sist.
- `linecalc_excel_facit.md`: användarens testfall ur Excel (E1–E10), med visade tal.
- `clashcalc_facit.h` är tom tills användarens körningar F1–F6 finns i `ref/facit/sammanslagning`. Testet `clashcalc_facit` hoppas därför över (77).
- `clashcalc_sample` (etiketten `preliminar`) jämför med provet i arket. Det är samma program som `clashcalc`, med ett argument.
- Ett avsteg från Excel har ett eget test med avvikelsens nummer.

## Provfiler

- `projectdb` lämnar `Prov åäö.kalkyl` och `poleimport_flow` lämnar `Stolptabell prov.xlsx` i `KALKYL_PROV_DIR`. De är syntetiska och används i röktest och handtest.
