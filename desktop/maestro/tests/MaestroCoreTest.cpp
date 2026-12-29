#include "MaestroEngine.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

class MaestroCoreTest : public QObject
{
    Q_OBJECT

private slots:
    void testEcosystemScanSmartTasksAndWheelOfLife()
    {
        QTemporaryDir dataDir;
        QTemporaryDir ecoRoot;
        QVERIFY(dataDir.isValid() && ecoRoot.isValid());

        // Seed synthetic FitLab + ReadSpace + FermentLab data files
        QDir(ecoRoot.path()).mkpath(QStringLiteral("zethropol-read-space"));
        QFile rf(QDir(ecoRoot.path()).filePath(QStringLiteral("zethropol-read-space/read_space_data.json")));
        QVERIFY(rf.open(QIODevice::WriteOnly));
        rf.write(R"({"dailyPageGoal":30,"books":[{"status":"reading"}],"logs":[]})");
        rf.close();

        QDir(ecoRoot.path()).mkpath(QStringLiteral("zethropol-ferment-lab"));
        QFile ff(QDir(ecoRoot.path()).filePath(QStringLiteral("zethropol-ferment-lab/ferment_lab_data.json")));
        QVERIFY(ff.open(QIODevice::WriteOnly));
        ff.write(R"({"batches":[{"status":"active","notifiedBurpDue":true}]})");
        ff.close();

        MaestroEngine engine(dataDir.path(), ecoRoot.path());
        engine.setDesktopNotificationsEnabled(false);

        QCOMPARE(engine.wheelOfLife().size(), 5);
        QVERIFY(engine.dailyTasks().size() >= 4);

        // Hydration & Nutrition checks raise nutrition score
        engine.addWaterMl(1500);
        engine.toggleNutritionCheck(QStringLiteral("protein"));
        engine.toggleNutritionCheck(QStringLiteral("veggies"));
        QCOMPARE(engine.todayCheckIn().value(QStringLiteral("waterMl")).toInt(), 1500);

        // Custom task & habit streak
        const QString tid = engine.addCustomTask(QStringLiteral("Masa düzenle"), QStringLiteral("Düzen"));
        QVERIFY(!tid.isEmpty());
        QVERIFY(engine.toggleTaskDone(tid));

        const QString hid = engine.addHabit(QStringLiteral("Sabah meditasyonu"), QStringLiteral("Öz Bakım"));
        QVERIFY(!hid.isEmpty());
        QVERIFY(engine.toggleHabitToday(hid));

        // Weekly reflection
        const QString rid = engine.addWeeklyReflection(QStringLiteral("Düzenli okudum"), QStringLiteral("Geç uyudum"), QStringLiteral("23:00 uyku"));
        QVERIFY(!rid.isEmpty());
        QCOMPARE(engine.weeklyReflections().size(), 1);

        // Security boundary: non-allowlisted binary MUST be rejected
        QVERIFY(!engine.launchEcosystemApp(QStringLiteral("/bin/sh")));

        // Focus timer
        engine.startFocusTimer(25, 5);
        QVERIFY(engine.focusRunning());
        QCOMPARE(engine.focusDisplay(), QStringLiteral("25:00"));
        engine.stopFocusTimer();
        QVERIFY(!engine.focusRunning());
    }
};

QTEST_MAIN(MaestroCoreTest)
#include "MaestroCoreTest.moc"
