cmake_minimum_required(VERSION 3.20)
project(zethropol_ferment_lab VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

include(CTest)

add_library(zethropol_ferment_lab_core STATIC
    src/FermentLabEngine.h
    src/FermentLabEngine.cpp
)
target_include_directories(zethropol_ferment_lab_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_options(zethropol_ferment_lab_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_ferment_lab_core PUBLIC
    Qt6::Core
    Qt6::Network
)

qt_add_executable(zethropol-ferment-lab
    src/main.cpp
)

qt_add_qml_module(zethropol-ferment-lab
    URI Zethropol.FermentLab
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

qt_add_resources(zethropol-ferment-lab "ferment_lab_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-ferment-lab.png
)

target_link_libraries(zethropol-ferment-lab PRIVATE
    zethropol_ferment_lab_core
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
)

install(TARGETS zethropol-ferment-lab RUNTIME DESTINATION bin)
install(FILES data/zethropol-ferment-lab.desktop DESTINATION share/applications)
install(FILES data/zethropol-ferment-lab.png DESTINATION share/icons/hicolor/512x512/apps)
install(FILES data/zethropol-ferment-lab-256.png DESTINATION share/icons/hicolor/256x256/apps RENAME zethropol-ferment-lab.png)
install(FILES data/zethropol-ferment-lab-128.png DESTINATION share/icons/hicolor/128x128/apps RENAME zethropol-ferment-lab.png)
install(FILES data/zethropol-ferment-lab-64.png DESTINATION share/icons/hicolor/64x64/apps RENAME zethropol-ferment-lab.png)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test QuickControls2)

    add_executable(ferment_lab_core_test
        tests/FermentLabCoreTest.cpp
    )
    target_compile_options(ferment_lab_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(ferment_lab_core_test PRIVATE
        zethropol_ferment_lab_core
        Qt6::Core
        Qt6::Network
        Qt6::Test
    )
    add_test(NAME ferment_lab_core_test COMMAND ferment_lab_core_test)

    add_executable(ferment_lab_qml_smoke_test
        tests/FermentLabQmlSmokeTest.cpp
    )
    qt_add_resources(ferment_lab_qml_smoke_test "ferment_lab_smoke_icons"
        PREFIX "/icons"
        BASE "data"
        FILES
            data/zethropol-ferment-lab.png
    )
    target_compile_definitions(ferment_lab_qml_smoke_test PRIVATE
        FERMENTLAB_QML_MAIN="${CMAKE_CURRENT_SOURCE_DIR}/qml/Main.qml"
    )
    target_compile_options(ferment_lab_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(ferment_lab_qml_smoke_test PRIVATE
        zethropol_ferment_lab_core
        Qt6::Core
        Qt6::Gui
        Qt6::Network
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    add_test(NAME ferment_lab_qml_smoke_test COMMAND ferment_lab_qml_smoke_test)
    set_tests_properties(ferment_lab_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
    )
endif()
