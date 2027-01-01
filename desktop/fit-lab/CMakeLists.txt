cmake_minimum_required(VERSION 3.20)
project(zethropol_fit_lab VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

include(CTest)

add_library(zethropol_fit_lab_core STATIC
    src/FitLabEngine.h
    src/FitLabEngine.cpp
)
target_include_directories(zethropol_fit_lab_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_options(zethropol_fit_lab_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_fit_lab_core PUBLIC
    Qt6::Core
)

qt_add_executable(zethropol-fit-lab
    src/main.cpp
)

qt_add_qml_module(zethropol-fit-lab
    URI Zethropol.FitLab
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/ExerciseIllustration.qml
)

qt_add_resources(zethropol-fit-lab "fit_lab_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-fit-lab.png
)

target_link_libraries(zethropol-fit-lab PRIVATE
    zethropol_fit_lab_core
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
)

install(TARGETS zethropol-fit-lab RUNTIME DESTINATION bin)
install(FILES data/zethropol-fit-lab.desktop DESTINATION share/applications)
install(FILES data/zethropol-fit-lab.png DESTINATION share/icons/hicolor/512x512/apps)
install(FILES data/zethropol-fit-lab-256.png DESTINATION share/icons/hicolor/256x256/apps RENAME zethropol-fit-lab.png)
install(FILES data/zethropol-fit-lab-128.png DESTINATION share/icons/hicolor/128x128/apps RENAME zethropol-fit-lab.png)
install(FILES data/zethropol-fit-lab-64.png DESTINATION share/icons/hicolor/64x64/apps RENAME zethropol-fit-lab.png)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test QuickControls2)

    add_executable(fit_lab_core_test
        tests/FitLabCoreTest.cpp
    )
    target_compile_options(fit_lab_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(fit_lab_core_test PRIVATE
        zethropol_fit_lab_core
        Qt6::Core
        Qt6::Test
    )
    add_test(NAME fit_lab_core_test COMMAND fit_lab_core_test)

    add_executable(fit_lab_qml_smoke_test
        tests/FitLabQmlSmokeTest.cpp
    )
    qt_add_resources(fit_lab_qml_smoke_test "fit_lab_smoke_icons"
        PREFIX "/icons"
        BASE "data"
        FILES
            data/zethropol-fit-lab.png
    )
    target_compile_definitions(fit_lab_qml_smoke_test PRIVATE
        FITLAB_QML_MAIN="${CMAKE_CURRENT_SOURCE_DIR}/qml/Main.qml"
    )
    target_compile_options(fit_lab_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(fit_lab_qml_smoke_test PRIVATE
        zethropol_fit_lab_core
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    add_test(NAME fit_lab_qml_smoke_test COMMAND fit_lab_qml_smoke_test)
    set_tests_properties(fit_lab_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
    )
endif()
