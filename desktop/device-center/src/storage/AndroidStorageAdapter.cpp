#include "storage/AndroidStorageAdapter.h"

#include <QRegularExpression>

namespace zethropol::devicecenter {

AndroidStorageAdapter::AndroidStorageAdapter(IProcessRunner *runner, QObject *parent)
    : IStorageAdapter(parent)
    , m_runner(runner ? runner : new SystemProcessRunner(this))
{
}

QString AndroidStorageAdapter::classifyFileCategory(const QString &fileName)
{
    const QString lower = fileName.trimmed().toLower();
    if (lower.endsWith(QStringLiteral(".tmp")) || lower.endsWith(QStringLiteral(".cache"))
        || lower.endsWith(QStringLiteral(".log"))) {
        return QStringLiteral("temp");
    }
    if (lower.endsWith(QStringLiteral(".jpg")) || lower.endsWith(QStringLiteral(".jpeg"))
        || lower.endsWith(QStringLiteral(".png")) || lower.endsWith(QStringLiteral(".mp4"))
        || lower.endsWith(QStringLiteral(".mkv")) || lower.endsWith(QStringLiteral(".mp3"))) {
        return QStringLiteral("media");
    }
    if (lower.endsWith(QStringLiteral(".pdf")) || lower.endsWith(QStringLiteral(".docx"))
        || lower.endsWith(QStringLiteral(".txt"))) {
        return QStringLiteral("documents");
    }
    if (lower.endsWith(QStringLiteral(".zip")) || lower.endsWith(QStringLiteral(".tar"))
        || lower.endsWith(QStringLiteral(".gz")) || lower.endsWith(QStringLiteral(".apk"))) {
        return QStringLiteral("archives");
    }
    return QStringLiteral("other");
}

StorageSummary AndroidStorageAdapter::parseDfOutput(const QString &deviceId,
                                                    const QString &stdoutText,
                                                    bool *okOut)
{
    // Format from `adb shell df -k /data`:
    //   Filesystem      1K-blocks     Used Available Use% Mounted on
    //   /dev/block/dm-5  55000000 32000000  23000000  58% /data
    if (okOut) *okOut = false;
    StorageSummary s;
    s.deviceId = deviceId;
    s.source = QStringLiteral("adb");
    s.updatedAtUtc = QDateTime::currentDateTimeUtc();

    static const QRegularExpression wsRe(QStringLiteral("\\s+"));
    const QStringList lines = stdoutText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (int i = 1; i < lines.size(); ++i) {
        const QStringList cols = lines[i].trimmed().split(wsRe, Qt::SkipEmptyParts);
        if (cols.size() < 4) continue;
        bool ok1 = false, ok2 = false, ok3 = false;
        const qint64 totalKb = cols[1].toLongLong(&ok1);
        const qint64 usedKb = cols[2].toLongLong(&ok2);
        const qint64 availKb = cols[3].toLongLong(&ok3);
        if (ok1 && ok2 && ok3 && totalKb > 0 && usedKb >= 0 && availKb >= 0) {
            s.totalBytes = totalKb * 1024;
            s.usedBytes = usedKb * 1024;
            s.freeBytes = availKb * 1024;
            s.usagePercent = (static_cast<double>(s.usedBytes) * 100.0) / static_cast<double>(s.totalBytes);
            if (okOut) *okOut = true;
            return s;
        }
    }
    return s;
}

QList<StorageFileEntry> AndroidStorageAdapter::parseLsOutput(const QString &directoryPath,
                                                             const QString &stdoutText)
{
    // Simplified `ls -la` line: -rw-rw---- 1 u0_a1 media_rw 52428800 2026-12-01 10:00 video.mp4
    static const QRegularExpression wsRe(QStringLiteral("\\s+"));
    QList<StorageFileEntry> out;
    const QString base = directoryPath.endsWith(QLatin1Char('/')) ? directoryPath : (directoryPath + QLatin1Char('/'));
    const QStringList lines = stdoutText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.startsWith(QStringLiteral("total ")) || line.isEmpty()) continue;
        // Skip symlinks for security
        if (line.startsWith(QLatin1Char('l'))) continue;
        const QStringList cols = line.split(wsRe, Qt::SkipEmptyParts);
        if (cols.size() < 8) continue;
        const QString name = cols.mid(7).join(QLatin1Char(' '));
        if (name == QStringLiteral(".") || name == QStringLiteral("..")) continue;
        bool sizeOk = false;
        const qint64 sz = cols[4].toLongLong(&sizeOk);
        StorageFileEntry e;
        e.name = name;
        e.path = base + name;
        e.isDir = line.startsWith(QLatin1Char('d'));
        e.sizeBytes = (!e.isDir && sizeOk && sz >= 0) ? sz : -1;
        e.category = e.isDir ? QStringLiteral("folder") : classifyFileCategory(name);
        e.isSystemProtected = !e.path.startsWith(QStringLiteral("/sdcard/"));
        out.append(e);
    }
    return out;
}

void AndroidStorageAdapter::cancel()
{
    if (m_runner) m_runner->cancel();
}

void AndroidStorageAdapter::fetchSummary(const QString &deviceId,
                                         const QString &adbSerial,
                                         SummaryCallback callback)
{
    const QString bin = m_runner->findExecutable(QStringLiteral("adb"));
    if (bin.isEmpty()) {
        if (callback) callback({false, true, {}, QStringLiteral("ADB aracı sistemde bulunamadı.")});
        return;
    }
    m_runner->runAsync(bin, {QStringLiteral("-s"), adbSerial, QStringLiteral("shell"), QStringLiteral("df"), QStringLiteral("-k"), QStringLiteral("/data")},
                       10000, [deviceId, callback](const ProcessRunResult &pr) {
                           if (!callback) return;
                           if (!pr.started || pr.timedOut || pr.cancelled || pr.exitCode != 0) {
                               callback({false, false, {}, pr.stdErr.trimmed().isEmpty() ? pr.errorString : pr.stdErr.trimmed()});
                               return;
                           }
                           bool ok = false;
                           const StorageSummary s = parseDfOutput(deviceId, pr.stdOut, &ok);
                           if (!ok) {
                               callback({false, false, s, QStringLiteral("Depolama bilgisi ayrıştırılamadı.")});
                               return;
                           }
                           callback({true, false, s, {}});
                       });
}

void AndroidStorageAdapter::listFiles(const QString &,
                                      const QString &adbSerial,
                                      const QString &directoryPath,
                                      ListCallback callback)
{
    const QString bin = m_runner->findExecutable(QStringLiteral("adb"));
    if (bin.isEmpty()) {
        if (callback) callback({false, true, {}, QStringLiteral("ADB aracı sistemde bulunamadı.")});
        return;
    }
    m_runner->runAsync(bin, {QStringLiteral("-s"), adbSerial, QStringLiteral("shell"), QStringLiteral("ls"), QStringLiteral("-la"), directoryPath},
                       15000, [directoryPath, callback](const ProcessRunResult &pr) {
                           if (!callback) return;
                           if (!pr.started || pr.timedOut || pr.cancelled || pr.exitCode != 0) {
                               callback({false, false, {}, pr.stdErr.trimmed().isEmpty() ? pr.errorString : pr.stdErr.trimmed()});
                               return;
                           }
                           callback({true, false, parseLsOutput(directoryPath, pr.stdOut), {}});
                       });
}

void AndroidStorageAdapter::deleteUserFile(const QString &,
                                           const QString &adbSerial,
                                           const QString &filePath,
                                           DeleteCallback callback)
{
    const QString bin = m_runner->findExecutable(QStringLiteral("adb"));
    if (bin.isEmpty()) {
        if (callback) callback({false, filePath, QStringLiteral("ADB aracı sistemde bulunamadı.")});
        return;
    }
    m_runner->runAsync(bin, {QStringLiteral("-s"), adbSerial, QStringLiteral("shell"), QStringLiteral("rm"), filePath},
                       15000, [filePath, callback](const ProcessRunResult &pr) {
                           if (!callback) return;
                           const bool ok = pr.started && !pr.timedOut && !pr.cancelled && pr.exitCode == 0;
                           callback({ok, filePath, ok ? QString() : (pr.stdErr.trimmed().isEmpty() ? pr.errorString : pr.stdErr.trimmed())});
                       });
}

} // namespace zethropol::devicecenter
