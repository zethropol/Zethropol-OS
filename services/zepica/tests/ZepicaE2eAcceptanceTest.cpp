#include "HttpWorkerBackend.h"
#include "LinuxHardwareProbe.h"
#include "SdCppBackend.h"
#include "ZepicaAsyncRunner.h"
#include "ZepicaBackendRegistry.h"
#include "ZepicaEngine.h"
#include "ZepicaModel.h"
#include "ZepicaModelManager.h"
#include "ZepicaResourcePlanner.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QHostAddress>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#include <cstdint>
#include <cstring>

using namespace zethropol::zepica;

namespace {

void writeValidSafetensors(const QString &path)
{
    const QByteArray hdr = R"({"__metadata__":{"format":"pt"}})";
    const uint64_t len = static_cast<uint64_t>(hdr.size());
    QByteArray out(8, '\0');
    std::memcpy(out.data(), &len, sizeof(len));
    out.append(hdr);
    out.append("WEIGHTS");
    QFile f(path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(out);
        f.close();
    }
}

QByteArray makeValidPngBytes()
{
    QImage img(24, 24, QImage::Format_RGBA8888);
    img.fill(QColor(QStringLiteral("#00E5FF")));
    QByteArray out;
    QBuffer buf(&out);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return out;
}

ModelCatalogEntry createVerifiedModel(const QTemporaryDir &dir)
{
    const QString wRel = QStringLiteral("e2e-sdxl.safetensors");
    const QString lRel = QStringLiteral("LICENSE.txt");
    writeValidSafetensors(QDir(dir.path()).filePath(wRel));
    QFile lf(QDir(dir.path()).filePath(lRel));
    if (lf.open(QIODevice::WriteOnly)) {
        lf.write("Apache-2.0");
        lf.close();
    }

    ModelCatalogEntry m;
    m.modelId = QStringLiteral("e2e-sdxl");
    m.displayName = QStringLiteral("E2E SDXL");
    m.modelFamily = QStringLiteral("sdxl");
    m.expectedFiles = {wRel};
    m.supportedTaskTypes = {QStringLiteral("txt2img")};
    m.minimumVramMb = 4096;
    m.minimumRamMb = 8192;
    m.licenseId = QStringLiteral("Apache-2.0");
    m.licenseFile = lRel;
    m.licenseVerificationStatus = LicenseVerificationStatus::Verified;
    m.commercialUseStatus = CommercialUseStatus::Allowed;
    return m;
}

GenerationRequest makeReq()
{
    GenerationRequest req;
    req.prompt = QStringLiteral("Neon harbor skyline anime");
    req.width = 512;
    req.height = 512;
    req.steps = 10;
    req.cfgScale = 7.0;
    req.seed = 1234;
    return req;
}

} // namespace

class ZepicaE2eAcceptanceTest : public QObject {
    Q_OBJECT

private slots:
    // Full chain: LinuxHardwareProbe -> BackendRegistry -> ResourcePlanner -> ExecutionPlan -> AsyncRunner -> Engine -> Store
    void testFullChainSdCppHardwareProbeToStore()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const ModelCatalogEntry model = createVerifiedModel(dir);

        // 1) Real LinuxHardwareProbe runs without crashing (hardware-independent)
        LinuxHardwareProbe hwProbe;
        HardwareProfile hw = hwProbe.detect();
        if (hw.memory.availableRamMb < 16384) {
            hw.memory.totalRamMb = 32768;
            hw.memory.availableRamMb = 24000;
        }

        // 2) Engine registers SdCppBackend -> async probe
        qputenv("FAKE_SDCPP_MODE", "with_progress");
        qputenv("FAKE_SDCPP_SLEEP_MS", "30");
        ZepicaEngine engine(dir.path());
        engine.registerSdCppBackend(dir.path(), QStringLiteral(FAKE_SDCPP_BIN_PATH), true, {model});
        auto sdBackend = std::dynamic_pointer_cast<SdCppBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("sdcpp")));
        QVERIFY(sdBackend != nullptr);

        QEventLoop probeLoop;
        sdBackend->refreshProbeAsync([&](const SdCppProbeSnapshot &) { probeLoop.quit(); }, &probeLoop);
        QTimer::singleShot(3000, &probeLoop, &QEventLoop::quit);
        probeLoop.exec();
        QCOMPARE(sdBackend->probe().state, CapabilityState::Available);

        // 3) Planner builds immutable GenerationExecutionPlan (accounting for weights/VAE/activations/headroom/otherProcessReserve)
        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), model, engine.backendRegistry(), hw, QStringLiteral("sdcpp"), {}, false, 512);
        QVERIFY2(plan.isValid(), qPrintable(plan.errorMessage()));
        QCOMPARE(plan.backendId(), QStringLiteral("sdcpp"));
        QVERIFY(plan.estimatedResources().totalEstimatedMb() > 0);

        // Insufficient resources when otherProcessReserveMb exceeds GPU VRAM -> rejected
        const GenerationExecutionPlan oomPlan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), model, engine.backendRegistry(), hw, QStringLiteral("sdcpp"), {}, false, 999999);
        QVERIFY(!oomPlan.isValid());
        QCOMPARE(oomPlan.resourceOutcome(), ResourceCheckOutcome::InsufficientResources);

        // 4) AsyncRunner executes immutable plan -> Engine persists to Store atomically
        const QString taskId = engine.asyncRunner().submitTask(plan, makeReq(), 5000);
        QVERIFY(!taskId.isEmpty());
        ZepicaTaskResult res;
        QVERIFY(engine.asyncRunner().waitForTask(taskId, res, 5000));
        QCOMPARE(res.finalState, ZepicaTaskState::Succeeded);
        QVERIFY(!res.image.isNull());

        GenerationRecord rec;
        QString storeErr;
        QVERIFY2(engine.persistCompletedTaskResult(makeReq(), plan, res, rec, &storeErr), qPrintable(storeErr));
        QVERIFY(QFile::exists(rec.imagePath));
        QVERIFY(QFile::exists(rec.metadataPath));
        QVERIFY(!rec.sha256.isEmpty());
        QVERIFY(!rec.isLocalPreview);
        QCOMPARE(rec.backendMode, QStringLiteral("sdcpp"));
        // FakeSdCppMain fixture MUST NOT be marked as "real-model"!
        QCOMPARE(rec.outputKind, QStringLiteral("test-fixture"));

        qunsetenv("FAKE_SDCPP_MODE");
        qunsetenv("FAKE_SDCPP_SLEEP_MS");
    }

    // Full chain for HttpWorkerBackend + backend reconfiguration isolation
    void testFullChainHttpWorkerAndBackendSwitchIsolation()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        const QByteArray png = makeValidPngBytes();
        const QByteArray capsJson = QJsonDocument(QJsonObject{
            {QStringLiteral("workerId"), QStringLiteral("e2e-http-worker")},
            {QStringLiteral("version"), QStringLiteral("1.0.0")},
            {QStringLiteral("health"), QStringLiteral("ok")},
            {QStringLiteral("supportedBackends"), QJsonArray{QStringLiteral("http-worker")}},
            {QStringLiteral("supportedFormats"), QJsonArray{QStringLiteral("safetensors")}},
            {QStringLiteral("supportedTaskTypes"), QJsonArray{QStringLiteral("txt2img")}},
            {QStringLiteral("modelIds"), QJsonArray{QStringLiteral("e2e-sdxl")}},
            {QStringLiteral("cpuCores"), 8},
            {QStringLiteral("totalRamMb"), 32768},
            {QStringLiteral("availableRamMb"), 24000},
            {QStringLiteral("activeTasks"), 0},
            {QStringLiteral("maxConcurrentTasks"), 2},
            {QStringLiteral("supportsCancel"), true},
            {QStringLiteral("gpus"), QJsonArray{QJsonObject{
                {QStringLiteral("name"), QStringLiteral("Remote GPU")},
                {QStringLiteral("totalVramMb"), 16384},
                {QStringLiteral("availableVramMb"), 14000},
                {QStringLiteral("stableDeviceId"), QStringLiteral("remote:gpu-0")}
            }}}
        }).toJson(QJsonDocument::Compact);

        connect(&server, &QTcpServer::newConnection, this, [&]() {
            while (QTcpSocket *sock = server.nextPendingConnection()) {
                connect(sock, &QTcpSocket::readyRead, sock, [sock, png, capsJson]() {
                    const QByteArray req = sock->readAll();
                    const bool isCap = req.contains("/v1/capabilities");
                    const QByteArray body = isCap ? capsJson : png;
                    const QByteArray ct = isCap ? "application/json" : "image/png";
                    QByteArray wire = "HTTP/1.1 200 OK\r\nContent-Type: " + ct
                        + "\r\nContent-Length: " + QByteArray::number(body.size())
                        + "\r\nConnection: close\r\n\r\n" + body;
                    sock->write(wire);
                    sock->flush();
                    sock->disconnectFromHost();
                    sock->deleteLater();
                });
            }
        });

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const ModelCatalogEntry model = createVerifiedModel(dir);
        HardwareProfile hw;
        hw.memory.totalRamMb = 32768;
        hw.memory.availableRamMb = 24000;

        ZepicaEngine engine(dir.path());
        ZepicaConfig cfg = defaultZepicaConfig();
        cfg.workerEndpoint = QStringLiteral("http://127.0.0.1:%1/v1/generate").arg(server.serverPort());
        cfg.strictMode = true;
        engine.setConfig(cfg);

        auto httpBackend = std::dynamic_pointer_cast<HttpWorkerBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("http-worker")));
        QVERIFY(httpBackend != nullptr);

        QEventLoop capLoop;
        httpBackend->refreshCapabilitiesAsync([&](const HttpWorkerCapabilitiesSnapshot &) { capLoop.quit(); }, &capLoop);
        QTimer::singleShot(3000, &capLoop, &QEventLoop::quit);
        capLoop.exec();

        QCOMPARE(httpBackend->probe().state, CapabilityState::Available);
        QVERIFY(!httpBackend->capabilities().supportsCancel); // Never claims remote cancel without protocol

        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), model, engine.backendRegistry(), hw, QStringLiteral("http-worker"));
        QVERIFY2(plan.isValid(), qPrintable(plan.errorMessage()));

        const QString taskId = engine.asyncRunner().submitTask(plan, makeReq(), 5000);
        ZepicaTaskResult res;
        QVERIFY(engine.asyncRunner().waitForTask(taskId, res, 5000));
        QCOMPARE(res.finalState, ZepicaTaskState::Succeeded);

        // Reconfigure endpoint afterwards -> old completed task state/result MUST remain intact
        cfg.workerEndpoint = QStringLiteral("http://127.0.0.1:9/v1/generate");
        engine.setConfig(cfg);
        QCOMPARE(engine.asyncRunner().taskState(taskId), ZepicaTaskState::Succeeded);
        QVERIFY(engine.asyncRunner().hasTaskResult(taskId));
    }

    // CLI JSON contract & ANCHA v1 envelope independence (no ANCHA daemon required)
    void testCliJsonContractAndAnchaEnvelopeIndependence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        // 1) --list-profiles --json
        {
            QProcess p;
            p.start(QStringLiteral(ZEPICA_CLI_BIN_PATH), {QStringLiteral("--list-profiles"), QStringLiteral("--json")});
            QVERIFY(p.waitForFinished(5000));
            QCOMPARE(p.exitCode(), 0);
            const QJsonDocument doc = QJsonDocument::fromJson(p.readAllStandardOutput());
            QVERIFY(doc.isArray());
            QVERIFY(!doc.array().isEmpty());
        }

        // 2) --list-models --json
        {
            QProcess p;
            p.start(QStringLiteral(ZEPICA_CLI_BIN_PATH), {QStringLiteral("--list-models"), QStringLiteral("--json")});
            QVERIFY(p.waitForFinished(5000));
            QCOMPARE(p.exitCode(), 0);
            const QJsonDocument doc = QJsonDocument::fromJson(p.readAllStandardOutput());
            QVERIFY(doc.isArray());
            QVERIFY(!doc.array().isEmpty());
        }

        // 3) --ancha-job <envelope.json> --output-dir <dir> --json
        const QString envPath = QDir(dir.path()).filePath(QStringLiteral("ancha_job.json"));
        QFile ef(envPath);
        QVERIFY(ef.open(QIODevice::WriteOnly));
        ef.write(QJsonDocument(QJsonObject{
            {QStringLiteral("schema"), QStringLiteral("zethropol.zepica.ancha-job.v1")},
            {QStringLiteral("subsystem"), QStringLiteral("ZEPICA")},
            {QStringLiteral("parameters"), QJsonObject{
                {QStringLiteral("prompt"), QStringLiteral("Independent ZEPICA CLI test")},
                {QStringLiteral("styleMode"), QStringLiteral("anime")},
                {QStringLiteral("backend"), QStringLiteral("local-dev")},
                {QStringLiteral("width"), 512},
                {QStringLiteral("height"), 512},
                {QStringLiteral("steps"), 12}
            }}
        }).toJson());
        ef.close();

        QProcess p;
        p.start(QStringLiteral(ZEPICA_CLI_BIN_PATH), {
            QStringLiteral("--ancha-job"), envPath,
            QStringLiteral("--output-dir"), dir.path(),
            QStringLiteral("--json")
        });
        QVERIFY(p.waitForFinished(5000));
        QCOMPARE(p.exitCode(), 0);
        const QJsonDocument doc = QJsonDocument::fromJson(p.readAllStandardOutput());
        QVERIFY(doc.isObject());
        const QJsonObject obj = doc.object();
        QCOMPARE(obj.value(QStringLiteral("artifactType")).toString(), QStringLiteral("image/png"));
        QVERIFY(QFile::exists(obj.value(QStringLiteral("imagePath")).toString()));
        QVERIFY(!obj.value(QStringLiteral("sha256")).toString().isEmpty());
    }

    // 2.2-E: ZepicaModel QML async integration, progress, cancel, timeout, early teardown, and metadata accuracy
    void testZepicaModelAsyncIntegrationAndMetadataAccuracy()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const ModelCatalogEntry model = createVerifiedModel(dir);

        // 1) Verified real-model metadata vs test-fixture metadata
        {
            ModelCatalogEntry versionedModel = model;
            versionedModel.modelVersion = QStringLiteral("1.0");
            ZepicaEngine eng(dir.path());
            eng.registerSdCppBackend(dir.path(), QStringLiteral(FAKE_SDCPP_BIN_PATH), true, {versionedModel});
            auto sd = std::dynamic_pointer_cast<SdCppBackend>(
                eng.backendRegistry().findBackend(QStringLiteral("sdcpp")));
            QEventLoop pl;
            sd->refreshProbeAsync([&](const SdCppProbeSnapshot &) { pl.quit(); }, &pl);
            QTimer::singleShot(3000, &pl, &QEventLoop::quit);
            pl.exec();
            const GenerationExecutionPlan realPlan = ZepicaResourcePlanner::buildExecutionPlan(
                makeReq(), versionedModel, eng.backendRegistry(), LinuxHardwareProbe().detect(),
                QStringLiteral("sdcpp"), PersistentDevicePreference{}, false);
            QVERIFY(realPlan.isValid());

            const QByteArray pngBytes = makeValidPngBytes();
            const QString pngSha =
                QString::fromLatin1(QCryptographicHash::hash(pngBytes, QCryptographicHash::Sha256).toHex());
            QImage img;
            QVERIFY(img.loadFromData(pngBytes, "PNG"));

            ZepicaTaskResult fakeRes;
            fakeRes.taskId = QStringLiteral("fake-1");
            fakeRes.finalState = ZepicaTaskState::Succeeded;
            fakeRes.isRealModelInference = false;
            fakeRes.isTestFixture = true;
            fakeRes.evidenceSource = QStringLiteral("test-fixture");
            fakeRes.pngBytes = pngBytes;
            fakeRes.image = img;

            GenerationRecord fakeRec;
            QVERIFY(eng.persistCompletedTaskResult(makeReq(), realPlan, fakeRes, fakeRec));
            QCOMPARE(fakeRec.outputKind, QStringLiteral("test-fixture"));
            QVERIFY(!fakeRec.isLocalPreview);

            ZepicaTaskResult realRes = fakeRes;
            realRes.taskId = QStringLiteral("real-1");
            realRes.isTestFixture = false;
            realRes.isRealModelInference = true;
            realRes.evidenceSource = QStringLiteral("local-verified");
            realRes.modelComponentsVerified = true;
            realRes.inferenceProcessSucceeded = true;
            realRes.pngArtifactValid = true;
            realRes.artifactSha256 = pngSha;
            realRes.modelId = versionedModel.modelId;
            realRes.modelVersion = versionedModel.modelVersion;
            GenerationRecord realRec;
            QVERIFY(eng.persistCompletedTaskResult(makeReq(), realPlan, realRes, realRec));
            QCOMPARE(realRec.outputKind, QStringLiteral("real-model"));
            QCOMPARE(realRec.evidenceSource, QStringLiteral("local-verified"));
            QVERIFY(!realRec.isLocalPreview);
        }

        // 2) ZepicaModel async submission, busy/progress/state signals, Store save, GUI non-blocking
        qputenv("FAKE_SDCPP_MODE", "with_progress");
        qputenv("FAKE_SDCPP_SLEEP_MS", "60");
        {
            ZepicaModel qmlModel(dir.path());
            qmlModel.modelManager().setModelsDir(dir.path());
            qmlModel.modelManager().registerModel(model);
            qmlModel.engine().registerSdCppBackend(dir.path(), QStringLiteral(FAKE_SDCPP_BIN_PATH), true, {model});
            auto sd = std::dynamic_pointer_cast<SdCppBackend>(
                qmlModel.engine().backendRegistry().findBackend(QStringLiteral("sdcpp")));
            QVERIFY(sd != nullptr);

            QEventLoop pl;
            sd->refreshProbeAsync([&](const SdCppProbeSnapshot &) { pl.quit(); }, &pl);
            QTimer::singleShot(3000, &pl, &QEventLoop::quit);
            pl.exec();
            QCOMPARE(sd->probe().state, CapabilityState::Available);

            int guiTicks = 0;
            QTimer guiTicker;
            connect(&guiTicker, &QTimer::timeout, this, [&]() { guiTicks += 1; });
            guiTicker.start(10);

            int maxObservedProgress = 0;
            connect(&qmlModel, &ZepicaModel::asyncTaskChanged, this, [&]() {
                if (qmlModel.activeTaskProgress() > maxObservedProgress) {
                    maxObservedProgress = qmlModel.activeTaskProgress();
                }
            });

            const QString taskId = qmlModel.submitAsyncGeneration(
                QStringLiteral("QML async test"), QString(), QStringLiteral("anime"),
                QStringLiteral("anime-neon"), 512, 512, 10, 7.0, 42,
                model.modelId, QStringLiteral("sdcpp"), false, 5000);
            QVERIFY(!taskId.isEmpty());
            QVERIFY(qmlModel.busy());
            QCOMPARE(qmlModel.activeTaskId(), taskId);

            QTRY_VERIFY_WITH_TIMEOUT(!qmlModel.busy(), 5000);
            guiTicker.stop();

            QCOMPARE(qmlModel.activeTaskState(), QStringLiteral("Succeeded"));
            QCOMPARE(qmlModel.activeTaskProgress(), 100);
            QVERIFY(maxObservedProgress > 0);
            QVERIFY(guiTicks >= 2);
            QVERIFY(QFile::exists(qmlModel.lastGeneratedImagePath()));
            QVERIFY(qmlModel.lastGeneratedSummary().contains(QStringLiteral("test-fixture")));

            // 3) Cancel active task via QML API
            qputenv("FAKE_SDCPP_SLEEP_MS", "500");
            const QString cancelId = qmlModel.submitAsyncGeneration(
                QStringLiteral("Cancel me"), QString(), QStringLiteral("anime"),
                QStringLiteral("anime-neon"), 512, 512, 10, 7.0, 43,
                model.modelId, QStringLiteral("sdcpp"), false, 5000);
            QVERIFY(!cancelId.isEmpty());
            QTest::qWait(30);
            QVERIFY(qmlModel.cancelActiveTask());
            QTRY_VERIFY_WITH_TIMEOUT(!qmlModel.busy(), 3000);
            QCOMPARE(qmlModel.activeTaskState(), QStringLiteral("Cancelled"));

            // 4) Timeout via QML API
            const QString timeoutId = qmlModel.submitAsyncGeneration(
                QStringLiteral("Timeout me"), QString(), QStringLiteral("anime"),
                QStringLiteral("anime-neon"), 512, 512, 10, 7.0, 44,
                model.modelId, QStringLiteral("sdcpp"), false, 50);
            QVERIFY(!timeoutId.isEmpty());
            QTRY_VERIFY_WITH_TIMEOUT(!qmlModel.busy(), 3000);
            QCOMPARE(qmlModel.activeTaskState(), QStringLiteral("TimedOut"));
            QVERIFY(!qmlModel.lastError().isEmpty());
        }

        // 5) Early ZepicaModel destruction while task is running -> zero UAF/crash
        {
            qputenv("FAKE_SDCPP_SLEEP_MS", "400");
            auto shortModel = std::make_unique<ZepicaModel>(dir.path());
            shortModel->modelManager().setModelsDir(dir.path());
            shortModel->modelManager().registerModel(model);
            shortModel->engine().registerSdCppBackend(dir.path(), QStringLiteral(FAKE_SDCPP_BIN_PATH), true, {model});
            auto sd = std::dynamic_pointer_cast<SdCppBackend>(
                shortModel->engine().backendRegistry().findBackend(QStringLiteral("sdcpp")));
            QEventLoop pl;
            sd->refreshProbeAsync([&](const SdCppProbeSnapshot &) { pl.quit(); }, &pl);
            QTimer::singleShot(3000, &pl, &QEventLoop::quit);
            pl.exec();

            shortModel->submitAsyncGeneration(
                QStringLiteral("Early destroy"), QString(), QStringLiteral("anime"),
                QStringLiteral("anime-neon"), 512, 512, 10, 7.0, 45,
                model.modelId, QStringLiteral("sdcpp"), false, 5000);
            QTest::qWait(25);
            shortModel->engine().asyncRunner().shutdown(40);
            shortModel.reset();
            QTRY_COMPARE_WITH_TIMEOUT(ZepicaWorkerReaper::instance().pendingCount(), 0, 3000);
        }

        qunsetenv("FAKE_SDCPP_MODE");
        qunsetenv("FAKE_SDCPP_SLEEP_MS");
    }

    void testRealInferenceEvidenceRegressions()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ModelCatalogEntry model = createVerifiedModel(dir);
        model.modelVersion = QStringLiteral("2.0");

        ZepicaEngine engine(dir.path());
        const HardwareProfile hw = LinuxHardwareProbe().detect();
        GenerationRequest req;
        req.prompt = QStringLiteral("evidence regression");
        req.mode = StyleMode::Anime;
        req.profileId = QStringLiteral("anime-neon");
        req.width = 512;
        req.height = 512;
        req.steps = 10;
        req.cfgScale = 7.0;
        req.seed = 77;
        req.modelId = model.modelId;

        QImage validImg(32, 32, QImage::Format_ARGB32);
        validImg.fill(QColor(10, 120, 220));
        QByteArray validPngBytes;
        {
            QBuffer buf(&validPngBytes);
            buf.open(QIODevice::WriteOnly);
            QVERIFY(validImg.save(&buf, "PNG"));
        }
        const QString validSha =
            QString::fromLatin1(QCryptographicHash::hash(validPngBytes, QCryptographicHash::Sha256).toHex());
        QCOMPARE(validSha.size(), 64);

        // 1) Verified binary + failed inference -> NOT real-model
        {
            qputenv("FAKE_SDCPP_MODE", "nonzero_exit");
            engine.registerSdCppBackend(dir.path(), QStringLiteral(FAKE_SDCPP_BIN_PATH), true, {model});
            auto sd = std::dynamic_pointer_cast<SdCppBackend>(
                engine.backendRegistry().findBackend(QStringLiteral("sdcpp")));
            QEventLoop pl;
            sd->refreshProbeAsync([&](const SdCppProbeSnapshot &) { pl.quit(); }, &pl);
            QTimer::singleShot(3000, &pl, &QEventLoop::quit);
            pl.exec();

            ZepicaTaskResult failRes;
            QEventLoop fl;
            QObject::connect(&engine.asyncRunner(), &ZepicaAsyncRunner::taskFinished, &fl,
                             [&](const ZepicaTaskResult &r) { failRes = r; fl.quit(); });
            const QString tid = engine.submitAsyncGeneration(
                req, model, hw, QStringLiteral("sdcpp"), PersistentDevicePreference{}, false, 5000);
            QVERIFY(!tid.isEmpty());
            QTimer::singleShot(5000, &fl, &QEventLoop::quit);
            fl.exec();
            QCOMPARE(failRes.finalState, ZepicaTaskState::Failed);
            QVERIFY(!failRes.isRealModelInference);
            qunsetenv("FAKE_SDCPP_MODE");
        }

        // Helper for synthetic plan
        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            req, model, engine.backendRegistry(), hw,
            QStringLiteral("sdcpp"), PersistentDevicePreference{}, false);
        QVERIFY(plan.isValid());

        // 2) Strict HTTP handshake + fixture output -> NOT real-model (outputKind == "test-fixture")
        {
            ZepicaTaskResult r;
            r.taskId = QStringLiteral("reg-http-fixture");
            r.finalState = ZepicaTaskState::Succeeded;
            r.isRealModelInference = false;
            r.isTestFixture = true;
            r.modelComponentsVerified = true;
            r.inferenceProcessSucceeded = true;
            r.pngArtifactValid = true;
            r.artifactSha256 = validSha;
            r.modelId = model.modelId;
            r.modelVersion = model.modelVersion;
            r.image = validImg;

            GenerationRecord rec;
            QVERIFY(engine.persistCompletedTaskResult(req, plan, r, rec));
            QCOMPARE(rec.outputKind, QStringLiteral("test-fixture"));
            QVERIFY(!rec.isLocalPreview);
        }

        // 3) Invalid PNG -> NOT real-model
        {
            ZepicaTaskResult r;
            r.taskId = QStringLiteral("reg-bad-png");
            r.finalState = ZepicaTaskState::Succeeded;
            r.isRealModelInference = true; // even if someone tries to spoof it
            r.isTestFixture = false;
            r.modelComponentsVerified = true;
            r.inferenceProcessSucceeded = true;
            r.pngArtifactValid = false; // invalid PNG
            r.artifactSha256 = validSha;
            r.modelId = model.modelId;
            r.modelVersion = model.modelVersion;
            r.image = validImg;

            GenerationRecord rec;
            QVERIFY(engine.persistCompletedTaskResult(req, plan, r, rec));
            QVERIFY(rec.outputKind != QStringLiteral("real-model"));
            QCOMPARE(rec.outputKind, QStringLiteral("unknown"));
        }

        // 4) Missing modelId -> NOT real-model
        {
            ZepicaTaskResult r;
            r.taskId = QStringLiteral("reg-no-model-id");
            r.finalState = ZepicaTaskState::Succeeded;
            r.isRealModelInference = true;
            r.isTestFixture = false;
            r.modelComponentsVerified = true;
            r.inferenceProcessSucceeded = true;
            r.pngArtifactValid = true;
            r.artifactSha256 = validSha;
            r.modelId = QString(); // missing
            r.modelVersion = model.modelVersion;
            r.image = validImg;

            GenerationRecord rec;
            QVERIFY(engine.persistCompletedTaskResult(req, plan, r, rec));
            QVERIFY(rec.outputKind != QStringLiteral("real-model"));
            QCOMPARE(rec.outputKind, QStringLiteral("unknown"));
        }

        // 5) SHA-256 mismatch / missing -> NOT real-model
        {
            ZepicaTaskResult r;
            r.taskId = QStringLiteral("reg-bad-sha");
            r.finalState = ZepicaTaskState::Succeeded;
            r.isRealModelInference = true;
            r.isTestFixture = false;
            r.modelComponentsVerified = true;
            r.inferenceProcessSucceeded = true;
            r.pngArtifactValid = true;
            r.artifactSha256 = QStringLiteral("short_invalid_sha"); // mismatch/invalid
            r.modelId = model.modelId;
            r.modelVersion = model.modelVersion;
            r.image = validImg;

            GenerationRecord rec;
            QVERIFY(engine.persistCompletedTaskResult(req, plan, r, rec));
            QVERIFY(rec.outputKind != QStringLiteral("real-model"));
            QCOMPARE(rec.outputKind, QStringLiteral("unknown"));
        }

        // 6 & 7) Verified real model + successful inference + valid PNG + disk SHA-256 match
        //        + plan modelId/Version match + local-verified -> real-model & persisted with metadata
        {
            ZepicaTaskResult r;
            r.taskId = QStringLiteral("reg-real-ok");
            r.finalState = ZepicaTaskState::Succeeded;
            r.isRealModelInference = true;
            r.isTestFixture = false;
            r.evidenceSource = QStringLiteral("local-verified");
            r.modelComponentsVerified = true;
            r.inferenceProcessSucceeded = true;
            r.pngArtifactValid = true;
            r.pngBytes = validPngBytes;
            r.artifactSha256 = validSha;
            r.modelId = model.modelId;
            r.modelVersion = model.modelVersion;
            r.image = validImg;

            GenerationRecord rec;
            QVERIFY(engine.persistCompletedTaskResult(req, plan, r, rec));
            QCOMPARE(rec.outputKind, QStringLiteral("real-model"));
            QCOMPARE(rec.evidenceSource, QStringLiteral("local-verified"));
            QVERIFY(!rec.isLocalPreview);
            QCOMPARE(rec.modelId, model.modelId);
            QCOMPARE(rec.modelVersion, model.modelVersion);
            QCOMPARE(rec.sha256, validSha);

            // Verify persistence round-trip from ZepicaStore
            QVector<GenerationRecord> history;
            QVERIFY(engine.store().loadHistory(history));
            QVERIFY(!history.isEmpty());
            QCOMPARE(history.first().id, QStringLiteral("reg-real-ok"));
            QCOMPARE(history.first().outputKind, QStringLiteral("real-model"));
            QCOMPARE(history.first().evidenceSource, QStringLiteral("local-verified"));
            QCOMPARE(history.first().modelId, model.modelId);
            QCOMPARE(history.first().modelVersion, model.modelVersion);
            QCOMPARE(history.first().sha256, validSha);
        }

        // 8) Planned modelId != result modelId -> NOT real-model
        {
            ZepicaTaskResult r;
            r.taskId = QStringLiteral("reg-plan-model-id-mismatch");
            r.finalState = ZepicaTaskState::Succeeded;
            r.isRealModelInference = true;
            r.isTestFixture = false;
            r.evidenceSource = QStringLiteral("local-verified");
            r.modelComponentsVerified = true;
            r.inferenceProcessSucceeded = true;
            r.pngArtifactValid = true;
            r.pngBytes = validPngBytes;
            r.artifactSha256 = validSha;
            r.modelId = QStringLiteral("different-model-id");
            r.modelVersion = model.modelVersion;
            r.image = validImg;

            GenerationRecord rec;
            QVERIFY(engine.persistCompletedTaskResult(req, plan, r, rec));
            QVERIFY(rec.outputKind != QStringLiteral("real-model"));
            QCOMPARE(rec.outputKind, QStringLiteral("unknown"));
        }

        // 9) Planned modelVersion != result modelVersion -> NOT real-model
        {
            ZepicaTaskResult r;
            r.taskId = QStringLiteral("reg-plan-model-ver-mismatch");
            r.finalState = ZepicaTaskState::Succeeded;
            r.isRealModelInference = true;
            r.isTestFixture = false;
            r.evidenceSource = QStringLiteral("local-verified");
            r.modelComponentsVerified = true;
            r.inferenceProcessSucceeded = true;
            r.pngArtifactValid = true;
            r.pngBytes = validPngBytes;
            r.artifactSha256 = validSha;
            r.modelId = model.modelId;
            r.modelVersion = QStringLiteral("9.9-wrong");
            r.image = validImg;

            GenerationRecord rec;
            QVERIFY(engine.persistCompletedTaskResult(req, plan, r, rec));
            QVERIFY(rec.outputKind != QStringLiteral("real-model"));
            QCOMPARE(rec.outputKind, QStringLiteral("unknown"));
        }

        // 10) modelComponentsVerified == false -> NOT real-model
        {
            ZepicaTaskResult r;
            r.taskId = QStringLiteral("reg-components-unverified");
            r.finalState = ZepicaTaskState::Succeeded;
            r.isRealModelInference = true;
            r.isTestFixture = false;
            r.evidenceSource = QStringLiteral("local-verified");
            r.modelComponentsVerified = false;
            r.inferenceProcessSucceeded = true;
            r.pngArtifactValid = true;
            r.pngBytes = validPngBytes;
            r.artifactSha256 = validSha;
            r.modelId = model.modelId;
            r.modelVersion = model.modelVersion;
            r.image = validImg;

            GenerationRecord rec;
            QVERIFY(engine.persistCompletedTaskResult(req, plan, r, rec));
            QVERIFY(rec.outputKind != QStringLiteral("real-model"));
            QCOMPARE(rec.outputKind, QStringLiteral("unknown"));
        }

        // 11) Saved PNG disk SHA-256 != backend artifactSha256 -> NOT real-model
        {
            ZepicaTaskResult r;
            r.taskId = QStringLiteral("reg-disk-sha-mismatch");
            r.finalState = ZepicaTaskState::Succeeded;
            r.isRealModelInference = true;
            r.isTestFixture = false;
            r.evidenceSource = QStringLiteral("local-verified");
            r.modelComponentsVerified = true;
            r.inferenceProcessSucceeded = true;
            r.pngArtifactValid = true;
            r.pngBytes = validPngBytes;
            r.artifactSha256 = QString(64, QLatin1Char('f')); // valid 64-hex length, but does NOT match disk PNG
            r.modelId = model.modelId;
            r.modelVersion = model.modelVersion;
            r.image = validImg;

            GenerationRecord rec;
            QVERIFY(engine.persistCompletedTaskResult(req, plan, r, rec));
            QVERIFY(rec.outputKind != QStringLiteral("real-model"));
            QCOMPARE(rec.outputKind, QStringLiteral("unknown"));
        }

        // 12) HTTP worker self-attested result -> separated as remote-self-attested, NEVER local real-model
        {
            ZepicaTaskResult r;
            r.taskId = QStringLiteral("reg-http-self-attested");
            r.finalState = ZepicaTaskState::Succeeded;
            r.isRealModelInference = true; // even if spoofed, evidenceSource != local-verified
            r.isTestFixture = false;
            r.evidenceSource = QStringLiteral("remote-self-attested");
            r.modelComponentsVerified = true;
            r.inferenceProcessSucceeded = true;
            r.pngArtifactValid = true;
            r.pngBytes = validPngBytes;
            r.artifactSha256 = validSha;
            r.modelId = model.modelId;
            r.modelVersion = model.modelVersion;
            r.image = validImg;

            GenerationRecord rec;
            QVERIFY(engine.persistCompletedTaskResult(req, plan, r, rec));
            QVERIFY(rec.outputKind != QStringLiteral("real-model"));
            QCOMPARE(rec.outputKind, QStringLiteral("remote-self-attested"));
            QCOMPARE(rec.evidenceSource, QStringLiteral("remote-self-attested"));
        }
    }
};

QTEST_MAIN(ZepicaE2eAcceptanceTest)
#include "ZepicaE2eAcceptanceTest.moc"
