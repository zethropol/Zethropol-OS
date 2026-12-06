#include "HttpWorkerBackend.h"
#include "ZepicaAsyncRunner.h"
#include "ZepicaBackendRegistry.h"
#include "ZepicaEngine.h"
#include "ZepicaResourcePlanner.h"

#include <QBuffer>
#include <QEventLoop>
#include <QHostAddress>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QtTest>

#include <atomic>
#include <functional>

using namespace zethropol::zepica;

namespace {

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

QByteArray makeHttpResponse(int statusCode,
                            const QByteArray &statusText,
                            const QByteArray &contentType,
                            const QByteArray &body)
{
    QByteArray resp;
    resp += "HTTP/1.1 " + QByteArray::number(statusCode) + " " + statusText + "\r\n";
    resp += "Content-Type: " + contentType + "\r\n";
    resp += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    resp += "Connection: close\r\n\r\n";
    resp += body;
    return resp;
}

QJsonObject makeValidCapabilitiesObject(bool supportsCancel = true, int activeTasks = 0, int maxConcurrent = 2)
{
    QJsonObject gpu{
        {QStringLiteral("name"), QStringLiteral("Remote RTX Test GPU")},
        {QStringLiteral("vendor"), QStringLiteral("NVIDIA")},
        {QStringLiteral("totalVramMb"), 16384},
        {QStringLiteral("availableVramMb"), 14000},
        {QStringLiteral("stableDeviceId"), QStringLiteral("remote:gpu-0")}
    };
    return QJsonObject{
        {QStringLiteral("workerId"), QStringLiteral("test-http-worker-1")},
        {QStringLiteral("version"), QStringLiteral("1.2.0")},
        {QStringLiteral("health"), QStringLiteral("ok")},
        {QStringLiteral("supportedBackends"), QJsonArray{QStringLiteral("http-worker")}},
        {QStringLiteral("supportedFormats"), QJsonArray{QStringLiteral("safetensors"), QStringLiteral("gguf")}},
        {QStringLiteral("supportedTaskTypes"), QJsonArray{QStringLiteral("txt2img")}},
        {QStringLiteral("modelIds"), QJsonArray{QStringLiteral("test-sdxl")}},
        {QStringLiteral("cpuCores"), 8},
        {QStringLiteral("totalRamMb"), 32768},
        {QStringLiteral("availableRamMb"), 20000},
        {QStringLiteral("activeTasks"), activeTasks},
        {QStringLiteral("maxConcurrentTasks"), maxConcurrent},
        {QStringLiteral("supportsCancel"), supportsCancel},
        {QStringLiteral("supportsProgress"), false},
        {QStringLiteral("gpus"), QJsonArray{gpu}}
    };
}

QByteArray makeValidCapabilitiesJson(bool supportsCancel = true, int activeTasks = 0, int maxConcurrent = 2)
{
    return QJsonDocument(makeValidCapabilitiesObject(supportsCancel, activeTasks, maxConcurrent))
        .toJson(QJsonDocument::Compact);
}

bool waitRefreshAsync(HttpWorkerBackend &backend, HttpWorkerCapabilitiesSnapshot *outSnap = nullptr, int timeoutMs = 3000)
{
    QEventLoop loop;
    QTimer guard;
    guard.setSingleShot(true);
    bool done = false;
    HttpWorkerCapabilitiesSnapshot captured;

    backend.refreshCapabilitiesAsync([&](const HttpWorkerCapabilitiesSnapshot &snap) {
        captured = snap;
        done = true;
        loop.quit();
    }, &loop);

    QObject::connect(&guard, &QTimer::timeout, &loop, &QEventLoop::quit);
    guard.start(timeoutMs);
    loop.exec();
    if (outSnap) {
        *outSnap = captured;
    }
    return done;
}

class LocalHttpTestServer : public QObject {
    Q_OBJECT

public:
    struct ResponseSpec {
        int statusCode = 200;
        QByteArray statusText = "OK";
        QByteArray contentType = "application/octet-stream";
        QByteArray body;
        int delayMs = 0;
        bool holdUntilReleased = false;
    };

    std::function<ResponseSpec(const QByteArray &method, const QByteArray &path, const QByteArray &body)> handler;
    std::atomic<int> generateRequestCount{0};
    std::atomic<int> capabilitiesRequestCount{0};

    int heldCount() const { return m_heldResponses.size(); }

    void releaseNextHeld()
    {
        if (!m_heldResponses.isEmpty()) {
            auto fn = m_heldResponses.takeFirst();
            fn();
        }
    }

    void releaseAllHeld()
    {
        while (!m_heldResponses.isEmpty()) {
            releaseNextHeld();
        }
    }

    bool start()
    {
        connect(&m_server, &QTcpServer::newConnection, this, &LocalHttpTestServer::onNewConnection);
        return m_server.listen(QHostAddress::LocalHost, 0);
    }

    QString generateUrl() const
    {
        return QStringLiteral("http://127.0.0.1:%1/v1/generate").arg(m_server.serverPort());
    }

private slots:
    void onNewConnection()
    {
        while (QTcpSocket *sock = m_server.nextPendingConnection()) {
            auto buffer = std::make_shared<QByteArray>();
            auto handled = std::make_shared<bool>(false);
            connect(sock, &QTcpSocket::readyRead, this, [this, sock, buffer, handled]() {
                if (*handled) {
                    return;
                }
                buffer->append(sock->readAll());
                const int headerEnd = buffer->indexOf("\r\n\r\n");
                if (headerEnd < 0) {
                    return;
                }
                const QByteArray headerPart = buffer->left(headerEnd);
                int contentLength = 0;
                const QList<QByteArray> lines = headerPart.split('\n');
                for (const QByteArray &line : lines) {
                    if (line.toLower().startsWith("content-length:")) {
                        contentLength = line.mid(15).trimmed().toInt();
                    }
                }
                const int totalNeeded = headerEnd + 4 + contentLength;
                if (buffer->size() < totalNeeded) {
                    return;
                }
                *handled = true;

                const QList<QByteArray> reqLine = lines.value(0).trimmed().split(' ');
                const QByteArray method = reqLine.value(0);
                const QByteArray path = reqLine.value(1);
                const QByteArray reqBody = buffer->mid(headerEnd + 4, contentLength);
                if (path == "/v1/generate") {
                    generateRequestCount.fetch_add(1);
                } else if (path == "/v1/capabilities") {
                    capabilitiesRequestCount.fetch_add(1);
                }

                ResponseSpec spec;
                if (handler) {
                    spec = handler(method, path, reqBody);
                }
                const QByteArray wire = makeHttpResponse(spec.statusCode, spec.statusText, spec.contentType, spec.body);

                QPointer<QTcpSocket> safeSock(sock);
                auto sendNow = [safeSock, wire]() {
                    if (!safeSock) {
                        return;
                    }
                    if (safeSock->state() == QAbstractSocket::ConnectedState) {
                        safeSock->write(wire);
                        safeSock->flush();
                        safeSock->disconnectFromHost();
                    }
                    safeSock->deleteLater();
                };

                if (spec.holdUntilReleased) {
                    m_heldResponses.push_back(sendNow);
                } else if (spec.delayMs > 0) {
                    QTimer::singleShot(spec.delayMs, sock, sendNow);
                } else {
                    sendNow();
                }
            });
            connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
        }
    }

private:
    QTcpServer m_server;
    QList<std::function<void()>> m_heldResponses;
};

GenerationRequest makeReq()
{
    GenerationRequest req;
    req.prompt = QStringLiteral("Neon harbor skyline");
    req.width = 512;
    req.height = 512;
    req.steps = 20;
    return req;
}

ModelCatalogEntry makeModel()
{
    ModelCatalogEntry m;
    m.modelId = QStringLiteral("test-sdxl");
    m.modelFamily = QStringLiteral("sdxl");
    m.supportedTaskTypes = {QStringLiteral("txt2img")};
    m.expectedFiles = {QStringLiteral("model.safetensors")};
    return m;
}

HardwareProfile makeLocalHw()
{
    HardwareProfile hw;
    hw.memory.totalRamMb = 16384;
    hw.memory.availableRamMb = 12000;
    return hw;
}

} // namespace

class HttpWorkerBackendTest : public QObject {
    Q_OBJECT

private slots:
    // Scenario 1: Worker declares supportsCancel=true, adapter MUST report supportsCancel=false
    void testAdapterNeverClaimsRemoteCancelWithoutProtocol()
    {
        LocalHttpTestServer server;
        QVERIFY(server.start());
        server.handler = [](const QByteArray &, const QByteArray &, const QByteArray &) {
            return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", makeValidCapabilitiesJson(true), 0};
        };

        HttpWorkerBackend backend(server.generateUrl(), 5000, true);
        HttpWorkerCapabilitiesSnapshot snap;
        QVERIFY(waitRefreshAsync(backend, &snap));
        QVERIFY(snap.workerDeclaredCancel);
        QVERIFY(!backend.capabilities().supportsCancel);
    }

    // Scenarios 2, 3, 4: Client abort / timeout marks remote capacity Unverified, blocks new tasks,
    // and re-verification via fresh capability handshake restores Verified capacity.
    void testAbortAndTimeoutMarkRemoteCapacityUnverifiedUntilReverified()
    {
        LocalHttpTestServer server;
        QVERIFY(server.start());
        const QByteArray png = makeValidPngBytes();
        std::atomic<int> generateDelayMs{400};
        server.handler = [png, &generateDelayMs](const QByteArray &, const QByteArray &path, const QByteArray &) {
            if (path == "/v1/capabilities") {
                return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", makeValidCapabilitiesJson(true, 0, 2), 0};
            }
            return LocalHttpTestServer::ResponseSpec{200, "OK", "image/png", png, generateDelayMs.load()};
        };

        auto backend = std::make_shared<HttpWorkerBackend>(server.generateUrl(), 5000, true);
        QVERIFY(waitRefreshAsync(*backend));
        QCOMPARE(backend->remoteCapacityState(), RemoteCapacityState::Verified);

        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);
        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), makeModel(), reg, makeLocalHw(), QStringLiteral("http-worker"));
        QVERIFY(plan.isValid());

        // 1) Client abort (direct cancel flag) -> remote capacity becomes Unverified
        std::atomic_bool cancelFlag{false};
        QTimer::singleShot(30, this, [&]() { cancelFlag.store(true); });
        const BackendExecutionResult abortedRes = backend->executePlan(plan, makeReq(), cancelFlag, nullptr);
        QVERIFY(abortedRes.cancelled);
        QCOMPARE(backend->remoteCapacityState(), RemoteCapacityState::Unverified);
        QCOMPARE(backend->probe().state, CapabilityState::Unknown);

        // New submission to same worker MUST be blocked while Unverified
        std::atomic_bool noCancel{false};
        const BackendExecutionResult blockedRes = backend->executePlan(plan, makeReq(), noCancel, nullptr);
        QVERIFY(!blockedRes.success);
        QVERIFY(blockedRes.errorMessage.contains(QStringLiteral("doğrulanmadan")));

        // 2) Re-verify via fresh capability handshake -> capacity restored to Verified
        QVERIFY(waitRefreshAsync(*backend));
        QCOMPARE(backend->remoteCapacityState(), RemoteCapacityState::Verified);
        QCOMPARE(backend->probe().state, CapabilityState::Available);

        // 3) Timeout -> remote capacity becomes Unverified again
        auto shortTimeoutBackend = std::make_shared<HttpWorkerBackend>(server.generateUrl(), 200, true);
        QVERIFY(waitRefreshAsync(*shortTimeoutBackend));
        const BackendExecutionResult timedOutRes = shortTimeoutBackend->executePlan(plan, makeReq(), noCancel, nullptr);
        QVERIFY(!timedOutRes.success);
        QCOMPARE(shortTimeoutBackend->remoteCapacityState(), RemoteCapacityState::Unverified);
        QCOMPARE(shortTimeoutBackend->probe().state, CapabilityState::Unknown);

        // Re-verify and run fast PNG request -> succeeds
        generateDelayMs.store(0);
        QVERIFY(waitRefreshAsync(*shortTimeoutBackend));
        QCOMPARE(shortTimeoutBackend->remoteCapacityState(), RemoteCapacityState::Verified);
        const BackendExecutionResult okRes = shortTimeoutBackend->executePlan(plan, makeReq(), noCancel, nullptr);
        QVERIFY(okRes.success);
        QVERIFY(!okRes.image.isNull());
    }

    // Scenarios 5..13: Strict mode rejects every missing required field, empty lists, wrong types, and missing hardware
    void testStrictModeRejectsMissingFieldsEmptyListsAndWrongTypes()
    {
        const QStringList requiredFields = {
            QStringLiteral("workerId"),
            QStringLiteral("version"),
            QStringLiteral("health"),
            QStringLiteral("supportedBackends"),
            QStringLiteral("supportedFormats"),
            QStringLiteral("supportedTaskTypes"),
            QStringLiteral("modelIds")
        };

        for (const QString &field : requiredFields) {
            QJsonObject obj = makeValidCapabilitiesObject();
            obj.remove(field);
            const HttpWorkerCapabilitiesSnapshot snap = HttpWorkerBackend::parseCapabilitiesJson(
                QJsonDocument(obj).toJson(QJsonDocument::Compact), 200);
            QVERIFY2(!snap.strictValid, qPrintable(QStringLiteral("Expected strictValid=false when missing %1").arg(field)));
            QVERIFY(!snap.schemaErrors.isEmpty());
        }

        // Empty capability lists rejected in strict mode
        for (const QString &listField : {QStringLiteral("supportedBackends"), QStringLiteral("supportedFormats"),
                                         QStringLiteral("supportedTaskTypes"), QStringLiteral("modelIds")}) {
            QJsonObject obj = makeValidCapabilitiesObject();
            obj.insert(listField, QJsonArray{});
            const HttpWorkerCapabilitiesSnapshot snap = HttpWorkerBackend::parseCapabilitiesJson(
                QJsonDocument(obj).toJson(QJsonDocument::Compact), 200);
            QVERIFY2(!snap.strictValid, qPrintable(QStringLiteral("Expected strictValid=false for empty %1").arg(listField)));
        }

        // Wrong-typed fields rejected in strict mode
        {
            QJsonObject obj = makeValidCapabilitiesObject();
            obj.insert(QStringLiteral("cpuCores"), QStringLiteral("eight"));
            const HttpWorkerCapabilitiesSnapshot snap = HttpWorkerBackend::parseCapabilitiesJson(
                QJsonDocument(obj).toJson(QJsonDocument::Compact), 200);
            QVERIFY(!snap.strictValid);
        }
        {
            QJsonObject obj = makeValidCapabilitiesObject();
            obj.insert(QStringLiteral("modelIds"), QStringLiteral("test-sdxl")); // string instead of array
            const HttpWorkerCapabilitiesSnapshot snap = HttpWorkerBackend::parseCapabilitiesJson(
                QJsonDocument(obj).toJson(QJsonDocument::Compact), 200);
            QVERIFY(!snap.strictValid);
        }

        // Missing hardware fields in strict mode -> hardwareKnown=false -> probe() returns Unknown
        LocalHttpTestServer server;
        QVERIFY(server.start());
        QJsonObject noHwObj = makeValidCapabilitiesObject();
        noHwObj.remove(QStringLiteral("gpus"));
        noHwObj.remove(QStringLiteral("cpuCores"));
        noHwObj.remove(QStringLiteral("totalRamMb"));
        noHwObj.remove(QStringLiteral("availableRamMb"));
        const QByteArray noHwBytes = QJsonDocument(noHwObj).toJson(QJsonDocument::Compact);
        server.handler = [noHwBytes](const QByteArray &, const QByteArray &, const QByteArray &) {
            return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", noHwBytes, 0};
        };

        HttpWorkerBackend strictBackend(server.generateUrl(), 5000, true);
        HttpWorkerCapabilitiesSnapshot snap;
        QVERIFY(waitRefreshAsync(strictBackend, &snap));
        QVERIFY(!snap.hardwareKnown);
        QCOMPARE(strictBackend.probe().state, CapabilityState::Unknown);
        QVERIFY(strictBackend.discoverDevices().isEmpty());
    }

    // Scenario 14: Legacy worker without handshake (404/405/501) must NOT treat unverified model as compatible
    void testNonStrictLegacyWorkerPreserved()
    {
        for (const int legacyStatus : {404, 405, 501}) {
            LocalHttpTestServer server;
            QVERIFY(server.start());
            server.handler = [legacyStatus](const QByteArray &, const QByteArray &path, const QByteArray &) {
                if (path == "/v1/capabilities") {
                    return LocalHttpTestServer::ResponseSpec{legacyStatus, "Unsupported", "text/plain", "unsupported", 0};
                }
                return LocalHttpTestServer::ResponseSpec{200, "OK", "image/png", makeValidPngBytes(), 0};
            };

            auto nonStrictBackend = std::make_shared<HttpWorkerBackend>(server.generateUrl(), 5000, false);
            QVERIFY(waitRefreshAsync(*nonStrictBackend));
            QCOMPARE(nonStrictBackend->probe().state, CapabilityState::Available);
            QVERIFY(!nonStrictBackend->capabilities().supportsGpu);
            QVERIFY(!nonStrictBackend->capabilities().supportsProgress);
            QVERIFY(!nonStrictBackend->capabilities().supportsCancel);

            ZepicaBackendRegistry reg;
            reg.registerBackend(nonStrictBackend);
            const GenerationExecutionPlan nonStrictPlan = ZepicaResourcePlanner::buildExecutionPlan(
                makeReq(), makeModel(), reg, makeLocalHw(), QStringLiteral("http-worker"), {}, true);
            QVERIFY(!nonStrictPlan.isValid());
            QVERIFY(nonStrictPlan.errorMessage().contains(QStringLiteral("CapabilitiesUnverified")));

            // Strict mode must also reject with explicit strict-mode error
            auto strictBackend = std::make_shared<HttpWorkerBackend>(server.generateUrl(), 5000, true);
            QVERIFY(waitRefreshAsync(*strictBackend));
            ZepicaBackendRegistry strictReg;
            strictReg.registerBackend(strictBackend);
            const GenerationExecutionPlan strictPlan = ZepicaResourcePlanner::buildExecutionPlan(
                makeReq(), makeModel(), strictReg, makeLocalHw(), QStringLiteral("http-worker"), {}, true);
            QVERIFY(!strictPlan.isValid());
            QVERIFY(strictPlan.errorMessage().contains(QStringLiteral("Strict mode")));
        }
    }

    // Scenario 14b: Synchronous ZepicaEngine::generate() via HTTP worker must classify as remote-self-attested (never real-model)
    void testSyncGenerateHttpWorkerRemoteSelfAttested()
    {
        LocalHttpTestServer server;
        QVERIFY(server.start());
        const QByteArray png = makeValidPngBytes();
        server.handler = [png](const QByteArray &, const QByteArray &, const QByteArray &) {
            return LocalHttpTestServer::ResponseSpec{200, "OK", "image/png", png, 0};
        };

        QTemporaryDir storeDir;
        QVERIFY(storeDir.isValid());
        ZepicaEngine engine(storeDir.path());
        ZepicaConfig cfg;
        cfg.strictMode = true;
        cfg.workerEndpoint = server.generateUrl();
        cfg.workerTimeoutMs = 5000;
        engine.setConfig(cfg);

        GenerationRequest req = makeReq();
        req.strictMode = true;

        GenerationRecord rec;
        QString err;
        QVERIFY2(engine.generate(req, rec, &err), qPrintable(err));
        QCOMPARE(rec.status, QStringLiteral("completed"));
        QCOMPARE(rec.outputKind, QStringLiteral("remote-self-attested"));
        QCOMPARE(rec.evidenceSource, QStringLiteral("remote-self-attested"));
        QVERIFY(rec.outputKind != QStringLiteral("real-model"));
        QCOMPARE(rec.isLocalPreview, false);
        QVERIFY(QFile::exists(rec.imagePath));
        QVERIFY(QFile::exists(rec.metadataPath));

        QVector<GenerationRecord> history;
        QVERIFY(engine.store().loadHistory(history));
        QCOMPARE(history.size(), 1);
        QCOMPARE(history.first().outputKind, QStringLiteral("remote-self-attested"));
        QCOMPARE(history.first().evidenceSource, QStringLiteral("remote-self-attested"));

        // Strict mode failure on HTTP 500 -> must NOT produce real-model, image, metadata, or history entry
        server.handler = [](const QByteArray &, const QByteArray &, const QByteArray &) {
            return LocalHttpTestServer::ResponseSpec{500, "Internal Server Error", "text/plain", "worker error", 0};
        };
        GenerationRecord failRec;
        QString failErr;
        QVERIFY(!engine.generate(req, failRec, &failErr));
        QCOMPARE(failRec.status, QStringLiteral("failed"));
        QVERIFY(failRec.outputKind != QStringLiteral("real-model"));
        QCOMPARE(failRec.outputKind, QStringLiteral("unknown"));
        QCOMPARE(failRec.evidenceSource, QStringLiteral("unknown"));
        QVERIFY(!QFile::exists(failRec.imagePath));
        QVERIFY(!QFile::exists(failRec.metadataPath));
        QVector<GenerationRecord> historyAfterFail;
        QVERIFY(engine.store().loadHistory(historyAfterFail));
        QCOMPARE(historyAfterFail.size(), 1);
    }

    // Scenario 15: Model / task / format not in supported lists -> planner rejects
    void testUnsupportedModelTaskOrFormatRejected()
    {
        LocalHttpTestServer server;
        QVERIFY(server.start());
        server.handler = [](const QByteArray &, const QByteArray &, const QByteArray &) {
            return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", makeValidCapabilitiesJson(), 0};
        };

        auto backend = std::make_shared<HttpWorkerBackend>(server.generateUrl(), 5000, true);
        QVERIFY(waitRefreshAsync(*backend));
        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);

        // Wrong modelId
        ModelCatalogEntry wrongModel = makeModel();
        wrongModel.modelId = QStringLiteral("unsupported-flux");
        QVERIFY(!ZepicaResourcePlanner::buildExecutionPlan(
                     makeReq(), wrongModel, reg, makeLocalHw(), QStringLiteral("http-worker")).isValid());

        // Wrong task type
        ModelCatalogEntry wrongTask = makeModel();
        wrongTask.supportedTaskTypes = {QStringLiteral("inpaint")};
        QVERIFY(!ZepicaResourcePlanner::buildExecutionPlan(
                     makeReq(), wrongTask, reg, makeLocalHw(), QStringLiteral("http-worker")).isValid());

        // Wrong format
        ModelCatalogEntry wrongFmt = makeModel();
        wrongFmt.expectedFiles = {QStringLiteral("weights.onnx")};
        QVERIFY(!ZepicaResourcePlanner::buildExecutionPlan(
                     makeReq(), wrongFmt, reg, makeLocalHw(), QStringLiteral("http-worker")).isValid());
    }

    // Scenario 16: First handshake does NOT block GUI thread; probe() before completion is CapabilitiesPending
    void testFirstHandshakeDoesNotBlockGuiThread()
    {
        LocalHttpTestServer server;
        QVERIFY(server.start());
        server.handler = [](const QByteArray &, const QByteArray &, const QByteArray &) {
            return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", makeValidCapabilitiesJson(), 100};
        };

        HttpWorkerBackend backend(server.generateUrl(), 5000, true);

        // Before handshake: probe() MUST NOT block and MUST return CapabilitiesPending/Unknown
        const BackendProbeResult pendingProbe = backend.probe();
        QCOMPARE(pendingProbe.state, CapabilityState::Unknown);
        QVERIFY(pendingProbe.detail.contains(QStringLiteral("CapabilitiesPending")));

        int guiTicks = 0;
        QTimer guiTicker;
        connect(&guiTicker, &QTimer::timeout, this, [&]() { guiTicks += 1; });
        guiTicker.start(10);

        HttpWorkerCapabilitiesSnapshot snap;
        QVERIFY(waitRefreshAsync(backend, &snap));
        guiTicker.stop();

        QVERIFY(snap.strictValid);
        QVERIFY(guiTicks >= 3); // GUI event loop ticked freely during 100ms handshake
        QCOMPARE(backend.probe().state, CapabilityState::Available);
    }

    // Scenario 17: Two concurrent consumers trigger only ONE HTTP GET /v1/capabilities
    void testConcurrentConsumersSingleFlightDeduplication()
    {
        LocalHttpTestServer server;
        QVERIFY(server.start());
        server.handler = [](const QByteArray &, const QByteArray &, const QByteArray &) {
            return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", makeValidCapabilitiesJson(), 80};
        };

        HttpWorkerBackend backend(server.generateUrl(), 5000, true);
        int callbacksReceived = 0;
        QEventLoop loop;
        QTimer guard;
        guard.setSingleShot(true);
        connect(&guard, &QTimer::timeout, &loop, &QEventLoop::quit);
        guard.start(3000);

        auto onDone = [&](const HttpWorkerCapabilitiesSnapshot &snap) {
            QVERIFY(snap.strictValid);
            callbacksReceived += 1;
            if (callbacksReceived == 2) {
                loop.quit();
            }
        };

        backend.refreshCapabilitiesAsync(onDone, &loop);
        backend.refreshCapabilitiesAsync(onDone, &loop);
        loop.exec();

        QCOMPARE(callbacksReceived, 2);
        QCOMPARE(server.capabilitiesRequestCount.load(), 1); // Strictly ONE network request
    }

    // Scenario 18: Timeout and connection error delivered to all waiting consumers
    void testHandshakeErrorDeliveredToAllWaiters()
    {
        QTcpServer temp;
        QVERIFY(temp.listen(QHostAddress::LocalHost, 0));
        const quint16 closedPort = temp.serverPort();
        temp.close();

        HttpWorkerBackend backend(QStringLiteral("http://127.0.0.1:%1/v1/generate").arg(closedPort), 500, true);
        int errorsReceived = 0;
        QEventLoop loop;
        QTimer guard;
        guard.setSingleShot(true);
        connect(&guard, &QTimer::timeout, &loop, &QEventLoop::quit);
        guard.start(3000);

        auto onDone = [&](const HttpWorkerCapabilitiesSnapshot &snap) {
            QVERIFY(!snap.handshakeAvailable);
            QVERIFY(!snap.errorDetail.isEmpty());
            errorsReceived += 1;
            if (errorsReceived == 2) {
                loop.quit();
            }
        };

        backend.refreshCapabilitiesAsync(onDone, &loop, 400);
        backend.refreshCapabilitiesAsync(onDone, &loop, 400);
        loop.exec();

        QCOMPARE(errorsReceived, 2);
    }

    // Scenario 19: TTL expiry reports CapabilitiesExpired without blocking GUI, refreshed asynchronously
    void testTtlExpiryAndAsyncRefresh()
    {
        LocalHttpTestServer server;
        QVERIFY(server.start());
        server.handler = [](const QByteArray &, const QByteArray &, const QByteArray &) {
            return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", makeValidCapabilitiesJson(), 0};
        };

        HttpWorkerBackend backend(server.generateUrl(), 5000, true, QString(), 40); // 40ms TTL
        QVERIFY(waitRefreshAsync(backend));
        QCOMPARE(backend.probe().state, CapabilityState::Available);
        QCOMPARE(server.capabilitiesRequestCount.load(), 1);

        QTest::qWait(60);
        QVERIFY(backend.isCapabilitiesExpired());
        // probe() MUST NOT do synchronous network I/O on expiry
        QCOMPARE(backend.probe().state, CapabilityState::Unknown);
        QVERIFY(backend.probe().detail.contains(QStringLiteral("CapabilitiesExpired")));
        QCOMPARE(server.capabilitiesRequestCount.load(), 1);

        // Async refresh updates snapshot
        QVERIFY(waitRefreshAsync(backend));
        QCOMPARE(backend.probe().state, CapabilityState::Available);
        QCOMPARE(server.capabilitiesRequestCount.load(), 2);
    }

    // Scenario 20: Endpoint change via setConfig() never reuses old snapshot
    void testEndpointChangeNeverReusesOldSnapshot()
    {
        LocalHttpTestServer server1;
        LocalHttpTestServer server2;
        QVERIFY(server1.start());
        QVERIFY(server2.start());

        server1.handler = [](const QByteArray &, const QByteArray &, const QByteArray &) {
            QJsonObject obj = makeValidCapabilitiesObject();
            obj.insert(QStringLiteral("workerId"), QStringLiteral("worker-A"));
            return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", QJsonDocument(obj).toJson(), 0};
        };
        server2.handler = [](const QByteArray &, const QByteArray &, const QByteArray &) {
            QJsonObject obj = makeValidCapabilitiesObject();
            obj.insert(QStringLiteral("workerId"), QStringLiteral("worker-B"));
            return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", QJsonDocument(obj).toJson(), 0};
        };

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        ZepicaEngine engine(tempDir.path());

        ZepicaConfig cfg = defaultZepicaConfig();
        cfg.workerEndpoint = server1.generateUrl();
        cfg.strictMode = true;
        engine.setConfig(cfg);

        auto b1 = std::dynamic_pointer_cast<HttpWorkerBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("http-worker")));
        QVERIFY(b1 != nullptr);
        QVERIFY(waitRefreshAsync(*b1));
        QCOMPARE(b1->cachedCapabilities().workerId, QStringLiteral("worker-A"));

        // Switch endpoint -> must be a fresh backend with unprobed snapshot (never worker-A)
        cfg.workerEndpoint = server2.generateUrl();
        engine.setConfig(cfg);
        auto b2 = std::dynamic_pointer_cast<HttpWorkerBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("http-worker")));
        QVERIFY(b2 != nullptr);
        QVERIFY(b2.get() != b1.get());
        QVERIFY(!b2->cachedCapabilities().probed);
        QCOMPARE(b2->endpointUrl(), server2.generateUrl());

        QVERIFY(waitRefreshAsync(*b2));
        QCOMPARE(b2->cachedCapabilities().workerId, QStringLiteral("worker-B"));
    }

    // Core protocol compatibility: PNG, JSON/base64, HTTP 500, Corrupt PNG
    void testCoreHttpProtocolResponses()
    {
        LocalHttpTestServer server;
        QVERIFY(server.start());
        const QByteArray png = makeValidPngBytes();
        const QByteArray jsonB64 = QJsonDocument(QJsonObject{
            {QStringLiteral("image_base64"), QString::fromLatin1(png.toBase64())}
        }).toJson(QJsonDocument::Compact);

        std::atomic<int> mode{0}; // 0=PNG, 1=JSON/b64, 2=HTTP500, 3=CorruptPNG
        server.handler = [&](const QByteArray &, const QByteArray &path, const QByteArray &) {
            if (path == "/v1/capabilities") {
                return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", makeValidCapabilitiesJson(), 0};
            }
            const int m = mode.load();
            if (m == 0) return LocalHttpTestServer::ResponseSpec{200, "OK", "image/png", png, 0};
            if (m == 1) return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", jsonB64, 0};
            if (m == 2) return LocalHttpTestServer::ResponseSpec{500, "Error", "text/plain", "boom", 0};
            return LocalHttpTestServer::ResponseSpec{200, "OK", "image/png", "\x89PNG\r\n\x1a\nBAD", 0};
        };

        auto backend = std::make_shared<HttpWorkerBackend>(server.generateUrl(), 5000, true);
        QVERIFY(waitRefreshAsync(*backend));
        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);
        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), makeModel(), reg, makeLocalHw(), QStringLiteral("http-worker"));
        QVERIFY(plan.isValid());

        ZepicaAsyncRunner runner(&reg);
        ZepicaTaskResult r;

        mode.store(0);
        QVERIFY(runner.waitForTask(runner.submitTask(plan, makeReq(), 5000), r, 5000));
        QCOMPARE(r.finalState, ZepicaTaskState::Succeeded);
        QVERIFY(!r.image.isNull());

        mode.store(1);
        QVERIFY(runner.waitForTask(runner.submitTask(plan, makeReq(), 5000), r, 5000));
        QCOMPARE(r.finalState, ZepicaTaskState::Succeeded);
        QVERIFY(!r.image.isNull());

        mode.store(2);
        QVERIFY(runner.waitForTask(runner.submitTask(plan, makeReq(), 5000), r, 5000));
        QCOMPARE(r.finalState, ZepicaTaskState::Failed);
        QVERIFY(r.errorMessage.contains(QStringLiteral("500")));

        mode.store(3);
        QVERIFY(runner.waitForTask(runner.submitTask(plan, makeReq(), 5000), r, 5000));
        QCOMPARE(r.finalState, ZepicaTaskState::Failed);
        QVERIFY(r.errorMessage.contains(QStringLiteral("görsel")));
    }

    // RC-1 (Tests 1, 2, 3, 4, 9): Deterministic held-response epoch tests
    // - Refresh starts (epoch 1), then abort/timeout bumps epoch to 2 (Unverified)
    // - Stale epoch-1 response arrives -> MUST NOT overwrite snapshot or flip Unverified to Verified
    // - New epoch-2 refresh starts and completes -> ONLY epoch-2 updates snapshot and restores Verified
    void testEpochGuardBlocksStaleRefreshAfterAbortAndTimeout()
    {
        LocalHttpTestServer server;
        QVERIFY(server.start());
        std::atomic<int> capCall{0};
        server.handler = [&](const QByteArray &, const QByteArray &path, const QByteArray &) {
            if (path == "/v1/capabilities") {
                const int n = capCall.fetch_add(1);
                QJsonObject obj = makeValidCapabilitiesObject(true, 0, 2);
                obj.insert(QStringLiteral("workerId"), QStringLiteral("worker-gen-%1").arg(n));
                const QByteArray bytes = QJsonDocument(obj).toJson(QJsonDocument::Compact);
                // Hold the stale epoch-1 refresh deterministically until released
                return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", bytes, 0, (n == 0)};
            }
            return LocalHttpTestServer::ResponseSpec{200, "OK", "image/png", makeValidPngBytes(), 0, false};
        };

        HttpWorkerBackend backend(server.generateUrl(), 5000, true);
        const uint64_t epoch1 = backend.capacityEpoch();

        bool staleCbDone = false;
        backend.refreshCapabilitiesAsync([&](const HttpWorkerCapabilitiesSnapshot &) {
            staleCbDone = true;
        }, this);

        // Wait deterministically until server is holding epoch-1 response
        QTRY_COMPARE_WITH_TIMEOUT(server.heldCount(), 1, 2000);

        // Simulate abort/timeout while epoch-1 refresh is in flight -> bumps epoch to epoch1 + 1
        backend.markRemoteCapacityUnverified();
        QCOMPARE(backend.capacityEpoch(), epoch1 + 1);
        QCOMPARE(backend.remoteCapacityState(), RemoteCapacityState::Unverified);

        // Release stale epoch-1 response: callback completes, but state & snapshot MUST NOT be overwritten
        server.releaseNextHeld();
        QTRY_VERIFY_WITH_TIMEOUT(staleCbDone, 2000);
        QCOMPARE(backend.remoteCapacityState(), RemoteCapacityState::Unverified);
        QVERIFY(!backend.cachedCapabilities().probed); // Stale response did NOT overwrite snapshot

        // Start a NEW refresh on epoch1 + 1 -> ONLY this newer generation updates snapshot & restores Verified
        HttpWorkerCapabilitiesSnapshot freshSnap;
        QVERIFY(waitRefreshAsync(backend, &freshSnap));
        QCOMPARE(freshSnap.workerId, QStringLiteral("worker-gen-1"));
        QCOMPARE(backend.cachedCapabilities().workerId, QStringLiteral("worker-gen-1"));
        QCOMPARE(backend.remoteCapacityState(), RemoteCapacityState::Verified);
    }

    // RC-2 (Tests 5, 6, 7, 8): Quarantine persistence across setConfig() for same normalized endpoint,
    // no leakage on real endpoint change, and late old-endpoint probe cannot touch new endpoint.
    void testQuarantinePersistenceAndEndpointNormalization()
    {
        LocalHttpTestServer server1;
        LocalHttpTestServer server2;
        QVERIFY(server1.start());
        QVERIFY(server2.start());

        server1.handler = [](const QByteArray &, const QByteArray &, const QByteArray &) {
            QJsonObject obj = makeValidCapabilitiesObject(true, 0, 2);
            obj.insert(QStringLiteral("workerId"), QStringLiteral("worker-1"));
            return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", QJsonDocument(obj).toJson(), 0, true};
        };
        server2.handler = [](const QByteArray &, const QByteArray &, const QByteArray &) {
            QJsonObject obj = makeValidCapabilitiesObject(true, 0, 2);
            obj.insert(QStringLiteral("workerId"), QStringLiteral("worker-2"));
            return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", QJsonDocument(obj).toJson(), 0, false};
        };

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        ZepicaEngine engine(tempDir.path());

        ZepicaConfig cfg = defaultZepicaConfig();
        cfg.workerEndpoint = server1.generateUrl(); // http://127.0.0.1:<port>/v1/generate
        cfg.strictMode = true;
        engine.setConfig(cfg);

        auto b1 = std::dynamic_pointer_cast<HttpWorkerBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("http-worker")));
        QVERIFY(b1 != nullptr);

        // Start a held probe on server1, then mark Unverified
        b1->refreshCapabilitiesAsync(nullptr, this);
        QTRY_COMPARE_WITH_TIMEOUT(server1.heldCount(), 1, 2000);
        b1->markRemoteCapacityUnverified();
        QCOMPARE(b1->remoteCapacityState(), RemoteCapacityState::Unverified);

        // Test 5: Re-applying setConfig() with exact same endpoint preserves Unverified
        engine.setConfig(cfg);
        auto b1Same = std::dynamic_pointer_cast<HttpWorkerBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("http-worker")));
        QVERIFY(b1Same != nullptr);
        QCOMPARE(b1Same->remoteCapacityState(), RemoteCapacityState::Unverified);

        // Test 6: Re-applying setConfig() with equivalent normalized URL (localhost + trailing slash)
        // MUST NOT bypass quarantine!
        QString altUrl = server1.generateUrl();
        altUrl.replace(QStringLiteral("127.0.0.1"), QStringLiteral("LOCALHOST"));
        altUrl += QStringLiteral("/");
        QCOMPARE(HttpWorkerBackend::normalizeEndpointKey(server1.generateUrl()),
                 HttpWorkerBackend::normalizeEndpointKey(altUrl));
        cfg.workerEndpoint = altUrl;
        engine.setConfig(cfg);
        auto b1Norm = std::dynamic_pointer_cast<HttpWorkerBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("http-worker")));
        QVERIFY(b1Norm != nullptr);
        QCOMPARE(b1Norm->remoteCapacityState(), RemoteCapacityState::Unverified);

        // Test 7: Real endpoint change to server2 MUST NOT inherit server1's quarantine
        cfg.workerEndpoint = server2.generateUrl();
        engine.setConfig(cfg);
        auto b2 = std::dynamic_pointer_cast<HttpWorkerBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("http-worker")));
        QVERIFY(b2 != nullptr);
        QCOMPARE(b2->remoteCapacityState(), RemoteCapacityState::Verified);

        // Test 8: Release late held response from server1 -> MUST NOT affect b2's snapshot
        server1.releaseAllHeld();
        QTest::qWait(30);
        QVERIFY(!b2->cachedCapabilities().probed);
        QVERIFY(waitRefreshAsync(*b2));
        QCOMPARE(b2->cachedCapabilities().workerId, QStringLiteral("worker-2"));

        // Test 9 (R3): Switching back A -> B -> A MUST preserve A's Unverified quarantine
        cfg.workerEndpoint = server1.generateUrl();
        engine.setConfig(cfg);
        auto b1Returned = std::dynamic_pointer_cast<HttpWorkerBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("http-worker")));
        QVERIFY(b1Returned != nullptr);
        QCOMPARE(b1Returned->remoteCapacityState(), RemoteCapacityState::Unverified);
    }

    // R3 Section 1 & 2: Exact 6-step epoch race order with REAL executePlan() abort AND timeout:
    // epoch-1 refresh held -> real abort/timeout -> epoch-2 refresh completes (Verified) ->
    // release epoch-1 response AFTER epoch-2 -> verify epoch-2 snapshot & Verified untouched.
    void testEpochRaceOrderWithRealAbortAndTimeout()
    {
        // --- Part A: Real Abort ---
        {
            LocalHttpTestServer server;
            QVERIFY(server.start());
            std::atomic<int> capCall{0};
            server.handler = [&](const QByteArray &, const QByteArray &path, const QByteArray &) {
                if (path == "/v1/capabilities") {
                    const int n = capCall.fetch_add(1);
                    QJsonObject obj = makeValidCapabilitiesObject(true, 0, 2);
                    obj.insert(QStringLiteral("workerId"), QStringLiteral("abort-epoch-%1").arg(n));
                    const QByteArray bytes = QJsonDocument(obj).toJson(QJsonDocument::Compact);
                    // Hold epoch-1 (call 0) until explicitly released after epoch-2 finishes
                    return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", bytes, 0, (n == 0)};
                }
                // Hold generate request so real abort triggers cleanly
                return LocalHttpTestServer::ResponseSpec{200, "OK", "image/png", makeValidPngBytes(), 0, true};
            };

            HttpWorkerBackend backend(server.generateUrl(), 5000, true);
            const uint64_t ep1 = backend.capacityEpoch();

            // 1) Start epoch-1 refresh (held by server)
            bool ep1Done = false;
            backend.refreshCapabilitiesAsync([&](const HttpWorkerCapabilitiesSnapshot &) { ep1Done = true; }, this);
            QTRY_COMPARE_WITH_TIMEOUT(server.heldCount(), 1, 2000);

            // 2) Trigger REAL executePlan() abort -> bumps epoch & sets Unverified
            GenerationExecutionPlan dummyPlan;
            std::atomic_bool cancelFlag{false};
            QTimer::singleShot(30, this, [&]() { cancelFlag.store(true); });
            const BackendExecutionResult abortRes = backend.executePlan(dummyPlan, makeReq(), cancelFlag, nullptr);
            QVERIFY(abortRes.cancelled);
            QCOMPARE(backend.capacityEpoch(), ep1 + 1);
            QCOMPARE(backend.remoteCapacityState(), RemoteCapacityState::Unverified);

            // 3) Start epoch-2 refresh -> completes immediately with abort-epoch-1 & Verified
            HttpWorkerCapabilitiesSnapshot ep2Snap;
            QVERIFY(waitRefreshAsync(backend, &ep2Snap));
            QCOMPARE(ep2Snap.workerId, QStringLiteral("abort-epoch-1"));
            QCOMPARE(backend.cachedCapabilities().workerId, QStringLiteral("abort-epoch-1"));
            QCOMPARE(backend.remoteCapacityState(), RemoteCapacityState::Verified);

            // 4) Release held epoch-1 response AFTER epoch-2 completed -> MUST NOT overwrite epoch-2
            server.releaseAllHeld();
            QTRY_VERIFY_WITH_TIMEOUT(ep1Done, 2000);
            QCOMPARE(backend.cachedCapabilities().workerId, QStringLiteral("abort-epoch-1"));
            QCOMPARE(backend.remoteCapacityState(), RemoteCapacityState::Verified);
        }

        // --- Part B: Real Timeout ---
        {
            LocalHttpTestServer server;
            QVERIFY(server.start());
            std::atomic<int> capCall{0};
            server.handler = [&](const QByteArray &, const QByteArray &path, const QByteArray &) {
                if (path == "/v1/capabilities") {
                    const int n = capCall.fetch_add(1);
                    QJsonObject obj = makeValidCapabilitiesObject(true, 0, 2);
                    obj.insert(QStringLiteral("workerId"), QStringLiteral("timeout-epoch-%1").arg(n));
                    const QByteArray bytes = QJsonDocument(obj).toJson(QJsonDocument::Compact);
                    return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", bytes, 0, (n == 0)};
                }
                return LocalHttpTestServer::ResponseSpec{200, "OK", "image/png", makeValidPngBytes(), 0, true};
            };

            HttpWorkerBackend backend(server.generateUrl(), 200, true);
            const uint64_t ep1 = backend.capacityEpoch();

            bool ep1Done = false;
            backend.refreshCapabilitiesAsync([&](const HttpWorkerCapabilitiesSnapshot &) { ep1Done = true; }, this);
            QTRY_COMPARE_WITH_TIMEOUT(server.heldCount(), 1, 2000);

            GenerationExecutionPlan dummyPlan;
            std::atomic_bool noCancel{false};
            const BackendExecutionResult timeoutRes = backend.executePlan(dummyPlan, makeReq(), noCancel, nullptr);
            QVERIFY(!timeoutRes.success);
            QCOMPARE(backend.capacityEpoch(), ep1 + 1);
            QCOMPARE(backend.remoteCapacityState(), RemoteCapacityState::Unverified);

            HttpWorkerCapabilitiesSnapshot ep2Snap;
            QVERIFY(waitRefreshAsync(backend, &ep2Snap));
            QCOMPARE(ep2Snap.workerId, QStringLiteral("timeout-epoch-1"));
            QCOMPARE(backend.remoteCapacityState(), RemoteCapacityState::Verified);

            server.releaseAllHeld();
            QTRY_VERIFY_WITH_TIMEOUT(ep1Done, 2000);
            QCOMPARE(backend.cachedCapabilities().workerId, QStringLiteral("timeout-epoch-1"));
            QCOMPARE(backend.remoteCapacityState(), RemoteCapacityState::Verified);
        }
    }

    // R3 Section 3: Endpoint URL normalization security & consistency
    void testEndpointNormalizationCases()
    {
        // Case-insensitivity + loopback equivalence + trailing slash
        const QString k1 = HttpWorkerBackend::normalizeEndpointKey(QStringLiteral("HTTP://LOCALHOST:8080/v1/generate/"));
        const QString k2 = HttpWorkerBackend::normalizeEndpointKey(QStringLiteral("http://127.0.0.1:8080/v1/generate"));
        const QString k3 = HttpWorkerBackend::normalizeEndpointKey(QStringLiteral("http://[::1]:8080/v1/generate"));
        QCOMPARE(k1, k2);
        QCOMPARE(k2, k3);

        // Default port vs explicit port
        QCOMPARE(HttpWorkerBackend::normalizeEndpointKey(QStringLiteral("http://worker.local/v1/generate")),
                 HttpWorkerBackend::normalizeEndpointKey(QStringLiteral("http://worker.local:80/v1/generate")));
        QCOMPARE(HttpWorkerBackend::normalizeEndpointKey(QStringLiteral("https://worker.local/v1/generate")),
                 HttpWorkerBackend::normalizeEndpointKey(QStringLiteral("https://worker.local:443/v1/generate")));

        // Distinct API paths MUST NOT collide
        QVERIFY(HttpWorkerBackend::normalizeEndpointKey(QStringLiteral("http://127.0.0.1:8080/v1/generate"))
                != HttpWorkerBackend::normalizeEndpointKey(QStringLiteral("http://127.0.0.1:8080/v2/generate")));

        // Query, fragment, and userinfo MUST NOT leak into normalized key or bypass quarantine
        const QString withSecrets = HttpWorkerBackend::normalizeEndpointKey(
            QStringLiteral("http://admin:supersecret@127.0.0.1:8080/v1/generate?api_key=tok123#frag"));
        QCOMPARE(withSecrets, k2);
        QVERIFY(!withSecrets.contains(QStringLiteral("supersecret")));
        QVERIFY(!withSecrets.contains(QStringLiteral("tok123")));
        QVERIFY(!withSecrets.contains(QStringLiteral("frag")));

        // Invalid / non-HTTP URLs return empty key explicitly
        QVERIFY(HttpWorkerBackend::normalizeEndpointKey(QStringLiteral("not-a-url")).isEmpty());
        QVERIFY(HttpWorkerBackend::normalizeEndpointKey(QStringLiteral("ftp://127.0.0.1/file")).isEmpty());
    }

    // R4 (Scenarios 1, 3, 4, 5): A1 is Verified -> Engine switches A -> B -> A1 times out AFTER switch ->
    // Engine switches B -> A2 -> A2 MUST start Unverified; B's state never leaks to A; A1's late refresh
    // cannot overwrite A2's newer snapshot or Verified state.
    void testPostSwitchTimeoutPropagatesQuarantineToNewInstance()
    {
        LocalHttpTestServer serverA;
        LocalHttpTestServer serverB;
        QVERIFY(serverA.start());
        QVERIFY(serverB.start());

        std::atomic<int> capCallA{0};
        serverA.handler = [&](const QByteArray &, const QByteArray &path, const QByteArray &) {
            if (path == "/v1/capabilities") {
                const int n = capCallA.fetch_add(1);
                QJsonObject obj = makeValidCapabilitiesObject(true, 0, 2);
                obj.insert(QStringLiteral("workerId"), QStringLiteral("workerA-cap-%1").arg(n));
                // Hold A1's stale refresh (call 0); answer A2's fresh refresh (call 1) immediately
                return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", QJsonDocument(obj).toJson(), 0, (n == 0)};
            }
            // Hold generate so A1 times out after Engine switches to B
            return LocalHttpTestServer::ResponseSpec{200, "OK", "image/png", makeValidPngBytes(), 0, true};
        };
        serverB.handler = [](const QByteArray &, const QByteArray &, const QByteArray &) {
            QJsonObject obj = makeValidCapabilitiesObject(true, 0, 2);
            obj.insert(QStringLiteral("workerId"), QStringLiteral("workerB"));
            return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", QJsonDocument(obj).toJson(), 0, false};
        };

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        ZepicaEngine engine(tempDir.path());

        ZepicaConfig cfg = defaultZepicaConfig();
        cfg.workerEndpoint = serverA.generateUrl();
        cfg.workerTimeoutMs = 200;
        cfg.strictMode = true;
        engine.setConfig(cfg);

        auto a1 = std::dynamic_pointer_cast<HttpWorkerBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("http-worker")));
        QVERIFY(a1 != nullptr);
        QCOMPARE(a1->remoteCapacityState(), RemoteCapacityState::Verified);

        // Start a held refresh on A1 (for stale callback check later)
        bool a1RefreshDone = false;
        a1->refreshCapabilitiesAsync([&](const HttpWorkerCapabilitiesSnapshot &) { a1RefreshDone = true; }, this);
        QTRY_COMPARE_WITH_TIMEOUT(serverA.heldCount(), 1, 2000);

        // Switch Engine A -> B while A1 is still Verified
        cfg.workerEndpoint = serverB.generateUrl();
        engine.setConfig(cfg);
        auto b = std::dynamic_pointer_cast<HttpWorkerBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("http-worker")));
        QVERIFY(b != nullptr);
        QCOMPARE(b->remoteCapacityState(), RemoteCapacityState::Verified);

        // Now A1's in-flight executePlan() times out AFTER switch to B
        GenerationExecutionPlan dummyPlan;
        std::atomic_bool noCancel{false};
        const BackendExecutionResult timeoutRes = a1->executePlan(dummyPlan, makeReq(), noCancel, nullptr);
        QVERIFY(!timeoutRes.success);
        QCOMPARE(a1->remoteCapacityState(), RemoteCapacityState::Unverified);
        // B's state MUST remain completely unaffected
        QCOMPARE(b->remoteCapacityState(), RemoteCapacityState::Verified);

        // Switch Engine back B -> A2: A2 MUST inherit A1's post-switch Unverified quarantine!
        cfg.workerEndpoint = serverA.generateUrl();
        engine.setConfig(cfg);
        auto a2 = std::dynamic_pointer_cast<HttpWorkerBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("http-worker")));
        QVERIFY(a2 != nullptr);
        QVERIFY(a2.get() != a1.get());
        QCOMPARE(a2->remoteCapacityState(), RemoteCapacityState::Unverified);
        QCOMPARE(a2->probe().state, CapabilityState::Unknown);

        // A2 re-verifies via fresh capability handshake -> Verified with workerA-cap-1
        HttpWorkerCapabilitiesSnapshot a2Snap;
        QVERIFY(waitRefreshAsync(*a2, &a2Snap));
        QCOMPARE(a2Snap.workerId, QStringLiteral("workerA-cap-1"));
        QCOMPARE(a2->remoteCapacityState(), RemoteCapacityState::Verified);

        // Release A1's late held refresh -> MUST NOT overwrite A2's snapshot or Verified state
        serverA.releaseAllHeld();
        QTRY_VERIFY_WITH_TIMEOUT(a1RefreshDone, 2000);
        QCOMPARE(a2->cachedCapabilities().workerId, QStringLiteral("workerA-cap-1"));
        QCOMPARE(a2->remoteCapacityState(), RemoteCapacityState::Verified);
    }

    // R4 (Scenario 2): A1 Verified -> A -> B -> A1 aborts AFTER switch -> B -> A2 starts Unverified
    void testPostSwitchAbortPropagatesQuarantineToNewInstance()
    {
        LocalHttpTestServer serverA;
        LocalHttpTestServer serverB;
        QVERIFY(serverA.start());
        QVERIFY(serverB.start());

        serverA.handler = [](const QByteArray &, const QByteArray &, const QByteArray &) {
            return LocalHttpTestServer::ResponseSpec{200, "OK", "image/png", makeValidPngBytes(), 0, true};
        };
        serverB.handler = [](const QByteArray &, const QByteArray &, const QByteArray &) {
            return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", makeValidCapabilitiesJson(), 0, false};
        };

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        ZepicaEngine engine(tempDir.path());

        ZepicaConfig cfg = defaultZepicaConfig();
        cfg.workerEndpoint = serverA.generateUrl();
        cfg.strictMode = true;
        engine.setConfig(cfg);
        auto a1 = std::dynamic_pointer_cast<HttpWorkerBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("http-worker")));
        QVERIFY(a1 != nullptr);

        // Switch A -> B while A1 is Verified
        cfg.workerEndpoint = serverB.generateUrl();
        engine.setConfig(cfg);

        // A1 aborts AFTER switch
        GenerationExecutionPlan dummyPlan;
        std::atomic_bool cancelFlag{false};
        QTimer::singleShot(30, this, [&]() { cancelFlag.store(true); });
        const BackendExecutionResult abortRes = a1->executePlan(dummyPlan, makeReq(), cancelFlag, nullptr);
        QVERIFY(abortRes.cancelled);
        QCOMPARE(a1->remoteCapacityState(), RemoteCapacityState::Unverified);

        // Switch B -> A2: A2 MUST start Unverified
        cfg.workerEndpoint = serverA.generateUrl();
        engine.setConfig(cfg);
        auto a2 = std::dynamic_pointer_cast<HttpWorkerBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("http-worker")));
        QVERIFY(a2 != nullptr);
        QCOMPARE(a2->remoteCapacityState(), RemoteCapacityState::Unverified);
        serverA.releaseAllHeld();
    }

    // R4 (Scenario 6): A1 completes normally after A -> B switch -> NO unnecessary quarantine on A2
    void testPostSwitchNormalCompletionDoesNotQuarantine()
    {
        LocalHttpTestServer serverA;
        LocalHttpTestServer serverB;
        QVERIFY(serverA.start());
        QVERIFY(serverB.start());

        const QByteArray png = makeValidPngBytes();
        serverA.handler = [png](const QByteArray &, const QByteArray &, const QByteArray &) {
            return LocalHttpTestServer::ResponseSpec{200, "OK", "image/png", png, 0, false};
        };
        serverB.handler = [](const QByteArray &, const QByteArray &, const QByteArray &) {
            return LocalHttpTestServer::ResponseSpec{200, "OK", "application/json", makeValidCapabilitiesJson(), 0, false};
        };

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        ZepicaEngine engine(tempDir.path());

        ZepicaConfig cfg = defaultZepicaConfig();
        cfg.workerEndpoint = serverA.generateUrl();
        engine.setConfig(cfg);
        auto a1 = std::dynamic_pointer_cast<HttpWorkerBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("http-worker")));
        QVERIFY(a1 != nullptr);

        cfg.workerEndpoint = serverB.generateUrl();
        engine.setConfig(cfg);

        GenerationExecutionPlan dummyPlan;
        std::atomic_bool noCancel{false};
        const BackendExecutionResult okRes = a1->executePlan(dummyPlan, makeReq(), noCancel, nullptr);
        QVERIFY(okRes.success);
        QCOMPARE(a1->remoteCapacityState(), RemoteCapacityState::Verified);

        cfg.workerEndpoint = serverA.generateUrl();
        engine.setConfig(cfg);
        auto a2 = std::dynamic_pointer_cast<HttpWorkerBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("http-worker")));
        QVERIFY(a2 != nullptr);
        QCOMPARE(a2->remoteCapacityState(), RemoteCapacityState::Verified);
    }
};

QTEST_MAIN(HttpWorkerBackendTest)
#include "HttpWorkerBackendTest.moc"
