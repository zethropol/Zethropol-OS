#pragma once

#include "apps/AppManager.h"
#include <memory>

#include "agent/AgentIdentityStore.h"
#include "agent/AgentProtocolSession.h"
#include "agent/AgentTlsServer.h"
#include "agent/AgentWireDispatcher.h"
#include "clipboard/ClipboardSyncManager.h"
#include "core/DeviceRegistry.h"
#include "history/ActivityHistoryBridge.h"
#include "history/ActivityHistoryModel.h"
#include "history/ActivityHistoryService.h"
#include "core/PairingManager.h"
#include "notifications/NotificationBridge.h"
#include "notifications/NotificationModel.h"
#include "notifications/NotificationService.h"
#include "notifications/NotificationToastModel.h"
#include "performance/PerformanceManager.h"
#include "security/SecurityAuditService.h"
#include "settings/SettingsService.h"
#include "storage/StorageManager.h"
#include "transfer/CliTransferAdapter.h"
#include "transfer/TransferManager.h"
#include "transports/ConnectionManager.h"
#include "ui/DeviceListModel.h"
#include "workspace/WorkspaceLayoutModel.h"

#include <QPointer>
#include <QObject>
#include <QString>
#include <QVariantList>

#include "agent/AgentTransferSession.h"
#include "transfer/AgentTransferAdapter.h"

namespace zethropol::devicecenter {

class DeviceCenterController : public QObject {
    Q_OBJECT
    Q_PROPERTY(zethropol::devicecenter::DeviceListModel *deviceModel READ deviceModel CONSTANT)
    Q_PROPERTY(zethropol::devicecenter::WorkspaceLayoutModel *workspaceLayoutModel READ workspaceLayoutModel CONSTANT)
    Q_PROPERTY(bool discovering READ discovering NOTIFY stateChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY stateChanged)
    Q_PROPERTY(QVariantList unmatchedEndpoints READ unmatchedEndpoints NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap activePairingSession READ activePairingSession NOTIFY pairingStateChanged)
    Q_PROPERTY(bool quick3dAvailable READ quick3dAvailable CONSTANT)
    Q_PROPERTY(bool qrCodeAvailable READ qrCodeAvailable CONSTANT)
    Q_PROPERTY(QString focusedDeviceId READ focusedDeviceId WRITE setFocusedDeviceId NOTIFY stateChanged)
    Q_PROPERTY(bool hasActiveTransfers READ hasActiveTransfers NOTIFY transfersChanged)
    Q_PROPERTY(QVariantList transfers READ transfers NOTIFY transfersChanged)
    Q_PROPERTY(zethropol::devicecenter::NotificationModel *notificationModel READ notificationModel CONSTANT)
    Q_PROPERTY(zethropol::devicecenter::NotificationModel *interactionNotificationModel READ interactionNotificationModel CONSTANT)
    Q_PROPERTY(zethropol::devicecenter::NotificationModel *securityEventsModel READ securityEventsModel CONSTANT)
    Q_PROPERTY(zethropol::devicecenter::ActivityHistoryModel *activityHistoryModel READ activityHistoryModel CONSTANT)
    Q_PROPERTY(zethropol::devicecenter::NotificationToastModel *toastModel READ toastModel CONSTANT)
    Q_PROPERTY(int unreadNotificationCount READ unreadNotificationCount NOTIFY notificationsChanged)
    Q_PROPERTY(int criticalNotificationCount READ criticalNotificationCount NOTIFY notificationsChanged)
    Q_PROPERTY(bool hasCriticalNotifications READ hasCriticalNotifications NOTIFY notificationsChanged)
    Q_PROPERTY(QString activeNotificationProfile READ activeNotificationProfile NOTIFY notificationPolicyChanged)
    Q_PROPERTY(bool isManualNotificationProfile READ isManualNotificationProfile NOTIFY notificationPolicyChanged)
    Q_PROPERTY(bool clipboardSyncEnabled READ clipboardSyncEnabled WRITE setClipboardSyncEnabled NOTIFY clipboardStateChanged)
    Q_PROPERTY(bool clipboardHasConflict READ clipboardHasConflict NOTIFY clipboardStateChanged)
    Q_PROPERTY(QString clipboardStatusMessage READ clipboardStatusMessage NOTIFY clipboardStateChanged)
    Q_PROPERTY(QString clipboardLastSyncTime READ clipboardLastSyncTime NOTIFY clipboardStateChanged)
    Q_PROPERTY(int clipboardSuppressedLoops READ clipboardSuppressedLoops NOTIFY clipboardStateChanged)
    Q_PROPERTY(QVariantMap appSettings READ appSettings NOTIFY appSettingsChanged)

public:
    explicit DeviceCenterController(DeviceRegistry *registry,
                                    ConnectionManager *connectionManager,
                                    QObject *parent = nullptr);

    DeviceListModel *deviceModel() const { return m_deviceModel; }
    WorkspaceLayoutModel *workspaceLayoutModel() const { return m_workspaceLayoutModel; }
    PairingManager *pairingManager() const { return m_pairingManager; }
    TransferManager *transferManager() const { return m_transferManager; }
    agent::AgentProtocolSession *agentProtocolSession() const { return m_agentProtocolSession.get(); }
    agent::AgentWireDispatcher *agentWireDispatcher() const { return m_agentWireDispatcher; }
    agent::AgentTransferSession *agentTransferSession() const { return m_agentTransferSession; }
    AgentTransferAdapter *agentTransferAdapter() const { return m_agentTransferAdapter; }
    AppManager *appManager() const { return m_appManager; }
    StorageManager *storageManager() const { return m_storageManager; }
    PerformanceManager *performanceManager() const { return m_performanceManager; }
    NotificationService *notificationService() const { return m_notificationService; }
    NotificationModel *notificationModel() const { return m_notificationModel; }
    NotificationModel *interactionNotificationModel() const { return m_interactionNotificationModel; }
    NotificationModel *securityEventsModel() const { return m_securityEventsModel; }
    NotificationToastModel *toastModel() const { return m_toastModel; }
    NotificationBridge *notificationBridge() const { return m_notificationBridge; }
    ClipboardSyncManager *clipboardSyncManager() const { return m_clipboardSyncManager; }
    SecurityAuditService *securityAuditService() const { return m_securityAuditService; }
    ActivityHistoryService *activityHistoryService() const { return m_activityHistoryService; }
    ActivityHistoryModel *activityHistoryModel() const { return m_activityHistoryModel; }
    SettingsService *settingsService() const { return m_settingsService; }
    QVariantMap appSettings() const;
    bool clipboardSyncEnabled() const;
    void setClipboardSyncEnabled(bool enabled);
    bool clipboardHasConflict() const;
    QString clipboardStatusMessage() const;
    QString clipboardLastSyncTime() const;
    int clipboardSuppressedLoops() const;
    int unreadNotificationCount() const;
    int criticalNotificationCount() const;
    bool hasCriticalNotifications() const;
    QString activeNotificationProfile() const;
    bool isManualNotificationProfile() const;
    bool hasActiveTransfers() const;
    QVariantList transfers() const;
    bool discovering() const { return m_discovering; }
    QString lastError() const { return m_lastError; }
    QString statusMessage() const { return m_statusMessage; }
    QVariantList unmatchedEndpoints() const;
    QVariantMap activePairingSession() const;
    bool quick3dAvailable() const;
    bool qrCodeAvailable() const;
    Q_INVOKABLE QString qrCodeImageSource(const QString &payload) const;
    void refreshRegisteredKdeConnectOnStartup();
    QString focusedDeviceId() const { return m_focusedDeviceId; }
    Q_INVOKABLE void setFocusedDeviceId(const QString &deviceId);

    Q_INVOKABLE void discoverAll();
    Q_INVOKABLE bool setPreferredTransport(const QString &deviceId, const QString &transportName);
    Q_INVOKABLE bool linkDiscoveredEndpoint(const QString &deviceId,
                                            const QString &transportName,
                                            const QString &transportDeviceId,
                                            const QString &endpointLabel = QString());
    Q_INVOKABLE bool unlinkEndpoint(const QString &deviceId,
                                    const QString &transportName,
                                    const QString &transportDeviceId);
    Q_INVOKABLE QVariantList linkedConnections(const QString &deviceId) const;
    Q_INVOKABLE bool grantPermission(const QString &deviceId, const QString &capabilityName);
    Q_INVOKABLE bool revokePermission(const QString &deviceId, const QString &capabilityName);
    Q_INVOKABLE void clearError();

    // Stage 2.3: Secure Pairing & Trust management
    void attachAgentServer(agent::AgentIdentityStore *identityStore, agent::AgentTlsServer *tlsServer);
    void reportAgentServerError(const QString &message);
    void stopAgentServer();
    Q_INVOKABLE QVariantMap startQrPairing(const QString &transportName = QStringLiteral("kdeconnect"));
    Q_INVOKABLE bool copyActiveQrInvitationToClipboard();
    Q_INVOKABLE QVariantMap startLanPairing(const QString &transportName,
                                            const QString &transportDeviceId,
                                            const QString &displayName,
                                            const QString &endpointLabel = QString());
    Q_INVOKABLE QVariantMap startManualCodePairing(const QString &peerDisplayName,
                                                   const QString &transportName = QStringLiteral("kdeconnect"));
    Q_INVOKABLE bool verifyManualPairingCode(const QString &sessionId, const QString &code);
    Q_INVOKABLE bool confirmPairingLocal(const QString &sessionId);
    Q_INVOKABLE bool rejectPairingLocal(const QString &sessionId);
    Q_INVOKABLE bool cancelPairing(const QString &sessionId);
    Q_INVOKABLE bool revokeDeviceTrust(const QString &deviceId);
    Q_INVOKABLE QVariantMap registerDiscoveredKdeConnectDeviceConfirmed(const QString &transportDeviceId,
                                                                        const QString &displayName,
                                                                        const QString &endpointLabel,
                                                                        const QString &existingDeviceId,
                                                                        bool userConfirmed);
    Q_INVOKABLE QVariantMap linkExistingKdeConnectToDevice(const QString &sourceDeviceId,
                                                           const QString &targetDeviceId,
                                                           bool updateDisplayName,
                                                           bool userConfirmed);
    Q_INVOKABLE QVariantList mergeableKdeConnectSources() const;
    Q_INVOKABLE QVariantList trustedAgentMergeTargets() const;
    Q_INVOKABLE bool unlinkKdeConnectTransport(const QString &deviceId);

    // Stage 2.4: Manual retry, disconnect, and per-transport status
    Q_INVOKABLE bool retryConnection(const QString &deviceId);
    Q_INVOKABLE bool disconnectDevice(const QString &deviceId);
    Q_INVOKABLE QVariantList transportStatuses(const QString &deviceId) const;

    // Stage 4: Device Overview & Management
    Q_INVOKABLE bool renameDevice(const QString &deviceId, const QString &newDisplayName);
    Q_INVOKABLE QVariantMap deviceTelemetry(const QString &deviceId) const;
    void updateDeviceTelemetry(const QString &deviceId, const DeviceTelemetrySnapshot &snapshot);

    // Stage 5: File Transfer Center
    Q_INVOKABLE bool enqueueFileTransfer(const QString &targetDeviceId,
                                         const QString &localFilePath,
                                         const QString &remoteTargetPath = QString(),
                                         bool destinationExists = false,
                                         bool overwriteConfirmed = false);
    Q_INVOKABLE QVariantList enqueueMultiTargetFileTransfer(const QStringList &targetDeviceIds,
                                                            const QString &localFilePath);
    Q_INVOKABLE QVariantList fileSharingTargets() const;
    Q_INVOKABLE QVariantMap inspectLocalFile(const QString &localFilePath) const;
    Q_INVOKABLE bool cancelTransfer(const QString &transferId);
    Q_INVOKABLE void cancelAllTransfers();
    Q_INVOKABLE QString homeDirectory() const;
    Q_INVOKABLE QVariantList listLocalDirectory(const QString &dirPath) const;

    // Stage 6: App Management
    Q_INVOKABLE void refreshDeviceApps(const QString &deviceId);
    Q_INVOKABLE QVariantList deviceApps(const QString &deviceId,
                                        const QString &searchQuery = QString(),
                                        const QString &filterType = QStringLiteral("all")) const;
    Q_INVOKABLE QVariantMap inspectApk(const QString &apkPath) const;
    Q_INVOKABLE bool launchDeviceApp(const QString &deviceId, const QString &packageName);
    Q_INVOKABLE bool uninstallDeviceApp(const QString &deviceId,
                                        const QString &packageName,
                                        bool userConfirmed,
                                        bool systemWarningConfirmed = false);
    Q_INVOKABLE bool installDeviceApk(const QString &deviceId,
                                      const QString &apkPath,
                                      bool userConfirmed);

    // Stage 7.1: Storage Overview & Management
    Q_INVOKABLE void refreshDeviceStorage(const QString &deviceId,
                                          const QString &directoryPath = QStringLiteral("/sdcard/Download"));
    Q_INVOKABLE QVariantMap deviceStorageSummary(const QString &deviceId) const;
    Q_INVOKABLE QVariantList deviceStorageFiles(const QString &deviceId,
                                                const QString &categoryFilter = QString(),
                                                qint64 minSizeBytes = 0) const;
    Q_INVOKABLE QVariantList deviceCleanupSuggestions(const QString &deviceId) const;
    Q_INVOKABLE bool deleteDeviceStorageFile(const QString &deviceId,
                                             const QString &filePath,
                                             bool userConfirmed);

    // Stage 8.3: Performance Monitoring, Analysis & Recommendations
    Q_INVOKABLE void refreshDevicePerformance(const QString &deviceId);
    Q_INVOKABLE bool runUserPerformanceAnalysis(const QString &deviceId);
    Q_INVOKABLE void startPerformanceMonitoring(const QString &deviceId, int intervalSeconds = 5);
    Q_INVOKABLE void stopPerformanceMonitoring();
    Q_INVOKABLE QVariantMap devicePerformanceSnapshot(const QString &deviceId) const;
    Q_INVOKABLE QVariantList devicePerformanceAlerts(const QString &deviceId) const;
    Q_INVOKABLE QVariantList deviceOptimizationRecommendations(const QString &deviceId) const;
    Q_INVOKABLE QVariantMap performanceThresholds() const;
    Q_INVOKABLE void setPerformanceThresholds(double cpuHigh, double ramHigh, int batteryLow,
                                              double batteryTempHigh, double storageHigh);

    // Stage 9.3: Central Notification Center & Toast Queue
    Q_INVOKABLE void setNotificationProfile(const QString &profileName);
    Q_INVOKABLE bool markNotificationRead(const QString &eventId);
    Q_INVOKABLE bool toggleNotificationRead(const QString &eventId);
    Q_INVOKABLE int markAllNormalNotificationsRead();
    Q_INVOKABLE void dismissNotificationToast(const QString &eventId);
    Q_INVOKABLE void setNotificationToastHovered(const QString &eventId, bool hovered);
    Q_INVOKABLE bool deleteNormalNotification(const QString &eventId);
    Q_INVOKABLE void clearNormalNotificationHistory();
    Q_INVOKABLE QVariantMap previewNotificationExport(const QString &format,
                                                      bool securityOnly,
                                                      bool maskSensitive) const;
    Q_INVOKABLE QVariantMap exportNotifications(const QString &format,
                                                bool securityOnly,
                                                bool maskSensitive,
                                                bool userConfirmed) const;
    Q_INVOKABLE bool activateNotificationAction(int actionInt, const QString &targetDeviceId);

    // Stage 10.5: Opt-in Text Clipboard Sync
    Q_INVOKABLE QVariantList clipboardTargetStatuses() const;
    Q_INVOKABLE void setClipboardTargetEnabled(const QString &deviceId, bool enabled);
    Q_INVOKABLE bool resolveClipboardConflictKeepLocal();
    Q_INVOKABLE bool resolveClipboardConflictApplyRemote();
    Q_INVOKABLE void stopClipboardSync();

    // Stage 11.2: Security Center Core & Permission Audit
    Q_INVOKABLE QVariantList securityDeviceSummaries() const;
    Q_INVOKABLE QVariantMap setDevicePermissionConfirmed(const QString &deviceId,
                                                         const QString &capabilityName,
                                                         bool grant,
                                                         bool userConfirmed);
    Q_INVOKABLE QVariantMap revokeDeviceTrustConfirmed(const QString &deviceId,
                                                       bool userConfirmed);

    // Stage 11.5: Activity History UI APIs
    Q_INVOKABLE QVariantMap clearActivityHistoryConfirmed(bool userConfirmed);
    Q_INVOKABLE QVariantMap exportActivityHistoryConfirmed(const QString &format,
                                                           const QString &outputPath,
                                                           bool useCurrentFilters,
                                                           bool userConfirmed) const;

    // Stage 12.2: Central Settings Core APIs
    Q_INVOKABLE QVariantMap updateGeneralSettings(const QString &defaultWorkspaceTab,
                                                  const QString &historyDefaultViewMode,
                                                  bool rememberWindowSize);
    Q_INVOKABLE QVariantMap updateTransferSettings(const QString &defaultDownloadDir,
                                                   bool alwaysConfirmOverwrite,
                                                   bool showTransferWindowOnEnqueue);
    Q_INVOKABLE QVariantMap updatePerformanceSettings(double cpuHigh, double ramHigh, int batteryLow,
                                                      double batteryTempHigh, double storageHigh,
                                                      int monitoringIntervalSeconds);
    Q_INVOKABLE QVariantMap updateAdvancedSettings(bool diagnosticsLoggingEnabled);
    Q_INVOKABLE QVariantMap resetAppSettingsConfirmed(bool userConfirmed);

    // Stage 8: Remote Device Controls APIs
    Q_INVOKABLE QVariantMap requestRemoteControl(const QString &deviceId,
                                                 const QString &actionName,
                                                 const QVariantMap &params = {});
    Q_INVOKABLE QVariantMap remoteControlStateForDevice(const QString &deviceId) const;

    // Stage 10: KDE Connect & Android Agent Coexistence API
    Q_INVOKABLE QVariantMap coexistencePlanForDevice(const QString &deviceId) const;

    // Stage 13/14: Autostart & Android Agent APK Distribution APIs
    Q_INVOKABLE bool autostartEnabled() const;
    Q_INVOKABLE QVariantMap setAutostartEnabled(bool enabled);
    Q_INVOKABLE QVariantMap inspectAgentReleaseApk(const QString &apkPath,
                                                   const QString &expectedSha256Hex = QString(),
                                                   int installedVersionCode = 0,
                                                   int candidateVersionCode = 0) const;

signals:
    void stateChanged();
    void lastErrorChanged();
    void pairingStateChanged();
    void transfersChanged();
    void appsChanged(const QString &deviceId);
    void storageChanged(const QString &deviceId);
    void performanceChanged(const QString &deviceId);
    void notificationsChanged();
    void notificationPolicyChanged();
    void clipboardStateChanged();
    void appSettingsChanged();
    void remoteControlUpdated(const QString &deviceId);
    void navigationRequested(const QString &screenName, const QString &deviceId);

private:
    void setLastError(const QString &err);
    static bool parseCapability(const QString &name, Capability *out);
    static QVariantMap sessionToVariant(const PairingSession &s);
    QVariantMap activeAgentSessionVariant() const;
    QStringList collectLocalAgentEndpoints() const;
    QString resolveAgentReceiveBaseDir() const;
    void syncAgentPeerCapabilities(const QString &registryDeviceId);

    DeviceRegistry *m_registry = nullptr;
    agent::AgentIdentityStore *m_agentIdentityStore = nullptr;
    agent::AgentTlsServer *m_agentTlsServer = nullptr;
    std::unique_ptr<agent::AgentProtocolSession> m_agentProtocolSession;
    agent::AgentWireDispatcher *m_agentWireDispatcher = nullptr;
    QPointer<agent::AgentTransferSession> m_agentTransferSession;
    QPointer<AgentTransferAdapter> m_agentTransferAdapter;
    QString m_agentServerStartupError;
    bool m_activeAgentQrSession = false;
    QString m_activeAgentSasCode;
    bool m_activeAgentLocalConfirmed = false;
    bool m_activeAgentCompleted = false;
    bool m_activeAgentCancelled = false;
    bool m_activeAgentDisconnected = false;
    ConnectionManager *m_connectionManager = nullptr;
    DeviceListModel *m_deviceModel = nullptr;
    WorkspaceLayoutModel *m_workspaceLayoutModel = nullptr;
    PairingManager *m_pairingManager = nullptr;
    TransferManager *m_transferManager = nullptr;
    AppManager *m_appManager = nullptr;
    class AgentRemoteControlService *m_remoteControlService = nullptr;
    class KdeConnectCoexistenceCoordinator *m_coexistenceCoordinator = nullptr;
    StorageManager *m_storageManager = nullptr;
    PerformanceManager *m_performanceManager = nullptr;
    NotificationService *m_notificationService = nullptr;
    NotificationModel *m_notificationModel = nullptr;
    NotificationModel *m_interactionNotificationModel = nullptr;
    NotificationModel *m_securityEventsModel = nullptr;
    NotificationToastModel *m_toastModel = nullptr;
    NotificationBridge *m_notificationBridge = nullptr;
    ClipboardSyncManager *m_clipboardSyncManager = nullptr;
    SecurityAuditService *m_securityAuditService = nullptr;
    ActivityHistoryService *m_activityHistoryService = nullptr;
    ActivityHistoryModel *m_activityHistoryModel = nullptr;
    ActivityHistoryBridge *m_activityHistoryBridge = nullptr;
    SettingsService *m_settingsService = nullptr;
    QTimer *m_perfPollTimer = nullptr;
    QString m_perfMonitoredDeviceId;
    QString m_activeSessionId;
    QString m_focusedDeviceId;
    QHash<QString, DeviceTelemetrySnapshot> m_telemetry;
    bool m_discovering = false;
    QString m_lastError;
    QString m_statusMessage = QStringLiteral("Hazır");
};

} // namespace zethropol::devicecenter
