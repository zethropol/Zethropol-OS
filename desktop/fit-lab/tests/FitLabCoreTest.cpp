#include "FitLabEngine.h"

#include <QTemporaryDir>
#include <QtTest>

class FitLabCoreTest : public QObject
{
    Q_OBJECT

private slots:
    void testExerciseLibraryFiltersAndHomeAdaptation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        FitLabEngine engine(dir.path());
        engine.setDesktopNotificationsEnabled(false);

        QVERIFY(engine.exercises().size() >= 40);
        QVERIFY(engine.supplements().size() >= 15);
        QCOMPARE(engine.programs().size(), 6);

        // Filter aerobic + home
        engine.setEnergyFilter(QStringLiteral("Aerobik"));
        engine.setEnvFilter(QStringLiteral("Ev"));
        QVERIFY(!engine.exercises().isEmpty());
        for (const QVariant &v : engine.exercises()) {
            QCOMPARE(v.toMap().value(QStringLiteral("energySystem")).toString(), QStringLiteral("Aerobik"));
        }

        // Selecting Gym program while profile is Home + No Equipment adapts exercises automatically
        engine.updateProfile(QStringLiteral("Kuvvet"), QStringLiteral("Ev"), QStringLiteral("Başlangıç"), QStringLiteral("Ekipmansız"), 3, 45);
        QVERIFY(engine.selectActiveProgram(QStringLiteral("prog-strength")));
        const QVariantList days = engine.activeProgramPlan().value(QStringLiteral("days")).toList();
        QVERIFY(!days.isEmpty());
        QVERIFY(days.first().toMap().value(QStringLiteral("exercisesText")).toString().contains(QStringLiteral("Uyarlandı")));
    }

    void testSupplementsEvidenceWorkoutLogsAndPrTracking()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        FitLabEngine engine(dir.path());
        engine.setDesktopNotificationsEnabled(false);

        engine.setSupplementEvidenceFilter(QStringLiteral("A"));
        QVERIFY(engine.supplements().size() >= 5);

        const QString s1 = engine.logStrengthWorkout(QStringLiteral("Barbell Back Squat"), 4, 8, 80.0, 45, 8, 4, QStringLiteral("Temiz form"));
        const QString s2 = engine.logStrengthWorkout(QStringLiteral("Barbell Back Squat"), 3, 5, 95.0, 45, 9, 2, QStringLiteral("Yeni PR"));
        const QString c1 = engine.logCardioWorkout(QStringLiteral("Zone 2 Koşu"), 35, 5.2, 9, 2, QStringLiteral("Yüksek efor"));
        QVERIFY(!s1.isEmpty() && !s2.isEmpty() && !c1.isEmpty());

        QCOMPARE(engine.personalRecords().size(), 1);
        QCOMPARE(engine.personalRecords().first().toMap().value(QStringLiteral("bestWeightKg")).toDouble(), 95.0);
        QVERIFY(engine.stats().value(QStringLiteral("recoveryAlert")).toBool());

        // Timer transitions cleanly
        engine.startRestTimer(60);
        QVERIFY(engine.timerRunning());
        QCOMPARE(engine.timerDisplay(), QStringLiteral("01:00"));
        engine.stopTimer();
        QVERIFY(!engine.timerRunning());
    }
};

QTEST_MAIN(FitLabCoreTest)
#include "FitLabCoreTest.moc"
