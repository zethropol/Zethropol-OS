#include "storage/IOSStorageAdapter.h"

namespace zethropol::devicecenter {

IOSStorageAdapter::IOSStorageAdapter(IProcessRunner *runner, QObject *parent)
    : IStorageAdapter(parent)
    , m_runner(runner ? runner : new SystemProcessRunner(this))
{
}

StorageSummary IOSStorageAdapter::parseDiskUsageOutput(const QString &deviceId,
                                                       const QString &stdoutText,
                                                       bool *okOut)
{
    if (okOut) *okOut = false;
    StorageSummary s;
    s.deviceId = deviceId;
    s.source = QStringLiteral("libimobiledevice");
    s.updatedAtUtc = QDateTime::currentDateTimeUtc();

    qint64 totalData = -1;
    qint64 availData = -1;
    const QStringList lines = stdoutText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &raw : lines) {
        const int sep = raw.indexOf(QLatin1Char(':'));
        if (sep <= 0) continue;
        const QString key = raw.left(sep).trimmed();
        bool ok = false;
        const qint64 val = raw.mid(sep + 1).trimmed().toLongLong(&ok);
        if (!ok || val < 0) continue;
        if (key == QStringLiteral("TotalDataCapacity")) totalData = val;
        else if (key == QStringLiteral("TotalDataAvailable")) availData = val;
    }

    if (totalData > 0 && availData >= 0 && availData <= totalData) {
        s.totalBytes = totalData;
        s.freeBytes = availData;
        s.usedBytes = totalData - availData;
        s.usagePercent = (static_cast<double>(s.usedBytes) * 100.0) / static_cast<double>(s.totalBytes);
        if (okOut) *okOut = true;
    }
    return s;
}

void IOSStorageAdapter::cancel()
{
    if (m_runner) m_runner->cancel();
}

void IOSStorageAdapter::fetchSummary(const QString &deviceId,
                                     const QString &udid,
                                     SummaryCallback callback)
{
    const QString bin = m_runner->findExecutable(QStringLiteral("ideviceinfo"));
    if (bin.isEmpty()) {
        if (callback) callback({false, true, {}, QStringLiteral("ideviceinfo aracı sistemde bulunamadı.")});
        return;
    }
    m_runner->runAsync(bin, {QStringLiteral("-u"), udid, QStringLiteral("-q"), QStringLiteral("com.apple.disk_usage")},
                       10000, [deviceId, callback](const ProcessRunResult &pr) {
                           if (!callback) return;
                           if (!pr.started || pr.timedOut || pr.cancelled || pr.exitCode != 0) {
                               callback({false, false, {}, pr.stdErr.trimmed().isEmpty() ? pr.errorString : pr.stdErr.trimmed()});
                               return;
                           }
                           bool ok = false;
                           const StorageSummary s = parseDiskUsageOutput(deviceId, pr.stdOut, &ok);
                           if (!ok) {
                               callback({false, false, s, QStringLiteral("iOS depolama bilgisi okunamadı.")});
                               return;
                           }
                           callback({true, false, s, {}});
                       });
}

void IOSStorageAdapter::listFiles(const QString &, const QString &, const QString &, ListCallback callback)
{
    if (callback) {
        callback({false, false, {},
                  QStringLiteral("iOS dahili dosya sistemi Apple sandbox kısıtlamaları nedeniyle listelenemez.")});
    }
}

void IOSStorageAdapter::deleteUserFile(const QString &, const QString &, const QString &filePath, DeleteCallback callback)
{
    if (callback) {
        callback({false, filePath,
                  QStringLiteral("iOS üzerinde doğrudan dosya silme desteklenmiyor.")});
    }
}

} // namespace zethropol::devicecenter
