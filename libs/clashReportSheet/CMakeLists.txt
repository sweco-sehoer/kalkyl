# Redovisningen i detaljfönstret för Sammanslagning: de rena funktionerna som bygger bladets celler
# (clash_report) och widgeten som ritar dem (ClashReportSheet). Ett OBJECT-bibliotek, så att
# registreringen (GLAZE_REGISTER_WIDGET) följer med in i kalkyl.exe, och med GLAZE_TOOLS=ON
# också i glaze-render och GlazeBuilder, som då ritar bladet i stället för en ruta med klassnamnet.
add_library(kalkyl_clashreportsheet OBJECT clash_report.cpp clash_report_sheet.cpp)
target_include_directories(kalkyl_clashreportsheet PUBLIC ${PROJECT_SOURCE_DIR}/libs)
target_link_libraries(kalkyl_clashreportsheet PUBLIC glaze kalkyl_clashcalc kalkyl_tabletext PRIVATE kalkyl_warnings)
foreach(tool glaze-render GlazeBuilder)
    if(TARGET ${tool})
        target_link_libraries(${tool} PRIVATE kalkyl_clashreportsheet)
    endif()
endforeach()
