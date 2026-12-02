cmake_minimum_required(VERSION 3.20)
project(zethropol_widget_scaling VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2)

include(GNUInstallDirs)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

add_library(zethropol_widget_scaling_core STATIC
    src/WidgetScalingTypes.h
    src/WidgetScalingTypes.cpp
    src/ScalingStore.h
    src/ScalingStore.cpp
    src/WidgetScalingController.h
    src/WidgetScalingController.cpp
)
target_include_directories(zethropol_widget_scaling_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_options(zethropol_widget_scaling_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_widget_scaling_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

qt_add_executable(zethropol-widget-scaling-cli
    src/cli_main.cpp
)
target_compile_options(zethropol-widget-scaling-cli PRIVATE -Wall -Wextra)
target_link_libraries(zethropol-widget-scaling-cli PRIVATE
    zethropol_widget_scaling_core
)

qt_add_executable(zethropol-widget-scaling
    src/console_main.cpp
)
target_compile_options(zethropol-widget-scaling PRIVATE -Wall -Wextra)
target_link_libraries(zethropol-widget-scaling PRIVATE
    zethropol_widget_scaling_core
)

qt_add_qml_module(zethropol-widget-scaling
    URI Zethropol.WidgetScaling
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/ZethropolButton.qml
)

qt_add_resources(zethropol-widget-scaling "widget_scaling_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-widget-scaling-256.png
)

install(TARGETS zethropol-widget-scaling zethropol-widget-scaling-cli
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES data/org.zethropol.widget-scaling.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
install(FILES data/zethropol-widget-scaling-256.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
    RENAME zethropol-widget-scaling.png
)
install(FILES data/zethropol-widget-scaling-512.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps
    RENAME zethropol-widget-scaling.png
)
install(FILES data/zethropol-widget-scaling.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)

    qt_add_executable(widget_scaling_core_test
        tests/WidgetScalingCoreTest.cpp
    )
    target_compile_options(widget_scaling_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(widget_scaling_core_test PRIVATE
        zethropol_widget_scaling_core
        Qt6::Test
    )
    add_test(NAME widget_scaling_core_test COMMAND widget_scaling_core_test)
    set_tests_properties(widget_scaling_core_test PROPERTIES TIMEOUT 60)

    qt_add_executable(widget_scaling_qml_smoke_test
        tests/WidgetScalingQmlSmokeTest.cpp
    )
    target_compile_options(widget_scaling_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(widget_scaling_qml_smoke_test PRIVATE
        zethropol_widget_scaling_core
        Qt6::Test
    )
    qt_add_resources(widget_scaling_qml_smoke_test "widget_scaling_smoke_qml"
        PREFIX "/qt/qml/Zethropol/WidgetScaling"
        FILES
            qml/Main.qml
            qml/ZethropolButton.qml
    )
    qt_add_resources(widget_scaling_qml_smoke_test "widget_scaling_smoke_icons"
        PREFIX "/icons"
        BASE "data"
        FILES
            data/zethropol-widget-scaling-256.png
    )
    add_test(NAME widget_scaling_qml_smoke_test COMMAND widget_scaling_qml_smoke_test)
    set_tests_properties(widget_scaling_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
        TIMEOUT 60
    )
endif()
