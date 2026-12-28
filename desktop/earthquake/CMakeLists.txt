cmake_minimum_required(VERSION 3.20)
project(zethropol_earthquake LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Network Qml Quick)

qt_standard_project_setup(REQUIRES 6.5)

include(CTest)

add_library(zethropol_earthquake_core STATIC
    plugin/src/EarthquakeTypes.h
    plugin/src/EarthquakeTypes.cpp
    plugin/src/TurkeyGeoFilter.h
    plugin/src/TurkeyGeoFilter.cpp
    plugin/src/AfadProvider.h
    plugin/src/AfadProvider.cpp
    plugin/src/EarthquakeStore.h
    plugin/src/EarthquakeStore.cpp
    plugin/src/EarthquakeModel.h
    plugin/src/EarthquakeModel.cpp
)
set_target_properties(zethropol_earthquake_core PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
target_include_directories(zethropol_earthquake_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/plugin/src
)
target_compile_options(zethropol_earthquake_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_earthquake_core PUBLIC
    Qt6::Core
    Qt6::Network
    Qt6::Qml
)

qt_add_qml_module(zethropol_earthquake_qml
    URI org.zethropol.earthquake
    VERSION 1.0
    PLUGIN_TARGET zethropol_earthquake_qml
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/earthquake"
    SOURCES
        plugin/src/EarthquakeTypes.h
        plugin/src/EarthquakeTypes.cpp
        plugin/src/TurkeyGeoFilter.h
        plugin/src/TurkeyGeoFilter.cpp
        plugin/src/AfadProvider.h
        plugin/src/AfadProvider.cpp
        plugin/src/EarthquakeStore.h
        plugin/src/EarthquakeStore.cpp
        plugin/src/EarthquakeModel.h
        plugin/src/EarthquakeModel.cpp
)
target_include_directories(zethropol_earthquake_qml PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/plugin/src
)
target_compile_options(zethropol_earthquake_qml PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_earthquake_qml PRIVATE
    Qt6::Core
    Qt6::Network
    Qt6::Qml
)
set_target_properties(zethropol_earthquake_qml PROPERTIES
    INSTALL_RPATH ""
    BUILD_WITH_INSTALL_RPATH TRUE
)

set(ZETHROPOL_PLASMOID_INSTALL_DIR "share/plasma/plasmoids/org.zethropol.plasma.earthquake"
    CACHE PATH "Plasma 6 plasmoid KPackage installation directory")
set(ZETHROPOL_QML_INSTALL_DIR "lib/qt6/qml"
    CACHE PATH "Qt6 QML module installation directory")

install(FILES metadata.json DESTINATION "${ZETHROPOL_PLASMOID_INSTALL_DIR}")
install(FILES icons/zethropol-earthquake-widget.png DESTINATION share/icons/hicolor/512x512/apps)
install(FILES icons/zethropol-earthquake-widget-256.png DESTINATION share/icons/hicolor/256x256/apps RENAME zethropol-earthquake-widget.png)
install(FILES icons/zethropol-earthquake-widget-128.png DESTINATION share/icons/hicolor/128x128/apps RENAME zethropol-earthquake-widget.png)
install(FILES icons/zethropol-earthquake-widget-64.png DESTINATION share/icons/hicolor/64x64/apps RENAME zethropol-earthquake-widget.png)
install(DIRECTORY contents DESTINATION "${ZETHROPOL_PLASMOID_INSTALL_DIR}")
install(TARGETS zethropol_earthquake_qml
    LIBRARY DESTINATION "${ZETHROPOL_QML_INSTALL_DIR}/org/zethropol/earthquake"
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/earthquake/qmldir"
    "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/earthquake/zethropol_earthquake_qml.qmltypes"
    DESTINATION "${ZETHROPOL_QML_INSTALL_DIR}/org/zethropol/earthquake"
    OPTIONAL
)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test QuickControls2)

    add_executable(earthquake_core_test
        tests/EarthquakeCoreTest.cpp
    )
    target_compile_options(earthquake_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(earthquake_core_test PRIVATE
        zethropol_earthquake_core
        Qt6::Test
    )
    add_test(NAME earthquake_core_test COMMAND earthquake_core_test)

    add_executable(earthquake_qml_test
        tests/EarthquakeQmlTest.cpp
    )
    target_compile_options(earthquake_qml_test PRIVATE -Wall -Wextra)
    target_compile_definitions(earthquake_qml_test PRIVATE
        EARTHQUAKE_UI_DIR="${CMAKE_CURRENT_SOURCE_DIR}/contents/ui"
    )
    target_link_libraries(earthquake_qml_test PRIVATE
        zethropol_earthquake_core
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    add_test(NAME earthquake_qml_test COMMAND earthquake_qml_test)
endif()
