#include "EarthquakeModel.h"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

using namespace zethropol::earthquake;

class EarthquakeQmlTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QQuickStyle::setStyle(QStringLiteral("Basic"));
    }

    void compactFullAndDetailWindowLoadWithFallbackMapAndZeroWarnings()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        EarthquakeModel model(dir.path());

        const QDateTime nowUtc = parseAfadUtcDateTime(QStringLiteral("2026-12-06T15:00:00Z"));
        QuakeEvent ev;
        ev.eventId = QStringLiteral("qml-1");
        ev.timestampUtc = nowUtc.addSecs(-120);
        ev.timestampTurkey = toTurkeyLocalTime(ev.timestampUtc);
        ev.latitude = 38.4237;
        ev.longitude = 27.1428;
        ev.depthKm = 7.5;
        ev.magnitude = 5.3;
        ev.magnitudeType = QStringLiteral("Mw");
        ev.country = QStringLiteral("Türkiye");
        ev.province = QStringLiteral("İzmir");
        ev.location = QStringLiteral("Konak (İzmir)");
        model.ingestEvents({ev}, AfadProvider::kMaxRecords, nowUtc, true);

        QQmlEngine engine;
        QList<QQmlError> warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError> &errs) { warnings.append(errs); });

        const QString uiDir = QStringLiteral(EARTHQUAKE_UI_DIR);

        // 1. CompactRepresentation
        {
            QQmlComponent comp(&engine, QUrl::fromLocalFile(uiDir + QStringLiteral("/CompactRepresentation.qml")));
            QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
            std::unique_ptr<QObject> obj(comp.createWithInitialProperties({
                {QStringLiteral("quakeModel"), QVariant::fromValue(&model)},
            }));
            QVERIFY(obj != nullptr);
            auto *lbl = obj->findChild<QObject *>(QStringLiteral("compactQuakeLabel"));
            QVERIFY(lbl != nullptr);
            QVERIFY(lbl->property("text").toString().contains(QStringLiteral("1+")));
        }

        // 2. FullRepresentation
        {
            QQmlComponent comp(&engine, QUrl::fromLocalFile(uiDir + QStringLiteral("/FullRepresentation.qml")));
            QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
            std::unique_ptr<QObject> obj(comp.createWithInitialProperties({
                {QStringLiteral("quakeModel"), QVariant::fromValue(&model)},
            }));
            QVERIFY(obj != nullptr);
            auto *truncNotice = obj->findChild<QObject *>(QStringLiteral("statsTruncatedNotice"));
            QVERIFY(truncNotice != nullptr);
            QCOMPARE(truncNotice->property("visible").toBool(), true);
        }

        // 3. QuakeDetailWindow with fallback map mode
        {
            QQmlComponent comp(&engine, QUrl::fromLocalFile(uiDir + QStringLiteral("/QuakeDetailWindow.qml")));
            QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
            std::unique_ptr<QObject> obj(comp.createWithInitialProperties({
                {QStringLiteral("eventData"), model.getEventAt(0)},
                {QStringLiteral("forceFallbackMap"), true},
            }));
            QVERIFY(obj != nullptr);
            auto *fallback = obj->findChild<QObject *>(QStringLiteral("detailMapFallbackView"));
            QVERIFY(fallback != nullptr);
            QCOMPARE(fallback->property("visible").toBool(), true);
            auto *osm = obj->findChild<QObject *>(QStringLiteral("osmAttributionBadge"));
            QVERIFY(osm != nullptr);
            QCOMPARE(osm->property("visible").toBool(), false);

            // Offline network state also keeps fallback active and hides OSM attribution
            obj->setProperty("forceFallbackMap", false);
            obj->setProperty("networkOffline", true);
            QCOMPARE(fallback->property("visible").toBool(), true);
            QCOMPARE(osm->property("visible").toBool(), false);

            // Simulated tile error on QuakeMapView triggers fallback and recovers when cleared
            QQmlComponent mapComp(&engine, QUrl::fromLocalFile(uiDir + QStringLiteral("/QuakeMapView.qml")));
            QVERIFY2(mapComp.isReady(), qPrintable(mapComp.errorString()));
            std::unique_ptr<QObject> mapObj(mapComp.createWithInitialProperties({
                {QStringLiteral("centerLat"), 38.4237},
                {QStringLiteral("centerLon"), 27.1428},
                {QStringLiteral("magnitude"), 5.3},
            }));
            QVERIFY(mapObj != nullptr);
            mapObj->setProperty("simulatedMapError", true);
            QCOMPARE(mapObj->property("hasMapError").toBool(), true);
            mapObj->setProperty("simulatedMapError", false);
            QCOMPARE(mapObj->property("hasMapError").toBool(), false);
        }

        QVERIFY2(warnings.isEmpty(), qPrintable(QStringLiteral("Unexpected QML warnings: %1").arg(warnings.count())));
    }

    void notificationDeduplicationAcrossUpdatesAndRestarts()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QDateTime nowUtc = parseAfadUtcDateTime(QStringLiteral("2026-12-06T15:00:00Z"));

        QuakeEvent big;
        big.eventId = QStringLiteral("sig-501");
        big.timestampUtc = nowUtc.addSecs(-60);
        big.timestampTurkey = toTurkeyLocalTime(big.timestampUtc);
        big.latitude = 41.0082;
        big.longitude = 28.9784;
        big.depthKm = 10.0;
        big.magnitude = 5.4;
        big.magnitudeType = QStringLiteral("Mw");
        big.country = QStringLiteral("Türkiye");
        big.location = QStringLiteral("Marmara Denizi");

        {
            EarthquakeModel model(dir.path());
            QSignalSpy spy(&model, &EarthquakeModel::significantEarthquakeDetected);

            // First sighting -> notifies once
            model.ingestEvents({big}, 1, nowUtc, true);
            QCOMPARE(spy.count(), 1);

            // AFAD update to same eventID -> must NOT notify again
            QuakeEvent upd = big;
            upd.magnitude = 5.5;
            upd.isEventUpdate = true;
            upd.lastUpdateUtc = nowUtc;
            model.ingestEvents({upd}, 1, nowUtc, true);
            QCOMPARE(spy.count(), 1);
        }

        // Reload after restart -> same eventID must NOT notify again
        {
            EarthquakeModel reloaded(dir.path());
            QSignalSpy spy(&reloaded, &EarthquakeModel::significantEarthquakeDetected);
            reloaded.ingestEvents({big}, 1, nowUtc.addSecs(30), true);
            QCOMPARE(spy.count(), 0);

            // Reload after restart -> same eventID must NOT notify again
            reloaded.setNotificationsEnabled(false);
            QuakeEvent big2 = big;
            big2.eventId = QStringLiteral("sig-502");
            reloaded.ingestEvents({big2}, 1, nowUtc.addSecs(60), true);
            QCOMPARE(spy.count(), 0);
        }
    }

    void reachabilityStatesLazyLoadRetryAndAttributionVisibility()
    {
        // 1. QNetworkInformation::Reachability mapping rules
        QCOMPARE(EarthquakeModel::isReachabilityOffline(QNetworkInformation::Reachability::Disconnected), true);
        QCOMPARE(EarthquakeModel::isReachabilityOffline(QNetworkInformation::Reachability::Local), true);
        QCOMPARE(EarthquakeModel::isReachabilityOffline(QNetworkInformation::Reachability::Site), true);
        QCOMPARE(EarthquakeModel::isReachabilityOffline(QNetworkInformation::Reachability::Unknown), false);
        QCOMPARE(EarthquakeModel::isReachabilityOffline(QNetworkInformation::Reachability::Online), false);

        // 2. Detail window closed -> map Loader stays inactive
        QQmlEngine engine;
        QList<QQmlError> warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError> &errs) { warnings.append(errs); });
        const QString uiDir = QStringLiteral(EARTHQUAKE_UI_DIR);

        QQmlComponent comp(&engine, QUrl::fromLocalFile(uiDir + QStringLiteral("/QuakeDetailWindow.qml")));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
        std::unique_ptr<QObject> win(comp.createWithInitialProperties({
            {QStringLiteral("visible"), false},
            {QStringLiteral("networkOffline"), false},
        }));
        QVERIFY(win != nullptr);

        auto *loader = win->findChild<QObject *>(QStringLiteral("detailMapLoader"));
        auto *fallback = win->findChild<QObject *>(QStringLiteral("detailMapFallbackView"));
        auto *osm = win->findChild<QObject *>(QStringLiteral("osmAttributionBadge"));
        auto *retryBtn = win->findChild<QObject *>(QStringLiteral("retryMapButton"));
        QVERIFY(loader != nullptr);
        QVERIFY(fallback != nullptr);
        QVERIFY(osm != nullptr);
        QVERIFY(retryBtn != nullptr);

        // Closed window: loader must NOT be active
        QCOMPARE(loader->property("active").toBool(), false);
        QCOMPARE(fallback->property("visible").toBool(), true);
        QCOMPARE(osm->property("visible").toBool(), false);

        // Open window while offline (Disconnected/Local/Site): loader stays inactive, fallback visible, OSM hidden
        win->setProperty("networkOffline", true);
        win->setProperty("visible", true);
        QCoreApplication::processEvents();
        QCOMPARE(loader->property("active").toBool(), false);
        QCOMPARE(fallback->property("visible").toBool(), true);
        QCOMPARE(osm->property("visible").toBool(), false);

        // Transition to Online (or Unknown): loader activates automatically, OSM attribution becomes visible when Ready
        win->setProperty("networkOffline", false);
        QCoreApplication::processEvents();
        QCOMPARE(loader->property("active").toBool(), true);
        if (loader->property("status").toInt() == 1 /* Loader.Ready */
            && !win->property("mapItemHasError").toBool()) {
            QCOMPARE(fallback->property("visible").toBool(), false);
            QCOMPARE(osm->property("visible").toBool(), true);
        }

        // One-shot user retry increments mapReloadRevision exactly once
        const int revBefore = win->property("mapReloadRevision").toInt();
        QMetaObject::invokeMethod(win.get(), "retryMapLoad");
        QCOMPARE(win->property("mapReloadRevision").toInt(), revBefore + 1);

        win->setProperty("visible", false);
        QVERIFY2(warnings.isEmpty(), qPrintable(QStringLiteral("Unexpected QML warnings: %1").arg(warnings.count())));
    }

    void undefinedModelDoesNotThrowTypeErrorAndMainQmlHasNoShadowing()
    {
        QQmlEngine engine;
        QList<QQmlError> warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError> &errs) { warnings.append(errs); });
        const QString uiDir = QStringLiteral(EARTHQUAKE_UI_DIR);

        // FullRepresentation with undefined/null quakeModel must produce zero TypeErrors
        QQmlComponent comp(&engine, QUrl::fromLocalFile(uiDir + QStringLiteral("/FullRepresentation.qml")));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
        std::unique_ptr<QObject> obj(comp.createWithInitialProperties({
            {QStringLiteral("quakeModel"), QVariant()},
        }));
        QVERIFY(obj != nullptr);
        QVERIFY2(warnings.isEmpty(), qPrintable(QStringLiteral("Unexpected QML warnings: %1").arg(warnings.count())));

        // Verify main.qml binds earthquakeSource without self-shadowing `quakeModel: quakeModel`
        QFile mainFile(uiDir + QStringLiteral("/main.qml"));
        QVERIFY(mainFile.open(QIODevice::ReadOnly));
        const QString mainSrc = QString::fromUtf8(mainFile.readAll());
        QVERIFY(mainSrc.contains(QStringLiteral("id: earthquakeSource")));
        QVERIFY(mainSrc.contains(QStringLiteral("quakeModel: earthquakeSource")));
        QVERIFY(mainSrc.contains(QStringLiteral("allEventsList: earthquakeSource.allEvents")));
        QVERIFY(mainSrc.contains(QStringLiteral("earthquakeSource.refresh()")));
        QVERIFY(mainSrc.contains(QStringLiteral("earthquakeSource.getEventAt(")));
        QVERIFY(!mainSrc.contains(QStringLiteral("id: quakeModel")));
        QVERIFY(!mainSrc.contains(QStringLiteral("quakeModel: quakeModel")));
    }

    void detailWindowDisplaysAndSelectsBelowM4EventsAccurately()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        EarthquakeModel model(dir.path());
        const QDateTime nowUtc = parseAfadUtcDateTime(QStringLiteral("2026-12-06T15:00:00Z"));

        QuakeEvent m39;
        m39.eventId = QStringLiteral("detail-m39");
        m39.timestampUtc = nowUtc.addSecs(-60);
        m39.timestampTurkey = toTurkeyLocalTime(m39.timestampUtc);
        m39.latitude = 39.1234;
        m39.longitude = 27.5678;
        m39.depthKm = 6.4;
        m39.magnitude = 3.9;
        m39.magnitudeType = QStringLiteral("ML");
        m39.country = QStringLiteral("Türkiye");
        m39.location = QStringLiteral("Soma (Manisa)");

        QuakeEvent m45 = m39;
        m45.eventId = QStringLiteral("detail-m45");
        m45.timestampUtc = nowUtc.addSecs(-120);
        m45.timestampTurkey = toTurkeyLocalTime(m45.timestampUtc);
        m45.latitude = 40.5000;
        m45.longitude = 29.1000;
        m45.magnitude = 4.5;
        m45.location = QStringLiteral("Yalova");

        model.ingestEvents({m39, m45}, 2, nowUtc, false);
        QCOMPARE(model.rowCount(), 1);          // Main screen shows only M >= 4.0
        QCOMPARE(model.allEvents().size(), 2);  // Detail list has both M3.9 and M4.5

        QQmlEngine engine;
        QList<QQmlError> warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError> &errs) { warnings.append(errs); });
        const QString uiDir = QStringLiteral(EARTHQUAKE_UI_DIR);

        QQmlComponent comp(&engine, QUrl::fromLocalFile(uiDir + QStringLiteral("/QuakeDetailWindow.qml")));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
        std::unique_ptr<QObject> win(comp.createWithInitialProperties({
            {QStringLiteral("eventData"), model.getEventAt(0)},
            {QStringLiteral("allEventsList"), model.allEvents()},
            {QStringLiteral("forceFallbackMap"), true},
        }));
        QVERIFY(win != nullptr);

        // Select M3.9 event from allEventsList (index 0, newest)
        win->setProperty("eventData", model.getAllEventAt(0));
        QCOMPARE(win->property("lat").toDouble(), 39.1234);
        QCOMPARE(win->property("lon").toDouble(), 27.5678);
        auto *magLbl = win->findChild<QObject *>(QStringLiteral("detailMagnitudeLabel"));
        auto *locLbl = win->findChild<QObject *>(QStringLiteral("detailLocationLabel"));
        auto *idLbl = win->findChild<QObject *>(QStringLiteral("detailEventIdLabel"));
        QVERIFY(magLbl && locLbl && idLbl);
        QCOMPARE(magLbl->property("text").toString(), QStringLiteral("3.9"));
        QCOMPARE(locLbl->property("text").toString(), QStringLiteral("Soma (Manisa)"));
        QVERIFY(idLbl->property("text").toString().contains(QStringLiteral("detail-m39")));

        // Search filter narrows filteredEventsList by location/province
        win->setProperty("searchQuery", QStringLiteral("yalova"));
        QCOMPARE(win->property("filteredEventsList").toList().size(), 1);
        win->setProperty("searchQuery", QString());
        QCOMPARE(win->property("filteredEventsList").toList().size(), 2);

        QVERIFY2(warnings.isEmpty(), qPrintable(QStringLiteral("Unexpected QML warnings: %1").arg(warnings.count())));
    }
};

QTEST_MAIN(EarthquakeQmlTest)
#include "EarthquakeQmlTest.moc"
