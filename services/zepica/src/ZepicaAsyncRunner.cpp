#include "ZepicaAsyncRunner.h"

#include <QElapsedTimer>
#include <QEventLoop>
#include <QMetaObject>
#include <QThread>
#include <QTimer>
#include <QUuid>

#include <algorithm>

namespace zethropol::zepica {

QString zepicaTaskStateToString(ZepicaTaskState state)
{
    switch (state) {
    case ZepicaTaskState::Queued: return QStringLiteral("Queued");
    case ZepicaTaskState::Preparing: return QStringLiteral("Preparing");
    case ZepicaTaskState::Running: return QStringLiteral("Running");
    case ZepicaTaskState::Cancelling: return QStringLiteral("Cancelling");
    case ZepicaTaskState::Succeeded: return QStringLiteral("Succeeded");
    case ZepicaTaskState::Failed: return QStringLiteral("Failed");
    case ZepicaTaskState::Cancelled: return QStringLiteral("Cancelled");
    case ZepicaTaskState::TimedOut: return QStringLiteral("TimedOut");
    case ZepicaTaskState::Quarantined: return QStringLiteral("Quarantined (process still active)");
    }
    return QStringLiteral("Unknown");
}

bool isTerminalTaskState(ZepicaTaskState state)
{
    return state == ZepicaTaskState::Succeeded
        || state == ZepicaTaskState::Failed
        || state == ZepicaTaskState::Cancelled
        || state == ZepicaTaskState::TimedOut;
}

// --- ZepicaWorkerReaper ---

ZepicaWorkerReaper &ZepicaWorkerReaper::instance()
{
    // Intentional leaky heap singleton: outlives any Runner/Engine without static destruction races.
    static ZepicaWorkerReaper *s_instance = new ZepicaWorkerReaper(nullptr);
    return *s_instance;
}

ZepicaWorkerReaper::ZepicaWorkerReaper(QObject *parent)
    : QObject(parent)
{
}

void ZepicaWorkerReaper::adopt(QPointer<QThread> thread)
{
    adoptForTesting(thread, nullptr);
}

void ZepicaWorkerReaper::adoptForTesting(QPointer<QThread> thread,
                                         const std::function<void()> &afterConnectHook)
{
    if (!thread) {
        return;
    }

    auto finalized = std::make_shared<std::atomic_bool>(false);
    auto finalize = [this, thread, finalized]() {
        if (finalized->exchange(true)) {
            return;
        }
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_pending.erase(
                std::remove_if(m_pending.begin(), m_pending.end(),
                               [&](const QPointer<QThread> &p) { return !p || p == thread; }),
                m_pending.end());
        }
        m_reapedCount.fetch_add(1);
        if (thread) {
            thread->deleteLater();
        }
    };

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_pending.push_back(thread);
    }

    // Connect BEFORE checking isRunning() so QThread::finished can never be missed in the
    // window between isRunning() and connect(). The atomic `finalized` guard guarantees
    // strictly-once cleanup and accounting if both paths observe completion.
    QThread *raw = thread.data();
    connect(raw, &QThread::finished, this, [finalize]() {
        finalize();
    }, Qt::QueuedConnection);

    if (afterConnectHook) {
        afterConnectHook();
    }

    if (!thread || !thread->isRunning()) {
        finalize();
    }
}

int ZepicaWorkerReaper::pendingCount() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    int count = 0;
    for (const auto &p : m_pending) {
        if (p && p->isRunning()) {
            count += 1;
        }
    }
    return count;
}

int ZepicaWorkerReaper::reapedCount() const
{
    return m_reapedCount.load();
}

// --- ZepicaAsyncRunner ---

ZepicaAsyncRunner::ZepicaAsyncRunner(const ZepicaBackendRegistry *registry, QObject *parent)
    : QObject(parent)
    , m_registry(registry)
    , m_lifetime(std::make_shared<RunnerLifetime>())
{
    m_lifetime->runner = this;
}

ZepicaAsyncRunner::~ZepicaAsyncRunner()
{
    shutdown(kDefaultShutdownBudgetMs);
    // Sever lifetime link under mutex before QObject destruction so no worker can post to `this`.
    std::lock_guard<std::mutex> lock(m_lifetime->mutex);
    m_lifetime->runner = nullptr;
}

int ZepicaAsyncRunner::maxConcurrentTasks() const
{
    return m_maxConcurrentTasks;
}

void ZepicaAsyncRunner::setMaxConcurrentTasks(int limit)
{
    m_maxConcurrentTasks = std::max(1, limit);
    pumpQueue();
}

int ZepicaAsyncRunner::activeTaskCount() const
{
    return static_cast<int>(m_active.size());
}

int ZepicaAsyncRunner::runningWorkerCount() const
{
    return static_cast<int>(m_runningWorkers.size());
}

int ZepicaAsyncRunner::queuedTaskCount() const
{
    return static_cast<int>(m_queue.size());
}

QString ZepicaAsyncRunner::submitTask(const GenerationExecutionPlan &plan,
                                      const GenerationRequest &request,
                                      int timeoutMs,
                                      QString *errorOut)
{
    if (m_shuttingDown) {
        if (errorOut) *errorOut = QStringLiteral("Runner kapanıyor; yeni görev kabul edilmiyor.");
        return {};
    }
    if (!plan.isValid()) {
        if (errorOut) {
            *errorOut = plan.errorMessage().isEmpty()
                ? QStringLiteral("Geçersiz yürütme planı; görev başlatılamaz.")
                : plan.errorMessage();
        }
        return {};
    }

    auto entry = std::make_shared<TaskEntry>();
    entry->taskId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    entry->plan = plan;
    entry->request = request;
    entry->timeoutMs = std::max(0, timeoutMs);
    entry->state = ZepicaTaskState::Queued;
    entry->cancelRequested = std::make_shared<std::atomic_bool>(false);
    entry->timedOut = std::make_shared<std::atomic_bool>(false);
    entry->terminalReached = std::make_shared<std::atomic_bool>(false);

    m_states[entry->taskId] = ZepicaTaskState::Queued;
    m_queue.push_back(entry);
    emit taskStateChanged(entry->taskId, ZepicaTaskState::Queued);

    pumpQueue();
    return entry->taskId;
}

bool ZepicaAsyncRunner::cancelTask(const QString &taskId, QString *reasonOut)
{
    // Queued tasks have not started on any backend yet and can always be cancelled safely.
    for (auto it = m_queue.begin(); it != m_queue.end(); ++it) {
        if ((*it)->taskId == taskId) {
            auto entry = *it;
            m_queue.erase(it);
            entry->cancelRequested->store(true);
            setTaskState(entry, ZepicaTaskState::Cancelling);
            finishTask(entry, ZepicaTaskState::Cancelled, QImage(),
                       QStringLiteral("Görev kullanıcı tarafından iptal edildi."), -1, -1);
            return true;
        }
    }

    auto it = m_active.find(taskId);
    if (it == m_active.end()) {
        if (reasonOut) *reasonOut = QStringLiteral("İptal edilecek aktif görev bulunamadı.");
        return false;
    }
    auto entry = it->second;
    if (entry->terminalReached->load()) {
        if (reasonOut) *reasonOut = QStringLiteral("Görev zaten sonlanmış.");
        return false;
    }
    if (!entry->supportsCancel) {
        if (reasonOut) {
            *reasonOut = QStringLiteral("Backend (%1) kullanıcı iptalini desteklemiyor.")
                             .arg(entry->plan.backendId());
        }
        return false;
    }

    entry->cancelRequested->store(true);
    setTaskState(entry, ZepicaTaskState::Cancelling);
    return true;
}

ZepicaTaskState ZepicaAsyncRunner::taskState(const QString &taskId) const
{
    const auto it = m_states.find(taskId);
    return (it != m_states.end()) ? it->second : ZepicaTaskState::Failed;
}

bool ZepicaAsyncRunner::hasTaskResult(const QString &taskId) const
{
    return m_results.find(taskId) != m_results.end();
}

ZepicaTaskResult ZepicaAsyncRunner::taskResult(const QString &taskId) const
{
    const auto it = m_results.find(taskId);
    return (it != m_results.end()) ? it->second : ZepicaTaskResult{};
}

void ZepicaAsyncRunner::setDiagnosticsPersistence(const QString &taskId, bool persisted, const QString &error)
{
    auto it = m_results.find(taskId);
    if (it == m_results.end()) return;
    it->second.diagnosticsPersisted = persisted;
    it->second.diagnosticsError = error;
}

bool ZepicaAsyncRunner::waitForTask(const QString &taskId, ZepicaTaskResult &outResult, int maxWaitMs)
{
    if (hasTaskResult(taskId)) {
        outResult = taskResult(taskId);
        return true;
    }
    if (m_states.find(taskId) == m_states.end()) {
        return false;
    }

    QEventLoop loop;
    QTimer guard;
    guard.setSingleShot(true);
    bool gotResult = false;

    const auto conn = connect(this, &ZepicaAsyncRunner::taskFinished, &loop,
                              [&](const ZepicaTaskResult &res) {
        if (res.taskId == taskId) {
            outResult = res;
            gotResult = true;
            loop.quit();
        }
    });
    connect(&guard, &QTimer::timeout, &loop, &QEventLoop::quit);
    if (maxWaitMs > 0) {
        guard.start(maxWaitMs);
    }
    loop.exec();
    disconnect(conn);
    return gotResult;
}

void ZepicaAsyncRunner::shutdown(int budgetMs)
{
    if (m_shuttingDown && m_runningWorkers.empty() && m_active.empty() && m_queue.empty()) {
        return;
    }
    m_shuttingDown = true;

    QElapsedTimer deadline;
    deadline.start();
    const qint64 budget = std::max<qint64>(0, budgetMs);

    // Cancel all queued tasks immediately
    while (!m_queue.empty()) {
        auto entry = m_queue.front();
        m_queue.pop_front();
        entry->cancelRequested->store(true);
        finishTask(entry, ZepicaTaskState::Cancelled, QImage(),
                   QStringLiteral("Uygulama kapanışı nedeniyle iptal edildi."), -1, -1);
    }

    // Signal best-effort cancellation to all physically running workers
    std::vector<QPointer<QThread>> threadsToWait;
    std::vector<std::shared_ptr<TaskEntry>> workers;
    for (auto &kv : m_runningWorkers) {
        workers.push_back(kv.second);
    }
    for (auto &entry : workers) {
        entry->cancelRequested->store(true);
        if (entry->timeoutTimer) {
            entry->timeoutTimer->stop();
        }
        if (entry->workerThread) {
            threadsToWait.push_back(entry->workerThread);
        }
        if (!entry->terminalReached->load()) {
            finishTask(entry, ZepicaTaskState::Cancelled, QImage(),
                       QStringLiteral("Uygulama kapanışı nedeniyle iptal edildi."), -1, -1);
        }
    }

    // Wait within a single monotonic deadline across all running workers
    for (const QPointer<QThread> &th : threadsToWait) {
        if (!th || !th->isRunning()) {
            continue;
        }
        const qint64 remaining = budget - deadline.elapsed();
        if (remaining > 0) {
            th->wait(static_cast<unsigned long>(remaining));
        }
        if (th && th->isRunning()) {
            // Budget expired while worker is still running: hand off safely to process-lifetime reaper.
            ZepicaWorkerReaper::instance().adopt(th);
        }
    }

    m_runningWorkers.clear();
    m_active.clear();
}

void ZepicaAsyncRunner::pumpQueue()
{
    if (m_shuttingDown) {
        return;
    }
    // Concurrency slot is strictly governed by physically running workers (m_runningWorkers),
    // NOT merely user-visible non-terminal tasks (m_active).
    while (static_cast<int>(m_runningWorkers.size()) < m_maxConcurrentTasks && !m_queue.empty()) {
        auto entry = m_queue.front();
        m_queue.pop_front();
        startTask(entry);
    }
}

void ZepicaAsyncRunner::startTask(std::shared_ptr<TaskEntry> entry)
{
    m_active[entry->taskId] = entry;
    setTaskState(entry, ZepicaTaskState::Preparing);

    // Never re-select backend or device; strictly look up plan.backendId()
    std::shared_ptr<IZepicaBackend> backend = m_registry
        ? m_registry->findBackend(entry->plan.backendId())
        : nullptr;
    if (!backend) {
        finishTask(entry, ZepicaTaskState::Failed, QImage(),
                   QStringLiteral("Planda belirtilen backend bulunamadı: %1").arg(entry->plan.backendId()),
                   -1, -1);
        pumpQueue();
        return;
    }

    const BackendCapabilities caps = backend->capabilities();
    entry->supportsCancel = caps.supportsCancel;
    m_runningWorkers[entry->taskId] = entry;

    if (entry->timeoutMs > 0) {
        entry->timeoutTimer = new QTimer(this);
        entry->timeoutTimer->setSingleShot(true);
        connect(entry->timeoutTimer, &QTimer::timeout, this, [this, entry]() {
            if (entry->terminalReached->load()) {
                return;
            }
            entry->cancelRequested->store(true);
            entry->timedOut->store(true);
            setTaskState(entry, ZepicaTaskState::Cancelling);
        });
        entry->timeoutTimer->start(entry->timeoutMs);
    }

    const bool supportsProgress = caps.supportsProgress;
    const QString taskId = entry->taskId;
    const GenerationExecutionPlan immutablePlan = entry->plan;
    const GenerationRequest req = entry->request;
    auto cancelFlag = entry->cancelRequested;
    auto terminalFlag = entry->terminalReached;
    auto lifetime = m_lifetime;

    setTaskState(entry, ZepicaTaskState::Running);

    QThread *worker = QThread::create([lifetime, entry, backend, immutablePlan, req,
                                       cancelFlag, terminalFlag, supportsProgress, taskId]() {
        auto progressCb = [lifetime, taskId, terminalFlag, supportsProgress](int rawPercent) {
            if (!supportsProgress || terminalFlag->load()) {
                return;
            }
            if (rawPercent == -2) {
                std::lock_guard<std::mutex> lock(lifetime->mutex);
                if (!lifetime->runner) return;
                QMetaObject::invokeMethod(lifetime->runner, [lifetime, taskId]() {
                    std::lock_guard<std::mutex> innerLock(lifetime->mutex);
                    if (lifetime->runner) {
                        const auto it = lifetime->runner->m_active.find(taskId);
                        if (it != lifetime->runner->m_active.end()) {
                            lifetime->runner->setTaskState(it->second, ZepicaTaskState::Quarantined);
                        }
                    }
                }, Qt::QueuedConnection);
                return;
            }
            const int clamped = std::clamp(rawPercent, 0, 100);
            std::lock_guard<std::mutex> lock(lifetime->mutex);
            if (!lifetime->runner) {
                return;
            }
            QMetaObject::invokeMethod(lifetime->runner, [lifetime, taskId, terminalFlag, clamped]() {
                if (terminalFlag->load()) {
                    return;
                }
                std::lock_guard<std::mutex> innerLock(lifetime->mutex);
                if (!lifetime->runner) {
                    return;
                }
                emit lifetime->runner->taskProgressChanged(taskId, clamped);
            }, Qt::QueuedConnection);
        };

        const BackendExecutionResult res = backend->executePlan(
            immutablePlan, req, *cancelFlag, progressCb);

        std::lock_guard<std::mutex> lock(lifetime->mutex);
        if (!lifetime->runner) {
            return;
        }
        QMetaObject::invokeMethod(lifetime->runner, [lifetime, entry, res, cancelFlag, taskId]() {
            ZepicaAsyncRunner *r = nullptr;
            {
                std::lock_guard<std::mutex> innerLock(lifetime->mutex);
                r = lifetime->runner;
            }
            if (!r) {
                return;
            }
            if (!entry->terminalReached->load()) {
                if (entry->timedOut->load()) {
                    r->finishTask(entry, ZepicaTaskState::TimedOut, QImage(),
                                  QStringLiteral("Görev zaman aşımına uğradı (%1 ms).").arg(entry->timeoutMs),
                                  res.peakVramMb, res.peakRamMb, &res);
                } else if (res.cancelled || cancelFlag->load()) {
                    r->finishTask(entry, ZepicaTaskState::Cancelled, QImage(),
                                  res.errorMessage.isEmpty()
                                      ? QStringLiteral("Görev iptal edildi.")
                                      : res.errorMessage,
                                  res.peakVramMb, res.peakRamMb, &res);
                } else if (!res.success) {
                    r->finishTask(entry, ZepicaTaskState::Failed, QImage(),
                                  res.errorMessage.isEmpty()
                                      ? QStringLiteral("Backend yürütme hatası.")
                                      : res.errorMessage,
                                  res.peakVramMb, res.peakRamMb, &res);
                } else {
                    r->finishTask(entry, ZepicaTaskState::Succeeded, res.image, QString(),
                                  res.peakVramMb, res.peakRamMb, &res);
                }
            }
            r->onWorkerPhysicallyFinished(taskId);
        }, Qt::QueuedConnection);
    });

    entry->workerThread = worker;
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

void ZepicaAsyncRunner::finishTask(const std::shared_ptr<TaskEntry> &entry,
                                   ZepicaTaskState terminalState,
                                   const QImage &image,
                                   const QString &errorMessage,
                                   qint64 peakVramMb,
                                   qint64 peakRamMb,
                                   const BackendExecutionResult *backendEvidence)
{
    if (entry->terminalReached->exchange(true)) {
        return; // Terminal state emitted strictly once
    }
    if (entry->timeoutTimer) {
        entry->timeoutTimer->stop();
        entry->timeoutTimer->deleteLater();
        entry->timeoutTimer = nullptr;
    }
    m_active.erase(entry->taskId);

    entry->state = terminalState;
    m_states[entry->taskId] = terminalState;

    ZepicaTaskResult result;
    result.taskId = entry->taskId;
    result.finalState = terminalState;
    if (backendEvidence != nullptr) {
        result.modelComponentsVerified = backendEvidence->modelComponentsVerified;
        result.inferenceProcessSucceeded = backendEvidence->inferenceProcessSucceeded;
        result.pngArtifactValid = backendEvidence->pngArtifactValid;
        result.isTestFixture = backendEvidence->isTestFixture;
        result.modelId = backendEvidence->modelId.trimmed();
        result.modelVersion = backendEvidence->modelVersion.trimmed();
        result.artifactSha256 = backendEvidence->artifactSha256.trimmed().toLower();
        result.evidenceSource = backendEvidence->evidenceSource.trimmed();
        result.pngBytes = backendEvidence->pngBytes;
    }
    // Enforce all real-inference evidence criteria AND local-verified source
    // (remote HTTP self-attestation is never treated as cryptographically verified local inference)
    result.isRealModelInference = (terminalState == ZepicaTaskState::Succeeded)
        && (backendEvidence != nullptr)
        && backendEvidence->success
        && !backendEvidence->cancelled
        && !result.isTestFixture
        && backendEvidence->isRealModelInference
        && (result.evidenceSource == QStringLiteral("local-verified"))
        && result.modelComponentsVerified
        && result.inferenceProcessSucceeded
        && result.pngArtifactValid
        && !image.isNull()
        && (result.artifactSha256.size() == 64)
        && !result.modelId.isEmpty()
        && !result.modelVersion.isEmpty();
    result.image = image;
    result.errorMessage = errorMessage;
    result.peakVramMb = peakVramMb;
    result.peakRamMb = peakRamMb;
    if (backendEvidence != nullptr) {
        result.diagnostics = backendEvidence->diagnostics;
        result.diagnosticsPersisted = backendEvidence->diagnosticsPersisted;
        result.diagnosticsError = backendEvidence->diagnosticsError;
    }
    m_results[entry->taskId] = result;

    emit taskStateChanged(entry->taskId, terminalState);
    emit taskFinished(result);
}

void ZepicaAsyncRunner::onWorkerPhysicallyFinished(const QString &taskId)
{
    m_runningWorkers.erase(taskId);
    pumpQueue();
}

void ZepicaAsyncRunner::setTaskState(const std::shared_ptr<TaskEntry> &entry, ZepicaTaskState newState)
{
    if (entry->terminalReached->load() || entry->state == newState) {
        return;
    }
    entry->state = newState;
    m_states[entry->taskId] = newState;
    emit taskStateChanged(entry->taskId, newState);
}

} // namespace zethropol::zepica
