#pragma once

#include "apps/AppManager.h"
#include "history/ActivityHistoryService.h"
#include "performance/PerformanceManager.h"
#include "storage/StorageManager.h"
#include "transfer/TransferManager.h"
#include "transports/ConnectionManager.h"

#include <QHash>
#include <QObject>
#include <QSet>

namespace zethropol::devicecenter {

class ActivityHistoryBridge : public QObject {
    Q_OBJECT
public:
    explicit ActivityHistoryBridge(ActivityHistoryService *historyService,
                                   ConnectionManager *connectionManager,
                                   TransferManager *transferManager,
                                   AppManager *appManager,
                                   StorageManager *storageManager,
                                   PerformanceManager *performanceManager,
                                   QObject *parent = nullptr);

    void recordUserTransportChange(const QString &deviceId, const QString &transportName, bool success);
    void recordUserPerformanceAnalysis(const QString &deviceId,
                                       ActivityOutcome outcome,
                                       const QString &detail = QString());
    bool recordIncomingAgentTransferCompleted(const QString &transferIdHex,
                                              const QString &deviceId,
                                              const QString &fileName,
                                              quint64 totalBytes,
                                              const QString &finalPath,
                                              bool sha256Verified);

private:
    void onConnectionStatusChanged(const QString &deviceId,
                                   TransportType transport,
                                   ConnectionState newState);
    void onTransfersChanged();
    void onTransferCompleted(const QString &transferId);
    void onTransferFailed(const QString &transferId, const QString &reason);
    void onAppOperationCompleted(const AppOperationResult &result);
    void onStorageFileDeleted(const QString &deviceId,
                              const QString &filePath,
                              bool success,
                              const QString &error);

    ActivityHistoryService *m_history = nullptr;
    ConnectionManager *m_connectionManager = nullptr;
    TransferManager *m_transferManager = nullptr;
    AppManager *m_appManager = nullptr;
    StorageManager *m_storageManager = nullptr;
    PerformanceManager *m_performanceManager = nullptr;

    QHash<QString, ConnectionState> m_lastConnState;
    QSet<QString> m_recordedTransfers;
};

} // namespace zethropol::devicecenter
