cmake_minimum_required(VERSION 3.16)
project(zethropol_netwatch VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick DBus)

qt_add_executable(zethropol-netwatch
    src/main.cpp
    src/NetWatchClient.cpp
    src/NetWatchClient.h
)

qt_add_qml_module(zethropol-netwatch
    URI Zethropol.NetWatch
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

qt_add_resources(zethropol-netwatch "netwatch_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-netwatch.png
)

target_link_libraries(zethropol-netwatch PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::DBus
)

install(TARGETS zethropol-netwatch RUNTIME DESTINATION bin)
install(FILES data/zethropol-netwatch.desktop DESTINATION share/applications)
install(FILES data/zethropol-netwatch.png DESTINATION share/icons/hicolor/256x256/apps)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(netwatch_client_test
        tests/NetWatchClientTest.cpp
        src/NetWatchClient.cpp
        src/NetWatchClient.h
    )
    target_include_directories(netwatch_client_test PRIVATE src)
    target_link_libraries(netwatch_client_test PRIVATE Qt6::Core Qt6::DBus Qt6::Test)
    add_test(NAME netwatch_client_test COMMAND netwatch_client_test)
endif()
