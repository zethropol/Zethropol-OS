cmake_minimum_required(VERSION 3.16)
project(zethropol_doclens LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

qt_add_executable(zethropol-doclens
    src/main.cpp
    src/DocLensEngine.cpp
    src/DocLensEngine.h
)

qt_add_qml_module(zethropol-doclens
    URI Zethropol.DocLens
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

qt_add_resources(zethropol-doclens "doclens_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-doclens.png
)

target_link_libraries(zethropol-doclens PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
)

install(TARGETS zethropol-doclens RUNTIME DESTINATION bin)
install(FILES data/zethropol-doclens.desktop DESTINATION share/applications)
install(FILES data/zethropol-doclens.png DESTINATION share/icons/hicolor/256x256/apps)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(doclens_engine_test
        tests/DocLensEngineTest.cpp
        src/DocLensEngine.cpp
        src/DocLensEngine.h
    )
    target_include_directories(doclens_engine_test PRIVATE src)
    target_link_libraries(doclens_engine_test PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
    add_test(NAME doclens_engine_test COMMAND doclens_engine_test)
endif()
