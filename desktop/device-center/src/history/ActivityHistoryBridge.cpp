#include "history/ActivityHistoryBridge.h"

namespace zethropol::devicecenter {

ActivityHistoryBridge::ActivityHistoryBridge(ActivityHistoryService *historyService,
                                             ConnectionManager *connectionManager,
                                             TransferManager *transferManager,
                                             AppManager *appManager,
                                             StorageManager *storageManager,
                                             PerformanceManager *performanceManager,
                                             QObject *parent)
    : QObject(parent)
    , m_history(historyService)
    , m_connectionManager(connectionManager)
    , m_transferManager(transferManager)
    , m_appManager(appManager)
    , m_storageManager(storageManager)
    , m_performanceManager(performanceManager)
{
    if (m_connectionManager) {
        connect(m_connectionManager, &ConnectionManager::connectionStatusChanged,
                this, &ActivityHistoryBridge::onConnectionStatusChanged);
    }
    if (m_transferManager) {
        connect(m_transferManager, &TransferManager::transfersChanged,
                this, &ActivityHistoryBridge::onTransfersChanged);
        connect(m_transferManager, &TransferManager::transferCompleted,
                this, &ActivityHistoryBridge::onTransferCompleted);
        connect(m_transferManager, &TransferManager::transferFailed,
                this, &ActivityHistoryBridge::onTransferFailed);
    }
    if (m_appManager) {
        connect(m_appManager, &AppManager::operationCompleted,
                this, &ActivityHistoryBridge::onAppOperationCompleted);
    }
    if (m_storageManager) {
        connect(m_storageManager, &StorageManager::fileDeleted,
                this, &ActivityHistoryBridge::onStorageFileDeleted);
    }
    // PerformanceManager::sampleUpdated is intentionally NOT connected:
    // periodic background telemetry must NEVER spam activity_history.json.
}

void ActivityHistoryBridge::recordUserTransportChange(const QString &deviceId,
                                                      const QString &transportName,
                                                      bool success)
{
    if (!m_history || deviceId.isEmpty()) return;
    m_history->recordFromModule(
        QStringLiteral("Connection"),
        QStringLiteral("set_preferred_transport"),
        deviceId,
        success ? ActivityOutcome::Success : ActivityOutcome::Failed,
        QStringLiteral("Tercih edilen bağlantı yöntemi: %1").arg(transportName));
}

void ActivityHistoryBridge::recordUserPerformanceAnalysis(const QString &deviceId,
                                                          ActivityOutcome outcome,
                                                          const QString &detail)
{
    if (!m_history || deviceId.isEmpty()) return;
    const QString summary = detail.trimmed().isEmpty()
        ? (outcome == ActivityOutcome::Success
               ? QStringLiteral("Kullanıcı tarafından performans analizi tamamlandı.")
               : QStringLiteral("Kullanıcı tarafından başlatılan performans analizi başarısız oldu."))
        : sanitizeSecuritySensitiveText(detail);
    m_history->recordFromModule(
        QStringLiteral("Performance"),
        QStringLiteral("user_analysis"),
        deviceId,
        outcome,
        summary);
}

bool ActivityHistoryBridge::recordIncomingAgentTransferCompleted(const QString &transferIdHex,
                                                                 const QString &deviceId,
                                                                 const QString &fileName,
                                                                 quint64 totalBytes,
                                                                 const QString &finalPath,
                                                                 bool sha256Verified)
{
    if (!m_history || transferIdHex.trimmed().isEmpty() || finalPath.trimmed().isEmpty()) {
        return false;
    }
    const QString dedupKey = QStringLiteral("agent_in_") + transferIdHex.trimmed().toLower();
    if (m_recordedTransfers.contains(dedupKey)) {
        return false;
    }
    m_recordedTransfers.insert(dedupKey);
    const QString verifyText = sha256Verified
        ? QStringLiteral("SHA-256 doğrulandı")
        : QStringLiteral("SHA-256 doğrulanamadı");
    const QString summary = QStringLiteral("Gelen dosya tamamlandı: %1 (%2 bayt) | Yol: %3 | %4")
                                .arg(fileName, QString::number(totalBytes), finalPath, verifyText);
    m_history->recordFromModule(
        QStringLiteral("Transfer"),
        QStringLiteral("file_receive"),
        deviceId,
        sha256Verified ? ActivityOutcome::Success : ActivityOutcome::Failed,
        summary,
        ActivityPrivacyClass::Public);
    return true;
}

void ActivityHistoryBridge::onConnectionStatusChanged(const QString &deviceId,
                                                      TransportType transport,
                                                      ConnectionState newState)
{
    if (!m_history || deviceId.isEmpty()) return;
    const QString key = QStringLiteral("%1|%2").arg(deviceId, QString::number(static_cast<int>(transport)));
    const bool hadPrev = m_lastConnState.contains(key);
    const ConnectionState prev = m_lastConnState.value(key, ConnectionState::Disconnected);
    if (hadPrev && prev == newState) {
        return; // Deduplicate identical state
    }
    m_lastConnState.insert(key, newState);

    if (newState == ConnectionState::Connected) {
        m_history->recordFromModule(QStringLiteral("Connection"), QStringLiteral("connect"),
                                    deviceId, ActivityOutcome::Success,
                                    QStringLiteral("Cihaz bağlantısı kuruldu."));
    } else if (newState == ConnectionState::Disconnected && hadPrev
               && (prev == ConnectionState::Connected || prev == ConnectionState::Reconnecting)) {
        m_history->recordFromModule(QStringLiteral("Connection"), QStringLiteral("disconnect"),
                                    deviceId, ActivityOutcome::Cancelled,
                                    QStringLiteral("Cihaz bağlantısı kesildi."));
    } else if (newState == ConnectionState::Error || newState == ConnectionState::Unavailable) {
        m_history->recordFromModule(QStringLiteral("Connection"), QStringLiteral("reconnect"),
                                    deviceId, ActivityOutcome::Failed,
                                    QStringLiteral("Cihaz bağlantısı başarısız oldu."));
    }
}

void ActivityHistoryBridge::onTransfersChanged()
{
    if (!m_history || !m_transferManager) return;
    for (const auto &t : m_transferManager->allTransfers()) {
        if (t.state == TransferState::Cancelled && !m_recordedTransfers.contains(t.transferId)) {
            m_recordedTransfers.insert(t.transferId);
            m_history->recordFromModule(QStringLiteral("Transfer"), QStringLiteral("file_send"),
                                        t.targetDeviceId, ActivityOutcome::Cancelled,
                                        QStringLiteral("Dosya aktarımı iptal edildi."),
                                        ActivityPrivacyClass::SensitiveFilename);
        }
    }
}

void ActivityHistoryBridge::onTransferCompleted(const QString &transferId)
{
    if (!m_history || !m_transferManager || m_recordedTransfers.contains(transferId)) return;
    m_recordedTransfers.insert(transferId);
    const auto opt = m_transferManager->findTransfer(transferId);
    m_history->recordFromModule(QStringLiteral("Transfer"), QStringLiteral("file_send"),
                                opt.has_value() ? opt->targetDeviceId : QString(),
                                ActivityOutcome::Success,
                                QStringLiteral("Dosya aktarımı tamamlandı."),
                                ActivityPrivacyClass::SensitiveFilename);
}

void ActivityHistoryBridge::onTransferFailed(const QString &transferId, const QString &reason)
{
    if (!m_history || !m_transferManager || m_recordedTransfers.contains(transferId)) return;
    m_recordedTransfers.insert(transferId);
    const auto opt = m_transferManager->findTransfer(transferId);
    m_history->recordFromModule(QStringLiteral("Transfer"), QStringLiteral("file_send"),
                                opt.has_value() ? opt->targetDeviceId : QString(),
                                ActivityOutcome::Failed,
                                sanitizeSecuritySensitiveText(reason),
                                ActivityPrivacyClass::SensitiveFilename);
}

void ActivityHistoryBridge::onAppOperationCompleted(const AppOperationResult &result)
{
    if (!m_history) return;
    m_history->recordFromModule(QStringLiteral("Apps"),
                                result.operation.isEmpty() ? QStringLiteral("app_operation") : result.operation,
                                result.deviceId,
                                result.success ? ActivityOutcome::Success : ActivityOutcome::Failed,
                                result.success
                                    ? QStringLiteral("%1 işlemi tamamlandı.").arg(result.packageName)
                                    : sanitizeSecuritySensitiveText(QStringLiteral("%1: %2").arg(result.packageName, result.errorMessage)));
}

void ActivityHistoryBridge::onStorageFileDeleted(const QString &deviceId,
                                                 const QString & /*filePath*/,
                                                 bool success,
                                                 const QString &error)
{
    if (!m_history) return;
    m_history->recordFromModule(QStringLiteral("Storage"),
                                QStringLiteral("file_delete"),
                                deviceId,
                                success ? ActivityOutcome::Success : ActivityOutcome::Failed,
                                success ? QStringLiteral("Kullanıcı onaylı dosya silindi.")
                                        : sanitizeSecuritySensitiveText(error),
                                ActivityPrivacyClass::SensitiveFilename);
}

} // namespace zethropol::devicecenter
