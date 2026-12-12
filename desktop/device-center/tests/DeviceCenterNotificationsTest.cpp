#include "notifications/NotificationModel.h"
#include "notifications/NotificationService.h"
#include "notifications/NotificationToastModel.h"
#include "ui/DeviceCenterController.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

class DeviceCenterNotificationsTest : public QObject {
    Q_OBJECT

private slots:
    // 1. Olay oluşturma ve publish
    void testCreateAndPublishEvent()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());

        NotificationEvent ev;
        ev.sourceModule = QStringLiteral("ConnectionManager");
        ev.deviceId = QStringLiteral("dev-1");
        ev.category = NotificationCategory::DeviceNotifications;
        ev.severity = NotificationSeverity::Information;
        ev.title = QStringLiteral("Cihaz bağlandı");
        ev.description = QStringLiteral("Samsung A04S USB ile bağlandı.");
        ev.relatedAction = NotificationAction::OpenDevice;
        ev.actionTarget = QStringLiteral("dev-1");

        const auto res = service.publish(ev);
        QVERIFY(!res.event.eventId.isEmpty());
        QVERIFY(res.event.timestamp.isValid());
        QCOMPARE(res.event.timestamp.timeSpec(), Qt::UTC);
        QVERIFY(res.decision.showToast);
        QCOMPARE(service.history().normalEvents().size(), 1);
        QCOMPARE(service.unreadCount(), 1);
    }

    // 2. UUID benzersizliği
    void testUuidUniqueness()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());

        QSet<QString> ids;
        for (int i = 0; i < 50; ++i) {
            NotificationEvent ev;
            ev.title = QStringLiteral("Event %1").arg(i);
            const auto res = service.publish(ev);
            QVERIFY(!res.event.eventId.isEmpty());
            QVERIFY(!ids.contains(res.event.eventId));
            ids.insert(res.event.eventId);
        }
        QCOMPARE(ids.size(), 50);
    }

    // 3. Aynı groupingKey ile gruplama
    void testGroupingWithSameKey()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());
        QDateTime now(QDate(2026, 12, 7), QTime(12, 0, 0), QTimeZone::utc());
        service.setClock([&now]() { return now; });

        NotificationEvent e1;
        e1.deviceId = QStringLiteral("dev-a");
        e1.category = NotificationCategory::System;
        e1.title = QStringLiteral("Pil düşük");
        e1.groupingKey = QStringLiteral("battery_low");
        const auto r1 = service.publish(e1);
        QVERIFY(!r1.grouping.grouped);
        QCOMPARE(r1.grouping.summary.count, 1);

        now = now.addSecs(60);
        NotificationEvent e2 = e1;
        const auto r2 = service.publish(e2);
        QVERIFY(r2.grouping.grouped);
        QCOMPARE(r2.grouping.summary.count, 2);
        QCOMPARE(r2.grouping.summary.eventIds.size(), 2);
        // Both underlying events are preserved in history
        QCOMPARE(service.history().normalEvents().size(), 2);
    }

    // 4. Farklı cihazların ayrı kalması
    void testDifferentDevicesStaySeparate()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());

        NotificationEvent e1;
        e1.deviceId = QStringLiteral("dev-a");
        e1.category = NotificationCategory::System;
        e1.title = QStringLiteral("Uyarı");
        e1.groupingKey = QStringLiteral("same_key");

        NotificationEvent e2 = e1;
        e2.deviceId = QStringLiteral("dev-b");

        const auto r1 = service.publish(e1);
        const auto r2 = service.publish(e2);
        QVERIFY(!r1.grouping.grouped);
        QVERIFY(!r2.grouping.grouped);
        QCOMPARE(r2.grouping.summary.count, 1);
        QCOMPARE(service.grouper().activeGroups().size(), 2);
    }

    // 5. Rate-limiting sırasında özgün olay kaybı olmaması
    void testRateLimitingPreservesAllEvents()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());
        QDateTime now(QDate(2026, 12, 7), QTime(12, 0, 0), QTimeZone::utc());
        service.setClock([&now]() { return now; });

        int toastsShown = 0;
        int rateLimitedCount = 0;
        for (int i = 0; i < 5; ++i) {
            NotificationEvent ev;
            ev.deviceId = QStringLiteral("dev-a");
            ev.category = NotificationCategory::System;
            ev.title = QStringLiteral("Tekrarlayan uyarı");
            ev.groupingKey = QStringLiteral("storm_key");
            const auto res = service.publish(ev);
            if (res.decision.showToast) {
                ++toastsShown;
            }
            if (res.decision.rateLimited) {
                ++rateLimitedCount;
            }
            now = now.addMSecs(500);
        }
        QCOMPARE(toastsShown, 1);
        QCOMPARE(rateLimitedCount, 4);
        // Zero event loss: all 5 original events preserved in history
        QCOMPARE(service.history().normalEvents().size(), 5);
    }

    // 6. Normal, Silent ve DND davranışları
    void testProfileBehaviors()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());

        NotificationEvent infoEv;
        infoEv.category = NotificationCategory::System;
        infoEv.severity = NotificationSeverity::Information;
        infoEv.title = QStringLiteral("Bilgi");

        // Normal
        service.setManualProfile(NotificationProfile::Normal);
        service.setSoundEnabled(true);
        const auto rNormal = service.publish(infoEv);
        QVERIFY(rNormal.decision.showToast);
        QVERIFY(rNormal.decision.playSound);

        // Silent
        service.setManualProfile(NotificationProfile::Silent);
        const auto rSilent = service.publish(infoEv);
        QVERIFY(rSilent.decision.showToast);
        QVERIFY(!rSilent.decision.playSound);

        // DND
        service.setManualProfile(NotificationProfile::DoNotDisturb);
        const auto rDnd = service.publish(infoEv);
        QVERIFY(!rDnd.decision.showToast);
        QVERIFY(!rDnd.decision.playSound);
        QVERIFY(rDnd.decision.suppressedByProfile);
        QCOMPARE(service.unreadCount(), 3);
    }

    // 7. Critical olayların hiçbir profilde bastırılmaması
    void testCriticalNeverSuppressed()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());
        service.setManualProfile(NotificationProfile::DoNotDisturb);

        NotificationFilterConfig filters;
        filters.mutedDeviceIds.insert(QStringLiteral("dev-x"));
        filters.disabledCategories.insert(NotificationCategory::System);
        service.setFilterConfig(filters);

        NotificationEvent crit;
        crit.deviceId = QStringLiteral("dev-x");
        crit.category = NotificationCategory::System;
        crit.severity = NotificationSeverity::Critical;
        crit.title = QStringLiteral("Kritik sıcaklık");

        const auto res = service.publish(crit);
        QVERIFY(res.decision.showToast);
        QVERIFY(!res.decision.suppressedByProfile);
        QVERIFY(!res.decision.suppressedByFilter);
    }

    // 8. Kritik güvenlik olaylarının gruplandırılmaması
    void testCriticalSecurityNeverGrouped()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());

        NotificationEvent sec1;
        sec1.deviceId = QStringLiteral("dev-1");
        sec1.category = NotificationCategory::Security;
        sec1.severity = NotificationSeverity::Critical;
        sec1.groupingKey = QStringLiteral("sec_key");
        sec1.title = QStringLiteral("Kimlik uyuşmazlığı");

        const auto r1 = service.publish(sec1);
        const auto r2 = service.publish(sec1);
        QVERIFY(!r1.grouping.grouped);
        QVERIFY(!r2.grouping.grouped);
        QVERIFY(!r2.grouping.rateLimited);
        QVERIFY(r2.decision.showToast);
        QCOMPARE(service.history().securityEvents().size(), 2);
    }

    // 9. Manuel profil seçiminin zamanlamaya üstünlüğü
    void testManualOverrideBeatsSchedule()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());
        // Monday 2026-12-07 14:00 UTC
        const QDateTime now(QDate(2026, 12, 7), QTime(14, 0, 0), QTimeZone::utc());
        service.setClock([now]() { return now; });

        ScheduledProfileRule rule;
        rule.ruleId = QStringLiteral("work-dnd");
        rule.name = QStringLiteral("Toplantı");
        rule.profile = NotificationProfile::DoNotDisturb;
        rule.daysOfWeek = {Qt::Monday};
        rule.startTime = QTime(13, 0);
        rule.endTime = QTime(16, 0);
        rule.timeZoneId = QByteArray("UTC");
        service.addOrUpdateScheduledRule(rule);

        // Automatic mode => DND active
        auto res = service.resolveCurrentProfile();
        QCOMPARE(res.profile, NotificationProfile::DoNotDisturb);
        QCOMPARE(res.source, NotificationProfileSource::ScheduledRule);
        QCOMPARE(res.activeRuleId, QStringLiteral("work-dnd"));

        // Manual override => Normal wins
        service.setManualProfile(NotificationProfile::Normal);
        res = service.resolveCurrentProfile();
        QCOMPARE(res.profile, NotificationProfile::Normal);
        QCOMPARE(res.source, NotificationProfileSource::ManualOverride);

        // Return to automatic => DND resumes immediately
        service.clearManualOverride();
        res = service.resolveCurrentProfile();
        QCOMPARE(res.profile, NotificationProfile::DoNotDisturb);
        QCOMPARE(res.source, NotificationProfileSource::ScheduledRule);
    }

    // 10. Gece yarısını aşan zamanlama
    void testOvernightSchedule()
    {
        ScheduledProfileRule night;
        night.ruleId = QStringLiteral("night");
        night.profile = NotificationProfile::DoNotDisturb;
        night.daysOfWeek = {Qt::Monday}; // Monday 23:00 -> Tuesday 07:00
        night.startTime = QTime(23, 0);
        night.endTime = QTime(7, 0);
        night.timeZoneId = QByteArray("UTC");

        // Monday 23:30 UTC => match
        QVERIFY(NotificationPolicy::ruleMatchesUtcTime(
            night, QDateTime(QDate(2026, 12, 7), QTime(23, 30), QTimeZone::utc())));
        // Tuesday 06:30 UTC => match (yesterday was Monday)
        QVERIFY(NotificationPolicy::ruleMatchesUtcTime(
            night, QDateTime(QDate(2026, 12, 8), QTime(6, 30), QTimeZone::utc())));
        // Tuesday 07:05 UTC => no match
        QVERIFY(!NotificationPolicy::ruleMatchesUtcTime(
            night, QDateTime(QDate(2026, 12, 8), QTime(7, 5), QTimeZone::utc())));
    }

    // 11. Çakışan zamanlama önceliği (DoNotDisturb > Silent > Normal)
    void testOverlappingSchedulePriority()
    {
        NotificationPolicy policy;
        ScheduledProfileRule rSilent;
        rSilent.ruleId = QStringLiteral("r-silent");
        rSilent.profile = NotificationProfile::Silent;
        rSilent.daysOfWeek = {Qt::Monday};
        rSilent.startTime = QTime(9, 0);
        rSilent.endTime = QTime(18, 0);
        rSilent.timeZoneId = QByteArray("UTC");

        ScheduledProfileRule rDnd;
        rDnd.ruleId = QStringLiteral("r-dnd");
        rDnd.profile = NotificationProfile::DoNotDisturb;
        rDnd.daysOfWeek = {Qt::Monday};
        rDnd.startTime = QTime(12, 0);
        rDnd.endTime = QTime(14, 0);
        rDnd.timeZoneId = QByteArray("UTC");

        policy.setScheduledRules({rSilent, rDnd});
        const auto resolved = policy.resolveProfile(
            QDateTime(QDate(2026, 12, 7), QTime(13, 0), QTimeZone::utc()));
        QCOMPARE(resolved.profile, NotificationProfile::DoNotDisturb);
        QCOMPARE(resolved.activeRuleId, QStringLiteral("r-dnd"));
    }

    // 12. 30 günlük normal geçmiş budaması
    void testNormalHistory30DayPruning()
    {
        NotificationHistory history;
        const QDateTime now(QDate(2026, 12, 7), QTime(12, 0), QTimeZone::utc());

        NotificationEvent oldEv;
        oldEv.eventId = QStringLiteral("old-1");
        oldEv.category = NotificationCategory::System;
        oldEv.timestamp = now.addDays(-31);

        NotificationEvent recentEv;
        recentEv.eventId = QStringLiteral("recent-1");
        recentEv.category = NotificationCategory::System;
        recentEv.timestamp = now.addDays(-29);

        history.append(oldEv);
        history.append(recentEv);
        QVERIFY(history.prune(now));
        QCOMPARE(history.normalEvents().size(), 1);
        QCOMPARE(history.normalEvents().first().eventId, QStringLiteral("recent-1"));
    }

    // 13. 90 günlük güvenlik günlüğü budaması
    void testSecurityLog90DayPruning()
    {
        NotificationHistory history;
        const QDateTime now(QDate(2026, 12, 7), QTime(12, 0), QTimeZone::utc());

        NotificationEvent oldSec;
        oldSec.eventId = QStringLiteral("sec-old");
        oldSec.category = NotificationCategory::Security;
        oldSec.timestamp = now.addDays(-91);

        NotificationEvent keptSec;
        keptSec.eventId = QStringLiteral("sec-60d");
        keptSec.category = NotificationCategory::Security;
        keptSec.timestamp = now.addDays(-60);

        history.append(oldSec);
        history.append(keptSec);
        QVERIFY(history.prune(now));
        QCOMPARE(history.securityEvents().size(), 1);
        QCOMPARE(history.securityEvents().first().eventId, QStringLiteral("sec-60d"));
    }

    // 14. Normal geçmiş temizliğinin güvenlik günlüğünü etkilememesi
    void testClearNormalDoesNotTouchSecurity()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());

        NotificationEvent norm;
        norm.category = NotificationCategory::System;
        norm.title = QStringLiteral("Normal");
        service.publish(norm);

        NotificationEvent sec;
        sec.category = NotificationCategory::Security;
        sec.severity = NotificationSeverity::Warning;
        sec.title = QStringLiteral("Güvenlik");
        service.publish(sec);

        service.clearNormalHistory();
        QCOMPARE(service.history().normalEvents().size(), 0);
        QCOMPARE(service.history().securityEvents().size(), 1);
    }

    // 15. Kayıt sayısı sınırları (2000 normal, 5000 güvenlik)
    void testRecordCapLimits()
    {
        NotificationHistory history;
        const QDateTime now(QDate(2026, 12, 7), QTime(12, 0), QTimeZone::utc());

        QList<NotificationEvent> normals;
        normals.reserve(2050);
        for (int i = 0; i < 2050; ++i) {
            NotificationEvent e;
            e.eventId = QStringLiteral("n-%1").arg(i);
            e.category = NotificationCategory::System;
            e.timestamp = now.addSecs(-2050 + i);
            normals.append(e);
        }
        history.setNormalEvents(normals);

        QList<NotificationEvent> secs;
        secs.reserve(5020);
        for (int i = 0; i < 5020; ++i) {
            NotificationEvent e;
            e.eventId = QStringLiteral("s-%1").arg(i);
            e.category = NotificationCategory::Security;
            e.timestamp = now.addSecs(-5020 + i);
            secs.append(e);
        }
        history.setSecurityEvents(secs);

        QVERIFY(history.prune(now));
        QCOMPARE(history.normalEvents().size(), NotificationHistory::kNormalMaxRecords);
        QCOMPARE(history.securityEvents().size(), NotificationHistory::kSecurityMaxRecords);
    }

    // 16. Bozuk JSON ve desteklenmeyen şema güvenliği
    void testCorruptJsonAndUnsupportedSchemaNotOverwritten()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationStore store(dir.path());

        const QByteArray corruptBytes = "{ not valid json !!!";
        {
            QFile f(store.notificationsFilePath());
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(corruptBytes);
        }

        const QByteArray futureSchemaBytes = R"({"schemaVersion": 99, "events": []})";
        {
            QFile f(store.securityEventsFilePath());
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(futureSchemaBytes);
        }

        QList<NotificationEvent> outNormal;
        const auto resNormal = store.loadNormalEvents(outNormal);
        QVERIFY(!resNormal.ok);
        QVERIFY(resNormal.corruptOrUnsupported);
        QVERIFY(store.isFileProtectedDueToError(store.notificationsFilePath()));

        QList<NotificationEvent> outSec;
        const auto resSec = store.loadSecurityEvents(outSec);
        QVERIFY(!resSec.ok);
        QVERIFY(resSec.corruptOrUnsupported);
        QVERIFY(store.isFileProtectedDueToError(store.securityEventsFilePath()));

        // Attempting to save without forceOverwrite must NOT overwrite the protected files
        QString err;
        QVERIFY(!store.saveNormalEvents({}, &err));
        QVERIFY(!store.saveSecurityEvents({}, &err));

        QFile f1(store.notificationsFilePath());
        QVERIFY(f1.open(QIODevice::ReadOnly));
        QCOMPARE(f1.readAll(), corruptBytes);

        QFile f2(store.securityEventsFilePath());
        QVERIFY(f2.open(QIODevice::ReadOnly));
        QCOMPARE(f2.readAll(), futureSchemaBytes);
    }

    // 17. Yeniden başlatmada kalıcılık
    void testPersistenceAcrossRestart()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString savedId;

        {
            NotificationService s1(dir.path());
            s1.setManualProfile(NotificationProfile::Silent);
            s1.setSoundEnabled(false);

            NotificationEvent ev;
            ev.deviceId = QStringLiteral("dev-1");
            ev.category = NotificationCategory::AppManagement;
            ev.title = QStringLiteral("Uygulama kuruldu");
            const auto pub = s1.publish(ev);
            savedId = pub.event.eventId;
            QVERIFY(s1.markRead(savedId));
        }

        {
            NotificationService s2(dir.path());
            QVERIFY(s2.load());
            QCOMPARE(s2.policy().state().profile, NotificationProfile::Silent);
            QVERIFY(s2.policy().isManualOverride());
            QVERIFY(!s2.policy().isSoundEnabled());
            QCOMPARE(s2.history().normalEvents().size(), 1);
            const auto *loaded = s2.history().findById(savedId);
            QVERIFY(loaded != nullptr);
            QCOMPARE(loaded->readState, NotificationReadState::Read);
        }
    }

    // 18. SensitiveFilename maskeleme
    void testSensitiveFilenameMasking()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());

        NotificationEvent ev;
        ev.sourceModule = QStringLiteral("TransferManager");
        ev.deviceId = QStringLiteral("Samsung-A04S");
        ev.category = NotificationCategory::FileTransfer;
        ev.title = QStringLiteral("Dosya aktarımı tamamlandı");
        ev.description = QStringLiteral("/home/Zevor/gizli_sozlesme_2026.pdf aktarıldı.");

        const auto res = service.publish(ev);
        // Transfer-sourced events default to SensitiveFilename
        QCOMPARE(res.event.privacyClass, NotificationPrivacyClass::SensitiveFilename);
        // Toast body hides filename/path
        QVERIFY(!res.decision.toastBody.contains(QStringLiteral("gizli_sozlesme_2026.pdf")));
        QVERIFY(!res.decision.toastBody.contains(QStringLiteral("/home/Zevor")));
        // Full description remains available separately
        QVERIFY(res.event.description.contains(QStringLiteral("gizli_sozlesme_2026.pdf")));
    }

    // 19. SecuritySensitive veri koruması
    void testSecuritySensitiveRedaction()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());

        NotificationEvent ev;
        ev.category = NotificationCategory::Security;
        ev.severity = NotificationSeverity::Critical;
        ev.privacyClass = NotificationPrivacyClass::SecuritySensitive;
        ev.title = QStringLiteral("Yetkisiz erişim token=supersecret12345");
        ev.description = QStringLiteral("Bearer eyJhbGciOiJIUzI1NiJ9.payload.sig reddedildi; api_key=abc999");

        const auto res = service.publish(ev);
        QVERIFY(!res.event.title.contains(QStringLiteral("supersecret12345")));
        QVERIFY(!res.event.description.contains(QStringLiteral("eyJhbGciOiJIUzI1NiJ9")));
        QVERIFY(!res.event.description.contains(QStringLiteral("abc999")));
        QVERIFY(!res.decision.toastBody.contains(QStringLiteral("eyJhbGciOiJIUzI1NiJ9")));
    }

    // 20. CSV ve JSON dışa aktarma
    void testCsvAndJsonExport()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());

        NotificationEvent transferEv;
        transferEv.deviceId = QStringLiteral("dev-1");
        transferEv.category = NotificationCategory::FileTransfer;
        transferEv.title = QStringLiteral("Aktarım bitti");
        transferEv.description = QStringLiteral("/tmp/secret_report.pdf");
        service.publish(transferEv);

        NotificationEvent secEv;
        secEv.deviceId = QStringLiteral("dev-2");
        secEv.category = NotificationCategory::Security;
        secEv.severity = NotificationSeverity::Warning;
        secEv.title = QStringLiteral("Eşleştirme reddedildi");
        service.publish(secEv);

        // Normal-only JSON export with sensitive masking
        NotificationExportFilter normalFilter;
        normalFilter.includeSecurityEvents = false;
        normalFilter.maskSensitiveFields = true;
        const auto jsonRes = service.exportJson(normalFilter);
        QVERIFY(jsonRes.ok);
        QCOMPARE(jsonRes.summary.recordCount, 1);
        QVERIFY(!jsonRes.summary.includesSecurityEvents);
        QVERIFY(jsonRes.summary.hasSensitiveData);
        QVERIFY(!jsonRes.content.contains(QStringLiteral("secret_report.pdf")));

        // Security-only CSV export
        NotificationExportFilter secFilter;
        secFilter.securityOnly = true;
        const auto csvRes = service.exportCsv(secFilter);
        QVERIFY(csvRes.ok);
        QCOMPARE(csvRes.summary.recordCount, 1);
        QVERIFY(csvRes.summary.includesSecurityEvents);
        QVERIFY(csvRes.content.contains(QStringLiteral("Eşleştirme reddedildi")));
        QVERIFY(!csvRes.content.contains(QStringLiteral("Aktarım bitti")));
    }

    // 21. Okunma ve toast kapatılma durumlarının bağımsızlığı
    void testReadStateAndToastDismissalIndependence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());

        NotificationEvent ev;
        ev.category = NotificationCategory::System;
        ev.title = QStringLiteral("Güncelleme");
        const auto pub = service.publish(ev);

        // Dismissing toast does NOT mark event read and does NOT delete it
        QVERIFY(service.dismissToast(pub.event.eventId));
        const auto *afterDismiss = service.history().findById(pub.event.eventId);
        QVERIFY(afterDismiss != nullptr);
        QVERIFY(afterDismiss->toastDismissed);
        QCOMPARE(afterDismiss->readState, NotificationReadState::Unread);
        QCOMPARE(service.unreadCount(), 1);

        // Marking read changes readState independently
        QVERIFY(service.markRead(pub.event.eventId));
        const auto *afterRead = service.history().findById(pub.event.eventId);
        QVERIFY(afterRead != nullptr);
        QCOMPARE(afterRead->readState, NotificationReadState::Read);
        QCOMPARE(service.unreadCount(), 0);
    }

    // 22. NotificationModel filtreleri
    void testNotificationModelFilters()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());

        NotificationEvent e1;
        e1.deviceId = QStringLiteral("dev-1");
        e1.category = NotificationCategory::System;
        e1.severity = NotificationSeverity::Information;
        e1.title = QStringLiteral("E1");
        const auto p1 = service.publish(e1);

        NotificationEvent e2;
        e2.deviceId = QStringLiteral("dev-2");
        e2.category = NotificationCategory::Security;
        e2.severity = NotificationSeverity::Critical;
        e2.title = QStringLiteral("E2");
        service.publish(e2);

        service.markRead(p1.event.eventId);

        NotificationModel model(&service);
        QCOMPARE(model.rowCount(), 2);

        model.setDeviceFilter(QStringLiteral("dev-1"));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0, 0), NotificationModel::TitleRole).toString(),
                 QStringLiteral("E1"));

        model.setDeviceFilter(QString());
        model.setUnreadOnly(true);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0, 0), NotificationModel::TitleRole).toString(),
                 QStringLiteral("E2"));

        model.setUnreadOnly(false);
        model.setSecurityOnly(true);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0, 0), NotificationModel::CategoryRole).toInt(),
                 static_cast<int>(NotificationCategory::Security));
    }

    // --- Stage 9.3 Tests: Toast Queue, Timers, Hover, DND, Controller & Bridges ---

    void testToastMaxThreeAndPriorityQueue()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());
        NotificationToastModel toasts(&service);

        for (int i = 0; i < 4; ++i) {
            NotificationEvent ev;
            ev.deviceId = QStringLiteral("dev-%1").arg(i);
            ev.category = NotificationCategory::System;
            ev.severity = NotificationSeverity::Information;
            ev.title = QStringLiteral("Info %1").arg(i);
            service.publish(ev);
        }
        // Max 3 visible, 1 queued
        QCOMPARE(toasts.rowCount(), 3);
        QCOMPARE(toasts.queuedCount(), 1);

        // Publish a Critical event => queued ahead of Info
        NotificationEvent crit;
        crit.deviceId = QStringLiteral("dev-crit");
        crit.category = NotificationCategory::Security;
        crit.severity = NotificationSeverity::Critical;
        crit.title = QStringLiteral("Kritik Güvenlik");
        const auto critPub = service.publish(crit);
        QCOMPARE(toasts.rowCount(), 3);
        QCOMPARE(toasts.queuedCount(), 2);

        // Dismiss one visible toast => Critical must be promoted first (at index 0)
        const QString firstId = toasts.data(toasts.index(0, 0), NotificationToastModel::EventIdRole).toString();
        toasts.dismissToast(firstId);
        QCOMPARE(toasts.rowCount(), 3);
        QCOMPARE(toasts.data(toasts.index(0, 0), NotificationToastModel::EventIdRole).toString(),
                 critPub.event.eventId);
    }

    void testToastTimersAndHoverPause()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());
        NotificationToastModel toasts(&service);

        NotificationEvent infoEv;
        infoEv.title = QStringLiteral("Info 5s");
        infoEv.severity = NotificationSeverity::Information;
        const auto pInfo = service.publish(infoEv);

        NotificationEvent warnEv;
        warnEv.title = QStringLiteral("Warn 15s");
        warnEv.severity = NotificationSeverity::Warning;
        service.publish(warnEv);

        NotificationEvent critEv;
        critEv.title = QStringLiteral("Crit persistent");
        critEv.severity = NotificationSeverity::Critical;
        service.publish(critEv);

        QCOMPARE(toasts.rowCount(), 3);

        // Hover over Info toast => timer pauses
        toasts.setToastHovered(pInfo.event.eventId, true);
        toasts.advanceTimeMs(6000);
        QCOMPARE(toasts.rowCount(), 3); // Info still visible because hovered!

        // Unhover => Info expires after 5000ms
        toasts.setToastHovered(pInfo.event.eventId, false);
        toasts.advanceTimeMs(5000);
        QCOMPARE(toasts.rowCount(), 2); // Info dismissed, Warn (4000ms left) & Crit remain

        // Advance another 5000ms => Warn expires, Critical remains persistent
        toasts.advanceTimeMs(5000);
        QCOMPARE(toasts.rowCount(), 1);
        QCOMPARE(toasts.data(toasts.index(0, 0), NotificationToastModel::PersistentRole).toBool(), true);
        // Dismissing toast never marked Info read
        QCOMPARE(service.history().findById(pInfo.event.eventId)->readState, NotificationReadState::Unread);
    }

    void testToastDndSuppressesNonCriticalKeepsCritical()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        NotificationService service(dir.path());
        NotificationToastModel toasts(&service);

        NotificationEvent infoEv;
        infoEv.title = QStringLiteral("Info");
        service.publish(infoEv);

        NotificationEvent critEv;
        critEv.title = QStringLiteral("Crit");
        critEv.severity = NotificationSeverity::Critical;
        service.publish(critEv);

        QCOMPARE(toasts.rowCount(), 2);

        // Switch to DND => Info toast hidden, Critical stays visible
        service.setManualProfile(NotificationProfile::DoNotDisturb);
        QCOMPARE(toasts.rowCount(), 1);
        QCOMPARE(toasts.data(toasts.index(0, 0), NotificationToastModel::TitleRole).toString(),
                 QStringLiteral("Crit"));
    }

    void testControllerIntegrationExportGateAndSafeNavigation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController controller(&reg, &conn);

        QVERIFY(controller.notificationService() != nullptr);
        QVERIFY(controller.notificationModel() != nullptr);
        QVERIFY(controller.toastModel() != nullptr);

        // Export without user confirmation MUST be rejected
        const QVariantMap denied = controller.exportNotifications(QStringLiteral("json"), false, true, false);
        QCOMPARE(denied.value(QStringLiteral("ok")).toBool(), false);

        // Export with confirmation succeeds
        const QVariantMap allowed = controller.exportNotifications(QStringLiteral("csv"), false, true, true);
        QCOMPARE(allowed.value(QStringLiteral("ok")).toBool(), true);

        // Invalid navigation action returns false safely without crashing
        QCOMPARE(controller.activateNotificationAction(-1, QStringLiteral("nonexistent")), false);
        QCOMPARE(controller.activateNotificationAction(999, QStringLiteral("nonexistent")), false);
        QCOMPARE(controller.activateNotificationAction(static_cast<int>(NotificationAction::OpenTransfers),
                                                       QStringLiteral("nonexistent")), true);
    }

    void testModuleBridgesAndPerformanceDeduplication()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController controller(&reg, &conn);

        // 1. Discovery completion does NOT emit notifications
        AdapterDiscoveryResult disc;
        disc.transport = TransportType::KdeConnect;
        emit conn.transportDiscoveryCompleted(disc);
        QCOMPARE(controller.unreadNotificationCount(), 0);

        // 2. Real connection transition emits once (deduplicated)
        emit conn.connectionStatusChanged(QStringLiteral("dev-1"), TransportType::KdeConnect, ConnectionState::Connected);
        emit conn.connectionStatusChanged(QStringLiteral("dev-1"), TransportType::KdeConnect, ConnectionState::Connected);
        QCOMPARE(controller.unreadNotificationCount(), 1);

        // 3. AppManager operationCompleted attributes to exact deviceId
        AppOperationResult appRes;
        appRes.deviceId = QStringLiteral("dev-2");
        appRes.packageName = QStringLiteral("org.example.app");
        appRes.success = true;
        emit controller.appManager()->operationCompleted(appRes);
        QCOMPARE(controller.unreadNotificationCount(), 2);

        // 4. PerformanceManager repeated identical alerts do not spam
        PerformanceSnapshot snap;
        snap.deviceId = QStringLiteral("dev-1");
        snap.sampledAtUtc = QDateTime::currentDateTimeUtc();
        snap.batteryPercent = 10; // triggers low battery alert
        snap.batteryTempC = 48.0; // triggers high temp alert
        controller.performanceManager()->recordSample(snap);
        const int afterFirstSample = controller.unreadNotificationCount();
        QVERIFY(afterFirstSample > 2);

        // Second identical sample should NOT duplicate the same active alerts
        snap.sampledAtUtc = snap.sampledAtUtc.addSecs(5);
        controller.performanceManager()->recordSample(snap);
        QCOMPARE(controller.unreadNotificationCount(), afterFirstSample);
    }

    // --- Stage 10.4 Tests: Unified Notifications Panel shared state & multi-device filter ---
    void testUnifiedNotificationsMultiDeviceFilterAndSharedReadState()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController controller(&reg, &conn);

        NotificationEvent e1;
        e1.deviceId = QStringLiteral("dev-1");
        e1.category = NotificationCategory::DeviceNotifications;
        e1.severity = NotificationSeverity::Information;
        e1.title = QStringLiteral("Cihaz 1 olay");
        const auto p1 = controller.notificationService()->publish(e1);

        NotificationEvent e2;
        e2.deviceId = QStringLiteral("dev-removed");
        e2.category = NotificationCategory::System;
        e2.severity = NotificationSeverity::Warning;
        e2.title = QStringLiteral("Silinen cihaz olayı");
        controller.notificationService()->publish(e2);

        NotificationEvent eSec;
        eSec.deviceId = QStringLiteral("dev-2");
        eSec.category = NotificationCategory::Security;
        eSec.severity = NotificationSeverity::Critical;
        eSec.title = QStringLiteral("Kritik güvenlik olayı");
        const auto pSec = controller.notificationService()->publish(eSec);

        // Both NotificationCenterDialog model and Interaction Panel model share NotificationService
        QCOMPARE(controller.notificationModel()->rowCount(), 3);
        QCOMPARE(controller.interactionNotificationModel()->rowCount(), 3);
        QCOMPARE(controller.unreadNotificationCount(), 3);

        // Multi-device filter on interactionNotificationModel is view-only:
        // does NOT mutate NotificationCenterDialog model or global unreadCount!
        controller.interactionNotificationModel()->setDeviceIdsFilter({QStringLiteral("dev-1"), QStringLiteral("dev-2")});
        QCOMPARE(controller.interactionNotificationModel()->rowCount(), 2);
        QCOMPARE(controller.notificationModel()->rowCount(), 3);
        QCOMPARE(controller.unreadNotificationCount(), 3);

        // Toggle read/unread syncs across both models and unreadCount
        QVERIFY(controller.toggleNotificationRead(p1.event.eventId));
        QCOMPARE(controller.unreadNotificationCount(), 2);
        QVERIFY(controller.toggleNotificationRead(p1.event.eventId));
        QCOMPARE(controller.unreadNotificationCount(), 3);

        // Normal delete cannot delete security event; normal clear preserves security log
        QVERIFY(!controller.deleteNormalNotification(pSec.event.eventId));
        controller.clearNormalNotificationHistory();
        QCOMPARE(controller.notificationService()->history().normalEvents().size(), 0);
        QCOMPARE(controller.notificationService()->history().securityEvents().size(), 1);
    }
};

QTEST_MAIN(DeviceCenterNotificationsTest)
#include "DeviceCenterNotificationsTest.moc"
