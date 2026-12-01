# Sammanslagningen som rena funktioner: beräkningen, listan med stolpar, spannen, signaturen,
# stolptabellens modell och SvK-geometrierna. Includes skrivs som "clashCalc/clash_calc.h".
# lineCalc, lineHeight och poleTable är PUBLIC eftersom headrarna använder deras typer.
add_library(kalkyl_clashcalc STATIC clash_calc.cpp clash_distance.cpp clash_input.cpp clash_sheet.cpp
                                    svk_geometry.cpp)
target_include_directories(kalkyl_clashcalc PUBLIC ${PROJECT_SOURCE_DIR}/libs)
target_link_libraries(kalkyl_clashcalc PUBLIC kalkyl_linecalc kalkyl_lineheight kalkyl_poletable
                      PRIVATE kalkyl_poleview kalkyl_automode kalkyl_tabletext kalkyl_warnings)
