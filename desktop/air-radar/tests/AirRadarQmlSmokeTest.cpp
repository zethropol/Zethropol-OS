#include "AdsbLolProvider.h"
#include "AirRadarModel.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::airradar;

namespace {

class SmokeMockProvider : public IFlightProvider {
    Q_OBJECT
public:
    int fetchCount = 0;
    QString providerId() const override { return QStringLiteral("smoke-mock"); }
    QString displayName() const override { return QStringLiteral("SmokeMock"); }
    void fetchPoint(double, double, int) override { ++fetchCount; }
    void cancel() override {}
};

} // namespace

class AirRadarQmlSmokeTest : public QObject {
    Q_OBJECT

private slots:
    void mainQmlLoadsMapAndRetroRadarWithSyncedSelectionAndFiltering()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("Zethropol"));
        QCoreApplication::setOrganizationDomain(QStringLiteral("zethropol.org"));
        QCoreApplication::setApplicationName(QStringLiteral("zethropol-air-radar-test"));
        QQuickStyle::setStyle(QStringLiteral("Basic"));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        auto mock = std::make_unique<SmokeMockProvider>();
        auto *mockPtr = mock.get();
        AirRadarModel model(std::move(mock), dir.path(), false);
        model.setMapProviderId(QStringLiteral("offline-vector"));

        const QByteArray payload = R"json({
            "msg": "No error",
            "ac": [
                {"hex": "4ba9c1", "flight": "THY101", "t": "A321", "ownOp": "Turkish Airlines", "alt_baro": 36000, "gs": 460.0, "track": 90.0, "baro_rate": 0, "lat": 41.10, "lon": 28.90},
                {"hex": "4bb222", "flight": "PGT202", "t": "B738", "ownOp": "Pegasus", "alt_baro": 18000, "gs": 320.0, "track": 240.0, "baro_rate": -800, "lat": 40.95, "lon": 29.20}
            ]
        })json";
        model.applyProviderResult(AdsbLolProvider::parsePointResponse(payload));
        QCOMPARE(model.aircraftCount(), 2);
        QCOMPARE(model.filteredAircraftCount(), 2);

        QStringList qmlWarnings;
        QQmlApplicationEngine engine;
        QObject::connect(&engine, &QQmlApplicationEngine::warnings, &engine,
                         [&qmlWarnings](const QList<QQmlError> &errs) {
                             for (const QQmlError &e : errs) {
                                 qmlWarnings.append(e.toString());
                             }
                         });
        engine.rootContext()->setContextProperty(QStringLiteral("AirRadar"), &model);
        engine.loadFromModule(QStringLiteral("Zethropol.AirRadar"), QStringLiteral("Main"));
        QCOMPARE(engine.rootObjects().size(), 1);

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        QVERIFY(win != nullptr);
        QCoreApplication::processEvents();
        QVERIFY2(qmlWarnings.isEmpty(), qPrintable(qmlWarnings.join(QStringLiteral("\n"))));
        QVERIFY(win->color().isValid());

        // Verify Header Logo, MapView, RetroRadarView, DetailPanel, and Filter controls exist
        QVERIFY(win->findChild<QObject *>(QStringLiteral("airRadarHeaderLogo")) != nullptr);
        QVERIFY(win->findChild<QObject *>(QStringLiteral("liveStatusPill")) != nullptr);
        QVERIFY(win->findChild<QObject *>(QStringLiteral("pauseResumeButton")) != nullptr);
        QVERIFY(win->findChild<QObject *>(QStringLiteral("airRadarMapView")) != nullptr);
        QVERIFY(win->findChild<QObject *>(QStringLiteral("airRadarRetroView")) != nullptr);
        QVERIFY(win->findChild<QObject *>(QStringLiteral("flightDetailPanel")) != nullptr);
        QVERIFY(win->findChild<QObject *>(QStringLiteral("flightSearchInput")) != nullptr);
        QVERIFY(win->findChild<QObject *>(QStringLiteral("modelFilterInput")) != nullptr);
        QVERIFY(win->findChild<QObject *>(QStringLiteral("regionSelectorCombo")) != nullptr);
        QVERIFY(win->findChild<QObject *>(QStringLiteral("citySelectorCombo")) != nullptr);
        QVERIFY(win->findChild<QObject *>(QStringLiteral("mapProviderCombo")) != nullptr);

        // Select aircraft in Map mode, enable follow mode, switch to Retro Radar -> selection stays synced, 0 extra API calls
        model.selectAircraft(QStringLiteral("4ba9c1"));
        QVERIFY(win->findChild<QObject *>(QStringLiteral("followSelectedToggle")) != nullptr);
        model.setFollowSelected(true);
        QVERIFY(model.followSelected());
        model.setViewMode(QStringLiteral("radar"));
        QCOMPARE(model.selectedIcao24(), QStringLiteral("4ba9c1"));
        QCOMPARE(mockPtr->fetchCount, 0);

        // Switch to osm-standard -> must activate CustomMap with OSM host (no API key required)
        QObject *mapView = win->findChild<QObject *>(QStringLiteral("airRadarMapView"));
        QVERIFY(mapView != nullptr);

        model.setMapProviderId(QStringLiteral("osm-standard"));
        QCoreApplication::processEvents();
        QCOMPARE(mapView->property("usingCustomMap").toBool(), true);
        QCOMPARE(mapView->property("activeTileHostUrl").toString(),
                 QStringLiteral("https://tile.openstreetmap.org/"));
        QVERIFY(!mapView->property("activeMapTypeName").toString().contains(
            QStringLiteral("Thunderforest"), Qt::CaseInsensitive));

        // Switch back to offline-vector -> no external tile host, 0 warnings, 0 extra ADSB.lol API calls
        model.setMapProviderId(QStringLiteral("offline-vector"));
        QCoreApplication::processEvents();
        QCOMPARE(mapView->property("activeTileHostUrl").toString(), QString());
        QVERIFY(qmlWarnings.isEmpty());
        QCOMPARE(mockPtr->fetchCount, 0);

        // Search & altitude filter apply to both views through shared model
        model.setSearchQuery(QStringLiteral("PGT202"));
        QCOMPARE(model.filteredAircraftCount(), 1);
        model.clearFilters();
        QCOMPARE(model.filteredAircraftCount(), 2);

        model.setModelFilter(QStringLiteral("A321"));
        QCOMPARE(model.filteredAircraftCount(), 1);
        model.clearFilters();

        model.setMinAltitudeFt(25000);
        QCOMPARE(model.filteredAircraftCount(), 1);
        model.clearFilters();
        QCOMPARE(model.filteredAircraftCount(), 2);
    }
};

QTEST_MAIN(AirRadarQmlSmokeTest)
#include "AirRadarQmlSmokeTest.moc"
