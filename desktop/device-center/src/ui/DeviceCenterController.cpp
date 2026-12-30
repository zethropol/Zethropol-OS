#include "ui/DeviceCenterController.h"
#include "ui/QrCodeImageProvider.h"
#include "agent/AgentTransferSession.h"
#include "apps/AgentApkDistributionManager.h"
#include "apps/AgentAppManagementAdapter.h"
#include "coexistence/KdeConnectCoexistenceCoordinator.h"
#include "controls/AgentRemoteControlService.h"
#include "settings/AutostartManager.h"
#include "transfer/AgentTransferAdapter.h"
#include "zethropol_agent_events_v1.pb.h"

#include <QClipboard>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>

namespace zethropol::devicecenter {

DeviceCenterController::DeviceCenterController(DeviceRegistry *registry,
                                               ConnectionManager *connectionManager,
                                               QObject *parent)
    : QObject(parent)
    , m_registry(registry)
    , m_connectionManager(connectionManager)
    , m_deviceModel(new DeviceListModel(registry, connectionManager, this))
    , m_workspaceLayoutModel(new WorkspaceLayoutModel(registry ? registry->store().baseDir() : QString(), this))
    , m_pairingManager(new PairingManager(registry, this))
    , m_transferManager(new TransferManager(registry, connectionManager, this))
    , m_appManager(new AppManager(registry, connectionManager, nullptr, this))
    , m_remoteControlService(new AgentRemoteControlService(registry, nullptr, this))
    , m_coexistenceCoordinator(new KdeConnectCoexistenceCoordinator(KdeConnectCoexistenceCoordinator::kDefaultDedupWindowMs, this))
    , m_storageManager(new StorageManager(registry, connectionManager, this))
    , m_performanceManager(new PerformanceManager(registry, connectionManager, m_storageManager, this))
    , m_notificationService(new NotificationService(registry ? registry->store().baseDir() : QString(), this))
    , m_notificationModel(new NotificationModel(m_notificationService, this))
    , m_interactionNotificationModel(new NotificationModel(m_notificationService, this))
    , m_securityEventsModel(new NotificationModel(m_notificationService, this))
    , m_toastModel(new NotificationToastModel(m_notificationService, this))
    , m_notificationBridge(new NotificationBridge(m_notificationService,
                                                  connectionManager,
                                                  m_pairingManager,
                                                  m_transferManager,
                                                  m_appManager,
                                                  m_storageManager,
                                                  m_performanceManager,
                                                  this))
    , m_clipboardSyncManager(new ClipboardSyncManager(registry, connectionManager, this))
    , m_securityAuditService(new SecurityAuditService(registry, m_pairingManager, m_notificationService, this))
    , m_activityHistoryService(new ActivityHistoryService(registry ? registry->store().baseDir() : QString(), this))
    , m_activityHistoryModel(new ActivityHistoryModel(m_activityHistoryService, this))
    , m_activityHistoryBridge(new ActivityHistoryBridge(m_activityHistoryService,
                                                        connectionManager,
                                                        m_transferManager,
                                                        m_appManager,
                                                        m_storageManager,
                                                        m_performanceManager,
                                                        this))
    , m_settingsService(new SettingsService(m_performanceManager, registry ? registry->store().baseDir() : QString(), this))
    , m_perfPollTimer(new QTimer(this))
{
    m_settingsService->load();
    connect(m_settingsService, &SettingsService::settingsChanged,
            this, [this]() {
                if (m_agentTransferSession) {
                    m_agentTransferSession->setReceiveBaseDir(resolveAgentReceiveBaseDir());
                }
                emit appSettingsChanged();
            });
    connect(m_settingsService, &SettingsService::storageError,
            this, [this](const QString &msg) { setLastError(msg); });
    m_activityHistoryService->load();
    connect(m_activityHistoryService, &ActivityHistoryService::storageError,
            this, [this](const QString &msg) { setLastError(msg); });
    connect(m_securityAuditService, &SecurityAuditService::securityStateChanged, this, [this]() {
        m_deviceModel->refresh();
        emit stateChanged();
        emit pairingStateChanged();
    });
    connect(m_clipboardSyncManager, &ClipboardSyncManager::stateChanged,
            this, &DeviceCenterController::clipboardStateChanged);
    connect(m_clipboardSyncManager, &ClipboardSyncManager::conflictChanged,
            this, &DeviceCenterController::clipboardStateChanged);
    m_notificationService->load();
    m_securityEventsModel->setSecurityOnly(true);
    connect(m_notificationService, &NotificationService::historyChanged,
            this, &DeviceCenterController::notificationsChanged);
    connect(m_notificationService, &NotificationService::policyChanged,
            this, &DeviceCenterController::notificationPolicyChanged);
    connect(m_notificationService, &NotificationService::storageError,
            this, [this](const QString &msg) { setLastError(msg); });
    connect(m_performanceManager, &PerformanceManager::sampleUpdated, this, &DeviceCenterController::performanceChanged);
    connect(m_performanceManager, &PerformanceManager::performanceError, this, [this](const QString &, const QString &msg) {
        setLastError(msg);
    });
    connect(m_perfPollTimer, &QTimer::timeout, this, [this]() {
        if (!m_perfMonitoredDeviceId.isEmpty()) {
            refreshDevicePerformance(m_perfMonitoredDeviceId);
        }
    });
    connect(m_storageManager, &StorageManager::summaryUpdated, this, &DeviceCenterController::storageChanged);
    connect(m_storageManager, &StorageManager::filesUpdated, this, &DeviceCenterController::storageChanged);
    connect(m_storageManager, &StorageManager::storageError, this, [this](const QString &, const QString &msg) {
        setLastError(msg);
    });
    connect(m_appManager, &AppManager::appsUpdated, this, &DeviceCenterController::appsChanged);
    connect(m_appManager, &AppManager::deviceAppsError, this, [this](const QString &, const QString &msg) {
        setLastError(msg);
    });
    m_transferManager->registerTransferAdapter(new CliTransferAdapter(TransportType::KdeConnect, nullptr, m_transferManager));
    m_transferManager->registerTransferAdapter(new CliTransferAdapter(TransportType::Tailscale, nullptr, m_transferManager));
    m_transferManager->registerTransferAdapter(new CliTransferAdapter(TransportType::Adb, nullptr, m_transferManager));
    m_transferManager->reloadHistory();
    connect(m_transferManager, &TransferManager::transfersChanged, this, &DeviceCenterController::transfersChanged);
    connect(m_transferManager, &TransferManager::transferFailed, this, [this](const QString &, const QString &reason) {
        setLastError(reason);
    });
    connect(m_workspaceLayoutModel, &WorkspaceLayoutModel::workspaceError, this, [this](const QString &msg) {
        setLastError(msg);
    });
    m_workspaceLayoutModel->reload();

    connect(m_pairingManager, &PairingManager::sessionUpdated, this, [this](const QString &) {
        emit pairingStateChanged();
    });
    connect(m_pairingManager, &PairingManager::pairingCompleted, this, [this](const QString &) {
        m_statusMessage = QStringLiteral("Cihaz eşleştirmesi güvenle tamamlandı");
        m_deviceModel->refresh();
        emit stateChanged();
        emit pairingStateChanged();
    });
    connect(m_pairingManager, &PairingManager::pairingFailed, this, [this](const QString &, const QString &reason) {
        setLastError(reason);
        emit pairingStateChanged();
    });
    if (m_connectionManager) {
        connect(m_connectionManager, &ConnectionManager::transportDiscoveryCompleted,
                this, [this](const AdapterDiscoveryResult &) {
                    m_discovering = false;
                    m_statusMessage = QStringLiteral("Cihaz taraması güncellendi");
                    m_deviceModel->refresh();
                    emit stateChanged();
                });
        connect(m_connectionManager, &ConnectionManager::connectionStatusChanged,
                this, [this](const QString &, TransportType, ConnectionState) {
                    m_deviceModel->refresh();
                    emit stateChanged();
                });
        connect(m_connectionManager, &ConnectionManager::selectedTransportUnavailable,
                this, [this](const QString &, TransportType, const QString &reason) {
                    setLastError(reason);
                });
    }
}

bool DeviceCenterController::quick3dAvailable() const
{
#if defined(ZETHROPOL_HAS_QUICK3D) && ZETHROPOL_HAS_QUICK3D
    // Automatically use safe fallback under software/offscreen rendering
    const QString backend = qEnvironmentVariable("QT_QUICK_BACKEND").trimmed().toLower();
    const QString platform = qEnvironmentVariable("QT_QPA_PLATFORM").trimmed().toLower();
    if (backend == QStringLiteral("software") || platform == QStringLiteral("offscreen")) {
        return false;
    }
    return true;
#else
    return false;
#endif
}

QVariantList DeviceCenterController::unmatchedEndpoints() const
{
    QVariantList out;
    if (!m_connectionManager) {
        return out;
    }
    for (const DiscoveredEndpoint &ep : m_connectionManager->unmatchedEndpoints()) {
        out.append(QVariantMap{
            {QStringLiteral("transport"), transportTypeToString(ep.transport)},
            {QStringLiteral("transportDeviceId"), ep.transportDeviceId},
            {QStringLiteral("displayName"), ep.displayName},
            {QStringLiteral("endpointLabel"), ep.endpointLabel}
        });
    }
    return out;
}

void DeviceCenterController::discoverAll()
{
    if (!m_connectionManager) {
        return;
    }
    clearError();
    m_discovering = true;
    m_statusMessage = QStringLiteral("Bağlantı adaptörleri taranıyor...");
    emit stateChanged();
    m_connectionManager->discoverAll();
}

bool DeviceCenterController::setPreferredTransport(const QString &deviceId, const QString &transportName)
{
    if (!m_connectionManager) {
        return false;
    }
    bool ok = false;
    const TransportType t = transportTypeFromString(transportName, &ok);
    if (!ok) {
        setLastError(QStringLiteral("Geçersiz bağlantı yöntemi: %1").arg(transportName));
        return false;
    }
    bool isNoOp = false;
    if (m_registry) {
        if (const auto recOpt = m_registry->findByDeviceId(deviceId); recOpt.has_value()) {
            isNoOp = (recOpt->preferredTransport == t);
        }
    }
    const DeviceError err = m_connectionManager->setPreferredTransport(deviceId, t);
    if (!err.isOk()) {
        setLastError(err.message);
        if (m_activityHistoryBridge) {
            m_activityHistoryBridge->recordUserTransportChange(deviceId, transportName, false);
        }
        return false;
    }
    if (!isNoOp && m_activityHistoryBridge) {
        m_activityHistoryBridge->recordUserTransportChange(deviceId, transportName, true);
    }
    clearError();
    m_deviceModel->refresh();
    emit stateChanged();
    return true;
}

bool DeviceCenterController::linkDiscoveredEndpoint(const QString &deviceId,
                                                    const QString &transportName,
                                                    const QString &transportDeviceId,
                                                    const QString &endpointLabel)
{
    if (!m_connectionManager) {
        return false;
    }
    bool ok = false;
    const TransportType t = transportTypeFromString(transportName, &ok);
    if (!ok) {
        setLastError(QStringLiteral("Geçersiz bağlantı yöntemi: %1").arg(transportName));
        return false;
    }
    DiscoveredEndpoint ep;
    ep.transport = t;
    ep.transportDeviceId = transportDeviceId;
    ep.endpointLabel = endpointLabel;
    const DeviceError err = m_connectionManager->linkDiscoveredEndpoint(deviceId, ep);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    clearError();
    m_deviceModel->refresh();
    emit stateChanged();
    m_connectionManager->discoverTransport(t);
    return true;
}

bool DeviceCenterController::unlinkEndpoint(const QString &deviceId,
                                            const QString &transportName,
                                            const QString &transportDeviceId)
{
    if (!m_connectionManager) {
        return false;
    }
    bool ok = false;
    const TransportType t = transportTypeFromString(transportName, &ok);
    if (!ok) {
        setLastError(QStringLiteral("Geçersiz bağlantı yöntemi: %1").arg(transportName));
        return false;
    }
    const DeviceError err = m_connectionManager->unlinkEndpoint(deviceId, t, transportDeviceId);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    clearError();
    m_deviceModel->refresh();
    emit stateChanged();
    return true;
}

QVariantList DeviceCenterController::linkedConnections(const QString &deviceId) const
{
    QVariantList out;
    if (!m_connectionManager) {
        return out;
    }
    for (const DeviceConnectionInfo &c : m_connectionManager->linkedConnections(deviceId)) {
        out.append(QVariantMap{
            {QStringLiteral("transport"), transportTypeToString(c.transport)},
            {QStringLiteral("transportDeviceId"), c.transportDeviceId},
            {QStringLiteral("endpointLabel"), c.endpointLabel},
            {QStringLiteral("enabled"), c.enabled},
            {QStringLiteral("evidenceTier"), identityEvidenceTierToString(c.linkEvidence.tier)},
            {QStringLiteral("evidenceKind"), c.linkEvidence.kind},
            {QStringLiteral("evidenceSource"), c.linkEvidence.source}
        });
    }
    return out;
}

bool DeviceCenterController::parseCapability(const QString &name, Capability *out)
{
    const QString v = name.trimmed().toLower();
    if (v == QStringLiteral("notifications")) {
        *out = Capability::Notifications;
        return true;
    }
    if (v == QStringLiteral("filetransfer") || v == QStringLiteral("file_transfer")) {
        *out = Capability::FileTransfer;
        return true;
    }
    if (v == QStringLiteral("clipboardsync") || v == QStringLiteral("clipboard_sync")) {
        *out = Capability::ClipboardSync;
        return true;
    }
    if (v == QStringLiteral("deviceinfo") || v == QStringLiteral("device_info") || v == QStringLiteral("telemetry")) {
        *out = Capability::DeviceInfo;
        return true;
    }
    if (v == QStringLiteral("appmanagement") || v == QStringLiteral("app_management") || v == QStringLiteral("apps")) {
        *out = Capability::AppManagement;
        return true;
    }
    if (v == QStringLiteral("remotecontrol") || v == QStringLiteral("remote_control") || v == QStringLiteral("controls")) {
        *out = Capability::RemoteControl;
        return true;
    }
    if (v == QStringLiteral("remoteinput") || v == QStringLiteral("remote_input")) {
        *out = Capability::RemoteInput;
        return true;
    }
    if (v == QStringLiteral("screenmirroring") || v == QStringLiteral("screen_mirroring")) {
        *out = Capability::ScreenMirroring;
        return true;
    }
    return false;
}

bool DeviceCenterController::grantPermission(const QString &deviceId, const QString &capabilityName)
{
    if (!m_registry) {
        return false;
    }
    Capability cap = Capability::Notifications;
    if (!parseCapability(capabilityName, &cap)) {
        setLastError(QStringLiteral("Bilinmeyen yetenek: %1").arg(capabilityName));
        return false;
    }
    const DeviceError err = m_registry->grantPermission(deviceId, cap);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    clearError();
    syncAgentPeerCapabilities(deviceId);
    m_deviceModel->refresh();
    emit stateChanged();
    return true;
}

bool DeviceCenterController::revokePermission(const QString &deviceId, const QString &capabilityName)
{
    if (!m_registry) {
        return false;
    }
    Capability cap = Capability::Notifications;
    if (!parseCapability(capabilityName, &cap)) {
        setLastError(QStringLiteral("Bilinmeyen yetenek: %1").arg(capabilityName));
        return false;
    }
    const DeviceError err = m_registry->revokePermission(deviceId, cap);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    clearError();
    syncAgentPeerCapabilities(deviceId);
    m_deviceModel->refresh();
    emit stateChanged();
    return true;
}

QString DeviceCenterController::resolveAgentReceiveBaseDir() const
{
    const QString configured = m_settingsService
        ? m_settingsService->settings().transfer.defaultDownloadDir
        : QString();
    return agent::AgentTransferSession::resolveReceiveBaseDir(
        configured,
        QStandardPaths::writableLocation(QStandardPaths::DownloadLocation),
        QDir::homePath());
}

void DeviceCenterController::syncAgentPeerCapabilities(const QString &registryDeviceId)
{
    if (!m_registry || !m_agentProtocolSession) {
        return;
    }
    const auto recOpt = m_registry->findByDeviceId(registryDeviceId);
    if (!recOpt.has_value()) {
        return;
    }
    QString clientDeviceId;
    for (const IdentityEvidence &ev : recOpt->identityEvidences) {
        if (ev.tier == IdentityEvidenceTier::TrustedUnique
            && ev.kind == QStringLiteral("agent_client_device_id")
            && !ev.value.trimmed().isEmpty()) {
            clientDeviceId = ev.value.trimmed().toLower();
            break;
        }
    }
    if (clientDeviceId.isEmpty()) {
        return;
    }
    if (recOpt->trustState != TrustState::Trusted) {
        m_agentProtocolSession->revokePeerTrust(clientDeviceId);
        if (m_agentTransferSession && m_agentTransferSession->hasActiveTransfer()
            && m_agentTransferSession->activePeerDeviceId() == clientDeviceId) {
            if (!m_agentTransferSession->rejectActiveIncomingPermissionDenied(clientDeviceId)) {
                m_agentTransferSession->cancelTransfer();
            }
        }
        return;
    }
    const quint64 mask = agent::AgentWireDispatcher::capabilityMaskFromPermissions(recOpt->permissions);
    m_agentProtocolSession->setPeerCapabilityPolicy(clientDeviceId, mask, mask);
    if ((mask & agent::AgentTransferSession::kCapFileTransferBit) == 0ULL
        && m_agentTransferSession) {
        // Stop ONLY an active INBOUND (Android -> Linux) transfer for this peer with explicit PERMISSION_DENIED;
        // never cancel an outbound (Linux -> Android) transfer or another device's transfer.
        m_agentTransferSession->rejectActiveIncomingPermissionDenied(clientDeviceId);
    }
    if ((mask & agent::AgentProtocolSession::kCapDeviceInfoBit) != 0ULL && m_agentWireDispatcher) {
        m_agentWireDispatcher->sendDeviceInfoRequestForClient(clientDeviceId);
    }
    if ((mask & agent::AgentProtocolSession::kCapNotificationsBit) == 0ULL && m_agentWireDispatcher) {
        m_agentWireDispatcher->sendCapabilityRevokedNoticeForClient(
            clientDeviceId, 2 /*ANDROID_TO_DESKTOP*/, agent::AgentProtocolSession::kCapNotificationsBit);
    }
}

void DeviceCenterController::clearError()
{
    if (!m_lastError.isEmpty()) {
        m_lastError.clear();
        emit lastErrorChanged();
    }
}

void DeviceCenterController::setLastError(const QString &err)
{
    if (m_lastError != err) {
        m_lastError = err;
        emit lastErrorChanged();
    }
}

QVariantMap DeviceCenterController::sessionToVariant(const PairingSession &s)
{
    return QVariantMap{
        {QStringLiteral("sessionId"), s.sessionId},
        {QStringLiteral("method"), pairingMethodToString(s.method)},
        {QStringLiteral("peerDisplayName"), s.peerDisplayName},
        {QStringLiteral("transport"), transportTypeToString(s.transport)},
        {QStringLiteral("transportDeviceId"), s.transportDeviceId},
        {QStringLiteral("endpointLabel"), s.endpointLabel},
        {QStringLiteral("qrPayload"), s.qrPayload},
        {QStringLiteral("expiresAtEpoch"), s.expiresAtUtc.isValid() ? s.expiresAtUtc.toSecsSinceEpoch() : 0},
        {QStringLiteral("isExpired"), s.expiresAtUtc.isValid() && QDateTime::currentDateTimeUtc() > s.expiresAtUtc},
        {QStringLiteral("manualCode"), s.manualCodeDisplay},
        {QStringLiteral("mutualAuthVerified"), s.mutualAuthVerified},
        {QStringLiteral("localConfirmed"), s.localConfirmed},
        {QStringLiteral("remoteConfirmed"), s.remoteConfirmed},
        {QStringLiteral("cancelled"), s.cancelled},
        {QStringLiteral("completed"), s.completed},
        {QStringLiteral("failedAttempts"), s.failedAttempts},
        {QStringLiteral("maxFailedAttempts"), s.maxFailedAttempts}
    };
}

QVariantMap DeviceCenterController::activePairingSession() const
{
    if (m_activeAgentQrSession && m_agentProtocolSession) {
        return activeAgentSessionVariant();
    }
    if (!m_pairingManager || m_activeSessionId.isEmpty()) {
        return {};
    }
    const auto s = m_pairingManager->session(m_activeSessionId);
    return s.has_value() ? sessionToVariant(*s) : QVariantMap{};
}

void DeviceCenterController::reportAgentServerError(const QString &message)
{
    m_agentServerStartupError = message;
    setLastError(message);
}

void DeviceCenterController::stopAgentServer()
{
    if (m_agentProtocolSession) {
        m_agentProtocolSession->abortPairing();
    }
    if (m_agentTlsServer) {
        m_agentTlsServer->stop();
    }
    m_activeAgentQrSession = false;
    m_activeAgentSasCode.clear();
}

void DeviceCenterController::attachAgentServer(agent::AgentIdentityStore *identityStore,
                                               agent::AgentTlsServer *tlsServer)
{
    m_agentIdentityStore = identityStore;
    m_agentTlsServer = tlsServer;
    if (!identityStore || !tlsServer || !identityStore->isLoaded() || !tlsServer->isListening()) {
        return;
    }

    // Load or persist a stable lowercase UUIDv4 server device ID
    QString serverDeviceId;
    const QString idPath = identityStore->baseDirectory() + QStringLiteral("/server_device_id.txt");
    QFile idFile(idPath);
    if (idFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        serverDeviceId = QString::fromUtf8(idFile.readAll()).trimmed().toLower();
        idFile.close();
    }
    if (serverDeviceId.size() != 36) {
        serverDeviceId = QUuid::createUuid().toString(QUuid::WithoutBraces).toLower();
        QSaveFile out(idPath);
        if (out.open(QIODevice::WriteOnly | QIODevice::Text)) {
            out.write(serverDeviceId.toUtf8());
            out.commit();
        }
    }

    if (m_agentWireDispatcher) {
        m_agentWireDispatcher->setTransferSession(nullptr);
    }
    delete m_agentTransferSession;
    m_agentTransferSession = nullptr;
    delete m_agentWireDispatcher;
    m_agentWireDispatcher = nullptr;
    m_agentProtocolSession = std::make_unique<agent::AgentProtocolSession>(
        serverDeviceId, identityStore, tlsServer->certSha256Pin());
    m_agentWireDispatcher = new agent::AgentWireDispatcher(
        tlsServer, m_agentProtocolSession.get(), m_registry, m_notificationService, this);
    m_agentWireDispatcher->restorePeersFromRegistry();

    // Stage 2.5.5.1 + 2.5.9: Wire live AgentTransferSession & AgentTransferAdapter into runtime
    const QString receiveBaseDir = resolveAgentReceiveBaseDir();
    m_agentTransferSession = new agent::AgentTransferSession(
        m_agentProtocolSession.get(),
        receiveBaseDir,
        [this](const QString &peerId, const QByteArray &rawTransferEnv) -> bool {
            if (!m_agentWireDispatcher || peerId.trimmed().isEmpty()) {
                return false;
            }
            return m_agentWireDispatcher->sendTransferEnvelopeForClient(peerId.trimmed(), rawTransferEnv);
        },
        this);
    m_agentWireDispatcher->setTransferSession(m_agentTransferSession);

    connect(m_agentTransferSession, &agent::AgentTransferSession::transferCompleted,
            this, [this](const QByteArray &tid, const QString &finalPath) {
                if (!m_agentTransferSession) {
                    return;
                }
                const auto info = m_agentTransferSession->lastCompletedIncomingInfo();
                if (!info.valid || info.transferId != tid) {
                    return; // Outbound transfer is handled by TransferManager/AgentTransferAdapter
                }
                const QString resolvedPath = finalPath.trimmed().isEmpty() ? info.finalPath : finalPath;
                const QString tidHex = QString::fromLatin1(tid.toHex());
                const QString regDeviceId = (m_agentWireDispatcher && !info.peerDeviceId.isEmpty())
                    ? m_agentWireDispatcher->findRegistryDeviceIdForClient(info.peerDeviceId)
                    : QString();
                const QString historyDeviceId = regDeviceId.isEmpty() ? info.peerDeviceId : regDeviceId;

                if (m_activityHistoryBridge) {
                    m_activityHistoryBridge->recordIncomingAgentTransferCompleted(
                        tidHex,
                        historyDeviceId,
                        info.fileName,
                        info.totalBytes,
                        resolvedPath,
                        true);
                }
                if (m_notificationService) {
                    NotificationEvent ev;
                    ev.eventId = QUuid::createUuid().toString(QUuid::WithoutBraces);
                    ev.category = NotificationCategory::FileTransfer;
                    ev.severity = NotificationSeverity::Information;
                    ev.deviceId = historyDeviceId;
                    ev.timestamp = QDateTime::currentDateTimeUtc();
                    ev.title = QStringLiteral("Dosya alındı (SHA-256 doğrulandı)");
                    ev.description = QStringLiteral("%1 (%2 bayt) tamamlandı — Kayıt yolu: %3")
                                         .arg(info.fileName, QString::number(info.totalBytes), resolvedPath);
                    ev.toastSummary = QStringLiteral("%1 alındı (%2 bayt)")
                                          .arg(info.fileName, QString::number(info.totalBytes));
                    ev.sourceModule = QStringLiteral("AgentTransferSession");
                    ev.privacyClass = NotificationPrivacyClass::Public;
                    m_notificationService->publish(ev);
                }
                m_statusMessage = QStringLiteral("Dosya alındı (%1, %2 bayt, SHA-256 doğrulandı): %3")
                                      .arg(info.fileName, QString::number(info.totalBytes), resolvedPath);
                emit stateChanged();
            });

    if (m_transferManager) {
        if (m_agentTransferAdapter) {
            delete m_agentTransferAdapter;
            m_agentTransferAdapter = nullptr;
        }
        m_agentTransferAdapter = new AgentTransferAdapter(
            m_agentTransferSession,
            [this](const QString &targetDeviceId) -> QByteArray {
                return m_connectionManager ? m_connectionManager->activeAgentConnSessionId(targetDeviceId) : QByteArray();
            },
            m_transferManager,
            [this](const QString &targetDeviceId) -> QString {
                if (m_registry) {
                    const auto rec = m_registry->findByDeviceId(targetDeviceId);
                    if (rec.has_value()) {
                        for (const IdentityEvidence &ev : rec->identityEvidences) {
                            if (ev.tier == IdentityEvidenceTier::TrustedUnique
                                && ev.kind == QStringLiteral("agent_client_device_id")
                                && !ev.value.trimmed().isEmpty()) {
                                return ev.value.trimmed().toLower();
                            }
                        }
                    }
                }
                return targetDeviceId.trimmed();
            });
        m_transferManager->registerTransferAdapter(m_agentTransferAdapter);
    }
    if (m_appManager && m_agentWireDispatcher) {
        m_appManager->registerAgentAdapter(new AgentAppManagementAdapter(m_agentWireDispatcher, m_appManager));
    }
    if (m_remoteControlService && m_agentWireDispatcher) {
        m_remoteControlService->setDispatcher(m_agentWireDispatcher);
        connect(m_remoteControlService, &AgentRemoteControlService::controlStateUpdated,
                this, [this](const QString &deviceId, const QVariantMap &) {
                    emit remoteControlUpdated(deviceId);
                });
        connect(m_remoteControlService, &AgentRemoteControlService::controlCompleted,
                this, [this](const QString &deviceId, const RemoteControlResult &res) {
                    if (!res.accepted && !res.message.isEmpty()) {
                        setLastError(res.message);
                    }
                    emit remoteControlUpdated(deviceId);
                });
    }

    connect(m_agentWireDispatcher, &agent::AgentWireDispatcher::pairingSasReady,
            this, [this](const QString &sasCode) {
                m_activeAgentSasCode = sasCode;
                m_activeAgentDisconnected = false;
                // Never include the SAS code in status/log messages
                m_statusMessage = QStringLiteral("SAS doğrulama kodu hazır; her iki cihazda karşılaştırıp onaylayın.");
                emit pairingStateChanged();
            });
    connect(m_agentWireDispatcher, &agent::AgentWireDispatcher::peerFinalizedTrusted,
            this, [this](const QString &) {
                m_activeAgentCompleted = true;
                m_activeAgentSasCode.clear();
                m_statusMessage = QStringLiteral("Android Agent eşleştirmesi tamamlandı (Trusted).");
                emit pairingStateChanged();
            });
    connect(m_agentWireDispatcher, &agent::AgentWireDispatcher::wireProtocolError,
            this, [this](const QString &reason) {
                m_activeAgentSasCode.clear();
                setLastError(QStringLiteral("Agent eşleştirme protokol hatası: ") + reason);
                emit pairingStateChanged();
            });
    connect(m_agentWireDispatcher, &agent::AgentWireDispatcher::sessionAuthorized,
            this, [this](const QString &clientDeviceId, const QByteArray &connSessionId) {
                if (!m_connectionManager || !m_agentWireDispatcher) {
                    return;
                }
                const QString regDeviceId = m_agentWireDispatcher->findRegistryDeviceIdForClient(clientDeviceId);
                if (!regDeviceId.isEmpty()) {
                    m_connectionManager->setAgentSessionConnected(regDeviceId, connSessionId);
                }
            });
    connect(m_agentWireDispatcher, &agent::AgentWireDispatcher::sessionDisconnected,
            this, [this](const QString &clientDeviceId, const QByteArray &connSessionId) {
                if (!m_connectionManager || !m_agentWireDispatcher) {
                    return;
                }
                const QString regDeviceId = m_agentWireDispatcher->findRegistryDeviceIdForClient(clientDeviceId);
                if (!regDeviceId.isEmpty()) {
                    m_connectionManager->setAgentSessionDisconnected(regDeviceId, connSessionId);
                }
            });
    connect(m_agentWireDispatcher, &agent::AgentWireDispatcher::deviceInfoEnvelopeReceived,
            this, [this](const QString &clientDeviceId, const QByteArray &serializedDeviceInfoEnv) {
                if (!m_agentWireDispatcher) {
                    return;
                }
                zethropol::agent::events::v1::DeviceInfoEnvelope env;
                if (!env.ParseFromArray(serializedDeviceInfoEnv.constData(), serializedDeviceInfoEnv.size())
                    || env.protocol_version() != 1
                    || !env.has_snapshot()) {
                    return;
                }
                const auto &snap = env.snapshot();
                if (snap.battery_percent() < -1 || snap.battery_percent() > 100
                    || snap.storage_available_bytes() > snap.storage_total_bytes()
                    || snap.android_api_level() > 100) {
                    return;
                }
                const QString regDeviceId = m_agentWireDispatcher->findRegistryDeviceIdForClient(clientDeviceId);
                if (regDeviceId.isEmpty()) {
                    return;
                }

                DeviceTelemetrySnapshot ts;
                ts.manufacturer = agent::AgentWireDispatcher::sanitizeDeviceName(
                    QString::fromStdString(snap.manufacturer()));
                ts.model = agent::AgentWireDispatcher::sanitizeDeviceName(
                    QString::fromStdString(snap.model()));
                const QString verStr = agent::AgentWireDispatcher::sanitizeDeviceName(
                    QString::fromStdString(snap.android_version()));
                if (!verStr.isEmpty() || snap.android_api_level() > 0) {
                    ts.osName = QStringLiteral("Android");
                    if (!verStr.isEmpty() && snap.android_api_level() > 0) {
                        ts.osVersion = QStringLiteral("%1 (API %2)").arg(verStr).arg(snap.android_api_level());
                    } else if (!verStr.isEmpty()) {
                        ts.osVersion = verStr;
                    } else {
                        ts.osVersion = QStringLiteral("API %1").arg(snap.android_api_level());
                    }
                }
                ts.batteryPercent = snap.battery_percent();
                ts.batteryChargingKnown = snap.battery_charging_known();
                ts.batteryCharging = snap.battery_charging_known() && snap.battery_charging();
                if (snap.storage_total_bytes() > 0) {
                    ts.storageTotalBytes = static_cast<qint64>(snap.storage_total_bytes());
                    ts.storageUsedBytes = static_cast<qint64>(snap.storage_total_bytes() - snap.storage_available_bytes());
                }
                const QString netRaw = QString::fromStdString(snap.network_type()).trimmed().toLower();
                if (netRaw == QLatin1String("wifi")) {
                    ts.networkLabel = QStringLiteral("Wi-Fi");
                } else if (netRaw == QLatin1String("cellular")) {
                    ts.networkLabel = QStringLiteral("Mobil Veri");
                } else if (netRaw == QLatin1String("ethernet")) {
                    ts.networkLabel = QStringLiteral("Ethernet");
                } else {
                    ts.networkLabel = QStringLiteral("Bilinmiyor");
                }
                ts.source = QStringLiteral("Android Agent");
                ts.updatedAtUtc = QDateTime::currentDateTimeUtc();
                updateDeviceTelemetry(regDeviceId, ts);
            });
    connect(m_agentWireDispatcher, &agent::AgentWireDispatcher::notificationEnvelopeReceived,
            this, [this](const QString &clientDeviceId, const QByteArray &serializedNotifEnv) {
                if (!m_agentWireDispatcher || !m_notificationService) {
                    return;
                }
                zethropol::agent::events::v1::NotificationEnvelope env;
                if (!env.ParseFromArray(serializedNotifEnv.constData(), serializedNotifEnv.size())
                    || env.protocol_version() != 1
                    || !env.has_event()) {
                    return;
                }
                const auto &ev = env.event();
                const QString rawKey = QString::fromStdString(ev.notification_key()).trimmed();
                const QString rawPkg = QString::fromStdString(ev.package_name()).trimmed();
                const QString rawApp = QString::fromStdString(ev.app_name()).trimmed();
                const QString rawTitle = QString::fromStdString(ev.title());
                const QString rawText = QString::fromStdString(ev.text_preview());
                if (rawKey.isEmpty() || rawKey.size() > 128 || rawPkg.size() > 128
                    || rawApp.size() > 64 || rawTitle.size() > 128 || rawText.size() > 256) {
                    return;
                }
                const QString regDeviceId = m_agentWireDispatcher->findRegistryDeviceIdForClient(clientDeviceId);
                if (regDeviceId.isEmpty()) {
                    return;
                }
                // Isolate notification identity by peer + notification_key
                const QString groupingKey = QStringLiteral("agent_notif:%1:%2").arg(regDeviceId, rawKey);

                if (ev.event_type() == zethropol::agent::events::v1::NOTIFICATION_EVENT_REMOVED) {
                    m_notificationService->removeNormalByGroupingKey(regDeviceId, groupingKey);
                    return;
                }
                if (ev.event_type() != zethropol::agent::events::v1::NOTIFICATION_EVENT_POSTED
                    && ev.event_type() != zethropol::agent::events::v1::NOTIFICATION_EVENT_UPDATED) {
                    return;
                }
                // Defense-in-depth: SECRET notifications are NEVER stored, toasted, or logged.
                if (ev.visibility() == zethropol::agent::events::v1::NOTIFICATION_VISIBILITY_SECRET) {
                    return;
                }
                if (m_coexistenceCoordinator) {
                    const QString fp = KdeConnectCoexistenceCoordinator::buildEventFingerprint(
                        QStringLiteral("notification"),
                        rawPkg.isEmpty() ? rawApp : rawPkg,
                        rawTitle,
                        rawText);
                    m_coexistenceCoordinator->shouldSuppressDuplicate(
                        regDeviceId, EventSource::AndroidAgent, fp, QDateTime::currentMSecsSinceEpoch());
                }

                const QString safeApp = agent::AgentWireDispatcher::sanitizeDeviceName(
                    rawApp.isEmpty() ? rawPkg : rawApp);
                NotificationEvent ne;
                ne.sourceModule = QStringLiteral("AndroidAgent");
                ne.deviceId = regDeviceId;
                ne.category = NotificationCategory::DeviceNotifications;
                ne.severity = NotificationSeverity::Information;
                ne.timestamp = ev.posted_at_epoch_ms() > 0
                    ? QDateTime::fromMSecsSinceEpoch(ev.posted_at_epoch_ms()).toUTC()
                    : QDateTime::currentDateTimeUtc();
                ne.groupingKey = groupingKey;
                ne.relatedAction = NotificationAction::OpenDevice;
                ne.actionTarget = regDeviceId;

                if (ev.visibility() == zethropol::agent::events::v1::NOTIFICATION_VISIBILITY_PRIVATE) {
                    ne.privacyClass = NotificationPrivacyClass::SecuritySensitive;
                    ne.title = safeApp.isEmpty() ? QStringLiteral("Android Bildirimi") : safeApp;
                    ne.description = QStringLiteral("Gizli bildirim içeriği gizlendi");
                    ne.toastSummary = ne.description;
                } else {
                    ne.privacyClass = NotificationPrivacyClass::Public;
                    const QString cleanTitle = agent::AgentWireDispatcher::sanitizeDeviceName(rawTitle);
                    const QString cleanBody = sanitizeSecuritySensitiveText(rawText).left(256);
                    ne.title = cleanTitle.isEmpty()
                        ? (safeApp.isEmpty() ? QStringLiteral("Android Bildirimi") : safeApp)
                        : (safeApp.isEmpty() ? cleanTitle : QStringLiteral("%1 — %2").arg(safeApp, cleanTitle));
                    ne.description = cleanBody;
                    ne.toastSummary = cleanBody.isEmpty() ? ne.title : cleanBody;
                }
                m_notificationService->publishOrUpdateNormalByGroupingKey(ne);
            });
    connect(tlsServer, &agent::AgentTlsServer::clientDisconnected,
            this, [this](QWebSocket *) {
                if (m_activeAgentQrSession && !m_activeAgentCompleted && !m_activeAgentCancelled) {
                    m_activeAgentDisconnected = true;
                    m_activeAgentSasCode.clear();
                    m_statusMessage = QStringLiteral("Eşleştirme sırasında cihaz bağlantısı kesildi.");
                    emit pairingStateChanged();
                }
            });
}

QStringList DeviceCenterController::collectLocalAgentEndpoints() const
{
    QStringList endpoints;
    if (!m_agentTlsServer || !m_agentTlsServer->isListening()) {
        return endpoints;
    }
    const quint16 port = m_agentTlsServer->serverPort();
    for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
        if (!(iface.flags() & QNetworkInterface::IsUp)
            || !(iface.flags() & QNetworkInterface::IsRunning)
            || (iface.flags() & QNetworkInterface::IsLoopBack)) {
            continue;
        }
        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            const QHostAddress addr = entry.ip();
            if (addr.protocol() == QAbstractSocket::IPv4Protocol && !addr.isLoopback()) {
                const QString ep = QStringLiteral("%1:%2").arg(addr.toString()).arg(port);
                if (!endpoints.contains(ep)) {
                    endpoints.append(ep);
                }
                if (endpoints.size() >= 3) {
                    return endpoints;
                }
            }
        }
    }
    if (endpoints.isEmpty()) {
        endpoints.append(QStringLiteral("127.0.0.1:%1").arg(port));
    }
    return endpoints;
}

QVariantMap DeviceCenterController::activeAgentSessionVariant() const
{
    if (!m_agentProtocolSession) {
        return {};
    }
    const auto &inv = m_agentProtocolSession->activeQrInvitation();
    const qint64 nowSec = QDateTime::currentSecsSinceEpoch();
    const bool expired = (inv.expiresAtEpoch > 0 && nowSec > inv.expiresAtEpoch);
    const QString sidStr = QString::fromLatin1(
        inv.sessionId.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
    return QVariantMap{
        {QStringLiteral("sessionId"), sidStr},
        {QStringLiteral("method"), QStringLiteral("qr")},
        {QStringLiteral("peerDisplayName"), QStringLiteral("Android Agent")},
        {QStringLiteral("transport"), QStringLiteral("agent_tls13")},
        {QStringLiteral("transportDeviceId"), m_agentProtocolSession->activeClientDeviceId()},
        {QStringLiteral("endpointLabel"), collectLocalAgentEndpoints().join(QStringLiteral(", "))},
        {QStringLiteral("qrPayload"), inv.qrUri},
        {QStringLiteral("expiresAtEpoch"), inv.expiresAtEpoch},
        {QStringLiteral("isExpired"), expired},
        {QStringLiteral("sasCode"), m_activeAgentSasCode},
        {QStringLiteral("manualCode"), QString()},
        {QStringLiteral("mutualAuthVerified"), !m_activeAgentSasCode.isEmpty()},
        {QStringLiteral("localConfirmed"), m_activeAgentLocalConfirmed},
        {QStringLiteral("remoteConfirmed"), m_activeAgentCompleted},
        {QStringLiteral("cancelled"), m_activeAgentCancelled},
        {QStringLiteral("completed"), m_activeAgentCompleted},
        {QStringLiteral("disconnected"), m_activeAgentDisconnected},
        {QStringLiteral("failedAttempts"), 0},
        {QStringLiteral("maxFailedAttempts"), 5}
    };
}

QVariantMap DeviceCenterController::startQrPairing(const QString &transportName)
{
    if (!m_agentServerStartupError.isEmpty()) {
        setLastError(m_agentServerStartupError);
        emit pairingStateChanged();
        return {};
    }
    if (m_agentProtocolSession && m_agentTlsServer && m_agentTlsServer->isListening()) {
        const QStringList endpoints = collectLocalAgentEndpoints();
        const qint64 nowSec = QDateTime::currentSecsSinceEpoch();
        const auto inv = m_agentProtocolSession->createQrInvitation(endpoints, 0x3f, nowSec);
        m_activeAgentQrSession = true;
        m_activeAgentSasCode.clear();
        m_activeAgentLocalConfirmed = false;
        m_activeAgentCompleted = false;
        m_activeAgentCancelled = false;
        m_activeAgentDisconnected = false;
        m_activeSessionId = QString::fromLatin1(
            inv.sessionId.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
        clearError();
        emit pairingStateChanged();
        return activeAgentSessionVariant();
    }

    m_activeAgentQrSession = false;
    bool ok = false;
    const TransportType t = transportTypeFromString(transportName, &ok);
    const PairingSession s = m_pairingManager->startQrSession(
        QStringLiteral("Zethropol Masaüstü"), ok ? t : TransportType::KdeConnect, 120);
    m_activeSessionId = s.sessionId;
    clearError();
    emit pairingStateChanged();
    return sessionToVariant(s);
}

bool DeviceCenterController::copyActiveQrInvitationToClipboard()
{
    QString payloadToCopy;
    if (m_activeAgentQrSession && m_agentProtocolSession) {
        if (m_activeAgentCancelled || m_activeAgentCompleted) {
            return false;
        }
        const auto &inv = m_agentProtocolSession->activeQrInvitation();
        if (inv.qrUri.isEmpty() || QDateTime::currentSecsSinceEpoch() > inv.expiresAtEpoch) {
            return false;
        }
        payloadToCopy = inv.qrUri;
    } else {
        if (!m_pairingManager || m_activeSessionId.isEmpty()) {
            return false;
        }
        const auto s = m_pairingManager->session(m_activeSessionId);
        if (!s.has_value() || s->method != PairingMethod::QrCode || s->qrPayload.isEmpty()) {
            return false;
        }
        if (s->cancelled || s->completed) {
            return false;
        }
        if (s->expiresAtUtc.isValid() && QDateTime::currentDateTimeUtc() > s->expiresAtUtc) {
            return false;
        }
        payloadToCopy = s->qrPayload;
    }
    QClipboard *clipboard = QGuiApplication::clipboard();
    if (!clipboard) {
        return false;
    }
    // Copy exact unmodified invitation URI only on explicit user action; never log it.
    clipboard->setText(payloadToCopy, QClipboard::Clipboard);
    return true;
}

QVariantMap DeviceCenterController::startLanPairing(const QString &transportName,
                                                    const QString &transportDeviceId,
                                                    const QString &displayName,
                                                    const QString &endpointLabel)
{
    bool ok = false;
    const TransportType t = transportTypeFromString(transportName, &ok);
    DiscoveredEndpoint ep;
    ep.transport = ok ? t : TransportType::KdeConnect;
    ep.transportDeviceId = transportDeviceId;
    ep.displayName = displayName;
    ep.endpointLabel = endpointLabel;
    const PairingSession s = m_pairingManager->startLanSession(ep);
    m_activeSessionId = s.sessionId;
    clearError();
    emit pairingStateChanged();
    return sessionToVariant(s);
}

QVariantMap DeviceCenterController::startManualCodePairing(const QString &peerDisplayName,
                                                           const QString &transportName)
{
    bool ok = false;
    const TransportType t = transportTypeFromString(transportName, &ok);
    const PairingSession s = m_pairingManager->startManualCodeSession(
        peerDisplayName, ok ? t : TransportType::KdeConnect);
    m_activeSessionId = s.sessionId;
    clearError();
    emit pairingStateChanged();
    return sessionToVariant(s);
}

bool DeviceCenterController::verifyManualPairingCode(const QString &sessionId, const QString &code)
{
    const DeviceError err = m_pairingManager->verifyManualCode(sessionId, code);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    clearError();
    return true;
}

bool DeviceCenterController::confirmPairingLocal(const QString &sessionId)
{
    if (m_activeAgentQrSession && m_agentWireDispatcher && m_activeSessionId == sessionId) {
        if (!m_agentWireDispatcher->submitLocalSasConfirmation(true)) {
            setLastError(QStringLiteral("Android Agent SAS onayı gönderilemedi."));
            return false;
        }
        m_activeAgentLocalConfirmed = true;
        clearError();
        emit pairingStateChanged();
        return true;
    }
    const DeviceError err = m_pairingManager->confirmLocal(sessionId);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    clearError();
    return true;
}

bool DeviceCenterController::rejectPairingLocal(const QString &sessionId)
{
    if (m_activeAgentQrSession && m_agentWireDispatcher && m_activeSessionId == sessionId) {
        m_agentWireDispatcher->submitLocalSasConfirmation(false);
        m_activeAgentCancelled = true;
        m_activeAgentSasCode.clear();
        m_statusMessage = QStringLiteral("SAS kodu uyuşmadığı için eşleştirme reddedildi.");
        clearError();
        emit pairingStateChanged();
        return true;
    }
    return cancelPairing(sessionId);
}

bool DeviceCenterController::cancelPairing(const QString &sessionId)
{
    if (m_activeAgentQrSession && m_agentProtocolSession && m_activeSessionId == sessionId) {
        m_agentProtocolSession->abortPairing();
        m_activeAgentCancelled = true;
        m_activeAgentQrSession = false;
        m_activeSessionId.clear();
        clearError();
        emit pairingStateChanged();
        return true;
    }
    const DeviceError err = m_pairingManager->cancelSession(sessionId);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    if (m_activeSessionId == sessionId) {
        m_activeSessionId.clear();
    }
    clearError();
    emit pairingStateChanged();
    return true;
}

bool DeviceCenterController::revokeDeviceTrust(const QString &deviceId)
{
    const DeviceError err = m_pairingManager->revokeDeviceTrust(deviceId);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    clearError();
    m_statusMessage = QStringLiteral("Cihaz güveni iptal edildi");
    m_deviceModel->refresh();
    emit stateChanged();
    return true;
}

bool DeviceCenterController::retryConnection(const QString &deviceId)
{
    if (!m_connectionManager) {
        return false;
    }
    const DeviceError err = m_connectionManager->retryConnection(deviceId);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    clearError();
    m_statusMessage = QStringLiteral("Bağlantı yeniden deneniyor...");
    m_deviceModel->refresh();
    emit stateChanged();
    return true;
}

bool DeviceCenterController::disconnectDevice(const QString &deviceId)
{
    if (!m_connectionManager) {
        return false;
    }
    const DeviceError err = m_connectionManager->disconnectDevice(deviceId);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    clearError();
    m_statusMessage = QStringLiteral("Bağlantı kullanıcı tarafından durduruldu");
    m_deviceModel->refresh();
    emit stateChanged();
    return true;
}

QVariantList DeviceCenterController::transportStatuses(const QString &deviceId) const
{
    QVariantList out;
    if (!m_connectionManager) {
        return out;
    }
    for (const TransportConnectionStatus &st : m_connectionManager->transportStatuses(deviceId)) {
        out.append(QVariantMap{
            {QStringLiteral("transport"), transportTypeToString(st.transport)},
            {QStringLiteral("transportDeviceId"), st.transportDeviceId},
            {QStringLiteral("state"), connectionStateToString(st.state)},
            {QStringLiteral("stateLabel"), connectionStateToUserLabel(st.state)},
            {QStringLiteral("quality"), connectionQualityToUserLabel(st.quality)},
            {QStringLiteral("errorCode"), st.lastError.code},
            {QStringLiteral("errorMessage"), st.lastError.userMessage},
            {QStringLiteral("suggestedAction"), st.lastError.suggestedAction},
            {QStringLiteral("retryable"), st.lastError.retryable},
            {QStringLiteral("reconnectAttempt"), st.reconnectAttempt}
        });
    }
    return out;
}

void DeviceCenterController::setFocusedDeviceId(const QString &deviceId)
{
    const QString clean = deviceId.trimmed();
    if (m_focusedDeviceId != clean) {
        m_focusedDeviceId = clean;
        emit stateChanged();
    }
}

bool DeviceCenterController::renameDevice(const QString &deviceId, const QString &newDisplayName)
{
    if (!m_registry) {
        return false;
    }
    const QString cleanName = newDisplayName.trimmed();
    if (cleanName.isEmpty()) {
        setLastError(QStringLiteral("Cihaz adı boş olamaz."));
        return false;
    }
    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value()) {
        setLastError(QStringLiteral("Cihaz bulunamadı."));
        return false;
    }
    DeviceRecord updated = *recOpt;
    updated.displayName = cleanName;
    const DeviceError err = m_registry->updateDevice(updated);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    clearError();
    m_statusMessage = QStringLiteral("Cihaz adı güncellendi");
    m_deviceModel->refresh();
    emit stateChanged();
    return true;
}

void DeviceCenterController::updateDeviceTelemetry(const QString &deviceId,
                                                   const DeviceTelemetrySnapshot &snapshot)
{
    const QString id = deviceId.trimmed();
    if (id.isEmpty()) {
        return;
    }
    DeviceTelemetrySnapshot copy = snapshot;
    if (!copy.updatedAtUtc.isValid()) {
        copy.updatedAtUtc = QDateTime::currentDateTimeUtc();
    }
    m_telemetry.insert(id, copy);
    emit stateChanged();
}

QVariantMap DeviceCenterController::deviceTelemetry(const QString &deviceId) const
{
    const QString id = deviceId.trimmed();
    const bool isOnline = m_connectionManager
        && m_connectionManager->deviceConnectionState(id) == ConnectionState::Connected;
    const bool hasData = m_telemetry.contains(id);
    const DeviceTelemetrySnapshot s = m_telemetry.value(id);

    auto optStr = [](const QString &v) {
        return v.trimmed().isEmpty() ? QStringLiteral("Desteklenmiyor") : v.trimmed();
    };

    QString batteryStr = QStringLiteral("Desteklenmiyor");
    if (s.batteryPercent >= 0 && s.batteryPercent <= 100) {
        batteryStr = QStringLiteral("%%1").arg(s.batteryPercent);
        if (s.batteryChargingKnown) {
            batteryStr += s.batteryCharging ? QStringLiteral(" (Şarj oluyor)") : QStringLiteral(" (Pilde)");
        }
    }

    QString storageStr = QStringLiteral("Desteklenmiyor");
    if (s.storageTotalBytes > 0 && s.storageUsedBytes >= 0) {
        const double usedGb = static_cast<double>(s.storageUsedBytes) / (1024.0 * 1024.0 * 1024.0);
        const double totalGb = static_cast<double>(s.storageTotalBytes) / (1024.0 * 1024.0 * 1024.0);
        storageStr = QStringLiteral("%1 / %2 GB")
                         .arg(QString::number(usedGb, 'f', 1), QString::number(totalGb, 'f', 1));
    }

    QString perfStr = QStringLiteral("Desteklenmiyor");
    QStringList perfParts;
    if (s.cpuUsagePercent >= 0) {
        perfParts.append(QStringLiteral("CPU %%1").arg(s.cpuUsagePercent));
    }
    if (s.ramTotalMb > 0 && s.ramUsedMb >= 0) {
        perfParts.append(QStringLiteral("RAM %1/%2 MB").arg(s.ramUsedMb).arg(s.ramTotalMb));
    }
    if (s.temperatureC >= 0.0) {
        perfParts.append(QStringLiteral("%1 °C").arg(QString::number(s.temperatureC, 'f', 1)));
    }
    if (!perfParts.isEmpty()) {
        perfStr = perfParts.join(QStringLiteral(" • "));
    }

    const bool ageStale = s.updatedAtUtc.isValid()
        && s.updatedAtUtc.secsTo(QDateTime::currentDateTimeUtc()) > 900;
    return QVariantMap{
        {QStringLiteral("hasData"), hasData},
        {QStringLiteral("isStale"), hasData && (!isOnline || ageStale)},
        {QStringLiteral("manufacturer"), optStr(s.manufacturer)},
        {QStringLiteral("model"), optStr(s.model)},
        {QStringLiteral("os"), s.osName.trimmed().isEmpty()
                                   ? QStringLiteral("Desteklenmiyor")
                                   : (s.osVersion.trimmed().isEmpty()
                                          ? s.osName.trimmed()
                                          : s.osName.trimmed() + QLatin1Char(' ') + s.osVersion.trimmed())},
        {QStringLiteral("battery"), batteryStr},
        {QStringLiteral("storage"), storageStr},
        {QStringLiteral("network"), optStr(s.networkLabel)},
        {QStringLiteral("performance"), perfStr},
        {QStringLiteral("source"), s.source.trimmed().isEmpty() ? QStringLiteral("Yok") : s.source.trimmed()},
        {QStringLiteral("updatedAt"), s.updatedAtUtc.isValid()
                                          ? s.updatedAtUtc.toLocalTime().toString(QStringLiteral("HH:mm:ss"))
                                          : QStringLiteral("Bilinmiyor")}
    };
}

bool DeviceCenterController::hasActiveTransfers() const
{
    return m_transferManager && m_transferManager->hasActiveTransfers();
}

QVariantList DeviceCenterController::transfers() const
{
    QVariantList out;
    if (!m_transferManager) {
        return out;
    }
    for (const TransferItem &t : m_transferManager->allTransfers()) {
        out.append(QVariantMap{
            {QStringLiteral("transferId"), t.transferId},
            {QStringLiteral("sourceDeviceId"), t.sourceDeviceId},
            {QStringLiteral("targetDeviceId"), t.targetDeviceId},
            {QStringLiteral("transport"), transportTypeToString(t.transport)},
            {QStringLiteral("fileName"), t.fileName},
            {QStringLiteral("totalBytes"), t.totalBytes},
            {QStringLiteral("transferredBytes"), t.transferredBytes},
            {QStringLiteral("state"), transferStateToString(t.state)},
            {QStringLiteral("stateLabel"), transferStateToUserLabel(t.state)},
            {QStringLiteral("active"), isTransferActiveState(t.state)},
            {QStringLiteral("errorMessage"), t.errorMessage}
        });
    }
    return out;
}

bool DeviceCenterController::enqueueFileTransfer(const QString &targetDeviceId,
                                                 const QString &localFilePath,
                                                 const QString &remoteTargetPath,
                                                 bool destinationExists,
                                                 bool overwriteConfirmed)
{
    if (!m_transferManager) {
        return false;
    }
    const DeviceError err = m_transferManager->enqueueFileTransfer(
        targetDeviceId, localFilePath, remoteTargetPath, destinationExists, overwriteConfirmed);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    clearError();
    return true;
}

bool DeviceCenterController::cancelTransfer(const QString &transferId)
{
    if (!m_transferManager) {
        return false;
    }
    const DeviceError err = m_transferManager->cancelTransfer(transferId);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    return true;
}

void DeviceCenterController::cancelAllTransfers()
{
    if (m_transferManager) {
        m_transferManager->cancelAllActive();
    }
}

QString DeviceCenterController::homeDirectory() const
{
    return QDir::homePath();
}

QVariantList DeviceCenterController::listLocalDirectory(const QString &dirPath) const
{
    QVariantList out;
    const QString target = dirPath.trimmed().isEmpty() ? QDir::homePath() : dirPath.trimmed();
    QDir dir(target);
    if (!dir.exists() || !dir.isReadable()) {
        return out;
    }
    const QFileInfoList entries = dir.entryInfoList(
        QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot,
        QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo &fi : entries) {
        if (fi.isSymLink()) {
            continue;
        }
        out.append(QVariantMap{
            {QStringLiteral("name"), fi.fileName()},
            {QStringLiteral("path"), fi.canonicalFilePath()},
            {QStringLiteral("isDir"), fi.isDir()},
            {QStringLiteral("sizeBytes"), fi.isDir() ? 0 : fi.size()}
        });
    }
    return out;
}

void DeviceCenterController::refreshDeviceApps(const QString &deviceId)
{
    if (m_appManager) {
        m_appManager->refreshAppsForDevice(deviceId);
    }
}

QVariantList DeviceCenterController::deviceApps(const QString &deviceId,
                                                const QString &searchQuery,
                                                const QString &filterType) const
{
    QVariantList out;
    if (!m_appManager) return out;
    for (const AppInfo &a : m_appManager->appsForDevice(deviceId, searchQuery, filterType)) {
        out.append(QVariantMap{
            {QStringLiteral("deviceId"), a.deviceId},
            {QStringLiteral("packageName"), a.packageName},
            {QStringLiteral("displayName"), a.displayName},
            {QStringLiteral("versionName"), a.versionName},
            {QStringLiteral("isSystemApp"), a.isSystemApp},
            {QStringLiteral("apkPath"), a.apkPath},
            {QStringLiteral("sizeBytes"), a.sizeBytes}
        });
    }
    return out;
}

QVariantMap DeviceCenterController::inspectApk(const QString &apkPath) const
{
    const ApkInspectionResult r = AppManager::inspectApkFile(apkPath);
    return QVariantMap{
        {QStringLiteral("valid"), r.valid},
        {QStringLiteral("fileName"), r.fileName},
        {QStringLiteral("fileSizeBytes"), r.fileSizeBytes},
        {QStringLiteral("signatureStatus"), r.signatureStatus},
        {QStringLiteral("compatibilityStatus"), r.compatibilityStatus},
        {QStringLiteral("errorMessage"), r.errorMessage}
    };
}

bool DeviceCenterController::launchDeviceApp(const QString &deviceId, const QString &packageName)
{
    if (!m_appManager) return false;
    const DeviceError err = m_appManager->launchApp(deviceId, packageName);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    return true;
}

bool DeviceCenterController::uninstallDeviceApp(const QString &deviceId,
                                                const QString &packageName,
                                                bool userConfirmed,
                                                bool systemWarningConfirmed)
{
    if (!m_appManager) return false;
    const DeviceError err = m_appManager->uninstallApp(deviceId, packageName, userConfirmed, systemWarningConfirmed);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    return true;
}

bool DeviceCenterController::installDeviceApk(const QString &deviceId,
                                              const QString &apkPath,
                                              bool userConfirmed)
{
    if (!m_appManager) return false;
    const DeviceError err = m_appManager->installApk(deviceId, apkPath, userConfirmed);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    return true;
}

void DeviceCenterController::refreshDeviceStorage(const QString &deviceId, const QString &directoryPath)
{
    if (!m_storageManager) return;
    m_storageManager->refreshSummary(deviceId);
    if (m_storageManager->capabilitiesForDevice(deviceId).canListFiles) {
        m_storageManager->refreshFiles(deviceId, directoryPath);
    }
}

QVariantMap DeviceCenterController::deviceStorageSummary(const QString &deviceId) const
{
    if (!m_storageManager) return {};
    const StorageSummary s = m_storageManager->summaryForDevice(deviceId);
    const StorageCapabilities caps = m_storageManager->capabilitiesForDevice(deviceId);
    const bool hasCap = (s.totalBytes > 0 && s.usedBytes >= 0 && s.freeBytes >= 0);
    return QVariantMap{
        {QStringLiteral("hasCapacity"), hasCap},
        {QStringLiteral("totalBytes"), s.totalBytes},
        {QStringLiteral("usedBytes"), s.usedBytes},
        {QStringLiteral("freeBytes"), s.freeBytes},
        {QStringLiteral("usagePercent"), s.usagePercent},
        {QStringLiteral("isStale"), s.isStale},
        {QStringLiteral("source"), s.source},
        {QStringLiteral("platformName"), caps.platformName},
        {QStringLiteral("canReadCapacity"), caps.canReadCapacity},
        {QStringLiteral("canListFiles"), caps.canListFiles},
        {QStringLiteral("canDeleteUserFiles"), caps.canDeleteUserFiles}
    };
}

QVariantList DeviceCenterController::deviceStorageFiles(const QString &deviceId,
                                                        const QString &categoryFilter,
                                                        qint64 minSizeBytes) const
{
    QVariantList out;
    if (!m_storageManager) return out;
    for (const StorageFileEntry &e : m_storageManager->filesForDevice(deviceId, categoryFilter, minSizeBytes)) {
        out.append(QVariantMap{
            {QStringLiteral("path"), e.path},
            {QStringLiteral("name"), e.name},
            {QStringLiteral("sizeBytes"), e.sizeBytes},
            {QStringLiteral("isDir"), e.isDir},
            {QStringLiteral("category"), e.category},
            {QStringLiteral("isSystemProtected"), e.isSystemProtected}
        });
    }
    return out;
}

QVariantList DeviceCenterController::deviceCleanupSuggestions(const QString &deviceId) const
{
    QVariantList out;
    if (!m_storageManager) return out;
    for (const CleanupSuggestion &c : m_storageManager->cleanupSuggestions(deviceId)) {
        out.append(QVariantMap{
            {QStringLiteral("path"), c.path},
            {QStringLiteral("sizeBytes"), c.sizeBytes},
            {QStringLiteral("reason"), c.reason},
            {QStringLiteral("warning"), c.warning}
        });
    }
    return out;
}

bool DeviceCenterController::deleteDeviceStorageFile(const QString &deviceId,
                                                     const QString &filePath,
                                                     bool userConfirmed)
{
    if (!m_storageManager) return false;
    const DeviceError err = m_storageManager->deleteUserFile(deviceId, filePath, userConfirmed);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    return true;
}

void DeviceCenterController::refreshDevicePerformance(const QString &deviceId)
{
    if (m_performanceManager) {
        m_performanceManager->sampleNow(deviceId);
    }
}

bool DeviceCenterController::runUserPerformanceAnalysis(const QString &deviceId)
{
    if (!m_performanceManager) {
        return false;
    }
    const DeviceError err = m_performanceManager->sampleNow(deviceId);
    if (!err.isOk()) {
        setLastError(err.message);
        if (m_activityHistoryBridge) {
            m_activityHistoryBridge->recordUserPerformanceAnalysis(
                deviceId, ActivityOutcome::Failed, err.message);
        }
        return false;
    }
    if (m_activityHistoryBridge) {
        m_activityHistoryBridge->recordUserPerformanceAnalysis(deviceId, ActivityOutcome::Success);
    }
    return true;
}

void DeviceCenterController::startPerformanceMonitoring(const QString &deviceId, int intervalSeconds)
{
    m_perfMonitoredDeviceId = deviceId.trimmed();
    if (m_perfMonitoredDeviceId.isEmpty()) {
        stopPerformanceMonitoring();
        return;
    }
    const int clampedSec = qBound(3, intervalSeconds, 60);
    m_perfPollTimer->start(clampedSec * 1000);
    refreshDevicePerformance(m_perfMonitoredDeviceId);
}

void DeviceCenterController::stopPerformanceMonitoring()
{
    if (m_perfPollTimer) {
        m_perfPollTimer->stop();
    }
    m_perfMonitoredDeviceId.clear();
    if (m_performanceManager) {
        m_performanceManager->cancelAll();
    }
}

QVariantMap DeviceCenterController::devicePerformanceSnapshot(const QString &deviceId) const
{
    if (!m_performanceManager) return {};
    const auto samples = m_performanceManager->samplesForDevice(deviceId);
    const auto caps = m_performanceManager->capabilitiesForDevice(deviceId);
    const PerformanceSnapshot s = samples.isEmpty() ? PerformanceSnapshot{} : samples.constLast();
    return QVariantMap{
        {QStringLiteral("hasSample"), !samples.isEmpty()},
        {QStringLiteral("sampleCount"), samples.size()},
        {QStringLiteral("platformName"), caps.platformName},
        {QStringLiteral("canReadCpu"), caps.canReadCpu},
        {QStringLiteral("canReadRam"), caps.canReadRam},
        {QStringLiteral("canReadBattery"), caps.canReadBattery},
        {QStringLiteral("canReadBatteryTemp"), caps.canReadBatteryTemp},
        {QStringLiteral("canReadUptime"), caps.canReadUptime},
        {QStringLiteral("cpuPercent"), s.cpuPercent},
        {QStringLiteral("ramUsedMb"), s.ramUsedMb},
        {QStringLiteral("ramTotalMb"), s.ramTotalMb},
        {QStringLiteral("batteryPercent"), s.batteryPercent},
        {QStringLiteral("batteryChargingKnown"), s.batteryChargingKnown},
        {QStringLiteral("batteryCharging"), s.batteryCharging},
        {QStringLiteral("batteryTempC"), s.batteryTempC},
        {QStringLiteral("uptimeSeconds"), s.uptimeSeconds},
        {QStringLiteral("isStale"), s.isStale}
    };
}

QVariantList DeviceCenterController::devicePerformanceAlerts(const QString &deviceId) const
{
    QVariantList out;
    if (!m_performanceManager) return out;
    for (const PerformanceAlert &a : m_performanceManager->analyzeDevice(deviceId).alerts) {
        out.append(QVariantMap{
            {QStringLiteral("code"), a.code},
            {QStringLiteral("title"), a.title},
            {QStringLiteral("description"), a.description},
            {QStringLiteral("severity"), a.severity}
        });
    }
    return out;
}

QVariantList DeviceCenterController::deviceOptimizationRecommendations(const QString &deviceId) const
{
    QVariantList out;
    if (!m_performanceManager) return out;
    for (const OptimizationRecommendation &r : m_performanceManager->analyzeDevice(deviceId).recommendations) {
        out.append(QVariantMap{
            {QStringLiteral("id"), r.id},
            {QStringLiteral("title"), r.title},
            {QStringLiteral("problemDescription"), r.problemDescription},
            {QStringLiteral("proposedAction"), r.proposedAction},
            {QStringLiteral("expectedBenefit"), r.expectedBenefit},
            {QStringLiteral("riskNote"), r.riskNote},
            {QStringLiteral("reversible"), r.reversible},
            {QStringLiteral("supportedPlatforms"), r.supportedPlatforms.join(QStringLiteral(", "))}
        });
    }
    return out;
}

QVariantMap DeviceCenterController::performanceThresholds() const
{
    const PerformanceThresholds t = m_performanceManager ? m_performanceManager->thresholds() : PerformanceThresholds{};
    return QVariantMap{
        {QStringLiteral("cpuHighPercent"), t.cpuHighPercent},
        {QStringLiteral("ramHighPercent"), t.ramHighPercent},
        {QStringLiteral("batteryLowPercent"), t.batteryLowPercent},
        {QStringLiteral("batteryTempHighC"), t.batteryTempHighC},
        {QStringLiteral("storageHighPercent"), t.storageHighPercent}
    };
}

void DeviceCenterController::setPerformanceThresholds(double cpuHigh, double ramHigh, int batteryLow,
                                                      double batteryTempHigh, double storageHigh)
{
    if (!m_performanceManager) return;
    PerformanceThresholds t = m_performanceManager->thresholds();
    t.cpuHighPercent = qBound(50.0, cpuHigh, 100.0);
    t.ramHighPercent = qBound(50.0, ramHigh, 100.0);
    t.batteryLowPercent = qBound(5, batteryLow, 50);
    t.batteryTempHighC = qBound(35.0, batteryTempHigh, 65.0);
    t.storageHighPercent = qBound(60.0, storageHigh, 99.0);
    m_performanceManager->setThresholds(t);
    emit performanceChanged(m_perfMonitoredDeviceId);
}

int DeviceCenterController::unreadNotificationCount() const
{
    return m_notificationService ? m_notificationService->unreadCount() : 0;
}

int DeviceCenterController::criticalNotificationCount() const
{
    return m_notificationService ? m_notificationService->criticalUnreadCount() : 0;
}

bool DeviceCenterController::hasCriticalNotifications() const
{
    return criticalNotificationCount() > 0;
}

QString DeviceCenterController::activeNotificationProfile() const
{
    if (!m_notificationService) {
        return QStringLiteral("normal");
    }
    return notificationProfileToString(m_notificationService->resolveCurrentProfile().profile);
}

bool DeviceCenterController::isManualNotificationProfile() const
{
    return m_notificationService && m_notificationService->policy().isManualOverride();
}

void DeviceCenterController::setNotificationProfile(const QString &profileName)
{
    if (!m_notificationService) return;
    const QString key = profileName.trimmed().toLower();
    if (key == QLatin1String("auto")) {
        m_notificationService->clearManualOverride();
        return;
    }
    bool ok = false;
    const auto prof = notificationProfileFromString(key, &ok);
    if (ok) {
        m_notificationService->setManualProfile(prof);
    }
}

bool DeviceCenterController::markNotificationRead(const QString &eventId)
{
    return m_notificationService && m_notificationService->markRead(eventId);
}

bool DeviceCenterController::toggleNotificationRead(const QString &eventId)
{
    if (!m_notificationService) return false;
    const NotificationEvent *ev = m_notificationService->history().findById(eventId);
    if (!ev) return false;
    return (ev->readState == NotificationReadState::Unread)
        ? m_notificationService->markRead(eventId)
        : m_notificationService->markUnread(eventId);
}

int DeviceCenterController::markAllNormalNotificationsRead()
{
    return m_notificationService ? m_notificationService->markAllNormalRead() : 0;
}

void DeviceCenterController::dismissNotificationToast(const QString &eventId)
{
    if (m_toastModel) {
        m_toastModel->dismissToast(eventId);
    } else if (m_notificationService) {
        m_notificationService->dismissToast(eventId);
    }
}

void DeviceCenterController::setNotificationToastHovered(const QString &eventId, bool hovered)
{
    if (m_toastModel) {
        m_toastModel->setToastHovered(eventId, hovered);
    }
}

bool DeviceCenterController::deleteNormalNotification(const QString &eventId)
{
    return m_notificationService && m_notificationService->removeNormalEvent(eventId);
}

void DeviceCenterController::clearNormalNotificationHistory()
{
    if (m_notificationService) {
        m_notificationService->clearNormalHistory();
    }
}

QVariantMap DeviceCenterController::previewNotificationExport(const QString &format,
                                                              bool securityOnly,
                                                              bool maskSensitive) const
{
    if (!m_notificationService) return {};
    NotificationExportFilter filter;
    filter.securityOnly = securityOnly;
    filter.includeSecurityEvents = securityOnly;
    filter.maskSensitiveFields = maskSensitive;
    const auto summary = m_notificationService->previewExport(filter, format.trimmed().toLower());
    return QVariantMap{
        {QStringLiteral("recordCount"), summary.recordCount},
        {QStringLiteral("includesSecurityEvents"), summary.includesSecurityEvents},
        {QStringLiteral("hasSensitiveData"), summary.hasSensitiveData},
        {QStringLiteral("sensitiveFieldsMasked"), summary.sensitiveFieldsMasked},
        {QStringLiteral("format"), summary.format}
    };
}

QVariantMap DeviceCenterController::exportNotifications(const QString &format,
                                                        bool securityOnly,
                                                        bool maskSensitive,
                                                        bool userConfirmed) const
{
    if (!m_notificationService) {
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("Servis hazır değil.")}};
    }
    if (!userConfirmed) {
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("Dışa aktarma için kullanıcı onayı gereklidir.")}};
    }
    NotificationExportFilter filter;
    filter.securityOnly = securityOnly;
    filter.includeSecurityEvents = securityOnly;
    filter.maskSensitiveFields = maskSensitive;
    const QString fmt = format.trimmed().toLower();
    const NotificationExportResult res = (fmt == QLatin1String("csv"))
        ? m_notificationService->exportCsv(filter)
        : m_notificationService->exportJson(filter);
    return QVariantMap{
        {QStringLiteral("ok"), res.ok},
        {QStringLiteral("content"), res.content},
        {QStringLiteral("error"), res.errorMessage},
        {QStringLiteral("recordCount"), res.summary.recordCount},
        {QStringLiteral("includesSecurityEvents"), res.summary.includesSecurityEvents},
        {QStringLiteral("hasSensitiveData"), res.summary.hasSensitiveData},
        {QStringLiteral("sensitiveFieldsMasked"), res.summary.sensitiveFieldsMasked},
        {QStringLiteral("format"), res.summary.format}
    };
}

bool DeviceCenterController::activateNotificationAction(int actionInt, const QString &targetDeviceId)
{
    if (actionInt < static_cast<int>(NotificationAction::None)
        || actionInt > static_cast<int>(NotificationAction::OpenNotifications)) {
        return false;
    }
    const auto action = static_cast<NotificationAction>(actionInt);
    if (action == NotificationAction::None) {
        return false;
    }

    // Validate device target if provided
    QString safeDeviceId;
    if (!targetDeviceId.trimmed().isEmpty() && m_registry) {
        if (m_registry->findByDeviceId(targetDeviceId.trimmed()).has_value()) {
            safeDeviceId = targetDeviceId.trimmed();
            setFocusedDeviceId(safeDeviceId);
        }
    }

    QString screen;
    switch (action) {
    case NotificationAction::OpenDevice: screen = QStringLiteral("device"); break;
    case NotificationAction::OpenTransfers: screen = QStringLiteral("transfers"); break;
    case NotificationAction::OpenApps: screen = QStringLiteral("apps"); break;
    case NotificationAction::OpenStorage: screen = QStringLiteral("storage"); break;
    case NotificationAction::OpenPerformance: screen = QStringLiteral("performance"); break;
    case NotificationAction::OpenSecurity: screen = QStringLiteral("security"); break;
    case NotificationAction::OpenNotifications: screen = QStringLiteral("notifications"); break;
    case NotificationAction::None: return false;
    }

    emit navigationRequested(screen, safeDeviceId);
    return true;
}

QVariantList DeviceCenterController::fileSharingTargets() const
{
    QVariantList out;
    if (!m_registry) return out;

    for (const auto &d : m_registry->devices()) {
        const bool isOnline = m_connectionManager
            && m_connectionManager->deviceConnectionState(d.deviceId) == ConnectionState::Connected;
        const bool isTrusted = (d.trustState == TrustState::Trusted);
        const bool hasPerm = PermissionPolicy::isGranted(d.permissions, Capability::FileTransfer);
        const bool adapterSupported = m_transferManager
            && (m_transferManager->transferAdapter(d.preferredTransport) != nullptr);

        QString reason;
        if (!adapterSupported) {
            reason = QStringLiteral("Bu platform/bağlantı türü için dosya aktarımı desteklenmiyor.");
        } else if (!isTrusted) {
            reason = QStringLiteral("Cihaz güvenilir (Trusted) değil.");
        } else if (!hasPerm) {
            reason = QStringLiteral("Dosya Aktarımı izni verilmemiş.");
        } else if (!isOnline) {
            reason = QStringLiteral("Cihaz çevrimdışı.");
        }

        const bool eligible = isOnline && isTrusted && hasPerm && adapterSupported;
        out.append(QVariantMap{
            {QStringLiteral("deviceId"), d.deviceId},
            {QStringLiteral("displayName"), d.displayName},
            {QStringLiteral("isOnline"), isOnline},
            {QStringLiteral("isTrusted"), isTrusted},
            {QStringLiteral("hasFileTransferPermission"), hasPerm},
            {QStringLiteral("adapterSupported"), adapterSupported},
            {QStringLiteral("eligible"), eligible},
            {QStringLiteral("ineligibleReason"), reason}
        });
    }
    return out;
}

QVariantMap DeviceCenterController::inspectLocalFile(const QString &localFilePath) const
{
    const QFileInfo fi(localFilePath.trimmed());
    const bool safePath = TransferManager::validateSafePath(localFilePath.trimmed(), false).isOk();
    const bool exists = safePath && fi.exists() && fi.isFile() && !fi.isSymLink();
    return QVariantMap{
        {QStringLiteral("valid"), exists},
        {QStringLiteral("fileName"), exists ? fi.fileName() : QString()},
        {QStringLiteral("sizeBytes"), exists ? fi.size() : qint64(-1)}
    };
}

QVariantList DeviceCenterController::enqueueMultiTargetFileTransfer(const QStringList &targetDeviceIds,
                                                                    const QString &localFilePath)
{
    QVariantList results;
    if (!m_registry || !m_transferManager) {
        return results;
    }

    QSet<QString> seenDeviceIds;
    for (const QString &rawId : targetDeviceIds) {
        const QString deviceId = rawId.trimmed();
        if (deviceId.isEmpty() || seenDeviceIds.contains(deviceId)) {
            continue; // Prevent duplicate physical device targets
        }
        seenDeviceIds.insert(deviceId);

        const auto recOpt = m_registry->findByDeviceId(deviceId);
        if (!recOpt.has_value()) {
            results.append(QVariantMap{
                {QStringLiteral("deviceId"), deviceId},
                {QStringLiteral("displayName"), deviceId},
                {QStringLiteral("status"), QStringLiteral("failed")},
                {QStringLiteral("supported"), true},
                {QStringLiteral("transferId"), QString()},
                {QStringLiteral("error"), QStringLiteral("Cihaz kaydı bulunamadı.")}
            });
            continue;
        }

        const DeviceRecord &rec = recOpt.value();
        if (m_transferManager->transferAdapter(rec.preferredTransport) == nullptr) {
            results.append(QVariantMap{
                {QStringLiteral("deviceId"), deviceId},
                {QStringLiteral("displayName"), rec.displayName},
                {QStringLiteral("status"), QStringLiteral("unsupported")},
                {QStringLiteral("supported"), false},
                {QStringLiteral("transferId"), QString()},
                {QStringLiteral("error"), QStringLiteral("Bu platform/bağlantı türü için dosya aktarımı desteklenmiyor.")}
            });
            continue;
        }

        QString assignedTransferId;
        const DeviceError err = m_transferManager->enqueueFileTransfer(
            deviceId, localFilePath, QString(), false, false, &assignedTransferId);

        if (err.isOk()) {
            results.append(QVariantMap{
                {QStringLiteral("deviceId"), deviceId},
                {QStringLiteral("displayName"), rec.displayName},
                {QStringLiteral("status"), QStringLiteral("queued")},
                {QStringLiteral("supported"), true},
                {QStringLiteral("transferId"), assignedTransferId},
                {QStringLiteral("error"), QString()}
            });
        } else {
            results.append(QVariantMap{
                {QStringLiteral("deviceId"), deviceId},
                {QStringLiteral("displayName"), rec.displayName},
                {QStringLiteral("status"), QStringLiteral("failed")},
                {QStringLiteral("supported"), true},
                {QStringLiteral("transferId"), QString()},
                {QStringLiteral("error"), err.message}
            });
        }
    }

    emit transfersChanged();
    return results;
}

bool DeviceCenterController::clipboardSyncEnabled() const
{
    return m_clipboardSyncManager && m_clipboardSyncManager->isEnabled();
}

void DeviceCenterController::setClipboardSyncEnabled(bool enabled)
{
    if (m_clipboardSyncManager) {
        m_clipboardSyncManager->setEnabled(enabled);
    }
}

bool DeviceCenterController::clipboardHasConflict() const
{
    return m_clipboardSyncManager && m_clipboardSyncManager->hasConflict();
}

QString DeviceCenterController::clipboardStatusMessage() const
{
    return m_clipboardSyncManager ? m_clipboardSyncManager->lastStatusMessage() : QString();
}

QString DeviceCenterController::clipboardLastSyncTime() const
{
    if (!m_clipboardSyncManager || !m_clipboardSyncManager->lastSyncTimestampUtc().isValid()) {
        return {};
    }
    return m_clipboardSyncManager->lastSyncTimestampUtc().toLocalTime().toString(QStringLiteral("HH:mm:ss"));
}

int DeviceCenterController::clipboardSuppressedLoops() const
{
    return m_clipboardSyncManager ? m_clipboardSyncManager->suppressedLoopCount() : 0;
}

QVariantList DeviceCenterController::clipboardTargetStatuses() const
{
    return m_clipboardSyncManager ? m_clipboardSyncManager->targetDeviceStatuses() : QVariantList{};
}

void DeviceCenterController::setClipboardTargetEnabled(const QString &deviceId, bool enabled)
{
    if (m_clipboardSyncManager) {
        m_clipboardSyncManager->setTargetDeviceEnabled(deviceId, enabled);
    }
}

bool DeviceCenterController::resolveClipboardConflictKeepLocal()
{
    return m_clipboardSyncManager && m_clipboardSyncManager->resolveConflictKeepLocal();
}

bool DeviceCenterController::resolveClipboardConflictApplyRemote()
{
    return m_clipboardSyncManager && m_clipboardSyncManager->resolveConflictApplyRemote();
}

void DeviceCenterController::stopClipboardSync()
{
    if (m_clipboardSyncManager) {
        m_clipboardSyncManager->setEnabled(false);
    }
}

QVariantList DeviceCenterController::securityDeviceSummaries() const
{
    return m_securityAuditService ? m_securityAuditService->securityDeviceSummaries() : QVariantList{};
}

QVariantMap DeviceCenterController::setDevicePermissionConfirmed(const QString &deviceId,
                                                                 const QString &capabilityName,
                                                                 bool grant,
                                                                 bool userConfirmed)
{
    if (!m_securityAuditService) {
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("Güvenlik servisi hazır değil.")}};
    }
    Capability cap = Capability::Notifications;
    if (!parseCapability(capabilityName, &cap)) {
        const QString msg = QStringLiteral("Desteklenmeyen izin türü: %1").arg(capabilityName);
        setLastError(msg);
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), msg}};
    }
    const SecurityAuditResult res = m_securityAuditService->setPermissionWithAudit(
        deviceId, cap, grant, userConfirmed);
    if (!res.ok) {
        setLastError(res.errorMessage);
    } else {
        if (!res.noOp) {
            syncAgentPeerCapabilities(deviceId);
        }
        if (!res.auditWarning.isEmpty()) {
            setLastError(res.auditWarning);
        }
    }
    return res.toVariantMap();
}

QVariantMap DeviceCenterController::revokeDeviceTrustConfirmed(const QString &deviceId,
                                                               bool userConfirmed)
{
    if (!m_securityAuditService) {
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("Güvenlik servisi hazır değil.")}};
    }
    const SecurityAuditResult res = m_securityAuditService->revokeTrustWithAudit(deviceId, userConfirmed);
    if (!res.ok) {
        setLastError(res.errorMessage);
    } else {
        if (!res.noOp) {
            syncAgentPeerCapabilities(deviceId);
        }
        if (!res.auditWarning.isEmpty()) {
            setLastError(res.auditWarning);
        }
    }
    return res.toVariantMap();
}

QVariantMap DeviceCenterController::clearActivityHistoryConfirmed(bool userConfirmed)
{
    if (!userConfirmed) {
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("İşlem geçmişini temizlemek için kullanıcı onayı gereklidir.")}};
    }
    if (!m_activityHistoryService) {
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("Geçmiş servisi hazır değil.")}};
    }
    QString err;
    const bool ok = m_activityHistoryService->clearHistory(&err);
    if (!ok) {
        setLastError(err);
    }
    return QVariantMap{{QStringLiteral("ok"), ok}, {QStringLiteral("error"), err}};
}

QVariantMap DeviceCenterController::exportActivityHistoryConfirmed(const QString &format,
                                                                   const QString &outputPath,
                                                                   bool useCurrentFilters,
                                                                   bool userConfirmed) const
{
    if (!userConfirmed) {
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("Dışa aktarma için kullanıcı onayı gereklidir.")}};
    }
    if (!m_activityHistoryService || !m_activityHistoryModel) {
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("Geçmiş servisi hazır değil.")}};
    }
    const QString path = outputPath.trimmed();
    if (path.isEmpty() || !TransferManager::validateSafePath(path, false).isOk()) {
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("Geçerli ve güvenli bir hedef dosya yolu belirtin.")}};
    }

    const ActivityQueryFilter filter = useCurrentFilters
        ? m_activityHistoryModel->currentFilter()
        : ActivityQueryFilter{};
    const QString fmt = format.trimmed().toLower();
    const ActivityExportResult exp = (fmt == QLatin1String("csv"))
        ? m_activityHistoryService->exportCsv(filter)
        : m_activityHistoryService->exportJson(filter);

    if (!exp.ok) {
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), exp.errorMessage}};
    }

    QSaveFile file(path);
    const QByteArray bytes = exp.content.toUtf8();
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("Dosya yazılamadı: %1").arg(file.errorString())}};
    }

    return QVariantMap{
        {QStringLiteral("ok"), true},
        {QStringLiteral("recordCount"), exp.recordCount},
        {QStringLiteral("format"), exp.format},
        {QStringLiteral("path"), path},
        {QStringLiteral("error"), QString()}
    };
}

QVariantMap DeviceCenterController::appSettings() const
{
    return m_settingsService ? m_settingsService->toVariantMap() : QVariantMap{};
}

QVariantMap DeviceCenterController::updateGeneralSettings(const QString &defaultWorkspaceTab,
                                                          const QString &historyDefaultViewMode,
                                                          bool rememberWindowSize)
{
    if (!m_settingsService) return QVariantMap{{QStringLiteral("ok"), false}};
    GeneralSettings next;
    next.defaultWorkspaceTab = defaultWorkspaceTab.trimmed();
    next.historyDefaultViewMode = historyDefaultViewMode.trimmed();
    next.rememberWindowSize = rememberWindowSize;
    QString err;
    const bool ok = m_settingsService->updateGeneral(next, &err);
    if (!ok) setLastError(err);
    return QVariantMap{{QStringLiteral("ok"), ok}, {QStringLiteral("error"), err}};
}

QVariantMap DeviceCenterController::updateTransferSettings(const QString &defaultDownloadDir,
                                                           bool alwaysConfirmOverwrite,
                                                           bool showTransferWindowOnEnqueue)
{
    if (!m_settingsService) return QVariantMap{{QStringLiteral("ok"), false}};
    TransferSettings next;
    next.defaultDownloadDir = defaultDownloadDir.trimmed();
    next.alwaysConfirmOverwrite = alwaysConfirmOverwrite;
    next.showTransferWindowOnEnqueue = showTransferWindowOnEnqueue;
    QString err;
    const bool ok = m_settingsService->updateTransfer(next, &err);
    if (!ok) setLastError(err);
    return QVariantMap{{QStringLiteral("ok"), ok}, {QStringLiteral("error"), err}};
}

QVariantMap DeviceCenterController::updatePerformanceSettings(double cpuHigh, double ramHigh, int batteryLow,
                                                              double batteryTempHigh, double storageHigh,
                                                              int monitoringIntervalSeconds)
{
    if (!m_settingsService) return QVariantMap{{QStringLiteral("ok"), false}};
    PerformanceSettings next;
    next.cpuHighPercent = cpuHigh;
    next.ramHighPercent = ramHigh;
    next.batteryLowPercent = batteryLow;
    next.batteryTempHighC = batteryTempHigh;
    next.storageHighPercent = storageHigh;
    next.monitoringIntervalSeconds = monitoringIntervalSeconds;
    QString err;
    const bool ok = m_settingsService->updatePerformance(next, &err);
    if (!ok) setLastError(err);
    else emit performanceChanged(m_perfMonitoredDeviceId);
    return QVariantMap{{QStringLiteral("ok"), ok}, {QStringLiteral("error"), err}};
}

QVariantMap DeviceCenterController::updateAdvancedSettings(bool diagnosticsLoggingEnabled)
{
    if (!m_settingsService) return QVariantMap{{QStringLiteral("ok"), false}};
    AdvancedSettings next;
    next.diagnosticsLoggingEnabled = diagnosticsLoggingEnabled;
    QString err;
    const bool ok = m_settingsService->updateAdvanced(next, &err);
    if (!ok) setLastError(err);
    return QVariantMap{{QStringLiteral("ok"), ok}, {QStringLiteral("error"), err}};
}

QVariantMap DeviceCenterController::resetAppSettingsConfirmed(bool userConfirmed)
{
    if (!m_settingsService) return QVariantMap{{QStringLiteral("ok"), false}};
    QString err;
    const bool ok = m_settingsService->resetToDefaults(userConfirmed, &err);
    if (!ok) setLastError(err);
    return QVariantMap{{QStringLiteral("ok"), ok}, {QStringLiteral("error"), err}};
}

QVariantMap DeviceCenterController::registerDiscoveredKdeConnectDeviceConfirmed(const QString &transportDeviceId,
                                                                                const QString &displayName,
                                                                                const QString &endpointLabel,
                                                                                const QString &existingDeviceId,
                                                                                bool userConfirmed)
{
    if (!userConfirmed) {
        return QVariantMap{
            {QStringLiteral("ok"), false},
            {QStringLiteral("error"), QStringLiteral("Cihaz bağlama işlemi için açık kullanıcı onayı gereklidir.")}
        };
    }
    if (!m_registry || !m_connectionManager) {
        return QVariantMap{
            {QStringLiteral("ok"), false},
            {QStringLiteral("error"), QStringLiteral("Cihaz kaydı veya bağlantı yöneticisi hazır değil.")}
        };
    }

    const QString tid = transportDeviceId.trimmed();
    if (tid.isEmpty()) {
        return QVariantMap{
            {QStringLiteral("ok"), false},
            {QStringLiteral("error"), QStringLiteral("Geçersiz KDE Connect uç nokta kimliği.")}
        };
    }

    DiscoveredEndpoint ep;
    ep.transport = TransportType::KdeConnect;
    ep.transportDeviceId = tid;
    ep.displayName = displayName.trimmed().isEmpty() ? tid : displayName.trimmed();
    ep.endpointLabel = endpointLabel.trimmed();
    ep.state = DiscoveredDeviceState::Online;

    // 1. If linking to an existing physical device, preserve its deviceId & NEVER upgrade TrustState.
    const QString targetId = existingDeviceId.trimmed();
    if (!targetId.isEmpty()) {
        const DeviceError err = m_connectionManager->linkDiscoveredEndpoint(targetId, ep, true);
        if (!err.isOk()) {
            setLastError(err.message);
            return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), err.message}};
        }
        m_deviceModel->refresh();
        emit stateChanged();
        m_connectionManager->discoverTransport(TransportType::KdeConnect);
        return QVariantMap{{QStringLiteral("ok"), true}, {QStringLiteral("deviceId"), targetId}, {QStringLiteral("error"), QString()}};
    }

    // 2. Prevent duplicate physical device for the same KDE Connect transportDeviceId
    for (const DeviceRecord &existing : m_registry->devices()) {
        for (const DeviceConnectionInfo &ci : existing.connections) {
            if (ci.transport == TransportType::KdeConnect && ci.transportDeviceId == tid) {
                m_connectionManager->discoverTransport(TransportType::KdeConnect);
                return QVariantMap{
                    {QStringLiteral("ok"), true},
                    {QStringLiteral("deviceId"), existing.deviceId},
                    {QStringLiteral("alreadyRegistered"), true},
                    {QStringLiteral("error"), QString()}
                };
            }
        }
    }

    // 3. Create new physical DeviceRecord with UserConfirmed linkEvidence and TrustState::Untrusted (NEVER Trusted!)
    DeviceRecord rec;
    rec.displayName = ep.displayName;
    rec.type = DeviceType::Phone;
    rec.trustState = TrustState::Untrusted;
    rec.preferredTransport = TransportType::KdeConnect;
    DeviceConnectionInfo ci;
    ci.transport = TransportType::KdeConnect;
    ci.transportDeviceId = tid;
    ci.endpointLabel = ep.endpointLabel;
    ci.linkEvidence.tier = IdentityEvidenceTier::UserConfirmed;
    ci.linkEvidence.kind = QStringLiteral("kdeconnect_user_confirmed");
    ci.linkEvidence.value = tid;
    rec.connections.append(ci);

    QString assignedId;
    const DeviceError addErr = m_registry->addDevice(rec, &assignedId);
    if (!addErr.isOk()) {
        setLastError(addErr.message);
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), addErr.message}};
    }

    m_deviceModel->refresh();
    emit stateChanged();
    m_connectionManager->discoverTransport(TransportType::KdeConnect);
    return QVariantMap{
        {QStringLiteral("ok"), true},
        {QStringLiteral("deviceId"), assignedId},
        {QStringLiteral("alreadyRegistered"), false},
        {QStringLiteral("error"), QString()}
    };
}

QVariantMap DeviceCenterController::linkExistingKdeConnectToDevice(const QString &sourceDeviceId,
                                                                   const QString &targetDeviceId,
                                                                   bool updateDisplayName,
                                                                   bool userConfirmed)
{
    if (!userConfirmed) {
        return QVariantMap{
            {QStringLiteral("ok"), false},
            {QStringLiteral("error"), QStringLiteral("Cihaz birleştirme işlemi için açık kullanıcı onayı gereklidir.")}
        };
    }
    if (!m_registry || !m_connectionManager) {
        return QVariantMap{
            {QStringLiteral("ok"), false},
            {QStringLiteral("error"), QStringLiteral("Cihaz kaydı veya bağlantı yöneticisi hazır değil.")}
        };
    }
    const QString srcId = sourceDeviceId.trimmed();
    const QString dstId = targetDeviceId.trimmed();
    if (m_connectionManager->hasActiveTransfer(srcId)) {
        const QString msg = QStringLiteral("Kaynak cihazda aktif dosya aktarımı varken birleştirme yapılamaz.");
        setLastError(msg);
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), msg}};
    }

    bool sourceRemoved = false;
    const DeviceError err = m_registry->reassignKdeConnectTransport(srcId, dstId, updateDisplayName, &sourceRemoved);
    if (!err.isOk()) {
        setLastError(err.message);
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), err.message}};
    }

    m_connectionManager->migrateTransportStatus(srcId, dstId, TransportType::KdeConnect);
    if (m_focusedDeviceId == srcId) {
        m_focusedDeviceId = dstId;
    }
    if (m_perfMonitoredDeviceId == srcId) {
        m_perfMonitoredDeviceId = dstId;
    }
    m_telemetry.remove(srcId);
    if (m_deviceModel) {
        m_deviceModel->replaceSelectionId(srcId, dstId);
        m_deviceModel->refresh();
    }
    clearError();
    emit stateChanged();
    m_connectionManager->discoverTransport(TransportType::KdeConnect);
    return QVariantMap{
        {QStringLiteral("ok"), true},
        {QStringLiteral("deviceId"), dstId},
        {QStringLiteral("sourceRemoved"), sourceRemoved},
        {QStringLiteral("error"), QString()}
    };
}

QVariantList DeviceCenterController::mergeableKdeConnectSources() const
{
    QVariantList out;
    if (!m_registry) {
        return out;
    }
    for (const DeviceRecord &rec : m_registry->devices()) {
        bool hasKde = false;
        for (const DeviceConnectionInfo &ci : rec.connections) {
            if (ci.transport == TransportType::KdeConnect) {
                hasKde = true;
                break;
            }
        }
        if (hasKde && rec.trustState == TrustState::Untrusted) {
            out.append(QVariantMap{
                {QStringLiteral("deviceId"), rec.deviceId},
                {QStringLiteral("displayName"), rec.displayName}
            });
        }
    }
    return out;
}

QVariantList DeviceCenterController::trustedAgentMergeTargets() const
{
    QVariantList out;
    if (!m_registry) {
        return out;
    }
    for (const DeviceRecord &rec : m_registry->devices()) {
        if (rec.trustState != TrustState::Trusted) {
            continue;
        }
        bool hasKde = false;
        for (const DeviceConnectionInfo &ci : rec.connections) {
            if (ci.transport == TransportType::KdeConnect) {
                hasKde = true;
                break;
            }
        }
        if (!hasKde) {
            out.append(QVariantMap{
                {QStringLiteral("deviceId"), rec.deviceId},
                {QStringLiteral("displayName"), rec.displayName}
            });
        }
    }
    return out;
}

bool DeviceCenterController::unlinkKdeConnectTransport(const QString &deviceId)
{
    if (!m_registry || !m_connectionManager) {
        return false;
    }
    const QString id = deviceId.trimmed();
    const DeviceError err = m_registry->unlinkTransport(id, TransportType::KdeConnect);
    if (!err.isOk()) {
        setLastError(err.message);
        return false;
    }
    if (m_deviceModel) {
        m_deviceModel->refresh();
    }
    clearError();
    emit stateChanged();
    m_connectionManager->discoverTransport(TransportType::KdeConnect);
    return true;
}

bool DeviceCenterController::qrCodeAvailable() const
{
    return QrCodeImageProvider::isBackendAvailable();
}

QString DeviceCenterController::qrCodeImageSource(const QString &payload) const
{
    const QString trimmed = payload.trimmed();
    if (!qrCodeAvailable() || trimmed.isEmpty() || trimmed.size() > 2048) {
        return QString();
    }
    return QStringLiteral("image://qr/") + QString::fromUtf8(QUrl::toPercentEncoding(trimmed));
}

void DeviceCenterController::refreshRegisteredKdeConnectOnStartup()
{
    if (!m_registry || !m_connectionManager) {
        return;
    }
    for (const DeviceRecord &rec : m_registry->devices()) {
        for (const DeviceConnectionInfo &ci : rec.connections) {
            if (ci.transport == TransportType::KdeConnect && ci.enabled) {
                m_connectionManager->discoverTransport(TransportType::KdeConnect);
                return;
            }
        }
    }
}

QVariantMap DeviceCenterController::requestRemoteControl(const QString &deviceId,
                                                         const QString &actionName,
                                                         const QVariantMap &params)
{
    if (!m_remoteControlService) {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("error"), QStringLiteral("Uzaktan kontrol servisi hazır değil.")}};
    }
    const DeviceError err = m_remoteControlService->sendAction(deviceId, actionName, params);
    if (!err.isOk()) {
        setLastError(err.message);
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), err.message}};
    }
    clearError();
    return {{QStringLiteral("ok"), true}};
}

QVariantMap DeviceCenterController::remoteControlStateForDevice(const QString &deviceId) const
{
    return m_remoteControlService ? m_remoteControlService->lastStateForDevice(deviceId) : QVariantMap{};
}

QVariantMap DeviceCenterController::coexistencePlanForDevice(const QString &deviceId) const
{
    if (!m_registry) {
        return {};
    }
    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value()) {
        return {};
    }
    QString clientDeviceId;
    for (const IdentityEvidence &ev : recOpt->identityEvidences) {
        if (ev.tier == IdentityEvidenceTier::TrustedUnique
            && ev.kind == QStringLiteral("agent_client_device_id")
            && !ev.value.trimmed().isEmpty()) {
            clientDeviceId = ev.value.trimmed().toLower();
            break;
        }
    }
    const bool agentConnected = m_agentWireDispatcher && !clientDeviceId.isEmpty()
        && m_agentWireDispatcher->hasAuthenticatedSessionForClient(clientDeviceId);
    const bool kdeConnected = m_connectionManager
        && m_connectionManager->transportStatus(deviceId, TransportType::KdeConnect).state == ConnectionState::Connected;
    const bool adbConnected = m_connectionManager
        && m_connectionManager->transportStatus(deviceId, TransportType::Adb).state == ConnectionState::Connected;
    const bool kdeDaemon = KdeConnectCoexistenceCoordinator::isKdeConnectDaemonRegisteredOnSessionBus();
    QVariantMap summary = KdeConnectCoexistenceCoordinator::buildDeviceCoexistenceSummary(
        *recOpt, agentConnected, kdeConnected, adbConnected, kdeDaemon);
    if (m_coexistenceCoordinator) {
        summary.insert(QStringLiteral("suppressedDuplicates"),
                       static_cast<qint64>(m_coexistenceCoordinator->suppressedDuplicateCount(deviceId)));
    }
    return summary;
}

bool DeviceCenterController::autostartEnabled() const
{
    return AutostartManager().isEnabled();
}

QVariantMap DeviceCenterController::setAutostartEnabled(bool enabled)
{
    QString err;
    const bool ok = AutostartManager().setEnabled(enabled, &err);
    if (!ok) {
        setLastError(err);
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), err}};
    }
    clearError();
    emit appSettingsChanged();
    return {{QStringLiteral("ok"), true}, {QStringLiteral("enabled"), enabled}};
}

QVariantMap DeviceCenterController::inspectAgentReleaseApk(const QString &apkPath,
                                                           const QString &expectedSha256Hex,
                                                           int installedVersionCode,
                                                           int candidateVersionCode) const
{
    return AgentApkDistributionManager::inspectAndVerifyReleaseApk(
               apkPath, expectedSha256Hex, installedVersionCode, candidateVersionCode)
        .toVariantMap();
}

} // namespace zethropol::devicecenter
