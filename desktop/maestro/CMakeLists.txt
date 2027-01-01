cmake_minimum_required(VERSION 3.20)
project(zethropol_maestro VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

include(CTest)

add_library(zethropol_maestro_core STATIC
    src/MaestroEngine.h
    src/MaestroEngine.cpp
)
target_include_directories(zethropol_maestro_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_options(zethropol_maestro_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_maestro_core PUBLIC
    Qt6::Core
)

qt_add_executable(zethropol-maestro
    src/main.cpp
)

qt_add_qml_module(zethropol-maestro
    URI Zethropol.Maestro
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

qt_add_resources(zethropol-maestro "maestro_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-maestro.png
)

target_link_libraries(zethropol-maestro PRIVATE
    zethropol_maestro_core
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
)

install(TARGETS zethropol-maestro RUNTIME DESTINATION bin)
install(FILES data/zethropol-maestro.desktop DESTINATION share/applications)
install(FILES data/zethropol-maestro.png DESTINATION share/icons/hicolor/512x512/apps)
install(FILES data/zethropol-maestro-256.png DESTINATION share/icons/hicolor/256x256/apps RENAME zethropol-maestro.png)
install(FILES data/zethropol-maestro-128.png DESTINATION share/icons/hicolor/128x128/apps RENAME zethropol-maestro.png)
install(FILES data/zethropol-maestro-64.png DESTINATION share/icons/hicolor/64x64/apps RENAME zethropol-maestro.png)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test QuickControls2)

    add_executable(maestro_core_test
        tests/MaestroCoreTest.cpp
    )
    target_compile_options(maestro_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(maestro_core_test PRIVATE
        zethropol_maestro_core
        Qt6::Core
        Qt6::Test
    )
    add_test(NAME maestro_core_test COMMAND maestro_core_test)

    add_executable(maestro_qml_smoke_test
        tests/MaestroQmlSmokeTest.cpp
    )
    qt_add_resources(maestro_qml_smoke_test "maestro_smoke_icons"
        PREFIX "/icons"
        BASE "data"
        FILES
            data/zethropol-maestro.png
    )
    target_compile_definitions(maestro_qml_smoke_test PRIVATE
        MAESTRO_QML_MAIN="${CMAKE_CURRENT_SOURCE_DIR}/qml/Main.qml"
    )
    target_compile_options(maestro_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(maestro_qml_smoke_test PRIVATE
        zethropol_maestro_core
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    add_test(NAME maestro_qml_smoke_test COMMAND maestro_qml_smoke_test)
    set_tests_properties(maestro_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
    )
endif()
