cmake_minimum_required(VERSION 3.16)
project(zethropol_garden VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

qt_add_executable(zethropol-garden
    src/main.cpp
    src/GardenEngine.cpp
    src/GardenEngine.h
)

qt_add_qml_module(zethropol-garden
    URI Zethropol.Garden
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

qt_add_resources(zethropol-garden "garden_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-garden.png
)

target_link_libraries(zethropol-garden PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
)

install(TARGETS zethropol-garden RUNTIME DESTINATION bin)
install(FILES data/zethropol-garden.desktop DESTINATION share/applications)
install(FILES data/zethropol-garden.png DESTINATION share/icons/hicolor/256x256/apps)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(garden_engine_test
        tests/GardenEngineTest.cpp
        src/GardenEngine.cpp
        src/GardenEngine.h
    )
    target_include_directories(garden_engine_test PRIVATE src)
    target_link_libraries(garden_engine_test PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
    add_test(NAME garden_engine_test COMMAND garden_engine_test)
endif()
