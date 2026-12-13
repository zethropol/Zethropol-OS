#include "SerendipityModel.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QSet>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>

using namespace zethropol::serendipity;

class SerendipityTest : public QObject
{
    Q_OBJECT

private slots:
    void testInitial100CatalogIntegrity();
    void testDailyCycle1900Istanbul();
    void testDailyLocationPersistsAcrossRestart();
    void testNoRepeatAndFullCycleExhaustion();
    void testExternalCatalogAdditionAndDeletion();
    void testCorruptStateFilePreserved();
    void testOfflineFallbackAndSecurity();
    void testHighResPhotoSelectionAndGibsFallback();
    void testTwoSentenceFormatter();
    void testQmlFullRepresentationAndResize();
};

void SerendipityTest::testInitial100CatalogIntegrity()
{
    QTemporaryDir dataDir;
    QTemporaryDir cacheDir;
    QVERIFY(dataDir.isValid() && cacheDir.isValid());

    SerendipityModel model;
    model.setNetworkEnabled(false);
    model.setCacheDirectoryOverride(cacheDir.path());
    model.setDataDirectoryOverride(dataDir.path());

    QCOMPARE(model.catalogSize(), 100);

    const QVariantList all = model.allLocations();
    QSet<QString> ids;
    QSet<QString> names;
    QHash<QString, int> categories;

    for (const QVariant &v : all) {
        const QVariantMap m = v.toMap();
        const QString id = m.value(QStringLiteral("id")).toString();
        const QString name = m.value(QStringLiteral("name")).toString();
        const QString country = m.value(QStringLiteral("country")).toString();
        const QString cat = m.value(QStringLiteral("category")).toString();
        const double lat = m.value(QStringLiteral("latitude")).toDouble();
        const double lon = m.value(QStringLiteral("longitude")).toDouble();
        const QVariantList fb = m.value(QStringLiteral("fallbackSummaryTr")).toList();

        QVERIFY(!id.isEmpty());
        QVERIFY(!name.isEmpty());
        QVERIFY(!country.isEmpty());
        QVERIFY(!ids.contains(id));
        QVERIFY(!names.contains(name));
        QVERIFY(lat >= -90.0 && lat <= 90.0);
        QVERIFY(lon >= -180.0 && lon <= 180.0);
        QCOMPARE(fb.size(), 2);
        QVERIFY(!fb.at(0).toString().trimmed().isEmpty());
        QVERIFY(!fb.at(1).toString().trimmed().isEmpty());

        ids.insert(id);
        names.insert(name);
        categories[cat] += 1;
    }

    QCOMPARE(ids.size(), 100);
    QCOMPARE(categories.size(), 6);
    for (auto it = categories.cbegin(); it != categories.cend(); ++it) {
        QVERIFY2(it.value() >= 16 && it.value() <= 17, qPrintable(it.key()));
    }
}

void SerendipityTest::testDailyCycle1900Istanbul()
{
    const QTimeZone ist(QByteArrayLiteral("Europe/Istanbul"));
    QVERIFY(ist.isValid());

    // 18:59 Europe/Istanbul on 2026-12-13 -> belongs to previous day 2026-12-12
    const QDateTime before19(QDate(2026, 12, 13), QTime(18, 59, 59), ist);
    QCOMPARE(SerendipityModel::computeCycleKey(before19.toUTC()), QStringLiteral("2026-12-12"));

    // 19:00 Europe/Istanbul on 2026-12-13 -> belongs to current day 2026-12-13
    const QDateTime at19(QDate(2026, 12, 13), QTime(19, 0, 0), ist);
    QCOMPARE(SerendipityModel::computeCycleKey(at19.toUTC()), QStringLiteral("2026-12-13"));

    // 00:05 Europe/Istanbul on 2026-12-14 -> still belongs to 2026-12-13
    const QDateTime afterMidnight(QDate(2026, 12, 14), QTime(0, 5, 0), ist);
    QCOMPARE(SerendipityModel::computeCycleKey(afterMidnight.toUTC()), QStringLiteral("2026-12-13"));
}

void SerendipityTest::testDailyLocationPersistsAcrossRestart()
{
    QTemporaryDir dataDir;
    QTemporaryDir cacheDir;
    QVERIFY(dataDir.isValid() && cacheDir.isValid());

    const QTimeZone ist(QByteArrayLiteral("Europe/Istanbul"));
    const QDateTime t1(QDate(2026, 12, 13), QTime(19, 10, 0), ist);
    const QDateTime t2(QDate(2026, 12, 14), QTime(18, 55, 0), ist); // same cycle
    const QDateTime t3(QDate(2026, 12, 14), QTime(19, 1, 0), ist);  // next cycle

    QString firstId;
    {
        SerendipityModel m1;
        m1.setNetworkEnabled(false);
        m1.setCacheDirectoryOverride(cacheDir.path());
        m1.setClockOverride(t1.toUTC());
        m1.setDataDirectoryOverride(dataDir.path());
        firstId = m1.currentLocation().value(QStringLiteral("id")).toString();
        QVERIFY(!firstId.isEmpty());
        QCOMPARE(m1.activeCycleKey(), QStringLiteral("2026-12-13"));
    }

    // Restart before 19:00 next day -> exact same daily location preserved
    {
        SerendipityModel m2;
        m2.setNetworkEnabled(false);
        m2.setCacheDirectoryOverride(cacheDir.path());
        m2.setClockOverride(t2.toUTC());
        m2.setDataDirectoryOverride(dataDir.path());
        QCOMPARE(m2.currentLocation().value(QStringLiteral("id")).toString(), firstId);
        QCOMPARE(m2.activeCycleKey(), QStringLiteral("2026-12-13"));

        // Advance clock past 19:00 -> new unshown location selected
        m2.setClockOverride(t3.toUTC());
        m2.refreshDailyCycle();
        const QString nextId = m2.currentLocation().value(QStringLiteral("id")).toString();
        QVERIFY(!nextId.isEmpty());
        QVERIFY(nextId != firstId);
        QCOMPARE(m2.activeCycleKey(), QStringLiteral("2026-12-14"));
    }
}

void SerendipityTest::testNoRepeatAndFullCycleExhaustion()
{
    QTemporaryDir dataDir;
    QTemporaryDir cacheDir;
    QVERIFY(dataDir.isValid() && cacheDir.isValid());

    SerendipityModel model;
    model.setNetworkEnabled(false);
    model.setCacheDirectoryOverride(cacheDir.path());
    model.setDataDirectoryOverride(dataDir.path());

    QSet<QString> seenInCycle1;
    seenInCycle1.insert(model.currentLocation().value(QStringLiteral("id")).toString());
    QCOMPARE(model.cycleCount(), 1);

    // Discover remaining 99 locations -> must produce 100 unique IDs with 0 repeats
    for (int i = 1; i < 100; ++i) {
        model.discoverNext();
        const QString id = model.currentLocation().value(QStringLiteral("id")).toString();
        QVERIFY2(!seenInCycle1.contains(id), qPrintable(QStringLiteral("Repeated before exhaustion: ") + id));
        seenInCycle1.insert(id);
    }
    QCOMPARE(seenInCycle1.size(), 100);
    QCOMPARE(model.shownCount(), 100);
    QCOMPARE(model.cycleCount(), 1);

    const QString lastOfCycle1 = model.currentLocation().value(QStringLiteral("id")).toString();

    // 101st discovery -> starts cycle 2, must NOT equal lastOfCycle1
    model.discoverNext();
    QCOMPARE(model.cycleCount(), 2);
    QCOMPARE(model.shownCount(), 1);
    const QString firstOfCycle2 = model.currentLocation().value(QStringLiteral("id")).toString();
    QVERIFY(firstOfCycle2 != lastOfCycle1);
}

void SerendipityTest::testExternalCatalogAdditionAndDeletion()
{
    QTemporaryDir dataDir;
    QTemporaryDir cacheDir;
    QVERIFY(dataDir.isValid() && cacheDir.isValid());

    SerendipityModel model;
    model.setNetworkEnabled(false);
    model.setCacheDirectoryOverride(cacheDir.path());
    model.setDataDirectoryOverride(dataDir.path());

    // Exhaust all 100 initial locations
    for (int i = 1; i < 100; ++i) {
        model.discoverNext();
    }
    QCOMPARE(model.shownCount(), 100);

    // Add 1 new external location -> must be picked next as unshown without resetting cycle
    const QString catDir = dataDir.path() + QStringLiteral("/catalogs");
    QDir().mkpath(catDir);
    const QString extFile = catDir + QStringLiteral("/extra.json");
    {
        QFile f(extFile);
        QVERIFY(f.open(QIODevice::WriteOnly));
        const QByteArray payload = R"({
            "schemaVersion": 1,
            "locations": [{
                "id": "ext-test-101",
                "name": "Harici Test Noktası",
                "latitude": 39.9208,
                "longitude": 32.8541,
                "country": "Türkiye",
                "category": "culture",
                "infoUrl": "https://tr.wikipedia.org/wiki/Ankara",
                "imagery": {"suitable": true, "preferredProvider": "nasa_gibs", "zoomLevel": 9},
                "fallbackSummaryTr": [
                    "Bu kayıt harici katalog genişletme testini doğrulamak için eklenmiştir.",
                    "Yeni eklenen konumlar mevcut döngü sıfırlanmadan keşfedilmemiş havuzda yer alır."
                ]
            }]
        })";
        f.write(payload);
    }

    QVERIFY(model.reloadCatalog());
    QCOMPARE(model.catalogSize(), 101);
    model.discoverNext();
    QCOMPARE(model.currentLocation().value(QStringLiteral("id")).toString(), QStringLiteral("ext-test-101"));
    QCOMPARE(model.cycleCount(), 1);
    QCOMPARE(model.shownCount(), 101);

    // Delete external file -> ID pruned cleanly from shownIds, no broken reference
    QVERIFY(QFile::remove(extFile));
    QVERIFY(model.reloadCatalog());
    QCOMPARE(model.catalogSize(), 100);
    QVERIFY(!model.shownIds().contains(QStringLiteral("ext-test-101")));
}

void SerendipityTest::testCorruptStateFilePreserved()
{
    QTemporaryDir dataDir;
    QTemporaryDir cacheDir;
    QVERIFY(dataDir.isValid() && cacheDir.isValid());

    const QString statePath = dataDir.path() + QStringLiteral("/zethropol_serendipity_state.json");
    const QByteArray corruptContent = "{ BROKEN_JSON_DO_NOT_OVERWRITE";
    {
        QFile f(statePath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(corruptContent);
    }

    SerendipityModel model;
    model.setNetworkEnabled(false);
    model.setCacheDirectoryOverride(cacheDir.path());
    model.setDataDirectoryOverride(dataDir.path());

    QVERIFY(model.stateCorrupted());
    QVERIFY(!model.currentLocation().isEmpty());

    // Verify corrupt file was NOT silently overwritten
    QFile check(statePath);
    QVERIFY(check.open(QIODevice::ReadOnly));
    QCOMPARE(check.readAll(), corruptContent);
}

void SerendipityTest::testOfflineFallbackAndSecurity()
{
    QTemporaryDir dataDir;
    QTemporaryDir cacheDir;
    QVERIFY(dataDir.isValid() && cacheDir.isValid());

    SerendipityModel model;
    model.setNetworkEnabled(false);
    model.setCacheDirectoryOverride(cacheDir.path());
    model.setDataDirectoryOverride(dataDir.path());

    QVERIFY(!model.imageAvailable());
    QVERIFY(model.offlineFallback());
    QVERIFY(!model.imageStatusText().isEmpty());
    QVERIFY(!model.currentSummary().isEmpty());

    // HTTPS allowlist checks
    QVERIFY(SerendipityModel::isAllowedHttpsUrl(QUrl(QStringLiteral("https://gibs.earthdata.nasa.gov/wms/epsg4326/best/wms.cgi"))));
    QVERIFY(SerendipityModel::isAllowedHttpsUrl(QUrl(QStringLiteral("https://tr.wikipedia.org/api/rest_v1/page/summary/Pamukkale"))));
    QVERIFY(!SerendipityModel::isAllowedHttpsUrl(QUrl(QStringLiteral("http://tr.wikipedia.org/api/rest_v1/page/summary/Pamukkale"))));
    QVERIFY(!SerendipityModel::isAllowedHttpsUrl(QUrl(QStringLiteral("https://evil.example.com/payload.jpg"))));
}

void SerendipityTest::testHighResPhotoSelectionAndGibsFallback()
{
    QTemporaryDir dataDir;
    QTemporaryDir cacheDir;
    QVERIFY(dataDir.isValid() && cacheDir.isValid());

    SerendipityModel model;
    model.setNetworkEnabled(false);
    model.setCacheDirectoryOverride(cacheDir.path());
    model.setDataDirectoryOverride(dataDir.path());

    int photoCount = 0;
    for (const QVariant &v : model.allLocations()) {
        const QVariantMap m = v.toMap();
        const QVariantMap img = m.value(QStringLiteral("imagery")).toMap();
        const QUrl resolved = SerendipityModel::resolvePrimaryImageUrl(m);
        QVERIFY(SerendipityModel::isAllowedHttpsUrl(resolved));
        if (!img.value(QStringLiteral("photoUrl")).toString().isEmpty()) {
            photoCount++;
            QVERIFY(resolved.host().contains(QStringLiteral("wikimedia.org")));
            QVERIFY(img.value(QStringLiteral("photoWidth")).toInt() >= 640);
        } else {
            QCOMPARE(resolved.host(), QStringLiteral("gibs.earthdata.nasa.gov"));
            QVERIFY(resolved.toString().contains(QStringLiteral("WIDTH=1024")));
            QVERIFY(resolved.toString().contains(QStringLiteral("HEIGHT=640")));
        }
    }
    QVERIFY2(photoCount >= 90, qPrintable(QStringLiteral("Expected >= 90 Wikimedia photos, got %1").arg(photoCount)));
}

void SerendipityTest::testTwoSentenceFormatter()
{
    const QString raw = QStringLiteral("Göbeklitepe M.Ö. 9600 yılına tarihlenen anıtsal bir alandır. "
                                       "Şanlıurfa yakınlarında yer alan yapı T biçimli taşlarıyla bilinir. "
                                       "Üçüncü cümle kesilmelidir.");
    const QString formatted = SerendipityModel::formatTwoSentences(raw, QStringLiteral("F1."), QStringLiteral("F2."));
    QVERIFY(formatted.contains(QStringLiteral("M.Ö. 9600")));
    QVERIFY(formatted.contains(QStringLiteral("T biçimli taşlarıyla bilinir.")));
    QVERIFY(!formatted.contains(QStringLiteral("Üçüncü cümle")));
}

void SerendipityTest::testQmlFullRepresentationAndResize()
{
    QTemporaryDir dataDir;
    QTemporaryDir cacheDir;
    QVERIFY(dataDir.isValid() && cacheDir.isValid());

    SerendipityModel model;
    model.setNetworkEnabled(false);
    model.setCacheDirectoryOverride(cacheDir.path());
    model.setDataDirectoryOverride(dataDir.path());

    QQmlEngine engine;
    engine.addImportPath(QStringLiteral(SERENDIPITY_QML_IMPORT_DIR));

    QQmlComponent comp(&engine, QUrl::fromLocalFile(QStringLiteral(SERENDIPITY_UI_DIR "/FullRepresentation.qml")));
    QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));

    QVariantMap props;
    props.insert(QStringLiteral("model"), QVariant::fromValue(&model));
    std::unique_ptr<QObject> obj(comp.createWithInitialProperties(props));
    QVERIFY2(obj != nullptr, qPrintable(comp.errorString()));

    auto *item = qobject_cast<QQuickItem *>(obj.get());
    QVERIFY(item != nullptr);

    for (const QSizeF &sz : {QSizeF(280, 330), QSizeF(396, 430), QSizeF(520, 500)}) {
        item->setWidth(sz.width());
        item->setHeight(sz.height());
        QCoreApplication::processEvents();
        QCOMPARE(item->width(), sz.width());
        QCOMPARE(item->height(), sz.height());
    }
}

QTEST_MAIN(SerendipityTest)
#include "SerendipityTest.moc"
