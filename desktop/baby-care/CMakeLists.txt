cmake_minimum_required(VERSION 3.20)
project(zethropol_baby_care VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

include(CTest)

add_library(zethropol_baby_care_core STATIC
    src/BabyCareEngine.h
    src/BabyCareEngine.cpp
)
target_include_directories(zethropol_baby_care_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_options(zethropol_baby_care_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_baby_care_core PUBLIC
    Qt6::Core
)

qt_add_executable(zethropol-baby-care
    src/main.cpp
)

qt_add_qml_module(zethropol-baby-care
    URI Zethropol.BabyCare
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

qt_add_resources(zethropol-baby-care "baby_care_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-baby-care.png
)

target_link_libraries(zethropol-baby-care PRIVATE
    zethropol_baby_care_core
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
)

install(TARGETS zethropol-baby-care RUNTIME DESTINATION bin)
install(FILES data/zethropol-baby-care.desktop DESTINATION share/applications)
install(FILES data/zethropol-baby-care.png DESTINATION share/icons/hicolor/512x512/apps)
install(FILES data/zethropol-baby-care-256.png DESTINATION share/icons/hicolor/256x256/apps RENAME zethropol-baby-care.png)
install(FILES data/zethropol-baby-care-128.png DESTINATION share/icons/hicolor/128x128/apps RENAME zethropol-baby-care.png)
install(FILES data/zethropol-baby-care-64.png DESTINATION share/icons/hicolor/64x64/apps RENAME zethropol-baby-care.png)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test QuickControls2)

    add_executable(baby_care_core_test
        tests/BabyCareCoreTest.cpp
    )
    target_compile_options(baby_care_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(baby_care_core_test PRIVATE
        zethropol_baby_care_core
        Qt6::Core
        Qt6::Test
    )
    add_test(NAME baby_care_core_test COMMAND baby_care_core_test)

    add_executable(baby_care_qml_smoke_test
        tests/BabyCareQmlSmokeTest.cpp
    )
    qt_add_resources(baby_care_qml_smoke_test "baby_care_smoke_icons"
        PREFIX "/icons"
        BASE "data"
        FILES
            data/zethropol-baby-care.png
    )
    target_compile_definitions(baby_care_qml_smoke_test PRIVATE
        BABYCARE_QML_MAIN="${CMAKE_CURRENT_SOURCE_DIR}/qml/Main.qml"
    )
    target_compile_options(baby_care_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(baby_care_qml_smoke_test PRIVATE
        zethropol_baby_care_core
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    add_test(NAME baby_care_qml_smoke_test COMMAND baby_care_qml_smoke_test)
    set_tests_properties(baby_care_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
    )
endif()
