# Det Kalkyl-specifika i synken mot PoleMate: urvalet, kropparna, signaturerna, statusmodellen, planeraren och
# Controller. Ren logik över applink::Requester, utan GUI och utan beroende av glaze.
add_library(kalkyl_polematesync STATIC
    selection.cpp
    bodies.cpp
    signature.cpp
    status.cpp
    plan.cpp
    controller.cpp)
target_include_directories(kalkyl_polematesync PUBLIC ${PROJECT_SOURCE_DIR}/libs)
target_link_libraries(kalkyl_polematesync
    PUBLIC kalkyl_applink kalkyl_poletable kalkyl_projectdb
    PRIVATE kalkyl_poleview kalkyl_automode kalkyl_platform kalkyl_tabletext kalkyl_warnings)
