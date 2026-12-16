# Stödbibliotek. Ordningen följer beroendena:
# conductor och tableText ← anCalc, lineCalc och poleTable; poleTable + anCalc ← autoMode ← projectdb;
# core ← platform ← db ← systemdb/projectdb ← appearance; platform ← xlsx ← poleImport (med poleTable och autoMode).
# autoMode ← poleView ← poleGrid; poleView ← lineHeight ← projectdb och lineHeightSheet; lineCalc + lineHeight + poleTable ← clashCalc ← projectdb; lineCalc ← localIceCalc ← projectdb. GUI-biblioteken (appearance, sheetGrid, poleGrid, lineHeightSheet, clashGeometryView, clashReportSheet, clashSceneView) står sist.
# appLink beror bara på glaze_ipc och nlohmann/json (från rotens CMakeLists.txt), aldrig på något annat Kalkyl-bibliotek.
# poleMateSync (urval, kroppar, planerare och Controller för synken mot PoleMate) beror på appLink, poleTable, poleView,
# autoMode, platform, tableText och projectdb (typerna för kopplingen), och står efter projectdb.
# Ett nytt bibliotek läggs till här med en egen add_subdirectory-rad.
add_subdirectory(version)
add_subdirectory(core)
add_subdirectory(appLink)
add_subdirectory(conductor)
add_subdirectory(tableText)
add_subdirectory(poleTable)
add_subdirectory(anCalc)
add_subdirectory(autoMode)
add_subdirectory(poleView)
add_subdirectory(lineHeight)
add_subdirectory(lineCalc)
add_subdirectory(localIceCalc)
add_subdirectory(clashCalc)
add_subdirectory(platform)
add_subdirectory(xlsx)
add_subdirectory(poleImport)
add_subdirectory(db)
add_subdirectory(systemdb)
add_subdirectory(projectdb)
add_subdirectory(poleMateSync)
add_subdirectory(appearance)
add_subdirectory(sheetGrid)
add_subdirectory(poleGrid)
add_subdirectory(lineHeightSheet)
add_subdirectory(clashGeometryView)
add_subdirectory(clashReportSheet)
add_subdirectory(clashSceneView)
