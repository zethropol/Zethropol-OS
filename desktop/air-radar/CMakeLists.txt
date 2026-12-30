cmake_minimum_required(VERSION 3.22)
project(zethropol-air-radar VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Network Sql Location Positioning)
qt_standard_project_setup(REQUIRES 6.5)

add_library(zethropol_air_radar_core STATIC
    src/FlightTypes.h
    src/IFlightProvider.h
    src/AdsbLolProvider.h
    src/AdsbLolProvider.cpp
    src/OpenSkyProvider.h
    src/OpenSkyProvider.cpp
    src/Dump1090Provider.h
    src/Dump1090Provider.cpp
    src/FailoverFlightProvider.h
    src/FailoverFlightProvider.cpp
    src/FlightAlertEngine.h
    src/FlightAlertEngine.cpp
    src/AirRadarStore.h
    src/AirRadarStore.cpp
    src/AirRadarModel.h
    src/AirRadarModel.cpp
)

target_include_directories(zethropol_air_radar_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(zethropol_air_radar_core PUBLIC
    Qt6::Core
    Qt6::Network
    Qt6::Sql
)

qt_add_executable(zethropol-air-radar
    src/main.cpp
)

set_source_files_properties(qml/AirRadarTheme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
    QT_RESOURCE_ALIAS AirRadarTheme.qml
)
set_source_files_properties(qml/Main.qml PROPERTIES QT_RESOURCE_ALIAS Main.qml)
set_source_files_properties(qml/MapView.qml PROPERTIES QT_RESOURCE_ALIAS MapView.qml)
set_source_files_properties(qml/RetroRadarView.qml PROPERTIES QT_RESOURCE_ALIAS RetroRadarView.qml)
set_source_files_properties(qml/FlightDetailPanel.qml PROPERTIES QT_RESOURCE_ALIAS FlightDetailPanel.qml)

qt_add_qml_module(zethropol-air-radar
    URI Zethropol.AirRadar
    VERSION 1.0
    NO_IMPORT_SCAN
    QML_FILES
        qml/AirRadarTheme.qml
        qml/Main.qml
        qml/MapView.qml
        qml/RetroRadarView.qml
        qml/FlightDetailPanel.qml
)

target_link_libraries(zethropol-air-radar PRIVATE
    zethropol_air_radar_core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Location
    Qt6::Positioning
)

qt_add_resources(zethropol-air-radar "air_radar_icons"
    PREFIX "/air-radar"
    FILES
        data/zethropol-air-radar.png
)

include(GNUInstallDirs)
install(TARGETS zethropol-air-radar RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/org.zethropol.airradar.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/zethropol-air-radar-256.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps RENAME zethropol-air-radar.png)
install(FILES data/zethropol-air-radar.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps RENAME zethropol-air-radar.png)
install(DIRECTORY plasmoid/ DESTINATION ${CMAKE_INSTALL_DATADIR}/plasma/plasmoids/org.zethropol.plasma.airradar)

option(BUILD_TESTING "Build Air Radar unit and QML smoke tests" ON)
if(BUILD_TESTING)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)

    add_executable(air_radar_core_test tests/AirRadarCoreTest.cpp)
    target_link_libraries(air_radar_core_test PRIVATE zethropol_air_radar_core Qt6::Test)
    add_test(NAME air_radar_core_test COMMAND air_radar_core_test)

    add_executable(air_radar_qml_smoke_test tests/AirRadarQmlSmokeTest.cpp)
    qt_add_qml_module(air_radar_qml_smoke_test
        URI Zethropol.AirRadar
        VERSION 1.0
        NO_IMPORT_SCAN
        OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/test_qml/Zethropol/AirRadar"
        QML_FILES
            qml/AirRadarTheme.qml
            qml/Main.qml
            qml/MapView.qml
            qml/RetroRadarView.qml
            qml/FlightDetailPanel.qml
    )
    qt_add_resources(air_radar_qml_smoke_test "air_radar_test_icons"
        PREFIX "/air-radar"
        FILES
            data/zethropol-air-radar.png
    )
    target_link_libraries(air_radar_qml_smoke_test PRIVATE
        zethropol_air_radar_core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Location
        Qt6::Positioning
        Qt6::Test
    )
    add_test(NAME air_radar_qml_smoke_test COMMAND air_radar_qml_smoke_test)
endif()
