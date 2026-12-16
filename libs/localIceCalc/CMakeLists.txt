# Lokal islast som rena funktioner: indata, källor, validering, beräkningen i lägena Excel och Ny och
# texterna. Includes skrivs som "localIceCalc/local_ice_calc.h". lineCalc är PUBLIC eftersom headern
# använder LineInput, LineResult och CalcMode, och tableText är PRIVATE för talen i texterna.
add_library(kalkyl_localicecalc STATIC local_ice_calc.cpp local_ice_source.cpp local_ice_solve.cpp)
target_include_directories(kalkyl_localicecalc PUBLIC ${PROJECT_SOURCE_DIR}/libs)
target_link_libraries(kalkyl_localicecalc PUBLIC kalkyl_linecalc PRIVATE kalkyl_tabletext kalkyl_warnings)
