#include "DailyInfoModel.h"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

#include <memory>

using namespace zethropol::dailyinfo;

class DailyInfoTest : public QObject
{
    Q_OBJECT

private slots:
    void istanbul1900CycleBoundaryAndTimezone()
    {
        // Europe/Istanbul is UTC+3:
        // 2026-12-13 18:59:59 Istanbul == 2026-12-13 15:59:59 UTC -> still previous cycle (2026-12-12)
        const QDateTime before19(QDate(2026, 12, 13), QTime(15, 59, 59), QTimeZone::utc());
        QCOMPARE(DailyInfoController::computeCycleKey(before19), QStringLiteral("2026-12-12"));

        // 2026-12-13 19:00:00 Istanbul == 2026-12-13 16:00:00 UTC -> new cycle (2026-12-13)
        const QDateTime at19(QDate(2026, 12, 13), QTime(16, 0, 0), QTimeZone::utc());
        QCOMPARE(DailyInfoController::computeCycleKey(at19), QStringLiteral("2026-12-13"));

        // Balanced 3-category rotation across 3 consecutive days
        const QString c0 = DailyInfoController::selectItemForCycle(QStringLiteral("2026-12-12")).value(QStringLiteral("categoryId")).toString();
        const QString c1 = DailyInfoController::selectItemForCycle(QStringLiteral("2026-12-13")).value(QStringLiteral("categoryId")).toString();
        const QString c2 = DailyInfoController::selectItemForCycle(QStringLiteral("2026-12-14")).value(QStringLiteral("categoryId")).toString();
        QVERIFY(c0 != c1 && c1 != c2 && c0 != c2);
    }

    void markAsReadPersistenceAndOfflineRollover()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());

        const QDateTime before19(QDate(2026, 12, 13), QTime(15, 59, 0), QTimeZone::utc());
        const QDateTime at19(QDate(2026, 12, 13), QTime(16, 0, 0), QTimeZone::utc());
        const QDateTime laterSameCycle(QDate(2026, 12, 14), QTime(10, 0, 0), QTimeZone::utc());
        const QDateTime threeDaysLater(QDate(2026, 12, 17), QTime(18, 0, 0), QTimeZone::utc());

        DailyInfoController ctrl;
        ctrl.setStorageDirectoryOverride(tmp.path());
        ctrl.setClockOverrideForTest(before19);
        QCOMPARE(ctrl.cycleKey(), QStringLiteral("2026-12-12"));
        QCOMPARE(ctrl.cardVisible(), true);

        // User clicks "Okudum" -> card closes and stays closed in same cycle
        ctrl.markAsRead();
        QCOMPARE(ctrl.cardVisible(), false);
        ctrl.checkSchedule();
        QCOMPARE(ctrl.cardVisible(), false);

        // Simulate Plasma restart during the same cycle -> read state MUST persist
        DailyInfoController restarted;
        restarted.setStorageDirectoryOverride(tmp.path());
        restarted.setClockOverrideForTest(before19);
        QCOMPARE(restarted.cardVisible(), false);

        // 19:00 Istanbul arrives -> new cycle opens a fresh card
        restarted.setClockOverrideForTest(at19);
        QCOMPARE(restarted.cycleKey(), QStringLiteral("2026-12-13"));
        QCOMPARE(restarted.cardVisible(), true);
        restarted.markAsRead();
        QCOMPARE(restarted.cardVisible(), false);

        // Next morning (13:00 Istanbul, still 2026-12-13 cycle) -> remains closed
        restarted.setClockOverrideForTest(laterSameCycle);
        QCOMPARE(restarted.cycleKey(), QStringLiteral("2026-12-13"));
        QCOMPARE(restarted.cardVisible(), false);

        // PC was off for 3 days -> on boot, ONLY the single current cycle card is shown (no backlog)
        DailyInfoController afterReboot;
        afterReboot.setStorageDirectoryOverride(tmp.path());
        afterReboot.setClockOverrideForTest(threeDaysLater);
        QCOMPARE(afterReboot.cycleKey(), QStringLiteral("2026-12-17"));
        QCOMPARE(afterReboot.cardVisible(), true);
        QVERIFY(!afterReboot.title().isEmpty());
        QVERIFY(!afterReboot.body().isEmpty());
        QVERIFY(!afterReboot.source().isEmpty());
    }

    void qmlFullRepresentationSizingAndCollapseOnRead()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());

        DailyInfoController ctrl;
        ctrl.setStorageDirectoryOverride(tmp.path());
        ctrl.setClockOverrideForTest(QDateTime(QDate(2026, 12, 13), QTime(16, 5, 0), QTimeZone::utc()));

        QQmlEngine engine;
        engine.addImportPath(QStringLiteral(DAILYINFO_QML_IMPORT_DIR));
        QQmlComponent comp(&engine, QUrl::fromLocalFile(QStringLiteral(DAILYINFO_UI_DIR "/FullRepresentation.qml")));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));

        std::unique_ptr<QObject> obj(comp.createWithInitialProperties(
            {{QStringLiteral("controller"), QVariant::fromValue(&ctrl)}}));
        QVERIFY(obj != nullptr);
        auto *item = qobject_cast<QQuickItem *>(obj.get());
        QVERIFY(item != nullptr);

        // Visible & responsive when unread
        QCOMPARE(item->isVisible(), true);
        QVERIFY(item->implicitWidth() >= 260.0);
        QVERIFY(item->implicitHeight() > 80.0);

        item->setWidth(280);
        QCOMPARE(item->width(), 280.0);
        item->setWidth(480);
        QCOMPARE(item->width(), 480.0);

        // Collapses to zero footprint when marked as read
        ctrl.markAsRead();
        QCOMPARE(item->isVisible(), false);
        QCOMPARE(item->implicitWidth(), 0.0);
        QCOMPARE(item->implicitHeight(), 0.0);
    }

    void previewModeAlwaysStartsVisibleAndNeverTouchesStateFile()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QDateTime at19(QDate(2026, 12, 13), QTime(16, 5, 0), QTimeZone::utc());

        // Normal mode: mark today as read and persist to disk
        qunsetenv("ZETHROPOL_DAILY_INFO_PREVIEW");
        DailyInfoController normalCtrl;
        normalCtrl.setStorageDirectoryOverride(tmp.path());
        normalCtrl.setClockOverrideForTest(at19);
        normalCtrl.markAsRead();
        QCOMPARE(normalCtrl.cardVisible(), false);

        // Preview mode: starts visible even though today is already read on disk
        qputenv("ZETHROPOL_DAILY_INFO_PREVIEW", "1");
        DailyInfoController previewCtrl;
        previewCtrl.setStorageDirectoryOverride(tmp.path());
        previewCtrl.setClockOverrideForTest(at19);
        QCOMPARE(previewCtrl.previewMode(), true);
        QCOMPARE(previewCtrl.cardVisible(), true);

        // Clicking "Okudum" in preview mode closes card in-memory without touching state file
        previewCtrl.markAsRead();
        QCOMPARE(previewCtrl.cardVisible(), false);
        qunsetenv("ZETHROPOL_DAILY_INFO_PREVIEW");

        // Normal mode still sees original persisted read state
        DailyInfoController verifyNormal;
        verifyNormal.setStorageDirectoryOverride(tmp.path());
        verifyNormal.setClockOverrideForTest(at19);
        QCOMPARE(verifyNormal.cardVisible(), false);
    }

    void stage2CatalogSchemaAntiRepeatPruningAndExternalRefresh()
    {
        QTemporaryDir stateDir;
        QTemporaryDir extCatalogDir;
        QVERIFY(stateDir.isValid());
        QVERIFY(extCatalogDir.isValid());

        // 1. Validate built-in JSON catalogs: unique IDs, HTTPS URLs, concise body
        DailyInfoController ctrl;
        ctrl.setStorageDirectoryOverride(stateDir.path());
        QVERIFY(ctrl.catalogCount() >= 30);

        QSet<QString> ids;
        int etyCount = 0, hisCount = 0, astCount = 0;
        for (const DailyInfoRecord &r : ctrl.catalogRecords()) {
            QVERIFY(!r.id.isEmpty());
            QVERIFY(!ids.contains(r.id));
            ids.insert(r.id);
            QVERIFY(!r.title.isEmpty());
            QVERIFY(!r.body.isEmpty() && r.body.size() <= 240);
            QVERIFY(!r.sourceName.isEmpty());
            QVERIFY(r.sourceUrl.startsWith(QLatin1String("https://")));
            if (r.categoryId == QLatin1String("etymology")) ++etyCount;
            else if (r.categoryId == QLatin1String("history")) ++hisCount;
            else if (r.categoryId == QLatin1String("astronomy")) ++astCount;
        }
        QCOMPARE(etyCount, 10);
        QCOMPARE(hisCount, 10);
        QCOMPARE(astCount, 10);

        // 2. Anti-repeat across consecutive days + compact ID-only state file
        QSet<QString> seenOverDays;
        const QDate startDate(2026, 12, 13);
        for (int d = 0; d < 9; ++d) {
            ctrl.setClockOverrideForTest(QDateTime(startDate.addDays(d), QTime(16, 5, 0), QTimeZone::utc()));
            QVERIFY(!seenOverDays.contains(ctrl.itemId()));
            seenOverDays.insert(ctrl.itemId());
        }
        QCOMPARE(seenOverDays.size(), 9);
        QFile stateFile(stateDir.path() + QStringLiteral("/zethropol_daily_info_state.json"));
        QVERIFY(stateFile.open(QIODevice::ReadOnly));
        const QByteArray stateBytes = stateFile.readAll();
        QVERIFY(stateBytes.size() < 512); // Compact ID-only storage (no full text stored)

        // 3. External catalog refresh without recompiling + auto-pruning removed IDs
        QFile extFile(extCatalogDir.path() + QStringLiteral("/etymology.json"));
        QVERIFY(extFile.open(QIODevice::WriteOnly));
        extFile.write(QByteArrayLiteral(
            "[{\"id\":\"ety-yeni-test\",\"categoryId\":\"etymology\",\"title\":\"Test Kelime\","
            "\"body\":\"Harici katalogdan eklendi.\",\"sourceName\":\"Test\","
            "\"sourceUrl\":\"https://example.org/test\"}]"));
        extFile.close();

        ctrl.setCatalogDirectoryOverride(extCatalogDir.path(), true); // replace built-in -> old IDs pruned!
        QCOMPARE(ctrl.catalogCount(), 1);
        QCOMPARE(ctrl.itemId(), QStringLiteral("ety-yeni-test"));
        QCOMPARE(ctrl.shownCount(), 1); // old 9 built-in IDs were automatically pruned!

        // 4. Backward compatibility with Stage 1 state file (only lastReadCycleKey)
        QTemporaryDir legacyDir;
        QVERIFY(legacyDir.isValid());
        QFile legacyFile(legacyDir.path() + QStringLiteral("/zethropol_daily_info_state.json"));
        QVERIFY(legacyFile.open(QIODevice::WriteOnly));
        legacyFile.write(QByteArrayLiteral("{\"lastReadCycleKey\":\"2026-12-13\"}"));
        legacyFile.close();

        DailyInfoController legacyCtrl;
        legacyCtrl.setStorageDirectoryOverride(legacyDir.path());
        legacyCtrl.setClockOverrideForTest(QDateTime(QDate(2026, 12, 13), QTime(16, 5, 0), QTimeZone::utc()));
        QCOMPARE(legacyCtrl.cardVisible(), false); // Stage 1 read state respected!
    }

    void stage22ExternalCatalogRefreshCorruptionAndMerge()
    {
        QTemporaryDir stateDir;
        QTemporaryDir extDir;
        QVERIFY(stateDir.isValid());
        QVERIFY(extDir.isValid());

        DailyInfoController ctrl;
        ctrl.setStorageDirectoryOverride(stateDir.path());
        const int baseCount = ctrl.catalogCount();
        QCOMPARE(baseCount, 30);

        // 1. Add new unique ID + 2. Update existing ID ("ety-algoritma") + 7. Duplicate ID inside same file
        QFile extEty(extDir.path() + QStringLiteral("/etymology.json"));
        QVERIFY(extEty.open(QIODevice::WriteOnly));
        extEty.write(QByteArrayLiteral(
            "["
            "{\"id\":\"ety-algoritma\",\"categoryId\":\"etymology\",\"title\":\"Algoritma (Güncel)\","
            "\"body\":\"Güncellenmiş açıklama.\",\"sourceName\":\"TDV\",\"sourceUrl\":\"https://islamansiklopedisi.org.tr/harizmi-muhammed-b-musa\"},"
            "{\"id\":\"ety-algoritma\",\"categoryId\":\"etymology\",\"title\":\"Yinelenen Kopya\","
            "\"body\":\"Atlanmalı.\",\"sourceName\":\"TDV\",\"sourceUrl\":\"https://example.org/dup\"},"
            "{\"id\":\"ety-yeni-22\",\"categoryId\":\"etymology\",\"title\":\"Yeni Terim\","
            "\"body\":\"Harici katalogdan gelen yeni kayıt.\",\"sourceName\":\"Test\",\"sourceUrl\":\"https://example.org/new\"}"
            "]"));
        extEty.close();

        ctrl.setCatalogDirectoryOverride(extDir.path(), false); // merge with built-in
        QCOMPARE(ctrl.catalogCount(), baseCount + 1); // 1 updated in-place, 1 duplicate skipped, 1 added!

        bool foundUpdated = false, foundNew = false;
        for (const DailyInfoRecord &r : ctrl.catalogRecords()) {
            if (r.id == QLatin1String("ety-algoritma")) {
                QCOMPARE(r.title, QStringLiteral("Algoritma (Güncel)"));
                foundUpdated = true;
            }
            if (r.id == QLatin1String("ety-yeni-22")) {
                foundNew = true;
            }
        }
        QVERIFY(foundUpdated);
        QVERIFY(foundNew);

        // 6. Corrupt JSON in external history.json -> safely ignored, built-in catalog stays intact!
        QFile badHis(extDir.path() + QStringLiteral("/history.json"));
        QVERIFY(badHis.open(QIODevice::WriteOnly));
        badHis.write(QByteArrayLiteral("{ BOZUK JSON [1,2,"));
        badHis.close();
        QVERIFY(ctrl.reloadCatalog());
        QCOMPARE(ctrl.catalogCount(), baseCount + 1); // built-in history unaffected!

        // 3, 4, 5. Remove items via replace mode -> removed IDs pruned from shownIds & new item selected
        badHis.remove();
        QVERIFY(extEty.open(QIODevice::WriteOnly | QIODevice::Truncate));
        extEty.write(QByteArrayLiteral(
            "[{\"id\":\"ety-sadece-bu\",\"categoryId\":\"etymology\",\"title\":\"Tek Kayıt\","
            "\"body\":\"Yalnızca bu kayıt var.\",\"sourceName\":\"Test\",\"sourceUrl\":\"https://example.org/only\"}]"));
        extEty.close();

        ctrl.setCatalogDirectoryOverride(extDir.path(), true);
        QCOMPARE(ctrl.catalogCount(), 1);
        QCOMPARE(ctrl.itemId(), QStringLiteral("ety-sadece-bu"));
        QCOMPARE(ctrl.shownCount(), 1); // previous shown IDs pruned!
    }

    void stage25StateRecoveryAndNoSilentReset()
    {
        const QDateTime dt(QDate(2026, 12, 13), QTime(16, 5, 0), QTimeZone::utc()); // 19:05 Istanbul -> 2026-12-13
        auto readBytes = [](const QString &p) -> QByteArray {
            QFile f(p);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        auto writeBytes = [](const QString &p, const QByteArray &b) {
            QFile f(p);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(b);
            f.close();
        };

        // 1. First run: no state file -> normal start & creates valid state
        {
            QTemporaryDir dir;
            DailyInfoController c;
            c.setStorageDirectoryOverride(dir.path());
            c.setClockOverrideForTest(dt);
            QCOMPARE(c.stateError(), false);
            QCOMPARE(c.cardVisible(), true);
            QVERIFY(QFileInfo::exists(dir.path() + QStringLiteral("/zethropol_daily_info_state.json")));
        }

        // 2. Valid primary + valid backup created on subsequent save (markAsRead)
        const QByteArray validBackupJson = QByteArrayLiteral(
            "{\"activeCycleKey\":\"2026-12-13\",\"activeItemId\":\"ety-algoritma\","
            "\"lastReadCycleKey\":\"2026-12-13\",\"shownIds\":[\"ety-algoritma\",\"ast-venus-gun\"]}");

        // 3 & 7 & 9 & 10. Corrupt primary + valid backup -> recovers cleanly, preserves lastReadCycleKey, shownIds & activeItemId across restart
        {
            QTemporaryDir dir;
            const QString mainP = dir.path() + QStringLiteral("/zethropol_daily_info_state.json");
            const QString bakP = mainP + QStringLiteral(".bak");
            writeBytes(mainP, QByteArrayLiteral("{ CORRUPT JSON"));
            writeBytes(bakP, validBackupJson);

            DailyInfoController c;
            c.setClockOverrideForTest(dt);
            c.setStorageDirectoryOverride(dir.path());
            QCOMPARE(c.stateError(), false);
            QCOMPARE(c.cardVisible(), false); // lastReadCycleKey == 2026-12-13 preserved!
            QCOMPARE(c.itemId(), QStringLiteral("ety-algoritma"));
            QCOMPARE(c.shownCount(), 2);

            // Restart after recovery -> still consistent!
            DailyInfoController c2;
            c2.setClockOverrideForTest(dt);
            c2.setStorageDirectoryOverride(dir.path());
            QCOMPARE(c2.stateError(), false);
            QCOMPARE(c2.cardVisible(), false);
            QCOMPARE(c2.itemId(), QStringLiteral("ety-algoritma"));
            QCOMPARE(c2.shownCount(), 2);
        }

        // 4. Oversized primary (> 256 KiB) + valid backup -> recovers from backup
        {
            QTemporaryDir dir;
            const QString mainP = dir.path() + QStringLiteral("/zethropol_daily_info_state.json");
            const QString bakP = mainP + QStringLiteral(".bak");
            writeBytes(mainP, QByteArray(300 * 1024, 'X'));
            writeBytes(bakP, validBackupJson);

            DailyInfoController c;
            c.setClockOverrideForTest(dt);
            c.setStorageDirectoryOverride(dir.path());
            QCOMPARE(c.stateError(), false);
            QCOMPARE(c.cardVisible(), false);
            QCOMPARE(c.itemId(), QStringLiteral("ety-algoritma"));
        }

        // 5 & 8. Corrupt primary + corrupt backup -> safe error state, ZERO silent overwrite!
        {
            QTemporaryDir dir;
            const QString mainP = dir.path() + QStringLiteral("/zethropol_daily_info_state.json");
            const QString bakP = mainP + QStringLiteral(".bak");
            const QByteArray badMain = QByteArrayLiteral("{ BAD MAIN");
            const QByteArray badBak = QByteArrayLiteral("{ BAD BAK");
            writeBytes(mainP, badMain);
            writeBytes(bakP, badBak);

            DailyInfoController c;
            c.setStorageDirectoryOverride(dir.path());
            c.setClockOverrideForTest(dt);
            QCOMPARE(c.stateError(), true);
            QCOMPARE(c.cardVisible(), false);
            QCOMPARE(readBytes(mainP), badMain); // untouched!
            QCOMPARE(readBytes(bakP), badBak);   // untouched!
        }

        // 6. Oversized primary (> 256 KiB) + corrupt backup -> ZERO silent overwrite!
        {
            QTemporaryDir dir;
            const QString mainP = dir.path() + QStringLiteral("/zethropol_daily_info_state.json");
            const QString bakP = mainP + QStringLiteral(".bak");
            const QByteArray hugeMain(280 * 1024, 'A');
            const QByteArray badBak = QByteArrayLiteral("NOT_JSON");
            writeBytes(mainP, hugeMain);
            writeBytes(bakP, badBak);

            DailyInfoController c;
            c.setStorageDirectoryOverride(dir.path());
            c.setClockOverrideForTest(dt);
            QCOMPARE(c.stateError(), true);
            QCOMPARE(readBytes(mainP), hugeMain); // NO SILENT_RESET!
            QCOMPARE(readBytes(bakP), badBak);
        }
    }
};

QTEST_MAIN(DailyInfoTest)
#include "DailyInfoTest.moc"
