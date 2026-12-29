cmake_minimum_required(VERSION 3.20)
project(zethropol_read_space VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

include(CTest)

add_library(zethropol_read_space_core STATIC
    src/ReadSpaceEngine.h
    src/ReadSpaceEngine.cpp
)
target_include_directories(zethropol_read_space_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_options(zethropol_read_space_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_read_space_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Network
)

qt_add_executable(zethropol-read-space
    src/main.cpp
)

qt_add_qml_module(zethropol-read-space
    URI Zethropol.ReadSpace
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

qt_add_resources(zethropol-read-space "read_space_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-read-space.png
)

target_link_libraries(zethropol-read-space PRIVATE
    zethropol_read_space_core
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
)

install(TARGETS zethropol-read-space RUNTIME DESTINATION bin)
install(FILES data/zethropol-read-space.desktop DESTINATION share/applications)
install(FILES data/zethropol-read-space.png DESTINATION share/icons/hicolor/512x512/apps)
install(FILES data/zethropol-read-space-256.png DESTINATION share/icons/hicolor/256x256/apps RENAME zethropol-read-space.png)
install(FILES data/zethropol-read-space-128.png DESTINATION share/icons/hicolor/128x128/apps RENAME zethropol-read-space.png)
install(FILES data/zethropol-read-space-64.png DESTINATION share/icons/hicolor/64x64/apps RENAME zethropol-read-space.png)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test QuickControls2)

    add_executable(read_space_core_test
        tests/ReadSpaceCoreTest.cpp
    )
    target_compile_options(read_space_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(read_space_core_test PRIVATE
        zethropol_read_space_core
        Qt6::Core
        Qt6::Gui
        Qt6::Network
        Qt6::Test
    )
    add_test(NAME read_space_core_test COMMAND read_space_core_test)

    add_executable(read_space_qml_smoke_test
        tests/ReadSpaceQmlSmokeTest.cpp
    )
    qt_add_resources(read_space_qml_smoke_test "read_space_smoke_icons"
        PREFIX "/icons"
        BASE "data"
        FILES
            data/zethropol-read-space.png
    )
    target_compile_definitions(read_space_qml_smoke_test PRIVATE
        READSPACE_QML_MAIN="${CMAKE_CURRENT_SOURCE_DIR}/qml/Main.qml"
    )
    target_compile_options(read_space_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(read_space_qml_smoke_test PRIVATE
        zethropol_read_space_core
        Qt6::Core
        Qt6::Gui
        Qt6::Network
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    add_test(NAME read_space_qml_smoke_test COMMAND read_space_qml_smoke_test)
    set_tests_properties(read_space_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
    )
endif()
