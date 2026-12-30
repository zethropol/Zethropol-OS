cmake_minimum_required(VERSION 3.20)
project(zethropol_device_center VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core DBus Gui Network Qml Quick QuickControls2 WebSockets)
find_package(Qt6 QUIET COMPONENTS Quick3D)
find_package(OpenSSL REQUIRED)
find_package(Protobuf CONFIG QUIET)
if(NOT Protobuf_FOUND)
    find_package(Protobuf REQUIRED)
endif()
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(QRENCODE QUIET IMPORTED_TARGET libqrencode)
endif()

include(GNUInstallDirs)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

set(ZETHROPOL_AGENT_PROTO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../proto")
set(ZETHROPOL_AGENT_PROTO_FILE "${ZETHROPOL_AGENT_PROTO_DIR}/zethropol_agent_pairing_v1.proto")
set(ZETHROPOL_AGENT_TRANSFER_PROTO_FILE "${ZETHROPOL_AGENT_PROTO_DIR}/zethropol_agent_transfer_v1.proto")
set(ZETHROPOL_AGENT_EVENTS_PROTO_FILE "${ZETHROPOL_AGENT_PROTO_DIR}/zethropol_agent_events_v1.proto")
set(ZETHROPOL_AGENT_APPS_PROTO_FILE "${ZETHROPOL_AGENT_PROTO_DIR}/zethropol_agent_apps_v1.proto")
set(ZETHROPOL_AGENT_CONTROLS_PROTO_FILE "${ZETHROPOL_AGENT_PROTO_DIR}/zethropol_agent_controls_v1.proto")
set(ZETHROPOL_AGENT_PROTO_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/proto")
file(MAKE_DIRECTORY "${ZETHROPOL_AGENT_PROTO_GEN_DIR}")
set(ZETHROPOL_AGENT_PROTO_SRCS
    "${ZETHROPOL_AGENT_PROTO_GEN_DIR}/zethropol_agent_pairing_v1.pb.cc"
    "${ZETHROPOL_AGENT_PROTO_GEN_DIR}/zethropol_agent_pairing_v1.pb.h"
    "${ZETHROPOL_AGENT_PROTO_GEN_DIR}/zethropol_agent_transfer_v1.pb.cc"
    "${ZETHROPOL_AGENT_PROTO_GEN_DIR}/zethropol_agent_transfer_v1.pb.h"
    "${ZETHROPOL_AGENT_PROTO_GEN_DIR}/zethropol_agent_events_v1.pb.cc"
    "${ZETHROPOL_AGENT_PROTO_GEN_DIR}/zethropol_agent_events_v1.pb.h"
    "${ZETHROPOL_AGENT_PROTO_GEN_DIR}/zethropol_agent_apps_v1.pb.cc"
    "${ZETHROPOL_AGENT_PROTO_GEN_DIR}/zethropol_agent_apps_v1.pb.h"
    "${ZETHROPOL_AGENT_PROTO_GEN_DIR}/zethropol_agent_controls_v1.pb.cc"
    "${ZETHROPOL_AGENT_PROTO_GEN_DIR}/zethropol_agent_controls_v1.pb.h"
)
add_custom_command(
    OUTPUT ${ZETHROPOL_AGENT_PROTO_SRCS}
    COMMAND protobuf::protoc
            --proto_path=${ZETHROPOL_AGENT_PROTO_DIR}
            --cpp_out=${ZETHROPOL_AGENT_PROTO_GEN_DIR}
            ${ZETHROPOL_AGENT_PROTO_FILE}
            ${ZETHROPOL_AGENT_TRANSFER_PROTO_FILE}
            ${ZETHROPOL_AGENT_EVENTS_PROTO_FILE}
            ${ZETHROPOL_AGENT_APPS_PROTO_FILE}
            ${ZETHROPOL_AGENT_CONTROLS_PROTO_FILE}
    DEPENDS ${ZETHROPOL_AGENT_PROTO_FILE} ${ZETHROPOL_AGENT_TRANSFER_PROTO_FILE} ${ZETHROPOL_AGENT_EVENTS_PROTO_FILE} ${ZETHROPOL_AGENT_APPS_PROTO_FILE} ${ZETHROPOL_AGENT_CONTROLS_PROTO_FILE}
    COMMENT "Generating C++ Protobuf sources for Agent pairing, transfer, events, apps, and controls v1 protos"
)

add_library(zethropol_device_center_core STATIC
    src/core/DeviceTypes.h
    src/core/DeviceTypes.cpp
    src/core/PermissionPolicy.h
    src/core/PermissionPolicy.cpp
    src/core/DeviceStore.h
    src/core/DeviceStore.cpp
    src/core/DeviceRegistry.h
    src/core/DeviceRegistry.cpp
    src/core/PairingManager.h
    src/core/PairingManager.cpp
    src/transports/IConnectionAdapter.h
    src/transports/IProcessRunner.h
    src/transports/SystemProcessRunner.cpp
    src/transports/KdeConnectAdapter.h
    src/transports/KdeConnectAdapter.cpp
    src/transports/TailscaleAdapter.h
    src/transports/TailscaleAdapter.cpp
    src/transports/AdbAdapter.h
    src/transports/AdbAdapter.cpp
    src/transports/IOSDiscoveryAdapter.h
    src/transports/IOSDiscoveryAdapter.cpp
    src/transports/ConnectionManager.h
    src/transports/ConnectionManager.cpp
    src/agent/AgentIdentityStore.h
    src/agent/AgentIdentityStore.cpp
    src/agent/AgentCrypto.h
    src/agent/AgentCrypto.cpp
    src/agent/AgentCanonicalCodec.h
    src/agent/AgentCanonicalCodec.cpp
    src/agent/AgentProtocolSession.h
    src/agent/AgentProtocolSession.cpp
    src/agent/AgentTlsServer.h
    src/agent/AgentTlsServer.cpp
    src/agent/AgentTransferSession.h
    src/agent/AgentTransferSession.cpp
    src/agent/AgentConnectionAdapter.h
    src/agent/AgentConnectionAdapter.cpp
    src/agent/AgentWireDispatcher.h
    src/agent/AgentWireDispatcher.cpp
    ${ZETHROPOL_AGENT_PROTO_SRCS}
    src/ui/DeviceListModel.h
    src/ui/DeviceListModel.cpp
    src/ui/DeviceCenterController.h
    src/ui/DeviceCenterController.cpp
    src/ui/QrCodeImageProvider.h
    src/ui/QrCodeImageProvider.cpp
    src/workspace/WorkspaceLayoutTypes.h
    src/workspace/WorkspaceLayoutTypes.cpp
    src/workspace/WorkspaceLayoutEngine.h
    src/workspace/WorkspaceLayoutEngine.cpp
    src/workspace/WorkspaceLayoutStore.h
    src/workspace/WorkspaceLayoutStore.cpp
    src/workspace/WorkspaceLayoutModel.h
    src/workspace/WorkspaceLayoutModel.cpp
    src/transfer/TransferTypes.h
    src/transfer/ITransferAdapter.h
    src/transfer/AgentTransferAdapter.h
    src/transfer/AgentTransferAdapter.cpp
    src/transfer/CliTransferAdapter.h
    src/transfer/CliTransferAdapter.cpp
    src/transfer/TransferManager.h
    src/transfer/TransferManager.cpp
    src/apps/AppTypes.h
    src/apps/IAppManagementAdapter.h
    src/apps/AdbAppManagementAdapter.h
    src/apps/AdbAppManagementAdapter.cpp
    src/apps/AgentAppManagementAdapter.h
    src/apps/AgentAppManagementAdapter.cpp
    src/apps/AgentApkDistributionManager.h
    src/apps/AgentApkDistributionManager.cpp
    src/controls/AgentRemoteControlService.h
    src/controls/AgentRemoteControlService.cpp
    src/coexistence/KdeConnectCoexistenceCoordinator.h
    src/coexistence/KdeConnectCoexistenceCoordinator.cpp
    src/apps/IOSAppManagementAdapter.h
    src/apps/IOSAppManagementAdapter.cpp
    src/apps/AppManager.h
    src/apps/AppManager.cpp
    src/storage/StorageTypes.h
    src/storage/IStorageAdapter.h
    src/storage/AndroidStorageAdapter.h
    src/storage/AndroidStorageAdapter.cpp
    src/storage/IOSStorageAdapter.h
    src/storage/IOSStorageAdapter.cpp
    src/storage/StorageManager.h
    src/storage/StorageManager.cpp
    src/performance/PerformanceTypes.h
    src/performance/IPerformanceAdapter.h
    src/performance/AndroidPerformanceAdapter.h
    src/performance/AndroidPerformanceAdapter.cpp
    src/performance/IOSPerformanceAdapter.h
    src/performance/IOSPerformanceAdapter.cpp
    src/performance/PerformanceAnalyzer.h
    src/performance/PerformanceAnalyzer.cpp
    src/performance/PerformanceManager.h
    src/performance/PerformanceManager.cpp
    src/notifications/NotificationTypes.h
    src/notifications/NotificationPolicy.h
    src/notifications/NotificationPolicy.cpp
    src/notifications/NotificationGrouper.h
    src/notifications/NotificationGrouper.cpp
    src/notifications/NotificationStore.h
    src/notifications/NotificationStore.cpp
    src/notifications/NotificationHistory.h
    src/notifications/NotificationHistory.cpp
    src/notifications/NotificationService.h
    src/notifications/NotificationService.cpp
    src/notifications/NotificationModel.h
    src/notifications/NotificationModel.cpp
    src/notifications/NotificationToastModel.h
    src/notifications/NotificationToastModel.cpp
    src/notifications/NotificationBridge.h
    src/notifications/NotificationBridge.cpp
    src/tray/TrayTypes.h
    src/tray/ITrayAdapter.h
    src/tray/NullTrayAdapter.h
    src/tray/NullTrayAdapter.cpp
    src/tray/StatusNotifierItemAdapter.h
    src/tray/StatusNotifierItemAdapter.cpp
    src/tray/TraySettingsStore.h
    src/tray/TraySettingsStore.cpp
    src/tray/TrayController.h
    src/tray/TrayController.cpp
    src/clipboard/ClipboardTypes.h
    src/clipboard/IClipboardAdapter.h
    src/clipboard/ClipboardSyncManager.h
    src/clipboard/ClipboardSyncManager.cpp
    src/security/SecurityAuditService.h
    src/security/SecurityAuditService.cpp
    src/history/ActivityHistoryTypes.h
    src/history/ActivityHistoryStore.h
    src/history/ActivityHistoryStore.cpp
    src/history/ActivityHistoryService.h
    src/history/ActivityHistoryService.cpp
    src/history/ActivityHistoryModel.h
    src/history/ActivityHistoryModel.cpp
    src/history/ActivityHistoryBridge.h
    src/history/ActivityHistoryBridge.cpp
    src/settings/AppSettingsTypes.h
    src/settings/AppSettingsStore.h
    src/settings/AppSettingsStore.cpp
    src/settings/AutostartManager.h
    src/settings/AutostartManager.cpp
    src/settings/SettingsService.h
    src/settings/SettingsService.cpp
)

target_include_directories(zethropol_device_center_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${ZETHROPOL_AGENT_PROTO_GEN_DIR}
)

target_compile_options(zethropol_device_center_core PRIVATE -Wall -Wextra)

target_link_libraries(zethropol_device_center_core PUBLIC
    Qt6::Core
    Qt6::DBus
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::WebSockets
    OpenSSL::Crypto
    protobuf::libprotobuf
)

if(Qt6Quick3D_FOUND)
    target_link_libraries(zethropol_device_center_core PUBLIC Qt6::Quick3D)
    target_compile_definitions(zethropol_device_center_core PUBLIC ZETHROPOL_HAS_QUICK3D=1)
else()
    target_compile_definitions(zethropol_device_center_core PUBLIC ZETHROPOL_HAS_QUICK3D=0)
endif()

if(QRENCODE_FOUND)
    target_link_libraries(zethropol_device_center_core PRIVATE PkgConfig::QRENCODE)
    target_compile_definitions(zethropol_device_center_core PUBLIC ZETHROPOL_HAS_QRENCODE=1)
else()
    target_compile_definitions(zethropol_device_center_core PUBLIC ZETHROPOL_HAS_QRENCODE=0)
endif()

qt_add_executable(zethropol-device-center
    src/main.cpp
)
target_compile_options(zethropol-device-center PRIVATE -Wall -Wextra)
target_link_libraries(zethropol-device-center PRIVATE
    zethropol_device_center_core
)

qt_add_qml_module(zethropol-device-center
    URI Zethropol.DeviceCenter
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/DeviceCard.qml
        qml/ZethropolButton.qml
        qml/PairingDialog.qml
        qml/WorkspaceWidgetFrame.qml
        qml/Device3DViewport.qml
        qml/Device3DScene.qml
        qml/TransferWindow.qml
        qml/AppLibraryDialog.qml
        qml/StorageOverviewDialog.qml
        qml/PerformanceDialog.qml
        qml/NotificationCenterDialog.qml
        qml/NotificationToastOverlay.qml
        qml/NotificationExportDialog.qml
        qml/DeviceInteractionCenter.qml
        qml/InteractionDeviceWorkspace.qml
        qml/InteractionDeviceCard.qml
        qml/FileSharingPanel.qml
        qml/UnifiedNotificationsPanel.qml
        qml/ClipboardSyncPanel.qml
        qml/SecurityCenterView.qml
        qml/SecurityEventDetailDialog.qml
        qml/ActivityHistoryView.qml
        qml/ActivityDetailDialog.qml
        qml/ActivityExportDialog.qml
        qml/SettingsView.qml
)

install(TARGETS zethropol-device-center
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES data/org.zethropol.device-center.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
install(FILES data/zethropol-device-center-48.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/48x48/apps
    RENAME zethropol-device-center.png
)
install(FILES data/zethropol-device-center-128.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/128x128/apps
    RENAME zethropol-device-center.png
)
install(FILES data/zethropol-device-center-256.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
    RENAME zethropol-device-center.png
)
install(FILES data/zethropol-device-center-512.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps
    RENAME zethropol-device-center.png
)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)

    add_executable(device_center_core_test
        tests/DeviceCenterCoreTest.cpp
    )
    target_compile_options(device_center_core_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_core_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_core_test COMMAND device_center_core_test)

    add_executable(device_center_transport_test
        tests/DeviceCenterTransportTest.cpp
    )
    target_compile_options(device_center_transport_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_transport_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_transport_test COMMAND device_center_transport_test)

    add_executable(device_center_pairing_test
        tests/DeviceCenterPairingTest.cpp
    )
    target_compile_options(device_center_pairing_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_pairing_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_pairing_test COMMAND device_center_pairing_test)

    add_executable(device_center_integration_test
        tests/DeviceCenterIntegrationTest.cpp
    )
    target_compile_options(device_center_integration_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_integration_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_integration_test COMMAND device_center_integration_test)

    add_executable(device_center_workspace_test
        tests/DeviceCenterWorkspaceTest.cpp
    )
    target_compile_options(device_center_workspace_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_workspace_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_workspace_test COMMAND device_center_workspace_test)

    add_executable(device_center_transfer_test
        tests/DeviceCenterTransferTest.cpp
    )
    target_compile_options(device_center_transfer_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_transfer_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_transfer_test COMMAND device_center_transfer_test)

    add_executable(device_center_apps_test
        tests/DeviceCenterAppsTest.cpp
    )
    target_compile_options(device_center_apps_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_apps_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_apps_test COMMAND device_center_apps_test)

    add_executable(device_center_storage_test
        tests/DeviceCenterStorageTest.cpp
    )
    target_compile_options(device_center_storage_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_storage_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_storage_test COMMAND device_center_storage_test)

    add_executable(device_center_performance_test
        tests/DeviceCenterPerformanceTest.cpp
    )
    target_compile_options(device_center_performance_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_performance_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_performance_test COMMAND device_center_performance_test)

    add_executable(device_center_notifications_test
        tests/DeviceCenterNotificationsTest.cpp
    )
    target_compile_options(device_center_notifications_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_notifications_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_notifications_test COMMAND device_center_notifications_test)

    add_executable(device_center_tray_test
        tests/DeviceCenterTrayTest.cpp
    )
    target_compile_options(device_center_tray_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_tray_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_tray_test COMMAND device_center_tray_test)

    add_executable(device_center_clipboard_test
        tests/DeviceCenterClipboardTest.cpp
    )
    target_compile_options(device_center_clipboard_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_clipboard_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_clipboard_test COMMAND device_center_clipboard_test)

    add_executable(device_center_security_test
        tests/DeviceCenterSecurityTest.cpp
    )
    target_compile_options(device_center_security_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_security_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_security_test COMMAND device_center_security_test)

    add_executable(device_center_history_test
        tests/DeviceCenterHistoryTest.cpp
    )
    target_compile_options(device_center_history_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_history_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_history_test COMMAND device_center_history_test)

    add_executable(device_center_settings_test
        tests/DeviceCenterSettingsTest.cpp
    )
    target_compile_options(device_center_settings_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_settings_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_settings_test COMMAND device_center_settings_test)

    qt_add_executable(device_center_interaction_test
        tests/DeviceCenterInteractionTest.cpp
    )
    qt_add_qml_module(device_center_interaction_test
        URI Zethropol.DeviceCenter
        VERSION 1.0
        OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/interaction_qml/Zethropol/DeviceCenter
        QML_FILES
            qml/Main.qml
            qml/DeviceCard.qml
            qml/ZethropolButton.qml
            qml/PairingDialog.qml
            qml/WorkspaceWidgetFrame.qml
            qml/Device3DViewport.qml
            qml/Device3DScene.qml
            qml/TransferWindow.qml
            qml/AppLibraryDialog.qml
            qml/StorageOverviewDialog.qml
            qml/PerformanceDialog.qml
            qml/NotificationCenterDialog.qml
            qml/NotificationToastOverlay.qml
            qml/NotificationExportDialog.qml
            qml/DeviceInteractionCenter.qml
            qml/InteractionDeviceWorkspace.qml
            qml/InteractionDeviceCard.qml
            qml/FileSharingPanel.qml
            qml/UnifiedNotificationsPanel.qml
            qml/ClipboardSyncPanel.qml
        qml/SecurityCenterView.qml
        qml/SecurityEventDetailDialog.qml
        qml/ActivityHistoryView.qml
        qml/ActivityDetailDialog.qml
        qml/ActivityExportDialog.qml
        qml/SettingsView.qml
    )
    target_compile_options(device_center_interaction_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_interaction_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_interaction_test COMMAND device_center_interaction_test)

    qt_add_executable(device_center_qml_smoke_test
        tests/DeviceCenterQmlSmokeTest.cpp
    )
    qt_add_qml_module(device_center_qml_smoke_test
        URI Zethropol.DeviceCenter
        VERSION 1.0
        OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/smoke_qml/Zethropol/DeviceCenter
        QML_FILES
            qml/Main.qml
            qml/DeviceCard.qml
            qml/ZethropolButton.qml
            qml/PairingDialog.qml
            qml/WorkspaceWidgetFrame.qml
            qml/Device3DViewport.qml
            qml/Device3DScene.qml
            qml/TransferWindow.qml
            qml/AppLibraryDialog.qml
            qml/StorageOverviewDialog.qml
            qml/PerformanceDialog.qml
            qml/NotificationCenterDialog.qml
            qml/NotificationToastOverlay.qml
            qml/NotificationExportDialog.qml
            qml/DeviceInteractionCenter.qml
            qml/InteractionDeviceWorkspace.qml
            qml/InteractionDeviceCard.qml
            qml/FileSharingPanel.qml
        qml/UnifiedNotificationsPanel.qml
        qml/ClipboardSyncPanel.qml
        qml/SecurityCenterView.qml
        qml/SecurityEventDetailDialog.qml
        qml/ActivityHistoryView.qml
        qml/ActivityDetailDialog.qml
        qml/ActivityExportDialog.qml
        qml/SettingsView.qml
    )
    target_compile_options(device_center_qml_smoke_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_qml_smoke_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_qml_smoke_test COMMAND device_center_qml_smoke_test)

    add_executable(device_center_agent_test
        tests/DeviceCenterAgentTest.cpp
    )
    target_compile_options(device_center_agent_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_agent_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_agent_test COMMAND device_center_agent_test)

    add_executable(device_center_controls_test
        tests/DeviceCenterControlsTest.cpp
    )
    target_compile_options(device_center_controls_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_controls_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_controls_test COMMAND device_center_controls_test)

    add_executable(device_center_coexistence_test
        tests/DeviceCenterCoexistenceTest.cpp
    )
    target_compile_options(device_center_coexistence_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_coexistence_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_coexistence_test COMMAND device_center_coexistence_test)

    add_executable(device_center_distribution_test
        tests/DeviceCenterDistributionTest.cpp
    )
    target_compile_options(device_center_distribution_test PRIVATE -Wall -Wextra)
    target_link_libraries(device_center_distribution_test PRIVATE
        zethropol_device_center_core
        Qt6::Test
    )
    add_test(NAME device_center_distribution_test COMMAND device_center_distribution_test)

    set_tests_properties(device_center_core_test device_center_transport_test device_center_pairing_test device_center_integration_test device_center_workspace_test device_center_transfer_test device_center_apps_test device_center_storage_test device_center_performance_test device_center_notifications_test device_center_tray_test device_center_clipboard_test device_center_security_test device_center_history_test device_center_settings_test device_center_interaction_test device_center_qml_smoke_test device_center_agent_test device_center_controls_test device_center_coexistence_test device_center_distribution_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
    )
endif()
