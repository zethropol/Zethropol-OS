cmake_minimum_required(VERSION 3.20)
project(zethropol_todo_widget VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Qml)

qt_standard_project_setup(REQUIRES 6.5)

include(CTest)

add_library(zethropol_todo_core STATIC
    plugin/src/TaskStore.h
    plugin/src/TaskStore.cpp
    plugin/src/TaskModel.h
    plugin/src/TaskModel.cpp
)
set_target_properties(zethropol_todo_core PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
target_include_directories(zethropol_todo_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/plugin/src
)
target_compile_options(zethropol_todo_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_todo_core PUBLIC
    Qt6::Core
    Qt6::Qml
)

qt_add_qml_module(zethropol_todo_qml
    URI org.zethropol.todo
    VERSION 1.0
    PLUGIN_TARGET zethropol_todo_qml
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/todo"
    SOURCES
        plugin/src/TaskStore.h
        plugin/src/TaskStore.cpp
        plugin/src/TaskModel.h
        plugin/src/TaskModel.cpp
)
target_include_directories(zethropol_todo_qml PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/plugin/src
)
target_compile_options(zethropol_todo_qml PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_todo_qml PRIVATE
    Qt6::Core
    Qt6::Qml
)
set_target_properties(zethropol_todo_qml PROPERTIES
    INSTALL_RPATH ""
    BUILD_WITH_INSTALL_RPATH TRUE
)

set(ZETHROPOL_PLASMOID_INSTALL_DIR "share/plasma/plasmoids/org.zethropol.plasma.todo"
    CACHE PATH "Plasma 6 plasmoid KPackage installation directory")
set(ZETHROPOL_QML_INSTALL_DIR "lib/qt6/qml"
    CACHE PATH "Qt6 QML module installation directory")

install(FILES metadata.json
    DESTINATION "${ZETHROPOL_PLASMOID_INSTALL_DIR}"
)
install(FILES
    contents/config/main.xml
    contents/config/config.qml
    DESTINATION "${ZETHROPOL_PLASMOID_INSTALL_DIR}/contents/config"
)
install(FILES
    contents/ui/main.qml
    contents/ui/CompactRepresentation.qml
    contents/ui/FullRepresentation.qml
    contents/ui/WidgetScalingHelper.qml
    contents/ui/ZethropolButton.qml
    contents/ui/configGeneral.qml
    DESTINATION "${ZETHROPOL_PLASMOID_INSTALL_DIR}/contents/ui"
)
install(FILES data/zethropol-todo.png
    DESTINATION "share/icons/hicolor/512x512/apps"
)
install(FILES data/zethropol-todo-256.png
    DESTINATION "share/icons/hicolor/256x256/apps"
    RENAME zethropol-todo.png
)
install(FILES data/zethropol-todo-128.png
    DESTINATION "share/icons/hicolor/128x128/apps"
    RENAME zethropol-todo.png
)
install(FILES data/zethropol-todo-64.png
    DESTINATION "share/icons/hicolor/64x64/apps"
    RENAME zethropol-todo.png
)
install(TARGETS zethropol_todo_qml
    LIBRARY DESTINATION "${ZETHROPOL_QML_INSTALL_DIR}/org/zethropol/todo"
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/todo/qmldir"
    "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/todo/zethropol_todo_qml.qmltypes"
    DESTINATION "${ZETHROPOL_QML_INSTALL_DIR}/org/zethropol/todo"
)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Gui Quick QuickControls2 Test)

    add_executable(todo_store_model_test
        tests/TaskStoreModelTest.cpp
    )
    target_compile_options(todo_store_model_test PRIVATE -Wall -Wextra)
    target_link_libraries(todo_store_model_test PRIVATE
        zethropol_todo_core
        Qt6::Core
        Qt6::Test
    )
    add_test(NAME todo_store_model_test COMMAND todo_store_model_test)
    set_tests_properties(todo_store_model_test PROPERTIES TIMEOUT 60)

    add_executable(todo_qml_smoke_test
        tests/TodoQmlSmokeTest.cpp
    )
    target_compile_options(todo_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(todo_qml_smoke_test PRIVATE
        zethropol_todo_core
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    target_compile_definitions(todo_qml_smoke_test PRIVATE
        TODO_QML_IMPORT_DIR="${CMAKE_CURRENT_BINARY_DIR}/qml"
        TODO_TEST_STUB_IMPORT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/qml-stubs"
        TODO_UI_DIR="${CMAKE_CURRENT_SOURCE_DIR}/contents/ui"
        TODO_METADATA_JSON="${CMAKE_CURRENT_SOURCE_DIR}/metadata.json"
    )
    add_dependencies(todo_qml_smoke_test zethropol_todo_qml)
    add_test(NAME todo_qml_smoke_test COMMAND todo_qml_smoke_test)
    set_tests_properties(todo_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
        TIMEOUT 60
    )
endif()
