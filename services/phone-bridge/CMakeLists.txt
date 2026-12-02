cmake_minimum_required(VERSION 3.20)
project(zethropol_phone_bridge VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2)

include(GNUInstallDirs)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

add_library(zethropol_phone_bridge_core STATIC
    src/DesktopNotificationListener.h
    src/DesktopNotificationListener.cpp
    src/PhoneBridgeTypes.h
    src/PhoneBridgeTypes.cpp
    src/PhoneBridgeStore.h
    src/PhoneBridgeStore.cpp
    src/PhoneRelayEngine.h
    src/PhoneRelayEngine.cpp
    src/PhoneBridgeModel.h
    src/PhoneBridgeModel.cpp
)
target_include_directories(zethropol_phone_bridge_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_options(zethropol_phone_bridge_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_phone_bridge_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

# CLI & optional user daemon binary
qt_add_executable(zethropol-phone-cli
    src/cli_main.cpp
)
target_compile_options(zethropol-phone-cli PRIVATE -Wall -Wextra)
target_link_libraries(zethropol-phone-cli PRIVATE
    zethropol_phone_bridge_core
)

# Neon Navy Qt6/QML UI binary
qt_add_executable(zethropol-phone-bridge
    src/console_main.cpp
)
target_compile_options(zethropol-phone-bridge PRIVATE -Wall -Wextra)
target_link_libraries(zethropol-phone-bridge PRIVATE
    zethropol_phone_bridge_core
)

qt_add_qml_module(zethropol-phone-bridge
    URI Zethropol.PhoneBridge
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/ZethropolButton.qml
)

qt_add_resources(zethropol-phone-bridge "phone_bridge_app_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-phone-bridge-256.png
)

install(TARGETS zethropol-phone-bridge zethropol-phone-cli
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES data/org.zethropol.phone-bridge.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
install(FILES data/zethropol-phone-bridge-256.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
    RENAME zethropol-phone-bridge.png
)
install(FILES data/zethropol-phone-bridge-512.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps
    RENAME zethropol-phone-bridge.png
)
install(FILES data/zethropol-phone-bridge.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
)
install(FILES config/phone-bridge.conf.example
    DESTINATION ${CMAKE_INSTALL_DATADIR}/zethropol/phone-bridge
)
install(FILES deployment/systemd/zethropol-phone-bridge.service
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/systemd/user
)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)

    qt_add_executable(phone_bridge_core_test
        tests/PhoneBridgeCoreTest.cpp
    )
    target_compile_options(phone_bridge_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(phone_bridge_core_test PRIVATE
        zethropol_phone_bridge_core
        Qt6::Test
    )
    add_test(NAME phone_bridge_core_test COMMAND phone_bridge_core_test)
    set_tests_properties(phone_bridge_core_test PROPERTIES TIMEOUT 60)

    qt_add_executable(phone_bridge_qml_smoke_test
        tests/PhoneBridgeQmlSmokeTest.cpp
    )
    target_compile_options(phone_bridge_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(phone_bridge_qml_smoke_test PRIVATE
        zethropol_phone_bridge_core
        Qt6::Test
    )
    qt_add_resources(phone_bridge_qml_smoke_test "phone_bridge_smoke_qml"
        PREFIX "/qt/qml/Zethropol/PhoneBridge"
        FILES
            qml/Main.qml
            qml/ZethropolButton.qml
    )
    qt_add_resources(phone_bridge_qml_smoke_test "phone_bridge_smoke_icons"
        PREFIX "/icons"
        BASE "data"
        FILES
            data/zethropol-phone-bridge-256.png
    )
    add_test(NAME phone_bridge_qml_smoke_test COMMAND phone_bridge_qml_smoke_test)
    set_tests_properties(phone_bridge_qml_smoke_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
        TIMEOUT 60
    )
endif()
