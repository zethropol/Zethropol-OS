#include "apps/AdbAppManagementAdapter.h"
#include "apps/AppManager.h"
#include "apps/IOSAppManagementAdapter.h"
#include "core/DeviceRegistry.h"
#include "transports/AdbAdapter.h"
#include "transports/ConnectionManager.h"
#include "transports/IProcessRunner.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

namespace {

class AppMockRunner final : public IProcessRunner {
public:
    explicit AppMockRunner(QObject *parent = nullptr) : IProcessRunner(parent) {}

    QString bin = QStringLiteral("/usr/bin/adb");
    ProcessRunResult next{true, false, false, 0, {}, {}, {}};
    QStringList lastArgs;

    QString findExecutable(const QString &) const override { return bin; }
    bool isRunning() const override { return false; }
    void runAsync(const QString &, const QStringList &args, int, Callback cb) override
    {
        lastArgs = args;
        if (cb) cb(next);
    }
    void cancel() override {}
};

} // namespace

class DeviceCenterAppsTest : public QObject {
    Q_OBJECT

private slots:
    void packageValidationParsingSystemUserSeparationAndMissingAdb()
    {
        // Safe package name validation (blocks shell injection & path traversal)
        QVERIFY(AdbAppManagementAdapter::isValidPackageName(QStringLiteral("com.example.app")));
        QVERIFY(!AdbAppManagementAdapter::isValidPackageName(QStringLiteral("com.example; rm -rf /")));
        QVERIFY(!AdbAppManagementAdapter::isValidPackageName(QStringLiteral("../evil")));

        // Parse real `pm list packages -f` format
        const auto apps = AdbAppManagementAdapter::parsePmListPackagesOutput(
            QStringLiteral("dev-1"),
            QStringLiteral(
                "package:/data/app/~~x/com.zethropol.notes-1/base.apk=com.zethropol.notes\n"
                "package:/system/priv-app/Settings/Settings.apk=com.android.settings\n"));
        QCOMPARE(apps.size(), 2);
        QCOMPARE(apps[0].isSystemApp, false);
        QCOMPARE(apps[1].isSystemApp, true);
        QCOMPARE(apps[0].deviceId, QStringLiteral("dev-1"));

        // Missing ADB tool -> clean error, no fake apps
        AppMockRunner missingRunner;
        missingRunner.bin.clear();
        AdbAppManagementAdapter adapter(&missingRunner);
        bool called = false;
        adapter.listApps(QStringLiteral("dev-1"), QStringLiteral("SER1"), [&](const AppListResult &r) {
            called = true;
            QVERIFY(!r.success);
            QVERIFY(r.toolMissing);
            QVERIFY(r.apps.isEmpty());
        });
        QVERIFY(called);
    }

    void apkInspectionSecurityConfirmationMultiDeviceIsolationAndBatch()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        // Valid ZIP/APK header
        const QString validApk = dir.path() + QStringLiteral("/app.apk");
        {
            QFile f(validApk);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(QByteArray("\x50\x4B\x03\x04" "dummy-apk-payload", 21));
        }
        // Corrupt APK (bad header)
        const QString badApk = dir.path() + QStringLiteral("/corrupt.apk");
        {
            QFile f(badApk);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("not-a-zip");
        }

        const auto okInfo = AppManager::inspectApkFile(validApk);
        QVERIFY(okInfo.valid);
        QVERIFY(okInfo.hasValidZipMagic);
        // Never fakes signature verification!
        QVERIFY(okInfo.signatureStatus.contains(QStringLiteral("Doğrulanmadı")));
        QVERIFY(!AppManager::inspectApkFile(badApk).valid);

        // Setup 2 physical devices: dev1 (Trusted + ADB Connected), dev2 (Trusted + ADB Offline)
        DeviceRegistry reg(dir.path());
        DeviceRecord d1;
        d1.displayName = QStringLiteral("Phone 1");
        d1.platform = DevicePlatform::Android;
        d1.preferredTransport = TransportType::Adb;
        d1.trustState = TrustState::Trusted;
        d1.connections.append({TransportType::Adb, QStringLiteral("SER_1"), QStringLiteral("USB"), true, {}, {}});
        QString id1;
        QVERIFY(reg.addDevice(d1, &id1).isOk());

        DeviceRecord d2;
        d2.displayName = QStringLiteral("Phone 2");
        d2.platform = DevicePlatform::Android;
        d2.preferredTransport = TransportType::Adb;
        d2.trustState = TrustState::Trusted;
        d2.connections.append({TransportType::Adb, QStringLiteral("SER_2"), QStringLiteral("USB"), true, {}, {}});
        QString id2;
        QVERIFY(reg.addDevice(d2, &id2).isOk());

        AppMockRunner discRunner;
        discRunner.next = {true, false, false, 0,
                           QStringLiteral("List of devices attached\nSER_1 device usb:1-1\nSER_2 offline\n"), {}, {}};
        AdbAdapter adbDisc(&discRunner);
        ConnectionManager connMgr(&reg);
        connMgr.registerAdapter(&adbDisc);
        connMgr.discoverAll();

        AppMockRunner appRunner;
        appRunner.next = {true, false, false, 0,
                          QStringLiteral(
                              "package:/data/app/com.example.chat/base.apk=com.example.chat\n"
                              "package:/system/app/Clock/Clock.apk=com.android.deskclock\n"),
                          {}, {}};
        AdbAppManagementAdapter appAdapter(&appRunner);
        AppManager appMgr(&reg, &connMgr, &appAdapter);

        // Refresh dev1 succeeds; dev2 (offline) fails cleanly
        appMgr.refreshAppsForDevice(id1);
        appMgr.refreshAppsForDevice(id2);
        QCOMPARE(appMgr.appsForDevice(id1).size(), 2);
        QCOMPARE(appMgr.appsForDevice(id1, QString(), QStringLiteral("user")).size(), 1);
        QCOMPARE(appMgr.appsForDevice(id1, QString(), QStringLiteral("system")).size(), 1);
        QCOMPARE(appMgr.appsForDevice(id2).size(), 0); // isolated!

        // Uninstall requires explicit user confirmation; system app requires extra warning confirmation
        QCOMPARE(appMgr.uninstallApp(id1, QStringLiteral("com.example.chat"), false).code, DeviceErrorCode::InvalidArgument);
        QCOMPARE(appMgr.uninstallApp(id1, QStringLiteral("com.android.deskclock"), true, false).code, DeviceErrorCode::InvalidArgument);
        QVERIFY(appMgr.uninstallApp(id1, QStringLiteral("com.example.chat"), true).isOk());

        // APK install requires confirmation & valid APK
        QCOMPARE(appMgr.installApk(id1, validApk, false).code, DeviceErrorCode::InvalidArgument);
        QCOMPARE(appMgr.installApk(id1, badApk, true).code, DeviceErrorCode::InvalidArgument);
        QVERIFY(appMgr.installApk(id1, validApk, true).isOk());

        // Batch uninstall across dev1 (online) + dev2 (offline) reports independent per-device results
        const auto batchRes = appMgr.uninstallAppBatch({id1, id2}, QStringLiteral("com.example.chat"), true);
        QCOMPARE(batchRes.size(), 2);
        QVERIFY(batchRes[0].success);
        QVERIFY(!batchRes[1].success);
    }

    void iosAdapterCapabilitiesParsingCorruptPlistUnsupportedOpsAndIpaSecurity()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        AppMockRunner iosRunner;
        iosRunner.bin.clear(); // Missing ideviceinstaller
        IOSAppManagementAdapter ios(&iosRunner);

        // Capabilities honestly report iOS limits
        const auto caps = ios.capabilities();
        QCOMPARE(caps.platformName, QStringLiteral("iOS"));
        QVERIFY(caps.listInstalledApps);
        QVERIFY(caps.uninstallApp);
        QVERIFY(!caps.launchApp);
        QVERIFY(!caps.disableApp);

        // Missing ideviceinstaller -> clean error, no fake apps
        bool missingCalled = false;
        ios.listApps(QStringLiteral("ios-1"), QStringLiteral("UDID-1"), [&](const AppListResult &r) {
            missingCalled = true;
            QVERIFY(!r.success);
            QVERIFY(r.toolMissing);
            QVERIFY(r.apps.isEmpty());
        });
        QVERIFY(missingCalled);

        // Unsupported iOS operations cleanly rejected
        bool launchRejected = false;
        ios.launchApp(QStringLiteral("ios-1"), QStringLiteral("UDID-1"), QStringLiteral("com.apple.mobilesafari"),
                      [&](const AppOperationResult &r) { launchRejected = !r.success; });
        QVERIFY(launchRejected);

        bool disableRejected = false;
        ios.disableApp(QStringLiteral("ios-1"), QStringLiteral("UDID-1"), QStringLiteral("com.apple.mobilesafari"),
                       [&](const AppOperationResult &r) { disableRejected = !r.success; });
        QVERIFY(disableRejected);

        // Parse real ideviceinstaller CSV output (system vs user separation)
        bool parseOk = false;
        const auto iosApps = IOSAppManagementAdapter::parseIdeviceInstallerListOutput(
            QStringLiteral("ios-1"),
            QStringLiteral(
                "CFBundleIdentifier, CFBundleVersion, CFBundleDisplayName\n"
                "com.apple.mobilesafari, \"604.1\", \"Safari\"\n"
                "com.example.notes, \"2.1.0\", \"Notes\"\n"),
            &parseOk);
        QVERIFY(parseOk);
        QCOMPARE(iosApps.size(), 2);
        // com.apple.* prefix alone MUST NOT be assumed System without explicit metadata
        QCOMPARE(iosApps[0].category, AppCategory::Unknown);
        QCOMPARE(iosApps[1].category, AppCategory::Unknown);
        QCOMPARE(iosApps[1].displayName, QStringLiteral("Notes"));

        // Corrupt XML/plist output rejected
        bool corruptOk = true;
        QVERIFY(IOSAppManagementAdapter::parseIdeviceInstallerListOutput(
                    QStringLiteral("ios-1"), QStringLiteral("<plist><dict><corrupt"), &corruptOk)
                    .isEmpty());
        QVERIFY(!corruptOk);

        // IPA inspection (valid ZIP header vs corrupt)
        const QString validIpa = dir.path() + QStringLiteral("/sample.ipa");
        {
            QFile f(validIpa);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(QByteArray("\x50\x4B\x03\x04" "ipa-payload", 15));
        }
        const auto ipaInfo = IOSAppManagementAdapter::inspectIpaFile(validIpa);
        QVERIFY(ipaInfo.valid);
        QVERIFY(ipaInfo.signatureStatus.contains(QStringLiteral("Doğrulanmadı")));
        QVERIFY(!IOSAppManagementAdapter::inspectIpaFile(dir.path() + QStringLiteral("/../bad.ipa")).valid);
    }

    void stage62PlatformRoutingUnknownOsAndMultiPlatformIsolation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager connMgr(&reg);

        // 1. Unknown OS device -> rejected cleanly (no OS guessing!)
        DeviceRecord unknownDev;
        unknownDev.displayName = QStringLiteral("Mystery Device");
        unknownDev.platform = DevicePlatform::Unknown;
        unknownDev.trustState = TrustState::Trusted;
        QString unknownId;
        QVERIFY(reg.addDevice(unknownDev, &unknownId).isOk());

        // 2. Trusted iOS device
        DeviceRecord iosDev;
        iosDev.displayName = QStringLiteral("iPhone 15");
        iosDev.platform = DevicePlatform::IOS;
        iosDev.trustState = TrustState::Trusted;
        iosDev.connections.append({TransportType::Adb, QStringLiteral("UDID-IOS-1"), QStringLiteral("USB"), true, {}, {}});
        QString iosId;
        QVERIFY(reg.addDevice(iosDev, &iosId).isOk());

        AppMockRunner iosRunner;
        iosRunner.bin = QStringLiteral("/usr/bin/ideviceinstaller");
        iosRunner.next = {true, false, false, 0,
                          QStringLiteral("CFBundleIdentifier, CFBundleVersion, CFBundleDisplayName\ncom.example.iosapp, \"1.0\", \"iOS App\"\n"),
                          {}, {}};
        IOSAppManagementAdapter iosAdapter(&iosRunner);

        AppManager mgr(&reg, &connMgr);
        mgr.registerAdapter(DevicePlatform::IOS, &iosAdapter);

        // Unknown OS rejected
        QCOMPARE(mgr.launchApp(unknownId, QStringLiteral("com.example.app")).code, DeviceErrorCode::UnsupportedCapability);

        // iOS routed to IOSAppManagementAdapter
        mgr.refreshAppsForDevice(iosId);
        QCOMPARE(mgr.appsForDevice(iosId).size(), 1);
        QCOMPARE(mgr.appsForDevice(unknownId).size(), 0); // isolated!

        // iOS capabilities gate: launchApp & disableApp rejected cleanly
        QCOMPARE(mgr.launchApp(iosId, QStringLiteral("com.example.iosapp")).code, DeviceErrorCode::UnsupportedCapability);
        QCOMPARE(mgr.disableApp(iosId, QStringLiteral("com.example.iosapp"), true, true).code, DeviceErrorCode::UnsupportedCapability);

        // Unknown category iOS app requires extra risk confirmation before uninstall
        QCOMPARE(mgr.uninstallApp(iosId, QStringLiteral("com.example.iosapp"), true, false).code, DeviceErrorCode::InvalidArgument);
        QVERIFY(mgr.uninstallApp(iosId, QStringLiteral("com.example.iosapp"), true, true).isOk());
    }
};

QTEST_MAIN(DeviceCenterAppsTest)
#include "DeviceCenterAppsTest.moc"
