#include "performance/AndroidPerformanceAdapter.h"

#include <QRegularExpression>

namespace zethropol::devicecenter {

AndroidPerformanceAdapter::AndroidPerformanceAdapter(IProcessRunner *runner, QObject *parent)
    : IPerformanceAdapter(parent)
    , m_runner(runner ? runner : new SystemProcessRunner(this))
{
}

void AndroidPerformanceAdapter::parseBatteryOutput(const QString &stdoutText, PerformanceSnapshot &out)
{
    const QStringList lines = stdoutText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &raw : lines) {
        const int sep = raw.indexOf(QLatin1Char(':'));
        if (sep <= 0) continue;
        const QString key = raw.left(sep).trimmed().toLower();
        const QString val = raw.mid(sep + 1).trimmed();
        if (key == QStringLiteral("level")) {
            bool ok = false;
            const int lvl = val.toInt(&ok);
            if (ok && lvl >= 0 && lvl <= 100) out.batteryPercent = lvl;
        } else if (key == QStringLiteral("status")) {
            bool ok = false;
            const int st = val.toInt(&ok);
            if (ok) {
                out.batteryChargingKnown = true;
                out.batteryCharging = (st == 2 || st == 5); // Android BATTERY_STATUS_CHARGING / FULL
            }
        } else if (key == QStringLiteral("temperature")) {
            bool ok = false;
            const int tenths = val.toInt(&ok);
            if (ok && tenths > -200 && tenths < 1200) {
                out.batteryTempC = static_cast<double>(tenths) / 10.0;
                out.tempSource = QStringLiteral("android_battery");
            }
        }
    }
}

void AndroidPerformanceAdapter::parseMemInfoOutput(const QString &stdoutText, PerformanceSnapshot &out)
{
    static const QRegularExpression numRe(QStringLiteral(R"((\d+))"));
    qint64 totalKb = -1;
    qint64 availKb = -1;
    const QStringList lines = stdoutText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.startsWith(QStringLiteral("MemTotal:"))) {
            const auto m = numRe.match(line);
            if (m.hasMatch()) totalKb = m.captured(1).toLongLong();
        } else if (line.startsWith(QStringLiteral("MemAvailable:"))) {
            const auto m = numRe.match(line);
            if (m.hasMatch()) availKb = m.captured(1).toLongLong();
        }
    }
    if (totalKb > 0 && availKb >= 0 && availKb <= totalKb) {
        out.ramTotalMb = totalKb / 1024;
        out.ramUsedMb = (totalKb - availKb) / 1024;
    }
}

double AndroidPerformanceAdapter::parseSystemCpuPercent(const QString &dumpsysCpuInfoText)
{
    // Parse ONLY system-wide TOTAL line (e.g. "42.5% TOTAL: 25% user + 17.5% kernel")
    // Never confuse per-process CPU lines with system-wide CPU usage.
    static const QRegularExpression totalRe(QStringLiteral(R"(^\s*(\d+(?:\.\d+)?)%\s+TOTAL:)"),
                                            QRegularExpression::MultilineOption);
    const auto m = totalRe.match(dumpsysCpuInfoText);
    if (!m.hasMatch()) {
        return -1.0;
    }
    bool ok = false;
    const double pct = m.captured(1).toDouble(&ok);
    return (ok && pct >= 0.0 && pct <= 100.0) ? pct : -1.0;
}

qint64 AndroidPerformanceAdapter::parseUptimeSeconds(const QString &procUptimeText)
{
    const QString first = procUptimeText.trimmed().section(QLatin1Char(' '), 0, 0);
    bool ok = false;
    const double secs = first.toDouble(&ok);
    return (ok && secs >= 0.0) ? static_cast<qint64>(secs) : -1;
}

void AndroidPerformanceAdapter::cancel()
{
    ++m_generation;
    m_callback = nullptr;
    if (m_runner) m_runner->cancel();
}

void AndroidPerformanceAdapter::fetchSnapshot(const QString &deviceId,
                                              const QString &adbSerial,
                                              FetchCallback callback)
{
    const QString bin = m_runner->findExecutable(QStringLiteral("adb"));
    if (bin.isEmpty()) {
        if (callback) callback({false, true, {}, QStringLiteral("ADB aracı sistemde bulunamadı.")});
        return;
    }

    const quint64 gen = ++m_generation;
    m_bin = bin;
    m_serial = adbSerial;
    m_working = PerformanceSnapshot{};
    m_working.deviceId = deviceId;
    m_working.source = QStringLiteral("adb");
    m_working.sampledAtUtc = QDateTime::currentDateTimeUtc();
    m_successCount = 0;
    m_lastErr.clear();
    m_callback = std::move(callback);

    runStep(gen, 0);
}

void AndroidPerformanceAdapter::runStep(quint64 gen, int stepIndex)
{
    if (gen != m_generation) {
        return;
    }
    if (stepIndex >= 4) {
        FetchCallback cb = std::move(m_callback);
        if (cb) {
            if (m_successCount > 0) {
                cb({true, false, m_working, {}});
            } else {
                cb({false, false, m_working,
                    m_lastErr.isEmpty() ? QStringLiteral("Android performans verisi alınamadı.") : m_lastErr});
            }
        }
        return;
    }

    QStringList args;
    if (stepIndex == 0) {
        args = {QStringLiteral("-s"), m_serial, QStringLiteral("shell"), QStringLiteral("dumpsys"), QStringLiteral("battery")};
    } else if (stepIndex == 1) {
        args = {QStringLiteral("-s"), m_serial, QStringLiteral("shell"), QStringLiteral("cat"), QStringLiteral("/proc/meminfo")};
    } else if (stepIndex == 2) {
        args = {QStringLiteral("-s"), m_serial, QStringLiteral("shell"), QStringLiteral("dumpsys"), QStringLiteral("cpuinfo")};
    } else {
        args = {QStringLiteral("-s"), m_serial, QStringLiteral("shell"), QStringLiteral("cat"), QStringLiteral("/proc/uptime")};
    }

    m_runner->runAsync(m_bin, args, 8000, [this, gen, stepIndex](const ProcessRunResult &pr) {
        if (gen != m_generation) {
            return;
        }
        if (pr.cancelled) {
            FetchCallback cb = std::move(m_callback);
            if (cb) cb({false, false, m_working, pr.errorString});
            return;
        }
        if (pr.started && !pr.timedOut && pr.exitCode == 0) {
            ++m_successCount;
            if (stepIndex == 0) {
                parseBatteryOutput(pr.stdOut, m_working);
            } else if (stepIndex == 1) {
                parseMemInfoOutput(pr.stdOut, m_working);
            } else if (stepIndex == 2) {
                m_working.cpuPercent = parseSystemCpuPercent(pr.stdOut);
            } else {
                m_working.uptimeSeconds = parseUptimeSeconds(pr.stdOut);
            }
        } else {
            m_lastErr = pr.stdErr.trimmed().isEmpty() ? pr.errorString : pr.stdErr.trimmed();
        }
        runStep(gen, stepIndex + 1);
    });
}

} // namespace zethropol::devicecenter
