cmake_minimum_required(VERSION 3.20)
project(zethropol_ancha VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2)

include(GNUInstallDirs)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

add_library(zethropol_ancha_core STATIC
    src/AnchaTypes.h
    src/AnchaTypes.cpp
    src/AnchaStore.h
    src/AnchaStore.cpp
    src/AnchaOrchestrator.h
    src/AnchaOrchestrator.cpp
    src/AnchaModel.h
    src/AnchaModel.cpp
)
target_include_directories(zethropol_ancha_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_options(zethropol_ancha_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_ancha_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

# CLI binary
qt_add_executable(zethropol-ancha-cli
    src/cli_main.cpp
)
target_compile_options(zethropol-ancha-cli PRIVATE -Wall -Wextra)
target_link_libraries(zethropol-ancha-cli PRIVATE
    zethropol_ancha_core
)

# Neon Navy Qt6/QML Console binary
qt_add_executable(zethropol-ancha
    src/console_main.cpp
)
target_compile_options(zethropol-ancha PRIVATE -Wall -Wextra)
target_link_libraries(zethropol-ancha PRIVATE
    zethropol_ancha_core
)

qt_add_qml_module(zethropol-ancha
    URI Zethropol.Ancha
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/ZethropolButton.qml
)

qt_add_resources(zethropol-ancha "ancha_app_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-ancha-256.png
)

install(TARGETS zethropol-ancha zethropol-ancha-cli
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES data/org.zethropol.ancha.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
install(FILES data/zethropol-ancha-256.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
    RENAME zethropol-ancha.png
)
install(FILES data/zethropol-ancha-512.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps
    RENAME zethropol-ancha.png
)
install(FILES config/ancha.conf.example
    DESTINATION ${CMAKE_INSTALL_DATADIR}/zethropol/ancha
)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)

    qt_add_executable(ancha_core_test
        tests/AnchaCoreTest.cpp
    )
    target_compile_options(ancha_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(ancha_core_test PRIVATE
        zethropol_ancha_core
        Qt6::Test
    )
    add_test(NAME ancha_core_test COMMAND ancha_core_test)
    set_tests_properties(ancha_core_test PROPERTIES TIMEOUT 60)

    qt_add_executable(ancha_qml_smoke_test
        tests/AnchaQmlSmokeTest.cpp
    )
    target_compile_options(ancha_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(ancha_qml_smoke_test PRIVATE
        zethropol_ancha_core
        Qt6::Test
    )
    qt_add_resources(ancha_qml_smoke_test "ancha_smoke_qml"
        PREFIX "/qt/qml/Zethropol/Ancha"
        FILES
            qml/Main.qml
            qml/ZethropolButton.qml
    )
    qt_add_resources(ancha_qml_smoke_test "ancha_smoke_icons"
        PREFIX "/icons"
        BASE "data"
        FILES
            data/zethropol-ancha-256.png
    )
    add_test(NAME ancha_qml_smoke_test COMMAND ancha_qml_smoke_test)
    set_tests_properties(ancha_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
        TIMEOUT 60
    )
endif()
