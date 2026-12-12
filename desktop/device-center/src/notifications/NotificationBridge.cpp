#include "notifications/NotificationBridge.h"

namespace zethropol::devicecenter {

NotificationBridge::NotificationBridge(NotificationService *service,
                                       ConnectionManager *connectionManager,
                                       PairingManager *pairingManager,
                                       TransferManager *transferManager,
                                       AppManager *appManager,
                                       StorageManager *storageManager,
                                       PerformanceManager *performanceManager,
                                       QObject *parent)
    : QObject(parent)
    , m_service(service)
    , m_connectionManager(connectionManager)
    , m_pairingManager(pairingManager)
    , m_transferManager(transferManager)
    , m_appManager(appManager)
    , m_storageManager(storageManager)
    , m_performanceManager(performanceManager)
{
    if (m_connectionManager) {
        connect(m_connectionManager, &ConnectionManager::connectionStatusChanged,
                this, &NotificationBridge::onConnectionStatusChanged);
        connect(m_connectionManager, &ConnectionManager::activeTransferConnectionLost,
                this, &NotificationBridge::onActiveTransferConnectionLost);
    }
    if (m_pairingManager) {
        connect(m_pairingManager, &PairingManager::sessionUpdated,
                this, &NotificationBridge::onPairingSessionUpdated);
        connect(m_pairingManager, &PairingManager::pairingFailed,
                this, &NotificationBridge::onPairingFailed);
    }
    if (m_transferManager) {
        connect(m_transferManager, &TransferManager::transfersChanged,
                this, &NotificationBridge::onTransfersChanged);
        connect(m_transferManager, &TransferManager::transferCompleted,
                this, &NotificationBridge::onTransferCompleted);
        connect(m_transferManager, &TransferManager::transferFailed,
                this, &NotificationBridge::onTransferFailed);
    }
    if (m_appManager) {
        connect(m_appManager, &AppManager::operationCompleted,
                this, &NotificationBridge::onAppOperationCompleted);
    }
    if (m_storageManager) {
        connect(m_storageManager, &StorageManager::summaryUpdated,
                this, &NotificationBridge::onStorageSummaryUpdated);
        connect(m_storageManager, &StorageManager::storageError,
                this, &NotificationBridge::onStorageError);
    }
    if (m_performanceManager) {
        connect(m_performanceManager, &PerformanceManager::sampleUpdated,
                this, &NotificationBridge::onPerformanceSampleUpdated);
        connect(m_performanceManager, &PerformanceManager::performanceError,
                this, &NotificationBridge::onPerformanceError);
    }
}

void NotificationBridge::notifyTrustRevoked(const QString &deviceId)
{
    if (!m_service) return;
    NotificationEvent ev;
    ev.sourceModule = QStringLiteral("PairingManager");
    ev.deviceId = deviceId;
    ev.category = NotificationCategory::Security;
    ev.severity = NotificationSeverity::Warning;
    ev.privacyClass = NotificationPrivacyClass::SecuritySensitive;
    ev.title = QStringLiteral("Cihaz güveni iptal edildi");
    ev.description = QStringLiteral("Cihazın güven durumu iptal edildi ve eşleştirme kanıtı temizlendi.");
    ev.relatedAction = NotificationAction::OpenSecurity;
    ev.actionTarget = deviceId;
    m_service->publish(ev);
}

void NotificationBridge::notifyUnauthorizedTransferBlocked(const QString &deviceId, const QString &reason)
{
    if (!m_service) return;
    NotificationEvent ev;
    ev.sourceModule = QStringLiteral("TransferManager");
    ev.deviceId = deviceId;
    ev.category = NotificationCategory::Security;
    ev.severity = NotificationSeverity::Warning;
    ev.privacyClass = NotificationPrivacyClass::SecuritySensitive;
    ev.title = QStringLiteral("Güvensiz veya yetkisiz aktarım engellendi");
    ev.description = sanitizeSecuritySensitiveText(reason);
    ev.relatedAction = NotificationAction::OpenTransfers;
    ev.actionTarget = deviceId;
    m_service->publish(ev);
}

void NotificationBridge::onConnectionStatusChanged(const QString &deviceId,
                                                   TransportType transport,
                                                   ConnectionState newState)
{
    if (!m_service || deviceId.isEmpty()) return;

    const QString key = QStringLiteral("%1|%2").arg(deviceId, QString::number(static_cast<int>(transport)));
    const bool hadPrev = m_lastConnState.contains(key);
    const ConnectionState prev = m_lastConnState.value(key, ConnectionState::Disconnected);
    if (hadPrev && prev == newState) {
        return; // Deduplicate identical state
    }
    m_lastConnState.insert(key, newState);

    NotificationEvent ev;
    ev.sourceModule = QStringLiteral("ConnectionManager");
    ev.deviceId = deviceId;
    ev.relatedAction = NotificationAction::OpenDevice;
    ev.actionTarget = deviceId;

    if (newState == ConnectionState::Connected) {
        ev.category = NotificationCategory::DeviceNotifications;
        ev.severity = NotificationSeverity::Information;
        ev.groupingKey = QStringLiteral("conn_connected");
        ev.title = QStringLiteral("Cihaz bağlandı");
        ev.description = QStringLiteral("Cihaz aktif aktarım yolu üzerinden bağlandı.");
        m_service->publish(ev);
    } else if (newState == ConnectionState::Disconnected && hadPrev
               && (prev == ConnectionState::Connected || prev == ConnectionState::Reconnecting)) {
        ev.category = NotificationCategory::DeviceNotifications;
        ev.severity = NotificationSeverity::Warning;
        ev.groupingKey = QStringLiteral("conn_disconnected");
        ev.title = QStringLiteral("Cihaz bağlantısı koptu");
        ev.description = QStringLiteral("Cihaz ile aktif bağlantı kesildi.");
        m_service->publish(ev);
    } else if (newState == ConnectionState::Error || newState == ConnectionState::Unavailable) {
        ev.category = NotificationCategory::DeviceNotifications;
        ev.severity = NotificationSeverity::Warning;
        ev.groupingKey = QStringLiteral("conn_failed");
        ev.title = QStringLiteral("Yeniden bağlantı başarısız");
        ev.description = QStringLiteral("Cihaza yeniden bağlanılamadı.");
        m_service->publish(ev);
    } else if (newState == ConnectionState::AuthenticationRequired
               || newState == ConnectionState::Unauthorized) {
        ev.category = NotificationCategory::Security;
        ev.severity = NotificationSeverity::Warning;
        ev.privacyClass = NotificationPrivacyClass::SecuritySensitive;
        ev.title = QStringLiteral("Cihaz kimlik doğrulaması gerekli");
        ev.description = QStringLiteral("Bağlantı için cihaz üzerinde güven/doğrulama onayı gerekiyor.");
        ev.relatedAction = NotificationAction::OpenSecurity;
        m_service->publish(ev);
    }
}

void NotificationBridge::onActiveTransferConnectionLost(const QString &deviceId,
                                                        TransportType /*transport*/,
                                                        const ConnectionError &error)
{
    if (!m_service || deviceId.isEmpty()) return;
    NotificationEvent ev;
    ev.sourceModule = QStringLiteral("ConnectionManager");
    ev.deviceId = deviceId;
    ev.category = NotificationCategory::FileTransfer;
    ev.severity = NotificationSeverity::Warning;
    ev.privacyClass = NotificationPrivacyClass::SensitiveFilename;
    ev.groupingKey = QStringLiteral("transfer_conn_lost");
    ev.title = QStringLiteral("Aktarım sırasında bağlantı koptu");
    ev.description = sanitizeSecuritySensitiveText(error.userMessage);
    ev.relatedAction = NotificationAction::OpenTransfers;
    ev.actionTarget = deviceId;
    m_service->publish(ev);
}

void NotificationBridge::onPairingSessionUpdated(const QString &sessionId)
{
    if (!m_service || !m_pairingManager) return;
    const auto opt = m_pairingManager->session(sessionId);
    if (!opt.has_value()) return;
    const PairingSession &s = opt.value();

    if (!m_seenPairingSessions.contains(sessionId) && !s.completed && !s.cancelled) {
        m_seenPairingSessions.insert(sessionId);
        NotificationEvent ev;
        ev.sourceModule = QStringLiteral("PairingManager");
        ev.deviceId = s.targetDeviceId;
        ev.category = NotificationCategory::Security;
        ev.severity = NotificationSeverity::Warning;
        ev.privacyClass = NotificationPrivacyClass::SecuritySensitive;
        ev.title = QStringLiteral("Yeni eşleştirme isteği");
        ev.description = QStringLiteral("%1 için güvenli eşleştirme oturumu başlatıldı.")
                             .arg(s.peerDisplayName.isEmpty() ? QStringLiteral("Cihaz") : s.peerDisplayName);
        ev.relatedAction = NotificationAction::OpenSecurity;
        ev.actionTarget = s.targetDeviceId;
        m_service->publish(ev);
    }

    if (s.mutualAuthVerified && !s.sasConfirmed && !s.sasCode.isEmpty()
        && !m_notifiedSasSessions.contains(sessionId)) {
        m_notifiedSasSessions.insert(sessionId);
        NotificationEvent ev;
        ev.sourceModule = QStringLiteral("PairingManager");
        ev.deviceId = s.targetDeviceId;
        ev.category = NotificationCategory::Security;
        ev.severity = NotificationSeverity::Warning;
        ev.privacyClass = NotificationPrivacyClass::SecuritySensitive;
        ev.title = QStringLiteral("SAS doğrulaması gerekli");
        ev.description = QStringLiteral("Eşleştirmeyi tamamlamak için her iki cihazdaki 6 haneli doğrulama kodunu karşılaştırın.");
        ev.relatedAction = NotificationAction::OpenSecurity;
        ev.actionTarget = s.targetDeviceId;
        m_service->publish(ev);
    }
}

void NotificationBridge::onPairingFailed(const QString &sessionId, const QString &reason)
{
    if (!m_service) return;
    QString deviceId;
    if (m_pairingManager) {
        if (const auto opt = m_pairingManager->session(sessionId); opt.has_value()) {
            deviceId = opt->targetDeviceId;
        }
    }

    const QString lower = reason.toLower();
    const bool isIdentityMismatch = lower.contains(QStringLiteral("mismatch"))
        || lower.contains(QStringLiteral("conflict"))
        || lower.contains(QStringLiteral("identity"))
        || lower.contains(QStringLiteral("uyuşmaz"))
        || lower.contains(QStringLiteral("mitm"));

    NotificationEvent ev;
    ev.sourceModule = QStringLiteral("PairingManager");
    ev.deviceId = deviceId;
    ev.category = NotificationCategory::Security;
    ev.severity = isIdentityMismatch ? NotificationSeverity::Critical : NotificationSeverity::Warning;
    ev.privacyClass = NotificationPrivacyClass::SecuritySensitive;
    ev.title = isIdentityMismatch
        ? QStringLiteral("Kimlik uyuşmazlığı tespit edildi")
        : QStringLiteral("Eşleştirme başarısız");
    ev.description = sanitizeSecuritySensitiveText(reason);
    ev.relatedAction = NotificationAction::OpenSecurity;
    ev.actionTarget = deviceId;
    m_service->publish(ev);
}

void NotificationBridge::onTransfersChanged()
{
    if (!m_service || !m_transferManager) return;
    for (const auto &t : m_transferManager->allTransfers()) {
        if (t.state == TransferState::Transferring && !m_startedTransfers.contains(t.transferId)) {
            m_startedTransfers.insert(t.transferId);
            NotificationEvent ev;
            ev.sourceModule = QStringLiteral("TransferManager");
            ev.deviceId = t.targetDeviceId;
            ev.category = NotificationCategory::FileTransfer;
            ev.severity = NotificationSeverity::Information;
            ev.privacyClass = NotificationPrivacyClass::SensitiveFilename;
            ev.groupingKey = QStringLiteral("transfer_started");
            ev.title = QStringLiteral("Dosya aktarımı başladı");
            ev.description = t.localFilePath;
            ev.relatedAction = NotificationAction::OpenTransfers;
            ev.actionTarget = t.targetDeviceId;
            m_service->publish(ev);
        } else if (t.state == TransferState::Cancelled && !m_finishedTransfers.contains(t.transferId)) {
            m_finishedTransfers.insert(t.transferId);
            NotificationEvent ev;
            ev.sourceModule = QStringLiteral("TransferManager");
            ev.deviceId = t.targetDeviceId;
            ev.category = NotificationCategory::FileTransfer;
            ev.severity = NotificationSeverity::Information;
            ev.privacyClass = NotificationPrivacyClass::SensitiveFilename;
            ev.groupingKey = QStringLiteral("transfer_cancelled");
            ev.title = QStringLiteral("Dosya aktarımı iptal edildi");
            ev.description = t.localFilePath;
            ev.relatedAction = NotificationAction::OpenTransfers;
            ev.actionTarget = t.targetDeviceId;
            m_service->publish(ev);
        }
    }
}

void NotificationBridge::onTransferCompleted(const QString &transferId)
{
    if (!m_service || !m_transferManager || m_finishedTransfers.contains(transferId)) return;
    m_finishedTransfers.insert(transferId);

    const auto opt = m_transferManager->findTransfer(transferId);
    NotificationEvent ev;
    ev.sourceModule = QStringLiteral("TransferManager");
    ev.deviceId = opt.has_value() ? opt->targetDeviceId : QString();
    ev.category = NotificationCategory::FileTransfer;
    ev.severity = NotificationSeverity::Information;
    ev.privacyClass = NotificationPrivacyClass::SensitiveFilename;
    ev.groupingKey = QStringLiteral("transfer_completed");
    ev.title = QStringLiteral("Dosya aktarımı tamamlandı");
    ev.description = opt.has_value() ? opt->localFilePath : QString();
    ev.relatedAction = NotificationAction::OpenTransfers;
    ev.actionTarget = ev.deviceId;
    m_service->publish(ev);
}

void NotificationBridge::onTransferFailed(const QString &transferId, const QString &reason)
{
    if (!m_service || !m_transferManager || m_finishedTransfers.contains(transferId)) return;
    m_finishedTransfers.insert(transferId);

    const auto opt = m_transferManager->findTransfer(transferId);
    const QString lower = reason.toLower();
    const bool isSecurityBlock = lower.contains(QStringLiteral("traversal"))
        || lower.contains(QStringLiteral("untrusted"))
        || lower.contains(QStringLiteral("unauthorized"))
        || lower.contains(QStringLiteral("yetkisiz"))
        || lower.contains(QStringLiteral("güvensiz"));

    NotificationEvent ev;
    ev.sourceModule = QStringLiteral("TransferManager");
    ev.deviceId = opt.has_value() ? opt->targetDeviceId : QString();
    ev.category = isSecurityBlock ? NotificationCategory::Security : NotificationCategory::FileTransfer;
    ev.severity = NotificationSeverity::Warning;
    ev.privacyClass = isSecurityBlock
        ? NotificationPrivacyClass::SecuritySensitive
        : NotificationPrivacyClass::SensitiveFilename;
    ev.groupingKey = isSecurityBlock ? QString() : QStringLiteral("transfer_failed");
    ev.title = isSecurityBlock
        ? QStringLiteral("Güvensiz aktarım reddedildi")
        : QStringLiteral("Dosya aktarımı başarısız");
    ev.description = sanitizeSecuritySensitiveText(reason);
    ev.relatedAction = NotificationAction::OpenTransfers;
    ev.actionTarget = ev.deviceId;
    m_service->publish(ev);
}

void NotificationBridge::onAppOperationCompleted(const AppOperationResult &result)
{
    if (!m_service) return;
    NotificationEvent ev;
    ev.sourceModule = QStringLiteral("AppManager");
    ev.deviceId = result.deviceId;
    ev.category = NotificationCategory::AppManagement;
    ev.severity = result.success ? NotificationSeverity::Information : NotificationSeverity::Warning;
    ev.groupingKey = QStringLiteral("app_op_%1").arg(result.packageName);
    ev.title = result.success
        ? QStringLiteral("Uygulama işlemi tamamlandı")
        : QStringLiteral("Uygulama işlemi başarısız");
    ev.description = result.success
        ? QStringLiteral("%1 işlemi tamamlandı.").arg(result.packageName)
        : sanitizeSecuritySensitiveText(QStringLiteral("%1: %2").arg(result.packageName, result.errorMessage));
    ev.relatedAction = NotificationAction::OpenApps;
    ev.actionTarget = result.deviceId;
    m_service->publish(ev);
}

void NotificationBridge::onStorageSummaryUpdated(const QString &deviceId)
{
    if (!m_service || !m_storageManager || deviceId.isEmpty()) return;
    const StorageSummary s = m_storageManager->summaryForDevice(deviceId);
    if (s.totalBytes <= 0 || s.usagePercent < 0.0) return;

    const double pct = s.usagePercent;
    int level = 0;
    if (pct >= 95.0) {
        level = 2;
    } else if (pct >= 90.0) {
        level = 1;
    }

    const int prevLevel = m_lastStorageAlertLevel.value(deviceId, 0);
    m_lastStorageAlertLevel.insert(deviceId, level);
    if (level == 0 || level == prevLevel) {
        return; // Ordinary refresh or already alerted at this level
    }

    NotificationEvent ev;
    ev.sourceModule = QStringLiteral("StorageManager");
    ev.deviceId = deviceId;
    ev.category = NotificationCategory::System;
    ev.severity = (level == 2) ? NotificationSeverity::Critical : NotificationSeverity::Warning;
    ev.groupingKey = QStringLiteral("storage_low");
    ev.title = (level == 2)
        ? QStringLiteral("Kritik düşük depolama alanı")
        : QStringLiteral("Düşük depolama alanı");
    ev.description = QStringLiteral("Depolama kullanımı %%1 seviyesine ulaştı.").arg(QString::number(pct, 'f', 1));
    ev.relatedAction = NotificationAction::OpenStorage;
    ev.actionTarget = deviceId;
    m_service->publish(ev);
}

void NotificationBridge::onStorageError(const QString &deviceId, const QString &errorMessage)
{
    if (!m_service) return;
    NotificationEvent ev;
    ev.sourceModule = QStringLiteral("StorageManager");
    ev.deviceId = deviceId;
    ev.category = NotificationCategory::System;
    ev.severity = NotificationSeverity::Warning;
    ev.groupingKey = QStringLiteral("storage_error");
    ev.title = QStringLiteral("Depolama işlemi başarısız");
    ev.description = sanitizeSecuritySensitiveText(errorMessage);
    ev.relatedAction = NotificationAction::OpenStorage;
    ev.actionTarget = deviceId;
    m_service->publish(ev);
}

void NotificationBridge::onPerformanceSampleUpdated(const QString &deviceId)
{
    if (!m_service || !m_performanceManager || deviceId.isEmpty()) return;
    const PerformanceAnalysisResult analysis = m_performanceManager->analyzeDevice(deviceId);

    QSet<QString> currentKeys;
    const QSet<QString> prevKeys = m_activePerfAlerts.value(deviceId);

    for (const auto &alert : analysis.alerts) {
        const QString key = QStringLiteral("%1:%2").arg(alert.code, alert.severity);
        currentKeys.insert(key);
        if (prevKeys.contains(key)) {
            continue; // Already active; do not spam on every sample
        }
        NotificationEvent ev;
        ev.sourceModule = QStringLiteral("PerformanceManager");
        ev.deviceId = deviceId;
        ev.category = NotificationCategory::System;
        ev.severity = (alert.severity == QLatin1String("critical"))
            ? NotificationSeverity::Critical
            : NotificationSeverity::Warning;
        ev.groupingKey = QStringLiteral("perf_%1").arg(alert.code);
        ev.title = alert.title;
        ev.description = alert.description;
        ev.relatedAction = NotificationAction::OpenPerformance;
        ev.actionTarget = deviceId;
        m_service->publish(ev);
    }

    m_activePerfAlerts.insert(deviceId, currentKeys);
}

void NotificationBridge::onPerformanceError(const QString &deviceId, const QString &message)
{
    if (!m_service) return;
    NotificationEvent ev;
    ev.sourceModule = QStringLiteral("PerformanceManager");
    ev.deviceId = deviceId;
    ev.category = NotificationCategory::System;
    ev.severity = NotificationSeverity::Warning;
    ev.groupingKey = QStringLiteral("perf_error");
    ev.title = QStringLiteral("Performans ölçüm hatası");
    ev.description = sanitizeSecuritySensitiveText(message);
    ev.relatedAction = NotificationAction::OpenPerformance;
    ev.actionTarget = deviceId;
    m_service->publish(ev);
}

} // namespace zethropol::devicecenter
