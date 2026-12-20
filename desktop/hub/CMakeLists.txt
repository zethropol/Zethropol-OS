cmake_minimum_required(VERSION 3.22)
project(zethropol-hub VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Test)
qt_standard_project_setup(REQUIRES 6.5)

add_library(zethropol_hub_core STATIC
    src/HubPackage.h
    src/HubCatalog.h
    src/HubCatalog.cpp
    src/HubModel.h
    src/HubModel.cpp
)

target_include_directories(zethropol_hub_core PUBLIC src)
target_link_libraries(zethropol_hub_core PUBLIC Qt6::Core)

qt_add_executable(zethropol-hub
    src/main.cpp
)

set_source_files_properties(qml/OrbitTheme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
    QT_RESOURCE_ALIAS OrbitTheme.qml
)
set_source_files_properties(qml/Main.qml PROPERTIES
    QT_RESOURCE_ALIAS Main.qml
)

qt_add_qml_module(zethropol-hub
    URI Zethropol.Hub
    VERSION 1.0
    QML_FILES
        qml/OrbitTheme.qml
        qml/Main.qml
    NO_CACHEGEN
)

target_link_libraries(zethropol-hub PRIVATE
    zethropol_hub_core
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

include(GNUInstallDirs)
install(TARGETS zethropol-hub RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/zethropol-hub.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/zethropol-hub.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
install(FILES packaging/zethropol-hub.png DESTINATION ${CMAKE_INSTALL_DATADIR}/pixmaps)

enable_testing()
add_executable(hub_catalog_test tests/HubCatalogTest.cpp)
target_link_libraries(hub_catalog_test PRIVATE zethropol_hub_core Qt6::Test)
add_test(NAME hub_catalog_test COMMAND hub_catalog_test)
