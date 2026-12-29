#pragma once

#include "IZepicaBackend.h"
#include "ProcessExecutionOwner.h"

#include <QByteArray>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QThread>
#include <QString>
#include <QStringList>
#include <QVector>

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <condition_variable>
#include <list>
#include <mutex>
#include <thread>
#include <vector>

class QObject;
class SdCppBackendTest;

namespace zethropol::zepica {

enum class ProcessLifecycleState {
    Running = 0,
    Terminating = 1,
    Killing = 2,
    Quarantined = 3, // Unreaped / D-state after SIGKILL + killWaitMs; physical slot stays Occupied!
    Exited = 4,
    Reaped = 5,
    CleanedUp = 6
};

QString processLifecycleStateToString(ProcessLifecycleState s);

/**
 * Process-lifetime, thread-safe physical process supervisor for local stable-diffusion.cpp children.
 *
 * Ownership & Qt thread-affinity model (SD6-R1):
 * - Never holds or touches `QProcess*` across threads (zero `moveToThread`, zero cross-thread QObject calls).
 * - Each `QProcess` lives strictly on its creating worker thread, whose QEventLoop stays alive until
 *   `QProcess::finished` fires (even if the process enters `Quarantined` state after SIGKILL), so Qt's
 *   `QProcess` (`forkfd`/`pidfd`) acts as the sole child reaper with 0 zombies and 0 FD leaks.
 * - Tracks physical resource/device occupancy (`Occupied` while Running/Terminating/Killing/Quarantined)
 *   independently of user-visible TimedOut/Cancelled states; a device occupied by an unreaped/quarantined
 *   process cannot be reused until OS child reaping and QProcess cleanup complete.
 */
class ZepicaProcessSupervisor {
public:
    struct TrackedProcessInfo {
        uint64_t trackingId = 0;
        qint64 pid = 0;
        QString deviceKey;
        ProcessLifecycleState state = ProcessLifecycleState::Running;
    };

    // Phase 1 lifecycle: supervisor is the strong owner of the QThread QObject. The record keeps
    // only weak QPointer observers of owner/thread and lives until QThread::finished.
    // Creates the QThread, starts it and constructs the owner on that thread. Returned pointer
    // is a weak handle (valid until owner deleteLater runs on its own thread).
    ProcessExecutionOwner *attachOwner(uint64_t trackingId, const QString &workingDirectory,
                                       const QProcessEnvironment &environment);
    // Test observation hook; thread is still owned by the supervisor.
    // Hands physical cleanup to a supervisor-owned finalizer; record/reservation persist until
    // QThread::finished. Safe to call once the logical worker no longer needs the process.
    void detachCleanup(uint64_t trackingId);
    // Shutdown protocol: waits up to timeoutMs for all detached finalizers to complete (physical
    // processes exited, QThreads finished, reservations released) and joins them. Never kills or
    // destroys a running QThread/QProcess. Returns true when nothing is left pending. If a child
    // survives the timeout, its finalizer stays alive (still owning QThread + reservation) and is
    // reported by pendingFinalizerCount(); it is never silently dropped. Idempotent.
    // With killGraceMs > 0, a finalizer still pending after timeoutMs triggers a controlled kill:
    // killProcess() is queued onto each live owner's own thread (affinity respected); the normal
    // Phase 1 order then runs (QProcess destroyed -> owner destroyed -> QThread::quit -> finished ->
    // record/reservation released -> QThread QObject deleted). The result is never reported as clean
    // unless every finalizer completed; see lastShutdownReport().
    struct ShutdownReport {
        bool clean = true;
        int killRequested = 0;     // owners that were asked to kill their child
        int pendingFinalizers = 0; // finalizers still alive after all waits
        QString error;             // non-empty when !clean
    };
    bool shutdown(int timeoutMs, int killGraceMs = 0);
    ShutdownReport lastShutdownReport() const;
    int pendingFinalizerCount() const;
    QThread *threadForTesting(uint64_t trackingId) const;

    static ZepicaProcessSupervisor &instance();

    uint64_t registerSpawnedProcess(qint64 pid, const QString &deviceKey);
    void updateProcessState(uint64_t trackingId, ProcessLifecycleState newState, qint64 pid = 0);
    void markReapedAndCleanedUp(uint64_t trackingId);

    int activePhysicalProcessCount() const;
    int quarantinedProcessCount() const;
    int cleanedUpProcessCount() const;
    bool isDeviceOccupied(const QString &deviceKey) const;
    TrackedProcessInfo processInfo(uint64_t trackingId) const;

private:
    ZepicaProcessSupervisor() = default;
    ~ZepicaProcessSupervisor() = default;

    struct Finalizer {
        std::thread thread;
        bool done = false;
    };
    void reapFinishedFinalizersLocked(std::vector<std::thread> &toJoin);
    static void shutdownAtExit();

    std::list<Finalizer> m_finalizers; // guarded by m_mutex
    std::condition_variable m_finalizerCv;
    bool m_shuttingDown = false;
    ShutdownReport m_lastReport;
    mutable std::mutex m_mutex;
    uint64_t m_nextId = 1;
    struct ProcessRecord {
        TrackedProcessInfo info;
        QThread *thread = nullptr;                 // strong owner: supervisor
        QPointer<ProcessExecutionOwner> owner;     // weak observer only
        bool threadFinished = false;
        bool ownerAlive = false;                   // guarded by m_mutex; cleared in owner's destroyed
        bool finalizing = false;
    };
    std::map<uint64_t, ProcessRecord> m_active;
    int m_cleanedUpCount = 0;
};

enum class SdCppVersionStatus {
    Unknown = 0,
    Verified = 1
};

enum class ModelArchitectureCompatibility {
    Compatible = 0,
    Unknown = 1,
    Unsupported = 2
};

QString modelArchitectureCompatibilityToString(ModelArchitectureCompatibility c);

enum class ExecutableSource {
    None = 0,
    ExplicitConfig = 1,
    EnvironmentOverride = 2,
    PathDiscovery = 3
};

QString executableSourceToString(ExecutableSource src);

struct ExecutableIdentity {
    QString rawPath;
    QString canonicalPath;
    ExecutableSource source = ExecutableSource::None;
    uint64_t deviceId = 0;
    uint64_t inode = 0;
    qint64 fileSize = -1;
    int64_t mtimeSec = 0;
    int64_t mtimeNsec = 0;
    int64_t ctimeSec = 0;
    int64_t ctimeNsec = 0;
    uint32_t fileMode = 0;
    QByteArray sha256Hex;
    bool statValid = false;
};

struct SdCppCliContract {
    bool validSignature = false;
    bool hasModelFlag = false;
    bool hasDiffusionModelFlag = false;
    bool hasPromptFlag = false;
    bool hasNegativePromptFlag = false;
    bool hasOutputFlag = false;
    bool hasWidthFlag = false;
    bool hasHeightFlag = false;
    bool hasStepsFlag = false;
    bool hasCfgScaleFlag = false;
    bool hasGuidanceFlag = false;
    bool hasSeedFlag = false;
    bool hasRefImageFlag = false;
    bool hasUpscaleModelFlag = false;
    bool hasSamplingMethodFlag = false;
    bool hasSchedulerFlag = false;
    bool hasVaeFlag = false;
    bool hasClipLFlag = false;
    bool hasClipGFlag = false;
    bool hasT5xxlFlag = false;
    bool hasControlNetFlag = false;
    bool hasLoraDirFlag = false;
    bool hasOffloadToCpuFlag = false;
    bool hasClipOnCpuFlag = false;
    bool hasVaeOnCpuFlag = false;
    bool hasVaeTilingFlag = false;
    bool hasBackendFlag = false;       // --backend
    bool hasParamsBackendFlag = false; // --params-backend
    bool hasListDevicesFlag = false;   // --list-devices
};

struct SdCppDiscoveredDevice {
    QString cliDeviceName;
    QString description;
    BackendDeviceDescriptor descriptor;
};

struct SdCppProbeSnapshot {
    bool probed = false;
    CapabilityState state = CapabilityState::Unknown;
    ExecutableIdentity executable;
    QString version;
    SdCppVersionStatus versionStatus = SdCppVersionStatus::Unknown;
    QString detail;
    QStringList runtimeComputeBackends;
    SdCppCliContract cli;
    QVector<SdCppDiscoveredDevice> discoveredDevices;
};

enum class VaeExecutionStrategy {
    GpuDirect = 0,
    GpuTiled = 1,
    CpuOffload = 2,
    CpuOffloadTiled = 3,
    Unsupported = 4
};

struct VaeSafetyDecision {
    VaeExecutionStrategy strategy = VaeExecutionStrategy::GpuDirect;
    qint64 estimatedVaeDecodeVramMb = 0;
    qint64 availableVramMb = -1;
    bool vramReliable = false;
    bool useVaeTiling = false;
    bool useCpuVae = false;
    QString reason;
};

struct SdCppOutputAnalysis {
    bool memoryPrecheckExceeded = false;
    QString memoryPrecheckDetail;
    bool gpuResetOrDeviceLossDetected = false;
    QString gpuErrorSignal;
};

class SdCppBackend : public IZepicaBackend {
public:
    static constexpr int kDefaultTerminateGraceMs = 400;
    static constexpr int kDefaultKillWaitMs = 1000;

    explicit SdCppBackend(const QString &modelsDir,
                          const QString &executablePathOverride = QString(),
                          bool strictMode = false,
                          int terminateGraceMs = kDefaultTerminateGraceMs,
                          int killWaitMs = kDefaultKillWaitMs);
    ~SdCppBackend() override = default;

    QString modelsDir() const;
    QString configuredExecutablePath() const;
    bool strictMode() const;
    void setQuarantineTimeoutMs(int timeoutMs);

    static QStringList defaultSystemSearchPaths();
    static ExecutableIdentity resolveCandidateExecutable(
        const QString &overridePath = QString(),
        const QStringList &systemSearchPaths = defaultSystemSearchPaths());
    static bool captureExecutableIdentity(const QString &rawPath, ExecutableSource source, ExecutableIdentity &outIdentity);
    static bool verifyExecutableIdentityUnchanged(const ExecutableIdentity &expected, QString *errorOut = nullptr);

    static SdCppCliContract parseHelpOutput(const QString &helpText);
    static QString buildKontextReferencePrompt(const QString &clipPrompt,
                                               const StyleProfile &profile,
                                               bool isLogoIntent);
    static QString prepareReferenceImageForKontext(const QString &sourcePath,
                                                   const QString &outputDir);
    static QImage applyBorderConnectedBgRemoval(const QImage &source);
    static QImage applyMaskedOuterPreservation(const QImage &generated,
                                               const QImage &initImage,
                                               const QImage &maskImage,
                                               bool fitGeneratedIntoMaskBounds = false,
                                               int overlayScalePct = 64);
    static VaeSafetyDecision evaluateVaeSafetyDecision(const ModelCatalogEntry &model,
                                                       const GenerationRequest &request,
                                                       const GenerationExecutionPlan &plan,
                                                       const SdCppCliContract &cli);
    static SdCppOutputAnalysis analyzeBackendOutput(const QByteArray &stdoutBytes,
                                                    const QByteArray &stderrBytes);
    static QVector<SdCppDiscoveredDevice> parseDeviceListOutput(const QString &backendId,
                                                                const QString &listOutput);
    static QStringList deriveRuntimeBackendsFromDevices(const QVector<SdCppDiscoveredDevice> &devices);

    static bool validateModelFileHeader(const QString &filePath, const QString &extLower, QString *reasonOut = nullptr);
    static int parseProgressPercent(const QString &rawChunk, int &lastPercentInOut);

    ModelArchitectureCompatibility evaluateArchitectureCompatibility(const ModelCatalogEntry &model,
                                                                     const SdCppProbeSnapshot &snap,
                                                                     QString *detailOut = nullptr) const;

    void refreshProbeAsync(std::function<void(const SdCppProbeSnapshot &)> callback = nullptr,
                           QObject *receiver = nullptr,
                           int timeoutMs = 3000);

    SdCppProbeSnapshot cachedProbeSnapshot() const;

    bool buildCliArguments(const GenerationExecutionPlan &plan,
                           const GenerationRequest &request,
                           const ModelCatalogEntry &model,
                           const QString &outputPngPath,
                           QStringList &outArgs,
                           QString *matchedCliDeviceOut = nullptr,
                           QString *errorOut = nullptr) const;

    void setModelCatalog(const QVector<ModelCatalogEntry> &catalog);

    // IZepicaBackend interface
    QString backendId() const override;
    QString displayName() const override;
    BackendProbeResult probe() const override;
    QVector<BackendDeviceDescriptor> discoverDevices() const override;
    BackendCapabilities capabilities() const override;

    bool validateModelCompatibility(const ModelCatalogEntry &model,
                                    const GenerationRequest &request,
                                    const BackendDeviceDescriptor &device,
                                    QString *reasonOut = nullptr) const override;

    ResourceEstimateBreakdown estimatedResourceUsage(const ModelCatalogEntry &model,
                                                     const GenerationRequest &request,
                                                     const BackendDeviceDescriptor &device) const override;

    BackendExecutionResult executePlan(const GenerationExecutionPlan &plan,
                                       const GenerationRequest &request,
                                       const std::atomic_bool &cancelRequested,
                                       const std::function<void(int)> &onProgress) override;

private:
    friend class ::SdCppBackendTest;

    struct Waiter {
        QPointer<QObject> receiver;
        bool hasReceiver = false;
        std::function<void(const SdCppProbeSnapshot &)> callback;
    };

    struct SharedState {
        std::mutex mutex;
        SdCppProbeSnapshot snapshot;
        QVector<ModelCatalogEntry> catalog;
        bool inFlight = false;
        std::vector<Waiter> waiters;
    };

    void setSuppressSigkillForTesting(bool suppress);

    bool validateModelFilesAndLicenses(const ModelCatalogEntry &model,
                                       bool strict,
                                       const SdCppCliContract &cli,
                                       QString *primaryModelPathOut,
                                       QStringList *extraComponentArgsOut,
                                       QString *reasonOut) const;

    QString m_modelsDir;
    QString m_executableOverride;
    bool m_strictMode = false;
    int m_terminateGraceMs = kDefaultTerminateGraceMs;
    int m_killWaitMs = kDefaultKillWaitMs;
    int m_quarantineTimeoutMs = 30000;
    std::atomic_bool m_suppressSigkillForTesting{false};
    std::shared_ptr<SharedState> m_state;
};

} // namespace zethropol::zepica
