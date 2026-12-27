cmake_minimum_required(VERSION 3.20)
project(zethropol_notes_widget VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Qml)

qt_standard_project_setup(REQUIRES 6.5)

include(CTest)

# Static core library shared by the QML plugin and unit tests
add_library(zethropol_notes_core STATIC
    plugin/src/NotesStore.h
    plugin/src/NotesStore.cpp
    plugin/src/NotesModel.h
    plugin/src/NotesModel.cpp
)
set_target_properties(zethropol_notes_core PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
target_include_directories(zethropol_notes_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/plugin/src
)
target_compile_options(zethropol_notes_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_notes_core PUBLIC
    Qt6::Core
    Qt6::Qml
)

# Standalone Qt6/QML module plugin (`import org.zethropol.notes 1.0`)
# Installed under /usr/lib/qt6/qml/org/zethropol/notes/ for KDE Plasma 6.
qt_add_qml_module(zethropol_notes_qml
    URI org.zethropol.notes
    VERSION 1.0
    PLUGIN_TARGET zethropol_notes_qml
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/notes"
    SOURCES
        plugin/src/NotesStore.h
        plugin/src/NotesStore.cpp
        plugin/src/NotesModel.h
        plugin/src/NotesModel.cpp
)
target_include_directories(zethropol_notes_qml PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/plugin/src
)
target_compile_options(zethropol_notes_qml PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_notes_qml PRIVATE
    Qt6::Core
    Qt6::Qml
)
set_target_properties(zethropol_notes_qml PROPERTIES
    INSTALL_RPATH ""
    BUILD_WITH_INSTALL_RPATH TRUE
)

# Production install layout: Plasma 6 KPackage + Qt6 QML plugin + scalable widget icon
set(ZETHROPOL_PLASMOID_INSTALL_DIR "share/plasma/plasmoids/org.zethropol.plasma.notes"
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
install(FILES data/zethropol-notes-widget.png
    DESTINATION "share/icons/hicolor/512x512/apps"
)
install(FILES data/zethropol-notes-widget-256.png
    DESTINATION "share/icons/hicolor/256x256/apps"
    RENAME zethropol-notes-widget.png
)
install(FILES data/zethropol-notes-widget-128.png
    DESTINATION "share/icons/hicolor/128x128/apps"
    RENAME zethropol-notes-widget.png
)
install(FILES data/zethropol-notes-widget-64.png
    DESTINATION "share/icons/hicolor/64x64/apps"
    RENAME zethropol-notes-widget.png
)
install(TARGETS zethropol_notes_qml
    LIBRARY DESTINATION "${ZETHROPOL_QML_INSTALL_DIR}/org/zethropol/notes"
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/notes/qmldir"
    "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/notes/zethropol_notes_qml.qmltypes"
    DESTINATION "${ZETHROPOL_QML_INSTALL_DIR}/org/zethropol/notes"
)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Gui Quick QuickControls2 Test)

    add_executable(notes_core_test
        tests/NotesCoreTest.cpp
    )
    target_compile_options(notes_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(notes_core_test PRIVATE
        zethropol_notes_core
        Qt6::Core
        Qt6::Test
    )
    add_test(NAME notes_core_test COMMAND notes_core_test)
    set_tests_properties(notes_core_test PROPERTIES TIMEOUT 60)

    add_executable(notes_qml_test
        tests/NotesQmlTest.cpp
    )
    target_compile_options(notes_qml_test PRIVATE -Wall -Wextra)
    target_link_libraries(notes_qml_test PRIVATE
        zethropol_notes_core
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    target_compile_definitions(notes_qml_test PRIVATE
        NOTES_QML_IMPORT_DIR="${CMAKE_CURRENT_BINARY_DIR}/qml"
        NOTES_TEST_STUB_IMPORT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/qml-stubs"
        NOTES_UI_DIR="${CMAKE_CURRENT_SOURCE_DIR}/contents/ui"
        NOTES_METADATA_JSON="${CMAKE_CURRENT_SOURCE_DIR}/metadata.json"
    )
    add_dependencies(notes_qml_test zethropol_notes_qml)
    add_test(NAME notes_qml_test COMMAND notes_qml_test)
    set_tests_properties(notes_qml_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
        TIMEOUT 60
    )
endif()
