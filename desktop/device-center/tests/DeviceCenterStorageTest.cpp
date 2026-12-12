#include "core/DeviceRegistry.h"
#include "storage/AndroidStorageAdapter.h"
#include "storage/IOSStorageAdapter.h"
#include "storage/StorageManager.h"
#include "transports/AdbAdapter.h"
#include "transports/ConnectionManager.h"
#include "transports/IProcessRunner.h"

#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

namespace {

class StorageMockRunner final : public IProcessRunner {
public:
    explicit StorageMockRunner(QObject *parent = nullptr) : IProcessRunner(parent) {}

    QString bin = QStringLiteral("/usr/bin/adb");
    ProcessRunResult next{true, false, false, 0, {}, {}, {}};

    QString findExecutable(const QString &) const override { return bin; }
    bool isRunning() const override { return false; }
    void runAsync(const QString &, const QStringList &, int, Callback cb) override
    {
        if (cb) cb(next);
    }
    void cancel() override {}
};

} // namespace

class DeviceCenterStorageTest : public QObject {
    Q_OBJECT

private slots:
    void androidAndIosParsingMissingToolAndSandboxLimits()
    {
        // 1. Android df parsing
        bool dfOk = false;
        const auto aSum = AndroidStorageAdapter::parseDfOutput(
            QStringLiteral("d1"),
            QStringLiteral("Filesystem 1K-blocks Used Available Use% Mounted on\n/dev/dm-5 100000 60000 40000 60% /data\n"),
            &dfOk);
        QVERIFY(dfOk);
        QCOMPARE(aSum.totalBytes, 100000LL * 1024);
        QCOMPARE(aSum.usedBytes, 60000LL * 1024);
        QCOMPARE(aSum.freeBytes, 40000LL * 1024);
        QCOMPARE(qRound(aSum.usagePercent), 60);

        // 2. Android ls parsing skips symlinks and classifies media/temp
        const auto files = AndroidStorageAdapter::parseLsOutput(
            QStringLiteral("/sdcard/Download"),
            QStringLiteral(
                "total 100\n"
                "-rw-rw---- 1 u0_a1 media_rw 80000000 2026-12-01 10:00 movie.mp4\n"
                "-rw-rw---- 1 u0_a1 media_rw 1024 2026-12-01 10:00 cache.tmp\n"
                "lrwxrwxrwx 1 u0_a1 media_rw 12 2026-12-01 10:00 evil -> /etc/passwd\n"));
        QCOMPARE(files.size(), 2);
        QCOMPARE(files[0].category, QStringLiteral("media"));
        QCOMPARE(files[1].category, QStringLiteral("temp"));

        // 3. iOS disk_usage parsing & sandbox limits
        bool iosOk = false;
        const auto iSum = IOSStorageAdapter::parseDiskUsageOutput(
            QStringLiteral("ios1"),
            QStringLiteral("TotalDataCapacity: 128000000000\nTotalDataAvailable: 32000000000\n"),
            &iosOk);
        QVERIFY(iosOk);
        QCOMPARE(iSum.usedBytes, 96000000000LL);
        QCOMPARE(qRound(iSum.usagePercent), 75);

        StorageMockRunner missingRunner;
        missingRunner.bin.clear();
        IOSStorageAdapter iosAd(&missingRunner);
        QVERIFY(!iosAd.capabilities().canListFiles);
        QVERIFY(!iosAd.capabilities().canDeleteUserFiles);
        bool missCalled = false;
        iosAd.fetchSummary(QStringLiteral("ios1"), QStringLiteral("UDID1"), [&](const StorageSummaryResult &r) {
            missCalled = true;
            QVERIFY(!r.success);
            QVERIFY(r.toolMissing);
        });
        QVERIFY(missCalled);
    }

    void cleanupSuggestionsDeleteConfirmationSystemPathProtectionAndIsolation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());

        DeviceRecord d1;
        d1.displayName = QStringLiteral("Android Phone");
        d1.platform = DevicePlatform::Android;
        d1.preferredTransport = TransportType::Adb;
        d1.trustState = TrustState::Trusted;
        d1.connections.append({TransportType::Adb, QStringLiteral("SER1"), QStringLiteral("USB"), true, {}, {}});
        QString id1;
        QVERIFY(reg.addDevice(d1, &id1).isOk());

        DeviceRecord d2;
        d2.displayName = QStringLiteral("iPhone");
        d2.platform = DevicePlatform::IOS;
        d2.preferredTransport = TransportType::IosUsb;
        d2.trustState = TrustState::Trusted;
        d2.connections.append({TransportType::IosUsb, QStringLiteral("UDID1"), QStringLiteral("USB"), true, {}, {}});
        QString id2;
        QVERIFY(reg.addDevice(d2, &id2).isOk());

        StorageMockRunner discRunner;
        discRunner.next = {true, false, false, 0, QStringLiteral("List of devices attached\nSER1 device usb:1-1\n"), {}, {}};
        AdbAdapter adbDisc(&discRunner);
        ConnectionManager connMgr(&reg);
        connMgr.registerAdapter(&adbDisc);
        connMgr.discoverAll();

        StorageMockRunner androidRunner;
        androidRunner.next = {true, false, false, 0,
                              QStringLiteral("-rw-rw---- 1 u0_a1 media_rw 90000000 2026-12-01 10:00 big.mp4\n"), {}, {}};
        AndroidStorageAdapter androidAd(&androidRunner);

        StorageManager sm(&reg, &connMgr);
        sm.registerAdapter(DevicePlatform::Android, &androidAd);

        sm.refreshFiles(id1, QStringLiteral("/sdcard/Download"));
        QCOMPARE(sm.filesForDevice(id1).size(), 1);
        QCOMPARE(sm.filesForDevice(id2).size(), 0); // isolated!

        // Cleanup suggestions identify big file with irreversible warning (never auto-deletes)
        const auto suggestions = sm.cleanupSuggestions(id1, 50LL * 1024 * 1024);
        QCOMPARE(suggestions.size(), 1);
        QVERIFY(!suggestions.first().warning.isEmpty());

        // Delete requires explicit user confirmation, rejects traversal & system paths
        QCOMPARE(sm.deleteUserFile(id1, QStringLiteral("/sdcard/Download/big.mp4"), false).code, DeviceErrorCode::InvalidArgument);
        QCOMPARE(sm.deleteUserFile(id1, QStringLiteral("/system/priv-app/foo.apk"), true).code, DeviceErrorCode::InvalidArgument);
        QCOMPARE(sm.deleteUserFile(id1, QStringLiteral("/sdcard/../system/foo"), true).code, DeviceErrorCode::InvalidArgument);
        QVERIFY(sm.deleteUserFile(id1, QStringLiteral("/sdcard/Download/big.mp4"), true).isOk());

        // iOS file deletion rejected cleanly by capabilities
        QCOMPARE(sm.deleteUserFile(id2, QStringLiteral("/sdcard/foo"), true).code, DeviceErrorCode::UnsupportedCapability);
    }
};

QTEST_MAIN(DeviceCenterStorageTest)
#include "DeviceCenterStorageTest.moc"
