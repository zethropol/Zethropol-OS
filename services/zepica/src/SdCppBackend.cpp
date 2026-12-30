#include "SdCppBackend.h"
#include "LinuxHardwareProbe.h"
#include "ProcessExecutionOwner.h"
#include "ZepicaPipelineRouter.h"
#include "ZepicaResourcePlanner.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QPainter>
#include <QProcessEnvironment>
#include <QQueue>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QCoreApplication>
#include <QThread>
#include <thread>
#include <chrono>
#include <QTimer>
#include <QtEndian>

#include <algorithm>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

namespace zethropol::zepica {

namespace {

bool containsFlagToken(const QString &helpText, const QString &flag)
{
    const QString escaped = QRegularExpression::escape(flag);
    const QRegularExpression re(QStringLiteral("(^|[\\s,])%1([\\s,=<]|$)").arg(escaped),
                                QRegularExpression::MultilineOption);
    return re.match(helpText).hasMatch();
}

QProcessEnvironment buildControlledProcessEnvironment()
{
    const QProcessEnvironment sys = QProcessEnvironment::systemEnvironment();
    QProcessEnvironment env;
    static const QStringList kAllowedKeys = {
        QStringLiteral("PATH"),
        QStringLiteral("HOME"),
        QStringLiteral("USER"),
        QStringLiteral("LANG"),
        QStringLiteral("LC_ALL"),
        QStringLiteral("TMPDIR"),
        QStringLiteral("XDG_RUNTIME_DIR"),
        QStringLiteral("LD_LIBRARY_PATH"),
        QStringLiteral("VK_ICD_FILENAMES"),
        QStringLiteral("VK_DRIVER_FILES"),
        QStringLiteral("VK_LAYER_PATH"),
        QStringLiteral("CUDA_VISIBLE_DEVICES"),
        QStringLiteral("HIP_VISIBLE_DEVICES"),
        QStringLiteral("ROCR_VISIBLE_DEVICES"),
        QStringLiteral("HSA_OVERRIDE_GFX_VERSION"),
        QStringLiteral("ONEAPI_DEVICE_SELECTOR"),
        QStringLiteral("QT_QPA_PLATFORM")
    };
    for (const QString &k : kAllowedKeys) {
        if (sys.contains(k)) {
            env.insert(k, sys.value(k));
        }
    }
    for (const QString &k : sys.keys()) {
        if (k.startsWith(QStringLiteral("FAKE_SDCPP_"))) {
            env.insert(k, sys.value(k));
        }
    }
    return env;
}

QString runShortProbeCommand(const QString &exePath,
                             const QStringList &args,
                             int timeoutMs,
                             bool *startedOut,
                             int *exitCodeOut)
{
    if (startedOut) *startedOut = false;
    if (exitCodeOut) *exitCodeOut = -1;

    QProcess proc;
    proc.setProcessChannelMode(QProcess::MergedChannels);
    proc.setProcessEnvironment(buildControlledProcessEnvironment());
    proc.start(exePath, args, QIODevice::ReadOnly);
    if (!proc.waitForStarted(std::min(timeoutMs, 1500))) {
        return {};
    }
    if (startedOut) *startedOut = true;

    if (!proc.waitForFinished(timeoutMs)) {
        proc.terminate();
        if (!proc.waitForFinished(200)) {
            proc.kill();
            proc.waitForFinished(200);
        }
        return {};
    }

    if (exitCodeOut) {
        *exitCodeOut = (proc.exitStatus() == QProcess::NormalExit) ? proc.exitCode() : -1;
    }
    return QString::fromUtf8(proc.readAll());
}

bool isSupportedSdCppExtension(const QString &extLower)
{
    return extLower == QStringLiteral("safetensors")
        || extLower == QStringLiteral("gguf")
        || extLower == QStringLiteral("ckpt");
}

bool isKnownSdCppModelFamily(const QString &familyLower)
{
    return familyLower == QStringLiteral("sd1")
        || familyLower == QStringLiteral("sd1.5")
        || familyLower == QStringLiteral("sd2")
        || familyLower == QStringLiteral("sdxl")
        || familyLower == QStringLiteral("sd3")
        || familyLower == QStringLiteral("flux");
}

bool verifyLicenseFileStrict(const QString &licPath,
                             const QString &modelsDir,
                             const QString &ownerLabel,
                             QString *reasonOut)
{
    if (licPath.trimmed().isEmpty()) {
        if (reasonOut) {
            *reasonOut = QStringLiteral("Strict mode: %1 için lisans dosyası yolu (licenseFile) boş.").arg(ownerLabel);
        }
        return false;
    }
    const QString resolved = QFileInfo(licPath).isAbsolute()
        ? licPath
        : QDir(modelsDir).filePath(licPath);
    const QFileInfo fi(resolved);
    if (!fi.exists() || !fi.isFile()) {
        if (reasonOut) {
            *reasonOut = QStringLiteral("Strict mode: %1 lisans dosyası mevcut değil veya normal dosya değil (%2).")
                             .arg(ownerLabel, licPath);
        }
        return false;
    }
    QFile f(resolved);
    if (!f.open(QIODevice::ReadOnly) || f.size() <= 0) {
        if (reasonOut) {
            *reasonOut = QStringLiteral("Strict mode: %1 lisans dosyası okunamıyor veya boş (%2).")
                             .arg(ownerLabel, licPath);
        }
        return false;
    }
    return true;
}

QByteArray computeBinarySha256(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        return {};
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&f)) {
        return {};
    }
    return hash.result().toHex();
}

} // namespace

QString processLifecycleStateToString(ProcessLifecycleState s)
{
    switch (s) {
    case ProcessLifecycleState::Running: return QStringLiteral("running");
    case ProcessLifecycleState::Terminating: return QStringLiteral("terminating");
    case ProcessLifecycleState::Killing: return QStringLiteral("killing");
    case ProcessLifecycleState::Quarantined: return QStringLiteral("quarantined");
    case ProcessLifecycleState::Exited: return QStringLiteral("exited");
    case ProcessLifecycleState::Reaped: return QStringLiteral("reaped");
    case ProcessLifecycleState::CleanedUp: return QStringLiteral("cleaned_up");
    }
    return QStringLiteral("unknown");
}

QString modelArchitectureCompatibilityToString(ModelArchitectureCompatibility c)
{
    switch (c) {
    case ModelArchitectureCompatibility::Compatible: return QStringLiteral("compatible");
    case ModelArchitectureCompatibility::Unknown: return QStringLiteral("unknown");
    case ModelArchitectureCompatibility::Unsupported: return QStringLiteral("unsupported");
    }
    return QStringLiteral("unknown");
}

// --- ZepicaProcessSupervisor ---

ZepicaProcessSupervisor &ZepicaProcessSupervisor::instance()
{
    static ZepicaProcessSupervisor *s_instance = []() {
        auto *p = new ZepicaProcessSupervisor();
        qAddPostRoutine([]() { ZepicaProcessSupervisor::shutdownAtExit(); });
        return p;
    }();
    return *s_instance;
}

uint64_t ZepicaProcessSupervisor::registerSpawnedProcess(qint64 pid, const QString &deviceKey)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    const uint64_t id = m_nextId++;
    ProcessRecord rec;
    TrackedProcessInfo &info = rec.info;
    info.trackingId = id;
    info.pid = pid;
    info.deviceKey = deviceKey;
    info.state = ProcessLifecycleState::Running;
    m_active[id] = std::move(rec);
    return id;
}

void ZepicaProcessSupervisor::updateProcessState(uint64_t trackingId, ProcessLifecycleState newState, qint64 pid)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_active.find(trackingId);
    if (it == m_active.end()) {
        return;
    }
    it->second.info.state = newState;
    if (pid > 0) {
        it->second.info.pid = pid;
    }
}

ProcessExecutionOwner *ZepicaProcessSupervisor::attachOwner(uint64_t trackingId,
                                                            const QString &workingDirectory,
                                                            const QProcessEnvironment &environment)
{
    auto *thread = new QThread(); // no parent: supervisor-owned, destroyed only after finished
    QObject *ctx = new QObject();
    ctx->moveToThread(thread);
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_active.find(trackingId);
        if (it == m_active.end()) {
            delete ctx;
            delete thread;
            return nullptr;
        }
        it->second.thread = thread;
    }
    // finished is only recorded (direct, on the dying thread); no deletion happens here.
    QObject::connect(thread, &QThread::finished, thread, [this, trackingId]() {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_active.find(trackingId);
        if (it != m_active.end()) {
            it->second.threadFinished = true;
        }
    }, Qt::DirectConnection);
    thread->start();

    ProcessExecutionOwner *created = nullptr;
    // Owner is constructed on its own affinity thread.
    QMetaObject::invokeMethod(ctx, [&]() {
        created = new ProcessExecutionOwner(workingDirectory, environment);
        // destroyed is emitted during ~QObject on the owner thread: only quit(), no wait/access.
        QObject::connect(created, &QObject::destroyed, thread, [this, thread, trackingId]() {
            {
                // Owner can no longer be targeted by shutdown()'s kill request. Mutex is only held
                // briefly; shutdown() never blocks while holding it.
                std::lock_guard<std::mutex> l(m_mutex);
                auto rit = m_active.find(trackingId);
                if (rit != m_active.end()) rit->second.ownerAlive = false;
            }
            thread->quit();
        }, Qt::DirectConnection);
        ctx->deleteLater();
    }, Qt::BlockingQueuedConnection);
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_active.find(trackingId);
        if (it != m_active.end()) {
            it->second.owner = created;
            it->second.ownerAlive = true;
        }
    }
    return created;
}

void ZepicaProcessSupervisor::reapFinishedFinalizersLocked(std::vector<std::thread> &toJoin)
{
    for (auto it = m_finalizers.begin(); it != m_finalizers.end();) {
        if (it->done) {
            toJoin.push_back(std::move(it->thread));
            it = m_finalizers.erase(it);
        } else {
            ++it;
        }
    }
}

void ZepicaProcessSupervisor::detachCleanup(uint64_t trackingId)
{
    // Supervisor-owned, tracked physical cleanup (joined in shutdown(), never fire-and-forget).
    // markReapedAndCleanedUp is idempotent and waits only on a non-owner thread.
    std::vector<std::thread> toJoin;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        reapFinishedFinalizersLocked(toJoin);
        m_finalizers.emplace_back();
        auto it = std::prev(m_finalizers.end());
        it->thread = std::thread([this, trackingId, it]() {
            markReapedAndCleanedUp(trackingId);
            std::lock_guard<std::mutex> l(m_mutex);
            it->done = true;
            m_finalizerCv.notify_all();
        });
    }
    for (auto &t : toJoin) {
        if (t.joinable()) t.join();
    }
}

bool ZepicaProcessSupervisor::shutdown(int timeoutMs, int killGraceMs)
{
    std::vector<std::thread> toJoin;
    ShutdownReport report;
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_shuttingDown = true;
        const auto allDone = [this]() {
            for (const auto &f : m_finalizers) {
                if (!f.done) return false;
            }
            return true;
        };
        // 1) Normal path: let children finish naturally.
        bool done = m_finalizerCv.wait_for(lock, std::chrono::milliseconds(std::max(0, timeoutMs)), allDone);
        // 2) Timeout: controlled kill through each live owner's own thread.
        if (!done && killGraceMs > 0) {
            for (auto &kv : m_active) {
                ProcessRecord &rec = kv.second;
                // ownerAlive is cleared under m_mutex in the owner's destroyed callback, so a true
                // value guarantees the QObject still exists while we post (queued, non-blocking).
                if (rec.ownerAlive && rec.owner && !rec.threadFinished) {
                    rec.info.state = ProcessLifecycleState::Killing;
                    rec.owner->killProcess();
                    report.killRequested += 1;
                }
            }
            done = m_finalizerCv.wait_for(lock, std::chrono::milliseconds(killGraceMs), allDone);
        }
        reapFinishedFinalizersLocked(toJoin);
        for (const auto &f : m_finalizers) {
            if (!f.done) report.pendingFinalizers += 1;
        }
        report.clean = m_finalizers.empty();
        if (!report.clean) {
            report.error = QStringLiteral("shutdown: %1 finalizer(s) still pending (kill requested for %2); "
                                          "process/QThread/reservation remain owned by the supervisor")
                               .arg(report.pendingFinalizers).arg(report.killRequested);
        }
        m_lastReport = report;
    }
    for (auto &t : toJoin) {
        if (t.joinable()) t.join();
    }
    return report.clean;
}

ZepicaProcessSupervisor::ShutdownReport ZepicaProcessSupervisor::lastShutdownReport() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_lastReport;
}

int ZepicaProcessSupervisor::pendingFinalizerCount() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    int n = 0;
    for (const auto &f : m_finalizers) {
        if (!f.done) n += 1;
    }
    return n;
}

void ZepicaProcessSupervisor::shutdownAtExit()
{
    // Bounded drain at QCoreApplication teardown. Survivors keep their finalizer thread, QThread and
    // reservation (intentionally leaked with the process-lifetime singleton): nothing is destroyed
    // while running.
    const bool clean = instance().shutdown(3000, 3000);
    if (!clean) {
        qWarning().noquote() << instance().lastShutdownReport().error;
    }
}

QThread *ZepicaProcessSupervisor::threadForTesting(uint64_t trackingId) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    const auto it = m_active.find(trackingId);
    return it != m_active.end() ? it->second.thread : nullptr;
}

void ZepicaProcessSupervisor::markReapedAndCleanedUp(uint64_t trackingId)
{
    QThread *thread = nullptr;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_active.find(trackingId);
        if (it == m_active.end() || it->second.finalizing) {
            return; // duplicate cleanup callback: no-op
        }
        it->second.finalizing = true;
        thread = it->second.thread;
    }
    // Reservation/record stay held until QThread::finished. Called from a non-owner thread only.
    if (thread) {
        thread->wait();
    }
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_active.find(trackingId);
        if (it != m_active.end()) {
            m_active.erase(it);
            m_cleanedUpCount += 1;
        }
    }
    delete thread; // no longer running: safe to destroy the QThread QObject
}

int ZepicaProcessSupervisor::activePhysicalProcessCount() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return static_cast<int>(m_active.size());
}

int ZepicaProcessSupervisor::quarantinedProcessCount() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    int n = 0;
    for (const auto &kv : m_active) {
        if (kv.second.info.state == ProcessLifecycleState::Quarantined) {
            n += 1;
        }
    }
    return n;
}

int ZepicaProcessSupervisor::cleanedUpProcessCount() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_cleanedUpCount;
}

bool ZepicaProcessSupervisor::isDeviceOccupied(const QString &deviceKey) const
{
    if (deviceKey.isEmpty()) {
        return false;
    }
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto &kv : m_active) {
        // CPU host can run multiple processes if maxConcurrentTasks > 1, whereas a specific GPU
        // or a Quarantined (unknown footprint) process blocks automatic reuse of that device!
        if (kv.second.info.deviceKey == deviceKey) {
            if (kv.second.info.state == ProcessLifecycleState::Quarantined
                || !deviceKey.startsWith(QStringLiteral("cpu"))) {
                return true;
            }
        }
    }
    return false;
}

ZepicaProcessSupervisor::TrackedProcessInfo ZepicaProcessSupervisor::processInfo(uint64_t trackingId) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    const auto it = m_active.find(trackingId);
    if (it != m_active.end()) {
        return it->second.info;
    }
    TrackedProcessInfo done;
    done.trackingId = trackingId;
    done.state = ProcessLifecycleState::CleanedUp;
    return done;
}

QString executableSourceToString(ExecutableSource src)
{
    switch (src) {
    case ExecutableSource::ExplicitConfig: return QStringLiteral("explicit_config");
    case ExecutableSource::EnvironmentOverride: return QStringLiteral("env_override");
    case ExecutableSource::PathDiscovery: return QStringLiteral("path_discovery");
    case ExecutableSource::None: return QStringLiteral("none");
    }
    return QStringLiteral("none");
}

// --- SdCppBackend ---

SdCppBackend::SdCppBackend(const QString &modelsDir,
                           const QString &executablePathOverride,
                           bool strictMode,
                           int terminateGraceMs,
                           int killWaitMs)
    : m_modelsDir(modelsDir.trimmed())
    , m_executableOverride(executablePathOverride.trimmed())
    , m_strictMode(strictMode)
    , m_terminateGraceMs(std::clamp(terminateGraceMs, 50, 10000))
    , m_killWaitMs(std::clamp(killWaitMs, 50, 10000))
    , m_state(std::make_shared<SharedState>())
{
}

QString SdCppBackend::modelsDir() const
{
    return m_modelsDir;
}

QString SdCppBackend::configuredExecutablePath() const
{
    return m_executableOverride;
}

bool SdCppBackend::strictMode() const
{
    return m_strictMode;
}

void SdCppBackend::setQuarantineTimeoutMs(int timeoutMs)
{
    m_quarantineTimeoutMs = std::clamp(timeoutMs, 1000, 86400000);
}

void SdCppBackend::setSuppressSigkillForTesting(bool suppress)
{
    m_suppressSigkillForTesting.store(suppress);
}

void SdCppBackend::setModelCatalog(const QVector<ModelCatalogEntry> &catalog)
{
    std::lock_guard<std::mutex> lock(m_state->mutex);
    m_state->catalog = catalog;
}

bool SdCppBackend::captureExecutableIdentity(const QString &rawPath,
                                             ExecutableSource source,
                                             ExecutableIdentity &outIdentity)
{
    outIdentity = ExecutableIdentity{};
    outIdentity.rawPath = rawPath.trimmed();
    outIdentity.source = source;
    if (outIdentity.rawPath.isEmpty()) {
        return false;
    }

    const QFileInfo fi(outIdentity.rawPath);
    if (!fi.exists() || !fi.isFile() || !fi.isExecutable()) {
        return false;
    }

    const QString canonical = fi.canonicalFilePath();
    if (canonical.isEmpty()) {
        return false;
    }
    outIdentity.canonicalPath = canonical;

    const QByteArray native = QFile::encodeName(canonical);
    struct stat st{};
    if (::stat(native.constData(), &st) != 0 || !S_ISREG(st.st_mode) || ::access(native.constData(), X_OK) != 0) {
        return false;
    }
    outIdentity.deviceId = static_cast<uint64_t>(st.st_dev);
    outIdentity.inode = static_cast<uint64_t>(st.st_ino);
    outIdentity.fileSize = static_cast<qint64>(st.st_size);
    outIdentity.mtimeSec = static_cast<int64_t>(st.st_mtim.tv_sec);
    outIdentity.mtimeNsec = static_cast<int64_t>(st.st_mtim.tv_nsec);
    outIdentity.ctimeSec = static_cast<int64_t>(st.st_ctim.tv_sec);
    outIdentity.ctimeNsec = static_cast<int64_t>(st.st_ctim.tv_nsec);
    outIdentity.fileMode = static_cast<uint32_t>(st.st_mode);
    outIdentity.sha256Hex = computeBinarySha256(canonical);
    if (outIdentity.sha256Hex.isEmpty()) {
        return false;
    }
    outIdentity.statValid = true;
    return true;
}

bool SdCppBackend::verifyExecutableIdentityUnchanged(const ExecutableIdentity &expected, QString *errorOut)
{
    if (!expected.statValid || expected.canonicalPath.isEmpty() || expected.sha256Hex.isEmpty()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Doğrulanmış executable kimliği mevcut değil (kaynak=%1).")
                            .arg(executableSourceToString(expected.source));
        }
        return false;
    }

    ExecutableIdentity current;
    if (!captureExecutableIdentity(expected.rawPath, expected.source, current)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Executable erişilemez, normal dosya değil veya çalıştırma izni yok (yol=%1, kaynak=%2); yeniden probe gerekli.")
                            .arg(expected.canonicalPath, executableSourceToString(expected.source));
        }
        return false;
    }

    // SD4-R1: Check canonicalPath, dev, inode, size, mtime, ctime, permissions AND SHA-256 content digest
    // so even an in-place same-inode same-size overwrite is deterministically rejected!
    if (current.canonicalPath != expected.canonicalPath
        || current.deviceId != expected.deviceId
        || current.inode != expected.inode
        || current.fileSize != expected.fileSize
        || current.mtimeSec != expected.mtimeSec
        || current.mtimeNsec != expected.mtimeNsec
        || current.ctimeSec != expected.ctimeSec
        || current.ctimeNsec != expected.ctimeNsec
        || current.fileMode != expected.fileMode
        || current.sha256Hex != expected.sha256Hex) {
        if (errorOut) {
            *errorOut = QStringLiteral(
                "TOCTOU koruması: executable probe sonrası değişti (beklenen=%1, kaynak=%2); çalıştırma reddedildi, yeniden probe gerekli.")
                            .arg(expected.canonicalPath, executableSourceToString(expected.source));
        }
        return false;
    }
    return true;
}

QStringList SdCppBackend::defaultSystemSearchPaths()
{
    return {
        QStringLiteral("/usr/lib/zethropol-zepica/sd-cli"),
        QStringLiteral("/usr/bin/sd-cli"),
        QStringLiteral("/usr/bin/stable-diffusion-cli"),
        QStringLiteral("/usr/local/bin/sd-cli"),
        QStringLiteral("/usr/local/bin/stable-diffusion-cli"),
        QDir::home().filePath(QStringLiteral(".local/bin/sd-cli")),
        QDir::home().filePath(QStringLiteral(".local/bin/stable-diffusion-cli"))
    };
}

ExecutableIdentity SdCppBackend::resolveCandidateExecutable(const QString &overridePath,
                                                            const QStringList &systemSearchPaths)
{
    ExecutableIdentity id;
    const QString trimmedOverride = overridePath.trimmed();
    if (!trimmedOverride.isEmpty()) {
        if (captureExecutableIdentity(trimmedOverride, ExecutableSource::ExplicitConfig, id)) {
            return id;
        }
        // Invalid or stale explicit path must NOT block valid environment/PATH/system runtime discovery.
        id = ExecutableIdentity{};
    }
    const QString envBin = qEnvironmentVariable("ZEPICA_SDCPP_BIN").trimmed();
    if (!envBin.isEmpty()) {
        if (captureExecutableIdentity(envBin, ExecutableSource::EnvironmentOverride, id)) {
            return id;
        }
        id = ExecutableIdentity{};
    }
    for (const QString &name : {QStringLiteral("sd-cli"),
                                QStringLiteral("stable-diffusion-cli"),
                                QStringLiteral("stable-diffusion")}) {
        const QString found = QStandardPaths::findExecutable(name);
        if (!found.isEmpty()
            && captureExecutableIdentity(found, ExecutableSource::PathDiscovery, id)) {
            return id;
        }
    }
    for (const QString &candidate : systemSearchPaths) {
        if (QFileInfo(candidate).isExecutable()
            && captureExecutableIdentity(candidate, ExecutableSource::PathDiscovery, id)) {
            return id;
        }
    }
    return ExecutableIdentity{};
}

SdCppCliContract SdCppBackend::parseHelpOutput(const QString &helpText)
{
    SdCppCliContract c;
    if (helpText.trimmed().isEmpty()) {
        return c;
    }

    c.hasModelFlag = containsFlagToken(helpText, QStringLiteral("--model"))
                  || containsFlagToken(helpText, QStringLiteral("-m"));
    c.hasDiffusionModelFlag = containsFlagToken(helpText, QStringLiteral("--diffusion-model"));
    c.hasPromptFlag = containsFlagToken(helpText, QStringLiteral("--prompt"))
                   || containsFlagToken(helpText, QStringLiteral("-p"));
    c.hasNegativePromptFlag = containsFlagToken(helpText, QStringLiteral("--negative-prompt"))
                           || containsFlagToken(helpText, QStringLiteral("-n"));
    c.hasOutputFlag = containsFlagToken(helpText, QStringLiteral("--output"))
                   || containsFlagToken(helpText, QStringLiteral("-o"));
    c.hasWidthFlag = containsFlagToken(helpText, QStringLiteral("--width"))
                  || containsFlagToken(helpText, QStringLiteral("-W"));
    c.hasHeightFlag = containsFlagToken(helpText, QStringLiteral("--height"))
                   || containsFlagToken(helpText, QStringLiteral("-H"));
    c.hasStepsFlag = containsFlagToken(helpText, QStringLiteral("--steps"));
    c.hasCfgScaleFlag = containsFlagToken(helpText, QStringLiteral("--cfg-scale"));
    c.hasGuidanceFlag = containsFlagToken(helpText, QStringLiteral("--guidance"));
    c.hasSeedFlag = containsFlagToken(helpText, QStringLiteral("--seed"))
                 || containsFlagToken(helpText, QStringLiteral("-s"));
    c.hasRefImageFlag = containsFlagToken(helpText, QStringLiteral("--ref-image"));
    c.hasUpscaleModelFlag = containsFlagToken(helpText, QStringLiteral("--upscale-model"));
    c.hasSamplingMethodFlag = containsFlagToken(helpText, QStringLiteral("--sampling-method"));
    c.hasSchedulerFlag = containsFlagToken(helpText, QStringLiteral("--scheduler"));

    c.hasVaeFlag = containsFlagToken(helpText, QStringLiteral("--vae"));
    c.hasClipLFlag = containsFlagToken(helpText, QStringLiteral("--clip_l"));
    c.hasClipGFlag = containsFlagToken(helpText, QStringLiteral("--clip_g"));
    c.hasT5xxlFlag = containsFlagToken(helpText, QStringLiteral("--t5xxl"));
    c.hasControlNetFlag = containsFlagToken(helpText, QStringLiteral("--control-net"));
    c.hasLoraDirFlag = containsFlagToken(helpText, QStringLiteral("--lora-model-dir"));

    c.hasOffloadToCpuFlag = containsFlagToken(helpText, QStringLiteral("--offload-to-cpu"));
    c.hasClipOnCpuFlag = containsFlagToken(helpText, QStringLiteral("--clip-on-cpu"));
    c.hasVaeOnCpuFlag = containsFlagToken(helpText, QStringLiteral("--vae-on-cpu"));
    c.hasVaeTilingFlag = containsFlagToken(helpText, QStringLiteral("--vae-tiling"));

    c.hasBackendFlag = containsFlagToken(helpText, QStringLiteral("--backend"));
    c.hasParamsBackendFlag = containsFlagToken(helpText, QStringLiteral("--params-backend"));
    c.hasListDevicesFlag = containsFlagToken(helpText, QStringLiteral("--list-devices"));

    c.validSignature = (c.hasModelFlag || c.hasDiffusionModelFlag)
                    && c.hasPromptFlag
                    && c.hasOutputFlag
                    && c.hasWidthFlag
                    && c.hasHeightFlag
                    && c.hasStepsFlag;
    return c;
}

VaeSafetyDecision SdCppBackend::evaluateVaeSafetyDecision(const ModelCatalogEntry &model,
                                                          const GenerationRequest &request,
                                                          const GenerationExecutionPlan &plan,
                                                          const SdCppCliContract &cli)
{
    VaeSafetyDecision d;
    const BackendDeviceDescriptor &dev = plan.device();
    if (dev.isCpuDevice || plan.offloadPolicy() == OffloadPolicy::CpuOnly) {
        d.strategy = VaeExecutionStrategy::GpuDirect;
        d.reason = QStringLiteral("CPU yürütme planı; GPU VAE VRAM kısıtı uygulanmıyor.");
        return d;
    }

    // Only treat availableVramMb as reliable when strictly positive and consistent with totalVramMb.
    // Never substitute totalVramMb for actual available VRAM.
    const bool vramReliable = (dev.availableVramMb > 0)
        && (dev.totalVramMb <= 0 || dev.availableVramMb <= dev.totalVramMb);
    const qint64 availVramMb = vramReliable ? dev.availableVramMb : -1;
    d.vramReliable = vramReliable;
    d.availableVramMb = availVramMb;

    const QString fam = model.modelFamily.trimmed().toLower();
    const bool isLargeVaeFamily = (fam == QStringLiteral("sdxl")
                                   || fam == QStringLiteral("sd3")
                                   || fam == QStringLiteral("flux"));
    const double pixels = static_cast<double>(std::max(64, request.width))
                        * static_cast<double>(std::max(64, request.height));
    const double baseTiles = pixels / (512.0 * 512.0);
    const qint64 untiledVaeMb = isLargeVaeFamily
        ? static_cast<qint64>(1200.0 + baseTiles * 600.0)
        : static_cast<qint64>(500.0 + baseTiles * 300.0);
    const qint64 tiledVaeMb = isLargeVaeFamily ? 900 : 450;
    constexpr qint64 kSafetyMarginMb = 512;

    d.estimatedVaeDecodeVramMb = untiledVaeMb;

    // When VRAM is unknown, zero, or unreliable, GPU VAE (even tiled) cannot be proven safe:
    // require verified CPU VAE offload or reject before starting inference.
    if (!vramReliable) {
        if (cli.hasBackendFlag || cli.hasVaeOnCpuFlag) {
            d.useCpuVae = true;
            d.useVaeTiling = cli.hasVaeTilingFlag;
            d.strategy = d.useVaeTiling ? VaeExecutionStrategy::CpuOffloadTiled : VaeExecutionStrategy::CpuOffload;
            d.reason = QStringLiteral(
                "Kullanılabilir GPU VRAM bilgisi bilinmiyor veya güvenilir değil; güvenli yürütme için CPU VAE seçildi.");
            return d;
        }
        d.strategy = VaeExecutionStrategy::Unsupported;
        d.reason = QStringLiteral(
            "Kullanılabilir GPU VRAM bilgisi bilinmiyor veya güvenilir değil ve CLI CPU VAE "
            "(--backend vae=cpu / --vae-on-cpu) desteklemiyor; güvenli inference başlatılamıyor.");
        return d;
    }

    const qint64 safeBudgetMb = availVramMb - kSafetyMarginMb;
    if (untiledVaeMb <= safeBudgetMb) {
        d.strategy = VaeExecutionStrategy::GpuDirect;
        d.reason = QStringLiteral("Kullanılabilir VRAM (%1 MB) tahmini VAE decode ihtiyacı (%2 MB + %3 MB pay) için yeterli.")
                       .arg(availVramMb).arg(untiledVaeMb).arg(kSafetyMarginMb);
        return d;
    }

    // Priority 1: VAE tiling on GPU if supported and fits within safe VRAM budget
    if (cli.hasVaeTilingFlag && tiledVaeMb <= safeBudgetMb) {
        d.strategy = VaeExecutionStrategy::GpuTiled;
        d.useVaeTiling = true;
        d.reason = QStringLiteral("VAE decode tahmini (%1 MB) kullanılabilir VRAM bütçesini (%2 MB) aşıyor; --vae-tiling seçildi.")
                       .arg(untiledVaeMb).arg(safeBudgetMb);
        return d;
    }

    // Priority 2: Verified CPU VAE offload (--backend <dev>,vae=cpu or legacy --vae-on-cpu)
    if (cli.hasBackendFlag || cli.hasVaeOnCpuFlag) {
        d.useCpuVae = true;
        d.useVaeTiling = cli.hasVaeTilingFlag;
        d.strategy = d.useVaeTiling ? VaeExecutionStrategy::CpuOffloadTiled : VaeExecutionStrategy::CpuOffload;
        d.reason = QStringLiteral("VAE decode tahmini (%1 MB) kullanılabilir VRAM bütçesini (%2 MB) aşıyor; CPU VAE yürütmesi seçildi.")
                       .arg(untiledVaeMb).arg(safeBudgetMb);
        return d;
    }

    // Priority 3: Neither tiling (fitting budget) nor CPU VAE is supported -> fail safely before inference
    d.strategy = VaeExecutionStrategy::Unsupported;
    d.reason = QStringLiteral(
        "Güvenli VAE decode mümkün değil: tahmini VAE VRAM ihtiyacı (%1 MB) kullanılabilir bütçeyi (%2 MB) aşıyor "
        "ve CLI uygun --vae-tiling veya CPU VAE (--backend vae=cpu / --vae-on-cpu) desteğini sunmuyor.")
                   .arg(untiledVaeMb).arg(safeBudgetMb);
    return d;
}

SdCppOutputAnalysis SdCppBackend::analyzeBackendOutput(const QByteArray &stdoutBytes,
                                                       const QByteArray &stderrBytes)
{
    SdCppOutputAnalysis out;
    const QString combined = QString::fromUtf8(stdoutBytes) + QLatin1Char('\n') + QString::fromUtf8(stderrBytes);

    // 1) Structured detection of stable-diffusion.cpp device memory precheck oversubscription
    static const QRegularExpression precheckRe(
        QStringLiteral("device memory precheck on ([^:]+): need ([0-9.]+) MB device[^\\n]*available ([0-9.]+) MB device"),
        QRegularExpression::CaseInsensitiveOption);
    auto it = precheckRe.globalMatch(combined);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const double needMb = m.captured(2).toDouble();
        const double availMb = m.captured(3).toDouble();
        if (needMb > availMb) {
            out.memoryPrecheckExceeded = true;
            out.memoryPrecheckDetail = m.captured(0).trimmed();
        }
    }

    // 2) Explicit GPU reset / device-loss / wedged signals observable from backend output
    static const QRegularExpression gpuErrRe(
        QStringLiteral("(VK_ERROR_DEVICE_LOST|VK_ERROR_OUT_OF_DEVICE_MEMORY|context is lost|"
                       "guilty of a hard recovery|device wedged|gpu reset|soft reset|"
                       "ring [^\\n]* timeout|ggml_vulkan:[^\\n]*(error|failed|lost))"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch gm = gpuErrRe.match(combined);
    if (gm.hasMatch()) {
        out.gpuResetOrDeviceLossDetected = true;
        out.gpuErrorSignal = gm.captured(0).trimmed();
    }

    return out;
}

QVector<SdCppDiscoveredDevice> SdCppBackend::parseDeviceListOutput(
    const QString &backendId,
    const QString &listOutput)
{
    QVector<SdCppDiscoveredDevice> out;
    const QStringList lines = listOutput.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    const QRegularExpression pciRe(QStringLiteral("\\b([0-9a-fA-F]{4}:[0-9a-fA-F]{2}:[0-9a-fA-F]{2}\\.[0-7])\\b"));
    const QRegularExpression vramRe(QStringLiteral("\\b(\\d+)\\s*MB\\b"), QRegularExpression::CaseInsensitiveOption);

    int sessionIdx = 0;
    for (const QString &rawLine : lines) {
        const int tabPos = rawLine.indexOf(QLatin1Char('\t'));
        if (tabPos <= 0) {
            continue;
        }
        const QString devName = rawLine.left(tabPos).trimmed();
        const QString descText = rawLine.mid(tabPos + 1).trimmed();
        if (devName.isEmpty()) {
            continue;
        }

        // Deduplicate repeated CLI device names
        const bool duplicate = std::any_of(out.begin(), out.end(), [&](const SdCppDiscoveredDevice &existing) {
            return existing.cliDeviceName.compare(devName, Qt::CaseInsensitive) == 0;
        });
        if (duplicate) {
            continue;
        }

        SdCppDiscoveredDevice item;
        item.cliDeviceName = devName;
        item.description = descText.isEmpty() ? devName : descText;

        BackendDeviceDescriptor d;
        d.backendId = backendId;
        d.name = item.description;
        d.capabilityState = CapabilityState::Available;

        const QString lowerName = devName.toLower();
        const bool isCpu = (lowerName == QStringLiteral("cpu") || lowerName.startsWith(QStringLiteral("cpu")));
        d.isCpuDevice = isCpu;

        if (isCpu) {
            d.sessionDeviceIndex = -1;
            d.vendor = QStringLiteral("Host");
            d.totalVramMb = 0;
            d.availableVramMb = 0;
            d.stableDeviceId = QStringLiteral("Unknown");
            d.deviceIdentitySource = DeviceIdentitySource::Unknown;
            d.identityConfidence = IdentityConfidence::Unknown;
        } else {
            d.sessionDeviceIndex = sessionIdx++;
            const QRegularExpressionMatch pciM = pciRe.match(descText);
            if (pciM.hasMatch()) {
                d.stableDeviceId = QStringLiteral("pci:") + pciM.captured(1).toLower();
                d.deviceIdentitySource = DeviceIdentitySource::PciBdf;
                d.identityConfidence = IdentityConfidence::High;
            } else {
                d.stableDeviceId = QStringLiteral("Unknown");
                d.deviceIdentitySource = DeviceIdentitySource::Unknown;
                d.identityConfidence = IdentityConfidence::Unknown;
            }

            const QRegularExpressionMatch vramM = vramRe.match(descText);
            if (vramM.hasMatch()) {
                bool ok = false;
                const qint64 mb = vramM.captured(1).toLongLong(&ok);
                if (ok && mb > 0) {
                    d.totalVramMb = mb;
                    d.availableVramMb = mb;
                }
            }
        }

        item.descriptor = d;
        out.push_back(item);
    }

    return out;
}

QStringList SdCppBackend::deriveRuntimeBackendsFromDevices(const QVector<SdCppDiscoveredDevice> &devices)
{
    QStringList out;
    auto add = [&](const QString &b) {
        if (!out.contains(b)) out.push_back(b);
    };
    for (const SdCppDiscoveredDevice &item : devices) {
        const QString n = item.cliDeviceName.toLower();
        if (n.startsWith(QStringLiteral("vulkan"))) add(QStringLiteral("vulkan"));
        else if (n.startsWith(QStringLiteral("cuda"))) add(QStringLiteral("cuda"));
        else if (n.startsWith(QStringLiteral("rocm")) || n.startsWith(QStringLiteral("hip"))) add(QStringLiteral("rocm"));
        else if (n.startsWith(QStringLiteral("metal"))) add(QStringLiteral("metal"));
        else if (n.startsWith(QStringLiteral("sycl"))) add(QStringLiteral("sycl"));
        else if (n.startsWith(QStringLiteral("opencl"))) add(QStringLiteral("opencl"));
        else if (n == QStringLiteral("cpu")) add(QStringLiteral("cpu"));
    }
    return out;
}

bool SdCppBackend::validateModelFileHeader(const QString &filePath, const QString &extLower, QString *reasonOut)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        if (reasonOut) *reasonOut = QStringLiteral("ModelMissing: dosya açılamadı (%1).").arg(filePath);
        return false;
    }
    const qint64 fileSize = f.size();
    if (fileSize <= 0) {
        if (reasonOut) *reasonOut = QStringLiteral("CorruptModelHeader: model dosyası boş (%1).").arg(filePath);
        return false;
    }

    if (extLower == QStringLiteral("gguf")) {
        const QByteArray hdr = f.read(8);
        if (hdr.size() < 8 || hdr.left(4) != "GGUF") {
            if (reasonOut) {
                *reasonOut = QStringLiteral("FormatMismatch: .gguf dosyası geçerli 'GGUF' imzası içermiyor.");
            }
            return false;
        }
        uint32_t rawVer = 0;
        std::memcpy(&rawVer, hdr.constData() + 4, sizeof(rawVer));
        const uint32_t ver = qFromLittleEndian(rawVer);
        if (ver < 1 || ver > 16) {
            if (reasonOut) {
                *reasonOut = QStringLiteral("CorruptModelHeader: geçersiz GGUF sürüm alanı (%1).").arg(ver);
            }
            return false;
        }
        return true;
    }

    if (extLower == QStringLiteral("safetensors")) {
        const QByteArray lenBytes = f.read(8);
        if (lenBytes.size() < 8) {
            if (reasonOut) {
                *reasonOut = QStringLiteral("CorruptModelHeader: .safetensors başlık uzunluğu eksik.");
            }
            return false;
        }
        uint64_t rawLen = 0;
        std::memcpy(&rawLen, lenBytes.constData(), sizeof(rawLen));
        const uint64_t headerLen = qFromLittleEndian(rawLen);
        constexpr uint64_t kMaxSafeHeaderBytes = 100ULL * 1024ULL * 1024ULL;
        if (headerLen < 2 || headerLen > kMaxSafeHeaderBytes || (8ULL + headerLen) > static_cast<uint64_t>(fileSize)) {
            if (reasonOut) {
                *reasonOut = QStringLiteral("CorruptModelHeader: .safetensors başlık uzunluğu geçersiz (%1 bayt).")
                                 .arg(static_cast<qulonglong>(headerLen));
            }
            return false;
        }
        const QByteArray jsonHdr = f.read(static_cast<qint64>(headerLen));
        QJsonParseError perr;
        const QJsonDocument doc = QJsonDocument::fromJson(jsonHdr, &perr);
        if (perr.error != QJsonParseError::NoError || !doc.isObject()) {
            if (reasonOut) {
                *reasonOut = QStringLiteral("CorruptModelHeader: .safetensors JSON başlığı geçersiz (%1).")
                                 .arg(perr.errorString());
            }
            return false;
        }
        return true;
    }

    if (extLower == QStringLiteral("ckpt")) {
        const QByteArray magic = f.read(4);
        if (magic == "GGUF") {
            if (reasonOut) *reasonOut = QStringLiteral("FormatMismatch: .ckpt dosyası GGUF imzası taşıyor.");
            return false;
        }
        return true;
    }

    if (reasonOut) *reasonOut = QStringLiteral("UnsupportedModelFormat: .%1").arg(extLower);
    return false;
}

int SdCppBackend::parseProgressPercent(const QString &rawChunk, int &lastPercentInOut)
{
    if (rawChunk.isEmpty()) {
        return -1;
    }
    static const QRegularExpression ansiRe(QStringLiteral("\\x1B\\[[0-9;?]*[ -/]*[@-~]"));
    QString clean = rawChunk;
    clean.remove(ansiRe);
    clean.replace(QLatin1Char('\r'), QLatin1Char('\n'));

    static const QRegularExpression samplingRe(QStringLiteral("\\|[ \\t]*(\\d+)[ \\t]*/[ \\t]*(\\d+)[ \\t]*-"));
    int best = -1;
    auto it = samplingRe.globalMatch(clean);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const int cur = m.captured(1).toInt();
        const int tot = m.captured(2).toInt();
        if (tot > 0 && cur >= 0 && cur <= tot) {
            const int pct = std::clamp((cur * 100) / tot, 0, 100);
            if (pct >= lastPercentInOut && pct > best) {
                best = pct;
            }
        }
    }
    if (best >= 0) {
        lastPercentInOut = best;
    }
    return best;
}

ModelArchitectureCompatibility SdCppBackend::evaluateArchitectureCompatibility(
    const ModelCatalogEntry &model,
    const SdCppProbeSnapshot &snap,
    QString *detailOut) const
{
    const QString fam = model.modelFamily.trimmed().toLower();
    if (fam.isEmpty()) {
        if (detailOut) {
            *detailOut = QStringLiteral("Model mimari ailesi (modelFamily) belirtilmemiş; uyumluluk Unknown.");
        }
        return ModelArchitectureCompatibility::Unknown;
    }
    if (!isKnownSdCppModelFamily(fam)) {
        if (detailOut) {
            *detailOut = QStringLiteral("Model mimarisi (%1) stable-diffusion.cpp tarafından desteklenmiyor.").arg(model.modelFamily);
        }
        return ModelArchitectureCompatibility::Unsupported;
    }
    if (!snap.probed || snap.state != CapabilityState::Available) {
        if (detailOut) *detailOut = QStringLiteral("SdCppBackend probe durumu hazır değil; uyumluluk Unknown.");
        return ModelArchitectureCompatibility::Unknown;
    }

    // SD5-R1: File header validity NEVER proves architecture/version compatibility when CLI version is Unknown!
    if (snap.versionStatus != SdCppVersionStatus::Verified) {
        if (detailOut) {
            *detailOut = QStringLiteral(
                "stable-diffusion.cpp sürümü doğrulanamadı (versionStatus=Unknown); '%1' mimari uyumluluğu Unknown.")
                             .arg(model.modelFamily);
        }
        return ModelArchitectureCompatibility::Unknown;
    }

    if ((fam == QStringLiteral("flux") || fam == QStringLiteral("sd3"))
        && (!snap.cli.hasDiffusionModelFlag || !snap.cli.hasT5xxlFlag)) {
        if (detailOut) {
            *detailOut = QStringLiteral("CLI sürümü (%1) '%2' için gerekli --diffusion-model/--t5xxl seçeneklerini sunmuyor.")
                             .arg(snap.version, model.modelFamily);
        }
        return ModelArchitectureCompatibility::Unsupported;
    }

    if (detailOut) {
        *detailOut = QStringLiteral("Model mimarisi (%1) ve CLI sürümü (%2) uyumlu.")
                         .arg(model.modelFamily, snap.version);
    }
    return ModelArchitectureCompatibility::Compatible;
}

void SdCppBackend::refreshProbeAsync(std::function<void(const SdCppProbeSnapshot &)> callback,
                                     QObject *receiver,
                                     int timeoutMs)
{
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        if (callback) {
            Waiter w;
            w.receiver = receiver;
            w.hasReceiver = (receiver != nullptr);
            w.callback = std::move(callback);
            m_state->waiters.push_back(std::move(w));
        }
        if (m_state->inFlight) {
            return;
        }
        m_state->inFlight = true;
    }

    const QString overridePath = m_executableOverride;
    const QString bId = backendId();
    const int boundedTimeout = std::clamp(timeoutMs, 200, 15000);
    auto state = m_state;

    QThread *worker = QThread::create([state, overridePath, bId, boundedTimeout]() {
        SdCppProbeSnapshot snap;
        snap.probed = true;
        snap.executable = resolveCandidateExecutable(overridePath);

        if (!snap.executable.statValid || snap.executable.canonicalPath.isEmpty()) {
            snap.state = CapabilityState::Unavailable;
            if (!overridePath.trimmed().isEmpty()) {
                snap.detail = QStringLiteral(
                    "stable-diffusion.cpp çalışma zamanı (sd-cli) bulunamadı; yapılandırılan yol (%1) geçersiz ve "
                    "sistemde kurulu runtime yok. Gerçek yerel üretim için zethropol-zepica-sdcpp paketini kurun.")
                                  .arg(overridePath.trimmed());
            } else {
                snap.detail = QStringLiteral(
                    "stable-diffusion.cpp çalışma zamanı (sd-cli) bulunamadı. "
                    "Gerçek yerel görsel üretimi için zethropol-zepica-sdcpp paketini kurun.");
            }
        } else {
            bool verStarted = false;
            int verExit = -1;
            const QString verOut = runShortProbeCommand(
                snap.executable.canonicalPath, {QStringLiteral("--version")}, boundedTimeout, &verStarted, &verExit);
            if (verStarted && verExit == 0 && !verOut.trimmed().isEmpty()) {
                snap.version = verOut.split(QLatin1Char('\n'), Qt::SkipEmptyParts).value(0).trimmed();
                snap.versionStatus = SdCppVersionStatus::Verified;
            } else {
                snap.version.clear();
                snap.versionStatus = SdCppVersionStatus::Unknown;
            }

            // Probe `--help` first; ONLY fall back to `-h` if `--help` failed to execute or returned nonzero/empty.
            bool helpStarted = false;
            int helpExit = -1;
            QString helpOut = runShortProbeCommand(
                snap.executable.canonicalPath, {QStringLiteral("--help")}, boundedTimeout, &helpStarted, &helpExit);
            if (!helpStarted || helpExit != 0 || helpOut.trimmed().isEmpty()) {
                helpOut = runShortProbeCommand(
                    snap.executable.canonicalPath, {QStringLiteral("-h")}, boundedTimeout, &helpStarted, &helpExit);
            }

            snap.cli = parseHelpOutput(helpOut);
            if (!helpStarted || helpExit != 0 || !snap.cli.validSignature) {
                snap.state = CapabilityState::Unavailable;
                snap.detail = QStringLiteral(
                    "İkili dosya (%1, kaynak=%2) geçerli stable-diffusion.cpp --help/-h imzasına sahip değil.")
                                  .arg(snap.executable.canonicalPath, executableSourceToString(snap.executable.source));
            } else {
                if (snap.cli.hasListDevicesFlag) {
                    bool devStarted = false;
                    int devExit = -1;
                    const QString devOut = runShortProbeCommand(
                        snap.executable.canonicalPath, {QStringLiteral("--list-devices")},
                        boundedTimeout, &devStarted, &devExit);
                    if (devStarted && devExit == 0) {
                        snap.discoveredDevices = parseDeviceListOutput(bId, devOut);
                        snap.runtimeComputeBackends = deriveRuntimeBackendsFromDevices(snap.discoveredDevices);
                    }
                }
                snap.state = CapabilityState::Available;
                snap.detail = QStringLiteral("stable-diffusion.cpp hazır (yol=%1, kaynak=%2, sürüm=%3, cihaz=%4)")
                                  .arg(snap.executable.canonicalPath,
                                       executableSourceToString(snap.executable.source),
                                       snap.versionStatus == SdCppVersionStatus::Verified
                                           ? snap.version
                                           : QStringLiteral("Unknown"))
                                  .arg(snap.discoveredDevices.size());
            }
        }

        std::vector<Waiter> waitersToNotify;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            state->snapshot = snap;
            state->inFlight = false;
            waitersToNotify.swap(state->waiters);
        }

        for (auto &w : waitersToNotify) {
            if (!w.callback) continue;
            if (w.hasReceiver) {
                if (w.receiver) {
                    auto cb = std::move(w.callback);
                    QMetaObject::invokeMethod(w.receiver, [cb = std::move(cb), snap]() {
                        cb(snap);
                    }, Qt::QueuedConnection);
                }
            } else {
                w.callback(snap);
            }
        }
    });

    QObject::connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

SdCppProbeSnapshot SdCppBackend::cachedProbeSnapshot() const
{
    std::lock_guard<std::mutex> lock(m_state->mutex);
    return m_state->snapshot;
}

QString SdCppBackend::backendId() const
{
    return QStringLiteral("sdcpp");
}

QString SdCppBackend::displayName() const
{
    return QStringLiteral("stable-diffusion.cpp Local Backend");
}

BackendProbeResult SdCppBackend::probe() const
{
    const SdCppProbeSnapshot snap = cachedProbeSnapshot();
    if (!snap.probed) {
        return {CapabilityState::Unknown, QString(),
                QStringLiteral("ProbePending: stable-diffusion.cpp ikili doğrulaması henüz tamamlanmadı.")};
    }
    if (ZepicaProcessSupervisor::instance().quarantinedProcessCount() > 0 && m_strictMode) {
        return {CapabilityState::Unknown,
                snap.versionStatus == SdCppVersionStatus::Verified ? snap.version : QStringLiteral("Unknown"),
                QStringLiteral("QuarantinedProcessActive: sonlanmamış yerel alt süreç fiziksel kaynağı tutuyor.")};
    }
    return {snap.state,
            snap.versionStatus == SdCppVersionStatus::Verified ? snap.version : QStringLiteral("Unknown"),
            snap.detail};
}

QVector<BackendDeviceDescriptor> SdCppBackend::discoverDevices() const
{
    const SdCppProbeSnapshot snap = cachedProbeSnapshot();
    if (!snap.probed || snap.state != CapabilityState::Available) {
        return {};
    }
    auto &sup = ZepicaProcessSupervisor::instance();
    int gpuCount = 0;
    bool needsVramEnrich = false;
    for (const SdCppDiscoveredDevice &item : snap.discoveredDevices) {
        if (!item.descriptor.isCpuDevice) {
            ++gpuCount;
            if (item.descriptor.availableVramMb < 0) {
                needsVramEnrich = true;
            }
        }
    }
    qint64 sysfsTotalVramMb = -1;
    qint64 sysfsAvailVramMb = -1;
    if (gpuCount == 1 && needsVramEnrich) {
        LinuxHardwareProbe hwProbe;
        const HardwareProfile hw = hwProbe.detect();
        if (hw.gpus.size() == 1 && hw.gpus.first().availableVramMb > 0) {
            sysfsTotalVramMb = hw.gpus.first().totalVramMb;
            sysfsAvailVramMb = hw.gpus.first().availableVramMb;
        }
    }
    QVector<BackendDeviceDescriptor> out;
    out.reserve(snap.discoveredDevices.size());
    for (const SdCppDiscoveredDevice &item : snap.discoveredDevices) {
        BackendDeviceDescriptor d = item.descriptor;
        if (!d.isCpuDevice && d.availableVramMb < 0 && sysfsAvailVramMb > 0) {
            d.totalVramMb = sysfsTotalVramMb;
            d.availableVramMb = sysfsAvailVramMb;
        }
        // SD6-R1: If an unreaped/running process occupies this device, do NOT advertise it as Available!
        if (sup.isDeviceOccupied(item.cliDeviceName)) {
            d.capabilityState = CapabilityState::Unavailable;
        }
        out.push_back(d);
    }
    return out;
}

BackendCapabilities SdCppBackend::capabilities() const
{
    BackendCapabilities caps;
    const SdCppProbeSnapshot snap = cachedProbeSnapshot();
    if (!snap.probed || snap.state != CapabilityState::Available) {
        return caps;
    }

    caps.supportedModelFormats = {QStringLiteral("safetensors"), QStringLiteral("gguf"), QStringLiteral("ckpt")};
    caps.supportedTaskTypes = {QStringLiteral("txt2img")};
    caps.supportsGpu = std::any_of(snap.discoveredDevices.begin(), snap.discoveredDevices.end(),
                                   [](const SdCppDiscoveredDevice &d) { return !d.descriptor.isCpuDevice; });
    caps.supportsCpu = snap.runtimeComputeBackends.contains(QStringLiteral("cpu"));
    caps.supportsOffload = snap.cli.hasOffloadToCpuFlag;
    caps.supportsProgress = true;
    caps.supportsCancel = true;
    caps.supportsDiagnosticLevel = true;
    return caps;
}

bool SdCppBackend::validateModelFilesAndLicenses(const ModelCatalogEntry &model,
                                                 bool strict,
                                                 const SdCppCliContract &cli,
                                                 QString *primaryModelPathOut,
                                                 QStringList *extraComponentArgsOut,
                                                 QString *reasonOut) const
{
    if (m_modelsDir.isEmpty() || !QDir(m_modelsDir).exists()) {
        if (reasonOut) *reasonOut = QStringLiteral("ModelMissing: model dizini bulunamadı (%1).").arg(m_modelsDir);
        return false;
    }

    if (model.licenseVerificationStatus == LicenseVerificationStatus::Rejected) {
        if (reasonOut) *reasonOut = QStringLiteral("Model lisansı reddedilmiş (%1).").arg(model.modelId);
        return false;
    }

    if (strict) {
        if (model.licenseVerificationStatus != LicenseVerificationStatus::Verified) {
            if (reasonOut) {
                *reasonOut = QStringLiteral("Strict mode: model lisansı doğrulanmamış (%1).").arg(model.modelId);
            }
            return false;
        }
        if (!verifyLicenseFileStrict(model.licenseFile, m_modelsDir, QStringLiteral("Model"), reasonOut)) {
            return false;
        }
    }

    const QDir baseDir(m_modelsDir);
    QString primaryPath;
    QStringList extraArgs;

    auto checkReadableWithHeader = [&](const QString &relPath, const QString &label) -> QString {
        if (relPath.trimmed().isEmpty()) {
            if (reasonOut) *reasonOut = QStringLiteral("ModelMissing: %1 dosya yolu boş.").arg(label);
            return {};
        }
        const QString ext = QFileInfo(relPath).suffix().trimmed().toLower();
        if (!isSupportedSdCppExtension(ext)) {
            if (reasonOut) {
                *reasonOut = QStringLiteral("UnsupportedModelFormat: desteklenmeyen model biçimi (.%1).").arg(ext);
            }
            return {};
        }
        const QString fullPath = QFileInfo(relPath).isAbsolute() ? relPath : baseDir.filePath(relPath);
        const QFileInfo fi(fullPath);
        if (!fi.exists() || !fi.isFile()) {
            if (reasonOut) {
                *reasonOut = QStringLiteral("ModelMissing: %1 dosyası bulunamadı (%2).").arg(label, relPath);
            }
            return {};
        }
        if (!validateModelFileHeader(fullPath, ext, reasonOut)) {
            return {};
        }
        return fullPath;
    };

    if (!model.components.isEmpty()) {
        for (const ModelComponentRecord &comp : model.components) {
            const bool isReq = comp.required || (comp.role == QStringLiteral("checkpoint"))
                            || (comp.role == QStringLiteral("diffusion-model"));
            const QString fullCandidate = QFileInfo(comp.relativePath).isAbsolute()
                ? comp.relativePath
                : baseDir.filePath(comp.relativePath);
            if (!isReq && !QFileInfo::exists(fullCandidate)) {
                continue;
            }

            const QString verifiedPath = checkReadableWithHeader(comp.relativePath, comp.componentId);
            if (verifiedPath.isEmpty()) {
                return false;
            }

            if (strict) {
                if (comp.licenseVerificationStatus != LicenseVerificationStatus::Verified) {
                    if (reasonOut) {
                        *reasonOut = QStringLiteral("Strict mode: bileşen lisansı doğrulanmamış (%1).").arg(comp.componentId);
                    }
                    return false;
                }
                if (!verifyLicenseFileStrict(comp.licenseFile, m_modelsDir,
                                             QStringLiteral("Bileşen (%1)").arg(comp.componentId), reasonOut)) {
                    return false;
                }
            }

            const QString role = comp.role.trimmed().toLower();
            if (role == QStringLiteral("checkpoint") || role == QStringLiteral("gguf-quant")) {
                primaryPath = verifiedPath;
            } else if (role == QStringLiteral("diffusion-model")) {
                if (!cli.hasDiffusionModelFlag) {
                    if (reasonOut) *reasonOut = QStringLiteral("CLI --diffusion-model seçeneğini desteklemiyor.");
                    return false;
                }
                extraArgs << QStringLiteral("--diffusion-model") << verifiedPath;
            } else if (role == QStringLiteral("vae")) {
                if (!cli.hasVaeFlag) {
                    if (reasonOut) *reasonOut = QStringLiteral("CLI --vae seçeneğini desteklemiyor.");
                    return false;
                }
                extraArgs << QStringLiteral("--vae") << verifiedPath;
            } else if (role == QStringLiteral("clip_l") || role == QStringLiteral("text-encoder")) {
                if (!cli.hasClipLFlag) {
                    if (reasonOut) *reasonOut = QStringLiteral("CLI --clip_l seçeneğini desteklemiyor.");
                    return false;
                }
                extraArgs << QStringLiteral("--clip_l") << verifiedPath;
            } else if (role == QStringLiteral("clip_g")) {
                if (!cli.hasClipGFlag) {
                    if (reasonOut) *reasonOut = QStringLiteral("CLI --clip_g seçeneğini desteklemiyor.");
                    return false;
                }
                extraArgs << QStringLiteral("--clip_g") << verifiedPath;
            } else if (role == QStringLiteral("t5xxl")) {
                if (!cli.hasT5xxlFlag) {
                    if (reasonOut) *reasonOut = QStringLiteral("CLI --t5xxl seçeneğini desteklemiyor.");
                    return false;
                }
                extraArgs << QStringLiteral("--t5xxl") << verifiedPath;
            } else if (role == QStringLiteral("controlnet")) {
                if (!cli.hasControlNetFlag) {
                    if (reasonOut) *reasonOut = QStringLiteral("CLI --control-net seçeneğini desteklemiyor.");
                    return false;
                }
                extraArgs << QStringLiteral("--control-net") << verifiedPath;
            } else {
                if (reasonOut) {
                    *reasonOut = QStringLiteral("Desteklenmeyen model bileşen rolü: %1").arg(comp.role);
                }
                return false;
            }
        }
    } else {
        if (model.expectedFiles.isEmpty()) {
            if (reasonOut) *reasonOut = QStringLiteral("ModelMissing: model beklenen dosya listesi boş.");
            return false;
        }
        primaryPath = checkReadableWithHeader(model.expectedFiles.first(), model.modelId);
        if (primaryPath.isEmpty()) {
            return false;
        }
    }

    if (primaryPath.isEmpty() && !extraArgs.contains(QStringLiteral("--diffusion-model"))) {
        if (reasonOut) *reasonOut = QStringLiteral("ModelMissing: ana model ağırlık dosyası tanımlı değil.");
        return false;
    }

    if (primaryModelPathOut) *primaryModelPathOut = primaryPath;
    if (extraComponentArgsOut) *extraComponentArgsOut = extraArgs;
    return true;
}

bool SdCppBackend::validateModelCompatibility(const ModelCatalogEntry &model,
                                              const GenerationRequest &request,
                                              const BackendDeviceDescriptor &device,
                                              QString *reasonOut) const
{
    const SdCppProbeSnapshot snap = cachedProbeSnapshot();
    if (!snap.probed || snap.state != CapabilityState::Available) {
        if (reasonOut) *reasonOut = QStringLiteral("SdCppBackend hazır değil: %1").arg(snap.detail);
        return false;
    }

    const bool strict = m_strictMode || request.strictMode;

    // SD5-R1: Check architecture/version compatibility explicitly!
    QString archDetail;
    const ModelArchitectureCompatibility archCompat = evaluateArchitectureCompatibility(model, snap, &archDetail);
    if (archCompat == ModelArchitectureCompatibility::Unsupported) {
        if (reasonOut) *reasonOut = archDetail;
        return false;
    }
    if (strict && archCompat == ModelArchitectureCompatibility::Unknown) {
        if (reasonOut) {
            *reasonOut = QStringLiteral("Strict mode: %1").arg(archDetail);
        }
        return false;
    }

    if (!device.isCpuDevice) {
        int gpuCount = 0;
        for (const SdCppDiscoveredDevice &d : snap.discoveredDevices) {
            if (!d.descriptor.isCpuDevice) ++gpuCount;
        }
        if ((gpuCount > 1 || device.sessionDeviceIndex > 0) && !snap.cli.hasBackendFlag) {
            if (reasonOut) {
                *reasonOut = QStringLiteral(
                    "Birden fazla GPU var ancak stable-diffusion.cpp sürümü --backend cihaz atamasını desteklemiyor.");
            }
            return false;
        }
        if (strict && device.deviceIdentitySource == DeviceIdentitySource::Unknown) {
            if (reasonOut) {
                *reasonOut = QStringLiteral("Strict mode: GPU cihaz kimliği doğrulanamıyor (Unknown).");
            }
            return false;
        }
    }

    if (!model.supportedTaskTypes.isEmpty()) {
        const bool supportsGen =
            model.supportedTaskTypes.contains(QStringLiteral("txt2img"), Qt::CaseInsensitive)
            || model.supportedTaskTypes.contains(QStringLiteral("img2img"), Qt::CaseInsensitive)
            || model.supportedTaskTypes.contains(QStringLiteral("inpaint"), Qt::CaseInsensitive)
            || model.supportedTaskTypes.contains(QStringLiteral("reference_edit"), Qt::CaseInsensitive);
        if (!supportsGen) {
            if (reasonOut) *reasonOut = QStringLiteral("SdCppBackend bu görev türünü desteklemiyor.");
            return false;
        }
    }

    if (!request.negativePrompt.trimmed().isEmpty() && !snap.cli.hasNegativePromptFlag) {
        if (reasonOut) *reasonOut = QStringLiteral("CLI --negative-prompt seçeneğini desteklemiyor.");
        return false;
    }

    return validateModelFilesAndLicenses(model, strict, snap.cli, nullptr, nullptr, reasonOut);
}

ResourceEstimateBreakdown SdCppBackend::estimatedResourceUsage(const ModelCatalogEntry &model,
                                                               const GenerationRequest &request,
                                                               const BackendDeviceDescriptor &) const
{
    ResourceEstimateBreakdown est;
    const qint64 minVram = std::max(1024, model.minimumVramMb);
    est.modelWeightsMb = (minVram * 70) / 100;
    est.textEncoderAndVaeMb = (minVram * 20) / 100;
    const qint64 pixels = static_cast<qint64>(request.width) * static_cast<qint64>(request.height);
    est.activationsAndWorkspaceMb = std::max<qint64>(512, (pixels * 4) / (1024 * 1024) * 32);
    est.safetyHeadroomMb = 512;
    return est;
}

bool SdCppBackend::buildCliArguments(const GenerationExecutionPlan &plan,
                                     const GenerationRequest &request,
                                     const ModelCatalogEntry &model,
                                     const QString &outputPngPath,
                                     QStringList &outArgs,
                                     QString *matchedCliDeviceOut,
                                     QString *errorOut) const
{
    outArgs.clear();
    if (!plan.isValid() || plan.backendId().compare(backendId(), Qt::CaseInsensitive) != 0) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz veya SdCppBackend ile uyumsuz yürütme planı.");
        return false;
    }

    const SdCppProbeSnapshot snap = cachedProbeSnapshot();
    if (!snap.probed || snap.state != CapabilityState::Available || !snap.cli.validSignature) {
        if (errorOut) *errorOut = QStringLiteral("SdCppBackend doğrulanmış CLI sözleşmesine sahip değil.");
        return false;
    }

    const bool strict = m_strictMode || request.strictMode;
    QString archDetail;
    const ModelArchitectureCompatibility archCompat = evaluateArchitectureCompatibility(model, snap, &archDetail);
    if (archCompat == ModelArchitectureCompatibility::Unsupported
        || (strict && archCompat == ModelArchitectureCompatibility::Unknown)) {
        if (errorOut) *errorOut = archDetail;
        return false;
    }

    QString matchedCliDeviceName;
    int gpuCount = 0;
    for (const SdCppDiscoveredDevice &item : snap.discoveredDevices) {
        if (!item.descriptor.isCpuDevice) ++gpuCount;
        if (item.descriptor.isCpuDevice == plan.device().isCpuDevice
            && item.descriptor.sessionDeviceIndex == plan.device().sessionDeviceIndex
            && item.descriptor.stableDeviceId == plan.device().stableDeviceId
            && item.descriptor.name == plan.device().name) {
            matchedCliDeviceName = item.cliDeviceName;
        }
    }
    if (matchedCliDeviceName.isEmpty()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Plandaki hedef cihaz (%1) keşfedilen CLI cihazlarıyla eşleşmiyor.")
                            .arg(plan.device().name);
        }
        return false;
    }
    if (matchedCliDeviceOut) {
        *matchedCliDeviceOut = matchedCliDeviceName;
    }

    QString primaryModelPath;
    QStringList extraComponentArgs;
    if (!validateModelFilesAndLicenses(model, strict, snap.cli, &primaryModelPath, &extraComponentArgs, errorOut)) {
        return false;
    }

    if (!primaryModelPath.isEmpty()) {
        if (!snap.cli.hasModelFlag) {
            if (errorOut) *errorOut = QStringLiteral("CLI --model seçeneğini desteklemiyor.");
            return false;
        }
        outArgs << QStringLiteral("--model") << primaryModelPath;
    }
    outArgs.append(extraComponentArgs);

    const StyleProfile profile = resolveStyleProfile(request.mode, request.profileId);
    const bool allowNetTranslate = !snap.version.contains(QStringLiteral("fixture"), Qt::CaseInsensitive)
        && !snap.executable.canonicalPath.contains(QStringLiteral("fake_sdcpp"), Qt::CaseInsensitive);
    const QString clipPrompt = ZepicaPipelineRouter::translatePromptForClip(request.prompt, allowNetTranslate);
    const QString initPath = request.initImagePath.trimmed();
    const QString maskPath = request.maskImagePath.trimmed();
    const bool isCenterEmblemMask =
        !initPath.isEmpty()
        && QFileInfo(maskPath).fileName().startsWith(QStringLiteral("center_circle_mask_"), Qt::CaseInsensitive);

    const bool isFluxSchnell = model.modelId.contains(QStringLiteral("schnell"), Qt::CaseInsensitive);
    const bool isFluxKontext = model.modelId.contains(QStringLiteral("kontext"), Qt::CaseInsensitive);
    const bool useRefImage = !initPath.isEmpty()
        && !isCenterEmblemMask
        && maskPath.isEmpty()
        && isFluxKontext
        && snap.cli.hasRefImageFlag;
    const bool isLogoIntent = (profile.id == QStringLiteral("photo-logo-3d"))
        || (request.pipelineIntent == QStringLiteral("logo_3d"))
        || request.pipelineStages.contains(QStringLiteral("bg_remove"), Qt::CaseInsensitive);

    // Put the user's subject FIRST so SDXL CLIP / FLUX T5 gives maximum attention weight to the requested emblem/scene
    QString effectivePrompt;
    if (isCenterEmblemMask) {
        // Generate the requested foreground icon cleanly on pure flat black for crisp alpha extraction (Layer 2)
        effectivePrompt = clipPrompt
            + QStringLiteral(", centered 3d glossy icon object isolated on solid pure flat black background, crisp sharp edges, no vignette, no fog, no floor, no background glow, studio rim lighting, icon only");
    } else if (useRefImage) {
        effectivePrompt = buildKontextReferencePrompt(clipPrompt, profile, isLogoIntent);
    } else {
        effectivePrompt = profile.promptPrefix.trimmed().isEmpty()
            ? clipPrompt
            : (clipPrompt + QStringLiteral(", ") + profile.promptPrefix);
    }
    const QString trimmedUserNeg = request.negativePrompt.trimmed();
    const QString trimmedProfileNeg = profile.defaultNegativePrompt.trimmed();
    const QString effectiveNeg = trimmedUserNeg.isEmpty()
        ? trimmedProfileNeg
        : (trimmedProfileNeg.isEmpty()
            ? trimmedUserNeg
            : (trimmedProfileNeg + QStringLiteral(", ") + trimmedUserNeg));

    int effectiveSteps = request.steps;
    if (isFluxSchnell && request.steps > 8) {
        // FLUX.1 [schnell] is timestep-distilled for 1..4 steps; high step counts (e.g. 28-36 from SDXL profiles)
        // degrade geometry and waste compute even in manual mode.
        effectiveSteps = 4;
    } else if (isFluxKontext && request.steps > 28) {
        effectiveSteps = 24;
    }
    // FLUX.1 models in stable-diffusion.cpp must run at --cfg-scale 1.0 (distilled guidance is passed via --guidance);
    // passing SDXL CFG values (5.0..7.5) in manual mode fries colors and breaks anatomy.
    const double effectiveCfg = (isFluxSchnell || isFluxKontext)
        ? 1.0
        : request.cfgScale;

    outArgs << QStringLiteral("--prompt") << effectivePrompt;
    if (!effectiveNeg.trimmed().isEmpty() && !((isFluxSchnell || isFluxKontext) && effectiveCfg <= 1.01)) {
        if (!snap.cli.hasNegativePromptFlag) {
            if (errorOut) *errorOut = QStringLiteral("CLI --negative-prompt seçeneğini desteklemiyor.");
            return false;
        }
        outArgs << QStringLiteral("--negative-prompt") << effectiveNeg;
    }

    if (!initPath.isEmpty() && !isCenterEmblemMask) {
        const QFileInfo initInfo(initPath);
        if (!initInfo.exists() || !initInfo.isFile() || !initInfo.isReadable()) {
            if (errorOut) *errorOut = QStringLiteral("Kaynak görsel okunamadı: %1").arg(initPath);
            return false;
        }
        if (useRefImage) {
            outArgs << QStringLiteral("--ref-image") << initInfo.absoluteFilePath();
        } else {
            const double clampedStrength = std::clamp(request.strength, 0.05, 1.0);
            outArgs << QStringLiteral("--init-img") << initInfo.absoluteFilePath()
                    << QStringLiteral("--strength") << QString::number(clampedStrength, 'f', 2);

            if (!maskPath.isEmpty()) {
                const QFileInfo maskInfo(maskPath);
                if (!maskInfo.exists() || !maskInfo.isFile() || !maskInfo.isReadable()) {
                    if (errorOut) *errorOut = QStringLiteral("Maske görseli okunamadı: %1").arg(maskPath);
                    return false;
                }
                outArgs << QStringLiteral("--mask") << maskInfo.absoluteFilePath();
            }
        }
    }

    outArgs << QStringLiteral("-W") << QString::number(request.width)
            << QStringLiteral("-H") << QString::number(request.height)
            << QStringLiteral("--steps") << QString::number(effectiveSteps);

    if (snap.cli.hasCfgScaleFlag) {
        outArgs << QStringLiteral("--cfg-scale") << QString::number(effectiveCfg, 'f', 2);
    } else {
        if (errorOut) *errorOut = QStringLiteral("CLI --cfg-scale seçeneğini desteklemiyor.");
        return false;
    }

    if (isFluxKontext && snap.cli.hasGuidanceFlag) {
        // Map user strength (0.10..0.95) to FLUX.1 Kontext distilled guidance (2.10..3.50);
        // default 0.75 -> 2.75 (2.50..2.80 sweet spot for high-fidelity 3D logo edits).
        const double clampedStrength = std::clamp(request.strength, 0.10, 0.95);
        const double guidance = std::clamp(2.0 + clampedStrength, 2.10, 3.50);
        outArgs << QStringLiteral("--guidance") << QString::number(guidance, 'f', 2);
    }

    if (model.modelFamily.compare(QStringLiteral("sdxl"), Qt::CaseInsensitive) == 0) {
        if (snap.cli.hasSamplingMethodFlag) {
            outArgs << QStringLiteral("--sampling-method") << QStringLiteral("euler_a");
        }
        if (snap.cli.hasSchedulerFlag) {
            outArgs << QStringLiteral("--scheduler") << QStringLiteral("karras");
        }
    } else if (model.modelFamily.compare(QStringLiteral("flux"), Qt::CaseInsensitive) == 0) {
        if (snap.cli.hasSamplingMethodFlag) {
            outArgs << QStringLiteral("--sampling-method") << QStringLiteral("euler");
        }
    }

    const qint64 resolvedSeed = (request.seed >= 0)
        ? request.seed
        : static_cast<qint64>(QRandomGenerator::global()->bounded(1, 2147483647));
    if (snap.cli.hasSeedFlag) {
        outArgs << QStringLiteral("--seed") << QString::number(resolvedSeed);
    } else {
        if (errorOut) *errorOut = QStringLiteral("CLI --seed seçeneğini desteklemiyor.");
        return false;
    }

    if (plan.offloadPolicy() == OffloadPolicy::HybridCpuOffload) {
        if (!snap.cli.hasOffloadToCpuFlag) {
            if (errorOut) *errorOut = QStringLiteral("Plan HybridCpuOffload gerektiriyor ancak CLI --offload-to-cpu desteklemiyor.");
            return false;
        }
        outArgs << QStringLiteral("--offload-to-cpu");
    }

    const VaeSafetyDecision vaeDecision = evaluateVaeSafetyDecision(model, request, plan, snap.cli);
    if (vaeDecision.strategy == VaeExecutionStrategy::Unsupported) {
        if (errorOut) *errorOut = vaeDecision.reason;
        return false;
    }
    const bool forceFluxTiledVae =
        (model.modelFamily.compare(QStringLiteral("flux"), Qt::CaseInsensitive) == 0)
        && (plan.offloadPolicy() == OffloadPolicy::HybridCpuOffload)
        && snap.cli.hasVaeTilingFlag;
    if (vaeDecision.useVaeTiling || forceFluxTiledVae) {
        outArgs << QStringLiteral("--vae-tiling");
    }

    const bool offloadTextEncoderToCpu =
        (model.modelFamily.compare(QStringLiteral("flux"), Qt::CaseInsensitive) == 0)
        && (plan.offloadPolicy() == OffloadPolicy::HybridCpuOffload);

    if (snap.cli.hasBackendFlag) {
        QString backendSpec = matchedCliDeviceName;
        if (offloadTextEncoderToCpu) {
            backendSpec += QStringLiteral(",te=cpu");
        }
        if (vaeDecision.useCpuVae) {
            backendSpec += QStringLiteral(",vae=cpu");
        }
        outArgs << QStringLiteral("--backend") << backendSpec;
    } else {
        if (vaeDecision.useCpuVae && snap.cli.hasVaeOnCpuFlag) {
            outArgs << QStringLiteral("--vae-on-cpu");
        }
        if (gpuCount > 1 || plan.device().sessionDeviceIndex > 0) {
            if (errorOut) *errorOut = QStringLiteral("CLI çoklu cihaz için --backend seçeneğini desteklemiyor.");
            return false;
        }
    }

    const QString diagnosticLevel = request.diagnosticLevel.trimmed().toLower();
    if (diagnosticLevel == QStringLiteral("verbose") || diagnosticLevel == QStringLiteral("debug")) {
        outArgs << QStringLiteral("--log-level") << diagnosticLevel;
    }
    outArgs << QStringLiteral("-o") << outputPngPath;
    return true;
}

BackendExecutionResult SdCppBackend::executePlan(const GenerationExecutionPlan &plan,
                                                 const GenerationRequest &request,
                                                 const std::atomic_bool &cancelRequested,
                                                 const std::function<void(int)> &onProgress)
{
    BackendExecutionResult res;
    if (!plan.isValid() || plan.backendId().compare(backendId(), Qt::CaseInsensitive) != 0) {
        res.success = false;
        res.errorMessage = QStringLiteral("Geçersiz veya uyumsuz yürütme planı.");
        return res;
    }

    if (cancelRequested.load()) {
        res.cancelled = true;
        res.errorMessage = QStringLiteral("Görev başlatılmadan önce iptal edildi.");
        return res;
    }

    SdCppProbeSnapshot snap;
    ModelCatalogEntry modelEntry;
    bool foundModel = false;
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        snap = m_state->snapshot;
        for (const ModelCatalogEntry &m : m_state->catalog) {
            if (m.modelId == plan.modelId()) {
                modelEntry = m;
                foundModel = true;
                break;
            }
        }
    }

    QString idErr;
    if (!verifyExecutableIdentityUnchanged(snap.executable, &idErr)) {
        res.success = false;
        res.errorMessage = idErr;
        return res;
    }

    if (!foundModel) {
        res.success = false;
        res.errorMessage = QStringLiteral("ModelMissing: plandaki model katalogda bulunamadı (%1).").arg(plan.modelId());
        return res;
    }

    QTemporaryDir tempOutDir;
    if (!tempOutDir.isValid()) {
        res.success = false;
        res.errorMessage = QStringLiteral("Geçici çıktı dizini oluşturulamadı.");
        return res;
    }
    const QString outPngPath = QDir(tempOutDir.path()).filePath(QStringLiteral("zepica_sdcpp_out.png"));

    const VaeSafetyDecision vaeDecision = evaluateVaeSafetyDecision(modelEntry, request, plan, snap.cli);
    auto vaeStrategyName = [](VaeExecutionStrategy s) -> QString {
        switch (s) {
        case VaeExecutionStrategy::GpuDirect: return QStringLiteral("gpu_direct");
        case VaeExecutionStrategy::GpuTiled: return QStringLiteral("gpu_tiled");
        case VaeExecutionStrategy::CpuOffload: return QStringLiteral("cpu_offload");
        case VaeExecutionStrategy::CpuOffloadTiled: return QStringLiteral("cpu_offload_tiled");
        case VaeExecutionStrategy::Unsupported: return QStringLiteral("unsupported");
        }
        return QStringLiteral("unknown");
    };
    res.diagnostics.vaeStrategy = vaeStrategyName(vaeDecision.strategy);
    res.diagnostics.vramReliable = vaeDecision.vramReliable;
    res.diagnostics.vaeDecisionReason = vaeDecision.reason;

    GenerationRequest effectiveRequest = request;
    if (modelEntry.modelId.contains(QStringLiteral("kontext"), Qt::CaseInsensitive)
        && !effectiveRequest.initImagePath.trimmed().isEmpty()
        && effectiveRequest.maskImagePath.trimmed().isEmpty()) {
        effectiveRequest.initImagePath =
            prepareReferenceImageForKontext(effectiveRequest.initImagePath.trimmed(), tempOutDir.path());
    }

    QStringList args;
    QString matchedCliDevice;
    QString buildErr;
    if (!buildCliArguments(plan, effectiveRequest, modelEntry, outPngPath, args, &matchedCliDevice, &buildErr)) {
        res.success = false;
        res.errorMessage = buildErr;
        res.diagnostics.terminalReason = (vaeDecision.strategy == VaeExecutionStrategy::Unsupported)
            ? QStringLiteral("vae_vram_unsupported")
            : QStringLiteral("invalid_arguments");
        return res;
    }

    auto &supervisor = ZepicaProcessSupervisor::instance();
    if (supervisor.isDeviceOccupied(matchedCliDevice)) {
        res.success = false;
        res.errorMessage = QStringLiteral(
            "Fiziksel cihaz (%1) hâlâ çalışan veya karantinadaki bir yerel süreç tarafından tutuluyor.")
                               .arg(matchedCliDevice);
        return res;
    }

    const int terminateGraceMs = m_terminateGraceMs;
    const int killWaitMs = m_killWaitMs;
    const bool suppressSigkill = m_suppressSigkillForTesting.load();

    // QProcess is created, operated, and deleted strictly on this worker thread.
    // Its QEventLoop NEVER exits while `proc->state() != QProcess::NotRunning`, guaranteeing:
    // 1) Physical worker slot & device occupancy remain held until OS child exits & is reaped.
    // 2) Zero zombies & zero FD leaks when a Quarantined/D-state child eventually exits.
    // 3) Zero cross-thread QProcess calls and zero ~QProcess() on running processes.
    uint64_t trackingId = supervisor.registerSpawnedProcess(0, matchedCliDevice);
    QPointer<ProcessExecutionOwner> ownerWeak
        = supervisor.attachOwner(trackingId, tempOutDir.path(), buildControlledProcessEnvironment());
    ProcessExecutionOwner &procOwner = *ownerWeak;

    QByteArray stdoutBytes;
    QByteArray stderrBytes;
    QProcess::ExitStatus exitStatus = QProcess::NormalExit;
    int exitCode = -1;
    const QDateTime startedAt = QDateTime::currentDateTimeUtc();
    auto finalizeDiagnostics = [&](const QString &reason) {
        res.diagnostics.backendId = backendId();
        res.diagnostics.modelId = modelEntry.modelId;
        res.diagnostics.modelVersion = modelEntry.modelVersion;
        res.diagnostics.modelSha256 = modelEntry.sha256;
        res.diagnostics.diagnosticLevel = request.diagnosticLevel.trimmed().toLower();
        res.diagnostics.redactedArgv = sanitizeDiagnosticArgv(args);
        res.diagnostics.redactionNeedles = { request.prompt, request.negativePrompt };
        for (int i = 0; i + 1 < res.diagnostics.redactedArgv.size(); ++i) {
            const QString key = res.diagnostics.redactedArgv.at(i);
            if (key == QStringLiteral("--prompt") || key == QStringLiteral("--negative-prompt")) {
                res.diagnostics.redactionNeedles.append(res.diagnostics.redactedArgv.at(i + 1));
                res.diagnostics.redactedArgv[i + 1] = QStringLiteral("<redacted>");
            }
        }
        res.diagnostics.stdoutBytes = sanitizeDiagnosticBytes(stdoutBytes, res.diagnostics.redactionNeedles);
        res.diagnostics.stderrBytes = sanitizeDiagnosticBytes(stderrBytes, res.diagnostics.redactionNeedles);
        res.diagnostics.startedAt = startedAt.toString(Qt::ISODateWithMs);
        res.diagnostics.finishedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
        res.diagnostics.durationMs = startedAt.msecsTo(QDateTime::currentDateTimeUtc());
        res.diagnostics.exitCode = exitCode;
        res.diagnostics.exitStatus = exitStatus == QProcess::NormalExit ? QStringLiteral("normal") : QStringLiteral("crash");
        res.diagnostics.terminalReason = reason;
    };
    int lastProgressPercent = 0;

    QEventLoop loop;
    QTimer cancelPoll;
    cancelPoll.setInterval(15);

    QObject::connect(&procOwner, &ProcessExecutionOwner::started, &loop, [&](qint64 pid) {
        if (trackingId != 0) {
            supervisor.updateProcessState(trackingId, ProcessLifecycleState::Running, pid);
        }
    });

    QObject::connect(&procOwner, &ProcessExecutionOwner::stdoutReady, &loop, [&](const QByteArray &raw) {
        stdoutBytes += raw;
        const QString chunk = QString::fromUtf8(raw);
        if (onProgress) {
            const int pct = parseProgressPercent(chunk, lastProgressPercent);
            if (pct >= 0) {
                onProgress(pct);
            }
        }
    });
    QObject::connect(&procOwner, &ProcessExecutionOwner::stderrReady, &loop, [&](const QByteArray &raw) {
        stderrBytes += raw;
    });

    bool startFailed = false;
    bool processFinishedSignalReceived = false;
    QString procErrStr;
    QObject::connect(&procOwner, &ProcessExecutionOwner::failed, &loop, [&](const QString &error) {
        startFailed = true;
        procErrStr = error;
        loop.quit();
    });
    bool processRunning = false;
    QObject::connect(&procOwner, &ProcessExecutionOwner::started, &loop, [&](qint64) {
        processRunning = true;
    });
    QObject::connect(&procOwner, &ProcessExecutionOwner::finished, &loop, [&](int code, QProcess::ExitStatus status) {
        processFinishedSignalReceived = true;
        processRunning = false;
        exitCode = code;
        exitStatus = status;
        if (trackingId != 0) {
            supervisor.updateProcessState(trackingId, ProcessLifecycleState::Exited);
        }
        loop.quit();
    });

    bool cancelTriggered = false;
    bool handedOff = false; // Phase 2: logical task detached; supervisor owns physical cleanup
    QObject::connect(&cancelPoll, &QTimer::timeout, &loop, [&]() {
        if (!cancelTriggered && cancelRequested.load()) {
            cancelTriggered = true;
            if (processRunning) {
                if (trackingId != 0) {
                    supervisor.updateProcessState(trackingId, ProcessLifecycleState::Terminating);
                }
                procOwner.terminateProcess();
            }
        }
    });

    cancelPoll.start();
    procOwner.start(snap.executable.canonicalPath, args);

    if (!startFailed) {
        QTimer cleanupEscalation;
        cleanupEscalation.setInterval(20);
        QElapsedTimer cancelElapsed;
        bool killSent = false;
        bool markedQuarantined = false;

        QObject::connect(&cleanupEscalation, &QTimer::timeout, &loop, [&]() {
            if (!cancelTriggered) {
                return;
            }
            if (!cancelElapsed.isValid()) {
                cancelElapsed.start();
            }
            if (!processRunning && processFinishedSignalReceived) {
                loop.quit();
                return;
            }
            const qint64 elapsed = cancelElapsed.elapsed();
            if (!killSent && elapsed >= terminateGraceMs) {
                killSent = true;
                supervisor.updateProcessState(trackingId, ProcessLifecycleState::Killing, 0);
                if (!suppressSigkill) {
                    procOwner.killProcess();
                }
            } else if (killSent && !markedQuarantined
                       && elapsed >= std::max(terminateGraceMs + killWaitMs, m_quarantineTimeoutMs)) {
                // SD6-R1: Process survived SIGKILL + killWaitMs (e.g. kernel D-state).
                // Transition to explicit Quarantined/Unreaped state while keeping this worker QEventLoop
                // alive until physical exit so the device/slot stays Occupied and reaping is guaranteed!
                markedQuarantined = true;
                supervisor.updateProcessState(trackingId, ProcessLifecycleState::Quarantined, 0);
                if (onProgress) onProgress(-2); // state marker; process remains owned and unreaped
                procOwner.markQuarantined();
                // Phase 2: release the worker thread. Physical process, owner and QThread stay
                // under supervisor ownership; the reservation is held until physical cleanup.
                handedOff = true;
                loop.quit();
            }
        });
        cleanupEscalation.start();
        loop.exec();
        cleanupEscalation.stop();
    }
    cancelPoll.stop();

    if (handedOff && !processFinishedSignalReceived) {
        // Drop every connection into this stack frame before returning.
        QObject::disconnect(&procOwner, nullptr, &loop, nullptr);
        supervisor.detachCleanup(trackingId);
        finalizeDiagnostics(QStringLiteral("quarantined"));
        res.cancelled = true;
        res.success = false;
        res.errorMessage = QStringLiteral("Yerel stable-diffusion.cpp süreci karantinaya alındı; fiziksel temizlik supervisor tarafından sürdürülüyor.");
        return res;
    }

    // Qt QProcess (forkfd/pidfd on Linux) is the SOLE child reaper: never call ::waitpid() externally.
    if (processFinishedSignalReceived && !processRunning) {
        supervisor.updateProcessState(trackingId, ProcessLifecycleState::Reaped);
    }
    supervisor.markReapedAndCleanedUp(trackingId);

    if (cancelTriggered || cancelRequested.load()) {
        finalizeDiagnostics(QStringLiteral("cancelled"));
        res.cancelled = true;
        res.success = false;
        res.errorMessage = QStringLiteral("Yerel stable-diffusion.cpp süreci iptal edildi ve fiziksel olarak sonlandırıldı.");
        return res;
    }

    if (startFailed) {
        finalizeDiagnostics(QStringLiteral("failed_to_start"));
        res.success = false;
        res.errorMessage = QStringLiteral("stable-diffusion.cpp başlatılamadı (yol=%1, kaynak=%2): %3")
                               .arg(snap.executable.canonicalPath,
                                    executableSourceToString(snap.executable.source),
                                    procErrStr);
        return res;
    }

    const SdCppOutputAnalysis outputAnalysis = analyzeBackendOutput(stdoutBytes, stderrBytes);
    res.diagnostics.memoryPrecheckExceeded = outputAnalysis.memoryPrecheckExceeded;
    res.diagnostics.memoryPrecheckDetail = outputAnalysis.memoryPrecheckDetail;
    res.diagnostics.gpuResetOrDeviceLossDetected = outputAnalysis.gpuResetOrDeviceLossDetected;
    res.diagnostics.gpuErrorSignal = outputAnalysis.gpuErrorSignal;

    if (exitStatus != QProcess::NormalExit || exitCode != 0) {
        finalizeDiagnostics(outputAnalysis.gpuResetOrDeviceLossDetected
                                ? QStringLiteral("gpu_reset_or_device_loss")
                                : QStringLiteral("failed"));
        res.success = false;
        const QString tail = QString::fromUtf8(stderrBytes.isEmpty() ? stdoutBytes : stderrBytes).trimmed().right(240);
        res.errorMessage = QStringLiteral("stable-diffusion.cpp hata ile sonlandı (çıkış=%1): %2")
                               .arg(exitCode)
                               .arg(tail.isEmpty() ? procErrStr : tail);
        return res;
    }

    QFile outFile(outPngPath);
    if (!outFile.exists() || !outFile.open(QIODevice::ReadOnly) || outFile.size() <= 0) {
        res.pngArtifactValid = false;
        res.diagnostics.pngArtifactValid = false;
        finalizeDiagnostics(outputAnalysis.gpuResetOrDeviceLossDetected
                                ? QStringLiteral("gpu_reset_or_device_loss")
                                : QStringLiteral("missing_output"));
        res.success = false;
        res.errorMessage = QStringLiteral("stable-diffusion.cpp çıktı PNG dosyası üretmedi veya dosya boş.");
        return res;
    }

    QByteArray pngBytes = outFile.readAll();
    QImage decoded;
    if (!pngBytes.startsWith("\x89PNG") || !decoded.loadFromData(pngBytes, "PNG") || decoded.isNull()) {
        res.pngArtifactValid = false;
        res.diagnostics.pngArtifactValid = false;
        finalizeDiagnostics(QStringLiteral("invalid_output"));
        res.success = false;
        res.errorMessage = QStringLiteral("stable-diffusion.cpp bozuk veya geçersiz PNG üretti.");
        return res;
    }

    if (decoded.width() != request.width || decoded.height() != request.height) {
        res.pngArtifactValid = false;
        res.diagnostics.pngArtifactValid = false;
        finalizeDiagnostics(QStringLiteral("resolution_mismatch"));
        res.success = false;
        res.errorMessage = QStringLiteral("Üretilen PNG çözünürlüğü (%1x%2) beklenen çözünürlükle (%3x%4) eşleşmiyor.")
                               .arg(decoded.width()).arg(decoded.height())
                               .arg(request.width).arg(request.height);
        return res;
    }

    // Optional Pass 2: Standalone Real-ESRGAN upscale (-M upscale) after SDXL VRAM is freed
    if (request.pipelineStages.contains(QStringLiteral("upscale"), Qt::CaseInsensitive)
        && snap.cli.hasUpscaleModelFlag
        && !cancelRequested.load()) {
        QString upscalerPath;
        const QStringList upscalerCandidates = {
            QDir(m_modelsDir).filePath(QStringLiteral("RealESRGAN_x4plus.pth")),
            QDir(m_modelsDir).filePath(QStringLiteral("upscalers/RealESRGAN_x4plus.pth"))
        };
        for (const QString &cand : upscalerCandidates) {
            const QFileInfo ufi(cand);
            if (ufi.exists() && ufi.isFile() && ufi.isReadable() && ufi.size() > 0) {
                upscalerPath = ufi.absoluteFilePath();
                break;
            }
        }
        if (!upscalerPath.isEmpty()) {
            const QString upscaledPngPath = QFileInfo(outPngPath).dir().filePath(QStringLiteral("zepica_sdcpp_upscaled.png"));
            QProcess upProc;
            upProc.setProcessEnvironment(buildControlledProcessEnvironment());
            upProc.setProcessChannelMode(QProcess::MergedChannels);
            upProc.start(snap.executable.canonicalPath,
                         {QStringLiteral("-M"), QStringLiteral("upscale"),
                          QStringLiteral("--upscale-model"), upscalerPath,
                          QStringLiteral("-i"), outPngPath,
                          QStringLiteral("-o"), upscaledPngPath});
            if (upProc.waitForStarted(3000) && upProc.waitForFinished(180000)
                && upProc.exitStatus() == QProcess::NormalExit && upProc.exitCode() == 0) {
                QFile upFile(upscaledPngPath);
                if (upFile.exists() && upFile.open(QIODevice::ReadOnly) && upFile.size() > 0) {
                    const QByteArray upBytes = upFile.readAll();
                    QImage upDecoded;
                    if (upBytes.startsWith("\x89PNG") && upDecoded.loadFromData(upBytes, "PNG") && !upDecoded.isNull()) {
                        decoded = upDecoded;
                        pngBytes = upBytes;
                    }
                }
            }
        }
    }

    // If masked inpainting was used, preserve the original init image pixel-for-pixel outside the white mask
    // (including original transparent alpha channel), blending smoothly across any feathered mask rim.
    bool preservedAlphaOuterFrame = false;
    if (!request.initImagePath.trimmed().isEmpty() && !request.maskImagePath.trimmed().isEmpty()) {
        QImage origInit;
        QImage origMask;
        if (origInit.load(request.initImagePath.trimmed()) && !origInit.isNull()
            && origMask.load(request.maskImagePath.trimmed()) && !origMask.isNull()) {
            const QString maskName = QFileInfo(request.maskImagePath.trimmed()).fileName();
            const bool fitIntoMask =
                maskName.startsWith(QStringLiteral("center_circle_mask_"), Qt::CaseInsensitive);
            int overlayPct = 64;
            if (fitIntoMask) {
                static const QRegularExpression kPctRx(QStringLiteral("center_circle_mask_(\\d+)pct\\.png"),
                                                       QRegularExpression::CaseInsensitiveOption);
                const QRegularExpressionMatch m = kPctRx.match(maskName);
                if (m.hasMatch()) {
                    overlayPct = qBound(40, m.captured(1).toInt(), 80);
                }
            }
            const QImage composited = applyMaskedOuterPreservation(decoded, origInit, origMask, fitIntoMask, overlayPct);
            QByteArray reencoded;
            QBuffer buf(&reencoded);
            if (buf.open(QIODevice::WriteOnly) && composited.save(&buf, "PNG") && reencoded.startsWith("\x89PNG")) {
                decoded = composited;
                pngBytes = reencoded;
                preservedAlphaOuterFrame = origInit.hasAlphaChannel();
            }
        }
    }

    // Optional border-connected transparent background post-process for logo/transparent PNG requests
    if (!preservedAlphaOuterFrame
        && request.pipelineStages.contains(QStringLiteral("bg_remove"), Qt::CaseInsensitive)) {
        const QImage transparent = applyBorderConnectedBgRemoval(decoded);
        QByteArray reencoded;
        QBuffer buf(&reencoded);
        if (buf.open(QIODevice::WriteOnly) && transparent.save(&buf, "PNG") && reencoded.startsWith("\x89PNG")) {
            decoded = transparent;
            pngBytes = reencoded;
        }
    }

    res.pngArtifactValid = true;
    res.diagnostics.pngArtifactValid = true;

    // Even if exit code == 0 and PNG is structurally valid, a verified GPU reset/device-loss
    // signal MUST prevent marking the task as Succeeded!
    if (outputAnalysis.gpuResetOrDeviceLossDetected) {
        res.success = false;
        res.isRealModelInference = false;
        res.inferenceProcessSucceeded = true;
        finalizeDiagnostics(QStringLiteral("gpu_reset_or_device_loss"));
        res.errorMessage = QStringLiteral(
            "GPU reset veya device-loss sinyali tespit edildi (%1); çıktı PNG yapısal olarak geçerli olsa da güvenilir değil.")
                               .arg(outputAnalysis.gpuErrorSignal);
        return res;
    }

    const QString artifactSha256 =
        QString::fromLatin1(QCryptographicHash::hash(pngBytes, QCryptographicHash::Sha256).toHex());
    const bool isFixtureBinary =
        snap.version.contains(QStringLiteral("fixture"), Qt::CaseInsensitive)
        || snap.executable.canonicalPath.contains(QStringLiteral("fake_sdcpp"), Qt::CaseInsensitive);

    res.success = true;
    res.isTestFixture = isFixtureBinary;
    res.modelComponentsVerified = true; // Verified by resolveModelExecutionArgs() before process launch
    res.inferenceProcessSucceeded = true; // Process exited normally with code 0
    res.pngArtifactValid = true;
    res.artifactSha256 = artifactSha256;
    res.evidenceSource = isFixtureBinary
        ? QStringLiteral("test-fixture")
        : QStringLiteral("local-verified");
    res.pngBytes = pngBytes;
    finalizeDiagnostics(QStringLiteral("succeeded"));
    res.modelId = modelEntry.modelId.trimmed();
    res.modelVersion = modelEntry.modelVersion.trimmed();
    res.isRealModelInference = !res.isTestFixture
        && (res.evidenceSource == QStringLiteral("local-verified"))
        && res.modelComponentsVerified
        && res.inferenceProcessSucceeded
        && res.pngArtifactValid
        && (res.artifactSha256.size() == 64)
        && !res.modelId.isEmpty()
        && !res.modelVersion.isEmpty();
    res.image = decoded;
    return res;
}

namespace {

QImage extractCleanForegroundAlpha(const QImage &source,
                                   int baseHardDist,
                                   int baseSoftDist,
                                   bool pruneDetachedHalos)
{
    if (source.isNull() || source.width() < 4 || source.height() < 4) {
        return source;
    }

    QImage img = source.convertToFormat(QImage::Format_ARGB32);
    const int w = img.width();
    const int h = img.height();

    // 1) Robust border background estimation using median across sampled border pixels
    std::vector<int> rs;
    std::vector<int> gs;
    std::vector<int> bs;
    const int stepX = std::max(1, w / 32);
    const int stepY = std::max(1, h / 32);
    rs.reserve(140);
    gs.reserve(140);
    bs.reserve(140);
    auto sampleBorder = [&](int x, int y) {
        const QRgb p = img.pixel(x, y);
        rs.push_back(qRed(p));
        gs.push_back(qGreen(p));
        bs.push_back(qBlue(p));
    };
    for (int x = 0; x < w; x += stepX) {
        sampleBorder(x, 0);
        sampleBorder(x, h - 1);
    }
    for (int y = 0; y < h; y += stepY) {
        sampleBorder(0, y);
        sampleBorder(w - 1, y);
    }
    std::sort(rs.begin(), rs.end());
    std::sort(gs.begin(), gs.end());
    std::sort(bs.begin(), bs.end());
    const size_t mid = rs.size() / 2;
    const int bgR = rs[mid];
    const int bgG = gs[mid];
    const int bgB = bs[mid];

    // Adapt tolerance slightly to gentle studio vignette/gradient on the border (clamped to avoid leaking)
    const size_t q25 = rs.size() / 4;
    const size_t q75 = (rs.size() * 3) / 4;
    const int iqr = std::max({rs[q75] - rs[q25], gs[q75] - gs[q25], bs[q75] - bs[q25]});
    const int spreadBoost = std::clamp(iqr / 2, 0, 18);
    const int hardDist = baseHardDist + spreadBoost;
    const int softDist = baseSoftDist + spreadBoost;
    const int hardDistSq = hardDist * hardDist;
    const int softDistSq = softDist * softDist;
    const int gradientStepSq = 28 * 28;

    auto colorDistSq = [&](QRgb px) -> int {
        const int dr = qRed(px) - bgR;
        const int dg = qGreen(px) - bgG;
        const int db = qBlue(px) - bgB;
        return dr * dr + dg * dg + db * db;
    };
    auto pairDistSq = [](QRgb a, QRgb b) -> int {
        const int dr = qRed(a) - qRed(b);
        const int dg = qGreen(a) - qGreen(b);
        const int db = qBlue(a) - qBlue(b);
        return dr * dr + dg * dg + db * db;
    };

    // 2) Gradient-adaptive border-connected flood-fill with smoothstep edge feathering
    std::vector<uint8_t> visited(static_cast<size_t>(w) * static_cast<size_t>(h), 0);
    QQueue<QPoint> q;
    auto tryEnqueueBorder = [&](int x, int y) {
        const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
        if (visited[idx]) return;
        if (colorDistSq(img.pixel(x, y)) <= softDistSq) {
            visited[idx] = 1;
            q.enqueue(QPoint(x, y));
        }
    };
    for (int x = 0; x < w; ++x) {
        tryEnqueueBorder(x, 0);
        tryEnqueueBorder(x, h - 1);
    }
    for (int y = 0; y < h; ++y) {
        tryEnqueueBorder(0, y);
        tryEnqueueBorder(w - 1, y);
    }

    auto tryEnqueueNeighbor = [&](int nx, int ny, QRgb parentPx, bool parentIsHardBg) {
        const size_t idx = static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx);
        if (visited[idx]) return;
        const QRgb npx = img.pixel(nx, ny);
        const int nd2 = colorDistSq(npx);
        if (parentIsHardBg && nd2 <= softDistSq) {
            visited[idx] = 1;
            q.enqueue(QPoint(nx, ny));
        } else if (nd2 <= softDistSq && pairDistSq(npx, parentPx) <= gradientStepSq) {
            // Gently follow smooth studio vignette / soft shadow gradients without crossing hard object edges
            visited[idx] = 1;
            q.enqueue(QPoint(nx, ny));
        }
    };

    while (!q.isEmpty()) {
        const QPoint pt = q.dequeue();
        const QRgb px = img.pixel(pt);
        const int d2 = colorDistSq(px);
        int newAlpha = 0;
        if (d2 > hardDistSq) {
            const double ratio = static_cast<double>(d2 - hardDistSq) / static_cast<double>(std::max(1, softDistSq - hardDistSq));
            const double smooth = ratio * ratio * (3.0 - 2.0 * ratio);
            newAlpha = std::clamp(static_cast<int>(smooth * 255.0), 0, 255);
        }
        img.setPixel(pt, qRgba(qRed(px), qGreen(px), qBlue(px), newAlpha));

        const bool isHardBg = (d2 <= hardDistSq);
        if (isHardBg || newAlpha < 96) {
            if (pt.x() > 0) tryEnqueueNeighbor(pt.x() - 1, pt.y(), px, isHardBg);
            if (pt.x() + 1 < w) tryEnqueueNeighbor(pt.x() + 1, pt.y(), px, isHardBg);
            if (pt.y() > 0) tryEnqueueNeighbor(pt.x(), pt.y() - 1, px, isHardBg);
            if (pt.y() + 1 < h) tryEnqueueNeighbor(pt.x(), pt.y() + 1, px, isHardBg);
        }
    }

    // 2b) Enclosed bright-white pocket removal (for any logo with rings, handles, shield cutouts, or letter holes)
    const int bgMax = std::max({bgR, bgG, bgB});
    const int bgMin = std::min({bgR, bgG, bgB});
    const bool isPureBrightWhiteBg = (bgR >= 220 && bgG >= 220 && bgB >= 220 && (bgMax - bgMin) <= 20);
    if (isPureBrightWhiteBg) {
        std::vector<uint8_t> pocketVisited(static_cast<size_t>(w) * static_cast<size_t>(h), 0);
        const int minPocketArea = std::max(16, (w * h) / 2500);
        auto isNearPureWhite = [&](QRgb px) -> bool {
            if (qAlpha(px) < 200) return false;
            const int r = qRed(px);
            const int g = qGreen(px);
            const int b = qBlue(px);
            const int cmax = std::max({r, g, b});
            const int cmin = std::min({r, g, b});
            return r >= 228 && g >= 228 && b >= 228 && (cmax - cmin) <= 20 && colorDistSq(px) <= hardDistSq;
        };

        QQueue<QPoint> pq;
        std::vector<QPoint> component;
        for (int y = 1; y < h - 1; ++y) {
            for (int x = 1; x < w - 1; ++x) {
                const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
                if (visited[idx] || pocketVisited[idx]) continue;
                if (!isNearPureWhite(img.pixel(x, y))) continue;

                component.clear();
                pocketVisited[idx] = 1;
                pq.enqueue(QPoint(x, y));
                while (!pq.isEmpty()) {
                    const QPoint pt = pq.dequeue();
                    component.push_back(pt);
                    static const int kDx4[4] = {-1, 1, 0, 0};
                    static const int kDy4[4] = {0, 0, -1, 1};
                    for (int k = 0; k < 4; ++k) {
                        const int nx = pt.x() + kDx4[k];
                        const int ny = pt.y() + kDy4[k];
                        if (nx <= 0 || nx >= w - 1 || ny <= 0 || ny >= h - 1) continue;
                        const size_t nidx = static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx);
                        if (visited[nidx] || pocketVisited[nidx]) continue;
                        if (isNearPureWhite(img.pixel(nx, ny))) {
                            pocketVisited[nidx] = 1;
                            pq.enqueue(QPoint(nx, ny));
                        }
                    }
                }

                if (static_cast<int>(component.size()) >= minPocketArea) {
                    // Clear the enclosed white pocket and softly feather its 1px inner rim
                    for (const QPoint &pt : component) {
                        img.setPixel(pt, qRgba(0, 0, 0, 0));
                        visited[static_cast<size_t>(pt.y()) * static_cast<size_t>(w) + static_cast<size_t>(pt.x())] = 1;
                    }
                    for (const QPoint &pt : component) {
                        static const int kDx4[4] = {-1, 1, 0, 0};
                        static const int kDy4[4] = {0, 0, -1, 1};
                        for (int k = 0; k < 4; ++k) {
                            const int nx = pt.x() + kDx4[k];
                            const int ny = pt.y() + kDy4[k];
                            if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
                            const size_t nidx = static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx);
                            if (visited[nidx]) continue;
                            const QRgb npx = img.pixel(nx, ny);
                            const int nd2 = colorDistSq(npx);
                            if (nd2 <= softDistSq) {
                                const double ratio = static_cast<double>(std::max(0, nd2 - hardDistSq))
                                    / static_cast<double>(std::max(1, softDistSq - hardDistSq));
                                const double smooth = ratio * ratio * (3.0 - 2.0 * ratio);
                                const int newAlpha = std::clamp(static_cast<int>(smooth * 255.0), 0, 255);
                                img.setPixel(nx, ny, qRgba(qRed(npx), qGreen(npx), qBlue(npx), newAlpha));
                            }
                        }
                    }
                }
            }
        }
    }

    // 3) Connected-component pruning to eliminate detached stray speckles and thin floating halo arcs
    if (pruneDetachedHalos) {
        std::vector<int32_t> compId(static_cast<size_t>(w) * static_cast<size_t>(h), -1);
        struct CompStats {
            int area = 0;
            int minX = 0;
            int maxX = 0;
            int minY = 0;
            int maxY = 0;
        };
        std::vector<CompStats> comps;
        QQueue<QPoint> cq;
        int largestArea = 0;

        for (int y = 0; y < h; ++y) {
            const QRgb *row = reinterpret_cast<const QRgb *>(img.constScanLine(y));
            for (int x = 0; x < w; ++x) {
                const size_t startIdx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
                if (compId[startIdx] >= 0 || qAlpha(row[x]) < 40) {
                    continue;
                }
                const int32_t cid = static_cast<int32_t>(comps.size());
                CompStats st{0, x, x, y, y};
                compId[startIdx] = cid;
                cq.enqueue(QPoint(x, y));

                while (!cq.isEmpty()) {
                    const QPoint p = cq.dequeue();
                    ++st.area;
                    if (p.x() < st.minX) st.minX = p.x();
                    if (p.x() > st.maxX) st.maxX = p.x();
                    if (p.y() < st.minY) st.minY = p.y();
                    if (p.y() > st.maxY) st.maxY = p.y();

                    static const int kDx[8] = {-1, 0, 1, -1, 1, -1, 0, 1};
                    static const int kDy[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
                    for (int k = 0; k < 8; ++k) {
                        const int nx = p.x() + kDx[k];
                        const int ny = p.y() + kDy[k];
                        if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
                        const size_t nidx = static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx);
                        if (compId[nidx] >= 0) continue;
                        if (qAlpha(img.pixel(nx, ny)) >= 40) {
                            compId[nidx] = cid;
                            cq.enqueue(QPoint(nx, ny));
                        }
                    }
                }
                if (st.area > largestArea) {
                    largestArea = st.area;
                }
                comps.push_back(st);
            }
        }

        if (largestArea > 0 && comps.size() > 1) {
            std::vector<uint8_t> keepComp(comps.size(), 1);
            const int minKeepArea = std::max(24, static_cast<int>(largestArea * 0.04));
            const int thinCheckMaxArea = static_cast<int>(largestArea * 0.18);
            for (size_t i = 0; i < comps.size(); ++i) {
                const CompStats &st = comps[i];
                if (st.area == largestArea) {
                    keepComp[i] = 1;
                    continue;
                }
                const int bw = std::max(1, st.maxX - st.minX + 1);
                const int bh = std::max(1, st.maxY - st.minY + 1);
                const double fillRatio = static_cast<double>(st.area) / static_cast<double>(bw * bh);
                // Drop tiny disconnected islands or thin curved halo arcs (large bbox, sparse pixels)
                if (st.area < minKeepArea || (st.area < thinCheckMaxArea && fillRatio < 0.24)) {
                    keepComp[i] = 0;
                }
            }

            for (int y = 0; y < h; ++y) {
                QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
                for (int x = 0; x < w; ++x) {
                    const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
                    const int32_t cid = compId[idx];
                    if (cid >= 0 && !keepComp[static_cast<size_t>(cid)]) {
                        row[x] = qRgba(0, 0, 0, 0);
                    } else if (cid < 0 && qAlpha(row[x]) < 40) {
                        row[x] = qRgba(0, 0, 0, 0);
                    }
                }
            }
        }
    }

    // 4) 2-pass edge defringe + background color decontamination on semi-transparent edge pixels
    for (int pass = 0; pass < 2; ++pass) {
        const QImage snapshot = img.copy();
        for (int y = 1; y < h - 1; ++y) {
            QRgb *outRow = reinterpret_cast<QRgb *>(img.scanLine(y));
            for (int x = 1; x < w - 1; ++x) {
                const QRgb px = snapshot.pixel(x, y);
                const int a = qAlpha(px);
                if (a == 0 || a >= 245) continue;

                const bool touchesTransparent =
                    qAlpha(snapshot.pixel(x - 1, y)) < 32 || qAlpha(snapshot.pixel(x + 1, y)) < 32
                    || qAlpha(snapshot.pixel(x, y - 1)) < 32 || qAlpha(snapshot.pixel(x, y + 1)) < 32;
                if (!touchesTransparent) continue;

                int newA = a;
                if (colorDistSq(px) < softDistSq) {
                    newA = (a < 48) ? 0 : (a / 3);
                }

                // Decontaminate edge RGB toward nearby opaque foreground pixels to remove dark/light halo fringes
                int sumR = 0, sumG = 0, sumB = 0, count = 0;
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        if (dx == 0 && dy == 0) continue;
                        const QRgb n = snapshot.pixel(x + dx, y + dy);
                        if (qAlpha(n) >= 220) {
                            sumR += qRed(n);
                            sumG += qGreen(n);
                            sumB += qBlue(n);
                            ++count;
                        }
                    }
                }

                if (newA == 0) {
                    outRow[x] = qRgba(0, 0, 0, 0);
                } else if (count > 0) {
                    const int nr = (qRed(px) + (sumR / count) * 2) / 3;
                    const int ng = (qGreen(px) + (sumG / count) * 2) / 3;
                    const int nb = (qBlue(px) + (sumB / count) * 2) / 3;
                    outRow[x] = qRgba(nr, ng, nb, newA);
                } else {
                    outRow[x] = qRgba(qRed(px), qGreen(px), qBlue(px), newA);
                }
            }
        }
    }

    return img;
}

} // namespace

QImage SdCppBackend::applyMaskedOuterPreservation(const QImage &generated,
                                                  const QImage &initImage,
                                                  const QImage &maskImage,
                                                  bool fitGeneratedIntoMaskBounds,
                                                  int overlayScalePct)
{
    if (generated.isNull() || initImage.isNull() || maskImage.isNull()) {
        return generated;
    }

    const QSize targetSize = fitGeneratedIntoMaskBounds ? initImage.size() : generated.size();
    const QImage initScaled = (initImage.size() == targetSize)
        ? initImage.convertToFormat(QImage::Format_ARGB32)
        : initImage.scaled(targetSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                   .convertToFormat(QImage::Format_ARGB32);
    const QImage maskScaled = (maskImage.size() == targetSize)
        ? maskImage.convertToFormat(QImage::Format_Grayscale8)
        : maskImage.scaled(targetSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                   .convertToFormat(QImage::Format_Grayscale8);

    if (fitGeneratedIntoMaskBounds) {
        // Layer 1: Keep the locked base logo 100% untouched (preserve center circuit lines, glass orb, chrome rings, and outer alpha)
        QImage result = initScaled.copy();

        // Layer 2: Extract a clean transparent foreground icon (median bg + gradient flood-fill + halo/arc pruning + 2-pass defringe)
        QImage fgLayer = extractCleanForegroundAlpha(generated, 54, 112, true);

        // Auto-trim tightly around the non-transparent foreground icon
        int fgMinX = fgLayer.width(), fgMinY = fgLayer.height();
        int fgMaxX = -1, fgMaxY = -1;
        for (int y = 0; y < fgLayer.height(); ++y) {
            const QRgb *row = reinterpret_cast<const QRgb *>(fgLayer.constScanLine(y));
            for (int x = 0; x < fgLayer.width(); ++x) {
                if (qAlpha(row[x]) > 48) {
                    if (x < fgMinX) fgMinX = x;
                    if (x > fgMaxX) fgMaxX = x;
                    if (y < fgMinY) fgMinY = y;
                    if (y > fgMaxY) fgMaxY = y;
                }
            }
        }
        if (fgMaxX > fgMinX && fgMaxY > fgMinY) {
            const int pad = 2;
            const int rx = qMax(0, fgMinX - pad);
            const int ry = qMax(0, fgMinY - pad);
            const int rw = qMin(fgLayer.width() - rx, (fgMaxX - fgMinX + 1) + pad * 2);
            const int rh = qMin(fgLayer.height() - ry, (fgMaxY - fgMinY + 1) + pad * 2);
            fgLayer = fgLayer.copy(rx, ry, rw, rh);
        }

        // Layer 3: Scale foreground icon to user-selected overlayScalePct (default 64%, range 40..80%) and alpha-composite seamlessly over base logo
        const int clampedScalePct = qBound(40, overlayScalePct, 80);
        const int baseMinDim = qMin(targetSize.width(), targetSize.height());
        const int iconBox = qMax(32, static_cast<int>(baseMinDim * (clampedScalePct / 100.0)));
        const QImage fittedFg = fgLayer.scaled(iconBox, iconBox, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                                       .convertToFormat(QImage::Format_ARGB32_Premultiplied);
        const int drawX = (targetSize.width() - fittedFg.width()) / 2;
        const int drawY = (targetSize.height() - fittedFg.height()) / 2;

        // Subtle seated drop-shadow from foreground silhouette so the two layers fuse as a single 3D emblem
        QImage shadow(fittedFg.size(), QImage::Format_ARGB32_Premultiplied);
        shadow.fill(Qt::transparent);
        {
            QPainter sp(&shadow);
            sp.drawImage(0, 0, fittedFg);
            sp.setCompositionMode(QPainter::CompositionMode_SourceIn);
            sp.fillRect(shadow.rect(), QColor(2, 6, 22, 130));
        }

        QPainter comp(&result);
        comp.setRenderHint(QPainter::Antialiasing, true);
        comp.setRenderHint(QPainter::SmoothPixmapTransform, true);
        comp.setCompositionMode(QPainter::CompositionMode_SourceOver);
        const int shadowOffset = qMax(2, baseMinDim / 140);
        comp.drawImage(drawX, drawY + shadowOffset, shadow);
        comp.drawImage(drawX, drawY, fittedFg);
        comp.end();
        return result;
    }

    QImage genArgb = (generated.size() == targetSize)
        ? generated.convertToFormat(QImage::Format_ARGB32)
        : generated.scaled(targetSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                   .convertToFormat(QImage::Format_ARGB32);

    QImage result(targetSize, QImage::Format_ARGB32);
    const int w = targetSize.width();
    const int h = targetSize.height();

    for (int y = 0; y < h; ++y) {
        const QRgb *genRow = reinterpret_cast<const QRgb *>(genArgb.constScanLine(y));
        const QRgb *initRow = reinterpret_cast<const QRgb *>(initScaled.constScanLine(y));
        const uchar *maskRow = maskScaled.constScanLine(y);
        QRgb *outRow = reinterpret_cast<QRgb *>(result.scanLine(y));

        for (int x = 0; x < w; ++x) {
            const int m = static_cast<int>(maskRow[x]);
            if (m <= 2) {
                outRow[x] = initRow[x];
            } else if (m >= 253) {
                outRow[x] = genRow[x];
            } else {
                const double t = static_cast<double>(m) / 255.0;
                const double inv = 1.0 - t;
                const int r = qBound(0, static_cast<int>(qRed(initRow[x]) * inv + qRed(genRow[x]) * t + 0.5), 255);
                const int g = qBound(0, static_cast<int>(qGreen(initRow[x]) * inv + qGreen(genRow[x]) * t + 0.5), 255);
                const int b = qBound(0, static_cast<int>(qBlue(initRow[x]) * inv + qBlue(genRow[x]) * t + 0.5), 255);
                const int a = qBound(0, static_cast<int>(qAlpha(initRow[x]) * inv + qAlpha(genRow[x]) * t + 0.5), 255);
                outRow[x] = qRgba(r, g, b, a);
            }
        }
    }
    return result;
}

QString SdCppBackend::buildKontextReferencePrompt(const QString &clipPrompt,
                                                  const StyleProfile &profile,
                                                  bool isLogoIntent)
{
    const QString subject = clipPrompt.trimmed();
    if (isLogoIntent) {
        return QStringLiteral(
                   "Using the reference logo as the base emblem structure, preserve its outer silhouette, "
                   "symmetry, 3D metallic bevels, and sculptural proportions while transforming and integrating: %1. "
                   "Render as an ultra-refined luxury 3D app icon emblem with physically accurate brushed chrome "
                   "and tinted glass specular reflections, crisp chamfered depth, subtle internal ambient occlusion, "
                   "balanced studio key and rim lighting, isolated on a pure solid flat white background #FFFFFF, "
                   "zero floor shadow, zero grey vignette, purely graphical symbol with no text, no letters, "
                   "no words, no typography, no watermark.")
            .arg(subject);
    }
    if (profile.promptPrefix.trimmed().isEmpty()) {
        return QStringLiteral("Edit the reference image while preserving its core composition, lighting consistency, and subject identity: %1")
            .arg(subject);
    }
    return QStringLiteral("Edit the reference image while preserving its core composition, lighting consistency, and subject identity: %1. %2")
        .arg(subject, profile.promptPrefix.trimmed());
}

QString SdCppBackend::prepareReferenceImageForKontext(const QString &sourcePath,
                                                      const QString &outputDir)
{
    const QFileInfo srcInfo(sourcePath);
    if (!srcInfo.exists() || !srcInfo.isFile() || !srcInfo.isReadable()) {
        return sourcePath;
    }

    QImage src;
    if (!src.load(srcInfo.absoluteFilePath()) || src.isNull()) {
        return sourcePath;
    }

    // Check if the reference has transparent pixels or opaque content touching the outer border.
    const bool hasAlpha = src.hasAlphaChannel();
    bool hasAnyTransparency = false;
    bool touchesEdge = false;
    const QImage argb = src.convertToFormat(QImage::Format_ARGB32);
    const int w = argb.width();
    const int h = argb.height();

    if (hasAlpha) {
        for (int y = 0; y < h; ++y) {
            const QRgb *row = reinterpret_cast<const QRgb *>(argb.constScanLine(y));
            for (int x = 0; x < w; ++x) {
                const int a = qAlpha(row[x]);
                if (a < 250) {
                    hasAnyTransparency = true;
                }
                if (a > 32 && (x < 4 || x >= w - 4 || y < 4 || y >= h - 4)) {
                    touchesEdge = true;
                }
            }
        }
    }

    if (!hasAnyTransparency && !touchesEdge) {
        return sourcePath;
    }

    // Composite onto a pure solid white (#FFFFFF) studio canvas so FLUX.1 Kontext never sees
    // hidden black RGB values underneath transparent pixels, and ensure a clean white margin
    // around the emblem for crisp border-connected alpha extraction afterwards.
    QImage flattened(w, h, QImage::Format_RGB32);
    flattened.fill(Qt::white);

    QPainter painter(&flattened);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);

    if (touchesEdge) {
        const int padX = std::max(4, (w * 6) / 100);
        const int padY = std::max(4, (h * 6) / 100);
        const QRect targetRect(padX, padY, std::max(1, w - padX * 2), std::max(1, h - padY * 2));
        painter.drawImage(targetRect, argb);
    } else {
        painter.drawImage(0, 0, argb);
    }
    painter.end();

    const QString outPath = QDir(outputDir).filePath(QStringLiteral("zepica_kontext_ref_white.png"));
    if (flattened.save(outPath, "PNG")) {
        return outPath;
    }
    return sourcePath;
}

QImage SdCppBackend::applyBorderConnectedBgRemoval(const QImage &source)
{
    return extractCleanForegroundAlpha(source, 36, 72, true);
}

} // namespace zethropol::zepica
