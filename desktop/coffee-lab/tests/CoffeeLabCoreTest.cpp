#include "CoffeeLabEngine.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

class CoffeeLabCoreTest : public QObject
{
    Q_OBJECT

private slots:
    void testBeansBrewsComparisonAndPersistence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        QString bid;
        {
            CoffeeLabEngine eng(dir.path());
            bid = eng.addBean(QStringLiteral("Kenya AA Nyeri"),
                              QStringLiteral("RoastLab"),
                              QStringLiteral("Kenya"),
                              QStringLiteral("Yıkanmış (Washed)"),
                              QStringLiteral("Açık (Light)"),
                              QDate::currentDate().addDays(-12).toString(Qt::ISODate),
                              250.0,
                              QStringLiteral("Frenk üzümü, greyfurt"));
            QVERIFY(!bid.isEmpty());

            const QString idA = eng.logBrew(bid, QStringLiteral("V60"), 15.0, 240.0, 91.0,
                                            QStringLiteral("24 klik"), 135,
                                            QStringLiteral("Eksik / Ekşi (Under-extracted)"),
                                            5, 2, 2, 3, 3, 7.0, QStringLiteral("Ekşi"), QString(), false);
            const QString idB = eng.logBrew(bid, QStringLiteral("V60"), 15.0, 240.0, 94.0,
                                            QStringLiteral("20 klik"), 165,
                                            QStringLiteral("Dengeli (Sweet Spot)"),
                                            4, 5, 4, 5, 5, 9.2, QStringLiteral("Frenk üzümü"), QString(), true);
            QVERIFY(!idA.isEmpty() && !idB.isEmpty());

            // 250 - 15 - 15 = 220g remaining
            QCOMPARE(eng.activeBean().value(QStringLiteral("gramsRemaining")).toDouble(), 220.0);

            eng.setCompareBrewAId(idA);
            eng.setCompareBrewBId(idB);
            const QVariantMap delta = eng.compareDelta();
            QCOMPARE(delta.value(QStringLiteral("deltaTempText")).toString(), QStringLiteral("+3.0 °C"));
            QCOMPARE(delta.value(QStringLiteral("deltaDurationText")).toString(), QStringLiteral("+30 sn"));
            QVERIFY(delta.value(QStringLiteral("winner")).toString().contains(QStringLiteral("Demleme B")));

            const QString htmlPath = QDir(dir.path()).filePath(QStringLiteral("journal.html"));
            QVERIFY(eng.exportBrewJournalHtml(htmlPath));
            QFile f(htmlPath);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QVERIFY(QString::fromUtf8(f.readAll()).contains(QStringLiteral("Kenya AA Nyeri")));
        }

        CoffeeLabEngine reloaded(dir.path());
        QCOMPARE(reloaded.activeBeanId(), bid);
        QCOMPARE(reloaded.activeBean().value(QStringLiteral("gramsRemaining")).toDouble(), 220.0);
    }

    void testMoodRecommenderAndDialInAdvice()
    {
        const QVariantMap rec = CoffeeLabEngine::recommendForMood(
            QStringLiteral("Meyvemsi & Ferah"),
            QStringLiteral("Soğuk / Buzlu"),
            QStringLiteral("Sade (Sütsüz)"),
            QStringLiteral("Normal / Yüksek Kafein"));
        QVERIFY(rec.value(QStringLiteral("drink")).toString().contains(QStringLiteral("Iced")));
        QCOMPARE(rec.value(QStringLiteral("method")).toString(), QStringLiteral("V60"));

        const QString advice = CoffeeLabEngine::dialInAdvice(
            QStringLiteral("Aşırı / Acı (Over-extracted)"), QStringLiteral("V60"), 94.0);
        QVERIFY(advice.contains(QStringLiteral("kalınlaştırın")));
    }

    void testOverpassCafeJsonParserAndDistanceSort()
    {
        const QByteArray sample = R"({
            "elements": [
                {"type":"node","id":1,"lat":40.9990,"lon":29.0350,"tags":{"name":"Uzak Kafe","amenity":"cafe","addr:street":"Bağdat Cd"}},
                {"type":"node","id":2,"lat":40.9905,"lon":29.0290,"tags":{"name":"Yakın Roastery","shop":"coffee","addr:street":"Moda Cd","opening_hours":"08:00-22:00"}}
            ]
        })";
        const QVariantList cafes = CoffeeLabEngine::parseOverpassCafesJson(sample, 40.9900, 29.0290);
        QCOMPARE(cafes.size(), 2);
        QCOMPARE(cafes.first().toMap().value(QStringLiteral("name")).toString(), QStringLiteral("Yakın Roastery"));
        QVERIFY(cafes.first().toMap().value(QStringLiteral("distanceMeters")).toDouble()
                < cafes.last().toMap().value(QStringLiteral("distanceMeters")).toDouble());
    }

    void testTurkeyCitiesAndDistrictsSelector()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        CoffeeLabEngine eng(dir.path());

        QCOMPARE(eng.turkeyCities().size(), 81);
        QCOMPARE(eng.selectedCity(), QStringLiteral("İstanbul"));
        QVERIFY(eng.currentCityDistricts().contains(QStringLiteral("Kadıköy")));

        eng.setSelectedCity(QStringLiteral("Ankara"));
        QCOMPARE(eng.selectedCity(), QStringLiteral("Ankara"));
        QCOMPARE(eng.selectedDistrict(), QStringLiteral("Çankaya"));
        QVERIFY(eng.currentCityDistricts().contains(QStringLiteral("Yenimahalle")));

        const QByteArray sampleNb = R"({
            "elements": [
                {"type":"node","tags":{"name":"Moda","place":"neighbourhood"}},
                {"type":"node","tags":{"name":"Caferağa","place":"suburb"}}
            ]
        })";
        const QStringList nbs = CoffeeLabEngine::parseOverpassNeighborhoodsJson(sampleNb);
        QCOMPARE(nbs.first(), QStringLiteral("Tüm İlçe"));
        QVERIFY(nbs.contains(QStringLiteral("Moda")));
        QVERIFY(nbs.contains(QStringLiteral("Caferağa")));

        const QString mapUrl = CoffeeLabEngine::buildCafeMapUrl(QStringLiteral("Moda Coffee"), 40.9850, 29.0250);
        QVERIFY(mapUrl.startsWith(QStringLiteral("https://www.google.com/maps/search/")));
        QVERIFY(mapUrl.contains(QStringLiteral("40.985000")));
    }
};

QTEST_MAIN(CoffeeLabCoreTest)
#include "CoffeeLabCoreTest.moc"
