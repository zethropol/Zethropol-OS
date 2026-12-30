#include "controls/AgentRemoteControlService.h"
#include "core/DeviceRegistry.h"
#include "core/PermissionPolicy.h"

#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::devicecenter;

class DeviceCenterControlsTest : public QObject {
    Q_OBJECT

private slots:
    void failClosedPermissionAndActionValidation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        DeviceRegistry reg(dir.path());
        DeviceRecord dev;
        dev.displayName = QStringLiteral("Galaxy A04s");
        dev.platform = DevicePlatform::Android;
        dev.trustState = TrustState::Trusted;
        dev.identityEvidences.append({
            IdentityEvidenceTier::TrustedUnique,
            QStringLiteral("agent_client_device_id"),
            QStringLiteral("22222222-2222-4222-8222-222222222222"),
            QStringLiteral("agent"),
            QDateTime::currentDateTimeUtc()
        });
        QString devId;
        QVERIFY(reg.addDevice(dev, &devId).isOk());

        AgentRemoteControlService svc(&reg, nullptr);

        // 1. Default fail-closed: Capability::RemoteControl is false
        QCOMPARE(svc.sendAction(devId, QStringLiteral("set_flashlight"), {{QStringLiteral("enabled"), true}}).code,
                 DeviceErrorCode::AuthenticationFailed);

        // 2. Grant RemoteControl -> invalid action rejected
        QVERIFY(reg.grantPermission(devId, Capability::RemoteControl).isOk());
        QCOMPARE(svc.sendAction(devId, QStringLiteral("nonexistent_action")).code,
                 DeviceErrorCode::InvalidArgument);

        // 3. Valid action without connected dispatcher fails cleanly with NotFound
        QCOMPARE(svc.sendAction(devId, QStringLiteral("ring_device"), {{QStringLiteral("durationSeconds"), 15}}).code,
                 DeviceErrorCode::NotFound);

        // 4. All 11 roadmap actions map cleanly to/from proto enum
        const QStringList actions = {
            QStringLiteral("get_state"),
            QStringLiteral("lock_screen"),
            QStringLiteral("wake_screen"),
            QStringLiteral("set_volume"),
            QStringLiteral("set_dnd"),
            QStringLiteral("set_flashlight"),
            QStringLiteral("battery_saver"),
            QStringLiteral("get_location"),
            QStringLiteral("ring_device"),
            QStringLiteral("stop_ring"),
            QStringLiteral("capture_screenshot")
        };
        for (const QString &a : actions) {
            const int protoVal = AgentRemoteControlService::protoActionFromName(a);
            QVERIFY(protoVal != 0);
            QCOMPARE(AgentRemoteControlService::actionNameFromProto(protoVal), a);
        }
    }
};

QTEST_MAIN(DeviceCenterControlsTest)
#include "DeviceCenterControlsTest.moc"
