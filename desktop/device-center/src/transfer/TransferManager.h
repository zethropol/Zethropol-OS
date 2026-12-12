#pragma once

#include "core/DeviceRegistry.h"
#include "transfer/ITransferAdapter.h"
#include "transfer/TransferTypes.h"
#include "transports/ConnectionManager.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <optional>

namespace zethropol::devicecenter {

class TransferManager : public QObject {
    Q_OBJECT

public:
    explicit TransferManager(DeviceRegistry *registry,
                             ConnectionManager *connectionManager,
                             QObject *parent = nullptr);
    ~TransferManager() override;

    void registerTransferAdapter(ITransferAdapter *adapter);
    ITransferAdapter *transferAdapter(TransportType transport) const;

    /// Validate local/remote path against traversal (".."), null bytes, or empty paths.
    static DeviceError validateSafePath(const QString &path, bool allowEmpty = false);

    /// Enqueue a file transfer after verifying:
    /// - safe local & remote paths (no path traversal)
    /// - source file exists
    /// - target device is Trusted AND has Capability::FileTransfer granted
    /// - uses ONLY user-selected preferredTransport (never auto-switches)
    /// - overwrite confirmation if destinationExists == true
    DeviceError enqueueFileTransfer(const QString &targetDeviceId,
                                    const QString &localFilePath,
                                    const QString &remoteTargetPath = QString(),
                                    bool destinationExists = false,
                                    bool overwriteConfirmed = false,
                                    QString *assignedTransferIdOut = nullptr);

    DeviceError cancelTransfer(const QString &transferId);
    void cancelAllActive();

    bool hasActiveTransfers() const;
    bool hasActiveTransfersForDevice(const QString &deviceId) const;
    QList<TransferItem> allTransfers() const { return m_transfers; }
    std::optional<TransferItem> findTransfer(const QString &transferId) const;

    /// Persist/reload transfer history (transfers.json).
    /// Any active transfer from a previous session is marked Failed (never auto-resumed).
    QString historyFilePath() const;
    DeviceError reloadHistory();
    DeviceError saveHistory() const;

signals:
    void transfersChanged();
    void transferCompleted(const QString &transferId);
    void transferFailed(const QString &transferId, const QString &reason);

private:
    int indexOfTransfer(const QString &transferId) const;
    void processQueue();
    void syncConnectionTransferLock(const QString &deviceId);
    void onConnectionLost(const QString &deviceId,
                          TransportType transport,
                          const ConnectionError &error);

    DeviceRegistry *m_registry = nullptr;
    ConnectionManager *m_connectionManager = nullptr;
    QHash<TransportType, ITransferAdapter *> m_adapters;
    QList<TransferItem> m_transfers;
    QString m_activeTransferId;
};

} // namespace zethropol::devicecenter
