cmake_minimum_required(VERSION 3.20)
project(zethropol_coffee_lab VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

include(CTest)

add_library(zethropol_coffee_lab_core STATIC
    src/CoffeeLabEngine.h
    src/CoffeeLabEngine.cpp
)
target_include_directories(zethropol_coffee_lab_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_options(zethropol_coffee_lab_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_coffee_lab_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Network
)

qt_add_executable(zethropol-coffee-lab
    src/main.cpp
)

qt_add_qml_module(zethropol-coffee-lab
    URI Zethropol.CoffeeLab
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

qt_add_resources(zethropol-coffee-lab "coffee_lab_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-coffee-lab.png
)

target_link_libraries(zethropol-coffee-lab PRIVATE
    zethropol_coffee_lab_core
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

install(TARGETS zethropol-coffee-lab RUNTIME DESTINATION bin)
install(FILES data/zethropol-coffee-lab.desktop DESTINATION share/applications)
install(FILES data/zethropol-coffee-lab.png DESTINATION share/icons/hicolor/512x512/apps)
install(FILES data/zethropol-coffee-lab-256.png DESTINATION share/icons/hicolor/256x256/apps RENAME zethropol-coffee-lab.png)
install(FILES data/zethropol-coffee-lab-128.png DESTINATION share/icons/hicolor/128x128/apps RENAME zethropol-coffee-lab.png)
install(FILES data/zethropol-coffee-lab-64.png DESTINATION share/icons/hicolor/64x64/apps RENAME zethropol-coffee-lab.png)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test QuickControls2)

    add_executable(coffee_lab_core_test
        tests/CoffeeLabCoreTest.cpp
    )
    target_compile_options(coffee_lab_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(coffee_lab_core_test PRIVATE
        zethropol_coffee_lab_core
        Qt6::Core
        Qt6::Network
        Qt6::Test
    )
    add_test(NAME coffee_lab_core_test COMMAND coffee_lab_core_test)

    add_executable(coffee_lab_qml_smoke_test
        tests/CoffeeLabQmlSmokeTest.cpp
    )
    qt_add_resources(coffee_lab_qml_smoke_test "coffee_lab_smoke_icons"
        PREFIX "/icons"
        BASE "data"
        FILES
            data/zethropol-coffee-lab.png
    )
    target_compile_definitions(coffee_lab_qml_smoke_test PRIVATE
        COFFEELAB_QML_MAIN="${CMAKE_CURRENT_SOURCE_DIR}/qml/Main.qml"
    )
    target_compile_options(coffee_lab_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(coffee_lab_qml_smoke_test PRIVATE
        zethropol_coffee_lab_core
        Qt6::Core
        Qt6::Gui
        Qt6::Network
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    add_test(NAME coffee_lab_qml_smoke_test COMMAND coffee_lab_qml_smoke_test)
    set_tests_properties(coffee_lab_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
    )
endif()
