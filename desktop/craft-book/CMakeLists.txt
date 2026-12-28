cmake_minimum_required(VERSION 3.20)
project(zethropol_craft_book VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

include(CTest)

add_library(zethropol_craft_book_core STATIC
    src/CraftBookEngine.h
    src/CraftBookEngine.cpp
)
target_include_directories(zethropol_craft_book_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_options(zethropol_craft_book_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_craft_book_core PUBLIC
    Qt6::Core
)

qt_add_executable(zethropol-craft-book
    src/main.cpp
)

qt_add_qml_module(zethropol-craft-book
    URI Zethropol.CraftBook
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

qt_add_resources(zethropol-craft-book "craft_book_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-craft-book.png
)

target_link_libraries(zethropol-craft-book PRIVATE
    zethropol_craft_book_core
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
)

install(TARGETS zethropol-craft-book RUNTIME DESTINATION bin)
install(FILES data/zethropol-craft-book.desktop DESTINATION share/applications)
install(FILES data/zethropol-craft-book.png DESTINATION share/icons/hicolor/512x512/apps)
install(FILES data/zethropol-craft-book-256.png DESTINATION share/icons/hicolor/256x256/apps RENAME zethropol-craft-book.png)
install(FILES data/zethropol-craft-book-128.png DESTINATION share/icons/hicolor/128x128/apps RENAME zethropol-craft-book.png)
install(FILES data/zethropol-craft-book-64.png DESTINATION share/icons/hicolor/64x64/apps RENAME zethropol-craft-book.png)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test QuickControls2)

    add_executable(craft_book_core_test
        tests/CraftBookCoreTest.cpp
    )
    target_compile_options(craft_book_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(craft_book_core_test PRIVATE
        zethropol_craft_book_core
        Qt6::Core
        Qt6::Test
    )
    add_test(NAME craft_book_core_test COMMAND craft_book_core_test)

    add_executable(craft_book_qml_smoke_test
        tests/CraftBookQmlSmokeTest.cpp
    )
    qt_add_resources(craft_book_qml_smoke_test "craft_book_smoke_icons"
        PREFIX "/icons"
        BASE "data"
        FILES
            data/zethropol-craft-book.png
    )
    target_compile_definitions(craft_book_qml_smoke_test PRIVATE
        CRAFTBOOK_QML_MAIN="${CMAKE_CURRENT_SOURCE_DIR}/qml/Main.qml"
    )
    target_compile_options(craft_book_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(craft_book_qml_smoke_test PRIVATE
        zethropol_craft_book_core
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    add_test(NAME craft_book_qml_smoke_test COMMAND craft_book_qml_smoke_test)
    set_tests_properties(craft_book_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
    )
endif()
