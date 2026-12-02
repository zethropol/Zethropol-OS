cmake_minimum_required(VERSION 3.20)
project(zethropol_zetone VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2)

include(GNUInstallDirs)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

add_library(zethropol_zetone_core STATIC
    src/TurkishPhonetics.h
    src/TurkishPhonetics.cpp
    src/ZetoneTypes.h
    src/ZetoneTypes.cpp
    src/ZetoneStore.h
    src/ZetoneStore.cpp
    src/ZetoneEngine.h
    src/ZetoneEngine.cpp
    src/ZetoneModel.h
    src/ZetoneModel.cpp
)
target_include_directories(zethropol_zetone_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_options(zethropol_zetone_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_zetone_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

# CLI binary
qt_add_executable(zethropol-zetone-cli
    src/cli_main.cpp
)
target_compile_options(zethropol-zetone-cli PRIVATE -Wall -Wextra)
target_link_libraries(zethropol-zetone-cli PRIVATE
    zethropol_zetone_core
)

# Neon Navy Qt6/QML Studio binary
qt_add_executable(zethropol-zetone
    src/studio_main.cpp
)
target_compile_options(zethropol-zetone PRIVATE -Wall -Wextra)
target_link_libraries(zethropol-zetone PRIVATE
    zethropol_zetone_core
)

qt_add_qml_module(zethropol-zetone
    URI Zethropol.Zetone
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/ZethropolButton.qml
)

qt_add_resources(zethropol-zetone "zetone_app_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-zetone-256.png
)

install(TARGETS zethropol-zetone zethropol-zetone-cli
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES data/org.zethropol.zetone.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
install(FILES data/zethropol-zetone-256.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
    RENAME zethropol-zetone.png
)
install(FILES data/zethropol-zetone-512.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps
    RENAME zethropol-zetone.png
)
install(FILES config/zetone.conf.example
    DESTINATION ${CMAKE_INSTALL_DATADIR}/zethropol/zetone
)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)

    qt_add_executable(zetone_core_test
        tests/ZetoneCoreTest.cpp
    )
    target_compile_options(zetone_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(zetone_core_test PRIVATE
        zethropol_zetone_core
        Qt6::Test
    )
    add_test(NAME zetone_core_test COMMAND zetone_core_test)
    set_tests_properties(zetone_core_test PROPERTIES TIMEOUT 60)

    qt_add_executable(zetone_qml_smoke_test
        tests/ZetoneQmlSmokeTest.cpp
    )
    target_compile_options(zetone_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(zetone_qml_smoke_test PRIVATE
        zethropol_zetone_core
        Qt6::Test
    )
    qt_add_resources(zetone_qml_smoke_test "zetone_smoke_qml"
        PREFIX "/qt/qml/Zethropol/Zetone"
        FILES
            qml/Main.qml
            qml/ZethropolButton.qml
    )
    qt_add_resources(zetone_qml_smoke_test "zetone_smoke_icons"
        PREFIX "/icons"
        BASE "data"
        FILES
            data/zethropol-zetone-256.png
    )
    add_test(NAME zetone_qml_smoke_test COMMAND zetone_qml_smoke_test)
    set_tests_properties(zetone_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
        TIMEOUT 60
    )
endif()
