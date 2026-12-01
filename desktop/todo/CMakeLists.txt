cmake_minimum_required(VERSION 3.20)
project(zethropol_todo VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2)

include(GNUInstallDirs)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

add_library(zethropol_todo_core STATIC
    src/TaskStore.h
    src/TaskStore.cpp
    src/TaskModel.h
    src/TaskModel.cpp
)
target_include_directories(zethropol_todo_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_options(zethropol_todo_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_todo_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

qt_add_executable(zethropol-todo
    src/main.cpp
)
target_compile_options(zethropol-todo PRIVATE -Wall -Wextra)
target_link_libraries(zethropol-todo PRIVATE
    zethropol_todo_core
)

qt_add_qml_module(zethropol-todo
    URI Zethropol.Todo
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/ZethropolButton.qml
        qml/TaskCard.qml
        qml/TaskEditorDialog.qml
        qml/ConfirmDialog.qml
)

qt_add_resources(zethropol-todo "todo_app_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-todo-256.png
)

install(TARGETS zethropol-todo
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES data/org.zethropol.todo.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
install(FILES data/zethropol-todo-256.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
    RENAME zethropol-todo.png
)
install(FILES data/zethropol-todo.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)

    qt_add_executable(todo_store_model_test
        tests/TaskStoreModelTest.cpp
    )
    target_compile_options(todo_store_model_test PRIVATE -Wall -Wextra)
    target_link_libraries(todo_store_model_test PRIVATE
        zethropol_todo_core
        Qt6::Test
    )
    add_test(NAME todo_store_model_test COMMAND todo_store_model_test)

    qt_add_executable(todo_qml_smoke_test
        tests/TodoQmlSmokeTest.cpp
    )
    target_compile_options(todo_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(todo_qml_smoke_test PRIVATE
        zethropol_todo_core
        Qt6::Test
    )
    qt_add_resources(todo_qml_smoke_test "todo_smoke_qml"
        PREFIX "/qt/qml/Zethropol/Todo"
        FILES
            qml/Main.qml
            qml/ZethropolButton.qml
            qml/TaskCard.qml
            qml/TaskEditorDialog.qml
            qml/ConfirmDialog.qml
    )
    add_test(NAME todo_qml_smoke_test COMMAND todo_qml_smoke_test)
    set_tests_properties(todo_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
        TIMEOUT 60
    )
endif()
