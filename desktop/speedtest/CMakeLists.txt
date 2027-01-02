cmake_minimum_required(VERSION 3.20)
project(zethropol_speedtest LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 Sql)
qt_standard_project_setup(REQUIRES 6.5)

include(CTest)

add_library(zethropol_speedtest_core STATIC
    src/engine/MeasurementTypes.h
    src/engine/MeasurementEngine.h
    src/engine/MeasurementEngine.cpp
    src/engine/ServerRegistry.h
    src/engine/ServerRegistry.cpp
    src/engine/NetworkInspector.h
    src/engine/NetworkInspector.cpp
    src/engine/HistoryStore.h
    src/engine/HistoryStore.cpp
)
set_target_properties(zethropol_speedtest_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(zethropol_speedtest_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/engine)
target_compile_options(zethropol_speedtest_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_speedtest_core PUBLIC Qt6::Core Qt6::Network Qt6::Sql)

add_executable(zethropol-speedtest
    src/app/SpeedTestController.h
    src/app/SpeedTestController.cpp
    src/app/main.cpp
    speedtest_qml.qrc
)
target_include_directories(zethropol-speedtest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/app)
target_compile_options(zethropol-speedtest PRIVATE -Wall -Wextra)
target_link_libraries(zethropol-speedtest PRIVATE
    zethropol_speedtest_core
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

install(TARGETS zethropol-speedtest RUNTIME DESTINATION bin)
install(FILES packaging/zethropol-speedtest.desktop DESTINATION share/applications)
foreach(ICON_SIZE 16 24 32 48 64 128 256 512)
    install(FILES "packaging/icons/${ICON_SIZE}x${ICON_SIZE}/apps/zethropol-speedtest.png"
        DESTINATION "share/icons/hicolor/${ICON_SIZE}x${ICON_SIZE}/apps")
endforeach()

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)

    add_executable(speedtest_engine_test
        tests/LoopbackMockServer.h
        tests/SpeedTestEngineTest.cpp
        src/app/SpeedTestController.h
        src/app/SpeedTestController.cpp
    )
    target_include_directories(speedtest_engine_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/app
        ${CMAKE_CURRENT_SOURCE_DIR}/tests
    )
    target_compile_options(speedtest_engine_test PRIVATE -Wall -Wextra)
    target_compile_definitions(speedtest_engine_test PRIVATE
        SPEEDTEST_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml"
        SPEEDTEST_PLASMOID_DIR="${CMAKE_CURRENT_SOURCE_DIR}/plasmoid"
    )
    target_link_libraries(speedtest_engine_test PRIVATE
        zethropol_speedtest_core
        Qt6::Core
        Qt6::Gui
        Qt6::Network
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    add_test(NAME speedtest_engine_test COMMAND speedtest_engine_test)
    set_tests_properties(speedtest_engine_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
        TIMEOUT 60
    )
endif()

install(DIRECTORY plasmoid/ DESTINATION share/plasma/plasmoids/org.zethropol.plasma.speedtest)
