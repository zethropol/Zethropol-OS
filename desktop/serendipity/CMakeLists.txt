cmake_minimum_required(VERSION 3.20)
project(zethropol_serendipity LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick)
qt_standard_project_setup(REQUIRES 6.5)

include(CTest)

add_library(zethropol_serendipity_core STATIC
    plugin/src/SerendipityModel.h
    plugin/src/SerendipityModel.cpp
    serendipity_data.qrc
)
set_target_properties(zethropol_serendipity_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(zethropol_serendipity_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/plugin/src)
target_compile_options(zethropol_serendipity_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_serendipity_core PUBLIC Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick)

qt_add_qml_module(zethropol_serendipity_qml
    URI org.zethropol.serendipity
    VERSION 1.0
    PLUGIN_TARGET zethropol_serendipity_qml
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/serendipity"
    SOURCES
        plugin/src/SerendipityModel.h
        plugin/src/SerendipityModel.cpp
        serendipity_data.qrc
)
target_include_directories(zethropol_serendipity_qml PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/plugin/src)
target_compile_options(zethropol_serendipity_qml PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_serendipity_qml PRIVATE Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick)
set_target_properties(zethropol_serendipity_qml PROPERTIES
    INSTALL_RPATH ""
    BUILD_WITH_INSTALL_RPATH TRUE
)

set(ZETHROPOL_PLASMOID_INSTALL_DIR "share/plasma/plasmoids/org.zethropol.plasma.serendipity"
    CACHE PATH "Plasma 6 plasmoid KPackage installation directory")
set(ZETHROPOL_QML_INSTALL_DIR "lib/qt6/qml"
    CACHE PATH "Qt6 QML module installation directory")

install(FILES metadata.json DESTINATION "${ZETHROPOL_PLASMOID_INSTALL_DIR}")
install(FILES icons/zethropol-serendipity.png DESTINATION share/icons/hicolor/512x512/apps)
install(FILES icons/zethropol-serendipity-256.png DESTINATION share/icons/hicolor/256x256/apps RENAME zethropol-serendipity.png)
install(FILES icons/zethropol-serendipity-128.png DESTINATION share/icons/hicolor/128x128/apps RENAME zethropol-serendipity.png)
install(FILES icons/zethropol-serendipity-64.png DESTINATION share/icons/hicolor/64x64/apps RENAME zethropol-serendipity.png)
install(FILES
    contents/config/main.xml
    contents/config/config.qml
    DESTINATION "${ZETHROPOL_PLASMOID_INSTALL_DIR}/contents/config"
)
install(FILES
    contents/ui/main.qml
    contents/ui/CompactRepresentation.qml
    contents/ui/FullRepresentation.qml
    contents/ui/configGeneral.qml
    DESTINATION "${ZETHROPOL_PLASMOID_INSTALL_DIR}/contents/ui"
)
install(TARGETS zethropol_serendipity_qml
    LIBRARY DESTINATION "${ZETHROPOL_QML_INSTALL_DIR}/org/zethropol/serendipity"
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/serendipity/qmldir"
    "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/serendipity/zethropol_serendipity_qml.qmltypes"
    DESTINATION "${ZETHROPOL_QML_INSTALL_DIR}/org/zethropol/serendipity"
)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Gui Network Quick QuickControls2 Test)

    add_executable(serendipity_test tests/SerendipityTest.cpp)
    target_compile_options(serendipity_test PRIVATE -Wall -Wextra)
    target_compile_definitions(serendipity_test PRIVATE
        SERENDIPITY_QML_IMPORT_DIR="${CMAKE_CURRENT_BINARY_DIR}/qml"
        SERENDIPITY_UI_DIR="${CMAKE_CURRENT_SOURCE_DIR}/contents/ui"
    )
    target_link_libraries(serendipity_test PRIVATE
        zethropol_serendipity_core
        Qt6::Core
        Qt6::Gui
        Qt6::Network
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    add_dependencies(serendipity_test zethropol_serendipity_qml)
    add_test(NAME serendipity_test COMMAND serendipity_test)
    set_tests_properties(serendipity_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
        TIMEOUT 60
    )
endif()
