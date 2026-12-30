#include "AdsbLolProvider.h"
#include "AirlineEnrichment.h"
#include "AirRadarModel.h"
#include "AirRadarStore.h"
#include "Dump1090Provider.h"
#include "FailoverFlightProvider.h"
#include "FlightAlertEngine.h"
#include "OpenSkyProvider.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest/QtTest>

using namespace zethropol::airradar;

namespace {

class CountingMockProvider : public IFlightProvider {
    Q_OBJECT
public:
    int fetchCount = 0;
    QString providerId() const override { return QStringLiteral("mock"); }
    QString displayName() const override { return QStringLiteral("Mock"); }
    void fetchPoint(double, double, int) override { ++fetchCount; }
    void cancel() override {}
};

class ScriptedMockProvider : public IFlightProvider {
    Q_OBJECT
public:
    QString id;
    QString name;
    int fetchCount = 0;
    ProviderFetchResult nextResult;

    ScriptedMockProvider(QString pid, QString pname)
        : id(std::move(pid)), name(std::move(pname)) {}

    QString providerId() const override { return id; }
    QString displayName() const override { return name; }
    void fetchPoint(double, double, int) override
    {
        ++fetchCount;
        ProviderFetchResult res = nextResult;
        if (res.providerId.isEmpty()) res.providerId = id;
        if (res.providerDisplayName.isEmpty()) res.providerDisplayName = name;
        emit fetchCompleted(res);
    }
    void cancel() override {}
};

} // namespace

class AirRadarCoreTest : public QObject {
    Q_OBJECT

private slots:
    void istanbulDefaultsAndPointUrl()
    {
        AirRadarConfig cfg;
        QCOMPARE(cfg.centerName, QStringLiteral("İstanbul"));
        QCOMPARE(cfg.centerLat, 41.0082);
        QCOMPARE(cfg.centerLon, 28.9784);
        QCOMPARE(cfg.radiusKm, 200.0);
        QCOMPARE(cfg.radiusNauticalMiles(), 108);
        QCOMPARE(cfg.refreshIntervalSec, 30);
        QCOMPARE(AdsbLolProvider::buildPointUrl(cfg.centerLat, cfg.centerLon, cfg.radiusNauticalMiles()),
                 QStringLiteral("https://api.adsb.lol/v2/point/41.0082/28.9784/108"));
    }

    void parseDeduplicatesIcao24AndMarksUnknownFields()
    {
        const QByteArray payload = R"json({
            "msg": "No error",
            "ac": [
                {"hex": "4BA9C1", "flight": "THY123 ", "t": "A321", "ownOp": "Turkish Airlines", "alt_baro": 34000, "gs": 452.5, "track": 115.2, "baro_rate": 640, "lat": 41.10, "lon": 28.90, "seen_pos": 2.0},
                {"hex": "4ba9c1", "flight": "THY123", "t": "A321", "ownOp": "Turkish Airlines", "alt_baro": 34200, "gs": 455.0, "track": 116.0, "baro_rate": 512, "lat": 41.12, "lon": 28.92, "seen_pos": 1.0},
                {"hex": "4bb001", "lat": 40.95, "lon": 29.10}
            ]
        })json";

        const ProviderFetchResult res = AdsbLolProvider::parsePointResponse(payload);
        QVERIFY(res.ok);
        QCOMPARE(res.flights.size(), 2);
        QCOMPARE(res.flights[0].icao24, QStringLiteral("4ba9c1"));
        QCOMPARE(res.flights[0].altitudeFeet, 34200);
        QCOMPARE(res.flights[1].icao24, QStringLiteral("4bb001"));
        QVERIFY(res.flights[1].callsign.isEmpty());
        QVERIFY(!res.flights[1].hasAltitude);
        QVERIFY(!res.flights[1].hasGroundSpeed);
        QVERIFY(!res.flights[1].hasHeading);
        QVERIFY(!res.flights[1].hasVerticalRate);
    }

    void retryAfterHeaderParsing()
    {
        QCOMPARE(AdsbLolProvider::parseRetryAfterSeconds("45"), 45);
        QCOMPARE(AdsbLolProvider::parseRetryAfterSeconds(""), 60);
        QCOMPARE(AdsbLolProvider::parseRetryAfterSeconds("9999"), 600);
    }

    void sqliteStorePersistsConfig()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        AirRadarStore store(dir.path());
        AirRadarConfig cfg;
        cfg.radiusKm = 150.0;
        cfg.refreshIntervalSec = 45;
        cfg.mapProviderId = QStringLiteral("custom-vector");
        QVERIFY(store.saveConfig(cfg));

        const AirRadarConfig loaded = store.loadConfig();
        QCOMPARE(loaded.radiusKm, 150.0);
        QCOMPARE(loaded.refreshIntervalSec, 45);
        QCOMPARE(loaded.mapProviderId, QStringLiteral("custom-vector"));
    }

    void viewSwitchingReusesDataWithoutExtraApiCallsAndDetectsStale()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        auto mock = std::make_unique<CountingMockProvider>();
        auto *mockPtr = mock.get();
        AirRadarModel model(std::move(mock), dir.path(), false);

        QCOMPARE(mockPtr->fetchCount, 0);
        model.setViewMode(QStringLiteral("radar"));
        model.setViewMode(QStringLiteral("map"));
        QCOMPARE(mockPtr->fetchCount, 0);

        const QByteArray payload = R"json({
            "msg": "No error",
            "ac": [{"hex": "4bb001", "lat": 40.95, "lon": 29.10}]
        })json";
        const QDateTime t0 = QDateTime::currentDateTimeUtc();
        model.applyProviderResult(AdsbLolProvider::parsePointResponse(payload, t0));
        QCOMPARE(model.aircraftCount(), 1);
        QVERIFY(!model.dataStale());

        model.selectAircraft(QStringLiteral("4bb001"));
        const QVariantMap sel = model.selectedFlight();
        QCOMPARE(sel.value(QStringLiteral("callsign")).toString(), QStringLiteral("Bilinmiyor"));
        QCOMPARE(sel.value(QStringLiteral("altitudeText")).toString(), QStringLiteral("Bilinmiyor"));

        model.evaluateStaleState(t0.addSecs(120));
        QVERIFY(model.dataStale());
    }

    void radarScalingInterpolationTrailCapAndFollowMode()
    {
        // Radar normalized scaling: center -> (0,0), 1 deg north (~111.32 km) on 200 km radius -> y ~ -0.5566
        const QPointF c = AirRadarModel::geoToNormalizedRadar(41.0082, 28.9784, 200.0, 41.0082, 28.9784);
        QCOMPARE(c.x(), 0.0);
        QCOMPARE(c.y(), 0.0);
        const QPointF north = AirRadarModel::geoToNormalizedRadar(41.0082, 28.9784, 200.0, 42.0082, 28.9784);
        QVERIFY(std::abs(north.y() + (111.32 / 200.0)) < 0.005);

        // Shortest-angle heading interpolation across 0/360 boundary
        QVERIFY(std::abs(AirRadarModel::interpolateHeadingDeg(350.0, 10.0, 0.5) - 0.0) < 0.01);

        // Smooth visual coordinate interpolation + teleport jump protection
        const QPointF mid = AirRadarModel::interpolateVisualCoord(41.0, 29.0, 41.2, 29.2, 0.5);
        QVERIFY(std::abs(mid.x() - 41.1) < 0.001);
        QVERIFY(std::abs(mid.y() - 29.1) < 0.001);
        const QPointF snap = AirRadarModel::interpolateVisualCoord(41.0, 29.0, 45.0, 35.0, 0.5);
        QCOMPARE(snap.x(), 45.0);
        QCOMPARE(snap.y(), 35.0);

        // Trail cap (32 points max) & followSelected lifecycle
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AirRadarModel model(std::make_unique<CountingMockProvider>(), dir.path(), false);
        const QDateTime t0 = QDateTime::currentDateTimeUtc();
        for (int i = 0; i < 40; ++i) {
            const QByteArray p = QStringLiteral(
                R"({"msg":"No error","ac":[{"hex":"4ba9c1","flight":"THY1","lat":%1,"lon":28.90}]})")
                .arg(41.0 + i * 0.001, 0, 'f', 4).toUtf8();
            model.applyProviderResult(AdsbLolProvider::parsePointResponse(p, t0.addSecs(i * 10)));
        }
        model.selectAircraft(QStringLiteral("4ba9c1"));
        QCOMPARE(model.selectedFlight().value(QStringLiteral("trailCount")).toInt(),
                 AirRadarModel::kMaxTrailPointsPerAircraft);

        QVERIFY(!model.followSelected());
        model.setFollowSelected(true);
        QVERIFY(model.followSelected());
        model.clearSelection();
        QVERIFY(!model.followSelected());
    }

    void pauseResumeOutOfOrderGuardFreshnessTiersAndRateLimitRecovery()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto mock = std::make_unique<CountingMockProvider>();
        auto *mockPtr = mock.get();
        AirRadarModel model(std::move(mock), dir.path(), false);

        const QDateTime t0 = QDateTime::currentDateTimeUtc();
        const QByteArray p1 = R"({"msg":"No error","ac":[{"hex":"4ba9c1","flight":"THY1","alt_baro":32000,"lat":41.10,"lon":28.90}]})";
        model.applyProviderResult(AdsbLolProvider::parsePointResponse(p1, t0));
        QCOMPARE(model.freshnessState(), QStringLiteral("live"));
        QCOMPARE(model.connectionState(), QStringLiteral("connected"));
        QCOMPARE(model.aircraftCount(), 1);

        // Out-of-order older response must be ignored
        const QByteArray pOld = R"({"msg":"No error","ac":[{"hex":"4bb999","flight":"OLD1","lat":40.50,"lon":28.50}]})";
        model.applyProviderResult(AdsbLolProvider::parsePointResponse(pOld, t0.addSecs(-20)));
        QCOMPARE(model.aircraftCount(), 1);
        model.selectAircraft(QStringLiteral("4ba9c1"));
        QCOMPARE(model.selectedFlight().value(QStringLiteral("callsign")).toString(), QStringLiteral("THY1"));

        // 3-tier freshness: live -> delayed -> stale
        model.evaluateStaleState(t0.addSecs(40));
        QCOMPARE(model.freshnessState(), QStringLiteral("delayed"));
        QVERIFY(!model.dataStale());
        model.evaluateStaleState(t0.addSecs(90));
        QCOMPARE(model.freshnessState(), QStringLiteral("stale"));
        QVERIFY(model.dataStale());

        // HTTP 429 rate-limit preserves last flights and sets rate-limited state
        ProviderFetchResult rl;
        rl.ok = false;
        rl.rateLimited = true;
        rl.httpStatus = 429;
        rl.retryAfterSec = 45;
        rl.errorMessage = QStringLiteral("HTTP 429");
        rl.fetchedAtUtc = t0.addSecs(95);
        model.applyProviderResult(rl);
        QCOMPARE(model.connectionState(), QStringLiteral("rate-limited"));
        QCOMPARE(model.consecutiveFailures(), 1);
        QCOMPARE(model.aircraftCount(), 1);

        // Pause stops refreshNow; resume triggers controlled refresh
        model.setPaused(true);
        QVERIFY(model.paused());
        QCOMPARE(model.connectionState(), QStringLiteral("paused"));
        const int beforePausedRefresh = mockPtr->fetchCount;
        model.refreshNow();
        QCOMPARE(mockPtr->fetchCount, beforePausedRefresh);

        model.setPaused(false);
        QVERIFY(!model.paused());
        QCOMPARE(mockPtr->fetchCount, beforePausedRefresh + 1);
    }

    void marmaraCitySelectionPersistsAndCoversAllElevenProvinces()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        auto mock = std::make_unique<CountingMockProvider>();
        AirRadarModel model(std::move(mock), tempDir.path(), false);

        const QVariantList cities = model.marmaraCities();
        QCOMPARE(cities.size(), 12); // Marmara (Tümü) + 11 Marmara provinces
        QCOMPARE(model.regions().size(), 8); // Tüm Türkiye + 7 regions
        QCOMPARE(model.allCities().size(), 89); // Tüm Türkiye + 7 region overviews + 81 provinces
        QCOMPARE(model.airports().size(), 25);

        QVERIFY(model.selectCity(QStringLiteral("Bursa")));
        QCOMPARE(model.centerName(), QStringLiteral("Bursa"));
        QCOMPARE(model.selectedRegion(), QStringLiteral("Marmara"));
        QVERIFY(std::abs(model.centerLat() - 40.1885) < 1e-4);
        QVERIFY(std::abs(model.centerLon() - 29.0610) < 1e-4);

        QVERIFY(model.selectCity(QStringLiteral("Ankara")));
        QCOMPARE(model.selectedRegion(), QStringLiteral("İç Anadolu"));
        QCOMPARE(model.regionCities().size(), 14); // İç Anadolu (Tümü) + 13 provinces

        QVERIFY(model.selectCity(QStringLiteral("İzmir")));
        QCOMPARE(model.selectedRegion(), QStringLiteral("Ege"));
        QCOMPARE(model.regionCities().size(), 9); // Ege (Tümü) + 8 provinces

        QVERIFY(model.selectCity(QStringLiteral("Trabzon")));
        QCOMPARE(model.selectedRegion(), QStringLiteral("Karadeniz"));

        QVERIFY(model.selectCity(QStringLiteral("Diyarbakır")));
        QCOMPARE(model.selectedRegion(), QStringLiteral("Güneydoğu Anadolu"));

        model.setSelectedRegion(QStringLiteral("Tüm Türkiye"));
        QCOMPARE(model.centerName(), QStringLiteral("Tüm Türkiye"));
        QCOMPARE(model.radiusKm(), 450.0);
        QCOMPARE(model.regionCities().size(), 82); // Tüm Türkiye + 81 provinces

        QVERIFY(!model.selectCity(QStringLiteral("Geçersiz Şehir")));

        // Verify persistence across reload
        auto mock2 = std::make_unique<CountingMockProvider>();
        AirRadarModel reloaded(std::move(mock2), tempDir.path(), false);
        QCOMPARE(reloaded.centerName(), QStringLiteral("Tüm Türkiye"));
        QCOMPARE(reloaded.selectedRegion(), QStringLiteral("Tüm Türkiye"));
        QCOMPARE(reloaded.radiusKm(), 450.0);
    }

    void openSkyBoundingBoxAndStatesParsing()
    {
        const QString url = OpenSkyProvider::buildBoundingBoxUrl(41.0082, 28.9784, 108);
        QVERIFY(url.startsWith(QStringLiteral("https://opensky-network.org/api/states/all?lamin=")));
        QVERIFY(url.contains(QStringLiteral("&lomin=")));
        QVERIFY(url.contains(QStringLiteral("&lamax=")));
        QVERIFY(url.contains(QStringLiteral("&lomax=")));

        const QByteArray payload = R"json({
            "time": 1735580000,
            "states": [
                ["4BA9C1", "THY101  ", "Turkey", 1735579998, 1735579999, 28.95, 41.12, 10000.0, false, 230.0, 120.5, 5.0, null, 10200.0],
                ["4ba9c1", "THY101", "Turkey", 1735579999, 1735580000, 28.96, 41.13, 10100.0, false, 232.0, 121.0, 4.0, null, 10300.0],
                ["4bb002", "", "Germany", 1735579990, 1735579995, 29.10, 40.95, null, true, null, null, null, null, null]
            ]
        })json";

        const ProviderFetchResult res = OpenSkyProvider::parseStatesResponse(payload);
        QVERIFY(res.ok);
        QCOMPARE(res.providerId, QStringLiteral("opensky"));
        QCOMPARE(res.providerDisplayName, QStringLiteral("OpenSky Network"));
        QCOMPARE(res.flights.size(), 2);
        QCOMPARE(res.flights[0].icao24, QStringLiteral("4ba9c1"));
        QCOMPARE(res.flights[0].callsign, QStringLiteral("THY101"));
        QVERIFY(res.flights[0].hasAltitude);
        QVERIFY(std::abs(res.flights[0].altitudeFeet - 33136) <= 5);
        QVERIFY(res.flights[0].hasGroundSpeed);
        QVERIFY(std::abs(res.flights[0].groundSpeedKnots - 450.97) < 0.5);
        QVERIFY(res.flights[0].hasVerticalRate);
        QVERIFY(std::abs(res.flights[0].verticalRateFpm - 787) <= 5);

        // Ground aircraft has altitude = 0 ft and unknown speed/heading
        QCOMPARE(res.flights[1].icao24, QStringLiteral("4bb002"));
        QVERIFY(res.flights[1].hasAltitude);
        QCOMPARE(res.flights[1].altitudeFeet, 0);
        QVERIFY(!res.flights[1].hasGroundSpeed);
        QVERIFY(!res.flights[1].hasHeading);
    }

    void dump1090AircraftJsonParsingAndLocalFileFetch()
    {
        QVERIFY(Dump1090Provider::isValidEndpointUrl(QStringLiteral("http://127.0.0.1:8080/data/aircraft.json")));
        QVERIFY(Dump1090Provider::isValidEndpointUrl(QStringLiteral("file:///run/readsb/aircraft.json")));
        QVERIFY(Dump1090Provider::isValidEndpointUrl(QStringLiteral("/run/readsb/aircraft.json")));
        QVERIFY(!Dump1090Provider::isValidEndpointUrl(QStringLiteral("ftp://example.com/aircraft.json")));
        QVERIFY(!Dump1090Provider::isValidEndpointUrl(QStringLiteral("")));

        // 1 aircraft near Istanbul (inside 100 NM), 1 aircraft in Ankara (~350 km > 100 NM, filtered out)
        const QByteArray payload = R"json({
            "now": 1735580000.0,
            "aircraft": [
                {"hex": "4BA111", "flight": "PGT22  ", "t": "A20N", "alt_baro": 18500, "gs": 360.0, "track": 270.0, "baro_rate": -800, "lat": 41.05, "lon": 29.02, "seen_pos": 1.5},
                {"hex": "4BA222", "flight": "THY999", "altitude": 35000, "speed": 460.0, "track": 90.0, "vert_rate": 0, "lat": 39.93, "lon": 32.85, "seen": 2.0}
            ]
        })json";

        const ProviderFetchResult parsed = Dump1090Provider::parseAircraftJson(payload, 41.0082, 28.9784, 100);
        QVERIFY(parsed.ok);
        QCOMPARE(parsed.providerId, QStringLiteral("dump1090-local"));
        QCOMPARE(parsed.flights.size(), 1);
        QCOMPARE(parsed.flights[0].icao24, QStringLiteral("4ba111"));
        QCOMPARE(parsed.flights[0].callsign, QStringLiteral("PGT22"));
        QCOMPARE(parsed.flights[0].altitudeFeet, 18500);
        QCOMPARE(parsed.flights[0].verticalRateFpm, -800);

        // Verify local file fetch end-to-end
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString jsonPath = tempDir.path() + QStringLiteral("/aircraft.json");
        QFile f(jsonPath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(payload);
        f.close();

        Dump1090Provider provider(jsonPath);
        ProviderFetchResult emitted;
        bool received = false;
        QObject::connect(&provider, &IFlightProvider::fetchCompleted,
                         &provider, [&](const ProviderFetchResult &r) {
                             emitted = r;
                             received = true;
                         });
        provider.fetchPoint(41.0082, 28.9784, 100);
        QVERIFY(received);
        QVERIFY(emitted.ok);
        QCOMPARE(emitted.flights.size(), 1);
        QCOMPARE(emitted.flights[0].icao24, QStringLiteral("4ba111"));
    }

    void failoverSwitchesOnRateLimitRecoversAndPersistsMode()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        auto primary = std::make_unique<ScriptedMockProvider>(QStringLiteral("adsb-lol"), QStringLiteral("ADSB.lol"));
        auto secondary = std::make_unique<ScriptedMockProvider>(QStringLiteral("opensky"), QStringLiteral("OpenSky Network"));
        auto local = std::make_unique<ScriptedMockProvider>(QStringLiteral("dump1090-local"), QStringLiteral("Yerel ADS-B (dump1090)"));
        auto *primaryPtr = primary.get();
        auto *secondaryPtr = secondary.get();
        auto *localPtr = local.get();

        const QDateTime t0 = QDateTime::fromSecsSinceEpoch(1735580000, QTimeZone::UTC);

        // Primary hits HTTP 429 rate-limit -> Failover must immediately query secondary and succeed
        primaryPtr->nextResult = ProviderFetchResult{};
        primaryPtr->nextResult.ok = false;
        primaryPtr->nextResult.rateLimited = true;
        primaryPtr->nextResult.httpStatus = 429;
        primaryPtr->nextResult.retryAfterSec = 120;
        primaryPtr->nextResult.errorMessage = QStringLiteral("HTTP 429");
        primaryPtr->nextResult.fetchedAtUtc = t0;

        FlightRecord secFlight;
        secFlight.icao24 = QStringLiteral("4bb555");
        secFlight.callsign = QStringLiteral("THY555");
        secFlight.latitude = 41.10;
        secFlight.longitude = 29.00;
        secFlight.hasAltitude = true;
        secFlight.altitudeFeet = 30000;
        secFlight.lastSeenUtc = t0;

        secondaryPtr->nextResult = ProviderFetchResult{};
        secondaryPtr->nextResult.ok = true;
        secondaryPtr->nextResult.httpStatus = 200;
        secondaryPtr->nextResult.flights = {secFlight};
        secondaryPtr->nextResult.fetchedAtUtc = t0;

        auto failover = std::make_unique<FailoverFlightProvider>(
            std::move(primary), std::move(secondary), std::move(local));
        auto *failoverPtr = failover.get();
        failoverPtr->setTestClockUtc(t0);

        AirRadarModel model(std::move(failover), tempDir.path(), false);
        QCOMPARE(model.flightProviderMode(), QStringLiteral("auto"));

        model.refreshNow();
        QCOMPARE(primaryPtr->fetchCount, 1);
        QCOMPARE(secondaryPtr->fetchCount, 1);
        QVERIFY(model.failoverActive());
        QCOMPARE(model.activeProviderId(), QStringLiteral("opensky"));
        QCOMPARE(model.providerName(), QStringLiteral("OpenSky Network"));
        QCOMPARE(model.aircraftCount(), 1);
        QVERIFY(model.statusMessage().contains(QStringLiteral("Yedek [OpenSky Network]")));

        // During cooldown (t0 + 60s), auto mode goes straight to secondary without hammering primary
        failoverPtr->setTestClockUtc(t0.addSecs(60));
        secondaryPtr->nextResult.fetchedAtUtc = t0.addSecs(60);
        model.refreshNow();
        QCOMPARE(primaryPtr->fetchCount, 1);
        QCOMPARE(secondaryPtr->fetchCount, 2);
        QVERIFY(model.failoverActive());

        // After cooldown expires (t0 + 130s), primary recovers and failover clears
        failoverPtr->setTestClockUtc(t0.addSecs(130));
        primaryPtr->nextResult = ProviderFetchResult{};
        primaryPtr->nextResult.ok = true;
        primaryPtr->nextResult.httpStatus = 200;
        primaryPtr->nextResult.flights = {secFlight};
        primaryPtr->nextResult.fetchedAtUtc = t0.addSecs(130);

        model.refreshNow();
        QCOMPARE(primaryPtr->fetchCount, 2);
        QVERIFY(!model.failoverActive());
        QCOMPARE(model.activeProviderId(), QStringLiteral("adsb-lol"));
        QVERIFY(model.statusMessage().contains(QStringLiteral("Canlı [ADSB.lol]")));

        // Manual switch to dump1090-local persists in SQLite
        localPtr->nextResult = ProviderFetchResult{};
        localPtr->nextResult.ok = true;
        localPtr->nextResult.httpStatus = 200;
        localPtr->nextResult.flights = {secFlight};
        localPtr->nextResult.fetchedAtUtc = t0.addSecs(140);

        model.setFlightProviderMode(QStringLiteral("dump1090-local"));
        model.setLocalReceiverUrl(QStringLiteral("http://127.0.0.1:8080/data/aircraft.json"));
        model.refreshNow();
        QCOMPARE(localPtr->fetchCount, 1);
        QCOMPARE(model.activeProviderId(), QStringLiteral("dump1090-local"));

        AirRadarStore store(tempDir.path());
        const AirRadarConfig persisted = store.loadConfig();
        QCOMPARE(persisted.flightProviderMode, QStringLiteral("dump1090-local"));
        QCOMPARE(persisted.localReceiverUrl, QStringLiteral("http://127.0.0.1:8080/data/aircraft.json"));
    }

    void squawkParsingAndEmergencyAlertDeduplication()
    {
        QVERIFY(FlightAlertEngine::isEmergencySquawk(QStringLiteral("7500")));
        QVERIFY(FlightAlertEngine::isEmergencySquawk(QStringLiteral("7600")));
        QVERIFY(FlightAlertEngine::isEmergencySquawk(QStringLiteral("7700")));
        QVERIFY(!FlightAlertEngine::isEmergencySquawk(QStringLiteral("1200")));
        QVERIFY(FlightAlertEngine::emergencySquawkLabel(QStringLiteral("7700")).contains(QStringLiteral("7700")));

        // Verify squawk parsing across ADSB.lol, OpenSky, and dump1090
        const QByteArray adsbPayload = R"json({
            "msg": "No error",
            "ac": [{"hex": "4ba777", "flight": "THY777", "squawk": "7700", "alt_baro": 24000, "lat": 41.10, "lon": 29.00}]
        })json";
        const QDateTime t0 = QDateTime::fromSecsSinceEpoch(1735581000, QTimeZone::UTC);
        const ProviderFetchResult adsbRes = AdsbLolProvider::parsePointResponse(adsbPayload, t0);
        QVERIFY(adsbRes.ok);
        QCOMPARE(adsbRes.flights[0].squawk, QStringLiteral("7700"));

        const QByteArray osPayload = R"json({
            "time": 1735581000,
            "states": [
                ["4ba760", "THY760", "Turkey", 1735580999, 1735581000, 29.05, 41.05, 9000.0, false, 220.0, 90.0, 0.0, null, 9100.0, "7600"]
            ]
        })json";
        const ProviderFetchResult osRes = OpenSkyProvider::parseStatesResponse(osPayload, t0);
        QVERIFY(osRes.ok);
        QCOMPARE(osRes.flights[0].squawk, QStringLiteral("7600"));

        const QByteArray d1090Payload = R"json({
            "now": 1735581000.0,
            "aircraft": [{"hex": "4ba750", "flight": "PGT750", "squawk": "7500", "alt_baro": 15000, "lat": 41.02, "lon": 28.99}]
        })json";
        const ProviderFetchResult d1090Res = Dump1090Provider::parseAircraftJson(d1090Payload, 41.0082, 28.9784, 100, t0);
        QVERIFY(d1090Res.ok);
        QCOMPARE(d1090Res.flights[0].squawk, QStringLiteral("7500"));

        // Verify AirRadarModel emergency tracking & alert cooldown deduplication
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        AirRadarModel model(std::make_unique<CountingMockProvider>(), tempDir.path(), false);

        QVector<FlightAlertEvent> dispatched;
        model.alertEngine().setNotifyCallbackForTest([&](const FlightAlertEvent &ev) {
            dispatched.append(ev);
        });

        model.applyProviderResult(adsbRes);
        QCOMPARE(model.emergencyAircraftCount(), 1);
        QCOMPARE(dispatched.size(), 1);
        QCOMPARE(dispatched[0].kind, QStringLiteral("squawk-emergency"));
        QCOMPARE(dispatched[0].severity, QStringLiteral("critical"));
        QCOMPARE(model.activeAlerts().size(), 1);

        model.selectFirstEmergency();
        QCOMPARE(model.selectedIcao24(), QStringLiteral("4ba777"));
        QCOMPARE(model.selectedFlight().value(QStringLiteral("isEmergency")).toBool(), true);
        QCOMPARE(model.selectedFlight().value(QStringLiteral("squawk")).toString(), QStringLiteral("7700"));

        // Repeat poll 30s later must NOT dispatch duplicate notification (cooldown active)
        model.applyProviderResult(AdsbLolProvider::parsePointResponse(adsbPayload, t0.addSecs(30)));
        QCOMPARE(dispatched.size(), 1);

        // After cooldown (610s), emergency alert fires again
        model.applyProviderResult(AdsbLolProvider::parsePointResponse(adsbPayload, t0.addSecs(610)));
        QCOMPARE(dispatched.size(), 2);
    }

    void geofenceAlertDetectionAndPersistence()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        AirRadarModel model(std::make_unique<CountingMockProvider>(), tempDir.path(), false);

        QVector<FlightAlertEvent> dispatched;
        model.alertEngine().setNotifyCallbackForTest([&](const FlightAlertEvent &ev) {
            dispatched.append(ev);
        });

        model.setGeofenceRadiusKm(25.0);
        model.setAlertsEnabled(true);

        // 1 aircraft ~6 km from Istanbul center (inside 25 km geofence), 1 aircraft ~90 km away (outside)
        const QByteArray payload = R"json({
            "msg": "No error",
            "ac": [
                {"hex": "4ba001", "flight": "THY001", "squawk": "1234", "alt_baro": 8000, "lat": 41.05, "lon": 29.01},
                {"hex": "4ba002", "flight": "THY002", "squawk": "2345", "alt_baro": 31000, "lat": 40.20, "lon": 29.10}
            ]
        })json";
        const QDateTime t0 = QDateTime::fromSecsSinceEpoch(1735582000, QTimeZone::UTC);
        model.applyProviderResult(AdsbLolProvider::parsePointResponse(payload, t0));

        QCOMPARE(model.emergencyAircraftCount(), 0);
        QCOMPARE(dispatched.size(), 1);
        QCOMPARE(dispatched[0].kind, QStringLiteral("geofence"));
        QCOMPARE(dispatched[0].icao24, QStringLiteral("4ba001"));

        // Verify SQLite persistence of alertsEnabled and geofenceRadiusKm
        model.setAlertsEnabled(false);
        AirRadarStore store(tempDir.path());
        const AirRadarConfig loaded = store.loadConfig();
        QCOMPARE(loaded.alertsEnabled, false);
        QCOMPARE(loaded.geofenceRadiusKm, 25.0);
    }

    void tileHostValidationOfflineVectorDataAndCacheManagement()
    {
        // URL normalization & security validation
        QCOMPARE(AirRadarModel::normalizeTileHostUrl(QStringLiteral("https://tiles.example.org")),
                 QStringLiteral("https://tiles.example.org/"));
        QCOMPARE(AirRadarModel::normalizeTileHostUrl(QStringLiteral("http://127.0.0.1:8081/tiles/")),
                 QStringLiteral("http://127.0.0.1:8081/tiles/"));
        QVERIFY(AirRadarModel::normalizeTileHostUrl(QStringLiteral("file:///etc/passwd")).isEmpty());
        QVERIFY(AirRadarModel::normalizeTileHostUrl(QStringLiteral("ftp://tiles.example.org")).isEmpty());
        QVERIFY(AirRadarModel::normalizeTileHostUrl(QStringLiteral("")).isEmpty());

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        AirRadarModel model(std::make_unique<CountingMockProvider>(), tempDir.path(), false);

        // Offline vector coastline & corridors present
        QVERIFY(model.turkeyCoastline().size() >= 25);
        QVERIFY(model.turkeyAirCorridors().size() >= 8);

        // Effective tile host resolution across modes
        QCOMPARE(model.effectiveTileHostUrl(), QStringLiteral("https://tile.openstreetmap.org/"));
        model.setMapProviderId(QStringLiteral("offline-vector"));
        QVERIFY(model.effectiveTileHostUrl().isEmpty());

        model.setCustomTileHostUrl(QStringLiteral("https://mirror.zethropol.local/osm"));
        model.setMapProviderId(QStringLiteral("custom-tile"));
        QCOMPARE(model.effectiveTileHostUrl(), QStringLiteral("https://mirror.zethropol.local/osm/"));

        // Invalid custom tile host is rejected without overwriting valid URL
        model.setCustomTileHostUrl(QStringLiteral("javascript:alert(1)"));
        QCOMPARE(model.customTileHostUrl(), QStringLiteral("https://mirror.zethropol.local/osm/"));

        // Disk cache clamping, persistence, and clearTileCache()
        model.setTileCacheMaxMb(999);
        QCOMPARE(model.tileCacheMaxMb(), 512);
        model.setTileCacheMaxMb(64);
        QCOMPARE(model.tileCacheMaxMb(), 64);

        AirRadarStore store(tempDir.path());
        const AirRadarConfig persisted = store.loadConfig();
        QCOMPARE(persisted.customTileHostUrl, QStringLiteral("https://mirror.zethropol.local/osm/"));
        QCOMPARE(persisted.tileCacheMaxMb, 64);

        QDir cacheDir(model.tileCacheDir());
        QVERIFY(cacheDir.mkpath(QStringLiteral(".")));
        QFile dummy(model.tileCacheDir() + QStringLiteral("/sample.png"));
        QVERIFY(dummy.open(QIODevice::WriteOnly));
        dummy.write("tile");
        dummy.close();
        QVERIFY(QFile::exists(dummy.fileName()));
        QVERIFY(model.clearTileCache());
        QVERIFY(!QFile::exists(dummy.fileName()));
    }

    void watchlistFilterPersistenceTelemetryHistoryAndAirlineEnrichment()
    {
        // Local airline & aircraft type lookup (zero network)
        QCOMPARE(lookupAirlineByCallsign(QStringLiteral("THY1923")), QStringLiteral("Turkish Airlines"));
        QCOMPARE(lookupAirlineByCallsign(QStringLiteral("PGT45")), QStringLiteral("Pegasus Airlines"));
        QCOMPARE(lookupAirlineByCallsign(QStringLiteral("TKJ101")), QStringLiteral("AJet"));
        QCOMPARE(lookupAircraftTypeName(QStringLiteral("A21N")), QStringLiteral("Airbus A321neo"));
        QCOMPARE(lookupAircraftTypeName(QStringLiteral("B738")), QStringLiteral("Boeing 737-800"));

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        AirRadarModel model(std::make_unique<CountingMockProvider>(), tempDir.path(), false);

        const QDateTime t0 = QDateTime::fromSecsSinceEpoch(1735583000, QTimeZone::UTC);
        const QByteArray p1 = R"json({
            "msg": "No error",
            "ac": [
                {"hex": "4ba100", "flight": "THY100", "t": "A21N", "alt_baro": 28000, "gs": 420.0, "lat": 41.05, "lon": 29.00},
                {"hex": "4ba200", "flight": "PGT200", "t": "B738", "alt_baro": 31000, "gs": 440.0, "lat": 41.15, "lon": 29.10}
            ]
        })json";
        model.applyProviderResult(AdsbLolProvider::parsePointResponse(p1, t0));

        const QByteArray p2 = R"json({
            "msg": "No error",
            "ac": [
                {"hex": "4ba100", "flight": "THY100", "t": "A21N", "alt_baro": 30000, "gs": 435.0, "lat": 41.06, "lon": 29.02},
                {"hex": "4ba200", "flight": "PGT200", "t": "B738", "alt_baro": 31000, "gs": 440.0, "lat": 41.15, "lon": 29.10}
            ]
        })json";
        model.applyProviderResult(AdsbLolProvider::parsePointResponse(p2, t0.addSecs(30)));

        // Verify enrichment & telemetry profile history
        model.selectAircraft(QStringLiteral("4ba100"));
        const QVariantMap sel = model.selectedFlight();
        QCOMPARE(sel.value(QStringLiteral("operatorName")).toString(), QStringLiteral("Turkish Airlines"));
        QCOMPARE(sel.value(QStringLiteral("aircraftModel")).toString(), QStringLiteral("Airbus A321neo"));
        const QVariantList profile = sel.value(QStringLiteral("telemetryProfile")).toList();
        QCOMPARE(profile.size(), 2);
        QCOMPARE(profile[0].toMap().value(QStringLiteral("alt")).toInt(), 28000);
        QCOMPARE(profile[1].toMap().value(QStringLiteral("alt")).toInt(), 30000);

        // Watchlist toggle, filtering, and SQLite persistence
        QVERIFY(model.toggleWatchlist(QStringLiteral("THY100")));
        QCOMPARE(model.watchedActiveCount(), 1);
        QVERIFY(model.isWatched(QStringLiteral("4ba100"), QStringLiteral("THY100")));
        QVERIFY(!model.isWatched(QStringLiteral("4ba200"), QStringLiteral("PGT200")));

        model.setWatchlistOnly(true);
        QCOMPARE(model.filteredAircraftCount(), 1);
        model.setWatchlistOnly(false);
        QCOMPARE(model.filteredAircraftCount(), 2);

        AirRadarStore store(tempDir.path());
        const AirRadarConfig persisted = store.loadConfig();
        QCOMPARE(persisted.watchlist, QStringList{QStringLiteral("THY100")});
    }

    void soak24HourSimulatedPollingMemoryBoundsAndFailoverRecovery()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        auto primary = std::make_unique<ScriptedMockProvider>(QStringLiteral("adsb-lol"), QStringLiteral("ADSB.lol"));
        auto secondary = std::make_unique<ScriptedMockProvider>(QStringLiteral("opensky"), QStringLiteral("OpenSky Network"));
        auto local = std::make_unique<ScriptedMockProvider>(QStringLiteral("dump1090-local"), QStringLiteral("Yerel ADS-B (dump1090)"));
        auto *primaryPtr = primary.get();
        auto *secondaryPtr = secondary.get();

        auto failover = std::make_unique<FailoverFlightProvider>(
            std::move(primary), std::move(secondary), std::move(local));
        auto *failoverPtr = failover.get();

        AirRadarModel model(std::move(failover), tempDir.path(), false);
        model.setGeofenceRadiusKm(30.0);
        model.setAlertsEnabled(true);

        int dispatchedCount = 0;
        model.alertEngine().setNotifyCallbackForTest([&](const FlightAlertEvent &) {
            ++dispatchedCount;
        });

        const QDateTime startUtc = QDateTime::fromSecsSinceEpoch(1735600000, QTimeZone::UTC);
        int failoverHits = 0;

        // 2880 cycles * 30s = 86,400s (full 24-hour accelerated soak simulation)
        for (int cycle = 0; cycle < 2880; ++cycle) {
            const QDateTime nowUtc = startUtc.addSecs(cycle * 30);
            failoverPtr->setTestClockUtc(nowUtc);

            // Rotating fleet of 8 active aircraft; IDs churn every 120 cycles to test trail pruning
            const int cohort = cycle / 120;
            QVector<FlightRecord> batch;
            batch.reserve(8);
            for (int k = 0; k < 8; ++k) {
                FlightRecord rec;
                rec.icao24 = QStringLiteral("4b%1%2")
                                 .arg(cohort % 16, 2, 16, QLatin1Char('0'))
                                 .arg(k, 2, 16, QLatin1Char('0'));
                rec.callsign = QStringLiteral("THY%1").arg(100 + k);
                rec.aircraftModel = QStringLiteral("A21N");
                rec.latitude = 41.00 + (k * 0.03) + ((cycle % 40) * 0.001);
                rec.longitude = 28.95 + (k * 0.02) + ((cycle % 40) * 0.001);
                rec.hasAltitude = true;
                rec.altitudeFeet = 25000 + (cycle % 20) * 200;
                rec.hasGroundSpeed = true;
                rec.groundSpeedKnots = 420.0 + (cycle % 15);
                rec.hasHeading = true;
                rec.headingDeg = (cycle * 5 + k * 30) % 360;
                rec.squawk = (k == 0 && (cycle % 480 == 10)) ? QStringLiteral("7700") : QStringLiteral("2000");
                rec.lastSeenUtc = nowUtc;
                batch.append(rec);
            }

            // Inject periodic HTTP 429 rate-limit burst on primary every 360 cycles (3 hours)
            if (cycle % 360 == 50) {
                primaryPtr->nextResult = ProviderFetchResult{};
                primaryPtr->nextResult.ok = false;
                primaryPtr->nextResult.rateLimited = true;
                primaryPtr->nextResult.httpStatus = 429;
                primaryPtr->nextResult.retryAfterSec = 120;
                primaryPtr->nextResult.errorMessage = QStringLiteral("HTTP 429");
                primaryPtr->nextResult.fetchedAtUtc = nowUtc;
            } else {
                primaryPtr->nextResult = ProviderFetchResult{};
                primaryPtr->nextResult.ok = true;
                primaryPtr->nextResult.httpStatus = 200;
                primaryPtr->nextResult.flights = batch;
                primaryPtr->nextResult.fetchedAtUtc = nowUtc;
            }

            secondaryPtr->nextResult = ProviderFetchResult{};
            secondaryPtr->nextResult.ok = true;
            secondaryPtr->nextResult.httpStatus = 200;
            secondaryPtr->nextResult.flights = batch;
            secondaryPtr->nextResult.fetchedAtUtc = nowUtc;

            model.refreshNow();

            if (model.failoverActive()) {
                ++failoverHits;
            }
            QCOMPARE(model.aircraftCount(), 8);
            QVERIFY(model.activeAlerts().size() <= FlightAlertEngine::kMaxHistory);
        }

        // Verify failover engaged during rate-limit bursts and recovered back to primary
        QVERIFY(failoverHits >= 8);
        QVERIFY(!model.failoverActive());
        QCOMPARE(model.activeProviderId(), QStringLiteral("adsb-lol"));
        QVERIFY(dispatchedCount > 0);

        // Verify bounded trail length per aircraft even after 24h continuous updates
        const QVariantList snap = model.flightsSnapshot();
        QCOMPARE(snap.size(), 8);
        for (const QVariant &v : snap) {
            const int trailCount = v.toMap().value(QStringLiteral("trailCount")).toInt();
            QVERIFY(trailCount > 0);
            QVERIFY(trailCount <= AirRadarModel::kMaxTrailPointsPerAircraft);
        }
    }
};

QTEST_MAIN(AirRadarCoreTest)
#include "AirRadarCoreTest.moc"
