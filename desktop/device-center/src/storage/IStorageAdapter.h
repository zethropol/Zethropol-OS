#pragma once

#include "storage/StorageTypes.h"

#include <QObject>
#include <functional>

namespace zethropol::devicecenter {

struct StorageSummaryResult {
    bool success = false;
    bool toolMissing = false;
    StorageSummary summary;
    QString errorMessage;
};

struct StorageFileListResult {
    bool success = false;
    bool toolMissing = false;
    QList<StorageFileEntry> entries;
    QString errorMessage;
};

struct StorageDeleteResult {
    bool success = false;
    QString path;
    QString errorMessage;
};

class IStorageAdapter : public QObject {
    Q_OBJECT

public:
    using SummaryCallback = std::function<void(const StorageSummaryResult &)>;
    using ListCallback = std::function<void(const StorageFileListResult &)>;
    using DeleteCallback = std::function<void(const StorageDeleteResult &)>;

    explicit IStorageAdapter(QObject *parent = nullptr) : QObject(parent) {}
    ~IStorageAdapter() override = default;

    virtual StorageCapabilities capabilities() const noexcept = 0;

    virtual void fetchSummary(const QString &deviceId,
                              const QString &endpointId,
                              SummaryCallback callback) = 0;

    virtual void listFiles(const QString &deviceId,
                           const QString &endpointId,
                           const QString &directoryPath,
                           ListCallback callback) = 0;

    virtual void deleteUserFile(const QString &deviceId,
                                const QString &endpointId,
                                const QString &filePath,
                                DeleteCallback callback) = 0;

    virtual void cancel() = 0;
};

} // namespace zethropol::devicecenter
