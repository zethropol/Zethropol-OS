#include "core/DeviceRegistry.h"
#include "history/ActivityHistoryModel.h"
#include "history/ActivityHistoryService.h"
#include "notifications/NotificationService.h"
#include "transports/ConnectionManager.h"
#include "ui/DeviceCenterController.h"

#include <QFile>
#include <QSet>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

class DeviceCenterHistoryTest : public QObject {
    Q_OBJECT

private slots:
    // 1, 2, 3, 4, 5. ActivityRecord oluşturma, UUID benzersizliği, UTC zaman damgası, JSON v1 + QSaveFile
    void testRecordCreationUuidUtcAndPersistence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        QSet<QString> ids;
        {
            ActivityHistoryService svc(dir.path());
            for (int i = 0; i < 20; ++i) {
                QVERIFY(svc.recordFromModule(QStringLiteral("Transfer"),
                                             QStringLiteral("file_send"),
                                             QStringLiteral("dev-1"),
                                             ActivityOutcome::Success,
                                             QStringLiteral("Aktarım %1 tamamlandı").arg(i)));
            }
            QCOMPARE(svc.allRecords().size(), 20);
            for (const auto &r : svc.allRecords()) {
                QVERIFY(!r.eventId.isEmpty());
                QVERIFY(!ids.contains(r.eventId));
                ids.insert(r.eventId);
                QCOMPARE(r.timestampUtc.timeSpec(), Qt::UTC);
            }
            QVERIFY(QFile::exists(svc.store().historyFilePath()));
        }

        // Reload in new instance
        {
            ActivityHistoryService svc2(dir.path());
            QVERIFY(svc2.load());
            QCOMPARE(svc2.allRecords().size(), 20);
        }
    }

    // 6, 7, 13. Bozuk JSON & desteklenmeyen yeni şema koruması ve yazma hatası raporlaması
    void testCorruptAndUnsupportedSchemaProtected()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QByteArray corrupt = "{ broken json !!";
        {
            QFile f(dir.filePath(QStringLiteral("activity_history.json")));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(corrupt);
        }
        {
            ActivityHistoryService svc(dir.path());
            QVERIFY(!svc.load());
            QVERIFY(svc.store().isProtectedDueToError());
            QVERIFY(!svc.lastStorageError().isEmpty());

            QString err;
            QVERIFY(!svc.recordFromModule(QStringLiteral("Apps"), QStringLiteral("install"),
                                          QStringLiteral("dev-1"), ActivityOutcome::Success,
                                          QStringLiteral("Kuruldu"), ActivityPrivacyClass::Public, {}, &err));
            QVERIFY(!err.isEmpty());

            // Original corrupt file MUST NOT be overwritten
            QFile f(svc.store().historyFilePath());
            QVERIFY(f.open(QIODevice::ReadOnly));
            QCOMPARE(f.readAll(), corrupt);
        }

        // Unsupported newer schema v99
        QTemporaryDir dir2;
        QVERIFY(dir2.isValid());
        const QByteArray future = R"({"schemaVersion": 99, "records": []})";
        {
            QFile f(dir2.filePath(QStringLiteral("activity_history.json")));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(future);
        }
        {
            ActivityHistoryService svc(dir2.path());
            QVERIFY(!svc.load());
            QVERIFY(svc.store().isProtectedDueToError());
            QVERIFY(!svc.clearHistory());

            QFile f(svc.store().historyFilePath());
            QVERIFY(f.open(QIODevice::ReadOnly));
            QCOMPARE(f.readAll(), future);
        }
    }

    // 8. 30 gün ve 3000 kayıt sınırları
    void test30DayAnd3000RecordLimits()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ActivityHistoryService svc(dir.path());
        const QDateTime now(QDate(2026, 12, 8), QTime(12, 0), QTimeZone::utc());
        svc.setClock([now]() { return now; });

        ActivityRecord oldRec;
        oldRec.module = QStringLiteral("Storage");
        oldRec.actionType = QStringLiteral("scan");
        oldRec.timestampUtc = now.addDays(-31);
        oldRec.summary = QStringLiteral("Eski tarama");
        QVERIFY(svc.recordActivity(oldRec));
        // Pruned immediately because older than 30 days
        QCOMPARE(svc.allRecords().size(), 0);

        // Pre-seed 3050 valid records via store and verify load prunes to 3000
        QList<ActivityRecord> bulk;
        bulk.reserve(3050);
        for (int i = 0; i < 3050; ++i) {
            ActivityRecord r;
            r.eventId = QStringLiteral("rec-%1").arg(i);
            r.module = QStringLiteral("Performance");
            r.actionType = QStringLiteral("analyze");
            r.timestampUtc = now.addSecs(-3050 + i);
            r.summary = QStringLiteral("Analiz %1").arg(i);
            bulk.append(r);
        }
        ActivityHistoryStore store(dir.path());
        QVERIFY(store.save(bulk));

        ActivityHistoryService svc2(dir.path());
        svc2.setClock([now]() { return now; });
        QVERIFY(svc2.load());
        QCOMPARE(svc2.allRecords().size(), ActivityHistoryService::kMaxRecords);
    }

    // 9. Yinelenen eventId engelleme ve Security modülü kopyalama yasağı
    void testDuplicateEventIdAndSecurityRejection()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ActivityHistoryService svc(dir.path());

        ActivityRecord r;
        r.eventId = QStringLiteral("fixed-uuid-1");
        r.module = QStringLiteral("Apps");
        r.actionType = QStringLiteral("uninstall");
        r.summary = QStringLiteral("Kaldırıldı");
        QVERIFY(svc.recordActivity(r));

        QString err;
        QVERIFY(!svc.recordActivity(r, &err));
        QVERIFY(!err.isEmpty());
        QCOMPARE(svc.allRecords().size(), 1);

        // Security module records MUST NOT be copied into activity_history.json
        ActivityRecord secRec;
        secRec.module = QStringLiteral("Security");
        secRec.actionType = QStringLiteral("revoke_trust");
        secRec.summary = QStringLiteral("Güven iptali");
        QVERIFY(!svc.recordActivity(secRec));
        QCOMPARE(svc.allRecords().size(), 1);
    }

    // 10. Cihaz/modül/sonuç/tarih filtresi + CSV/JSON dışa aktarma
    void testQueryFiltersAndExport()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ActivityHistoryService svc(dir.path());
        const QDateTime t0(QDate(2026, 12, 8), QTime(10, 0), QTimeZone::utc());

        ActivityRecord r1;
        r1.deviceId = QStringLiteral("dev-1");
        r1.module = QStringLiteral("Transfer");
        r1.actionType = QStringLiteral("file_send");
        r1.outcome = ActivityOutcome::Success;
        r1.timestampUtc = t0;
        r1.summary = QStringLiteral("Gönderildi");
        QVERIFY(svc.recordActivity(r1));

        ActivityRecord r2;
        r2.deviceId = QStringLiteral("dev-2");
        r2.module = QStringLiteral("Apps");
        r2.actionType = QStringLiteral("install");
        r2.outcome = ActivityOutcome::Failed;
        r2.timestampUtc = t0.addSecs(3600);
        r2.summary = QStringLiteral("Kurulum başarısız");
        QVERIFY(svc.recordActivity(r2));

        ActivityQueryFilter f;
        f.deviceId = QStringLiteral("dev-1");
        QCOMPARE(svc.query(f).size(), 1);

        f = ActivityQueryFilter{};
        f.module = QStringLiteral("Apps");
        f.filterByOutcome = true;
        f.outcome = ActivityOutcome::Failed;
        QCOMPARE(svc.query(f).size(), 1);

        f = ActivityQueryFilter{};
        f.fromUtc = t0.addSecs(1800);
        QCOMPARE(svc.query(f).size(), 1);

        const auto jsonExp = svc.exportJson(f);
        QVERIFY(jsonExp.ok);
        QCOMPARE(jsonExp.recordCount, 1);

        const auto csvExp = svc.exportCsv(ActivityQueryFilter{});
        QVERIFY(csvExp.ok);
        QCOMPARE(csvExp.recordCount, 2);
    }

    // 11 & 12. Normal geçmiş temizliğinin security_events.json'a dokunmaması & hassas veri redaksiyonu
    void testSecurityIsolationAndSensitiveDataRedaction()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        NotificationService notifSvc(dir.path());
        NotificationEvent secEv;
        secEv.category = NotificationCategory::Security;
        secEv.severity = NotificationSeverity::Critical;
        secEv.title = QStringLiteral("Güvenlik olayı");
        notifSvc.publish(secEv);
        QCOMPARE(notifSvc.history().securityEvents().size(), 1);

        ActivityHistoryService histSvc(dir.path());
        QVERIFY(histSvc.recordFromModule(QStringLiteral("Connection"),
                                         QStringLiteral("connect"),
                                         QStringLiteral("dev-1"),
                                         ActivityOutcome::Failed,
                                         QStringLiteral("Bağlantı hatası token=supersecret999 Bearer abcdef123456")));
        QVERIFY(!histSvc.allRecords().first().summary.contains(QStringLiteral("supersecret999")));
        QVERIFY(!histSvc.allRecords().first().summary.contains(QStringLiteral("abcdef123456")));

        // Clearing activity history MUST NOT touch security_events.json
        QVERIFY(histSvc.clearHistory());
        QCOMPARE(histSvc.allRecords().size(), 0);

        NotificationService notifReloaded(dir.path());
        QVERIFY(notifReloaded.load());
        QCOMPARE(notifReloaded.history().securityEvents().size(), 1);
    }

    // Stage 11.5: ActivityHistoryModel combined filters, file export, write error & confirmed clear
    void testModelCombinedFiltersExportAndConfirmedClear()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController ctrl(&reg, &conn);

        auto *svc = ctrl.activityHistoryService();
        auto *model = ctrl.activityHistoryModel();
        QVERIFY(svc != nullptr && model != nullptr);

        QVERIFY(svc->recordFromModule(QStringLiteral("Transfer"), QStringLiteral("file_send"),
                                      QStringLiteral("dev-1"), ActivityOutcome::Success, QStringLiteral("Ok 1")));
        QVERIFY(svc->recordFromModule(QStringLiteral("Apps"), QStringLiteral("install"),
                                      QStringLiteral("dev-2"), ActivityOutcome::Failed, QStringLiteral("Fail 2")));
        QCOMPARE(model->rowCount(), 2);

        // Combined filters
        model->setDeviceFilter(QStringLiteral("dev-2"));
        model->setModuleFilter(QStringLiteral("Apps"));
        model->setOutcomeFilter(static_cast<int>(ActivityOutcome::Failed));
        QCOMPARE(model->rowCount(), 1);

        // Export without confirmation rejected
        const QString outFile = dir.filePath(QStringLiteral("export.json"));
        QCOMPARE(ctrl.exportActivityHistoryConfirmed(QStringLiteral("json"), outFile, true, false)
                     .value(QStringLiteral("ok")).toBool(), false);

        // Filtered export with confirmation succeeds
        const QVariantMap expOk = ctrl.exportActivityHistoryConfirmed(QStringLiteral("json"), outFile, true, true);
        QCOMPARE(expOk.value(QStringLiteral("ok")).toBool(), true);
        QCOMPARE(expOk.value(QStringLiteral("recordCount")).toInt(), 1);
        QVERIFY(QFile::exists(outFile));

        // Invalid path / write error reported cleanly
        const QVariantMap expErr = ctrl.exportActivityHistoryConfirmed(
            QStringLiteral("csv"), QStringLiteral("/nonexistent_dir_xyz/out.csv"), false, true);
        QCOMPARE(expErr.value(QStringLiteral("ok")).toBool(), false);

        // Clear without confirmation rejected; with confirmation clears normal history
        QCOMPARE(ctrl.clearActivityHistoryConfirmed(false).value(QStringLiteral("ok")).toBool(), false);
        QCOMPARE(svc->allRecords().size(), 2);
        QCOMPARE(ctrl.clearActivityHistoryConfirmed(true).value(QStringLiteral("ok")).toBool(), true);
        QCOMPARE(svc->allRecords().size(), 0);
        QCOMPARE(model->rowCount(), 0);
    }

    // Stage 11.6: Controlled module bridge integration, deduplication, no background telemetry spam & security isolation
    void testIntegratedModuleBridgeAndSecurityIsolation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController ctrl(&reg, &conn);

        auto *histSvc = ctrl.activityHistoryService();
        QVERIFY(histSvc != nullptr);

        // 1. Duplicate connection status transitions => recorded ONCE
        emit conn.connectionStatusChanged(QStringLiteral("dev-1"), TransportType::KdeConnect, ConnectionState::Connected);
        emit conn.connectionStatusChanged(QStringLiteral("dev-1"), TransportType::KdeConnect, ConnectionState::Connected);
        QCOMPARE(histSvc->allRecords().size(), 1);
        QCOMPARE(histSvc->allRecords().last().module, QStringLiteral("Connection"));
        QCOMPARE(histSvc->allRecords().last().outcome, ActivityOutcome::Success);

        // 2. AppManager real operationCompleted => recorded with exact outcome
        AppOperationResult appRes;
        appRes.deviceId = QStringLiteral("dev-1");
        appRes.packageName = QStringLiteral("org.example.demo");
        appRes.operation = QStringLiteral("install");
        appRes.success = false;
        appRes.errorMessage = QStringLiteral("INSTALL_FAILED");
        emit ctrl.appManager()->operationCompleted(appRes);
        QCOMPARE(histSvc->allRecords().size(), 2);
        QCOMPARE(histSvc->allRecords().last().module, QStringLiteral("Apps"));
        QCOMPARE(histSvc->allRecords().last().outcome, ActivityOutcome::Failed);

        // 3. Background PerformanceManager sample => MUST NOT create activity history records
        PerformanceSnapshot snap;
        snap.deviceId = QStringLiteral("dev-1");
        snap.sampledAtUtc = QDateTime::currentDateTimeUtc();
        snap.batteryPercent = 80;
        ctrl.performanceManager()->recordSample(snap);
        QCOMPARE(histSvc->allRecords().size(), 2);

        // 4. Security permission & trust revocation => ONLY in security_events.json, NEVER in activity_history.json
        DeviceRecord d;
        d.displayName = QStringLiteral("Trusted-Phone");
        d.trustState = TrustState::Trusted;
        QString devId;
        QVERIFY(reg.addDevice(d, &devId).isOk());

        QVERIFY(ctrl.setDevicePermissionConfirmed(devId, QStringLiteral("notifications"), true, true)
                    .value(QStringLiteral("ok")).toBool());
        QVERIFY(ctrl.revokeDeviceTrustConfirmed(devId, true)
                    .value(QStringLiteral("ok")).toBool());

        // Still 2 activity records; 2 security events in security_events.json
        QCOMPARE(histSvc->allRecords().size(), 2);
        QCOMPARE(ctrl.notificationService()->history().securityEvents().size(), 2);

        // 5. Clearing normal activity history leaves security_events.json untouched
        QVERIFY(ctrl.clearActivityHistoryConfirmed(true).value(QStringLiteral("ok")).toBool());
        QCOMPARE(histSvc->allRecords().size(), 0);
        QCOMPARE(ctrl.notificationService()->history().securityEvents().size(), 2);
    }

    // Stage 11.6 Fix: setPreferredTransport (success, no-op, failure) & runUserPerformanceAnalysis
    void testTransportPreferenceAndUserPerformanceAnalysisHistory()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController ctrl(&reg, &conn);
        auto *histSvc = ctrl.activityHistoryService();

        DeviceRecord d;
        d.displayName = QStringLiteral("Pixel-Test");
        d.trustState = TrustState::Trusted;
        d.preferredTransport = TransportType::KdeConnect;
        QString devId;
        QVERIFY(reg.addDevice(d, &devId).isOk());

        // 1. No-op transport change (already KdeConnect) => returns true, NO history record
        QVERIFY(ctrl.setPreferredTransport(devId, QStringLiteral("kdeconnect")));
        QCOMPARE(histSvc->allRecords().size(), 0);

        // 2. Real transport change (KdeConnect -> Tailscale) => 1 Success record
        QVERIFY(ctrl.setPreferredTransport(devId, QStringLiteral("tailscale")));
        QCOMPARE(histSvc->allRecords().size(), 1);
        QCOMPARE(histSvc->allRecords().last().actionType, QStringLiteral("set_preferred_transport"));
        QCOMPARE(histSvc->allRecords().last().outcome, ActivityOutcome::Success);

        // 3. Failed transport change (blocked by active transfer lock) => 1 Failed record
        conn.setActiveTransfer(devId, true);
        QVERIFY(!ctrl.setPreferredTransport(devId, QStringLiteral("adb")));
        QCOMPARE(histSvc->allRecords().size(), 2);
        QCOMPARE(histSvc->allRecords().last().actionType, QStringLiteral("set_preferred_transport"));
        QCOMPARE(histSvc->allRecords().last().outcome, ActivityOutcome::Failed);
        conn.setActiveTransfer(devId, false);

        // 4. Connection status change NEVER creates set_preferred_transport
        emit conn.connectionStatusChanged(devId, TransportType::Tailscale, ConnectionState::Connected);
        QCOMPARE(histSvc->allRecords().last().actionType, QStringLiteral("connect"));

        // 5. Routine refreshDevicePerformance / recordSample does NOT write to activity history
        const int beforeRoutine = histSvc->allRecords().size();
        ctrl.refreshDevicePerformance(devId);
        QCOMPARE(histSvc->allRecords().size(), beforeRoutine);

        // 6. Explicit runUserPerformanceAnalysis on device without adapter/connection => records real Failed outcome
        QVERIFY(!ctrl.runUserPerformanceAnalysis(devId));
        QCOMPARE(histSvc->allRecords().size(), beforeRoutine + 1);
        QCOMPARE(histSvc->allRecords().last().module, QStringLiteral("Performance"));
        QCOMPARE(histSvc->allRecords().last().actionType, QStringLiteral("user_analysis"));
        QCOMPARE(histSvc->allRecords().last().outcome, ActivityOutcome::Failed);
    }
};

QTEST_MAIN(DeviceCenterHistoryTest)
#include "DeviceCenterHistoryTest.moc"
