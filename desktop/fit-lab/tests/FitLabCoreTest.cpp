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

    void testBodyMeasurementsBmiDeltaAndPersistence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        {
            FitLabEngine engine(dir.path());
            engine.setDesktopNotificationsEnabled(false);

            const QString id1 = engine.addBodyMeasurement(
                QStringLiteral("2027-01-01"), 82.0, 180.0, 20.5, 41.0, 7.0, QStringLiteral("Başlangıç"));
            const QString id2 = engine.addBodyMeasurement(
                QStringLiteral("2027-02-01"), 79.5, 180.0, 18.2, 42.5, 6.0, QStringLiteral("1. ay"), QStringLiteral("/tmp/inbody.pdf"));
            QVERIFY(!id1.isEmpty() && !id2.isEmpty());
            QCOMPARE(engine.bodyMeasurements().size(), 2);

            const QVariantMap sum = engine.bodySummary();
            QVERIFY(sum.value(QStringLiteral("hasData")).toBool());
            QCOMPARE(sum.value(QStringLiteral("latestWeightKg")).toDouble(), 79.5);
            QCOMPARE(sum.value(QStringLiteral("latestBmi")).toDouble(), 24.5);
            QCOMPARE(sum.value(QStringLiteral("bmiCategory")).toString(), QStringLiteral("Normal"));
            QCOMPARE(sum.value(QStringLiteral("weightDelta")).toDouble(), -2.5);
            QCOMPARE(sum.value(QStringLiteral("bodyFatDelta")).toDouble(), -2.3);
            QCOMPARE(sum.value(QStringLiteral("muscleDelta")).toDouble(), 1.5);
        }

        // Verify persistence across reload
        FitLabEngine reloaded(dir.path());
        QCOMPARE(reloaded.bodyMeasurements().size(), 2);
        const QString firstId = reloaded.bodyMeasurements().first().toMap().value(QStringLiteral("id")).toString();
        QVERIFY(reloaded.deleteBodyMeasurement(firstId));
        QCOMPARE(reloaded.bodyMeasurements().size(), 1);
    }
};

QTEST_MAIN(FitLabCoreTest)
#include "FitLabCoreTest.moc"
