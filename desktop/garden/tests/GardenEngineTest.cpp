#include "GardenEngine.h"

#include <QtTest/QtTest>

class GardenEngineTest : public QObject
{
    Q_OBJECT

private slots:
    void identifiesPlantsByTraitsAndSupportsCustomSpecies()
    {
        GardenEngine garden;

        const QVariantList matches = garden.identifyByTraits(
            QStringLiteral("Delikli / Parçalı"),
            QStringLiteral("Çiçeksiz"),
            QStringLiteral("Dik / Gövdeli"),
            QStringLiteral("Yok"));
        QVERIFY(!matches.isEmpty());
        QCOMPARE(matches.first().toMap().value(QStringLiteral("species")).toString(),
                 QStringLiteral("Monstera Deliciosa"));

        QVERIFY(garden.addSpeciesToCatalog(
            QStringLiteral("Özel Zethropol Çiçeği"),
            QStringLiteral("Küçük Oval"),
            QStringLiteral("Sarı / Turuncu"),
            QStringLiteral("Sarmaşık / Sarkıcı"),
            QStringLiteral("Kokulu / Aromatik"),
            3,
            QStringLiteral("Direkt Güneş"),
            QStringLiteral("Haftada iki kez sulayın.")));

        const QVariantList customMatches = garden.identifyByTraits(
            QStringLiteral("Küçük Oval"),
            QStringLiteral("Sarı / Turuncu"),
            QStringLiteral("Sarmaşık / Sarkıcı"),
            QStringLiteral("Kokulu / Aromatik"));
        QVERIFY(!customMatches.isEmpty());
        QCOMPARE(customMatches.first().toMap().value(QStringLiteral("species")).toString(),
                 QStringLiteral("Özel Zethropol Çiçeği"));
    }
};

QTEST_MAIN(GardenEngineTest)
#include "GardenEngineTest.moc"
