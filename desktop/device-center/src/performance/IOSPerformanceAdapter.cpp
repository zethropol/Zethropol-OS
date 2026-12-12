#include "performance/IOSPerformanceAdapter.h"

namespace zethropol::devicecenter {

IOSPerformanceAdapter::IOSPerformanceAdapter(IProcessRunner *runner, QObject *parent)
    : IPerformanceAdapter(parent)
    , m_runner(runner ? runner : new SystemProcessRunner(this))
{
}

PerformanceSnapshot IOSPerformanceAdapter::parseBatteryOutput(const QString &deviceId,
                                                              const QString &stdoutText,
                                                              bool *okOut)
{
    if (okOut) *okOut = false;
    PerformanceSnapshot snap;
    snap.deviceId = deviceId;
    snap.source = QStringLiteral("libimobiledevice");
    snap.sampledAtUtc = QDateTime::currentDateTimeUtc();

    const QStringList lines = stdoutText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &raw : lines) {
        const int sep = raw.indexOf(QLatin1Char(':'));
        if (sep <= 0) continue;
        const QString key = raw.left(sep).trimmed();
        const QString val = raw.mid(sep + 1).trimmed().toLower();
        if (key == QStringLiteral("BatteryCurrentCapacity")) {
            bool ok = false;
            const int pct = val.toInt(&ok);
            if (ok && pct >= 0 && pct <= 100) {
                snap.batteryPercent = pct;
                if (okOut) *okOut = true;
            }
        } else if (key == QStringLiteral("BatteryIsCharging")) {
            snap.batteryChargingKnown = true;
            snap.batteryCharging = (val == QStringLiteral("true") || val == QStringLiteral("1"));
        }
    }
    return snap;
}

void IOSPerformanceAdapter::cancel()
{
    if (m_runner) m_runner->cancel();
}

void IOSPerformanceAdapter::fetchSnapshot(const QString &deviceId,
                                          const QString &udid,
                                          FetchCallback callback)
{
    const QString bin = m_runner->findExecutable(QStringLiteral("ideviceinfo"));
    if (bin.isEmpty()) {
        if (callback) callback({false, true, {}, QStringLiteral("ideviceinfo aracı sistemde bulunamadı.")});
        return;
    }

    m_runner->runAsync(bin, {QStringLiteral("-u"), udid, QStringLiteral("-q"), QStringLiteral("com.apple.mobile.battery")},
                       10000, [deviceId, callback](const ProcessRunResult &pr) {
                           if (!callback) return;
                           if (!pr.started || pr.timedOut || pr.cancelled || pr.exitCode != 0) {
                               callback({false, false, {}, pr.stdErr.trimmed().isEmpty() ? pr.errorString : pr.stdErr.trimmed()});
                               return;
                           }
                           bool ok = false;
                           const PerformanceSnapshot snap = parseBatteryOutput(deviceId, pr.stdOut, &ok);
                           if (!ok) {
                               callback({false, false, snap, QStringLiteral("iOS pil bilgisi ayrıştırılamadı.")});
                               return;
                           }
                           callback({true, false, snap, {}});
                       });
}

} // namespace zethropol::devicecenter
