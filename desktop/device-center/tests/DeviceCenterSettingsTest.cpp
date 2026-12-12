#include "core/DeviceRegistry.h"
#include "history/ActivityHistoryService.h"
#include "notifications/NotificationService.h"
#include "settings/SettingsService.h"
#include "transports/ConnectionManager.h"
#include "tray/NullTrayAdapter.h"
#include "tray/TrayController.h"
#include "ui/DeviceCenterController.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

class DeviceCenterSettingsTest : public QObject {
    Q_OBJECT

private slots:
    // 1, 2, 7. Varsayılan değerler, JSON kaydetme/yeniden yükleme ve no-op'ta disk yazılmaması
    void testDefaultsSaveReloadAndNoOpSkipsDiskWrite()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        {
            SettingsService svc(nullptr, dir.path());
            QVERIFY(svc.load());
            QCOMPARE(svc.settings().general.defaultWorkspaceTab, QStringLiteral("devices"));
            QCOMPARE(svc.settings().general.historyDefaultViewMode, QStringLiteral("timeline"));
            QCOMPARE(svc.settings().transfer.alwaysConfirmOverwrite, true);
            QCOMPARE(svc.settings().performance.monitoringIntervalSeconds, 5);
            QCOMPARE(svc.settings().advanced.diagnosticsLoggingEnabled, false);
            QCOMPARE(svc.store().writeCount(), 0);

            GeneralSettings gen = svc.settings().general;
            gen.historyDefaultViewMode = QStringLiteral("list");
            QVERIFY(svc.updateGeneral(gen));
            QCOMPARE(svc.store().writeCount(), 1);

            // No-op update MUST NOT write to disk again
            QVERIFY(svc.updateGeneral(gen));
            QCOMPARE(svc.store().writeCount(), 1);
        }

        // Reload in new instance
        {
            SettingsService svc2(nullptr, dir.path());
            QVERIFY(svc2.load());
            QCOMPARE(svc2.settings().general.historyDefaultViewMode, QStringLiteral("list"));
        }
    }

    // 3, 4, 5. Bozuk JSON ve daha yeni şema koruması
    void testCorruptAndNewerSchemaProtected()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray corrupt = "{ invalid json !!";
        {
            QFile f(dir.filePath(QStringLiteral("app_settings.json")));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(corrupt);
        }
        {
            SettingsService svc(nullptr, dir.path());
            QVERIFY(!svc.load());
            QVERIFY(svc.store().isProtectedDueToError());
            GeneralSettings gen = svc.settings().general;
            gen.rememberWindowSize = false;
            QVERIFY(!svc.updateGeneral(gen));

            QFile f(svc.store().settingsFilePath());
            QVERIFY(f.open(QIODevice::ReadOnly));
            QCOMPARE(f.readAll(), corrupt);
        }

        QTemporaryDir dir2;
        QVERIFY(dir2.isValid());
        const QByteArray future = R"({"schemaVersion": 99})";
        {
            QFile f(dir2.filePath(QStringLiteral("app_settings.json")));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(future);
        }
        {
            SettingsService svc(nullptr, dir2.path());
            QVERIFY(!svc.load());
            QVERIFY(svc.store().isProtectedDueToError());
            QVERIFY(!svc.resetToDefaults(true));
            QFile f(svc.store().settingsFilePath());
            QVERIFY(f.open(QIODevice::ReadOnly));
            QCOMPARE(f.readAll(), future);
        }
    }

    // 6. Geçersiz değerlerin reddedilmesi (3-60s aralığı, eşikler, güvensiz yol)
    void testInvalidValuesRejected()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        SettingsService svc(nullptr, dir.path());

        // Interval outside 3..60 rejected
        PerformanceSettings badPerf;
        badPerf.monitoringIntervalSeconds = 1;
        QString err;
        QVERIFY(!svc.updatePerformance(badPerf, &err));
        QVERIFY(!err.isEmpty());

        badPerf.monitoringIntervalSeconds = 120;
        QVERIFY(!svc.updatePerformance(badPerf, &err));

        // Out-of-range CPU threshold rejected
        badPerf = PerformanceSettings{};
        badPerf.cpuHighPercent = 150.0;
        QVERIFY(!svc.updatePerformance(badPerf, &err));

        // Unsafe download directory path traversal rejected
        TransferSettings badTr;
        badTr.defaultDownloadDir = QStringLiteral("/home/Zevor/../../etc");
        QVERIFY(!svc.updateTransfer(badTr, &err));
        QCOMPARE(svc.store().writeCount(), 0);
    }

    // 8, 9, 10. PerformanceManager senkronizasyonu, diğer depoların bağımsızlığı ve Controller entegrasyonu
    void testControllerIntegrationPerformanceSyncAndStoreIsolation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController ctrl(&reg, &conn);

        // Seed security event & notification profile to verify reset does NOT touch them
        NotificationEvent secEv;
        secEv.category = NotificationCategory::Security;
        secEv.severity = NotificationSeverity::Critical;
        secEv.title = QStringLiteral("Güvenlik kaydı");
        ctrl.notificationService()->publish(secEv);
        ctrl.setNotificationProfile(QStringLiteral("silent"));

        // Update performance settings via Controller => syncs to PerformanceManager
        const QVariantMap perfRes = ctrl.updatePerformanceSettings(92.0, 88.0, 20, 50.0, 95.0, 10);
        QCOMPARE(perfRes.value(QStringLiteral("ok")).toBool(), true);
        QCOMPARE(ctrl.performanceManager()->thresholds().cpuHighPercent, 92.0);
        QCOMPARE(ctrl.performanceManager()->thresholds().batteryLowPercent, 20);
        QCOMPARE(ctrl.appSettings().value(QStringLiteral("monitoringIntervalSeconds")).toInt(), 10);

        // Reset without confirmation rejected
        QCOMPARE(ctrl.resetAppSettingsConfirmed(false).value(QStringLiteral("ok")).toBool(), false);

        // Reset with confirmation resets ONLY app_settings.json; security & notification profile untouched!
        QCOMPARE(ctrl.resetAppSettingsConfirmed(true).value(QStringLiteral("ok")).toBool(), true);
        QCOMPARE(ctrl.appSettings().value(QStringLiteral("monitoringIntervalSeconds")).toInt(), 5);
        QCOMPARE(ctrl.notificationService()->history().securityEvents().size(), 1);
        QCOMPARE(ctrl.activeNotificationProfile(), QStringLiteral("silent"));
    }

    // Stage 12.4: Full restart simulation across all 5 stores + single-source-of-truth + reset byte-for-byte isolation
    void testFullRestartPersistenceAndSixStoreResetIsolation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        auto readBytes = [&](const QString &name) -> QByteArray {
            QFile f(dir.filePath(name));
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray{};
        };

        // --- Session 1: Modify every preference across all stores ---
        {
            DeviceRegistry reg(dir.path());
            ConnectionManager conn(&reg);
            DeviceCenterController ctrl(&reg, &conn);
            NullTrayAdapter trayAdapter;
            TrayController tray(&ctrl, &reg, &conn, &trayAdapter, dir.path());
            tray.initialize();

            // 1. app_settings.json
            QVERIFY(ctrl.updateGeneralSettings(QStringLiteral("interaction"), QStringLiteral("list"), false)
                        .value(QStringLiteral("ok")).toBool());
            QVERIFY(ctrl.updateTransferSettings(dir.path(), false, false)
                        .value(QStringLiteral("ok")).toBool());
            QVERIFY(ctrl.updatePerformanceSettings(91.0, 87.0, 18, 49.0, 93.0, 12)
                        .value(QStringLiteral("ok")).toBool());
            QVERIFY(ctrl.updateAdvancedSettings(true)
                        .value(QStringLiteral("ok")).toBool());

            // 2. workspace.json
            QVERIFY(ctrl.workspaceLayoutModel()->setViewModeFromQml(QStringLiteral("compact")));

            // 3. tray_settings.json
            tray.setMinimizeToTrayOnClose(false);
            tray.setStartMinimizedToTray(true);
            tray.setShowStatusIndicators(false);
            tray.setShowUnreadBadge(false);

            // 4. notification_policy.json
            ctrl.setNotificationProfile(QStringLiteral("do_not_disturb"));
            ctrl.notificationService()->setSoundEnabled(false);
            ctrl.notificationService()->setMaskSensitiveFilenamesInToast(false);

            // 5. registry.json + security_events.json + activity_history.json
            DeviceRecord d;
            d.displayName = QStringLiteral("Restart-Phone");
            d.trustState = TrustState::Trusted;
            QString devId;
            QVERIFY(reg.addDevice(d, &devId).isOk());
            QVERIFY(ctrl.setDevicePermissionConfirmed(devId, QStringLiteral("file_transfer"), true, true)
                        .value(QStringLiteral("ok")).toBool());
            QVERIFY(ctrl.activityHistoryService()->recordFromModule(
                QStringLiteral("Apps"), QStringLiteral("install"), devId,
                ActivityOutcome::Success, QStringLiteral("Test install")));
        }

        // Verify single source of truth: app_settings.json does NOT duplicate tray or notification keys
        const QByteArray appSettingsRaw = readBytes(QStringLiteral("app_settings.json"));
        QVERIFY(!appSettingsRaw.isEmpty());
        QVERIFY(!appSettingsRaw.contains("minimizeToTrayOnClose"));
        QVERIFY(!appSettingsRaw.contains("do_not_disturb"));

        // --- Session 2: Simulated restart -> verify every preference reloaded accurately ---
        {
            DeviceRegistry reg(dir.path());
            QVERIFY(reg.reload().isOk());
            ConnectionManager conn(&reg);
            DeviceCenterController ctrl(&reg, &conn);
            NullTrayAdapter trayAdapter;
            TrayController tray(&ctrl, &reg, &conn, &trayAdapter, dir.path());
            tray.initialize();

            const QVariantMap s = ctrl.appSettings();
            QCOMPARE(s.value(QStringLiteral("defaultWorkspaceTab")).toString(), QStringLiteral("interaction"));
            QCOMPARE(s.value(QStringLiteral("historyDefaultViewMode")).toString(), QStringLiteral("list"));
            QCOMPARE(s.value(QStringLiteral("rememberWindowSize")).toBool(), false);
            QCOMPARE(s.value(QStringLiteral("defaultDownloadDir")).toString(), dir.path());
            QCOMPARE(s.value(QStringLiteral("alwaysConfirmOverwrite")).toBool(), false);
            QCOMPARE(s.value(QStringLiteral("showTransferWindowOnEnqueue")).toBool(), false);
            QCOMPARE(s.value(QStringLiteral("monitoringIntervalSeconds")).toInt(), 12);
            QCOMPARE(s.value(QStringLiteral("diagnosticsLoggingEnabled")).toBool(), true);

            // PerformanceManager synced on startup
            QCOMPARE(ctrl.performanceManager()->thresholds().cpuHighPercent, 91.0);
            QCOMPARE(ctrl.performanceManager()->thresholds().batteryLowPercent, 18);

            // Workspace, Tray, Notification policy all reloaded from their own stores
            QCOMPARE(ctrl.workspaceLayoutModel()->viewMode(), WorkspaceViewMode::Compact);
            QCOMPARE(tray.minimizeToTrayOnClose(), false);
            QCOMPARE(tray.startMinimizedToTray(), true);
            QCOMPARE(tray.showStatusIndicators(), false);
            QCOMPARE(tray.showUnreadBadge(), false);
            QCOMPARE(ctrl.activeNotificationProfile(), QStringLiteral("do_not_disturb"));
            QCOMPARE(ctrl.notificationService()->policy().isSoundEnabled(), false);
            QCOMPARE(ctrl.notificationService()->policy().maskSensitiveFilenamesInToast(), false);

            // Snapshot other stores before resetting app_settings.json
            const QByteArray regBefore = readBytes(QStringLiteral("registry.json"));
            const QByteArray secBefore = readBytes(QStringLiteral("security_events.json"));
            const QByteArray polBefore = readBytes(QStringLiteral("notification_policy.json"));
            const QByteArray trayBefore = readBytes(QStringLiteral("tray_settings.json"));
            const QByteArray histBefore = readBytes(QStringLiteral("activity_history.json"));

            QVERIFY(ctrl.resetAppSettingsConfirmed(true).value(QStringLiteral("ok")).toBool());

            // app_settings.json reverted to defaults
            QCOMPARE(ctrl.appSettings().value(QStringLiteral("defaultWorkspaceTab")).toString(), QStringLiteral("devices"));
            QCOMPARE(ctrl.appSettings().value(QStringLiteral("monitoringIntervalSeconds")).toInt(), 5);
            QCOMPARE(ctrl.appSettings().value(QStringLiteral("diagnosticsLoggingEnabled")).toBool(), false);

            // All other stores MUST be byte-for-byte unchanged!
            QCOMPARE(readBytes(QStringLiteral("registry.json")), regBefore);
            QCOMPARE(readBytes(QStringLiteral("security_events.json")), secBefore);
            QCOMPARE(readBytes(QStringLiteral("notification_policy.json")), polBefore);
            QCOMPARE(readBytes(QStringLiteral("tray_settings.json")), trayBefore);
            QCOMPARE(readBytes(QStringLiteral("activity_history.json")), histBefore);
        }
    }
};

QTEST_MAIN(DeviceCenterSettingsTest)
#include "DeviceCenterSettingsTest.moc"
