cmake_minimum_required(VERSION 3.20)
project(zethropol_self_care VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

include(CTest)

add_library(zethropol_self_care_core STATIC
    src/SelfCareEngine.h
    src/SelfCareEngine.cpp
)
target_include_directories(zethropol_self_care_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_options(zethropol_self_care_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_self_care_core PUBLIC
    Qt6::Core
)

qt_add_executable(zethropol-self-care
    src/main.cpp
)

qt_add_qml_module(zethropol-self-care
    URI Zethropol.SelfCare
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

qt_add_resources(zethropol-self-care "self_care_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-self-care.png
)

target_link_libraries(zethropol-self-care PRIVATE
    zethropol_self_care_core
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
)

install(TARGETS zethropol-self-care RUNTIME DESTINATION bin)
install(FILES data/zethropol-self-care.desktop DESTINATION share/applications)
install(FILES data/zethropol-self-care.png DESTINATION share/icons/hicolor/512x512/apps)
install(FILES data/zethropol-self-care-256.png DESTINATION share/icons/hicolor/256x256/apps RENAME zethropol-self-care.png)
install(FILES data/zethropol-self-care-128.png DESTINATION share/icons/hicolor/128x128/apps RENAME zethropol-self-care.png)
install(FILES data/zethropol-self-care-64.png DESTINATION share/icons/hicolor/64x64/apps RENAME zethropol-self-care.png)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test QuickControls2)

    add_executable(self_care_core_test
        tests/SelfCareCoreTest.cpp
    )
    target_compile_options(self_care_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(self_care_core_test PRIVATE
        zethropol_self_care_core
        Qt6::Core
        Qt6::Test
    )
    add_test(NAME self_care_core_test COMMAND self_care_core_test)

    add_executable(self_care_qml_smoke_test
        tests/SelfCareQmlSmokeTest.cpp
    )
    qt_add_resources(self_care_qml_smoke_test "self_care_smoke_icons"
        PREFIX "/icons"
        BASE "data"
        FILES
            data/zethropol-self-care.png
    )
    target_compile_definitions(self_care_qml_smoke_test PRIVATE
        SELFCARE_QML_MAIN="${CMAKE_CURRENT_SOURCE_DIR}/qml/Main.qml"
    )
    target_compile_options(self_care_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(self_care_qml_smoke_test PRIVATE
        zethropol_self_care_core
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    add_test(NAME self_care_qml_smoke_test COMMAND self_care_qml_smoke_test)
    set_tests_properties(self_care_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
    )
endif()
