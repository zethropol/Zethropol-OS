cmake_minimum_required(VERSION 3.20)
project(zethropol_scent_lab VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

include(CTest)

add_library(zethropol_scent_lab_core STATIC
    src/ScentLabEngine.h
    src/ScentLabEngine.cpp
)
target_include_directories(zethropol_scent_lab_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_options(zethropol_scent_lab_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_scent_lab_core PUBLIC
    Qt6::Core
)

qt_add_executable(zethropol-scent-lab
    src/main.cpp
)

qt_add_qml_module(zethropol-scent-lab
    URI Zethropol.ScentLab
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

qt_add_resources(zethropol-scent-lab "scent_lab_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-scent-lab.png
)

target_link_libraries(zethropol-scent-lab PRIVATE
    zethropol_scent_lab_core
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
)

install(TARGETS zethropol-scent-lab RUNTIME DESTINATION bin)
install(FILES data/zethropol-scent-lab.desktop DESTINATION share/applications)
install(FILES data/zethropol-scent-lab.png DESTINATION share/icons/hicolor/512x512/apps)
install(FILES data/zethropol-scent-lab-256.png DESTINATION share/icons/hicolor/256x256/apps RENAME zethropol-scent-lab.png)
install(FILES data/zethropol-scent-lab-128.png DESTINATION share/icons/hicolor/128x128/apps RENAME zethropol-scent-lab.png)
install(FILES data/zethropol-scent-lab-64.png DESTINATION share/icons/hicolor/64x64/apps RENAME zethropol-scent-lab.png)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test QuickControls2)

    add_executable(scent_lab_core_test
        tests/ScentLabCoreTest.cpp
    )
    target_compile_options(scent_lab_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(scent_lab_core_test PRIVATE
        zethropol_scent_lab_core
        Qt6::Core
        Qt6::Test
    )
    add_test(NAME scent_lab_core_test COMMAND scent_lab_core_test)

    add_executable(scent_lab_qml_smoke_test
        tests/ScentLabQmlSmokeTest.cpp
    )
    qt_add_resources(scent_lab_qml_smoke_test "scent_lab_smoke_icons"
        PREFIX "/icons"
        BASE "data"
        FILES
            data/zethropol-scent-lab.png
    )
    target_compile_definitions(scent_lab_qml_smoke_test PRIVATE
        SCENTLAB_QML_MAIN="${CMAKE_CURRENT_SOURCE_DIR}/qml/Main.qml"
    )
    target_compile_options(scent_lab_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(scent_lab_qml_smoke_test PRIVATE
        zethropol_scent_lab_core
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    add_test(NAME scent_lab_qml_smoke_test COMMAND scent_lab_qml_smoke_test)
    set_tests_properties(scent_lab_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
    )
endif()
