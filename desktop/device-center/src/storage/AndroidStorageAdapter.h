#pragma once

#include "storage/IStorageAdapter.h"
#include "transports/IProcessRunner.h"

namespace zethropol::devicecenter {

class AndroidStorageAdapter final : public IStorageAdapter {
    Q_OBJECT

public:
    explicit AndroidStorageAdapter(IProcessRunner *runner = nullptr, QObject *parent = nullptr);

    StorageCapabilities capabilities() const noexcept override
    {
        return {QStringLiteral("Android"), true, true, true, true};
    }

    static StorageSummary parseDfOutput(const QString &deviceId, const QString &stdoutText, bool *okOut = nullptr);
    static QList<StorageFileEntry> parseLsOutput(const QString &directoryPath, const QString &stdoutText);
    static QString classifyFileCategory(const QString &fileName);

    void fetchSummary(const QString &deviceId,
                      const QString &adbSerial,
                      SummaryCallback callback) override;
    void listFiles(const QString &deviceId,
                   const QString &adbSerial,
                   const QString &directoryPath,
                   ListCallback callback) override;
    void deleteUserFile(const QString &deviceId,
                        const QString &adbSerial,
                        const QString &filePath,
                        DeleteCallback callback) override;
    void cancel() override;

private:
    IProcessRunner *m_runner = nullptr;
};

} // namespace zethropol::devicecenter
