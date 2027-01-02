#include "AfadProvider.h"
#include "EarthquakeModel.h"
#include "EarthquakeStore.h"
#include "EarthquakeTypes.h"
#include "TurkeyGeoFilter.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::earthquake;

class EarthquakeCoreTest : public QObject
{
    Q_OBJECT

private slots:
    void afadJsonValidMissingMalformedAndStringNumbers()
    {
        const QByteArray payload = R"json([
            {
                "eventID": "700101",
                "date": "2026-12-06T12:30:45",
                "latitude": "38.4237",
                "longitude": "27.1428",
                "depth": "7.45",
                "type": "ML",
                "magnitude": "4.3",
                "country": "Türkiye",
                "province": "İzmir",
                "district": "Konak",
                "neighborhood": "Alsancak",
                "location": "Konak (İzmir)",
                "isEventUpdate": false,
                "lastUpdateDate": "2026-12-06T12:32:00"
            },
            {
                "eventID": 700102,
                "date": "2026-12-06T12:15:00Z",
                "latitude": 41.0082,
                "longitude": 28.9784,
                "depth": 11.2,
                "type": "Mw",
                "magnitude": 5.1,
                "country": "Türkiye",
                "province": "İstanbul",
                "district": "Silivri",
                "neighborhood": "",
                "location": "Marmara Denizi - Silivri (İstanbul)",
                "isEventUpdate": "true",
                "lastUpdateDate": "2026-12-06T12:20:00Z"
            },
            {
                "eventID": "",
                "date": "2026-12-06T12:00:00",
                "latitude": "39.0",
                "longitude": "35.0",
                "magnitude": "3.0"
            },
            {
                "eventID": "bad-coords",
                "date": "not-a-date",
                "latitude": "NaN",
                "longitude": "35.0",
                "magnitude": "2.1"
            }
        ])json";

        const AfadParseResult res = AfadProvider::parseAfadJson(payload);
        QVERIFY(res.ok);
        QCOMPARE(res.rawRecordCount, 4);
        QCOMPARE(res.events.size(), 2);

        const QuakeEvent &e0 = res.events.at(0);
        QCOMPARE(e0.eventId, QStringLiteral("700101"));
        QVERIFY(qFuzzyCompare(e0.latitude, 38.4237));
        QVERIFY(qFuzzyCompare(e0.longitude, 27.1428));
        QVERIFY(qFuzzyCompare(e0.depthKm, 7.45));
        QVERIFY(qFuzzyCompare(e0.magnitude, 4.3));
        QCOMPARE(e0.magnitudeType, QStringLiteral("ML"));
        QCOMPARE(e0.province, QStringLiteral("İzmir"));
        QCOMPARE(e0.district, QStringLiteral("Konak"));
        QCOMPARE(e0.neighborhood, QStringLiteral("Alsancak"));
        QCOMPARE(e0.isEventUpdate, false);

        const QuakeEvent &e1 = res.events.at(1);
        QCOMPARE(e1.eventId, QStringLiteral("700102"));
        QCOMPARE(e1.isEventUpdate, true);
        QVERIFY(qFuzzyCompare(e1.magnitude, 5.1));

        // Corrupt JSON must fail gracefully without crashing
        const AfadParseResult bad = AfadProvider::parseAfadJson(QByteArray("{invalid"));
        QVERIFY(!bad.ok);
        QVERIFY(!bad.errorMessage.isEmpty());
    }

    void utcToTurkeyLocalTimeAndMidnightRollover()
    {
        // 22:15:30 UTC on Dec 6 -> 01:15:30 Europe/Istanbul (UTC+3) on Dec 7
        const QDateTime utc = parseAfadUtcDateTime(QStringLiteral("2026-12-06T22:15:30"));
        QVERIFY(utc.isValid());
        QCOMPARE(utc.timeSpec(), Qt::UTC);
        QCOMPARE(utc.date(), QDate(2026, 12, 6));
        QCOMPARE(utc.time(), QTime(22, 15, 30));

        const QDateTime tr = toTurkeyLocalTime(utc);
        QVERIFY(tr.isValid());
        QCOMPARE(tr.offsetFromUtc(), 3 * 3600);
        QCOMPARE(tr.date(), QDate(2026, 12, 7));
        QCOMPARE(tr.time(), QTime(1, 15, 30));
        QCOMPARE(formatTurkeyDateTime(utc), QStringLiteral("07.12.2026 01:15:30"));
    }

    void turkeyGeoFilterInsideOutsideAndCoastalPoints()
    {
        // Inside Turkey (major cities + coastal waters)
        QVERIFY(TurkeyGeoFilter::isInsideTurkey(41.0082, 28.9784)); // Istanbul
        QVERIFY(TurkeyGeoFilter::isInsideTurkey(39.9334, 32.8597)); // Ankara
        QVERIFY(TurkeyGeoFilter::isInsideTurkey(38.4237, 27.1428)); // Izmir
        QVERIFY(TurkeyGeoFilter::isInsideTurkey(38.5012, 43.3730)); // Van
        QVERIFY(TurkeyGeoFilter::isInsideTurkey(36.2021, 36.1604)); // Antakya / Hatay
        QVERIFY(TurkeyGeoFilter::isInsideTurkey(40.70, 28.20));     // Marmara Sea

        // Outside Turkey (neighboring cities/regions)
        QVERIFY(!TurkeyGeoFilter::isInsideTurkey(37.9838, 23.7275)); // Athens (Greece)
        QVERIFY(!TurkeyGeoFilter::isInsideTurkey(35.1856, 33.3823)); // Nicosia (Cyprus)
        QVERIFY(!TurkeyGeoFilter::isInsideTurkey(41.7151, 44.8271)); // Tbilisi (Georgia)
        QVERIFY(!TurkeyGeoFilter::isInsideTurkey(40.1872, 44.5152)); // Yerevan (Armenia)
        QVERIFY(!TurkeyGeoFilter::isInsideTurkey(36.2021, 37.1343)); // Aleppo (Syria)
        QVERIFY(!TurkeyGeoFilter::isInsideTurkey(42.6977, 23.3219)); // Sofia (Bulgaria)

        // Offshore point inside bounding box with AFAD "Türkiye" country hint
        QVERIFY(TurkeyGeoFilter::isTurkeyEvent(38.30, 26.10, QStringLiteral("Türkiye")));
        QVERIFY(!TurkeyGeoFilter::isTurkeyEvent(37.9838, 23.7275, QStringLiteral("Yunanistan")));
    }

    void dedupUpdateSortingTop10StatsAnd1000Truncation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        EarthquakeModel model(dir.path());

        const QDateTime nowUtc = parseAfadUtcDateTime(QStringLiteral("2026-12-06T15:00:00Z"));
        QVector<QuakeEvent> batch;
        for (int i = 1; i <= 15; ++i) {
            QuakeEvent ev;
            ev.eventId = QStringLiteral("ev-%1").arg(i);
            ev.timestampUtc = nowUtc.addSecs(-i * 600);
            ev.timestampTurkey = toTurkeyLocalTime(ev.timestampUtc);
            ev.latitude = 39.9;
            ev.longitude = 32.8;
            ev.depthKm = 8.0;
            ev.magnitude = (i == 3) ? 4.8 : (i == 7 ? 4.1 : 2.5);
            ev.magnitudeType = QStringLiteral("ML");
            ev.country = QStringLiteral("Türkiye");
            ev.location = QStringLiteral("Ankara %1").arg(i);
            batch.append(ev);
        }
        // Duplicate eventID with updated magnitude (isEventUpdate = true)
        QuakeEvent updatedEv = batch.at(0);
        updatedEv.magnitude = 5.2;
        updatedEv.isEventUpdate = true;
        updatedEv.lastUpdateUtc = nowUtc.addSecs(-60);
        batch.append(updatedEv);

        // Foreign event (Athens) must be excluded
        QuakeEvent foreign;
        foreign.eventId = QStringLiteral("gr-1");
        foreign.timestampUtc = nowUtc.addSecs(-30);
        foreign.timestampTurkey = toTurkeyLocalTime(foreign.timestampUtc);
        foreign.latitude = 37.98;
        foreign.longitude = 23.72;
        foreign.magnitude = 6.0;
        foreign.country = QStringLiteral("Yunanistan");
        batch.append(foreign);

        model.ingestEvents(batch, batch.size(), nowUtc, true);

        QCOMPARE(model.rowCount(), 3); // Only M >= 4.0 displayed: ev-1 (5.2), ev-3 (4.8), ev-7 (4.1)
        QCOMPARE(model.total24h(), 15); // All 15 unique Turkey events counted in 24h stats
        QCOMPARE(model.m4PlusCount24h(), 3); // ev-1 (5.2), ev-3 (4.8), ev-7 (4.1)
        QVERIFY(qFuzzyCompare(model.maxMagnitude24h(), 5.2));
        QCOMPARE(model.truncated24h(), false);
        QCOMPARE(model.staleData(), false);

        // Verify descending time order and updated magnitude on ev-1
        QCOMPARE(model.data(model.index(0, 0), EarthquakeModel::EventIdRole).toString(), QStringLiteral("ev-1"));
        QVERIFY(qFuzzyCompare(model.data(model.index(0, 0), EarthquakeModel::MagnitudeRole).toDouble(), 5.2));
        QCOMPARE(model.data(model.index(2, 0), EarthquakeModel::EventIdRole).toString(), QStringLiteral("ev-7"));

        // Simulate 1000-record AFAD truncation within 24h window
        model.ingestEvents(batch, AfadProvider::kMaxRecords, nowUtc, true);
        QCOMPARE(model.truncated24h(), true);

        // Network error must preserve last valid dataset and mark staleData = true
        model.handleFetchError(QStringLiteral("AFAD ağ hatası"));
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.total24h(), 15);
        QCOMPARE(model.staleData(), true);
        QVERIFY(!model.lastError().isEmpty());
    }

    void cachePersistenceAndCorruptCacheRecovery()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        // Write corrupt cache first -> must load safely without crashing
        {
            EarthquakeStore store(dir.path());
            QFile f(store.cacheFilePath());
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write("{corrupt-json!!!");
        }
        {
            EarthquakeModel model(dir.path());
            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.total24h(), 0);
        }

        // Save valid data and reload in a fresh model instance
        const QDateTime nowUtc = parseAfadUtcDateTime(QStringLiteral("2026-12-06T15:00:00Z"));
        {
            EarthquakeModel writer(dir.path());
            QuakeEvent ev;
            ev.eventId = QStringLiteral("cache-1");
            ev.timestampUtc = nowUtc.addSecs(-120);
            ev.timestampTurkey = toTurkeyLocalTime(ev.timestampUtc);
            ev.latitude = 41.0082;
            ev.longitude = 28.9784;
            ev.depthKm = 10.5;
            ev.magnitude = 4.2;
            ev.magnitudeType = QStringLiteral("ML");
            ev.country = QStringLiteral("Türkiye");
            ev.location = QStringLiteral("İstanbul");
            writer.ingestEvents({ev}, 1, nowUtc, true);
        }
        {
            EarthquakeModel reader(dir.path());
            QCOMPARE(reader.rowCount(), 1);
            QCOMPARE(reader.total24h(), 1);
            QCOMPARE(reader.staleData(), true); // Loaded from cache until live refresh
            QCOMPARE(reader.data(reader.index(0, 0), EarthquakeModel::EventIdRole).toString(),
                     QStringLiteral("cache-1"));
        }
    }

    void afadFilterUrlUsesHttpsLimit1000AndTimeDescWithoutMagnitudeFilter()
    {
        const QDateTime start = parseAfadUtcDateTime(QStringLiteral("2026-12-05T15:00:00Z"));
        const QDateTime end = parseAfadUtcDateTime(QStringLiteral("2026-12-06T15:00:00Z"));
        const QUrl url = AfadProvider::buildFilterUrl(start, end);
        QCOMPARE(url.scheme(), QStringLiteral("https"));
        QVERIFY(url.toString().contains(QStringLiteral("limit=1000")));
        QVERIFY(url.toString().contains(QStringLiteral("orderby=timedesc")));
        QVERIFY(!url.toString().contains(QStringLiteral("minmag")));
    }

    void geoFilterBoundaryVertexEdgeCoastalAndOpenSeaCases()
    {
        // Exact polygon vertex (Sinop cape: 42.10, 34.95)
        QVERIFY(TurkeyGeoFilter::isInsideTurkey(42.10, 34.95));

        // Exact polygon edge midpoint between (41.72, 26.35) and (42.02, 27.15) -> (41.87, 26.75)
        QVERIFY(TurkeyGeoFilter::isInsideTurkey(41.87, 26.75));

        // Near-coastal Aegean water point with empty country (Cesme offshore: 38.30, 26.12)
        QVERIFY(TurkeyGeoFilter::isTurkeyEvent(38.30, 26.12, QString()));

        // Just outside near-coastal buffer (> 0.12 deg away from boundary)
        QVERIFY(!TurkeyGeoFilter::isInsideTurkey(35.80, 32.85));

        // Open sea point with empty country (open Black Sea / Aegean) -> rejected
        QVERIFY(!TurkeyGeoFilter::isTurkeyEvent(42.10, 38.00, QString()));
        QVERIFY(!TurkeyGeoFilter::isTurkeyEvent(37.20, 25.80, QString()));

        // Distant point (> 15 km outside polygon) must be rejected even with country="Türkiye"
        QVERIFY(!TurkeyGeoFilter::isTurkeyEvent(42.10, 38.00, QStringLiteral("Türkiye")));
    }

    void staleOlderUpdateDoesNotOverwriteNewerRecordAndTop10PreservedBeyond24h()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        EarthquakeModel model(dir.path());

        const QDateTime nowUtc = parseAfadUtcDateTime(QStringLiteral("2026-12-06T15:00:00Z"));

        // Ingest newer record first
        QuakeEvent newer;
        newer.eventId = QStringLiteral("upd-1");
        newer.timestampUtc = nowUtc.addSecs(-3600);
        newer.timestampTurkey = toTurkeyLocalTime(newer.timestampUtc);
        newer.latitude = 39.9;
        newer.longitude = 32.8;
        newer.magnitude = 4.6;
        newer.isEventUpdate = true;
        newer.lastUpdateUtc = nowUtc.addSecs(-300);
        newer.country = QStringLiteral("Türkiye");
        model.ingestEvents({newer}, 1, nowUtc, false);

        // Ingest older record with isEventUpdate=false and older lastUpdateUtc -> must NOT overwrite
        QuakeEvent older = newer;
        older.magnitude = 4.1;
        older.isEventUpdate = false;
        older.lastUpdateUtc = nowUtc.addSecs(-1800);
        model.ingestEvents({older}, 1, nowUtc, false);
        QVERIFY(qFuzzyCompare(model.data(model.index(0, 0), EarthquakeModel::MagnitudeRole).toDouble(), 4.6));

        // Add 10 M >= 4.0 events older than 24h: top-10 list must still show 10 newest M >= 4.0 events,
        // while 24h stats count ONLY the 1 event within the last 24h.
        QVector<QuakeEvent> olderBatch;
        for (int i = 1; i <= 10; ++i) {
            QuakeEvent ev;
            ev.eventId = QStringLiteral("old-%1").arg(i);
            ev.timestampUtc = nowUtc.addSecs(-(25 + i) * 3600);
            ev.timestampTurkey = toTurkeyLocalTime(ev.timestampUtc);
            ev.latitude = 39.9;
            ev.longitude = 32.8;
            ev.magnitude = 4.2;
            ev.country = QStringLiteral("Türkiye");
            olderBatch.append(ev);
        }
        model.ingestEvents(olderBatch, olderBatch.size(), nowUtc, false);
        QCOMPARE(model.rowCount(), 10);
        QCOMPARE(model.total24h(), 1);
    }

    void mainDisplayFiltersBelowM4WhilePreserving24hStats()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        EarthquakeModel model(dir.path());
        const QDateTime nowUtc = parseAfadUtcDateTime(QStringLiteral("2026-12-06T15:00:00Z"));

        auto makeEv = [&](const QString &id, int minsAgo, double mag) {
            QuakeEvent ev;
            ev.eventId = id;
            ev.timestampUtc = nowUtc.addSecs(-minsAgo * 60);
            ev.timestampTurkey = toTurkeyLocalTime(ev.timestampUtc);
            ev.latitude = 39.9;
            ev.longitude = 32.8;
            ev.magnitude = mag;
            ev.country = QStringLiteral("Türkiye");
            return ev;
        };

        // 1. Boundary check: M3.9 hidden, M4.0 visible, M4.1 visible; all 3 in 24h total
        model.ingestEvents({
            makeEv(QStringLiteral("m39"), 1, 3.9),
            makeEv(QStringLiteral("m40"), 2, 4.0),
            makeEv(QStringLiteral("m41"), 3, 4.1),
        }, 3, nowUtc, false);

        QCOMPARE(model.total24h(), 3);
        QCOMPARE(model.m4PlusCount24h(), 2);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.data(model.index(0, 0), EarthquakeModel::EventIdRole).toString(), QStringLiteral("m40"));
        QCOMPARE(model.data(model.index(1, 0), EarthquakeModel::EventIdRole).toString(), QStringLiteral("m41"));

        // Detail allEvents list contains ALL stored events (including M3.9), sorted newest first
        const QVariantList all = model.allEvents();
        QCOMPARE(all.size(), 3);
        QCOMPARE(model.getAllEventAt(0).value(QStringLiteral("eventId")).toString(), QStringLiteral("m39"));
        QCOMPARE(model.getAllEventAt(1).value(QStringLiteral("eventId")).toString(), QStringLiteral("m40"));
        QCOMPARE(model.getAllEventAt(2).value(QStringLiteral("eventId")).toString(), QStringLiteral("m41"));
        QCOMPARE(model.getEventById(QStringLiteral("m39")).value(QStringLiteral("magnitude")).toDouble(), 3.9);

        // 2. More than 10 eligible M >= 4.0 events -> newest 10 shown in descending time order
        QVector<QuakeEvent> many;
        for (int i = 1; i <= 12; ++i) {
            many.append(makeEv(QStringLiteral("big-%1").arg(i), 10 + i, 4.0 + (i % 3) * 0.2));
        }
        model.ingestEvents(many, many.size(), nowUtc, false);
        QCOMPARE(model.rowCount(), 10);
        QCOMPARE(model.total24h(), 15);
        QCOMPARE(model.data(model.index(0, 0), EarthquakeModel::EventIdRole).toString(), QStringLiteral("m40"));
        QCOMPARE(model.data(model.index(1, 0), EarthquakeModel::EventIdRole).toString(), QStringLiteral("m41"));
        QCOMPARE(model.data(model.index(2, 0), EarthquakeModel::EventIdRole).toString(), QStringLiteral("big-1"));
        QCOMPARE(model.data(model.index(9, 0), EarthquakeModel::EventIdRole).toString(), QStringLiteral("big-8"));

        // 3. Dynamic displayMinMagnitude filter switching & relative time formatting
        model.setDisplayMinMagnitude(3.0);
        QCOMPARE(model.rowCount(), 10);
        QCOMPARE(model.data(model.index(0, 0), EarthquakeModel::EventIdRole).toString(), QStringLiteral("m39"));
        QCOMPARE(formatRelativeTimeTr(nowUtc.addSecs(-30), nowUtc), QStringLiteral("Az önce"));
        QCOMPARE(formatRelativeTimeTr(nowUtc.addSecs(-300), nowUtc), QStringLiteral("5 dk önce"));
        QCOMPARE(formatRelativeTimeTr(nowUtc.addSecs(-7200), nowUtc), QStringLiteral("2 sa önce"));
    }
};

QTEST_MAIN(EarthquakeCoreTest)
#include "EarthquakeCoreTest.moc"
