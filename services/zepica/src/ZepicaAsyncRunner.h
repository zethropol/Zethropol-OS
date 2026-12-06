#pragma once

#include "IZepicaBackend.h"
#include "ZepicaBackendRegistry.h"
#include "ZepicaResourcePlanner.h"

#include <QImage>
#include <QObject>
#include <QPointer>
#include <QString>

#include <atomic>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

class QThread;
class QTimer;

namespace zethropol::zepica {

enum class ZepicaTaskState {
    Queued = 0,
    Preparing = 1,
    Running = 2,
    Cancelling = 3,
    Succeeded = 4,
    Failed = 5,
    Cancelled = 6,
    TimedOut = 7,
    Quarantined = 8
};

QString zepicaTaskStateToString(ZepicaTaskState state);
bool isTerminalTaskState(ZepicaTaskState state);

struct ZepicaTaskResult {
    QString taskId;
    ZepicaTaskState finalState = ZepicaTaskState::Failed;
    bool isRealModelInference = false;
    bool modelComponentsVerified = false;
    bool inferenceProcessSucceeded = false;
    bool pngArtifactValid = false;
    bool isTestFixture = false;
    QString modelId;
    QString modelVersion;
    QString artifactSha256;
    QString evidenceSource;
    QByteArray pngBytes;
    QImage image;
    QString errorMessage;
    qint64 peakVramMb = -1;
    qint64 peakRamMb = -1;
    DiagnosticRecord diagnostics;
    bool diagnosticsPersisted = false;
    QString diagnosticsError;
};

/**
 * Process-lifetime reaper for worker QThreads that outlive ZepicaAsyncRunner::shutdown().
 *
 * Ownership & safety:
 * - Intentionally allocated on the heap (leaky singleton) so it outlives any Runner/Engine.
 * - Never calls QThread::terminate() and never destroys a running QThread.
 * - Adopted threads are cleaned up via QObject::deleteLater() once QThread::finished fires.
 * - OS-level uninterruptible D-state threads cannot be forcibly terminated from user-space;
 *   adopting them prevents UAF and "QThread: Destroyed while thread is still running".
 */
class ZepicaWorkerReaper : public QObject {
    Q_OBJECT

public:
    static ZepicaWorkerReaper &instance();

    void adopt(QPointer<QThread> thread);
    // Test-only seam: invokes afterConnectHook between connecting QThread::finished and checking isRunning().
    void adoptForTesting(QPointer<QThread> thread, const std::function<void()> &afterConnectHook);
    int pendingCount() const;
    int reapedCount() const;

private:
    explicit ZepicaWorkerReaper(QObject *parent = nullptr);
    ~ZepicaWorkerReaper() override = default;

    mutable std::mutex m_mutex;
    std::vector<QPointer<QThread>> m_pending;
    std::atomic<int> m_reapedCount{0};
};

/**
 * Asynchronous task execution backbone for ZEPICA.
 *
 * Ownership & lifecycle rules:
 * - Accepts only immutable GenerationExecutionPlan created by ZepicaResourcePlanner / ZepicaEngine.
 * - Never re-selects backends or devices.
 * - Runs backend executePlan() on dedicated worker threads (never on the GUI main thread).
 * - Separates user-visible terminal task state (e.g. TimedOut) from physical worker completion:
 *   concurrency slots and resource reservations are held until the worker thread actually exits.
 * - Uses a mutex-guarded RunnerLifetime token so worker callbacks can never cause use-after-free
 *   even if ZepicaAsyncRunner is destroyed while a worker is still running.
 * - Uses an independent ZEPICA shutdown budget (kDefaultShutdownBudgetMs = 2500 ms) governed by
 *   a single monotonic QElapsedTimer deadline; any worker still running after budget expiry is
 *   handed off to ZepicaWorkerReaper.
 */
class ZepicaAsyncRunner : public QObject {
    Q_OBJECT

public:
    static constexpr int kDefaultShutdownBudgetMs = 2500;

    explicit ZepicaAsyncRunner(const ZepicaBackendRegistry *registry, QObject *parent = nullptr);
    ~ZepicaAsyncRunner() override;

    int maxConcurrentTasks() const;
    void setMaxConcurrentTasks(int limit);

    int activeTaskCount() const;
    int runningWorkerCount() const;
    int queuedTaskCount() const;

    // Submits a task using an immutable plan. Returns empty taskId if plan is invalid or shutting down.
    QString submitTask(const GenerationExecutionPlan &plan,
                       const GenerationRequest &request,
                       int timeoutMs = 0,
                       QString *errorOut = nullptr);

    // Requests user cancellation for a specific task. Returns false (with reasonOut) if the
    // backend does not support cancellation or the task is not cancellable.
    bool cancelTask(const QString &taskId, QString *reasonOut = nullptr);

    ZepicaTaskState taskState(const QString &taskId) const;
    bool hasTaskResult(const QString &taskId) const;
    ZepicaTaskResult taskResult(const QString &taskId) const;
    void setDiagnosticsPersistence(const QString &taskId, bool persisted, const QString &error);

    // GUI-free blocking helper for CLI usage (runs a local QEventLoop until task reaches terminal state).
    bool waitForTask(const QString &taskId, ZepicaTaskResult &outResult, int maxWaitMs = 60000);

    // Controlled shutdown using a single monotonic deadline budget.
    void shutdown(int budgetMs = kDefaultShutdownBudgetMs);

signals:
    void taskStateChanged(const QString &taskId, ZepicaTaskState state);
    void taskProgressChanged(const QString &taskId, int percent);
    void taskFinished(const ZepicaTaskResult &result);

private:
    struct RunnerLifetime {
        std::mutex mutex;
        ZepicaAsyncRunner *runner = nullptr;
    };

    struct TaskEntry {
        QString taskId;
        GenerationExecutionPlan plan;
        GenerationRequest request;
        int timeoutMs = 0;
        bool supportsCancel = false;
        ZepicaTaskState state = ZepicaTaskState::Queued;
        std::shared_ptr<std::atomic_bool> cancelRequested;
        std::shared_ptr<std::atomic_bool> timedOut;
        std::shared_ptr<std::atomic_bool> terminalReached;
        QPointer<QThread> workerThread;
        QPointer<QTimer> timeoutTimer;
    };

    void pumpQueue();
    void startTask(std::shared_ptr<TaskEntry> entry);
    void finishTask(const std::shared_ptr<TaskEntry> &entry,
                    ZepicaTaskState terminalState,
                    const QImage &image,
                    const QString &errorMessage,
                    qint64 peakVramMb,
                    qint64 peakRamMb,
                    const BackendExecutionResult *backendEvidence = nullptr);
    void onWorkerPhysicallyFinished(const QString &taskId);
    void setTaskState(const std::shared_ptr<TaskEntry> &entry, ZepicaTaskState newState);

    const ZepicaBackendRegistry *m_registry = nullptr;
    std::shared_ptr<RunnerLifetime> m_lifetime;
    int m_maxConcurrentTasks = 1;
    bool m_shuttingDown = false;
    std::deque<std::shared_ptr<TaskEntry>> m_queue;
    std::map<QString, std::shared_ptr<TaskEntry>> m_active;         // Non-terminal tasks
    std::map<QString, std::shared_ptr<TaskEntry>> m_runningWorkers; // Physically running workers holding slots
    std::map<QString, ZepicaTaskState> m_states;
    std::map<QString, ZepicaTaskResult> m_results;
};

} // namespace zethropol::zepica
