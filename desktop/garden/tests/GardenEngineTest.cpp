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

    void supportsFertilizeEditSearchPhotoAndSeasonalTip()
    {
        GardenEngine garden;
        QVERIFY(!garden.seasonalTip().isEmpty());

        QVERIFY(garden.addPlant(QStringLiteral("Test Orkide"), QStringLiteral("Orkide"),
                                QStringLiteral("Çalışma Odası"), QStringLiteral("Aydınlık Dolaylı"),
                                8, QStringLiteral("Daldırma sulama"), 21));
        garden.fertilizeSelectedPlant();
        QCOMPARE(garden.selectedPlant().value(QStringLiteral("fertilizeDays")).toInt(), 21);
        QVERIFY(!garden.selectedPlant().value(QStringLiteral("lastFertilized")).toString().isEmpty());

        QVERIFY(garden.updateSelectedPlant(QStringLiteral("Test Orkide 2"), QStringLiteral("Phalaenopsis"),
                                           QStringLiteral("Salon"), QStringLiteral("Yarı Gölge"),
                                           10, 28, QStringLiteral("Güncel ipucu")));
        QCOMPARE(garden.selectedPlant().value(QStringLiteral("name")).toString(), QStringLiteral("Test Orkide 2"));

        garden.setSelectedPlantPhoto(QStringLiteral("/tmp/test-orchid.png"));
        QVERIFY(garden.selectedPlant().value(QStringLiteral("photoUrl")).toString().contains(QStringLiteral("test-orchid.png")));

        garden.setSearchQuery(QStringLiteral("Orkide 2"));
        QCOMPARE(garden.plants().size(), 1);
        garden.setSearchQuery(QString());

        garden.deleteSelectedPlant();
    }
};

QTEST_MAIN(GardenEngineTest)
#include "GardenEngineTest.moc"
