#include "AdsbLolProvider.h"
#include "AirRadarModel.h"
#include "AirRadarStore.h"

#include <QTemporaryDir>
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
};

QTEST_MAIN(AirRadarCoreTest)
#include "AirRadarCoreTest.moc"
