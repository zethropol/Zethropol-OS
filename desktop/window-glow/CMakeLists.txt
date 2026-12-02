cmake_minimum_required(VERSION 3.20)
project(zethropol_window_glow VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core DBus Gui Qml Quick QuickControls2)
find_package(LayerShellQt REQUIRED)

include(GNUInstallDirs)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

add_library(zethropol_window_glow_core STATIC
    src/WindowGlowTypes.h
    src/WindowGlowTypes.cpp
    src/WindowGlowStore.h
    src/WindowGlowStore.cpp
    src/WindowGlowController.h
    src/WindowGlowController.cpp
    src/OverlayStateModel.h
    src/OverlayStateModel.cpp
)
target_include_directories(zethropol_window_glow_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_options(zethropol_window_glow_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_window_glow_core PUBLIC
    Qt6::Core
    Qt6::DBus
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

qt_add_executable(zethropol-window-glow-cli
    src/cli_main.cpp
)
target_compile_options(zethropol-window-glow-cli PRIVATE -Wall -Wextra)
target_link_libraries(zethropol-window-glow-cli PRIVATE
    zethropol_window_glow_core
)

qt_add_executable(zethropol-window-glow
    src/console_main.cpp
)
target_compile_options(zethropol-window-glow PRIVATE -Wall -Wextra)
target_link_libraries(zethropol-window-glow PRIVATE
    zethropol_window_glow_core
)

qt_add_qml_module(zethropol-window-glow
    URI Zethropol.WindowGlow
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/ZethropolButton.qml
)

qt_add_resources(zethropol-window-glow "window_glow_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-window-glow-256.png
)

qt_add_executable(zethropol-window-glow-daemon
    src/daemon_main.cpp
)
target_compile_options(zethropol-window-glow-daemon PRIVATE -Wall -Wextra)
target_link_libraries(zethropol-window-glow-daemon PRIVATE
    zethropol_window_glow_core
    LayerShellQt::Interface
)

qt_add_qml_module(zethropol-window-glow-daemon
    URI Zethropol.WindowGlowOverlay
    VERSION 1.0
    QML_FILES
        qml/Overlay.qml
)

install(TARGETS zethropol-window-glow zethropol-window-glow-cli zethropol-window-glow-daemon
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES data/org.zethropol.window-glow.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
install(FILES data/zethropol-window-glow-256.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
    RENAME zethropol-window-glow.png
)
install(FILES data/zethropol-window-glow-512.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps
    RENAME zethropol-window-glow.png
)
install(FILES data/zethropol-window-glow.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
)
# Install KWin 6 JavaScript geometry bridge script
install(FILES kwin/zethropol_window_glow/metadata.json
    DESTINATION ${CMAKE_INSTALL_DATADIR}/kwin/scripts/zethropol_window_glow
)
install(FILES kwin/zethropol_window_glow/contents/config/main.xml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/kwin/scripts/zethropol_window_glow/contents/config
)
install(FILES kwin/zethropol_window_glow/contents/code/main.js
    DESTINATION ${CMAKE_INSTALL_DATADIR}/kwin/scripts/zethropol_window_glow/contents/code
)
# Install systemd user service for the click-through overlay daemon
install(FILES deployment/systemd/zethropol-window-glow.service
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/systemd/user
)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)

    qt_add_executable(window_glow_core_test
        tests/WindowGlowCoreTest.cpp
    )
    target_compile_options(window_glow_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(window_glow_core_test PRIVATE
        zethropol_window_glow_core
        Qt6::Test
    )
    add_test(NAME window_glow_core_test COMMAND window_glow_core_test)
    set_tests_properties(window_glow_core_test PROPERTIES TIMEOUT 60)

    qt_add_executable(window_glow_qml_smoke_test
        tests/WindowGlowQmlSmokeTest.cpp
    )
    target_compile_options(window_glow_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(window_glow_qml_smoke_test PRIVATE
        zethropol_window_glow_core
        Qt6::Test
    )
    qt_add_resources(window_glow_qml_smoke_test "window_glow_smoke_qml"
        PREFIX "/qt/qml/Zethropol/WindowGlow"
        FILES
            qml/Main.qml
            qml/ZethropolButton.qml
            qml/Overlay.qml
    )
    qt_add_resources(window_glow_qml_smoke_test "window_glow_smoke_icons"
        PREFIX "/icons"
        BASE "data"
        FILES
            data/zethropol-window-glow-256.png
    )
    add_test(NAME window_glow_qml_smoke_test COMMAND window_glow_qml_smoke_test)
    set_tests_properties(window_glow_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
        TIMEOUT 60
    )
endif()
