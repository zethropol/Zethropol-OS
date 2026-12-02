cmake_minimum_required(VERSION 3.20)
project(zethropol_zepica VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2)

include(GNUInstallDirs)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

add_library(zethropol_zepica_core STATIC
    src/ZepicaTypes.h
    src/ZepicaTypes.cpp
    src/ZepicaStore.h
    src/ZepicaStore.cpp
    src/ZepicaEngine.h
    src/ZepicaEngine.cpp
    src/ZepicaModel.h
    src/ZepicaModel.cpp
)
target_include_directories(zethropol_zepica_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_options(zethropol_zepica_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_zepica_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

# CLI binary
qt_add_executable(zethropol-zepica-cli
    src/cli_main.cpp
)
target_compile_options(zethropol-zepica-cli PRIVATE -Wall -Wextra)
target_link_libraries(zethropol-zepica-cli PRIVATE
    zethropol_zepica_core
)

# Neon Navy Qt6/QML Studio binary
qt_add_executable(zethropol-zepica
    src/studio_main.cpp
)
target_compile_options(zethropol-zepica PRIVATE -Wall -Wextra)
target_link_libraries(zethropol-zepica PRIVATE
    zethropol_zepica_core
)

qt_add_qml_module(zethropol-zepica
    URI Zethropol.Zepica
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/ZethropolButton.qml
)

qt_add_resources(zethropol-zepica "zepica_app_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-zepica-256.png
)

install(TARGETS zethropol-zepica zethropol-zepica-cli
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES data/org.zethropol.zepica.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
install(FILES data/zethropol-zepica-256.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
    RENAME zethropol-zepica.png
)
install(FILES data/zethropol-zepica-512.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps
    RENAME zethropol-zepica.png
)
install(FILES config/zepica.conf.example
    DESTINATION ${CMAKE_INSTALL_DATADIR}/zethropol/zepica
)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)

    qt_add_executable(zepica_core_test
        tests/ZepicaCoreTest.cpp
    )
    target_compile_options(zepica_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(zepica_core_test PRIVATE
        zethropol_zepica_core
        Qt6::Test
    )
    add_test(NAME zepica_core_test COMMAND zepica_core_test)
    set_tests_properties(zepica_core_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 60
    )

    qt_add_executable(zepica_qml_smoke_test
        tests/ZepicaQmlSmokeTest.cpp
    )
    target_compile_options(zepica_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(zepica_qml_smoke_test PRIVATE
        zethropol_zepica_core
        Qt6::Test
    )
    qt_add_resources(zepica_qml_smoke_test "zepica_smoke_qml"
        PREFIX "/qt/qml/Zethropol/Zepica"
        FILES
            qml/Main.qml
            qml/ZethropolButton.qml
    )
    qt_add_resources(zepica_qml_smoke_test "zepica_smoke_icons"
        PREFIX "/icons"
        BASE "data"
        FILES
            data/zethropol-zepica-256.png
    )
    add_test(NAME zepica_qml_smoke_test COMMAND zepica_qml_smoke_test)
    set_tests_properties(zepica_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
        TIMEOUT 60
    )
endif()
