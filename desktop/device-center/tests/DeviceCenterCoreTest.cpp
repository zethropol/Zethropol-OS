#include "core/DeviceRegistry.h"
#include "core/DeviceStore.h"
#include "core/DeviceTypes.h"
#include "core/PermissionPolicy.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

class DeviceCenterCoreTest : public QObject {
    Q_OBJECT

private slots:
    void addRemoveAndUniqueDeviceId()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        DeviceRegistry reg(dir.path());
        DeviceRecord phone;
        phone.displayName = QStringLiteral("Samsung A04S");
        phone.type = DeviceType::Phone;
        phone.preferredTransport = TransportType::KdeConnect;

        QString assignedId;
        QVERIFY(reg.addDevice(phone, &assignedId).isOk());
        QVERIFY(!assignedId.isEmpty());
        QCOMPARE(reg.count(), 1);

        // Duplicate explicit deviceId must be rejected
        DeviceRecord dup = phone;
        dup.deviceId = assignedId;
        const DeviceError dupErr = reg.addDevice(dup);
        QCOMPARE(dupErr.code, DeviceErrorCode::DuplicateDevice);
        QCOMPARE(reg.count(), 1);

        // Lookup and remove
        const auto found = reg.findByDeviceId(assignedId);
        QVERIFY(found.has_value());
        QCOMPARE(found->displayName, QStringLiteral("Samsung A04S"));
        QCOMPARE(found->autoSwitchTransport, false);

        QVERIFY(reg.removeDevice(assignedId).isOk());
        QCOMPARE(reg.count(), 0);
        QVERIFY(!reg.findByDeviceId(assignedId).has_value());
    }

    void multipleTransportsUnderSingleDeviceAndDuplicatePhysicalPrevention()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        DeviceRegistry reg(dir.path());
        DeviceRecord phone;
        phone.displayName = QStringLiteral("Samsung A04S");
        phone.type = DeviceType::Phone;
        phone.connections.append({TransportType::KdeConnect, QStringLiteral("kde_a04s_01"), QStringLiteral("Ev Wi-Fi"), true, {}, {}});

        QString id;
        QVERIFY(reg.addDevice(phone, &id).isOk());

        // Link Tailscale and ADB under the same transport-independent deviceId
        QVERIFY(reg.linkConnection(id, {TransportType::Tailscale, QStringLiteral("100.64.0.47"), QStringLiteral("Tailscale"), true, {}, {}}).isOk());
        QVERIFY(reg.linkConnection(id, {TransportType::Adb, QStringLiteral("R58T123456"), QStringLiteral("USB ADB"), true, {}, {}}).isOk());

        const auto rec = reg.findByDeviceId(id);
        QVERIFY(rec.has_value());
        QCOMPARE(rec->connections.size(), 3);
        QVERIFY(reg.findByTransportId(TransportType::Adb, QStringLiteral("R58T123456")).has_value());

        // Attempting to register another device with an already-bound transport ID must fail
        DeviceRecord duplicatePhysical;
        duplicatePhysical.displayName = QStringLiteral("Duplicate Phone");
        duplicatePhysical.type = DeviceType::Phone;
        duplicatePhysical.connections.append({TransportType::Tailscale, QStringLiteral("100.64.0.47"), QString(), true, {}, {}});
        QCOMPARE(reg.addDevice(duplicatePhysical).code, DeviceErrorCode::DuplicateDevice);
        QCOMPARE(reg.count(), 1);
    }

    void jsonPersistenceSeparateConfigAndAtomicWriteErrors()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        DeviceRegistry reg(dir.path());
        DeviceRecord laptop;
        laptop.displayName = QStringLiteral("Lenovo G50-80");
        laptop.type = DeviceType::Laptop;
        laptop.preferredTransport = TransportType::Tailscale;
        laptop.connections.append({TransportType::Tailscale, QStringLiteral("100.64.0.10"), QStringLiteral("Tailscale"), true, {}, {}});

        QString laptopId;
        QVERIFY(reg.addDevice(laptop, &laptopId).isOk());

        // Save application config separately from registry
        DeviceCenterConfig cfg;
        cfg.discoveryIntervalSeconds = 25;
        QVERIFY(reg.store().saveConfig(cfg).isOk());
        QVERIFY(QFile::exists(reg.store().registryFilePath()));
        QVERIFY(QFile::exists(reg.store().configFilePath()));

        // Reload in a fresh registry instance
        DeviceRegistry reloaded(dir.path());
        QVERIFY(reloaded.reload().isOk());
        QCOMPARE(reloaded.count(), 1);
        const auto found = reloaded.findByDeviceId(laptopId);
        QVERIFY(found.has_value());
        QCOMPARE(found->type, DeviceType::Laptop);
        QCOMPARE(found->preferredTransport, TransportType::Tailscale);
        QCOMPARE(found->connections.size(), 1);

        DeviceError cfgErr;
        const DeviceCenterConfig loadedCfg = reloaded.store().loadConfig(&cfgErr);
        QVERIFY(cfgErr.isOk());
        QCOMPARE(loadedCfg.discoveryIntervalSeconds, 25);
        QCOMPARE(loadedCfg.localOnly, true);

        // Atomic write error when target path is a directory
        QTemporaryDir badDir;
        QVERIFY(badDir.isValid());
        QVERIFY(QDir(badDir.path()).mkdir(QStringLiteral("registry.json")));
        DeviceStore badStore(badDir.path());
        const DeviceError writeErr = badStore.saveRegistry({laptop});
        QCOMPARE(writeErr.code, DeviceErrorCode::StorageWriteError);
    }

    void schemaVersionMismatchAndCorruptedDataHandling()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceStore store(dir.path());

        // 1. Corrupted JSON
        {
            QFile f(store.registryFilePath());
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write("{broken json");
        }
        DeviceError err;
        const auto corruptRes = store.loadRegistry(&err);
        QVERIFY(corruptRes.isEmpty());
        QCOMPARE(err.code, DeviceErrorCode::CorruptedData);

        // 2. Incompatible schema version
        {
            QFile f(store.registryFilePath());
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(QJsonDocument(QJsonObject{
                {QStringLiteral("schemaVersion"), 99},
                {QStringLiteral("devices"), QJsonArray{}}
            }).toJson());
        }
        const auto verRes = store.loadRegistry(&err);
        QVERIFY(verRes.isEmpty());
        QCOMPARE(err.code, DeviceErrorCode::UnsupportedSchemaVersion);
    }

    void perDeviceIndependentPermissionsAndRevocation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        DeviceRegistry reg(dir.path());
        QString id1, id2;
        DeviceRecord d1;
        d1.displayName = QStringLiteral("Phone A");
        d1.type = DeviceType::Phone;
        DeviceRecord d2;
        d2.displayName = QStringLiteral("Tablet B");
        d2.type = DeviceType::Tablet;
        QVERIFY(reg.addDevice(d1, &id1).isOk());
        QVERIFY(reg.addDevice(d2, &id2).isOk());

        // Least-privilege default: all false
        const auto p1 = reg.findByDeviceId(id1)->permissions;
        QVERIFY(!PermissionPolicy::isGranted(p1, Capability::Notifications));
        QVERIFY(!PermissionPolicy::isGranted(p1, Capability::FileTransfer));
        QVERIFY(!PermissionPolicy::isGranted(p1, Capability::ScreenMirroring));

        // Unsupported capabilities must be rejected
        QCOMPARE(reg.grantPermission(id1, Capability::ScreenMirroring).code, DeviceErrorCode::UnsupportedCapability);
        QCOMPARE(reg.grantPermission(id1, Capability::RemoteInput).code, DeviceErrorCode::UnsupportedCapability);

        // Grant on device 1 only -> device 2 remains untouched
        QVERIFY(reg.grantPermission(id1, Capability::Notifications).isOk());
        QVERIFY(reg.grantPermission(id1, Capability::FileTransfer).isOk());
        QVERIFY(PermissionPolicy::isGranted(reg.findByDeviceId(id1)->permissions, Capability::Notifications));
        QVERIFY(!PermissionPolicy::isGranted(reg.findByDeviceId(id2)->permissions, Capability::Notifications));

        // Revoke single permission and persist
        QVERIFY(reg.revokePermission(id1, Capability::FileTransfer).isOk());
        DeviceRegistry reloaded(dir.path());
        QVERIFY(reloaded.reload().isOk());
        QVERIFY(PermissionPolicy::isGranted(reloaded.findByDeviceId(id1)->permissions, Capability::Notifications));
        QVERIFY(!PermissionPolicy::isGranted(reloaded.findByDeviceId(id1)->permissions, Capability::FileTransfer));

        // Revoke all
        QVERIFY(reloaded.revokeAllPermissions(id1).isOk());
        QVERIFY(!PermissionPolicy::isGranted(reloaded.findByDeviceId(id1)->permissions, Capability::Notifications));
    }
};

QTEST_MAIN(DeviceCenterCoreTest)
#include "DeviceCenterCoreTest.moc"
