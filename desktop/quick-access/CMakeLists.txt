cmake_minimum_required(VERSION 3.20)
project(zethropol_quick_access_widget VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml)

qt_standard_project_setup(REQUIRES 6.5)

include(CTest)

add_library(zethropol_quickaccess_core STATIC
    plugin/src/QuickAccessStore.h
    plugin/src/QuickAccessStore.cpp
    plugin/src/QuickAccessModel.h
    plugin/src/QuickAccessModel.cpp
)
set_target_properties(zethropol_quickaccess_core PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
target_include_directories(zethropol_quickaccess_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/plugin/src
)
target_compile_options(zethropol_quickaccess_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_quickaccess_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
)

qt_add_qml_module(zethropol_quickaccess_qml
    URI org.zethropol.quickaccess
    VERSION 1.0
    PLUGIN_TARGET zethropol_quickaccess_qml
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/quickaccess"
    SOURCES
        plugin/src/QuickAccessStore.h
        plugin/src/QuickAccessStore.cpp
        plugin/src/QuickAccessModel.h
        plugin/src/QuickAccessModel.cpp
)
target_include_directories(zethropol_quickaccess_qml PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/plugin/src
)
target_compile_options(zethropol_quickaccess_qml PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_quickaccess_qml PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
)
set_target_properties(zethropol_quickaccess_qml PROPERTIES
    INSTALL_RPATH ""
    BUILD_WITH_INSTALL_RPATH TRUE
)

set(ZETHROPOL_PLASMOID_INSTALL_DIR "share/plasma/plasmoids/org.zethropol.plasma.quickaccess"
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
install(FILES data/zethropol-quick-access-widget.png
    DESTINATION "share/icons/hicolor/512x512/apps"
)
install(FILES data/zethropol-quick-access-widget-256.png
    DESTINATION "share/icons/hicolor/256x256/apps"
    RENAME zethropol-quick-access-widget.png
)
install(FILES data/zethropol-quick-access-widget-128.png
    DESTINATION "share/icons/hicolor/128x128/apps"
    RENAME zethropol-quick-access-widget.png
)
install(FILES data/zethropol-quick-access-widget-64.png
    DESTINATION "share/icons/hicolor/64x64/apps"
    RENAME zethropol-quick-access-widget.png
)
install(TARGETS zethropol_quickaccess_qml
    LIBRARY DESTINATION "${ZETHROPOL_QML_INSTALL_DIR}/org/zethropol/quickaccess"
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/quickaccess/qmldir"
    "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/quickaccess/zethropol_quickaccess_qml.qmltypes"
    DESTINATION "${ZETHROPOL_QML_INSTALL_DIR}/org/zethropol/quickaccess"
)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Quick QuickControls2 Test)

    add_executable(quickaccess_core_test
        tests/QuickAccessCoreTest.cpp
    )
    target_compile_options(quickaccess_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(quickaccess_core_test PRIVATE
        zethropol_quickaccess_core
        Qt6::Core
        Qt6::Gui
        Qt6::Test
    )
    add_test(NAME quickaccess_core_test COMMAND quickaccess_core_test)
    set_tests_properties(quickaccess_core_test PROPERTIES TIMEOUT 60)

    add_executable(quickaccess_qml_test
        tests/QuickAccessQmlTest.cpp
    )
    target_compile_options(quickaccess_qml_test PRIVATE -Wall -Wextra)
    target_link_libraries(quickaccess_qml_test PRIVATE
        zethropol_quickaccess_core
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    target_compile_definitions(quickaccess_qml_test PRIVATE
        QUICKACCESS_QML_IMPORT_DIR="${CMAKE_CURRENT_BINARY_DIR}/qml"
        QUICKACCESS_TEST_STUB_IMPORT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/qml-stubs"
        QUICKACCESS_UI_DIR="${CMAKE_CURRENT_SOURCE_DIR}/contents/ui"
        QUICKACCESS_METADATA_JSON="${CMAKE_CURRENT_SOURCE_DIR}/metadata.json"
    )
    add_dependencies(quickaccess_qml_test zethropol_quickaccess_qml)
    add_test(NAME quickaccess_qml_test COMMAND quickaccess_qml_test)
    set_tests_properties(quickaccess_qml_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
        TIMEOUT 60
    )
endif()
