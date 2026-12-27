cmake_minimum_required(VERSION 3.16)
project(zethropol_recipe_book LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick Network)

qt_add_executable(zethropol-recipe-book
    src/main.cpp
    src/RecipeBookEngine.cpp
    src/RecipeBookEngine.h
)

qt_add_qml_module(zethropol-recipe-book
    URI Zethropol.RecipeBook
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

qt_add_resources(zethropol-recipe-book "recipe_book_icons"
    PREFIX "/icons"
    BASE "icons"
    FILES
        icons/zethropol-recipe-book.png
)

target_link_libraries(zethropol-recipe-book PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::Network
)

install(TARGETS zethropol-recipe-book RUNTIME DESTINATION bin)
install(FILES data/zethropol-recipe-book.desktop DESTINATION share/applications)
install(FILES icons/zethropol-recipe-book.png DESTINATION share/icons/hicolor/512x512/apps)
install(FILES icons/zethropol-recipe-book-256.png DESTINATION share/icons/hicolor/256x256/apps RENAME zethropol-recipe-book.png)
install(FILES icons/zethropol-recipe-book-128.png DESTINATION share/icons/hicolor/128x128/apps RENAME zethropol-recipe-book.png)
install(FILES icons/zethropol-recipe-book-64.png DESTINATION share/icons/hicolor/64x64/apps RENAME zethropol-recipe-book.png)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(recipe_book_engine_test
        tests/RecipeBookEngineTest.cpp
        src/RecipeBookEngine.cpp
        src/RecipeBookEngine.h
    )
    target_include_directories(recipe_book_engine_test PRIVATE src)
    target_link_libraries(recipe_book_engine_test PRIVATE Qt6::Core Qt6::Network Qt6::Test)
    add_test(NAME recipe_book_engine_test COMMAND recipe_book_engine_test)
endif()
