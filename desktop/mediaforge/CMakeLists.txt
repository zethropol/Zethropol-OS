cmake_minimum_required(VERSION 3.16)
project(zethropol_mediaforge VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

qt_add_executable(zethropol-mediaforge
    src/main.cpp
    src/MediaForgeEngine.cpp
    src/MediaForgeEngine.h
)

qt_add_qml_module(zethropol-mediaforge
    URI Zethropol.MediaForge
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

qt_add_resources(zethropol-mediaforge "mediaforge_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-mediaforge.png
)

target_link_libraries(zethropol-mediaforge PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
)

install(TARGETS zethropol-mediaforge RUNTIME DESTINATION bin)
install(FILES data/zethropol-mediaforge.desktop DESTINATION share/applications)
install(FILES data/zethropol-mediaforge.png DESTINATION share/icons/hicolor/256x256/apps)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(mediaforge_engine_test
        tests/MediaForgeEngineTest.cpp
        src/MediaForgeEngine.cpp
        src/MediaForgeEngine.h
    )
    target_include_directories(mediaforge_engine_test PRIVATE src)
    target_link_libraries(mediaforge_engine_test PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME mediaforge_engine_test COMMAND mediaforge_engine_test)
endif()
