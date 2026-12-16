# Kalkyls headless-tester (ctest), ett program per testfil. Tas med från rotens
# CMakeLists.txt när KALKYL_TESTS är på. Testerna ligger bara här, aldrig bland källkoden.

# kalkyl_add_test(namn fil bibliotek...): ett testprogram kalkyl_<namn>_test och ctest-testet <namn>.
# Varje test länkar biblioteken det provar och kalkyl_warnings.
function(kalkyl_add_test name file)
    add_executable(kalkyl_${name}_test ${file})
    target_link_libraries(kalkyl_${name}_test PRIVATE ${ARGN} kalkyl_warnings)
    add_test(NAME ${name} COMMAND kalkyl_${name}_test)
endfunction()

# Rena beräkningar och hjälpmedel.
kalkyl_add_test(conductor conductor_test.cpp kalkyl_conductor)
kalkyl_add_test(tabletext tabletext_test.cpp kalkyl_tabletext)
kalkyl_add_test(poletable poletable_test.cpp kalkyl_poletable kalkyl_tabletext)
kalkyl_add_test(ancalc ancalc_test.cpp kalkyl_ancalc)
kalkyl_add_test(automode automode_test.cpp kalkyl_automode kalkyl_poletable kalkyl_ancalc)
kalkyl_add_test(poleview poleview_test.cpp kalkyl_poleview kalkyl_automode kalkyl_poletable)
kalkyl_add_test(lineheight lineheight_test.cpp kalkyl_lineheight kalkyl_poleview kalkyl_automode kalkyl_poletable kalkyl_tabletext)
kalkyl_add_test(linecalc linecalc_test.cpp kalkyl_linecalc)
kalkyl_add_test(load_cases load_cases_test.cpp kalkyl_linecalc)
kalkyl_add_test(linecalc_facit linecalc_facit_test.cpp kalkyl_linecalc)
kalkyl_add_test(linecalc_excel linecalc_excel_test.cpp kalkyl_linecalc)

# Lokal islast: arkets 13 sparade rader, läget Ny, avstegen I1-I13 och källorna.
kalkyl_add_test(localicecalc localicecalc_test.cpp kalkyl_localicecalc kalkyl_linecalc)

# Sammanslagningen: lastfallen, beräkningen, indatat och facit. clashcalc_sample och clashcalc_facit är
# samma program som clashcalc med ett argument. Provet är preliminärt och facit hoppas över (77) utan facitfil.
kalkyl_add_test(clash_cases clash_cases_test.cpp kalkyl_linecalc)
kalkyl_add_test(clashcalc clashcalc_test.cpp kalkyl_clashcalc kalkyl_linecalc)
kalkyl_add_test(clash_input clash_input_test.cpp kalkyl_clashcalc kalkyl_lineheight kalkyl_poletable kalkyl_linecalc kalkyl_tabletext)
add_test(NAME clashcalc_sample COMMAND kalkyl_clashcalc_test sample)
set_tests_properties(clashcalc_sample PROPERTIES LABELS preliminar)
add_test(NAME clashcalc_facit COMMAND kalkyl_clashcalc_test facit)
set_tests_properties(clashcalc_facit PROPERTIES SKIP_RETURN_CODE 77)

# AppLink-klienten mot PoleMate: de rena delarna (JSON, kuvert, tabell, lagersynk) och förbindelsen mot en falsk
# server på en privat kanal med en egen testkontext. Kanalen kan saknas, och testet svarar då 77.
kalkyl_add_test(applink applink_test.cpp kalkyl_applink)
kalkyl_add_test(applink_link applink_link_test.cpp kalkyl_applink)
set_tests_properties(applink_link PROPERTIES TIMEOUT 30 SKIP_RETURN_CODE 77)

# Synken mot PoleMate: urvalet, kropparna, signaturerna, planeraren, statusen och Controller mot en falsk
# Requester (ingen kanal och ingen riktig klocka).
kalkyl_add_test(polematesync polematesync_test.cpp kalkyl_polematesync)

# Plattform och databaser.
kalkyl_add_test(platform platform_test.cpp kalkyl_platform)
kalkyl_add_test(association association_test.cpp kalkyl_platform)
kalkyl_add_test(db db_test.cpp kalkyl_db kalkyl_platform)
kalkyl_add_test(systemdb systemdb_test.cpp kalkyl_systemdb)
kalkyl_add_test(projectdb projectdb_test.cpp kalkyl_projectdb)

# Provprojektet som projectdb-testet lämnar kvar åt röktestet.
target_compile_definitions(kalkyl_projectdb_test PRIVATE KALKYL_PROV_DIR="${CMAKE_BINARY_DIR}/prov")

# Excelfiler och importen av stolptabellen.
kalkyl_add_test(xlsx xlsx_test.cpp kalkyl_xlsx kalkyl_miniz kalkyl_platform)
kalkyl_add_test(poleimport poleimport_test.cpp kalkyl_poleimport kalkyl_xlsx kalkyl_poletable kalkyl_automode kalkyl_tabletext)
kalkyl_add_test(poleimport_flow poleimport_flow_test.cpp kalkyl_poleimport kalkyl_xlsx kalkyl_miniz kalkyl_projectdb kalkyl_platform)
target_compile_definitions(kalkyl_poleimport_flow_test PRIVATE KALKYL_PROV_DIR="${CMAKE_BINARY_DIR}/prov")

# Excel-tabellen i GlazeUI (rena funktionerna, inget fönster).
kalkyl_add_test(sheetgrid sheetgrid_test.cpp kalkyl_sheetgrid kalkyl_tabletext)

# Stolptabellen i en DataGrid (cellLook, inget fönster).
kalkyl_add_test(polegrid polegrid_test.cpp kalkyl_polegrid kalkyl_automode kalkyl_poletable)

# Linhöjdsbladet i ett dolt fönster (svarar 77 utan skärm).
kalkyl_add_test(lineheightsheet lineheightsheet_test.cpp kalkyl_lineheightsheet kalkyl_lineheight)
target_compile_definitions(kalkyl_lineheightsheet_test PRIVATE KALKYL_PROV_DIR="${CMAKE_BINARY_DIR}/prov")
set_tests_properties(lineheightsheet PROPERTIES TIMEOUT 30 SKIP_RETURN_CODE 77)

# Ritningen av stolpens geometri i Sammanslagning: buildDrawing utan fönster och två bilder i ett dolt
# fönster (geometri.png och geometri_spann.png i <build>/prov, hoppas över utan skärm).
kalkyl_add_test(clashgeometryview clashgeometryview_test.cpp kalkyl_clashgeometryview)
target_compile_definitions(kalkyl_clashgeometryview_test PRIVATE KALKYL_PROV_DIR="${CMAKE_BINARY_DIR}/prov")
set_tests_properties(clashgeometryview PROPERTIES TIMEOUT 30)

# Redovisningen i detaljfönstret: cellerna som rena funktioner (clash_report) och bladet i ett dolt fönster
# (redovisning_indata.png, redovisning_resultat.png och geometri_blad.png i <build>/prov, 77 utan skärm).
kalkyl_add_test(clash_report clash_report_test.cpp kalkyl_clashreportsheet kalkyl_clashcalc)
kalkyl_add_test(clashreportsheet clashreportsheet_test.cpp kalkyl_clashreportsheet kalkyl_clashgeometryview kalkyl_clashcalc)
target_compile_definitions(kalkyl_clashreportsheet_test PRIVATE KALKYL_PROV_DIR="${CMAKE_BINARY_DIR}/prov")
set_tests_properties(clashreportsheet PROPERTIES TIMEOUT 30 SKIP_RETURN_CODE 77)

# Spannet i 3D: scenen som rena funktioner (clash_scene) och widgeten i ett dolt fönster
# (scen_alla.png och scen_langs.png i <build>/prov, 77 utan skärm).
kalkyl_add_test(clash_scene clash_scene_test.cpp kalkyl_clashsceneview kalkyl_clashcalc)
kalkyl_add_test(clashsceneview clashsceneview_test.cpp kalkyl_clashsceneview kalkyl_clashcalc)
target_compile_definitions(kalkyl_clashsceneview_test PRIVATE KALKYL_PROV_DIR="${CMAKE_BINARY_DIR}/prov")
set_tests_properties(clashsceneview PROPERTIES TIMEOUT 30 SKIP_RETURN_CODE 77)
