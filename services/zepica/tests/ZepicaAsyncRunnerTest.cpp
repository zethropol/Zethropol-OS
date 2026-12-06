#include "IZepicaBackend.h"
#include "ZepicaAsyncRunner.h"
#include "ZepicaBackendRegistry.h"
#include "ZepicaEngine.h"
#include "ZepicaResourcePlanner.h"

#include <QElapsedTimer>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>

using namespace zethropol::zepica;

namespace {

struct Gate {
    std::mutex mutex;
    std::condition_variable cv;
    bool started = false;
    bool released = false;

    void markStarted()
    {
        std::lock_guard<std::mutex> lock(mutex);
        started = true;
        cv.notify_all();
    }

    bool waitUntilStarted(int timeoutMs = 2000)
    {
        std::unique_lock<std::mutex> lock(mutex);
        return cv.wait_for(lock, std::chrono::milliseconds(timeoutMs), [&]() { return started; });
    }

    void waitUntilReleased()
    {
        std::unique_lock<std::mutex> lock(mutex);
        cv.wait(lock, [&]() { return released; });
    }

    void release()
    {
        std::lock_guard<std::mutex> lock(mutex);
        released = true;
        cv.notify_all();
    }
};

class ControlledGateBackend : public IZepicaBackend {
public:
    QString id = QStringLiteral("controlled-gate");
    BackendCapabilities caps;
    BackendDeviceDescriptor dev;
    ResourceEstimateBreakdown est;
    std::shared_ptr<Gate> firstCallGate;
    std::atomic<int> callCount{0};
    std::atomic<int> currentRunning{0};
    std::atomic<int> maxObservedRunning{0};

    ControlledGateBackend()
    {
        caps.supportsGpu = true;
        caps.supportsProgress = true;
        caps.supportsCancel = true;

        dev.backendId = id;
        dev.stableDeviceId = QStringLiteral("pci:0000:04:00.0");
        dev.deviceIdentitySource = DeviceIdentitySource::PciBdf;
        dev.identityConfidence = IdentityConfidence::High;
        dev.sessionDeviceIndex = 0;
        dev.name = QStringLiteral("Controlled GPU");
        dev.totalVramMb = 16384;
        dev.availableVramMb = 14000;
        dev.capabilityState = CapabilityState::Available;

        est.modelWeightsMb = 4096;
        est.textEncoderAndVaeMb = 1024;
        est.activationsAndWorkspaceMb = 1024;
        est.safetyHeadroomMb = 1024;
    }

    QString backendId() const override { return id; }
    QString displayName() const override { return QStringLiteral("Controlled Gate Backend"); }
    BackendProbeResult probe() const override { return {CapabilityState::Available, QStringLiteral("1.0"), QStringLiteral("ok")}; }
    QVector<BackendDeviceDescriptor> discoverDevices() const override { return {dev}; }
    BackendCapabilities capabilities() const override { return caps; }

    bool validateModelCompatibility(const ModelCatalogEntry &,
                                    const GenerationRequest &,
                                    const BackendDeviceDescriptor &,
                                    QString *) const override { return true; }

    ResourceEstimateBreakdown estimatedResourceUsage(const ModelCatalogEntry &,
                                                     const GenerationRequest &,
                                                     const BackendDeviceDescriptor &) const override { return est; }

    BackendExecutionResult executePlan(const GenerationExecutionPlan &,
                                       const GenerationRequest &,
                                       const std::atomic_bool &,
                                       const std::function<void(int)> &onProgress) override
    {
        const int callIdx = callCount.fetch_add(1);
        const int runningNow = currentRunning.fetch_add(1) + 1;
        int prevMax = maxObservedRunning.load();
        while (runningNow > prevMax && !maxObservedRunning.compare_exchange_weak(prevMax, runningNow)) {}

        if (callIdx == 0 && firstCallGate) {
            firstCallGate->markStarted();
            firstCallGate->waitUntilReleased();
            if (onProgress) {
                onProgress(85); // Late progress callback after timeout or runner destruction
            }
        }

        currentRunning.fetch_sub(1);
        BackendExecutionResult res;
        res.success = true;
        res.image = QImage(32, 32, QImage::Format_ARGB32);
        res.image.fill(Qt::darkCyan);
        return res;
    }
};

class MultiGateBackend : public IZepicaBackend {
public:
    QString id = QStringLiteral("multi-gate");
    BackendCapabilities caps;
    BackendDeviceDescriptor dev;
    ResourceEstimateBreakdown est;
    std::vector<std::shared_ptr<Gate>> gates;
    std::vector<std::shared_ptr<std::atomic_bool>> observedCancel;
    std::atomic<int> callCount{0};
    std::atomic<int> currentRunning{0};
    std::atomic<int> maxObservedRunning{0};

    explicit MultiGateBackend(int slotCount)
    {
        caps.supportsGpu = true;
        caps.supportsProgress = true;
        caps.supportsCancel = true;

        dev.backendId = id;
        dev.stableDeviceId = QStringLiteral("pci:0000:05:00.0");
        dev.deviceIdentitySource = DeviceIdentitySource::PciBdf;
        dev.identityConfidence = IdentityConfidence::High;
        dev.sessionDeviceIndex = 0;
        dev.name = QStringLiteral("Multi-Gate GPU");
        dev.totalVramMb = 16384;
        dev.availableVramMb = 14000;
        dev.capabilityState = CapabilityState::Available;

        est.modelWeightsMb = 4096;
        est.textEncoderAndVaeMb = 1024;
        est.activationsAndWorkspaceMb = 1024;
        est.safetyHeadroomMb = 1024;

        for (int i = 0; i < slotCount; ++i) {
            gates.push_back(std::make_shared<Gate>());
            observedCancel.push_back(std::make_shared<std::atomic_bool>(false));
        }
    }

    QString backendId() const override { return id; }
    QString displayName() const override { return QStringLiteral("Multi-Gate Backend"); }
    BackendProbeResult probe() const override { return {CapabilityState::Available, QStringLiteral("1.0"), QStringLiteral("ok")}; }
    QVector<BackendDeviceDescriptor> discoverDevices() const override { return {dev}; }
    BackendCapabilities capabilities() const override { return caps; }

    bool validateModelCompatibility(const ModelCatalogEntry &,
                                    const GenerationRequest &,
                                    const BackendDeviceDescriptor &,
                                    QString *) const override { return true; }

    ResourceEstimateBreakdown estimatedResourceUsage(const ModelCatalogEntry &,
                                                     const GenerationRequest &,
                                                     const BackendDeviceDescriptor &) const override { return est; }

    BackendExecutionResult executePlan(const GenerationExecutionPlan &,
                                       const GenerationRequest &,
                                       const std::atomic_bool &cancelRequested,
                                       const std::function<void(int)> &) override
    {
        const int idx = callCount.fetch_add(1);
        const int runningNow = currentRunning.fetch_add(1) + 1;
        int prevMax = maxObservedRunning.load();
        while (runningNow > prevMax && !maxObservedRunning.compare_exchange_weak(prevMax, runningNow)) {}

        if (idx >= 0 && static_cast<size_t>(idx) < gates.size()) {
            gates[static_cast<size_t>(idx)]->markStarted();
            gates[static_cast<size_t>(idx)]->waitUntilReleased();
            observedCancel[static_cast<size_t>(idx)]->store(cancelRequested.load());
        }

        currentRunning.fetch_sub(1);
        BackendExecutionResult res;
        if (cancelRequested.load()) {
            res.cancelled = true;
            res.errorMessage = QStringLiteral("Hedef görev iptal edildi.");
            return res;
        }
        res.success = true;
        res.image = QImage(32, 32, QImage::Format_ARGB32);
        res.image.fill(Qt::darkGreen);
        return res;
    }
};

class FakeAsyncBackend : public IZepicaBackend {
public:
    QString id = QStringLiteral("fake-async");
    BackendCapabilities caps;
    BackendDeviceDescriptor dev;
    ResourceEstimateBreakdown est;

    int sleepMs = 40;
    bool shouldFail = false;
    bool emitProgressSteps = true;
    bool ignoreCancelAndFinishLate = false;
    std::atomic<int> currentRunning{0};
    std::atomic<int> maxObservedRunning{0};
    std::atomic<QThread *> executionThread{nullptr};

    FakeAsyncBackend()
    {
        caps.supportsGpu = true;
        caps.supportsProgress = true;
        caps.supportsCancel = true;

        dev.backendId = id;
        dev.stableDeviceId = QStringLiteral("pci:0000:01:00.0");
        dev.deviceIdentitySource = DeviceIdentitySource::PciBdf;
        dev.identityConfidence = IdentityConfidence::High;
        dev.sessionDeviceIndex = 0;
        dev.name = QStringLiteral("Fake GPU");
        dev.totalVramMb = 16384;
        dev.availableVramMb = 14000;
        dev.capabilityState = CapabilityState::Available;

        est.modelWeightsMb = 4096;
        est.textEncoderAndVaeMb = 1024;
        est.activationsAndWorkspaceMb = 1024;
        est.safetyHeadroomMb = 1024;
    }

    QString backendId() const override { return id; }
    QString displayName() const override { return QStringLiteral("Fake Async Backend"); }
    BackendProbeResult probe() const override { return {CapabilityState::Available, QStringLiteral("1.0"), QStringLiteral("ok")}; }
    QVector<BackendDeviceDescriptor> discoverDevices() const override { return {dev}; }
    BackendCapabilities capabilities() const override { return caps; }

    bool validateModelCompatibility(const ModelCatalogEntry &,
                                    const GenerationRequest &,
                                    const BackendDeviceDescriptor &,
                                    QString *) const override { return true; }

    ResourceEstimateBreakdown estimatedResourceUsage(const ModelCatalogEntry &,
                                                     const GenerationRequest &,
                                                     const BackendDeviceDescriptor &) const override { return est; }

    BackendExecutionResult executePlan(const GenerationExecutionPlan &,
                                       const GenerationRequest &,
                                       const std::atomic_bool &cancelRequested,
                                       const std::function<void(int)> &onProgress) override
    {
        executionThread.store(QThread::currentThread());
        const int runningNow = currentRunning.fetch_add(1) + 1;
        int prevMax = maxObservedRunning.load();
        while (runningNow > prevMax && !maxObservedRunning.compare_exchange_weak(prevMax, runningNow)) {}

        const int slices = std::max(1, sleepMs / 10);
        for (int i = 1; i <= slices; ++i) {
            if (!ignoreCancelAndFinishLate && cancelRequested.load()) {
                currentRunning.fetch_sub(1);
                BackendExecutionResult cancelled;
                cancelled.cancelled = true;
                cancelled.errorMessage = QStringLiteral("İptal edildi.");
                return cancelled;
            }
            QThread::msleep(10);
            if (emitProgressSteps && onProgress) {
                onProgress((i * 100) / slices);
            }
        }

        currentRunning.fetch_sub(1);

        BackendExecutionResult res;
        if (shouldFail) {
            res.success = false;
            res.errorMessage = QStringLiteral("Simüle edilen backend hatası.");
            return res;
        }
        res.success = true;
        res.image = QImage(64, 64, QImage::Format_ARGB32);
        res.image.fill(Qt::darkBlue);
        res.peakVramMb = 6200;
        res.peakRamMb = 1800;
        return res;
    }
};

GenerationRequest makeReq()
{
    GenerationRequest req;
    req.prompt = QStringLiteral("Neon samurai skyline");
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
    return m;
}

HardwareProfile makeHw()
{
    HardwareProfile hw;
    hw.memory.totalRamMb = 32768;
    hw.memory.availableRamMb = 24000;
    return hw;
}

} // namespace

class ZepicaAsyncRunnerTest : public QObject {
    Q_OBJECT

private slots:
    void testValidPlanLifecycleAndNonBlockingGuiThread()
    {
        auto backend = std::make_shared<FakeAsyncBackend>();
        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);

        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), makeModel(), reg, makeHw());
        QVERIFY(plan.isValid());

        ZepicaAsyncRunner runner(&reg);
        QVector<ZepicaTaskState> states;
        QVector<int> progressValues;
        int finishedCount = 0;

        connect(&runner, &ZepicaAsyncRunner::taskStateChanged, this,
                [&](const QString &, ZepicaTaskState s) { states.push_back(s); });
        connect(&runner, &ZepicaAsyncRunner::taskProgressChanged, this,
                [&](const QString &, int p) { progressValues.push_back(p); });
        connect(&runner, &ZepicaAsyncRunner::taskFinished, this,
                [&](const ZepicaTaskResult &) { finishedCount += 1; });

        QString err;
        const QString taskId = runner.submitTask(plan, makeReq(), 5000, &err);
        QVERIFY(!taskId.isEmpty());

        ZepicaTaskResult res;
        QVERIFY(runner.waitForTask(taskId, res, 5000));
        QCOMPARE(res.finalState, ZepicaTaskState::Succeeded);
        QVERIFY(!res.image.isNull());
        QCOMPARE(finishedCount, 1);
        QVERIFY(backend->executionThread.load() != nullptr);
        QVERIFY(backend->executionThread.load() != QThread::currentThread());
        QVERIFY(!progressValues.isEmpty());

        // Queued -> Preparing -> Running -> Succeeded
        QCOMPARE(states.size(), 4);
        QCOMPARE(states[0], ZepicaTaskState::Queued);
        QCOMPARE(states[1], ZepicaTaskState::Preparing);
        QCOMPARE(states[2], ZepicaTaskState::Running);
        QCOMPARE(states[3], ZepicaTaskState::Succeeded);
    }

    void testInvalidPlanAndMissingBackendRejected()
    {
        ZepicaBackendRegistry reg;
        ZepicaAsyncRunner runner(&reg);

        // Invalid plan rejected before task creation
        GenerationExecutionPlan invalidPlan;
        QString err;
        const QString emptyId = runner.submitTask(invalidPlan, makeReq(), 5000, &err);
        QVERIFY(emptyId.isEmpty());
        QVERIFY(!err.isEmpty());

        // Valid plan whose backend is later missing from registry -> explicit Failed (no silent re-selection)
        auto tempBackend = std::make_shared<FakeAsyncBackend>();
        ZepicaBackendRegistry planningReg;
        planningReg.registerBackend(tempBackend);
        const GenerationExecutionPlan validPlan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), makeModel(), planningReg, makeHw());
        QVERIFY(validPlan.isValid());

        const QString taskId = runner.submitTask(validPlan, makeReq(), 5000);
        QVERIFY(!taskId.isEmpty());
        ZepicaTaskResult res;
        QVERIFY(runner.waitForTask(taskId, res, 2000));
        QCOMPARE(res.finalState, ZepicaTaskState::Failed);
        QVERIFY(res.errorMessage.contains(validPlan.backendId()));
    }

    void testBackendFailureProducesFailedState()
    {
        auto backend = std::make_shared<FakeAsyncBackend>();
        backend->shouldFail = true;
        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);

        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), makeModel(), reg, makeHw());
        ZepicaAsyncRunner runner(&reg);
        const QString taskId = runner.submitTask(plan, makeReq(), 5000);

        ZepicaTaskResult res;
        QVERIFY(runner.waitForTask(taskId, res, 5000));
        QCOMPARE(res.finalState, ZepicaTaskState::Failed);
        QVERIFY(!res.errorMessage.isEmpty());
    }

    void testUserCancellationProducesCancelledState()
    {
        auto backend = std::make_shared<FakeAsyncBackend>();
        backend->sleepMs = 400;
        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);

        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), makeModel(), reg, makeHw());
        ZepicaAsyncRunner runner(&reg);
        const QString taskId = runner.submitTask(plan, makeReq(), 5000);
        QVERIFY(runner.cancelTask(taskId));

        ZepicaTaskResult res;
        QVERIFY(runner.waitForTask(taskId, res, 5000));
        QCOMPARE(res.finalState, ZepicaTaskState::Cancelled);
    }

    void testTimeoutAndStaleCallbackIgnored()
    {
        auto backend = std::make_shared<FakeAsyncBackend>();
        backend->sleepMs = 200;
        backend->ignoreCancelAndFinishLate = true; // simulates late/stale completion after timeout
        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);

        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), makeModel(), reg, makeHw());
        ZepicaAsyncRunner runner(&reg);

        int terminalSignals = 0;
        connect(&runner, &ZepicaAsyncRunner::taskFinished, this,
                [&](const ZepicaTaskResult &) { terminalSignals += 1; });

        const QString taskId = runner.submitTask(plan, makeReq(), 40);
        ZepicaTaskResult res;
        QVERIFY(runner.waitForTask(taskId, res, 2000));
        QCOMPARE(res.finalState, ZepicaTaskState::TimedOut);

        // Wait long enough for the late backend thread to return and emit its stale callback
        QTest::qWait(250);
        QCOMPARE(terminalSignals, 1);
        QCOMPARE(runner.taskState(taskId), ZepicaTaskState::TimedOut);
    }

    void testConcurrencyLimitAndNoFakeProgressWhenUnsupported()
    {
        auto backend = std::make_shared<FakeAsyncBackend>();
        backend->sleepMs = 80;
        backend->caps.supportsProgress = false; // Backend does NOT support progress
        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);

        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), makeModel(), reg, makeHw());
        ZepicaAsyncRunner runner(&reg);
        runner.setMaxConcurrentTasks(1);

        int progressSignals = 0;
        connect(&runner, &ZepicaAsyncRunner::taskProgressChanged, this,
                [&](const QString &, int) { progressSignals += 1; });

        const QString t1 = runner.submitTask(plan, makeReq(), 5000);
        const QString t2 = runner.submitTask(plan, makeReq(), 5000);
        QCOMPARE(runner.activeTaskCount(), 1);
        QCOMPARE(runner.queuedTaskCount(), 1);

        ZepicaTaskResult r1, r2;
        QVERIFY(runner.waitForTask(t1, r1, 5000));
        QVERIFY(runner.waitForTask(t2, r2, 5000));
        QCOMPARE(r1.finalState, ZepicaTaskState::Succeeded);
        QCOMPARE(r2.finalState, ZepicaTaskState::Succeeded);
        QCOMPARE(backend->maxObservedRunning.load(), 1);
        QCOMPARE(progressSignals, 0); // No fake progress emitted
    }

    void testShutdownDeadlineCancelsActiveAndQueuedTasks()
    {
        auto backend = std::make_shared<FakeAsyncBackend>();
        backend->sleepMs = 400;
        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);

        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), makeModel(), reg, makeHw());
        ZepicaAsyncRunner runner(&reg);
        runner.setMaxConcurrentTasks(1);

        const QString t1 = runner.submitTask(plan, makeReq(), 5000);
        const QString t2 = runner.submitTask(plan, makeReq(), 5000);

        QElapsedTimer elapsed;
        elapsed.start();
        runner.shutdown(300);
        QVERIFY(elapsed.elapsed() < 1000);
        QCOMPARE(runner.taskState(t1), ZepicaTaskState::Cancelled);
        QCOMPARE(runner.taskState(t2), ZepicaTaskState::Cancelled);
    }

    void testEngineAsyncIntegrationAndAnchaEnvelopeCompatibility()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        ZepicaEngine engine(tempDir.path());
        auto backend = std::make_shared<FakeAsyncBackend>();
        engine.backendRegistry().registerBackend(backend);

        // Engine builds immutable plan and submits via ZepicaAsyncRunner
        QString err;
        const QString taskId = engine.submitAsyncGeneration(
            makeReq(), makeModel(), makeHw(), QStringLiteral("auto"), {}, false, 5000, &err);
        QVERIFY(!taskId.isEmpty());

        ZepicaTaskResult res;
        QVERIFY(engine.asyncRunner().waitForTask(taskId, res, 5000));
        QCOMPARE(res.finalState, ZepicaTaskState::Succeeded);

        // Existing ANCHA v1 envelope contract preserved
        const QJsonObject env{
            {QStringLiteral("schema"), QStringLiteral("zethropol.zepica.ancha-job.v1")},
            {QStringLiteral("subsystem"), QStringLiteral("ZEPICA")},
            {QStringLiteral("parameters"), QJsonObject{
                {QStringLiteral("prompt"), QStringLiteral("Cyberpunk street")},
                {QStringLiteral("styleMode"), QStringLiteral("anime")},
                {QStringLiteral("backend"), QStringLiteral("local-dev")},
                {QStringLiteral("width"), 512},
                {QStringLiteral("height"), 512},
                {QStringLiteral("steps"), 20}
            }}
        };

        GenerationRecord rec;
        QJsonObject anchaOut;
        QString anchaErr;
        QVERIFY2(engine.executeAnchaEnvelope(env, rec, &anchaOut, &anchaErr), qPrintable(anchaErr));
        QCOMPARE(anchaOut.value(QStringLiteral("mode")).toString(), QStringLiteral("anime"));
        QVERIFY(QFile::exists(rec.imagePath));
    }

    void testTimeoutHoldsSlotUntilWorkerPhysicallyExits()
    {
        auto backend = std::make_shared<ControlledGateBackend>();
        backend->firstCallGate = std::make_shared<Gate>();
        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);

        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), makeModel(), reg, makeHw());
        QVERIFY(plan.isValid());

        ZepicaAsyncRunner runner(&reg);
        runner.setMaxConcurrentTasks(1);

        int t1FinishedCount = 0;
        connect(&runner, &ZepicaAsyncRunner::taskFinished, this,
                [&](const ZepicaTaskResult &r) {
            if (r.finalState == ZepicaTaskState::TimedOut) {
                t1FinishedCount += 1;
            }
        });

        const QString t1 = runner.submitTask(plan, makeReq(), 40);
        QVERIFY(backend->firstCallGate->waitUntilStarted(2000));

        // Enqueue second task while first worker is still physically blocked in gate
        const QString t2 = runner.submitTask(plan, makeReq(), 5000);
        QCOMPARE(runner.taskState(t2), ZepicaTaskState::Queued);

        // Timeout requests cancellation, but terminal delivery waits for physical worker exit.
        ZepicaTaskResult r1;
        QVERIFY(!runner.waitForTask(t1, r1, 100));
        QCOMPARE(runner.taskState(t1), ZepicaTaskState::Cancelling);

        // Release the worker; only then may the TimedOut result be published.
        backend->firstCallGate->release();
        QVERIFY(runner.waitForTask(t1, r1, 3000));
        QCOMPARE(r1.finalState, ZepicaTaskState::TimedOut);

        // Once the physical worker exits, the queued task may start.
        ZepicaTaskResult r2;
        QVERIFY(runner.waitForTask(t2, r2, 3000));
        QCOMPARE(r2.finalState, ZepicaTaskState::Succeeded);
        QCOMPARE(backend->maxObservedRunning.load(), 1);
        QCOMPARE(t1FinishedCount, 1);
        QCOMPARE(runner.taskState(t1), ZepicaTaskState::TimedOut);
        QCOMPARE(runner.runningWorkerCount(), 0);
    }

    void testEarlyRunnerDestructionShutdownDeadlineAndReaperCleanup()
    {
        auto backend = std::make_shared<ControlledGateBackend>();
        backend->firstCallGate = std::make_shared<Gate>();
        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);

        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), makeModel(), reg, makeHw());
        QVERIFY(plan.isValid());

        const int reapedBefore = ZepicaWorkerReaper::instance().reapedCount();

        {
            auto runner = std::make_unique<ZepicaAsyncRunner>(&reg);
            const QString t1 = runner->submitTask(plan, makeReq(), 5000);
            QVERIFY(!t1.isEmpty());
            QVERIFY(backend->firstCallGate->waitUntilStarted(2000));

            // Shutdown with short budget while worker is still blocked -> thread adopted by reaper
            runner->shutdown(30);
            QVERIFY(ZepicaWorkerReaper::instance().pendingCount() >= 1);

            // Destroy Runner while worker is STILL running (must not crash, UAF, or terminate)
            runner.reset();
        }

        // Release worker after Runner is already destroyed: late progress + completion callbacks must be safely ignored
        backend->firstCallGate->release();

        // Reaper must clean up the adopted thread once it exits
        QTRY_VERIFY_WITH_TIMEOUT(ZepicaWorkerReaper::instance().reapedCount() > reapedBefore, 3000);
        QCOMPARE(ZepicaWorkerReaper::instance().pendingCount(), 0);
    }

    void testUnsupportedCancelRejectedAndPreservesSlot()
    {
        auto backend = std::make_shared<ControlledGateBackend>();
        backend->caps.supportsCancel = false;
        backend->firstCallGate = std::make_shared<Gate>();
        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);

        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), makeModel(), reg, makeHw());
        QVERIFY(plan.isValid());

        ZepicaAsyncRunner runner(&reg);
        runner.setMaxConcurrentTasks(1);

        const QString t1 = runner.submitTask(plan, makeReq(), 5000);
        QVERIFY(backend->firstCallGate->waitUntilStarted(2000));
        const QString t2 = runner.submitTask(plan, makeReq(), 5000);

        QString cancelReason;
        QVERIFY(!runner.cancelTask(t1, &cancelReason));
        QVERIFY(!cancelReason.isEmpty());
        QCOMPARE(runner.taskState(t1), ZepicaTaskState::Running);
        QCOMPARE(runner.runningWorkerCount(), 1);
        QCOMPARE(runner.taskState(t2), ZepicaTaskState::Queued);

        // Release first worker -> both complete cleanly in order
        backend->firstCallGate->release();
        ZepicaTaskResult r1, r2;
        QVERIFY(runner.waitForTask(t1, r1, 3000));
        QVERIFY(runner.waitForTask(t2, r2, 3000));
        QCOMPARE(r1.finalState, ZepicaTaskState::Succeeded);
        QCOMPARE(r2.finalState, ZepicaTaskState::Succeeded);
        QCOMPARE(backend->maxObservedRunning.load(), 1);
    }

    // MG-1: Reaper adopt() race-free accounting (already-finished + concurrent exit window)
    void testReaperAdoptRaceFreeAccounting()
    {
        auto &reaper = ZepicaWorkerReaper::instance();
        const int reapedBefore = reaper.reapedCount();

        // 1) Already-finished thread adopted: must clean up immediately, count strictly once
        QThread *alreadyDone = QThread::create([]() {});
        alreadyDone->start();
        QVERIFY(alreadyDone->wait(2000));
        reaper.adopt(QPointer<QThread>(alreadyDone));
        QCOMPARE(reaper.pendingCount(), 0);
        QCOMPARE(reaper.reapedCount(), reapedBefore + 1);
        QCoreApplication::processEvents();
        QCOMPARE(reaper.reapedCount(), reapedBefore + 1); // No double-count

        // 2) Tight race window: threads finishing right around adopt() must never be missed or double-counted
        constexpr int kBatch = 10;
        const int reapedBeforeBatch = reaper.reapedCount();
        for (int i = 0; i < kBatch; ++i) {
            QThread *shortLived = QThread::create([i]() {
                if ((i % 2) == 0) {
                    QThread::msleep(1);
                }
            });
            shortLived->start();
            reaper.adopt(QPointer<QThread>(shortLived));
        }
        QTRY_COMPARE_WITH_TIMEOUT(reaper.reapedCount(), reapedBeforeBatch + kBatch, 3000);
        QCOMPARE(reaper.pendingCount(), 0);
        QTest::qWait(30);
        QCOMPARE(reaper.reapedCount(), reapedBeforeBatch + kBatch); // Strictly once per thread
    }

    // MG-2: Targeted cancellation with maxConcurrentTasks >= 2
    void testTargetedCancelWithConcurrentTasks()
    {
        auto backend = std::make_shared<MultiGateBackend>(2);
        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);

        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), makeModel(), reg, makeHw());
        QVERIFY(plan.isValid());

        ZepicaAsyncRunner runner(&reg);
        runner.setMaxConcurrentTasks(2);

        const QString t1 = runner.submitTask(plan, makeReq(), 5000);
        const QString t2 = runner.submitTask(plan, makeReq(), 5000);
        QVERIFY(backend->gates[0]->waitUntilStarted(2000));
        QVERIFY(backend->gates[1]->waitUntilStarted(2000));
        QCOMPARE(backend->maxObservedRunning.load(), 2);

        // Cancel only t1; t2 must remain unaffected
        QVERIFY(runner.cancelTask(t1));
        QCOMPARE(runner.taskState(t1), ZepicaTaskState::Cancelling);
        QCOMPARE(runner.taskState(t2), ZepicaTaskState::Running);

        backend->gates[0]->release();
        backend->gates[1]->release();

        ZepicaTaskResult r1, r2;
        QVERIFY(runner.waitForTask(t1, r1, 3000));
        QVERIFY(runner.waitForTask(t2, r2, 3000));
        QCOMPARE(r1.finalState, ZepicaTaskState::Cancelled);
        QCOMPARE(r2.finalState, ZepicaTaskState::Succeeded);
        // Exactly one of the two concurrent workers (whichever ran t1) observed cancelRequested == true
        const bool c0 = backend->observedCancel[0]->load();
        const bool c1 = backend->observedCancel[1]->load();
        QVERIFY(c0 != c1);
    }

    // MG-3: Multi-worker shutdown uses a single shared monotonic deadline
    void testMultiWorkerShutdownUsesSingleMonotonicDeadline()
    {
        constexpr int kWorkers = 3;
        auto backend = std::make_shared<MultiGateBackend>(kWorkers);
        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);

        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), makeModel(), reg, makeHw());
        QVERIFY(plan.isValid());

        auto &reaper = ZepicaWorkerReaper::instance();
        const int reapedBefore = reaper.reapedCount();

        ZepicaAsyncRunner runner(&reg);
        runner.setMaxConcurrentTasks(kWorkers);

        for (int i = 0; i < kWorkers; ++i) {
            const QString id = runner.submitTask(plan, makeReq(), 5000);
            QVERIFY(!id.isEmpty());
        }
        for (int i = 0; i < kWorkers; ++i) {
            QVERIFY(backend->gates[static_cast<size_t>(i)]->waitUntilStarted(2000));
        }

        // Single 80 ms budget across 3 blocked workers (per-worker wait would take >= 240 ms)
        QElapsedTimer timer;
        timer.start();
        runner.shutdown(80);
        const qint64 elapsedMs = timer.elapsed();
        QVERIFY2(elapsedMs < 220, qPrintable(QStringLiteral("Shutdown took %1 ms (expected single shared deadline)").arg(elapsedMs)));
        QVERIFY(reaper.pendingCount() >= kWorkers);

        // Release all workers -> reaper cleans up all 3 without terminate()
        for (int i = 0; i < kWorkers; ++i) {
            backend->gates[static_cast<size_t>(i)]->release();
        }
        QTRY_VERIFY_WITH_TIMEOUT(reaper.reapedCount() >= reapedBefore + kWorkers, 3000);
        QCOMPARE(reaper.pendingCount(), 0);
    }

    // MG-4: Cancelling a queued task succeeds even when backend has supportsCancel == false
    void testCancelQueuedTaskWhenBackendDoesNotSupportCancel()
    {
        auto backend = std::make_shared<ControlledGateBackend>();
        backend->caps.supportsCancel = false;
        backend->firstCallGate = std::make_shared<Gate>();
        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);

        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), makeModel(), reg, makeHw());
        QVERIFY(plan.isValid());

        ZepicaAsyncRunner runner(&reg);
        runner.setMaxConcurrentTasks(1);

        const QString t1 = runner.submitTask(plan, makeReq(), 5000);
        QVERIFY(backend->firstCallGate->waitUntilStarted(2000));
        const QString t2 = runner.submitTask(plan, makeReq(), 5000);
        QCOMPARE(runner.taskState(t2), ZepicaTaskState::Queued);

        int t2TerminalCount = 0;
        connect(&runner, &ZepicaAsyncRunner::taskFinished, this,
                [&](const ZepicaTaskResult &res) {
            if (res.taskId == t2) {
                t2TerminalCount += 1;
            }
        });

        QString reason;
        QVERIFY(runner.cancelTask(t2, &reason));
        QCOMPARE(runner.taskState(t2), ZepicaTaskState::Cancelled);
        QCOMPARE(t2TerminalCount, 1);
        QCOMPARE(runner.queuedTaskCount(), 0);
        QCOMPARE(runner.taskState(t1), ZepicaTaskState::Running);

        backend->firstCallGate->release();
        ZepicaTaskResult r1;
        QVERIFY(runner.waitForTask(t1, r1, 3000));
        QCOMPARE(r1.finalState, ZepicaTaskState::Succeeded);
        QCOMPARE(backend->callCount.load(), 1); // t2 was never executed on backend
        QCOMPARE(t2TerminalCount, 1);           // terminal signal emitted strictly once
    }

    // MG-5: Submissions after shutdown() are rejected without affecting prior tasks or Reaper
    void testSubmitAfterShutdownRejected()
    {
        auto backend = std::make_shared<ControlledGateBackend>();
        backend->firstCallGate = std::make_shared<Gate>();
        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);

        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), makeModel(), reg, makeHw());
        QVERIFY(plan.isValid());

        auto &reaper = ZepicaWorkerReaper::instance();
        const int reapedBefore = reaper.reapedCount();

        ZepicaAsyncRunner runner(&reg);
        const QString t1 = runner.submitTask(plan, makeReq(), 5000);
        QVERIFY(backend->firstCallGate->waitUntilStarted(2000));

        runner.shutdown(30);
        QCOMPARE(runner.taskState(t1), ZepicaTaskState::Cancelled);
        QVERIFY(reaper.pendingCount() >= 1);

        QString err1;
        const QString rejected1 = runner.submitTask(plan, makeReq(), 5000, &err1);
        QVERIFY(rejected1.isEmpty());
        QVERIFY(!err1.isEmpty());

        QString err2;
        const QString rejected2 = runner.submitTask(plan, makeReq(), 5000, &err2);
        QVERIFY(rejected2.isEmpty());
        QVERIFY(!err2.isEmpty());

        QCOMPARE(backend->callCount.load(), 1);
        QCOMPARE(runner.taskState(t1), ZepicaTaskState::Cancelled);

        backend->firstCallGate->release();
        QTRY_VERIFY_WITH_TIMEOUT(reaper.reapedCount() > reapedBefore, 3000);
        QCOMPARE(reaper.pendingCount(), 0);
    }

    // MG-1 (Deterministic Case 1): Thread finished BEFORE adopt()
    void testReaperDeterministicAlreadyFinishedBeforeAdopt()
    {
        auto &reaper = ZepicaWorkerReaper::instance();
        const int reapedBefore = reaper.reapedCount();

        QThread *t = QThread::create([]() {});
        QPointer<QThread> guard(t);
        t->start();
        QVERIFY(t->wait(2000));
        QVERIFY(!t->isRunning());

        reaper.adopt(guard);
        QCOMPARE(reaper.pendingCount(), 0);
        QCOMPARE(reaper.reapedCount(), reapedBefore + 1);

        // Drain event loop so deleteLater() runs and any stray queued signal would have fired
        QCoreApplication::processEvents();
        QTest::qWait(20);
        QCOMPARE(reaper.reapedCount(), reapedBefore + 1);
        QCOMPARE(reaper.pendingCount(), 0);
        QVERIFY(guard.isNull()); // deleteLater() destroyed QThread safely
    }

    // MG-1 (Deterministic Case 2): Thread finishes AFTER connect(&QThread::finished) and BEFORE isRunning() check
    void testReaperDeterministicFinishedBetweenConnectAndCheck()
    {
        auto &reaper = ZepicaWorkerReaper::instance();
        const int reapedBefore = reaper.reapedCount();
        auto gate = std::make_shared<Gate>();

        QThread *t = QThread::create([gate]() {
            gate->markStarted();
            gate->waitUntilReleased();
        });
        QPointer<QThread> guard(t);
        t->start();
        QVERIFY(gate->waitUntilStarted(2000));

        // Inject exact race timing: after connect() is live, release gate and wait until thread exits
        // BEFORE adoptForTesting() evaluates !thread->isRunning().
        bool hookRan = false;
        reaper.adoptForTesting(guard, [&]() {
            hookRan = true;
            gate->release();
            QVERIFY(t->wait(2000));
            QVERIFY(!t->isRunning());
        });

        QVERIFY(hookRan);
        // Synchronous fallback already finalized immediately
        QCOMPARE(reaper.pendingCount(), 0);
        QCOMPARE(reaper.reapedCount(), reapedBefore + 1);

        // Now deliver the queued QThread::finished signal: atomic once-guard MUST prevent double cleanup/count
        QCoreApplication::processEvents();
        QTest::qWait(20);
        QCOMPARE(reaper.reapedCount(), reapedBefore + 1);
        QCOMPARE(reaper.pendingCount(), 0);
        QVERIFY(guard.isNull()); // deleteLater() destroyed QThread safely
    }

    // MG-1 (Deterministic Case 3): Thread remains running AFTER connect() and isRunning(), finishes LATER
    void testReaperDeterministicFinishedAfterAdopt()
    {
        auto &reaper = ZepicaWorkerReaper::instance();
        const int reapedBefore = reaper.reapedCount();
        auto gate = std::make_shared<Gate>();

        QThread *t = QThread::create([gate]() {
            gate->markStarted();
            gate->waitUntilReleased();
        });
        QPointer<QThread> guard(t);
        t->start();
        QVERIFY(gate->waitUntilStarted(2000));

        reaper.adopt(guard);
        // Thread is still blocked -> must be tracked in pending and NOT reaped yet
        QCOMPARE(reaper.pendingCount(), 1);
        QCOMPARE(reaper.reapedCount(), reapedBefore);
        QVERIFY(!guard.isNull());

        // Release thread -> finishes later -> queued QThread::finished finalizes strictly once
        gate->release();
        QTRY_COMPARE_WITH_TIMEOUT(reaper.reapedCount(), reapedBefore + 1, 2000);
        QCOMPARE(reaper.pendingCount(), 0);
        QTest::qWait(20);
        QCOMPARE(reaper.reapedCount(), reapedBefore + 1);
        QVERIFY(guard.isNull()); // deleteLater() destroyed QThread safely
    }
};

QTEST_MAIN(ZepicaAsyncRunnerTest)
#include "ZepicaAsyncRunnerTest.moc"
