#include "PetCareEngine.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

class PetCareEngineTest : public QObject
{
    Q_OBJECT

private slots:
    void evaluatesZoonosisTriageBreedsAndExportsPassport()
    {
        PetCareEngine pet;

        // Bird fungal/mite crusty beak -> zoonosis/hygiene warning
        const QVariantMap birdTriage = pet.evaluateSymptoms(
            QStringLiteral("Kuş"), {QStringLiteral("bird_crusty_beak")});
        QCOMPARE(birdTriage.value(QStringLiteral("zoonosisRisk")).toBool(), true);
        QVERIFY(birdTriage.value(QStringLiteral("zoonosisMessage")).toString().contains(QStringLiteral("eldiven")));

        // Trauma/bleeding -> ACİL VETERİNER
        const QVariantMap urgentTriage = pet.evaluateSymptoms(
            QStringLiteral("Kuş"), {QStringLiteral("bird_trauma_bleeding")});
        QCOMPARE(urgentTriage.value(QStringLiteral("urgency")).toString(), QStringLiteral("ACİL VETERİNER"));

        // Cat circular hairloss -> ringworm zoonosis warning
        const QVariantMap catTriage = pet.evaluateSymptoms(
            QStringLiteral("Kedi"), {QStringLiteral("mammal_circular_hairloss")});
        QCOMPARE(catTriage.value(QStringLiteral("zoonosisRisk")).toBool(), true);

        // Breed identification (Maskeli Aşk Kuşu)
        const QVariantList breeds = pet.identifyBreed(
            QStringLiteral("Kuş"), QStringLiteral("Kısa"),
            QStringLiteral("Renkli / Siyah Maskeli"), QStringLiteral("Kıvrık Gaga"),
            QStringLiteral("Küçük"));
        QVERIFY(!breeds.isEmpty());
        QCOMPARE(breeds.first().toMap().value(QStringLiteral("breed")).toString(),
                 QStringLiteral("Maskeli Aşk Kuşu (Agapornis)"));

        // Passport export
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString mdPath = dir.filePath(QStringLiteral("passport.md"));
        QVERIFY(pet.exportPassport(QStringLiteral("md"), mdPath));
        QVERIFY(QFile::exists(mdPath));
    }
};

QTEST_MAIN(PetCareEngineTest)
#include "PetCareEngineTest.moc"
