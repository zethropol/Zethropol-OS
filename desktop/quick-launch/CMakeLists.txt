cmake_minimum_required(VERSION 3.20)
project(zethropol_quick_launch_widget VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Qml)

qt_standard_project_setup(REQUIRES 6.5)

include(CTest)

add_library(zethropol_quicklaunch_core STATIC
    plugin/src/LauncherStore.h
    plugin/src/LauncherStore.cpp
    plugin/src/QuickLaunchModel.h
    plugin/src/QuickLaunchModel.cpp
)
set_target_properties(zethropol_quicklaunch_core PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
target_include_directories(zethropol_quicklaunch_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/plugin/src
)
target_compile_options(zethropol_quicklaunch_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_quicklaunch_core PUBLIC
    Qt6::Core
    Qt6::Qml
)

qt_add_qml_module(zethropol_quicklaunch_qml
    URI org.zethropol.quicklaunch
    VERSION 1.0
    PLUGIN_TARGET zethropol_quicklaunch_qml
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/quicklaunch"
    SOURCES
        plugin/src/LauncherStore.h
        plugin/src/LauncherStore.cpp
        plugin/src/QuickLaunchModel.h
        plugin/src/QuickLaunchModel.cpp
)
target_include_directories(zethropol_quicklaunch_qml PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/plugin/src
)
target_compile_options(zethropol_quicklaunch_qml PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_quicklaunch_qml PRIVATE
    Qt6::Core
    Qt6::Qml
)
set_target_properties(zethropol_quicklaunch_qml PROPERTIES
    INSTALL_RPATH ""
    BUILD_WITH_INSTALL_RPATH TRUE
)

set(ZETHROPOL_PLASMOID_INSTALL_DIR "share/plasma/plasmoids/org.zethropol.plasma.quicklaunch"
    CACHE PATH "Plasma 6 plasmoid KPackage installation directory")
set(ZETHROPOL_QML_INSTALL_DIR "lib/qt6/qml"
    CACHE PATH "Qt6 QML module installation directory")

install(FILES metadata.json
    DESTINATION "${ZETHROPOL_PLASMOID_INSTALL_DIR}"
)
install(FILES
    contents/config/main.xml
    contents/config/config.qml
    DESTINATION "${ZETHROPOL_PLASMOID_INSTALL_DIR}/contents/config"
)
install(FILES
    contents/ui/main.qml
    contents/ui/CompactRepresentation.qml
    contents/ui/FullRepresentation.qml
    contents/ui/WidgetScalingHelper.qml
    contents/ui/ZethropolButton.qml
    contents/ui/configGeneral.qml
    DESTINATION "${ZETHROPOL_PLASMOID_INSTALL_DIR}/contents/ui"
)
install(FILES data/zethropol-quick-launch-widget.png
    DESTINATION "share/icons/hicolor/512x512/apps"
)
install(FILES data/zethropol-quick-launch-widget-256.png
    DESTINATION "share/icons/hicolor/256x256/apps"
    RENAME zethropol-quick-launch-widget.png
)
install(FILES data/zethropol-quick-launch-widget-128.png
    DESTINATION "share/icons/hicolor/128x128/apps"
    RENAME zethropol-quick-launch-widget.png
)
install(FILES data/zethropol-quick-launch-widget-64.png
    DESTINATION "share/icons/hicolor/64x64/apps"
    RENAME zethropol-quick-launch-widget.png
)
install(TARGETS zethropol_quicklaunch_qml
    LIBRARY DESTINATION "${ZETHROPOL_QML_INSTALL_DIR}/org/zethropol/quicklaunch"
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/quicklaunch/qmldir"
    "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/quicklaunch/zethropol_quicklaunch_qml.qmltypes"
    DESTINATION "${ZETHROPOL_QML_INSTALL_DIR}/org/zethropol/quicklaunch"
)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Gui Quick QuickControls2 Test)

    add_executable(quicklaunch_core_test
        tests/QuickLaunchCoreTest.cpp
    )
    target_compile_options(quicklaunch_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(quicklaunch_core_test PRIVATE
        zethropol_quicklaunch_core
        Qt6::Core
        Qt6::Test
    )
    add_test(NAME quicklaunch_core_test COMMAND quicklaunch_core_test)
    set_tests_properties(quicklaunch_core_test PROPERTIES TIMEOUT 60)

    add_executable(quicklaunch_qml_test
        tests/QuickLaunchQmlTest.cpp
    )
    target_compile_options(quicklaunch_qml_test PRIVATE -Wall -Wextra)
    target_link_libraries(quicklaunch_qml_test PRIVATE
        zethropol_quicklaunch_core
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    target_compile_definitions(quicklaunch_qml_test PRIVATE
        QUICKLAUNCH_QML_IMPORT_DIR="${CMAKE_CURRENT_BINARY_DIR}/qml"
        QUICKLAUNCH_TEST_STUB_IMPORT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/qml-stubs"
        QUICKLAUNCH_UI_DIR="${CMAKE_CURRENT_SOURCE_DIR}/contents/ui"
        QUICKLAUNCH_METADATA_JSON="${CMAKE_CURRENT_SOURCE_DIR}/metadata.json"
    )
    add_dependencies(quicklaunch_qml_test zethropol_quicklaunch_qml)
    add_test(NAME quicklaunch_qml_test COMMAND quicklaunch_qml_test)
    set_tests_properties(quicklaunch_qml_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
        TIMEOUT 60
    )
endif()
