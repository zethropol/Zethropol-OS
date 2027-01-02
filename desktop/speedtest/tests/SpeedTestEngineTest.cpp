#include "HistoryStore.h"
#include "LoopbackMockServer.h"
#include "MeasurementEngine.h"
#include "SpeedTestController.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::speedtest;
using namespace zethropol::speedtest::test;

class SpeedTestEngineTest : public QObject
{
    Q_OBJECT

private slots:
    void testMathHelpers();
    void testLoopbackFullMeasurementAndAdaptiveScaling();
    void testCancelMidTest();
    void testServerFailureHandling();
    void testMultiServerDiscoveryAutoAndManualSelection();
    void testAutomaticFailoverOnServerFailure();
    void testNetworkDetectionVpnAndMidTestAbort();
    void testHistoryStoreWalPersistenceAndStats();
    void testHistoryExportCsvAndJsonSpecialChars();
    void testHistoryScale500RecordsAndErrorSafety();
    void testSecurityCsvFormulaInjection();
    void testQmlComponentsLoadCleanly();
};

void SpeedTestEngineTest::testMathHelpers()
{
    QCOMPARE(MeasurementEngine::computeJitterMs({10.0, 12.0, 10.0, 14.0}), (2.0 + 2.0 + 4.0) / 3.0);
    QCOMPARE(MeasurementEngine::computeJitterMs({5.0}), 0.0);

    // Outlier trimming
    const double mean = MeasurementEngine::computeTrimmedMean({1.0, 100.0, 100.0, 100.0, 100.0, 100.0, 100.0, 100.0, 100.0, 9999.0});
    QCOMPARE(mean, 100.0);
}

void SpeedTestEngineTest::testLoopbackFullMeasurementAndAdaptiveScaling()
{
    LoopbackMockServer server;
    QVERIFY(server.start());

    ServerEndpoint ep;
    ep.id = QStringLiteral("loopback-test");
    ep.name = QStringLiteral("Loopback Test");
    ep.location = QStringLiteral("Localhost");
    ep.pingUrl = QUrl(server.baseUrl() + QStringLiteral("/empty"));
    ep.downloadUrl = QUrl(server.baseUrl() + QStringLiteral("/garbage"));
    ep.uploadUrl = QUrl(server.baseUrl() + QStringLiteral("/empty"));
    ep.supportsUdpLoss = false;

    MeasurementConfig cfg;
    cfg.latencySamples = 5;
    cfg.downloadDurationMs = 1500;
    cfg.uploadDurationMs = 1500;
    cfg.warmupMs = 200;
    cfg.sampleIntervalMs = 120;
    cfg.loadedProbeIntervalMs = 250;
    cfg.initialStreams = 2;
    cfg.maxStreamsOverride = 0; // Uncapped adaptive scaling
    cfg.uploadChunkBytes = 256 * 1024;

    MeasurementEngine engine;
    QSignalSpy finishedSpy(&engine, &MeasurementEngine::testFinished);
    QSignalSpy sampleSpy(&engine, &MeasurementEngine::sampleRecorded);

    engine.startTest(ep, cfg);
    QVERIFY(finishedSpy.wait(15000));
    QCOMPARE(finishedSpy.count(), 1);

    const MeasurementResult res = engine.lastResult();
    QVERIFY2(res.success, qPrintable(res.errorMessage));
    QVERIFY(!res.cancelled);
    QVERIFY(res.pingMs >= 0.0);
    QVERIFY(res.jitterMs >= 0.0);
    QVERIFY(!res.packetLossSupported);
    QCOMPARE(res.packetLossPct, -1.0);
    QVERIFY(res.downloadMbps > 0.0);
    QVERIFY(res.uploadMbps > 0.0);
    QVERIFY(res.bytesDownloaded > 0);
    QVERIFY(res.bytesUploaded > 0);
    QVERIFY(sampleSpy.count() >= 4);
    // Adaptive scaling should have grown beyond initial 2 streams on fast loopback
    QVERIFY2(res.peakDownloadStreams >= 4,
             qPrintable(QStringLiteral("Expected adaptive scaling >= 4, got %1").arg(res.peakDownloadStreams)));
}

void SpeedTestEngineTest::testCancelMidTest()
{
    LoopbackMockServer server;
    QVERIFY(server.start());

    ServerEndpoint ep;
    ep.id = QStringLiteral("loopback-cancel");
    ep.pingUrl = QUrl(server.baseUrl() + QStringLiteral("/empty"));
    ep.downloadUrl = QUrl(server.baseUrl() + QStringLiteral("/garbage"));
    ep.uploadUrl = QUrl(server.baseUrl() + QStringLiteral("/empty"));

    MeasurementConfig cfg;
    cfg.latencySamples = 4;
    cfg.downloadDurationMs = 5000;
    cfg.uploadDurationMs = 5000;

    MeasurementEngine engine;
    QSignalSpy finishedSpy(&engine, &MeasurementEngine::testFinished);

    engine.startTest(ep, cfg);
    QTimer::singleShot(300, &engine, &MeasurementEngine::cancelTest);

    QVERIFY(finishedSpy.wait(5000));
    QCOMPARE(engine.phase(), TestPhase::Cancelled);
    QVERIFY(engine.lastResult().cancelled);
    QVERIFY(!engine.lastResult().success);
}

void SpeedTestEngineTest::testServerFailureHandling()
{
    LoopbackMockServer server;
    server.setFailMode(true);
    QVERIFY(server.start());

    ServerEndpoint ep;
    ep.id = QStringLiteral("loopback-fail");
    ep.pingUrl = QUrl(server.baseUrl() + QStringLiteral("/empty"));
    ep.downloadUrl = QUrl(server.baseUrl() + QStringLiteral("/garbage"));
    ep.uploadUrl = QUrl(server.baseUrl() + QStringLiteral("/empty"));

    MeasurementConfig cfg;
    cfg.latencySamples = 4;

    MeasurementEngine engine;
    QSignalSpy finishedSpy(&engine, &MeasurementEngine::testFinished);

    engine.startTest(ep, cfg);
    QVERIFY(finishedSpy.wait(5000));
    QCOMPARE(engine.phase(), TestPhase::Error);
    QVERIFY(!engine.lastResult().success);
    QVERIFY(!engine.lastResult().errorMessage.isEmpty());
}

void SpeedTestEngineTest::testMultiServerDiscoveryAutoAndManualSelection()
{
    LoopbackMockServer badServer;
    badServer.setFailMode(true);
    QVERIFY(badServer.start());

    LoopbackMockServer goodServer1;
    QVERIFY(goodServer1.start());

    LoopbackMockServer goodServer2;
    QVERIFY(goodServer2.start());

    auto makeEp = [](const QString &id, const QString &name, const QString &base, int cap) {
        ServerEndpoint ep;
        ep.id = id;
        ep.name = name;
        ep.location = QStringLiteral("Localhost");
        ep.provider = QStringLiteral("Mock");
        ep.pingUrl = QUrl(base + QStringLiteral("/empty"));
        ep.downloadUrl = QUrl(base + QStringLiteral("/garbage"));
        ep.uploadUrl = QUrl(base + QStringLiteral("/empty"));
        ep.capacityTierMbps = cap;
        return ep;
    };

    ServerRegistry reg;
    reg.setServers({
        makeEp(QStringLiteral("bad"), QStringLiteral("Bad"), badServer.baseUrl(), 10000),
        makeEp(QStringLiteral("good1"), QStringLiteral("Good 1G"), goodServer1.baseUrl(), 1000),
        makeEp(QStringLiteral("good10"), QStringLiteral("Good 10G"), goodServer2.baseUrl(), 10000),
    });

    QSignalSpy probeSpy(&reg, &ServerRegistry::probingFinished);
    reg.probeAllServers(2000);
    QVERIFY(probeSpy.wait(5000));

    const QVector<ServerEndpoint> ranked = reg.rankedCandidates();
    QCOMPARE(ranked.size(), 3);
    QVERIFY(ranked.at(0).reachable);
    QVERIFY(ranked.at(1).reachable);
    QVERIFY(!ranked.at(2).reachable);
    QCOMPARE(ranked.at(2).id, QStringLiteral("bad"));

    // Manual selection overrides auto-select
    QVERIFY(reg.selectServerById(QStringLiteral("good1")));
    QVERIFY(!reg.autoSelectEnabled());
    QCOMPARE(reg.activeServer().id, QStringLiteral("good1"));
}

void SpeedTestEngineTest::testAutomaticFailoverOnServerFailure()
{
    LoopbackMockServer badServer;
    badServer.setFailMode(true);
    QVERIFY(badServer.start());

    LoopbackMockServer backupServer;
    QVERIFY(backupServer.start());

    auto makeEp = [](const QString &id, const QString &name, const QString &base) {
        ServerEndpoint ep;
        ep.id = id;
        ep.name = name;
        ep.location = QStringLiteral("Localhost");
        ep.provider = QStringLiteral("Mock");
        ep.pingUrl = QUrl(base + QStringLiteral("/empty"));
        ep.downloadUrl = QUrl(base + QStringLiteral("/garbage"));
        ep.uploadUrl = QUrl(base + QStringLiteral("/empty"));
        ep.reachable = true;
        ep.latencyMs = 1.0;
        return ep;
    };

    SpeedTestController ctrl;
    MeasurementConfig cfg;
    cfg.latencySamples = 3;
    cfg.downloadDurationMs = 700;
    cfg.uploadDurationMs = 700;
    cfg.warmupMs = 100;
    cfg.sampleIntervalMs = 100;
    cfg.initialStreams = 2;
    cfg.uploadChunkBytes = 128 * 1024;
    ctrl.setMeasurementConfigForTest(cfg);

    ServerEndpoint first = makeEp(QStringLiteral("primary-bad"), QStringLiteral("Primary Bad"), badServer.baseUrl());
    first.latencyMs = 0.5;
    ServerEndpoint second = makeEp(QStringLiteral("backup-good"), QStringLiteral("Backup Good"), backupServer.baseUrl());
    second.latencyMs = 2.0;

    ctrl.registry().setServers({first, second});
    ctrl.registry().setAutoSelectEnabled(true);

    ctrl.startTest();
    QTRY_VERIFY_WITH_TIMEOUT(ctrl.phaseId() == QStringLiteral("completed"), 10000);
    QCOMPARE(ctrl.serverName(), QStringLiteral("Backup Good"));
    QVERIFY(ctrl.downloadMbps() > 0.0);
    QVERIFY(ctrl.uploadMbps() > 0.0);
}

void SpeedTestEngineTest::testNetworkDetectionVpnAndMidTestAbort()
{
    QVERIFY(NetworkInspector::isVpnInterfaceName(QStringLiteral("wg0")));
    QVERIFY(NetworkInspector::isVpnInterfaceName(QStringLiteral("tun0")));
    QVERIFY(!NetworkInspector::isVpnInterfaceName(QStringLiteral("enp3s0")));

    LoopbackMockServer server;
    QVERIFY(server.start());

    SpeedTestController ctrl;
    NetworkSnapshot initial;
    initial.online = true;
    initial.interfaceName = QStringLiteral("enp3s0");
    initial.connectionType = QStringLiteral("Ethernet");
    initial.hasIpv4 = true;
    initial.hasIpv6 = true;
    initial.ipv4Address = QStringLiteral("192.168.1.10");
    initial.ipv6Address = QStringLiteral("2001:db8::1");
    initial.vpnDetected = false;
    ctrl.networkInspector().injectSnapshotForTest(initial);

    QCOMPARE(ctrl.ipProtocolSummary(), QStringLiteral("IPv4 + IPv6"));
    QCOMPARE(ctrl.connectionType(), QStringLiteral("Ethernet"));
    QVERIFY(!ctrl.vpnDetected());

    ServerEndpoint ep;
    ep.id = QStringLiteral("loop-net");
    ep.name = QStringLiteral("Loop");
    ep.pingUrl = QUrl(server.baseUrl() + QStringLiteral("/empty"));
    ep.downloadUrl = QUrl(server.baseUrl() + QStringLiteral("/garbage"));
    ep.uploadUrl = QUrl(server.baseUrl() + QStringLiteral("/empty"));
    ctrl.registry().setServers({ep});

    MeasurementConfig cfg;
    cfg.latencySamples = 3;
    cfg.downloadDurationMs = 5000;
    cfg.uploadDurationMs = 5000;
    ctrl.setMeasurementConfigForTest(cfg);

    ctrl.startTest();
    QTRY_VERIFY_WITH_TIMEOUT(ctrl.running(), 2000);

    // Simulate mid-test disconnect / interface switch
    NetworkSnapshot dropped = initial;
    dropped.online = false;
    dropped.connectionType = QStringLiteral("Çevrimdışı");
    dropped.ipv4Address.clear();
    ctrl.networkInspector().injectSnapshotForTest(dropped);

    QTRY_VERIFY_WITH_TIMEOUT(!ctrl.running(), 3000);
    QCOMPARE(ctrl.phaseId(), QStringLiteral("cancelled"));
    QVERIFY(!ctrl.errorMessage().isEmpty());
}

void SpeedTestEngineTest::testHistoryStoreWalPersistenceAndStats()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dbPath = dir.path() + QStringLiteral("/hist_test.db");

    qint64 idToDelete = -1;
    {
        HistoryStore store(dbPath);
        QVERIFY(store.open());

        // Empty history behavior
        const HistorySummaryStats empty = store.computeSummary();
        QCOMPARE(empty.totalRecords, 0);
        QCOMPARE(empty.completedCount, 0);

        HistoryRecord r1;
        r1.timestampUtc = QDateTime::currentDateTimeUtc().addDays(-2);
        r1.status = QStringLiteral("completed");
        r1.downloadMbps = 200.0;
        r1.uploadMbps = 50.0;
        r1.pingMs = 10.0;
        r1.jitterMs = 1.5;
        r1.serverName = QStringLiteral("Frankfurt");
        r1.serverProvider = QStringLiteral("LibreSpeed");
        QVERIFY(store.insertRecord(r1) > 0);

        HistoryRecord r2 = r1;
        r2.timestampUtc = QDateTime::currentDateTimeUtc();
        r2.downloadMbps = 400.0;
        r2.uploadMbps = 100.0;
        r2.pingMs = 20.0;
        r2.jitterMs = 2.5;
        r2.serverName = QStringLiteral("Amsterdam");
        idToDelete = store.insertRecord(r2);
        QVERIFY(idToDelete > 0);

        // Cancelled & error records must NOT pollute completed speed averages
        HistoryRecord rCancel;
        rCancel.timestampUtc = QDateTime::currentDateTimeUtc();
        rCancel.status = QStringLiteral("cancelled");
        rCancel.downloadMbps = 0.0;
        rCancel.serverName = QStringLiteral("London");
        QVERIFY(store.insertRecord(rCancel) > 0);

        HistoryRecord rErr;
        rErr.timestampUtc = QDateTime::currentDateTimeUtc();
        rErr.status = QStringLiteral("error");
        rErr.errorMessage = QStringLiteral("Timeout");
        rErr.serverName = QStringLiteral("London");
        QVERIFY(store.insertRecord(rErr) > 0);
    }

    // Reopen fresh instance to verify persistence across restart
    HistoryStore reloaded(dbPath);
    QVERIFY(reloaded.open());
    const HistorySummaryStats stats = reloaded.computeSummary();
    QCOMPARE(stats.totalRecords, 4);
    QCOMPARE(stats.completedCount, 2);
    QCOMPARE(stats.cancelledCount, 1);
    QCOMPARE(stats.errorCount, 1);
    QCOMPARE(stats.avgDownloadMbps, 300.0);
    QCOMPARE(stats.maxDownloadMbps, 400.0);
    QCOMPARE(stats.avgUploadMbps, 75.0);
    QCOMPARE(stats.avgPingMs, 15.0);

    // Filter by server
    HistoryFilter f;
    f.serverQuery = QStringLiteral("Frankfurt");
    QCOMPARE(reloaded.queryRecords(f).size(), 1);

    // Delete single record & clearAll
    QVERIFY(reloaded.deleteRecord(idToDelete));
    QCOMPARE(reloaded.computeSummary().totalRecords, 3);
    QVERIFY(reloaded.clearAll());
    QCOMPARE(reloaded.computeSummary().totalRecords, 0);
}

void SpeedTestEngineTest::testHistoryExportCsvAndJsonSpecialChars()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    HistoryStore store(dir.path() + QStringLiteral("/export_test.db"));
    QVERIFY(store.open());

    HistoryRecord r;
    r.timestampUtc = QDateTime::currentDateTimeUtc();
    r.status = QStringLiteral("completed");
    r.downloadMbps = 250.5;
    r.uploadMbps = 80.25;
    r.pingMs = 12.3;
    r.serverName = QStringLiteral("İstanbul, \"Ana\" Sunucu");
    r.serverLocation = QStringLiteral("İstanbul, Türkiye");
    r.serverProvider = QStringLiteral("Zethropol");
    QVERIFY(store.insertRecord(r) > 0);

    const QString csvPath = dir.path() + QStringLiteral("/out.csv");
    QVERIFY(store.exportCsv(csvPath));
    QFile csvFile(csvPath);
    QVERIFY(csvFile.open(QIODevice::ReadOnly));
    const QString csvText = QString::fromUtf8(csvFile.readAll());
    QVERIFY(csvText.contains(QStringLiteral("\"İstanbul, \"\"Ana\"\" Sunucu\"")));

    const QString jsonPath = dir.path() + QStringLiteral("/out.json");
    QVERIFY(store.exportJson(jsonPath));
    QFile jsonFile(jsonPath);
    QVERIFY(jsonFile.open(QIODevice::ReadOnly));
    const QJsonDocument doc = QJsonDocument::fromJson(jsonFile.readAll());
    QVERIFY(doc.isObject());
    QCOMPARE(doc.object().value(QStringLiteral("schemaVersion")).toInt(), 1);
    QCOMPARE(doc.object().value(QStringLiteral("records")).toArray().size(), 1);
}

void SpeedTestEngineTest::testHistoryScale500RecordsAndErrorSafety()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    HistoryStore store(dir.path() + QStringLiteral("/scale_test.db"));
    QVERIFY(store.open());

    for (int i = 0; i < 500; ++i) {
        HistoryRecord r;
        r.timestampUtc = QDateTime::currentDateTimeUtc().addSecs(-i * 60);
        r.status = QStringLiteral("completed");
        r.downloadMbps = 200.0 + (i % 50);
        r.uploadMbps = 50.0;
        r.pingMs = 10.0;
        r.serverName = QStringLiteral("Node-%1").arg(i % 5);
        QVERIFY(store.insertRecord(r) > 0);
    }

    // No artificial cap: all 500 records retained and paginated cleanly
    QCOMPARE(store.computeSummary().totalRecords, 500);
    HistoryFilter page;
    page.limit = 50;
    page.offset = 0;
    QCOMPARE(store.queryRecords(page).size(), 50);

    // Invalid DB path must fail gracefully without crashing
    HistoryStore broken(QStringLiteral("/proc/nonexistent_dir_zethropol/db.sqlite"));
    QVERIFY(!broken.open());
    QVERIFY(!broken.lastError().isEmpty());
}

void SpeedTestEngineTest::testSecurityCsvFormulaInjection()
{
    QCOMPARE(HistoryStore::escapeCsvField(QStringLiteral("=CMD|' /C calc'!A0")),
             QStringLiteral("'=CMD|' /C calc'!A0"));
    QCOMPARE(HistoryStore::escapeCsvField(QStringLiteral("+1+1")), QStringLiteral("'+1+1"));
    QCOMPARE(HistoryStore::escapeCsvField(QStringLiteral("-2+3")), QStringLiteral("'-2+3"));
    QCOMPARE(HistoryStore::escapeCsvField(QStringLiteral("@SUM(A1:A2)")), QStringLiteral("'@SUM(A1:A2)"));
    QCOMPARE(HistoryStore::escapeCsvField(QStringLiteral("=A1,B1")), QStringLiteral("\"'=A1,B1\""));
}

void SpeedTestEngineTest::testQmlComponentsLoadCleanly()
{
    SpeedTestController controller;
    QQmlEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("speedController"), &controller);

    for (const QString &file : {QStringLiteral("SpeedGauge.qml"),
                                QStringLiteral("LiveGraph.qml"),
                                QStringLiteral("ServerListView.qml"),
                                QStringLiteral("HistoryView.qml")}) {
        QQmlComponent comp(&engine, QUrl::fromLocalFile(QStringLiteral(SPEEDTEST_QML_DIR "/") + file));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
        std::unique_ptr<QObject> obj(comp.create());
        QVERIFY2(obj != nullptr, qPrintable(comp.errorString()));
    }

    // Plasmoid config & theme/representation checks
    {
        QQmlComponent cfgComp(&engine, QUrl::fromLocalFile(QStringLiteral(SPEEDTEST_PLASMOID_DIR "/contents/ui/configGeneral.qml")));
        QVERIFY2(cfgComp.isReady(), qPrintable(cfgComp.errorString()));
        std::unique_ptr<QObject> cfgObj(cfgComp.create());
        QVERIFY2(cfgObj != nullptr, qPrintable(cfgComp.errorString()));

        QFile metaFile(QStringLiteral(SPEEDTEST_PLASMOID_DIR "/metadata.json"));
        QVERIFY(metaFile.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(metaFile.readAll()).contains(QStringLiteral("\"Version\": \"0.2.0\"")));

        QFile mainFile(QStringLiteral(SPEEDTEST_PLASMOID_DIR "/contents/ui/main.qml"));
        QVERIFY(mainFile.open(QIODevice::ReadOnly));
        const QString mainSrc = QString::fromUtf8(mainFile.readAll());
        QVERIFY(mainSrc.contains(QStringLiteral("Kirigami.Theme")));
        QVERIFY(mainSrc.contains(QStringLiteral("compactRepresentation:")));
        QVERIFY(mainSrc.contains(QStringLiteral("MultiEffect")));
    }
}

QTEST_MAIN(SpeedTestEngineTest)
#include "SpeedTestEngineTest.moc"
