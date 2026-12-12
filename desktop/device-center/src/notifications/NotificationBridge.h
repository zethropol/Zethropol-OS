#pragma once

#include "apps/AppManager.h"
#include "core/PairingManager.h"
#include "notifications/NotificationService.h"
#include "performance/PerformanceManager.h"
#include "storage/StorageManager.h"
#include "transfer/TransferManager.h"
#include "transports/ConnectionManager.h"

#include <QHash>
#include <QObject>
#include <QSet>

namespace zethropol::devicecenter {

class NotificationBridge : public QObject {
    Q_OBJECT
public:
    explicit NotificationBridge(NotificationService *service,
                                ConnectionManager *connectionManager,
                                PairingManager *pairingManager,
                                TransferManager *transferManager,
                                AppManager *appManager,
                                StorageManager *storageManager,
                                PerformanceManager *performanceManager,
                                QObject *parent = nullptr);

    void notifyTrustRevoked(const QString &deviceId);
    void notifyUnauthorizedTransferBlocked(const QString &deviceId, const QString &reason);

private:
    void onConnectionStatusChanged(const QString &deviceId,
                                   TransportType transport,
                                   ConnectionState newState);
    void onActiveTransferConnectionLost(const QString &deviceId,
                                        TransportType transport,
                                        const ConnectionError &error);

    void onPairingSessionUpdated(const QString &sessionId);
    void onPairingFailed(const QString &sessionId, const QString &reason);

    void onTransfersChanged();
    void onTransferCompleted(const QString &transferId);
    void onTransferFailed(const QString &transferId, const QString &reason);

    void onAppOperationCompleted(const AppOperationResult &result);

    void onStorageSummaryUpdated(const QString &deviceId);
    void onStorageError(const QString &deviceId, const QString &errorMessage);

    void onPerformanceSampleUpdated(const QString &deviceId);
    void onPerformanceError(const QString &deviceId, const QString &message);

    NotificationService *m_service = nullptr;
    ConnectionManager *m_connectionManager = nullptr;
    PairingManager *m_pairingManager = nullptr;
    TransferManager *m_transferManager = nullptr;
    AppManager *m_appManager = nullptr;
    StorageManager *m_storageManager = nullptr;
    PerformanceManager *m_performanceManager = nullptr;

    QHash<QString, ConnectionState> m_lastConnState;
    QSet<QString> m_seenPairingSessions;
    QSet<QString> m_notifiedSasSessions;
    QSet<QString> m_startedTransfers;
    QSet<QString> m_finishedTransfers;
    QHash<QString, int> m_lastStorageAlertLevel; // 0=ok, 1=warn(>=90%), 2=crit(>=95%)
    QHash<QString, QSet<QString>> m_activePerfAlerts;
};

} // namespace zethropol::devicecenter
