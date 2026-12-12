#include "core/DeviceRegistry.h"
#include "notifications/NotificationService.h"
#include "security/SecurityAuditService.h"
#include "transports/ConnectionManager.h"
#include "ui/DeviceCenterController.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

class DeviceCenterSecurityTest : public QObject {
    Q_OBJECT

private:
    static QString addTrustedDevice(DeviceRegistry &reg, const QString &name)
    {
        DeviceRecord d;
        d.displayName = name;
        d.trustState = TrustState::Trusted;
        d.verifiedFingerprint = QStringLiteral("abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789");
        QString id;
        (void)reg.addDevice(d, &id);
        return id;
    }

private slots:
    // 1, 2, 3, 4. Her üç izin türünün verilmesi/iptali, onaysız ret, aynı durumda noOp, başarısızda kayıt yok
    void testPermissionAuditLifecycleAndGuards()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController ctrl(&reg, &conn);

        const QString devId = addTrustedDevice(reg, QStringLiteral("Pixel 9"));

        // Missing user confirmation => rejected, no audit record
        const QVariantMap denied = ctrl.setDevicePermissionConfirmed(devId, QStringLiteral("notifications"), true, false);
        QCOMPARE(denied.value(QStringLiteral("ok")).toBool(), false);
        QCOMPARE(ctrl.notificationService()->history().securityEvents().size(), 0);

        // Grant all 3 permissions with confirmation => 3 security audit events
        for (const QString &cap : {QStringLiteral("notifications"), QStringLiteral("file_transfer"), QStringLiteral("clipboard_sync")}) {
            const QVariantMap r = ctrl.setDevicePermissionConfirmed(devId, cap, true, true);
            QCOMPARE(r.value(QStringLiteral("ok")).toBool(), true);
            QCOMPARE(r.value(QStringLiteral("noOp")).toBool(), false);
            QCOMPARE(r.value(QStringLiteral("auditRecorded")).toBool(), true);
        }
        QCOMPARE(ctrl.notificationService()->history().securityEvents().size(), 3);

        // Re-granting already granted permission => noOp, NO redundant audit record
        const QVariantMap noOp = ctrl.setDevicePermissionConfirmed(devId, QStringLiteral("file_transfer"), true, true);
        QCOMPARE(noOp.value(QStringLiteral("ok")).toBool(), true);
        QCOMPARE(noOp.value(QStringLiteral("noOp")).toBool(), true);
        QCOMPARE(noOp.value(QStringLiteral("auditRecorded")).toBool(), false);
        QCOMPARE(ctrl.notificationService()->history().securityEvents().size(), 3);

        // Revoke all 3 permissions => 3 more audit events (total 6)
        for (const QString &cap : {QStringLiteral("notifications"), QStringLiteral("file_transfer"), QStringLiteral("clipboard_sync")}) {
            const QVariantMap r = ctrl.setDevicePermissionConfirmed(devId, cap, false, true);
            QCOMPARE(r.value(QStringLiteral("ok")).toBool(), true);
            QCOMPARE(r.value(QStringLiteral("auditRecorded")).toBool(), true);
        }
        QCOMPARE(ctrl.notificationService()->history().securityEvents().size(), 6);

        // Non-existent device => fails, no success audit record
        const QVariantMap missing = ctrl.setDevicePermissionConfirmed(QStringLiteral("ghost-dev"), QStringLiteral("notifications"), true, true);
        QCOMPARE(missing.value(QStringLiteral("ok")).toBool(), false);
        QCOMPARE(ctrl.notificationService()->history().securityEvents().size(), 6);
    }

    // 5, 6, 7, 10. Güven iptali, izin/parmak izi temizliği, Revoked->Trusted yasağı, çoklu cihaz izolasyonu, mükerrer olay yok
    void testTrustRevocationIsolationAndNoDuplicates()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController ctrl(&reg, &conn);

        const QString dev1 = addTrustedDevice(reg, QStringLiteral("Device-1"));
        const QString dev2 = addTrustedDevice(reg, QStringLiteral("Device-2"));

        QVERIFY(ctrl.setDevicePermissionConfirmed(dev1, QStringLiteral("file_transfer"), true, true).value(QStringLiteral("ok")).toBool());
        QVERIFY(ctrl.setDevicePermissionConfirmed(dev2, QStringLiteral("file_transfer"), true, true).value(QStringLiteral("ok")).toBool());
        const int beforeRevoke = ctrl.notificationService()->history().securityEvents().size();

        // Revoke without user confirmation => rejected
        QCOMPARE(ctrl.revokeDeviceTrustConfirmed(dev1, false).value(QStringLiteral("ok")).toBool(), false);
        QCOMPARE(reg.findByDeviceId(dev1)->trustState, TrustState::Trusted);

        // Revoke dev1 with confirmation => exactly ONE new security audit event (no NotificationBridge duplicate)
        const QVariantMap revRes = ctrl.revokeDeviceTrustConfirmed(dev1, true);
        QCOMPARE(revRes.value(QStringLiteral("ok")).toBool(), true);
        QCOMPARE(revRes.value(QStringLiteral("auditRecorded")).toBool(), true);
        QCOMPARE(ctrl.notificationService()->history().securityEvents().size(), beforeRevoke + 1);

        // dev1 is Revoked, permissions & verifiedFingerprint cleared
        const auto d1After = reg.findByDeviceId(dev1);
        QVERIFY(d1After.has_value());
        QCOMPARE(d1After->trustState, TrustState::Revoked);
        QVERIFY(d1After->verifiedFingerprint.isEmpty());
        QVERIFY(!PermissionPolicy::isGranted(d1After->permissions, Capability::FileTransfer));

        // Revoked device cannot be granted permissions directly
        QCOMPARE(ctrl.setDevicePermissionConfirmed(dev1, QStringLiteral("file_transfer"), true, true).value(QStringLiteral("ok")).toBool(), false);

        // dev2 completely unaffected
        const auto d2After = reg.findByDeviceId(dev2);
        QVERIFY(d2After.has_value());
        QCOMPARE(d2After->trustState, TrustState::Trusted);
        QVERIFY(PermissionPolicy::isGranted(d2After->permissions, Capability::FileTransfer));
    }

    // 8 & 9. SecuritySensitive redaksiyonu ve normal geçmiş temizliğinin güvenlik günlüğünü etkilememesi
    void testSecurityLogIsolationAndNormalClearSafety()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController ctrl(&reg, &conn);

        const QString devId = addTrustedDevice(reg, QStringLiteral("Phone-A"));
        QVERIFY(ctrl.setDevicePermissionConfirmed(devId, QStringLiteral("notifications"), true, true).value(QStringLiteral("ok")).toBool());
        QCOMPARE(ctrl.notificationService()->history().securityEvents().size(), 1);
        QCOMPARE(ctrl.notificationService()->history().securityEvents().first().privacyClass,
                 NotificationPrivacyClass::SecuritySensitive);

        // Clear normal history => security audit log untouched
        ctrl.clearNormalNotificationHistory();
        QCOMPARE(ctrl.notificationService()->history().securityEvents().size(), 1);
    }

    // 11. Kayıt yazma hatasının (bozuk/korumalı security_events.json) dürüstçe raporlanması
    void testProtectedCorruptSecurityLogReportsAuditWarning()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        // Pre-seed corrupt security_events.json so NotificationStore protects it from overwrite
        {
            QFile f(dir.filePath(QStringLiteral("security_events.json")));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("{ corrupt json !!!");
        }

        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController ctrl(&reg, &conn);

        const QString devId = addTrustedDevice(reg, QStringLiteral("Phone-B"));
        const QVariantMap res = ctrl.setDevicePermissionConfirmed(devId, QStringLiteral("notifications"), true, true);

        // Permission changed in registry, BUT auditRecorded MUST honestly be false with auditWarning!
        QCOMPARE(res.value(QStringLiteral("ok")).toBool(), true);
        QCOMPARE(res.value(QStringLiteral("auditRecorded")).toBool(), false);
        QVERIFY(!res.value(QStringLiteral("auditWarning")).toString().isEmpty());
    }
};

QTEST_MAIN(DeviceCenterSecurityTest)
#include "DeviceCenterSecurityTest.moc"
