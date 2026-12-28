#include "SelfCareEngine.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

class SelfCareCoreTest : public QObject
{
    Q_OBJECT

private slots:
    void testPaoAndExpiryFreshness()
    {
        const QDate ref(2026, 12, 28);
        // Opened 2026-06-01 with 6M PAO -> deadline 2026-12-01 -> expired
        const QVariantMap expired = SelfCareEngine::evaluateProductFreshness(
            QStringLiteral("2026-06-01"), 6, QStringLiteral("2028-01-01"), ref);
        QCOMPARE(expired.value(QStringLiteral("severity")).toString(), QStringLiteral("expired"));

        // Opened 2026-07-10 with 6M PAO -> deadline 2027-01-10 (13 days left) -> warning
        const QVariantMap warn = SelfCareEngine::evaluateProductFreshness(
            QStringLiteral("2026-07-10"), 6, QString(), ref);
        QCOMPARE(warn.value(QStringLiteral("severity")).toString(), QStringLiteral("warning"));
    }

    void testIngredientCompatibilityEngine()
    {
        const QVariantList conflicts = SelfCareEngine::analyzeRoutineCompatibility(
            {QStringLiteral("Retinol 0.3%"), QStringLiteral("AHA Glikolik Asit %7")},
            QStringLiteral("Akşam"),
            false);
        // Should flag Retinol+AHA/BHA AND Missing Morning SPF!
        QVERIFY(conflicts.size() >= 2);

        const QVariantList hairWarn = SelfCareEngine::analyzeRoutineCompatibility(
            {QStringLiteral("Hidrolize Keratin Maske"), QStringLiteral("SLS Sülfatlı Şampuan")},
            QStringLiteral("Haftalık"),
            true);
        QCOMPARE(hairWarn.size(), 1);
    }

    void testRoutinesShelfGuidesAndPersistence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        {
            SelfCareEngine eng(dir.path());
            eng.setHairType(QStringLiteral("Boyalı / İşlem Görmüş"));
            eng.setBodyType(QStringLiteral("Kuru / Hassas"));
            QVERIFY(eng.hairCareRecommendation().value(QStringLiteral("conditionerActives")).toString().contains(QStringLiteral("Keratin")));
            QVERIFY(eng.bodyWashRecommendation().value(QStringLiteral("recommendedType")).toString().contains(QStringLiteral("Syndet")));
            QVERIFY(eng.supplementGuide().size() >= 7);

            const QString firstStepId = eng.morningSteps().first().toMap().value(QStringLiteral("id")).toString();
            QVERIFY(eng.toggleRoutineStepToday(firstStepId));
            QVERIFY(eng.routineStats().value(QStringLiteral("todayDone")).toInt() >= 1);

            const QString pid = eng.addProduct(QStringLiteral("Retinol Gece Serumu"),
                                               QStringLiteral("Lab"),
                                               QStringLiteral("Cilt"),
                                               QStringLiteral("Serum / Aktif"),
                                               QStringLiteral("Akşam"),
                                               QStringLiteral("Retinol, Seramid"),
                                               QDate::currentDate().toString(Qt::ISODate),
                                               6,
                                               QString());
            QVERIFY(!pid.isEmpty());
            QVERIFY(!eng.compatibilitySynergies().isEmpty());

            const QString htmlPath = QDir(dir.path()).filePath(QStringLiteral("selfcare.html"));
            QVERIFY(eng.exportRoutineReportHtml(htmlPath));
            QFile f(htmlPath);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QVERIFY(QString::fromUtf8(f.readAll()).contains(QStringLiteral("Retinol Gece Serumu")));
        }

        SelfCareEngine reloaded(dir.path());
        QCOMPARE(reloaded.hairType(), QStringLiteral("Boyalı / İşlem Görmüş"));
        QCOMPARE(reloaded.bodyType(), QStringLiteral("Kuru / Hassas"));
    }
};

QTEST_MAIN(SelfCareCoreTest)
#include "SelfCareCoreTest.moc"
