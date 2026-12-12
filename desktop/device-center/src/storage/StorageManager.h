#pragma once

#include "core/DeviceRegistry.h"
#include "storage/AndroidStorageAdapter.h"
#include "storage/IOSStorageAdapter.h"
#include "transports/ConnectionManager.h"

#include <QHash>
#include <QObject>

namespace zethropol::devicecenter {

class StorageManager : public QObject {
    Q_OBJECT

public:
    explicit StorageManager(DeviceRegistry *registry,
                            ConnectionManager *connectionManager,
                            QObject *parent = nullptr);

    void registerAdapter(DevicePlatform platform, IStorageAdapter *adapter);
    IStorageAdapter *adapterForPlatform(DevicePlatform platform) const;
    StorageCapabilities capabilitiesForDevice(const QString &deviceId) const;

    void refreshSummary(const QString &deviceId);
    void refreshFiles(const QString &deviceId, const QString &directoryPath);

    StorageSummary summaryForDevice(const QString &deviceId) const;
    QList<StorageFileEntry> filesForDevice(const QString &deviceId,
                                           const QString &categoryFilter = QString(),
                                           qint64 minSizeBytes = 0) const;

    /// Build cleanup suggestions (large files + temp files). NEVER auto-deletes!
    QList<CleanupSuggestion> cleanupSuggestions(const QString &deviceId,
                                                qint64 largeFileThresholdBytes = 50LL * 1024 * 1024) const;

    /// Delete a user file ONLY with explicit user confirmation, safe path, non-system path,
    /// Trusted device, and platform capability support.
    DeviceError deleteUserFile(const QString &deviceId,
                               const QString &filePath,
                               bool userConfirmed);

signals:
    void summaryUpdated(const QString &deviceId);
    void filesUpdated(const QString &deviceId);
    void storageError(const QString &deviceId, const QString &errorMessage);
    void fileDeleted(const QString &deviceId, const QString &filePath, bool success, const QString &error);

private:
    DeviceError resolveReadyAdapterAndEndpoint(const QString &deviceId,
                                               IStorageAdapter **adapterOut,
                                               QString *endpointIdOut) const;

    DeviceRegistry *m_registry = nullptr;
    ConnectionManager *m_connectionManager = nullptr;
    QHash<DevicePlatform, IStorageAdapter *> m_adapters;
    QHash<QString, StorageSummary> m_summaries;
    QHash<QString, QList<StorageFileEntry>> m_files;
};

} // namespace zethropol::devicecenter
