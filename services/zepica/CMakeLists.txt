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
    src/ZepicaConfig.h
    src/ZepicaConfig.cpp
    src/ZepicaModelManager.h
    src/ZepicaModelManager.cpp
    src/ZepicaPipelineRouter.h
    src/ZepicaPipelineRouter.cpp
    src/IZepicaHardwareProbe.h
    src/LinuxHardwareProbe.h
    src/LinuxHardwareProbe.cpp
    src/IZepicaBackend.h
    src/ZepicaBackendRegistry.h
    src/ZepicaBackendRegistry.cpp
    src/HttpWorkerBackend.h
    src/HttpWorkerBackend.cpp
    src/SdCppBackend.h
    src/SdCppBackend.cpp
    src/ProcessExecutionOwner.h
    src/ProcessExecutionOwner.cpp
    src/ZepicaResourcePlanner.h
    src/ZepicaResourcePlanner.cpp
    src/ZepicaAsyncRunner.h
    src/ZepicaAsyncRunner.cpp
    src/ZepicaStore.h
    src/ZepicaStore.cpp
    src/ZepicaEngine.h
    src/ZepicaEngine.cpp
    src/ZepicaModel.h
    src/ZepicaModel.cpp
    src/ZepicaDesigner.h
    src/ZepicaDesigner.cpp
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

set_source_files_properties(qml/ZepicaTheme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(zethropol-zepica
    URI Zethropol.Zepica
    VERSION 1.0
    QML_FILES
        qml/ZepicaTheme.qml
        qml/ZepicaSurfaceCard.qml
        qml/ZepicaField.qml
        qml/ZepicaTextArea.qml
        qml/ZepicaSpinBox.qml
        qml/ZepicaTaskProgressBar.qml
        qml/StudioView.qml
        qml/ModelHubView.qml
        qml/LibraryView.qml
        qml/EditView.qml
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

    qt_add_executable(zepica_planning_test
        tests/ZepicaPlanningTest.cpp
    )
    target_compile_options(zepica_planning_test PRIVATE -Wall -Wextra)
    target_link_libraries(zepica_planning_test PRIVATE
        zethropol_zepica_core
        Qt6::Test
    )
    add_test(NAME zepica_planning_test COMMAND zepica_planning_test)
    set_tests_properties(zepica_planning_test PROPERTIES TIMEOUT 60)

    qt_add_executable(zepica_async_runner_test
        tests/ZepicaAsyncRunnerTest.cpp
    )
    target_compile_options(zepica_async_runner_test PRIVATE -Wall -Wextra)
    target_link_libraries(zepica_async_runner_test PRIVATE
        zethropol_zepica_core
        Qt6::Test
    )
    add_test(NAME zepica_async_runner_test COMMAND zepica_async_runner_test)
    set_tests_properties(zepica_async_runner_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 60
    )

    qt_add_executable(zepica_http_worker_backend_test
        tests/HttpWorkerBackendTest.cpp
    )
    target_compile_options(zepica_http_worker_backend_test PRIVATE -Wall -Wextra)
    target_link_libraries(zepica_http_worker_backend_test PRIVATE
        zethropol_zepica_core
        Qt6::Test
    )
    add_test(NAME zepica_http_worker_backend_test COMMAND zepica_http_worker_backend_test)
    set_tests_properties(zepica_http_worker_backend_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 60
    )

    qt_add_executable(zepica_fake_sdcpp_bin
        tests/FakeSdCppMain.cpp
    )
    target_compile_options(zepica_fake_sdcpp_bin PRIVATE -Wall -Wextra)
    target_link_libraries(zepica_fake_sdcpp_bin PRIVATE
        Qt6::Core
        Qt6::Gui
    )

    qt_add_executable(zepica_sdcpp_backend_test
        tests/SdCppBackendTest.cpp
    )
    add_dependencies(zepica_sdcpp_backend_test zepica_fake_sdcpp_bin)
    target_compile_options(zepica_sdcpp_backend_test PRIVATE -Wall -Wextra)
    target_compile_definitions(zepica_sdcpp_backend_test PRIVATE
        FAKE_SDCPP_BIN_PATH="$<TARGET_FILE:zepica_fake_sdcpp_bin>"
    )
    target_link_libraries(zepica_sdcpp_backend_test PRIVATE
        zethropol_zepica_core
        Qt6::Test
    )
    add_test(NAME zepica_sdcpp_backend_test COMMAND zepica_sdcpp_backend_test)
    set_tests_properties(zepica_sdcpp_backend_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 60
    )

    qt_add_executable(zepica_e2e_acceptance_test
        tests/ZepicaE2eAcceptanceTest.cpp
    )
    add_dependencies(zepica_e2e_acceptance_test zepica_fake_sdcpp_bin zethropol-zepica-cli)
    target_compile_options(zepica_e2e_acceptance_test PRIVATE -Wall -Wextra)
    target_compile_definitions(zepica_e2e_acceptance_test PRIVATE
        FAKE_SDCPP_BIN_PATH="$<TARGET_FILE:zepica_fake_sdcpp_bin>"
        ZEPICA_CLI_BIN_PATH="$<TARGET_FILE:zethropol-zepica-cli>"
    )
    target_link_libraries(zepica_e2e_acceptance_test PRIVATE
        zethropol_zepica_core
        Qt6::Test
    )
    add_test(NAME zepica_e2e_acceptance_test COMMAND zepica_e2e_acceptance_test)
    set_tests_properties(zepica_e2e_acceptance_test PROPERTIES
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
    qt_add_qml_module(zepica_qml_smoke_test
        URI Zethropol.Zepica
        VERSION 1.0
        OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/smoke_qml/Zethropol/Zepica"
        QML_FILES
            qml/ZepicaTheme.qml
            qml/ZepicaSurfaceCard.qml
            qml/ZepicaField.qml
            qml/ZepicaTextArea.qml
            qml/ZepicaSpinBox.qml
            qml/ZepicaTaskProgressBar.qml
            qml/StudioView.qml
            qml/ModelHubView.qml
            qml/LibraryView.qml
            qml/EditView.qml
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
