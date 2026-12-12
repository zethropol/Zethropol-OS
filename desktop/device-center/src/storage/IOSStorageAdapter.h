#pragma once

#include "storage/IStorageAdapter.h"
#include "transports/IProcessRunner.h"

namespace zethropol::devicecenter {

/// iOS storage adapter using `ideviceinfo -u <udid> -q com.apple.disk_usage`.
/// Respects Apple sandbox boundaries: never claims full internal filesystem access
/// and never presents accessible files as total device storage.
class IOSStorageAdapter final : public IStorageAdapter {
    Q_OBJECT

public:
    explicit IOSStorageAdapter(IProcessRunner *runner = nullptr, QObject *parent = nullptr);

    StorageCapabilities capabilities() const noexcept override
    {
        return {QStringLiteral("iOS"),
                /*canReadCapacity=*/true,
                /*canListFiles=*/false,
                /*canDeleteUserFiles=*/false,
                /*canAnalyzeLargeFiles=*/false};
    }

    static StorageSummary parseDiskUsageOutput(const QString &deviceId,
                                               const QString &stdoutText,
                                               bool *okOut = nullptr);

    void fetchSummary(const QString &deviceId,
                      const QString &udid,
                      SummaryCallback callback) override;
    void listFiles(const QString &deviceId,
                   const QString &udid,
                   const QString &directoryPath,
                   ListCallback callback) override;
    void deleteUserFile(const QString &deviceId,
                        const QString &udid,
                        const QString &filePath,
                        DeleteCallback callback) override;
    void cancel() override;

private:
    IProcessRunner *m_runner = nullptr;
};

} // namespace zethropol::devicecenter
