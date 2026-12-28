#include "BabyCareEngine.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

class BabyCareCoreTest : public QObject
{
    Q_OBJECT

private slots:
    void testPretermCorrectedAgeLabel()
    {
        // Born 2026-06-01, due 2026-07-15 (44 days preterm), ref 2026-10-01 (122 days old -> 4 ay, corrected 78 days -> 2 ay 2 hafta)
        const QString label = BabyCareEngine::formatAgeLabel(
            QStringLiteral("2026-06-01"),
            QStringLiteral("2026-07-15"),
            QDate(2026, 10, 1));
        QVERIFY(label.contains(QStringLiteral("4 ay")));
        QVERIFY(label.contains(QStringLiteral("Düzeltilmiş:")));
        QVERIFY(label.contains(QStringLiteral("2 ay")));
    }

    void testWhoPercentiles()
    {
        // 6-month boy median weight is 7.9 kg -> P50 - P85 (Normal)
        QCOMPARE(BabyCareEngine::evaluateWhoWeightPercentile(6.0, QStringLiteral("boy"), 7.9),
                 QStringLiteral("P50 – P85 (Normal)"));
        // 6-month girl very low weight 5.0 kg -> < P3
        QCOMPARE(BabyCareEngine::evaluateWhoWeightPercentile(6.0, QStringLiteral("girl"), 5.0),
                 QStringLiteral("< P3 (Düşük)"));
        // 12-month boy height 76.0 cm -> P50 - P85 (Normal)
        QCOMPARE(BabyCareEngine::evaluateWhoHeightPercentile(12.0, QStringLiteral("boy"), 76.0),
                 QStringLiteral("P50 – P85 (Normal)"));
    }

    void testLoggingTimersDoubleDoseAndPersistence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        QString babyId;
        {
            BabyCareEngine eng(dir.path());
            babyId = eng.addBabyProfile(QStringLiteral("Deniz"),
                                        QDate::currentDate().addMonths(-4).toString(Qt::ISODate),
                                        QString(),
                                        QStringLiteral("girl"),
                                        QStringLiteral("A Rh+"),
                                        QStringLiteral("Yok"),
                                        QStringLiteral("Dr. Ayşe"));
            QVERIFY(!babyId.isEmpty());

            eng.setActiveCaregiver(QStringLiteral("Anne"));
            QVERIFY(!eng.logFeeding(QStringLiteral("bottle_formula"), QString(), 120, 15, QString(), QStringLiteral("İştahlı")).isEmpty());
            QVERIFY(!eng.logSleep(QStringLiteral("nap"), 55, QString()).isEmpty());
            QVERIFY(!eng.logDiaper(QStringLiteral("wet"), QStringLiteral("Normal"), QString()).isEmpty());

            // Vitamin D logged once -> triggers double-dose warning for same day
            QVERIFY(eng.checkDoubleDoseWarning(QStringLiteral("vitamin_d"), QString()).isEmpty());
            QVERIFY(!eng.logCareRoutine(QStringLiteral("vitamin_d"), QStringLiteral("3 damla"), 0.0, QString()).isEmpty());
            QVERIFY(!eng.checkDoubleDoseWarning(QStringLiteral("vitamin_d"), QString()).isEmpty());

            // Growth, milestone, vaccine
            QVERIFY(!eng.addGrowthRecord(QDate::currentDate().toString(Qt::ISODate), 6.2, 62.0, 40.5, QString()).isEmpty());
            QVERIFY(eng.toggleMilestone(QStringLiteral("ms_01"), QStringLiteral("İlk kez kaldırdı")));
            QVERIFY(eng.toggleVaccine(QStringLiteral("vac_hepB_1"), QStringLiteral("Hastanede yapıldı")));

            const QVariantMap stats = eng.todayStats();
            QCOMPARE(stats.value(QStringLiteral("feedingCount")).toInt(), 1);
            QCOMPARE(stats.value(QStringLiteral("bottleTotalMl")).toInt(), 120);
            QCOMPARE(stats.value(QStringLiteral("sleepTotalMinutes")).toInt(), 55);
            QCOMPARE(stats.value(QStringLiteral("wetDiapers")).toInt(), 1);
            QCOMPARE(stats.value(QStringLiteral("vitaminDGivenToday")).toBool(), true);
        }

        // Reload from disk and verify atomic persistence
        BabyCareEngine reloaded(dir.path());
        QCOMPARE(reloaded.activeBabyId(), babyId);
        QCOMPARE(reloaded.recentEvents().size(), 4);
        QCOMPARE(reloaded.growthRecords().size(), 1);
    }

    void testMultiCaregiverLosslessSyncAndDoctorReport()
    {
        QTemporaryDir dirMom;
        QTemporaryDir dirDad;
        QTemporaryDir sharedDir;
        QVERIFY(dirMom.isValid() && dirDad.isValid() && sharedDir.isValid());

        BabyCareEngine mom(dirMom.path());
        const QString sharedBabyId = mom.addBabyProfile(QStringLiteral("Ege"),
                                                        QDate::currentDate().addMonths(-6).toString(Qt::ISODate),
                                                        QString(),
                                                        QStringLiteral("boy"),
                                                        QStringLiteral("0 Rh+"),
                                                        QString(),
                                                        QString());
        mom.setActiveCaregiver(QStringLiteral("Anne"));
        mom.logFeeding(QStringLiteral("breast"), QStringLiteral("left"), 0, 18, QString(), QString());

        const QString syncFile = QDir(sharedDir.path()).filePath(QStringLiteral("mom.zbc-sync"));
        QVERIFY(mom.exportSyncPackage(syncFile));

        // Dad imports Mom's package, switches to Ege, and logs a bottle feeding
        BabyCareEngine dad(dirDad.path());
        QVERIFY(dad.importAndMergeSyncPackage(syncFile) > 0);
        QVERIFY(dad.selectBaby(sharedBabyId));
        dad.setActiveCaregiver(QStringLiteral("Baba"));
        dad.logFeeding(QStringLiteral("bottle_breastmilk"), QString(), 110, 12, QString(), QString());
        QCOMPARE(dad.feedingEvents().size(), 2);

        // Shared folder sync brings Dad's feeding back to Mom without losing Mom's event
        QVERIFY(dad.setSharedFolderPath(sharedDir.path()));
        QVERIFY(dad.syncWithSharedFolder() >= 0);

        QVERIFY(mom.setSharedFolderPath(sharedDir.path()));
        QVERIFY(mom.syncWithSharedFolder() >= 1);
        QCOMPARE(mom.feedingEvents().size(), 2);

        // Printable doctor report HTML export
        const QString reportPath = QDir(sharedDir.path()).filePath(QStringLiteral("report.html"));
        QVERIFY(mom.exportDoctorReportHtml(reportPath, 14));
        QFile rf(reportPath);
        QVERIFY(rf.open(QIODevice::ReadOnly));
        const QString html = QString::fromUtf8(rf.readAll());
        QVERIFY(html.contains(QStringLiteral("Zethropol BabyCare")));
        QVERIFY(html.contains(QStringLiteral("Ege")));
    }

    void testIllnessAndSupplementGuideAndSearch()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        BabyCareEngine eng(dir.path());

        QVERIFY(eng.illnessGuide().size() >= 12);
        QVERIFY(eng.supplementGuide().size() >= 6);
        QVERIFY(eng.emergencyRedFlags().size() >= 5);

        eng.setIllnessCategory(QStringLiteral("Solunum"));
        QCOMPARE(eng.illnessGuide().size(), 2);

        eng.setIllnessCategory(QStringLiteral("Tümü"));
        eng.setIllnessQuery(QStringLiteral("kolik"));
        QCOMPARE(eng.illnessGuide().size(), 1);
        QVERIFY(eng.illnessGuide().first().toMap().value(QStringLiteral("title")).toString().contains(QStringLiteral("Kolik")));
    }
};

QTEST_MAIN(BabyCareCoreTest)
#include "BabyCareCoreTest.moc"
