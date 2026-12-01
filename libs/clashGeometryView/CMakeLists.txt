# Ritningen av stolpens geometri i fliken Sammanslagning, en egen GlazeUI-widget. Ett OBJECT-bibliotek,
# så att registreringen (GLAZE_REGISTER_WIDGET) följer med in i kalkyl.exe, och med GLAZE_TOOLS=ON
# också i glaze-render och GlazeBuilder, som då ritar geometrin i stället för en ruta med klassnamnet.
add_library(kalkyl_clashgeometryview OBJECT clash_geometry_view.cpp)
target_include_directories(kalkyl_clashgeometryview PUBLIC ${PROJECT_SOURCE_DIR}/libs)
target_link_libraries(kalkyl_clashgeometryview PUBLIC glaze PRIVATE kalkyl_warnings)
foreach(tool glaze-render GlazeBuilder)
    if(TARGET ${tool})
        target_link_libraries(${tool} PRIVATE kalkyl_clashgeometryview)
    endif()
endforeach()
