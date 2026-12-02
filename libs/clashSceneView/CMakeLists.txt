# Spannet i 3D i detaljfönstret: scenen som rena funktioner (clash_scene) och widgeten ClashSceneView, en
# glaze::Canvas. Ett OBJECT-bibliotek, så att registreringen (GLAZE_REGISTER_WIDGET) följer med in i
# kalkyl.exe, och med GLAZE_TOOLS=ON också i glaze-render och GlazeBuilder, som då ritar vyn i stället för
# en ruta med klassnamnet. Både scenen och widgeten ligger i samma mål, och testerna länkar det.
add_library(kalkyl_clashsceneview OBJECT clash_scene.cpp clash_scene_view.cpp)
target_include_directories(kalkyl_clashsceneview PUBLIC ${PROJECT_SOURCE_DIR}/libs)
target_link_libraries(kalkyl_clashsceneview PUBLIC glaze kalkyl_clashcalc PRIVATE kalkyl_warnings)
foreach(tool glaze-render GlazeBuilder)
    if(TARGET ${tool})
        target_link_libraries(${tool} PRIVATE kalkyl_clashsceneview)
    endif()
endforeach()
