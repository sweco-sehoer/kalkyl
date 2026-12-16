# AppLink-klienten mot PoleMate: JSON, kuvertet, hello, felkoderna, tabellen över frågor, lagersynken och
# förbindelsen över glaze_ipc. Beror bara på glaze_ipc (med glaze_threads) och nlohmann/json, aldrig på glaze.
add_library(kalkyl_applink STATIC
    json.cpp
    envelope.cpp
    hello.cpp
    errors.cpp
    requests.cpp
    layer_sync.cpp
    link.cpp)
target_include_directories(kalkyl_applink PUBLIC ${PROJECT_SOURCE_DIR}/libs)
target_link_libraries(kalkyl_applink PUBLIC nlohmann_json::nlohmann_json glaze_ipc PRIVATE kalkyl_warnings)
