#include "core/DeviceRegistry.h"
#include "performance/AndroidPerformanceAdapter.h"
#include "performance/IOSPerformanceAdapter.h"
#include "performance/PerformanceAnalyzer.h"
#include "performance/PerformanceManager.h"
#include "transports/AdbAdapter.h"
#include "transports/ConnectionManager.h"
#include "transports/IProcessRunner.h"

#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

namespace {

class PerfMockRunner final : public IProcessRunner {
public:
    explicit PerfMockRunner(QObject *parent = nullptr) : IProcessRunner(parent) {}

    QString bin = QStringLiteral("/usr/bin/adb");
    ProcessRunResult next{true, false, false, 0, {}, {}, {}};
    QList<ProcessRunResult> queue;

    QString findExecutable(const QString &) const override { return bin; }
    bool isRunning() const override { return false; }
    void runAsync(const QString &, const QStringList &, int, Callback cb) override
    {
        if (cb) {
            if (!queue.isEmpty()) {
                const ProcessRunResult r = queue.takeFirst();
                cb(r);
            } else {
                cb(next);
            }
        }
    }
    void cancel() override {}
};

} // namespace

class DeviceCenterPerformanceTest : public QObject {
    Q_OBJECT

private slots:
    void androidAndIosParsingTemperatureSeparationAndMissingTool()
    {
        // Android battery + batteryTempC (separate from socTempC)
        PerformanceSnapshot snap;
        AndroidPerformanceAdapter::parseBatteryOutput(
            QStringLiteral("  level: 78\n  status: 2\n  temperature: 365\n"), snap);
        QCOMPARE(snap.batteryPercent, 78);
        QVERIFY(snap.batteryChargingKnown && snap.batteryCharging);
        QCOMPARE(snap.batteryTempC, 36.5);
        QCOMPARE(snap.socTempC, -1.0); // kept separate!
        QCOMPARE(snap.tempSource, QStringLiteral("android_battery"));

        // Android MemInfo
        AndroidPerformanceAdapter::parseMemInfoOutput(
            QStringLiteral("MemTotal:        4096000 kB\nMemAvailable:    1024000 kB\n"), snap);
        QCOMPARE(snap.ramTotalMb, 4000);
        QCOMPARE(snap.ramUsedMb, 3000);

        // Android system-wide CPU (ignores per-process lines if no TOTAL line)
        QCOMPARE(AndroidPerformanceAdapter::parseSystemCpuPercent(
                     QStringLiteral("  12% 1234/com.app: 8% user + 4% kernel\n42.5% TOTAL: 25% user + 17.5% kernel\n")),
                 42.5);
        QCOMPARE(AndroidPerformanceAdapter::parseSystemCpuPercent(
                     QStringLiteral("  12% 1234/com.app: 8% user + 4% kernel\n")),
                 -1.0);

        // Android uptime
        QCOMPARE(AndroidPerformanceAdapter::parseUptimeSeconds(QStringLiteral("12345.67 9876.54")), 12345);

        // iOS battery parsing (CPU/RAM/temp remain unsupported)
        bool iosOk = false;
        const auto iosSnap = IOSPerformanceAdapter::parseBatteryOutput(
            QStringLiteral("ios1"),
            QStringLiteral("BatteryCurrentCapacity: 64\nBatteryIsCharging: false\n"),
            &iosOk);
        QVERIFY(iosOk);
        QCOMPARE(iosSnap.batteryPercent, 64);
        QVERIFY(iosSnap.batteryChargingKnown && !iosSnap.batteryCharging);
        QCOMPARE(iosSnap.cpuPercent, -1.0);
        QCOMPARE(iosSnap.ramTotalMb, -1);

        // Missing tool -> clean error
        PerfMockRunner missingRunner;
        missingRunner.bin.clear();
        IOSPerformanceAdapter iosAd(&missingRunner);
        bool called = false;
        iosAd.fetchSnapshot(QStringLiteral("ios1"), QStringLiteral("UDID1"), [&](const PerformanceFetchResult &r) {
            called = true;
            QVERIFY(!r.success);
            QVERIFY(r.toolMissing);
        });
        QVERIFY(called);
    }

    void slidingWindowSpikeFilterStaleProtectionBufferCapAndIsolation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager connMgr(&reg);
        PerformanceManager pm(&reg, &connMgr);

        // Untrusted device rejected
        DeviceRecord untrusted;
        untrusted.displayName = QStringLiteral("Untrusted");
        untrusted.platform = DevicePlatform::Android;
        untrusted.trustState = TrustState::Untrusted;
        QString untrustedId;
        QVERIFY(reg.addDevice(untrusted, &untrustedId).isOk());
        QCOMPARE(pm.sampleNow(untrustedId).code, DeviceErrorCode::AuthenticationFailed);

        // Single CPU spike MUST NOT trigger HIGH_CPU alert (consecutiveSamplesRequired = 3)
        PerformanceSnapshot s1;
        s1.deviceId = QStringLiteral("dev-A");
        s1.cpuPercent = 95.0;
        pm.recordSample(s1);
        QVERIFY(pm.analyzeDevice(QStringLiteral("dev-A")).alerts.isEmpty());

        // 3 consecutive high CPU samples -> triggers HIGH_CPU + recommendation
        pm.recordSample(s1);
        pm.recordSample(s1);
        const auto analysis = pm.analyzeDevice(QStringLiteral("dev-A"));
        QCOMPARE(analysis.alerts.size(), 1);
        QCOMPARE(analysis.alerts.first().code, QStringLiteral("HIGH_CPU"));
        QCOMPARE(analysis.recommendations.size(), 1);

        // Stale sample MUST NOT generate new critical alerts
        PerformanceSnapshot stale = s1;
        stale.batteryPercent = 5;
        stale.isStale = true;
        pm.recordSample(stale);
        QVERIFY(pm.analyzeDevice(QStringLiteral("dev-A")).alerts.isEmpty());

        // Ring buffer capped at 30 samples per device; dev-B remains isolated
        for (int i = 0; i < 40; ++i) {
            PerformanceSnapshot x;
            x.deviceId = QStringLiteral("dev-A");
            x.cpuPercent = 20.0;
            pm.recordSample(x);
        }
        QCOMPARE(pm.samplesForDevice(QStringLiteral("dev-A")).size(), PerformanceManager::kMaxSamplesPerDevice);
        QCOMPARE(pm.samplesForDevice(QStringLiteral("dev-B")).size(), 0);

        pm.cancelAll();
    }

    void androidFourStepChainWithPartialFailurePreservesOtherMetrics()
    {
        PerfMockRunner runner;
        runner.queue = {
            // 1) dumpsys battery -> OK
            {true, false, false, 0, QStringLiteral("level: 85\nstatus: 3\ntemperature: 320\n"), {}, {}},
            // 2) /proc/meminfo -> OK
            {true, false, false, 0, QStringLiteral("MemTotal: 4096000 kB\nMemAvailable: 2048000 kB\n"), {}, {}},
            // 3) dumpsys cpuinfo -> FAILS (partial failure!)
            {true, false, false, 1, {}, QStringLiteral("permission denied"), {}},
            // 4) /proc/uptime -> OK
            {true, false, false, 0, QStringLiteral("3600.5 1200.0\n"), {}, {}}
        };
        AndroidPerformanceAdapter adapter(&runner);
        bool done = false;
        PerformanceFetchResult res;
        adapter.fetchSnapshot(QStringLiteral("dev-1"), QStringLiteral("SER1"), [&](const PerformanceFetchResult &r) {
            done = true;
            res = r;
        });
        QVERIFY(done);
        QVERIFY(res.success);
        QCOMPARE(res.snapshot.batteryPercent, 85);
        QCOMPARE(res.snapshot.batteryTempC, 32.0);
        QCOMPARE(res.snapshot.ramTotalMb, 4000);
        QCOMPARE(res.snapshot.ramUsedMb, 2000);
        QCOMPARE(res.snapshot.cpuPercent, -1.0); // failed step stays unknown (-1)
        QCOMPARE(res.snapshot.uptimeSeconds, 3600);
    }
};

QTEST_MAIN(DeviceCenterPerformanceTest)
#include "DeviceCenterPerformanceTest.moc"
