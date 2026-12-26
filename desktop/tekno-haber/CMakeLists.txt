cmake_minimum_required(VERSION 3.22)
project(zethropol-tekno-haber VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 Test)
qt_standard_project_setup(REQUIRES 6.5)

add_library(zethropol_teknohaber_core STATIC
    src/NewsItem.h
    src/NewsFilter.h
    src/NewsFilter.cpp
    src/RssParser.h
    src/RssParser.cpp
    src/NewsTranslator.h
    src/NewsTranslator.cpp
    src/NewsModel.h
    src/NewsModel.cpp
)

target_include_directories(zethropol_teknohaber_core PUBLIC src)
target_link_libraries(zethropol_teknohaber_core PUBLIC Qt6::Core Qt6::Gui Qt6::Network)
set_target_properties(zethropol_teknohaber_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Desktop Application
qt_add_executable(zethropol-tekno-haber
    src/main.cpp
)

set_source_files_properties(qml/OrbitTheme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
    QT_RESOURCE_ALIAS OrbitTheme.qml
)
set_source_files_properties(qml/Main.qml PROPERTIES
    QT_RESOURCE_ALIAS Main.qml
)

qt_add_qml_module(zethropol-tekno-haber
    URI Zethropol.TeknoHaber
    VERSION 1.0
    QML_FILES
        qml/OrbitTheme.qml
        qml/Main.qml
    NO_CACHEGEN
)

target_link_libraries(zethropol-tekno-haber PRIVATE
    zethropol_teknohaber_core
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

# Plasma Widget QML Plugin (org.zethropol.teknohaber)
qt_add_qml_module(zethropol_teknohaber_qml
    URI org.zethropol.teknohaber
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/org/zethropol/teknohaber"
    PLUGIN_TARGET zethropol_teknohaber_qml
    CLASS_NAME TeknoHaberPlugin
    NO_GENERATE_PLUGIN_SOURCE
    SOURCES
        src/TeknoHaberPlugin.h
        src/TeknoHaberPlugin.cpp
    NO_CACHEGEN
)

target_link_libraries(zethropol_teknohaber_qml PRIVATE
    zethropol_teknohaber_core
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
)

include(GNUInstallDirs)
install(TARGETS zethropol-tekno-haber RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/zethropol-tekno-haber.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/zethropol-tekno-haber.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
install(FILES packaging/zethropol-tekno-haber.png DESTINATION ${CMAKE_INSTALL_DATADIR}/pixmaps)

# Install QML plugin for Plasma widget
set(ZETH_QML_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/qt6/qml/org/zethropol/teknohaber")
install(TARGETS zethropol_teknohaber_qml
    LIBRARY DESTINATION "${ZETH_QML_INSTALL_DIR}"
    RUNTIME DESTINATION "${ZETH_QML_INSTALL_DIR}"
)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/org/zethropol/teknohaber/qmldir"
    DESTINATION "${ZETH_QML_INSTALL_DIR}"
)

# Install Plasma Plasmoid
install(DIRECTORY plasmoid/
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/plasmoids/org.zethropol.teknohaber"
)

enable_testing()
add_executable(teknohaber_test tests/TeknoHaberTest.cpp)
target_link_libraries(teknohaber_test PRIVATE zethropol_teknohaber_core Qt6::Test)
add_test(NAME teknohaber_test COMMAND teknohaber_test)
