#include "HttpWorkerBackend.h"
#include "SdCppBackend.h"
#include "ZepicaDesigner.h"
#include "ZepicaAsyncRunner.h"
#include "ZepicaBackendRegistry.h"
#include "ZepicaEngine.h"
#include "ZepicaModel.h"
#include "ZepicaModelManager.h"
#include "ZepicaResourcePlanner.h"

#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QMutex>
#include <QTimer>
#include <QtTest>

#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace zethropol::zepica;

namespace {

QString fakeBinPath()
{
    return QStringLiteral(FAKE_SDCPP_BIN_PATH);
}

int countOpenFds()
{
    return QDir(QStringLiteral("/proc/self/fd")).entryList(QDir::NoDotAndDotDot).size();
}

int countZombieChildren()
{
    const qint64 myPid = QCoreApplication::applicationPid();
    int zombies = 0;
    const QStringList pids = QDir(QStringLiteral("/proc")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &entry : pids) {
        bool ok = false;
        (void)entry.toLongLong(&ok);
        if (!ok) continue;
        QFile statFile(QStringLiteral("/proc/%1/stat").arg(entry));
        if (!statFile.open(QIODevice::ReadOnly)) continue;
        const QByteArray raw = statFile.readAll();
        const int closeParen = raw.lastIndexOf(')');
        if (closeParen < 0 || closeParen + 2 >= raw.size()) continue;
        const QList<QByteArray> fields = raw.mid(closeParen + 2).trimmed().split(' ');
        if (fields.size() >= 2) {
            const QByteArray state = fields.at(0);
            const qint64 ppid = fields.at(1).toLongLong();
            if (ppid == myPid && state == "Z") {
                zombies += 1;
            }
        }
    }
    return zombies;
}

struct ScopedEnv {
    QByteArray name;
    QByteArray oldVal;
    bool hadOld = false;

    ScopedEnv(const char *varName, const QByteArray &val)
        : name(varName)
        , hadOld(qEnvironmentVariableIsSet(varName))
    {
        if (hadOld) {
            oldVal = qgetenv(varName);
        }
        qputenv(varName, val);
    }

    ~ScopedEnv()
    {
        if (hadOld) {
            qputenv(name.constData(), oldVal);
        } else {
            qunsetenv(name.constData());
        }
    }
};

bool waitProbeAsync(SdCppBackend &backend, SdCppProbeSnapshot *outSnap = nullptr, int timeoutMs = 4000)
{
    QEventLoop loop;
    QTimer guard;
    guard.setSingleShot(true);
    bool done = false;
    SdCppProbeSnapshot captured;

    backend.refreshProbeAsync([&](const SdCppProbeSnapshot &snap) {
        captured = snap;
        done = true;
        loop.quit();
    }, &loop, timeoutMs);

    QObject::connect(&guard, &QTimer::timeout, &loop, &QEventLoop::quit);
    guard.start(timeoutMs + 250);
    loop.exec();
    if (outSnap) {
        *outSnap = captured;
    }
    return done;
}

void writeValidSafetensorsFile(const QString &path)
{
    const QByteArray jsonHdr = R"({"__metadata__":{"format":"pt"}})";
    const uint64_t len = static_cast<uint64_t>(jsonHdr.size());
    QByteArray buf(8, '\0');
    std::memcpy(buf.data(), &len, sizeof(len));
    buf.append(jsonHdr);
    buf.append("TENSOR_PAYLOAD");
    QFile f(path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(buf);
        f.close();
    }
}

void writeValidGgufFile(const QString &path)
{
    QByteArray buf("GGUF", 4);
    const uint32_t ver = 3;
    QByteArray verBytes(4, '\0');
    std::memcpy(verBytes.data(), &ver, sizeof(ver));
    buf.append(verBytes);
    buf.append("GGUF_DATA");
    QFile f(path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(buf);
        f.close();
    }
}

GenerationRequest makeReq()
{
    GenerationRequest req;
    req.prompt = QStringLiteral("Cel-shaded mecha pilot at sunset");
    req.width = 512;
    req.height = 512;
    req.steps = 12;
    req.cfgScale = 7.0;
    req.seed = 42;
    return req;
}

HardwareProfile makeHw()
{
    HardwareProfile hw;
    hw.memory.totalRamMb = 32768;
    hw.memory.availableRamMb = 24000;
    return hw;
}

ModelCatalogEntry createDummyModelFiles(const QTemporaryDir &modelsDir, bool verifiedLicense = true)
{
    const QString weightRel = QStringLiteral("dummy-sdxl.safetensors");
    const QString licRel = QStringLiteral("LICENSE.txt");

    writeValidSafetensorsFile(QDir(modelsDir.path()).filePath(weightRel));

    QFile lf(QDir(modelsDir.path()).filePath(licRel));
    if (lf.open(QIODevice::WriteOnly)) {
        lf.write("Apache-2.0 License Text");
        lf.close();
    }

    ModelCatalogEntry m;
    m.modelId = QStringLiteral("dummy-sdxl");
    m.displayName = QStringLiteral("Dummy SDXL");
    m.modelFamily = QStringLiteral("sdxl");
    m.expectedFiles = {weightRel};
    m.supportedTaskTypes = {QStringLiteral("txt2img")};
    m.minimumVramMb = 4096;
    m.minimumRamMb = 8192;
    m.licenseId = QStringLiteral("Apache-2.0");
    m.licenseFile = licRel;
    m.licenseVerificationStatus = verifiedLicense
        ? LicenseVerificationStatus::Verified
        : LicenseVerificationStatus::PendingReview;
    m.commercialUseStatus = CommercialUseStatus::Allowed;
    return m;
}


struct LifecycleTrace {
    QMutex mutex;
    QStringList events;
    bool ownerOnOwnThread = false;
    void add(const QString &e) { QMutexLocker l(&mutex); events << e; }
    int idx(const QString &e) { QMutexLocker l(&mutex); return events.indexOf(e); }
};

} // namespace

class SdCppBackendTest : public QObject {
    Q_OBJECT

private slots:
    void testDiagnosticsRedactionAndQuota()
    {
        const QByteArray raw("prompt=secret character api_key=ABC123 authorization: Bearer XYZ");
        const QByteArray safe = sanitizeDiagnosticBytes(raw, {QStringLiteral("secret character")});
        QVERIFY(!safe.contains("secret character"));
        QVERIFY(!safe.contains("ABC123"));
        QVERIFY(!safe.contains("XYZ"));
        const QStringList argv = sanitizeDiagnosticArgv({QStringLiteral("--prompt"), QStringLiteral("secret character"),
                                                         QStringLiteral("--api-key"), QStringLiteral("ABC123")});
        QVERIFY(!argv.contains(QStringLiteral("secret character")));
        QVERIFY(!argv.contains(QStringLiteral("ABC123")));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ZepicaStore store(dir.path());
        store.setDiagnosticQuotas(80, 2000);
        DiagnosticRecord record;
        record.taskId = QStringLiteral("diagnostic-test");
        record.stdoutBytes = QByteArray(1024, 'x');
        QVERIFY(store.saveDiagnosticAtomic(record));
        QFile saved(store.diagnosticPath(record.taskId));
        QVERIFY(saved.open(QIODevice::ReadOnly));
        const QJsonDocument json = QJsonDocument::fromJson(saved.readAll());
        QVERIFY(json.isObject());
        QVERIFY(json.object().value(QStringLiteral("truncated")).toBool());
        QVERIFY(store.deleteDiagnostic(record.taskId));
        QVERIFY(!QFile::exists(store.diagnosticPath(record.taskId)));
    }

    // GAP-SD1, TEST1 (4 help modes), & SD5-R1 (Unknown architecture compatibility when versionStatus=Unknown)
    void testProbeHelpFallbackModesAndStrictUnknownVersionArchitecture()
    {
        QTemporaryDir modelsDir;
        QVERIFY(modelsDir.isValid());
        const ModelCatalogEntry model = createDummyModelFiles(modelsDir, true);

        // Invalid explicit path: falls back to valid system runtime if present, otherwise Unavailable
        {
            const ExecutableIdentity sysRuntime = SdCppBackend::resolveCandidateExecutable(QString());
            SdCppBackend missing(modelsDir.path(), QStringLiteral("/nonexistent/sd-cli-missing"));
            QCOMPARE(missing.probe().state, CapabilityState::Unknown);
            SdCppProbeSnapshot snap;
            QVERIFY(waitProbeAsync(missing, &snap));
            if (sysRuntime.statValid) {
                QCOMPARE(snap.executable.source, ExecutableSource::PathDiscovery);
                QCOMPARE(snap.executable.canonicalPath, sysRuntime.canonicalPath);
                QCOMPARE(missing.probe().state, CapabilityState::Available);
            } else {
                QCOMPARE(missing.probe().state, CapabilityState::Unavailable);
            }
        }

        // TEST1 Mode 1: `--help` succeeds, `-h` fails -> Available
        {
            ScopedEnv mode("FAKE_SDCPP_MODE", "help_long_only");
            SdCppBackend b(modelsDir.path(), fakeBinPath());
            QVERIFY(waitProbeAsync(b));
            QCOMPARE(b.probe().state, CapabilityState::Available);
        }

        // TEST1 Mode 2: `--help` fails, `-h` succeeds -> fallback to `-h` succeeds -> Available!
        {
            ScopedEnv mode("FAKE_SDCPP_MODE", "help_short_only");
            SdCppBackend b(modelsDir.path(), fakeBinPath());
            QVERIFY(waitProbeAsync(b));
            QCOMPARE(b.probe().state, CapabilityState::Available);
        }

        // TEST1 Mode 3: Both `--help` and `-h` fail -> Unavailable
        {
            ScopedEnv mode("FAKE_SDCPP_MODE", "help_both_fail");
            SdCppBackend b(modelsDir.path(), fakeBinPath());
            QVERIFY(waitProbeAsync(b));
            QCOMPARE(b.probe().state, CapabilityState::Unavailable);
        }

        // TEST1 Mode 4: `--help` exits 0 with incomplete options (even though `-h` has full options) ->
        // authoritative `--help` signature check rejects incomplete contract -> Unavailable
        {
            ScopedEnv mode("FAKE_SDCPP_MODE", "help_divergent_incomplete");
            SdCppBackend b(modelsDir.path(), fakeBinPath());
            QVERIFY(waitProbeAsync(b));
            QCOMPARE(b.probe().state, CapabilityState::Unavailable);
        }

        // SD5-R1: `--version` unsupported -> versionStatus=Unknown ->
        // evaluateArchitectureCompatibility() MUST return Unknown (NEVER Compatible!);
        // strict mode MUST block inference, non-strict allows experimental execution while reporting Unknown.
        {
            ScopedEnv mode("FAKE_SDCPP_MODE", "version_unsupported");
            auto nonStrictBackend = std::make_shared<SdCppBackend>(modelsDir.path(), fakeBinPath(), false);
            nonStrictBackend->setModelCatalog({model});
            SdCppProbeSnapshot snap;
            QVERIFY(waitProbeAsync(*nonStrictBackend, &snap));
            QCOMPARE(snap.state, CapabilityState::Available);
            QCOMPARE(snap.versionStatus, SdCppVersionStatus::Unknown);

            QString archDetail;
            QCOMPARE(nonStrictBackend->evaluateArchitectureCompatibility(model, snap, &archDetail),
                     ModelArchitectureCompatibility::Unknown);
            QVERIFY(archDetail.contains(QStringLiteral("Unknown")));

            const BackendDeviceDescriptor gpuDev = nonStrictBackend->discoverDevices().first();
            // Non-strict allows planning
            QString compatReason;
            QVERIFY(nonStrictBackend->validateModelCompatibility(model, makeReq(), gpuDev, &compatReason));

            // Strict mode MUST reject when architecture/version compatibility is Unknown!
            GenerationRequest strictReq = makeReq();
            strictReq.strictMode = true;
            QVERIFY(!nonStrictBackend->validateModelCompatibility(model, strictReq, gpuDev, &compatReason));
            QVERIFY(compatReason.contains(QStringLiteral("Strict mode")));
            QVERIFY(compatReason.contains(QStringLiteral("Unknown")));

            // Unsupported modelFamily (e.g. "qwen-image-20b") rejected even when version IS Verified!
            ModelCatalogEntry unsupportedArch = model;
            unsupportedArch.modelFamily = QStringLiteral("qwen-image-20b");
            SdCppProbeSnapshot verSnap = snap;
            verSnap.versionStatus = SdCppVersionStatus::Verified;
            verSnap.version = QStringLiteral("0.2.4");
            QCOMPARE(nonStrictBackend->evaluateArchitectureCompatibility(unsupportedArch, verSnap),
                     ModelArchitectureCompatibility::Unsupported);
        }
    }

    // GAP-SD2 & GAP-SD3: Upstream `name<TAB>description`, `--backend` (not `--device`), no prose false positives
    void testUpstreamDeviceListBackendArgAndNoHelpProseFalsePositives()
    {
        QTemporaryDir modelsDir;
        QVERIFY(modelsDir.isValid());
        const ModelCatalogEntry model = createDummyModelFiles(modelsDir, true);

        {
            ScopedEnv mode("FAKE_SDCPP_MODE", "cpu_only");
            auto cpuBackend = std::make_shared<SdCppBackend>(modelsDir.path(), fakeBinPath(), true);
            cpuBackend->setModelCatalog({model});
            SdCppProbeSnapshot snap;
            QVERIFY(waitProbeAsync(*cpuBackend, &snap));
            QCOMPARE(snap.runtimeComputeBackends, QStringList{QStringLiteral("cpu")});
            QVERIFY(!cpuBackend->capabilities().supportsGpu);
            QVERIFY(cpuBackend->capabilities().supportsCpu);

            ZepicaBackendRegistry reg;
            reg.registerBackend(cpuBackend);
            QVERIFY(!ZepicaResourcePlanner::buildExecutionPlan(
                         makeReq(), model, reg, makeHw(), QStringLiteral("sdcpp"), {}, false).isValid());
            const GenerationExecutionPlan cpuPlan = ZepicaResourcePlanner::buildExecutionPlan(
                makeReq(), model, reg, makeHw(), QStringLiteral("sdcpp"), {}, true);
            QVERIFY2(cpuPlan.isValid(), qPrintable(cpuPlan.errorMessage()));
            QVERIFY(cpuPlan.device().isCpuDevice);
            QCOMPARE(cpuPlan.device().deviceIdentitySource, DeviceIdentitySource::Unknown);
        }

        {
            const QString argsLog = QDir(modelsDir.path()).filePath(QStringLiteral("args.log"));
            ScopedEnv mode("FAKE_SDCPP_MODE", "multi_gpu");
            ScopedEnv logEnv("FAKE_SDCPP_ARGS_LOG", argsLog.toUtf8());

            auto multiBackend = std::make_shared<SdCppBackend>(modelsDir.path(), fakeBinPath(), true);
            multiBackend->setModelCatalog({model});
            QVERIFY(waitProbeAsync(*multiBackend));

            ZepicaBackendRegistry reg;
            reg.registerBackend(multiBackend);
            PersistentDevicePreference pref;
            pref.stableDeviceId = QStringLiteral("pci:0000:03:00.0");
            pref.identitySource = DeviceIdentitySource::PciBdf;

            const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
                makeReq(), model, reg, makeHw(), QStringLiteral("sdcpp"), pref, false);
            QVERIFY2(plan.isValid(), qPrintable(plan.errorMessage()));

            std::atomic_bool cancel{false};
            const BackendExecutionResult res = multiBackend->executePlan(plan, makeReq(), cancel, nullptr);
            QVERIFY2(res.success, qPrintable(res.errorMessage));

            QFile lf(argsLog);
            QVERIFY(lf.open(QIODevice::ReadOnly));
            const QStringList loggedArgs = QString::fromUtf8(lf.readAll()).split(QLatin1Char('\n'));
            const int backendFlagIdx = loggedArgs.indexOf(QStringLiteral("--backend"));
            QVERIFY(backendFlagIdx >= 0 && backendFlagIdx + 1 < loggedArgs.size());
            QCOMPARE(loggedArgs.at(backendFlagIdx + 1), QStringLiteral("vulkan1"));
            QVERIFY(!loggedArgs.contains(QStringLiteral("--device")));
        }
    }

    // SD4-R1: Same-inode same-size in-place modification, timestamp spoof, symlink swap, and permission removal
    void testExecutableToctouInPlaceSameSizeAndSymlinkSwap()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const ModelCatalogEntry model = createDummyModelFiles(tempDir, true);

        const QString copiedBin = QDir(tempDir.path()).filePath(QStringLiteral("sd-cli-inplace"));
        QVERIFY(QFile::copy(fakeBinPath(), copiedBin));
        QFile(copiedBin).setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);

        ScopedEnv mode("FAKE_SDCPP_MODE", "no_progress");
        auto backend = std::make_shared<SdCppBackend>(tempDir.path(), copiedBin, true);
        backend->setModelCatalog({model});
        SdCppProbeSnapshot snap;
        QVERIFY(waitProbeAsync(*backend, &snap));
        QVERIFY(snap.executable.statValid);
        QVERIFY(!snap.executable.sha256Hex.isEmpty());
        const uint64_t origInode = snap.executable.inode;
        const qint64 origSize = snap.executable.fileSize;

        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);
        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), model, reg, makeHw(), QStringLiteral("sdcpp"));
        QVERIFY(plan.isValid());

        // 1) In-place modification keeping EXACT SAME INODE and EXACT SAME FILE SIZE (and even restoring mtime!)
        {
            const QByteArray nativePath = QFile::encodeName(copiedBin);
            const int fd = ::open(nativePath.constData(), O_RDWR);
            QVERIFY(fd >= 0);
            unsigned char byte = 0;
            QCOMPARE(::pread(fd, &byte, 1, origSize - 1), static_cast<ssize_t>(1));
            byte ^= 0xFF;
            QCOMPARE(::pwrite(fd, &byte, 1, origSize - 1), static_cast<ssize_t>(1));
            // Attempt to spoof mtime back to original probe mtime
            struct timespec ts[2];
            ts[0].tv_sec = UTIME_OMIT;
            ts[0].tv_nsec = UTIME_OMIT;
            ts[1].tv_sec = static_cast<time_t>(snap.executable.mtimeSec);
            ts[1].tv_nsec = static_cast<long>(snap.executable.mtimeNsec);
            (void)::futimens(fd, ts);
            ::close(fd);

            struct stat afterSt{};
            QCOMPARE(::stat(nativePath.constData(), &afterSt), 0);
            QCOMPARE(static_cast<uint64_t>(afterSt.st_ino), origInode);
            QCOMPARE(static_cast<qint64>(afterSt.st_size), origSize);
        }

        // ctime + SHA-256 verification MUST catch same-inode same-size in-place tamper!
        std::atomic_bool cancel{false};
        const BackendExecutionResult tamperRes = backend->executePlan(plan, makeReq(), cancel, nullptr);
        QVERIFY(!tamperRes.success);
        QVERIFY(tamperRes.errorMessage.contains(QStringLiteral("TOCTOU")));

        // 2) Symlink target retargeted between probe and execute -> rejected
        const QString target1 = QDir(tempDir.path()).filePath(QStringLiteral("sd-target-1"));
        const QString target2 = QDir(tempDir.path()).filePath(QStringLiteral("sd-target-2"));
        const QString linkPath = QDir(tempDir.path()).filePath(QStringLiteral("sd-symlink"));
        QVERIFY(QFile::copy(fakeBinPath(), target1));
        QVERIFY(QFile::copy(fakeBinPath(), target2));
        QFile(target1).setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QFile(target2).setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QVERIFY(QFile::link(target1, linkPath));

        auto symBackend = std::make_shared<SdCppBackend>(tempDir.path(), linkPath, true);
        symBackend->setModelCatalog({model});
        QVERIFY(waitProbeAsync(*symBackend));
        ZepicaBackendRegistry symReg;
        symReg.registerBackend(symBackend);
        const GenerationExecutionPlan symPlan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), model, symReg, makeHw(), QStringLiteral("sdcpp"));
        QVERIFY(symPlan.isValid());

        QVERIFY(QFile::remove(linkPath));
        QVERIFY(QFile::link(target2, linkPath));
        const BackendExecutionResult symRes = symBackend->executePlan(symPlan, makeReq(), cancel, nullptr);
        QVERIFY(!symRes.success);
        QVERIFY(symRes.errorMessage.contains(QStringLiteral("TOCTOU")));
    }

    // GAP-SD5: Component licenseFile strict check + real GGUF/Safetensors/.ckpt headers
    void testComponentLicenseFileStrictCheckAndRealFileHeaders()
    {
        QTemporaryDir modelsDir;
        QVERIFY(modelsDir.isValid());
        ScopedEnv mode("FAKE_SDCPP_MODE", "with_progress");

        auto backend = std::make_shared<SdCppBackend>(modelsDir.path(), fakeBinPath(), true);
        QVERIFY(waitProbeAsync(*backend));
        const BackendDeviceDescriptor gpuDev = backend->discoverDevices().first();

        const QString goodGguf = QDir(modelsDir.path()).filePath(QStringLiteral("good.gguf"));
        writeValidGgufFile(goodGguf);
        QVERIFY(SdCppBackend::validateModelFileHeader(goodGguf, QStringLiteral("gguf")));

        const QString badGguf = QDir(modelsDir.path()).filePath(QStringLiteral("bad.gguf"));
        QFile bg(badGguf);
        QVERIFY(bg.open(QIODevice::WriteOnly));
        bg.write("NOT_A_GGUF_FILE");
        bg.close();
        QString reason;
        QVERIFY(!SdCppBackend::validateModelFileHeader(badGguf, QStringLiteral("gguf"), &reason));
        QVERIFY(reason.contains(QStringLiteral("FormatMismatch")));

        ModelCatalogEntry compModel = createDummyModelFiles(modelsDir, true);
        const QString vaeRel = QStringLiteral("vae.safetensors");
        writeValidSafetensorsFile(QDir(modelsDir.path()).filePath(vaeRel));

        ModelComponentRecord ckpt;
        ckpt.componentId = QStringLiteral("base");
        ckpt.role = QStringLiteral("checkpoint");
        ckpt.relativePath = QStringLiteral("dummy-sdxl.safetensors");
        ckpt.required = true;
        ckpt.licenseVerificationStatus = LicenseVerificationStatus::Verified;
        ckpt.licenseFile = QStringLiteral("LICENSE.txt");

        ModelComponentRecord vae;
        vae.componentId = QStringLiteral("vae");
        vae.role = QStringLiteral("vae");
        vae.relativePath = vaeRel;
        vae.required = true;
        vae.licenseVerificationStatus = LicenseVerificationStatus::Verified;
        vae.licenseFile = QStringLiteral("MISSING_VAE_LICENSE.txt");

        compModel.components = {ckpt, vae};
        QVERIFY(!backend->validateModelCompatibility(compModel, makeReq(), gpuDev, &reason));
        QVERIFY(reason.contains(QStringLiteral("Strict mode")));

        QFile vlic(QDir(modelsDir.path()).filePath(QStringLiteral("MISSING_VAE_LICENSE.txt")));
        QVERIFY(vlic.open(QIODevice::WriteOnly));
        vlic.write("MIT License");
        vlic.close();
        QVERIFY2(backend->validateModelCompatibility(compModel, makeReq(), gpuDev, &reason), qPrintable(reason));
    }

    // GAP-SD7 & Store persistence
    void testAnsiProgressParsingStorePersistenceAndErrorPaths()
    {
        int lastPct = 0;
        QCOMPARE(SdCppBackend::parseProgressPercent(QStringLiteral("[INFO] loading shard 1/2\n"), lastPct), -1);
        QCOMPARE(SdCppBackend::parseProgressPercent(QStringLiteral("[DEBUG] prepare step 1/2 done\n"), lastPct), -1);
        QCOMPARE(SdCppBackend::parseProgressPercent(QStringLiteral("\x1b[32m|====| 5/20 - 1.2s/it\x1b[0m\n"), lastPct), 25);
        QCOMPARE(SdCppBackend::parseProgressPercent(QStringLiteral("|====| 2/20 - 1.2s/it\n"), lastPct), -1);
        QCOMPARE(SdCppBackend::parseProgressPercent(QStringLiteral("|====| 20/20 - 1.2s/it\n"), lastPct), 100);

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const ModelCatalogEntry model = createDummyModelFiles(tempDir, true);

        ZepicaEngine engine(tempDir.path());
        engine.registerSdCppBackend(tempDir.path(), fakeBinPath(), true, {model});
        auto backend = std::dynamic_pointer_cast<SdCppBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("sdcpp")));
        QVERIFY(backend != nullptr);

        ScopedEnv mode("FAKE_SDCPP_MODE", "with_progress");
        ScopedEnv sleepEnv("FAKE_SDCPP_SLEEP_MS", "45");
        QVERIFY(waitProbeAsync(*backend));

        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), model, engine.backendRegistry(), makeHw(), QStringLiteral("sdcpp"));
        QVERIFY(plan.isValid());

        ZepicaTaskResult res;
        QVERIFY(engine.asyncRunner().waitForTask(
            engine.asyncRunner().submitTask(plan, makeReq(), 5000), res, 5000));
        QCOMPARE(res.finalState, ZepicaTaskState::Succeeded);

        GenerationRecord rec;
        QString storeErr;
        QVERIFY2(engine.persistCompletedTaskResult(makeReq(), plan, res, rec, &storeErr), qPrintable(storeErr));
        QVERIFY(QFile::exists(rec.imagePath));
        QVERIFY(!rec.sha256.isEmpty());
        QVERIFY(!rec.isLocalPreview);
    }

    // SD6-R1: Quarantined process state machine, physical device & worker slot occupancy,
    // multiple concurrent quarantined processes, Engine destruction survival, and 0 zombie / 0 FD leak reaping!
    // (Note: Real kernel I/O D-state cannot be created in user space and remains UNVERIFIED;
    //  `setSuppressSigkillForTesting(true)` + deterministic gate file exercises the exact supervisor code path.)
    void testQuarantinedProcessHoldsPhysicalSlotReapsWithoutZombiesAndSurvivesEngineDestruction()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const ModelCatalogEntry model = createDummyModelFiles(tempDir, true);
        auto &sup = ZepicaProcessSupervisor::instance();
        const int cleanedBefore = sup.cleanedUpProcessCount();
        const int fdsBefore = countOpenFds();

        const QString holdFile1 = QDir(tempDir.path()).filePath(QStringLiteral("hold1.gate"));
        const QString readyFile1 = QDir(tempDir.path()).filePath(QStringLiteral("ready1.gate"));
        {
            QFile hf(holdFile1);
            QVERIFY(hf.open(QIODevice::WriteOnly));
            hf.write("hold");
        }

        ScopedEnv mode("FAKE_SDCPP_MODE", "multi_gpu");
        auto backend = std::make_shared<SdCppBackend>(tempDir.path(), fakeBinPath(), true, 60, 80);
        backend->setQuarantineTimeoutMs(1000);
        backend->setModelCatalog({model});
        backend->setSuppressSigkillForTesting(true);
        QVERIFY(waitProbeAsync(*backend));

        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);

        PersistentDevicePreference gpu1Pref{QStringLiteral("pci:0000:03:00.0"), DeviceIdentitySource::PciBdf};
        const GenerationExecutionPlan planGpu1 = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), model, reg, makeHw(), QStringLiteral("sdcpp"), gpu1Pref, false);
        QVERIFY(planGpu1.isValid());

        ZepicaAsyncRunner runner(&reg);
        runner.setMaxConcurrentTasks(1);

        ScopedEnv holdEnv("FAKE_SDCPP_HOLD_FILE", holdFile1.toUtf8());
        ScopedEnv readyEnv("FAKE_SDCPP_READY_FILE", readyFile1.toUtf8());

        // Submit t1 with 50ms timeout; t2 queued behind t1
        const QString t1 = runner.submitTask(planGpu1, makeReq(), 50);
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(readyFile1), 2000);

        // 1) timeout requests cancellation (logical task still Cancelling until quarantine handoff)
        ZepicaTaskResult r1;

        // 2) Past terminateGraceMs(60) + killWaitMs(80) -> process enters Quarantined.
        QTRY_COMPARE_WITH_TIMEOUT(sup.quarantinedProcessCount(), 1, 2000);
        QCOMPARE(sup.activePhysicalProcessCount(), 1);
        QVERIFY(sup.isDeviceOccupied(QStringLiteral("vulkan1")));

        // Phase 2: worker thread is released WITHOUT waiting for the physical process; logical task is
        // terminal while the supervisor still holds the process, QThread and device reservation.
        QVERIFY(runner.waitForTask(t1, r1, 4000));
        QCOMPARE(r1.finalState, ZepicaTaskState::TimedOut);
        QCOMPARE(r1.diagnostics.terminalReason, QStringLiteral("quarantined")); // not cleaned-up yet
        QCOMPARE(runner.runningWorkerCount(), 0);
        QCOMPARE(sup.quarantinedProcessCount(), 1);
        QCOMPARE(sup.activePhysicalProcessCount(), 1);
        QVERIFY(sup.isDeviceOccupied(QStringLiteral("vulkan1")));
        const GenerationExecutionPlan blockedPlan = ZepicaResourcePlanner::buildExecutionPlan(
            makeReq(), model, reg, makeHw(), QStringLiteral("sdcpp"), gpu1Pref, false);
        QVERIFY(!blockedPlan.isValid());

        // 3) Release hold -> physical exit -> supervisor cleanup releases the reservation -> new task runs.
        QVERIFY(QFile::remove(holdFile1));
        QTRY_COMPARE_WITH_TIMEOUT(sup.activePhysicalProcessCount(), 0, 4000);
        QVERIFY(!sup.isDeviceOccupied(QStringLiteral("vulkan1")));
        qunsetenv("FAKE_SDCPP_HOLD_FILE");
        const QString t2 = runner.submitTask(planGpu1, makeReq(), 5000);
        ZepicaTaskResult r2;
        QVERIFY(runner.waitForTask(t2, r2, 3000));
        QCOMPARE(r2.finalState, ZepicaTaskState::Succeeded);

        QCOMPARE(sup.quarantinedProcessCount(), 0);
        QCOMPARE(sup.activePhysicalProcessCount(), 0);
        QVERIFY(!sup.isDeviceOccupied(QStringLiteral("vulkan1")));
        QVERIFY(sup.cleanedUpProcessCount() >= cleanedBefore + 2);
        QCOMPARE(countZombieChildren(), 0);

        // 4) Multiple concurrent quarantined processes + ZepicaEngine destruction survival
        const QString holdFileMulti = QDir(tempDir.path()).filePath(QStringLiteral("hold_multi.gate"));
        {
            QFile hf(holdFileMulti);
            QVERIFY(hf.open(QIODevice::WriteOnly));
            hf.write("hold");
        }
        ScopedEnv holdMultiEnv("FAKE_SDCPP_HOLD_FILE", holdFileMulti.toUtf8());
        qunsetenv("FAKE_SDCPP_READY_FILE");

        {
            QTemporaryDir engDir;
            QVERIFY(engDir.isValid());
            auto eng = std::make_unique<ZepicaEngine>(engDir.path());
            auto multiB = std::make_shared<SdCppBackend>(tempDir.path(), fakeBinPath(), true, 50, 60);
            multiB->setQuarantineTimeoutMs(1000);
            multiB->setModelCatalog({model});
            multiB->setSuppressSigkillForTesting(true);
            QVERIFY(waitProbeAsync(*multiB));
            eng->backendRegistry().registerBackend(multiB);
            eng->asyncRunner().setMaxConcurrentTasks(2);

            PersistentDevicePreference gpu0Pref{QStringLiteral("pci:0000:01:00.0"), DeviceIdentitySource::PciBdf};
            ModelCatalogEntry smallModel = model;
            smallModel.minimumVramMb = 2048;
            multiB->setModelCatalog({smallModel});

            const GenerationExecutionPlan p0 = ZepicaResourcePlanner::buildExecutionPlan(
                makeReq(), smallModel, eng->backendRegistry(), makeHw(), QStringLiteral("sdcpp"), gpu0Pref, false);
            const GenerationExecutionPlan p1 = ZepicaResourcePlanner::buildExecutionPlan(
                makeReq(), smallModel, eng->backendRegistry(), makeHw(), QStringLiteral("sdcpp"), gpu1Pref, false);
            QVERIFY(p0.isValid() && p1.isValid());

            eng->asyncRunner().submitTask(p0, makeReq(), 40);
            eng->asyncRunner().submitTask(p1, makeReq(), 40);

            QTRY_COMPARE_WITH_TIMEOUT(sup.quarantinedProcessCount(), 2, 2000);
            QVERIFY(sup.isDeviceOccupied(QStringLiteral("vulkan0")));
            QVERIFY(sup.isDeviceOccupied(QStringLiteral("vulkan1")));

            // Destroy Engine while 2 quarantined processes are still alive -> bounded shutdown, no UAF!
            eng->asyncRunner().shutdown(40);
            eng.reset();
            QCOMPARE(sup.quarantinedProcessCount(), 2);
        }

        // Release both quarantined processes -> supervisor & worker reaper clean everything up, 0 zombies!
        QVERIFY(QFile::remove(holdFileMulti));
        QTRY_COMPARE_WITH_TIMEOUT(sup.activePhysicalProcessCount(), 0, 3000);
        QCOMPARE(sup.quarantinedProcessCount(), 0);
        QTRY_COMPARE_WITH_TIMEOUT(ZepicaWorkerReaper::instance().pendingCount(), 0, 3000);
        QCoreApplication::processEvents();
        QCOMPARE(countZombieChildren(), 0);
        // Open FD count must not leak unboundedly (allow +/- 4 for Qt internal thread-pool/logging FDs)
        QVERIFY2(countOpenFds() <= fdsBefore + 4,
                 qPrintable(QStringLiteral("FDs before=%1 after=%2").arg(fdsBefore).arg(countOpenFds())));

        // SD6-R1 regression: Idempotent supervisor cleanup (duplicate cleanup MUST NOT double-count)
        const int cleanedSnap = sup.cleanedUpProcessCount();
        const uint64_t syntheticId = sup.registerSpawnedProcess(0, QStringLiteral("vulkan0"));
        QVERIFY(sup.isDeviceOccupied(QStringLiteral("vulkan0")));
        sup.updateProcessState(syntheticId, ProcessLifecycleState::Reaped);
        sup.markReapedAndCleanedUp(syntheticId);
        sup.markReapedAndCleanedUp(syntheticId); // Duplicate call is a strict no-op
        QCOMPARE(sup.cleanedUpProcessCount(), cleanedSnap + 1);
        QVERIFY(!sup.isDeviceOccupied(QStringLiteral("vulkan0")));
    }

    void testIllustriousCatalogEntryAndVerification()
    {
        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());

        ZepicaModelManager mgr(tmpDir.path());
        const ModelCatalogEntry *ill = mgr.findModel(QStringLiteral("illustrious-xl-v2.0"));
        QVERIFY(ill != nullptr);

        // 1. Verified upstream catalog fields
        QCOMPARE(ill->modelId, QStringLiteral("illustrious-xl-v2.0"));
        QCOMPARE(ill->modelVersion, QStringLiteral("2.0"));
        QCOMPARE(ill->modelFamily, QStringLiteral("sdxl"));
        QCOMPARE(ill->source, QStringLiteral("https://huggingface.co/OnomaAIResearch/Illustrious-XL-v2.0/tree/8ce9ab63eed64345faf3817ab6bb02def9f8dbfd"));
        QCOMPARE(ill->expectedFiles, QStringList{QStringLiteral("Illustrious-XL-v2.0.safetensors")});
        QCOMPARE(ill->expectedSizeBytes, 6938040674LL);
        QCOMPARE(ill->sha256, QStringLiteral("c2a1a3eaa13d4c107dc7e00c3fe830cab427aa026362740ea094745b3422a331"));
        QCOMPARE(ill->licenseId, QStringLiteral("creativeml-openrail-m"));
        QCOMPARE(ill->licenseUrl, QStringLiteral("https://huggingface.co/spaces/CompVis/stable-diffusion-license"));
        QVERIFY(ill->licenseUrl != ill->source);
        QCOMPARE(ill->licenseVerificationStatus, LicenseVerificationStatus::PendingReview);
        QCOMPARE(ill->commercialUseStatus, CommercialUseStatus::AllowedWithRestrictions);
        QCOMPARE(ill->licenseFile, QStringLiteral("creativeml-openrail-m-license.txt"));
        QCOMPARE(ill->licenseSha256, QStringLiteral("be351ebe7ac01bcdbb018639aadcfd38f136b7dc3f2a3d4d3a24db51d1b210ef"));
        QCOMPARE(ill->minimumRamMb, 12288);
        QCOMPARE(ill->minimumVramMb, 6144);
        QCOMPARE(ill->supportedTaskTypes, QStringList{QStringLiteral("txt2img")});

        // 2. Backend ID alignment
        SdCppBackend backend(tmpDir.path(), fakeBinPath(), false);
        QVERIFY(ill->backendRequirements.contains(backend.backendId()));

        // 3. Unverified license must NOT be commercially eligible or Ready; JSON must report "unknown"
        QCOMPARE(ZepicaModelManager::effectiveCommercialUseStatus(*ill), CommercialUseStatus::Unknown);
        QCOMPARE(ZepicaModelManager::entryToJson(*ill).value(QStringLiteral("commercialUseStatus")).toString(),
                 QStringLiteral("unknown"));
        QVERIFY(!ZepicaModelManager::isEligibleForCommercialUse(*ill, tmpDir.path()));

        // 4. Case-sensitive filename check (lowercase file must NOT match Illustrious-XL-v2.0.safetensors)
        {
            QFile lowerFile(tmpDir.filePath(QStringLiteral("illustrious-xl-v2.0.safetensors")));
            QVERIFY(lowerFile.open(QIODevice::WriteOnly));
            lowerFile.write("wrong-case-file");
            lowerFile.close();
        }
        QCOMPARE(mgr.verifyModel(QStringLiteral("illustrious-xl-v2.0")), ModelInstallationStatus::NotInstalled);

        // 5. Exact filename with wrong size -> SizeMismatch
        const QString exactPath = tmpDir.filePath(QStringLiteral("Illustrious-XL-v2.0.safetensors"));
        writeValidSafetensorsFile(exactPath);
        QCOMPARE(mgr.verifyModel(QStringLiteral("illustrious-xl-v2.0")), ModelInstallationStatus::SizeMismatch);

        // 6. Exact size + SHA-256 verification and missing license file -> LicenseUnverified (never Ready)
        qint64 actualSize = 0;
        const QString actualSha = ZepicaModelManager::computeFileSha256(exactPath, &actualSize);
        QVERIFY(actualSize > 0);
        QCOMPARE(actualSha.size(), 64);

        ModelCatalogEntry fixture = *ill;
        fixture.expectedSizeBytes = actualSize;
        fixture.sha256 = QStringLiteral("0000000000000000000000000000000000000000000000000000000000000000");
        mgr.registerModel(fixture);
        QCOMPARE(mgr.verifyModel(QStringLiteral("illustrious-xl-v2.0")), ModelInstallationStatus::HashMismatch);

        fixture.sha256 = actualSha;
        mgr.registerModel(fixture);
        // Even with exact size + exact SHA-256, PendingReview / empty licenseFile must NOT be Ready
        QCOMPARE(mgr.verifyModel(QStringLiteral("illustrious-xl-v2.0")), ModelInstallationStatus::LicenseUnverified);

        // Even if status were flipped to Verified without a licenseFile, it must still be LicenseUnverified
        fixture.licenseVerificationStatus = LicenseVerificationStatus::Verified;
        fixture.licenseFile.clear();
        mgr.registerModel(fixture);
        QCOMPARE(mgr.verifyModel(QStringLiteral("illustrious-xl-v2.0")), ModelInstallationStatus::LicenseUnverified);

        // 7. When verified with a local license file, AllowedWithRestrictions is preserved in JSON/effective status
        const QString licFixturePath = tmpDir.filePath(QStringLiteral("RAIL-M-fixture.txt"));
        {
            QFile lf(licFixturePath);
            QVERIFY(lf.open(QIODevice::WriteOnly));
            lf.write("CreativeML Open RAIL-M fixture text");
            lf.close();
        }
        fixture.licenseFile = QStringLiteral("RAIL-M-fixture.txt");
        fixture.licenseSha256.clear();
        mgr.registerModel(fixture);
        QCOMPARE(mgr.verifyModel(QStringLiteral("illustrious-xl-v2.0")), ModelInstallationStatus::Ready);
        QCOMPARE(ZepicaModelManager::effectiveCommercialUseStatus(fixture), CommercialUseStatus::AllowedWithRestrictions);
        QCOMPARE(ZepicaModelManager::entryToJson(fixture).value(QStringLiteral("commercialUseStatus")).toString(),
                 QStringLiteral("allowed_with_restrictions"));
        QVERIFY(ZepicaModelManager::isEligibleForCommercialUse(fixture, tmpDir.path()));

        // Restricted status remains ineligible for commercial use even when Verified
        fixture.commercialUseStatus = CommercialUseStatus::Restricted;
        QCOMPARE(ZepicaModelManager::effectiveCommercialUseStatus(fixture), CommercialUseStatus::Restricted);
        QVERIFY(!ZepicaModelManager::isEligibleForCommercialUse(fixture, tmpDir.path()));
    }

    void testResourcePlanner4GbGpuOffloadAndCpuFallback()
    {
        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());

        const QString modelPath = tmpDir.filePath(QStringLiteral("Illustrious-XL-v2.0.safetensors"));
        writeValidSafetensorsFile(modelPath);

        ZepicaModelManager mgr(tmpDir.path());
        const ModelCatalogEntry *illPtr = mgr.findModel(QStringLiteral("illustrious-xl-v2.0"));
        QVERIFY(illPtr != nullptr);
        ModelCatalogEntry model = *illPtr;

        // 4 GB VRAM GPU (vulkan0: RX 560D, 4096 MB, pci:0000:01:00.0) via multi_gpu fixture
        ScopedEnv devEnv("FAKE_SDCPP_MODE", "multi_gpu");

        auto backend = std::make_shared<SdCppBackend>(tmpDir.path(), fakeBinPath(), false);
        SdCppProbeSnapshot snap;
        QVERIFY(waitProbeAsync(*backend, &snap));
        QCOMPARE(snap.state, CapabilityState::Available);
        QVERIFY(snap.cli.hasOffloadToCpuFlag);
        QVERIFY(snap.cli.hasBackendFlag);

        ZepicaBackendRegistry registry;
        registry.registerBackend(backend);

        HardwareProfile hw;
        hw.memory.totalRamMb = 32768;
        hw.memory.availableRamMb = 24576;

        GenerationRequest req;
        req.prompt = QStringLiteral("anime portrait smoke test");
        req.width = 512;
        req.height = 512;
        req.steps = 8;
        req.cfgScale = 7.0;
        req.seed = 42;
        req.modelId = model.modelId;

        PersistentDevicePreference pref4GbGpu;
        pref4GbGpu.stableDeviceId = QStringLiteral("pci:0000:01:00.0");
        pref4GbGpu.identitySource = DeviceIdentitySource::PciBdf;

        // 1. 4 GB GPU with minimumVramMb=6144 must NOT pick GpuOnly; must pick HybridCpuOffload
        const GenerationExecutionPlan hybridPlan = ZepicaResourcePlanner::buildExecutionPlan(
            req, model, registry, hw, backend->backendId(), pref4GbGpu, true, 1024);
        QVERIFY(hybridPlan.isValid());
        QCOMPARE(hybridPlan.backendId(), QStringLiteral("sdcpp"));
        QCOMPARE(hybridPlan.offloadPolicy(), OffloadPolicy::HybridCpuOffload);
        QVERIFY(!hybridPlan.device().isCpuDevice);
        QCOMPARE(hybridPlan.device().availableVramMb, 4096);

        QStringList hybridArgs;
        QString hybridCliDev;
        QString hybridErr;
        QVERIFY2(backend->buildCliArguments(hybridPlan, req, model,
                                            tmpDir.filePath(QStringLiteral("out_hybrid.png")),
                                            hybridArgs, &hybridCliDev, &hybridErr),
                 qPrintable(hybridErr));
        QVERIFY(hybridArgs.contains(QStringLiteral("--offload-to-cpu")));
        const int hybridBackendIdx = hybridArgs.indexOf(QStringLiteral("--backend"));
        QVERIFY(hybridBackendIdx >= 0 && hybridBackendIdx + 1 < hybridArgs.size());
        QCOMPARE(hybridArgs.at(hybridBackendIdx + 1), QStringLiteral("vulkan0"));

        // 2. CPU-only fallback (when only CPU is available) must emit `--backend cpu` without `--offload-to-cpu`
        ScopedEnv cpuOnlyEnv("FAKE_SDCPP_MODE", "cpu_only");
        auto cpuBackend = std::make_shared<SdCppBackend>(tmpDir.path(), fakeBinPath(), false);
        SdCppProbeSnapshot cpuSnap;
        QVERIFY(waitProbeAsync(*cpuBackend, &cpuSnap));
        QCOMPARE(cpuSnap.state, CapabilityState::Available);

        ZepicaBackendRegistry cpuRegistry;
        cpuRegistry.registerBackend(cpuBackend);

        const GenerationExecutionPlan cpuPlan = ZepicaResourcePlanner::buildExecutionPlan(
            req, model, cpuRegistry, hw, cpuBackend->backendId(), {}, true, 1024);
        QVERIFY(cpuPlan.isValid());
        QCOMPARE(cpuPlan.offloadPolicy(), OffloadPolicy::CpuOnly);
        QVERIFY(cpuPlan.device().isCpuDevice);

        QStringList cpuArgs;
        QString cpuCliDev;
        QString cpuErr;
        QVERIFY2(cpuBackend->buildCliArguments(cpuPlan, req, model,
                                               tmpDir.filePath(QStringLiteral("out_cpu.png")),
                                               cpuArgs, &cpuCliDev, &cpuErr),
                 qPrintable(cpuErr));
        QVERIFY(!cpuArgs.contains(QStringLiteral("--offload-to-cpu")));
        const int cpuBackendIdx = cpuArgs.indexOf(QStringLiteral("--backend"));
        QVERIFY(cpuBackendIdx >= 0 && cpuBackendIdx + 1 < cpuArgs.size());
        QCOMPARE(cpuArgs.at(cpuBackendIdx + 1), QStringLiteral("cpu"));

        // 3. Unknown VRAM and Unknown RAM must NOT be accepted as Compatible
        BackendDeviceDescriptor unknownVramGpu;
        unknownVramGpu.backendId = QStringLiteral("sdcpp");
        unknownVramGpu.name = QStringLiteral("Unknown VRAM GPU");
        unknownVramGpu.capabilityState = CapabilityState::Available;
        unknownVramGpu.isCpuDevice = false;
        unknownVramGpu.availableVramMb = -1;

        const ResourceEstimateBreakdown est = backend->estimatedResourceUsage(model, req, unknownVramGpu);
        const ResourceEvaluation unknownVramEval = ZepicaResourcePlanner::evaluateResourceFit(
            hw, unknownVramGpu, est, true, 1024);
        QCOMPARE(unknownVramEval.outcome, ResourceCheckOutcome::UnknownResources);

        HardwareProfile unknownRamHw;
        unknownRamHw.memory.availableRamMb = -1;
        BackendDeviceDescriptor cpuDev;
        cpuDev.backendId = QStringLiteral("sdcpp");
        cpuDev.name = QStringLiteral("Host CPU");
        cpuDev.capabilityState = CapabilityState::Available;
        cpuDev.isCpuDevice = true;

        const ResourceEvaluation unknownRamEval = ZepicaResourcePlanner::evaluateResourceFit(
            unknownRamHw, cpuDev, est, true, 1024);
        QCOMPARE(unknownRamEval.outcome, ResourceCheckOutcome::UnknownResources);

        // 4. backendRequirements enforcement:
        //    - At least one matching backend ("sdcpp" in {"sdcpp", "http-worker"}) -> valid
        //    - None matching ({"http-worker"} when only "sdcpp" registered) -> rejected
        //    - Empty backendRequirements -> legacy behavior preserved (valid)
        ModelCatalogEntry unmatchedBackendModel = model;
        unmatchedBackendModel.backendRequirements = {QStringLiteral("http-worker")};
        const GenerationExecutionPlan rejectedBackendPlan = ZepicaResourcePlanner::buildExecutionPlan(
            req, unmatchedBackendModel, registry, hw, QString(), pref4GbGpu, true, 1024);
        QVERIFY(!rejectedBackendPlan.isValid());
        QVERIFY(rejectedBackendPlan.errorMessage().contains(QStringLiteral("gereksinim listesinde")));

        ModelCatalogEntry emptyReqModel = model;
        emptyReqModel.backendRequirements.clear();
        const GenerationExecutionPlan legacyEmptyReqPlan = ZepicaResourcePlanner::buildExecutionPlan(
            req, emptyReqModel, registry, hw, QString(), pref4GbGpu, true, 1024);
        QVERIFY(legacyEmptyReqPlan.isValid());
        QCOMPARE(legacyEmptyReqPlan.backendId(), QStringLiteral("sdcpp"));
    }

private slots:
    void testPhase1OwnerLifecycleOrdering()
    {
        using namespace zethropol::zepica;
        auto &sup = ZepicaProcessSupervisor::instance();
        const int cleanedBefore = sup.cleanedUpProcessCount();
        LifecycleTrace trace;
        const uint64_t id = sup.registerSpawnedProcess(0, QStringLiteral("cpu-phase1"));
        ProcessExecutionOwner *owner = sup.attachOwner(id, QDir::tempPath(), QProcessEnvironment::systemEnvironment());
        QVERIFY(owner);
        QThread *thread = sup.threadForTesting(id);
        QVERIFY(thread);
        connect(owner, &ProcessExecutionOwner::processDestroyed, owner, [&]() { trace.add("process"); }, Qt::DirectConnection);
        connect(owner, &QObject::destroyed, thread, [&, thread]() {
            trace.ownerOnOwnThread = (QThread::currentThread() == thread);
            trace.add("owner");
        }, Qt::DirectConnection);
        connect(thread, &QThread::finished, thread, [&]() { trace.add("thread_finished"); }, Qt::DirectConnection);
        connect(thread, &QObject::destroyed, thread, [&]() { trace.add("thread_destroyed"); }, Qt::DirectConnection);

        QEventLoop loop;
        connect(owner, &ProcessExecutionOwner::finished, &loop, &QEventLoop::quit);
        QTimer::singleShot(10000, &loop, &QEventLoop::quit);
        owner->start(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), QStringLiteral("echo hi")});
        loop.exec();

        // Reservation must still be held, QThread QObject still alive.
        QVERIFY(sup.activePhysicalProcessCount() >= 1);
        QVERIFY(sup.processInfo(id).state != ProcessLifecycleState::CleanedUp);
        QCOMPARE(trace.idx("thread_destroyed"), -1);

        sup.markReapedAndCleanedUp(id);
        sup.markReapedAndCleanedUp(id); // duplicate callback: no-op
        QCOMPARE(sup.cleanedUpProcessCount(), cleanedBefore + 1);
        QCOMPARE(sup.processInfo(id).state, ProcessLifecycleState::CleanedUp);

        const int p = trace.idx("process"), o = trace.idx("owner");
        const int f = trace.idx("thread_finished"), d = trace.idx("thread_destroyed");
        QVERIFY(p >= 0 && o >= 0 && f >= 0 && d >= 0);
        QVERIFY(p < o);
        QVERIFY(o < f);
        QVERIFY(f < d);
        QVERIFY(trace.ownerOnOwnThread);
    }

    void testPhase1MultipleOwnersAndKillNoDeadlock()
    {
        using namespace zethropol::zepica;
        auto &sup = ZepicaProcessSupervisor::instance();
        const int cleanedBefore = sup.cleanedUpProcessCount();
        constexpr int N = 3;
        uint64_t ids[N];
        ProcessExecutionOwner *owners[N];
        QEventLoop loop;
        int done = 0;
        for (int i = 0; i < N; ++i) {
            ids[i] = sup.registerSpawnedProcess(0, QStringLiteral("cpu-phase1"));
            owners[i] = sup.attachOwner(ids[i], QDir::tempPath(), QProcessEnvironment::systemEnvironment());
            QVERIFY(owners[i]);
            connect(owners[i], &ProcessExecutionOwner::finished, &loop, [&]() { if (++done == N) loop.quit(); });
        }
        QTimer::singleShot(15000, &loop, &QEventLoop::quit);
        owners[0]->start(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), QStringLiteral("echo a")});
        owners[1]->start(QStringLiteral("/bin/sleep"), {QStringLiteral("30")});
        owners[2]->start(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), QStringLiteral("exit 3")});
        connect(owners[1], &ProcessExecutionOwner::started, &loop, [&]() { owners[1]->killProcess(); });
        loop.exec();
        QCOMPARE(done, N);
        for (int i = 0; i < N; ++i) {
            sup.markReapedAndCleanedUp(ids[i]);
        }
        QCOMPARE(sup.cleanedUpProcessCount(), cleanedBefore + N);
        for (int i = 0; i < N; ++i) {
            QCOMPARE(sup.processInfo(ids[i]).state, ProcessLifecycleState::CleanedUp);
        }
    }

    void testPhase2SupervisorShutdownDrainsFinalizersWithoutLeaks()
    {
        using namespace zethropol::zepica;
        auto &sup = ZepicaProcessSupervisor::instance();
        const int cleanedBefore = sup.cleanedUpProcessCount();
        const int activeBefore = sup.activePhysicalProcessCount();
        constexpr int N = 2;
        uint64_t ids[N];
        ProcessExecutionOwner *owners[N];
        QEventLoop startLoop;
        int started = 0;
        for (int i = 0; i < N; ++i) {
            ids[i] = sup.registerSpawnedProcess(0, QStringLiteral("cpu-phase2"));
            QVERIFY(ids[i] != 0);
            owners[i] = sup.attachOwner(ids[i], QDir::tempPath(), QProcessEnvironment::systemEnvironment());
            QVERIFY(owners[i]);
            connect(owners[i], &ProcessExecutionOwner::started, &startLoop, [&]() { if (++started == N) startLoop.quit(); });
            owners[i]->start(QStringLiteral("/bin/sleep"), {QStringLiteral("30")});
        }
        QVERIFY(ids[0] != ids[1]);
        QTimer::singleShot(10000, &startLoop, &QEventLoop::quit);
        startLoop.exec();
        QCOMPARE(started, N);

        // Logical worker "leaves": supervisor takes over physical cleanup.
        for (int i = 0; i < N; ++i) sup.detachCleanup(ids[i]);
        QCOMPARE(sup.pendingFinalizerCount(), N);

        // Shutdown while the children are alive: bounded, reports pending, releases nothing early.
        QVERIFY(!sup.shutdown(150));
        QCOMPARE(sup.pendingFinalizerCount(), N);
        QCOMPARE(sup.activePhysicalProcessCount(), activeBefore + N);

        // Children exit independently; one at a time.
        owners[0]->killProcess();
        QTRY_COMPARE_WITH_TIMEOUT(sup.pendingFinalizerCount(), 1, 5000);
        QCOMPARE(sup.activePhysicalProcessCount(), activeBefore + 1);
        QCOMPARE(sup.processInfo(ids[0]).state, ProcessLifecycleState::CleanedUp);
        owners[1]->killProcess();
        QVERIFY(sup.shutdown(5000));
        QCOMPARE(sup.pendingFinalizerCount(), 0);
        QCOMPARE(sup.activePhysicalProcessCount(), activeBefore);
        QCOMPARE(sup.cleanedUpProcessCount(), cleanedBefore + N);
        QVERIFY(sup.shutdown(10)); // idempotent
        sup.detachCleanup(ids[0]); // duplicate cleanup after completion: no-op
        QVERIFY(sup.shutdown(2000));
        QCOMPARE(sup.cleanedUpProcessCount(), cleanedBefore + N);
    }

    void testPhase2ShutdownTimeoutKillsLiveChildrenInPhase1Order()
    {
        using namespace zethropol::zepica;
        auto &sup = ZepicaProcessSupervisor::instance();
        const int cleanedBefore = sup.cleanedUpProcessCount();
        const int activeBefore = sup.activePhysicalProcessCount();
        constexpr int N = 3;
        uint64_t ids[N];
        QThread *threads[N];
        LifecycleTrace traces[N];
        QEventLoop startLoop;
        int started = 0;
        for (int i = 0; i < N; ++i) {
            ids[i] = sup.registerSpawnedProcess(0, QStringLiteral("cpu-phase2-kill"));
            ProcessExecutionOwner *o = sup.attachOwner(ids[i], QDir::tempPath(), QProcessEnvironment::systemEnvironment());
            QVERIFY(o);
            threads[i] = sup.threadForTesting(ids[i]);
            LifecycleTrace *tr = &traces[i];
            connect(o, &ProcessExecutionOwner::processDestroyed, o, [tr]() { tr->add("process"); }, Qt::DirectConnection);
            connect(o, &QObject::destroyed, threads[i], [tr]() { tr->add("owner"); }, Qt::DirectConnection);
            connect(threads[i], &QThread::finished, threads[i], [tr, &sup, id = ids[i]]() {
                tr->add(sup.processInfo(id).state == ProcessLifecycleState::CleanedUp ? "finished_after_release" : "thread_finished");
            }, Qt::DirectConnection);
            connect(threads[i], &QObject::destroyed, threads[i], [tr]() { tr->add("thread_destroyed"); }, Qt::DirectConnection);
            connect(o, &ProcessExecutionOwner::started, &startLoop, [&]() { if (++started == N) startLoop.quit(); });
            o->start(QStringLiteral("/bin/sleep"), {QStringLiteral("60")});
        }
        QTimer::singleShot(10000, &startLoop, &QEventLoop::quit);
        startLoop.exec();
        QCOMPARE(started, N);
        for (int i = 0; i < N; ++i) sup.detachCleanup(ids[i]);

        // Without a kill grace nothing is terminated: honest failure report, reservations held.
        QVERIFY(!sup.shutdown(100));
        QVERIFY(!sup.lastShutdownReport().clean);
        QCOMPARE(sup.lastShutdownReport().pendingFinalizers, N);
        QCOMPARE(sup.lastShutdownReport().killRequested, 0);
        QVERIFY(!sup.lastShutdownReport().error.isEmpty());
        QCOMPARE(sup.activePhysicalProcessCount(), activeBefore + N);

        // Timeout + kill grace: children killed on their own owner threads, then Phase 1 order.
        QVERIFY(sup.shutdown(100, 5000));
        const auto rep = sup.lastShutdownReport();
        QVERIFY(rep.clean);
        QCOMPARE(rep.killRequested, N);
        QCOMPARE(rep.pendingFinalizers, 0);
        QVERIFY(rep.error.isEmpty());
        QCOMPARE(sup.pendingFinalizerCount(), 0);
        QCOMPARE(sup.activePhysicalProcessCount(), activeBefore);
        QCOMPARE(sup.cleanedUpProcessCount(), cleanedBefore + N);
        for (int i = 0; i < N; ++i) {
            QCOMPARE(sup.processInfo(ids[i]).state, ProcessLifecycleState::CleanedUp);
            const int p = traces[i].idx("process"), o = traces[i].idx("owner");
            const int f = traces[i].idx("thread_finished") >= 0 ? traces[i].idx("thread_finished")
                                                                : traces[i].idx("finished_after_release");
            const int d = traces[i].idx("thread_destroyed");
            QVERIFY(p >= 0 && o >= 0 && f >= 0 && d >= 0);
            QVERIFY(p < o);
            QVERIFY(o < f);
            QVERIFY(f < d);
        }
        // Idempotent repeat + duplicate cleanup.
        QVERIFY(sup.shutdown(10, 10));
        QVERIFY(sup.lastShutdownReport().clean);
        QCOMPARE(sup.lastShutdownReport().killRequested, 0);
        for (int i = 0; i < N; ++i) sup.detachCleanup(ids[i]);
        QVERIFY(sup.shutdown(2000, 2000));
        QCOMPARE(sup.cleanedUpProcessCount(), cleanedBefore + N);
    }

    void testGuiModelManagerAsyncVerificationAndConfigSync()
    {
        using namespace zethropol::zepica;
        QTemporaryDir dataDir;
        QTemporaryDir customModelsDir;
        QVERIFY(dataDir.isValid() && customModelsDir.isValid());

        // Create a dummy model and license file in customModelsDir with known SHA-256
        const QByteArray modelBytes("zepica-gui-model-payload-v2");
        const QByteArray licBytes("CreativeML Open RAIL-M test license content");
        const QString modelSha = QString::fromLatin1(
            QCryptographicHash::hash(modelBytes, QCryptographicHash::Sha256).toHex());
        const QString licSha = QString::fromLatin1(
            QCryptographicHash::hash(licBytes, QCryptographicHash::Sha256).toHex());

        const QString modelPath = QDir(customModelsDir.path()).filePath(QStringLiteral("test-model.safetensors"));
        const QString licPath = QDir(customModelsDir.path()).filePath(QStringLiteral("test-license.txt"));

        ModelCatalogEntry entry;
        entry.modelId = QStringLiteral("gui-verify-test");
        entry.displayName = QStringLiteral("GUI Verify Test");
        entry.modelFamily = QStringLiteral("sdxl");
        entry.modelVersion = QStringLiteral("2.0");
        entry.expectedFiles = {QStringLiteral("test-model.safetensors")};
        entry.expectedSizeBytes = modelBytes.size();
        entry.sha256 = modelSha;
        entry.licenseFile = QStringLiteral("test-license.txt");
        entry.licenseSha256 = licSha;
        entry.licenseVerificationStatus = LicenseVerificationStatus::PendingReview;
        entry.installationStatus = ModelInstallationStatus::NotInstalled;
        entry.backendRequirements = {QStringLiteral("sdcpp")};

        ZepicaModel guiModel(dataDir.path());
        // Wait for initial constructor verification to finish
        QTRY_VERIFY_WITH_TIMEOUT(!guiModel.modelCatalogVerifying(), 3000);
        guiModel.modelManager().setCatalog({entry});

        ZepicaConfig cfg = defaultZepicaConfig();
        cfg.modelDir = customModelsDir.path();
        cfg.defaultBackend = QStringLiteral("local-dev");
        guiModel.applyConfig(cfg);
        QCOMPARE(guiModel.activeBackend(), QStringLiteral("local-dev"));
        QCOMPARE(guiModel.modelManager().modelsDir(), customModelsDir.path());

        // 1) Missing files -> NotInstalled, not Ready, not licenseVerified
        QTRY_VERIFY_WITH_TIMEOUT(!guiModel.modelCatalogVerifying(), 3000);
        auto findEntry = [&]() -> QVariantMap {
            for (const QVariant &v : guiModel.modelCatalogEntries()) {
                const QVariantMap m = v.toMap();
                if (m.value(QStringLiteral("modelId")).toString() == entry.modelId) return m;
            }
            return {};
        };
        QVariantMap m = findEntry();
        QCOMPARE(m.value(QStringLiteral("installationStatus")).toString(), QStringLiteral("not_installed"));
        QCOMPARE(m.value(QStringLiteral("integrityVerified")).toBool(), false);
        QCOMPARE(m.value(QStringLiteral("licenseVerified")).toBool(), false);

        // 2) Write valid model, omit license -> LicenseUnverified, not Ready
        {
            QFile mf(modelPath);
            QVERIFY(mf.open(QIODevice::WriteOnly));
            mf.write(modelBytes);
        }
        guiModel.refreshModelCatalog();
        QTRY_VERIFY_WITH_TIMEOUT(!guiModel.modelCatalogVerifying(), 3000);
        m = findEntry();
        QCOMPARE(m.value(QStringLiteral("installationStatus")).toString(), QStringLiteral("license_unverified"));
        QCOMPARE(m.value(QStringLiteral("licenseVerified")).toBool(), false);

        // 3) Write valid license -> Ready, integrityVerified, licenseVerified, matches CLI manager
        {
            QFile lf(licPath);
            QVERIFY(lf.open(QIODevice::WriteOnly));
            lf.write(licBytes);
        }
        guiModel.refreshModelCatalog();
        QTRY_VERIFY_WITH_TIMEOUT(!guiModel.modelCatalogVerifying(), 3000);
        m = findEntry();
        QCOMPARE(m.value(QStringLiteral("installationStatus")).toString(), QStringLiteral("ready"));
        QCOMPARE(m.value(QStringLiteral("integrityVerified")).toBool(), true);
        QCOMPARE(m.value(QStringLiteral("licenseVerified")).toBool(), true);

        // Verify CLI manager produces identical status
        ZepicaModelManager cliMgr(customModelsDir.path());
        cliMgr.setCatalog({entry});
        cliMgr.verifyAllModels();
        const ModelCatalogEntry *cliEntry = cliMgr.findModel(entry.modelId);
        QVERIFY(cliEntry != nullptr);
        QCOMPARE(cliEntry->installationStatus, ModelInstallationStatus::Ready);
        QCOMPARE(m.value(QStringLiteral("installationStatus")).toString(), QStringLiteral("ready"));
        QCOMPARE(cliEntry->licenseVerificationStatus == LicenseVerificationStatus::Verified,
                 m.value(QStringLiteral("licenseVerified")).toBool());

        // 4) Corrupt model file -> HashMismatch, not Ready
        {
            QFile mf(modelPath);
            QVERIFY(mf.open(QIODevice::WriteOnly));
            mf.write("zepica-gui-model-corrupt-v2");
        }
        guiModel.refreshModelCatalog();
        QTRY_VERIFY_WITH_TIMEOUT(!guiModel.modelCatalogVerifying(), 3000);
        m = findEntry();
        QCOMPARE(m.value(QStringLiteral("installationStatus")).toString(), QStringLiteral("hash_mismatch"));
        QCOMPARE(m.value(QStringLiteral("integrityVerified")).toBool(), false);

        // 5) Strict mode sdcpp error does not fall back to local-dev preview
        cfg.strictMode = true;
        cfg.defaultBackend = QStringLiteral("sdcpp-vulkan");
        cfg.sdCppExecutablePath = QStringLiteral("/nonexistent/sd-cli");
        guiModel.applyConfig(cfg);
        QCOMPARE(guiModel.activeBackend(), QStringLiteral("sdcpp-vulkan"));
        QTRY_VERIFY_WITH_TIMEOUT(!guiModel.modelCatalogVerifying(), 3000);
        QString err;
        GenerationRecord rec;
        GenerationRequest req = makeReq();
        req.modelId = entry.modelId;
        req.backend = BackendKind::SdCppVulkan;
        QVERIFY(!guiModel.engine().generate(req, rec, &err));
        QVERIFY(!err.isEmpty());
    }

    void testInferenceTimeoutDefaultsPrecedenceAndHttpSeparation()
    {
        using namespace zethropol::zepica;
        qunsetenv("ZEPICA_INFERENCE_TIMEOUT_MS");
        qunsetenv("ZEPICA_WORKER_TIMEOUT_MS");

        // 1) Default: 30 minutes (1,800,000 ms), HTTP worker stays 10,000 ms
        const ZepicaConfig defCfg = defaultZepicaConfig();
        QCOMPARE(defCfg.inferenceTimeoutMs, 1800000);
        QCOMPARE(defCfg.workerTimeoutMs, 10000);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ZepicaEngine engine(dir.path());
        QCOMPARE(engine.effectiveInferenceTimeoutMs(), 1800000);
        QCOMPARE(engine.effectiveWorkerTimeoutMs(), 10000);

        // 2) Explicit config value is preserved and does not affect HTTP worker timeout
        const QString cfgPath = QDir(dir.path()).filePath(QStringLiteral("zepica.conf"));
        {
            QFile f(cfgPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("inference_timeout_ms=900000\n");
        }
        const ZepicaConfigLoadResult loaded = loadZepicaConfig(cfgPath);
        QVERIFY(loaded.ok && loaded.fileFound);
        QCOMPARE(loaded.config.inferenceTimeoutMs, 900000);
        QCOMPARE(loaded.config.workerTimeoutMs, 10000);
        engine.setConfig(loaded.config);
        QCOMPARE(engine.effectiveInferenceTimeoutMs(), 900000);
        QCOMPARE(engine.effectiveWorkerTimeoutMs(), 10000);

        // 3) Environment variable overrides config without touching HTTP worker timeout
        ScopedEnv envInf("ZEPICA_INFERENCE_TIMEOUT_MS", "2400000");
        QCOMPARE(engine.effectiveInferenceTimeoutMs(), 2400000);
        QCOMPARE(engine.effectiveWorkerTimeoutMs(), 10000);
    }

    void testResolverPrecedenceAndFallback()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString binDir = QDir(dir.path()).filePath(QStringLiteral("bin"));
        const QString sysDir = QDir(dir.path()).filePath(QStringLiteral("sys"));
        QVERIFY(QDir().mkpath(binDir));
        QVERIFY(QDir().mkpath(sysDir));

        const QString pathBin = QDir(binDir).filePath(QStringLiteral("sd-cli"));
        const QString sysBin = QDir(sysDir).filePath(QStringLiteral("sd-cli"));
        QVERIFY(QFile::copy(fakeBinPath(), pathBin));
        QVERIFY(QFile::copy(fakeBinPath(), sysBin));
        QVERIFY(QFile::setPermissions(pathBin, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        QVERIFY(QFile::setPermissions(sysBin, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));

        ScopedEnv clearEnv("ZEPICA_SDCPP_BIN", "");
        {
            // 1) Valid explicit path wins
            ScopedEnv emptyPath("PATH", "");
            const ExecutableIdentity id = SdCppBackend::resolveCandidateExecutable(fakeBinPath(), {sysBin});
            QVERIFY(id.statValid);
            QCOMPARE(id.source, ExecutableSource::ExplicitConfig);
            QCOMPARE(id.canonicalPath, QFileInfo(fakeBinPath()).canonicalFilePath());
        }
        {
            // 2) Invalid/stale explicit path does NOT block valid standard system path
            ScopedEnv emptyPath("PATH", "");
            const ExecutableIdentity id = SdCppBackend::resolveCandidateExecutable(
                QStringLiteral("/tmp/stale-deleted-sd-cli"), {sysBin});
            QVERIFY(id.statValid);
            QCOMPARE(id.source, ExecutableSource::PathDiscovery);
            QCOMPARE(id.canonicalPath, QFileInfo(sysBin).canonicalFilePath());
        }
        {
            // 3) PATH discovery works when explicit path is empty
            ScopedEnv customPath("PATH", binDir.toUtf8());
            const ExecutableIdentity id = SdCppBackend::resolveCandidateExecutable(QString(), {sysBin});
            QVERIFY(id.statValid);
            QCOMPARE(id.source, ExecutableSource::PathDiscovery);
            QCOMPARE(id.canonicalPath, QFileInfo(pathBin).canonicalFilePath());
        }
        {
            // 4) Standard system path works when PATH has no sd-cli
            ScopedEnv emptyPath("PATH", "");
            const ExecutableIdentity id = SdCppBackend::resolveCandidateExecutable(QString(), {sysBin});
            QVERIFY(id.statValid);
            QCOMPARE(id.source, ExecutableSource::PathDiscovery);
            QCOMPARE(id.canonicalPath, QFileInfo(sysBin).canonicalFilePath());
        }
        {
            // 5) No runtime anywhere -> None + statValid == false
            ScopedEnv emptyPath("PATH", "");
            const ExecutableIdentity id = SdCppBackend::resolveCandidateExecutable(
                QStringLiteral("/nonexistent/sd-cli"), {QStringLiteral("/nonexistent/sys/sd-cli")});
            QVERIFY(!id.statValid);
            QCOMPARE(id.source, ExecutableSource::None);
            QVERIFY(id.canonicalPath.isEmpty());
        }
        // Verify defaultSystemSearchPaths contains permanent ZEPICA runtime location
        const QStringList defaults = SdCppBackend::defaultSystemSearchPaths();
        QVERIFY(defaults.contains(QStringLiteral("/usr/lib/zethropol-zepica/sd-cli")));
        QVERIFY(defaults.contains(QStringLiteral("/usr/bin/sd-cli")));
    }

    void testGuiAndCliSharedConfigDiscovery()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString cfgPath = QDir(dir.path()).filePath(QStringLiteral("zepica.conf"));
        {
            QFile f(cfgPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("[Backend]\n");
            f.write("active_backend=sdcpp-vulkan\n");
            f.write("sdcpp_executable=");
            f.write(fakeBinPath().toUtf8());
            f.write("\n");
        }
        const ZepicaConfigLoadResult loaded = loadZepicaConfig(cfgPath);
        QVERIFY(loaded.ok && loaded.fileFound);

        // GUI path (ZepicaModel)
        ZepicaModel guiModel(dir.path());
        guiModel.applyConfig(loaded.config);
        const auto guiBackend = std::dynamic_pointer_cast<SdCppBackend>(
            guiModel.engine().backendRegistry().findBackend(QStringLiteral("sdcpp")));
        QVERIFY(guiBackend != nullptr);

        // CLI path (ZepicaEngine)
        ZepicaEngine cliEngine(dir.path());
        cliEngine.setConfig(loaded.config);
        const auto cliBackend = std::dynamic_pointer_cast<SdCppBackend>(
            cliEngine.backendRegistry().findBackend(QStringLiteral("sdcpp")));
        QVERIFY(cliBackend != nullptr);

        QCOMPARE(guiBackend->configuredExecutablePath(), cliBackend->configuredExecutablePath());
        SdCppProbeSnapshot guiSnap;
        SdCppProbeSnapshot cliSnap;
        QVERIFY(waitProbeAsync(*guiBackend, &guiSnap));
        QVERIFY(waitProbeAsync(*cliBackend, &cliSnap));
        QCOMPARE(guiSnap.state, CapabilityState::Available);
        QCOMPARE(cliSnap.state, CapabilityState::Available);
        QCOMPARE(guiSnap.executable.canonicalPath, cliSnap.executable.canonicalPath);
    }

    void testVaeVramSafetyDecisionPolicy()
    {
        class StubVramBackend : public IZepicaBackend {
        public:
            explicit StubVramBackend(qint64 availVramMb) : m_availVramMb(availVramMb) {}
            QString backendId() const override { return QStringLiteral("sdcpp"); }
            QString displayName() const override { return QStringLiteral("Stub"); }
            BackendProbeResult probe() const override { return {CapabilityState::Available, QStringLiteral("1.0"), QString()}; }
            QVector<BackendDeviceDescriptor> discoverDevices() const override {
                BackendDeviceDescriptor d;
                d.backendId = QStringLiteral("sdcpp");
                d.name = QStringLiteral("Generic GPU");
                d.totalVramMb = m_availVramMb;
                d.availableVramMb = m_availVramMb;
                d.capabilityState = CapabilityState::Available;
                d.isCpuDevice = false;
                return {d};
            }
            BackendCapabilities capabilities() const override {
                BackendCapabilities c;
                c.supportsGpu = true;
                c.supportsOffload = true;
                return c;
            }
            ResourceEstimateBreakdown estimatedResourceUsage(const ModelCatalogEntry &, const GenerationRequest &, const BackendDeviceDescriptor &) const override {
                ResourceEstimateBreakdown est;
                est.modelWeightsMb = 4000;
                est.textEncoderAndVaeMb = 1200;
                est.activationsAndWorkspaceMb = 800;
                est.safetyHeadroomMb = 512;
                return est;
            }
            bool validateModelCompatibility(const ModelCatalogEntry &, const GenerationRequest &, const BackendDeviceDescriptor &, QString *) const override { return true; }
            BackendExecutionResult executePlan(const GenerationExecutionPlan &, const GenerationRequest &, const std::atomic_bool &, const std::function<void(int)> &) override { return {}; }
        private:
            qint64 m_availVramMb = 0;
        };

        ModelCatalogEntry sdxlModel;
        sdxlModel.modelId = QStringLiteral("illustrious-xl-v2.0");
        sdxlModel.modelFamily = QStringLiteral("sdxl");

        GenerationRequest req = makeReq();
        req.width = 832;
        req.height = 1216;
        req.steps = 28;

        auto makePlanWithVram = [&](qint64 availMb) {
            ZepicaBackendRegistry reg;
            reg.registerBackend(std::make_shared<StubVramBackend>(availMb));
            return ZepicaResourcePlanner::buildExecutionPlan(
                req, sdxlModel, reg, makeHw(), QStringLiteral("sdcpp"), {}, true);
        };

        SdCppCliContract fullCli;
        fullCli.hasVaeTilingFlag = true;
        fullCli.hasBackendFlag = true;
        fullCli.hasVaeOnCpuFlag = true;

        // 1) Sufficient VRAM (12 GB) -> GpuDirect
        {
            const auto plan = makePlanWithVram(12288);
            QVERIFY(plan.isValid());
            const auto dec = SdCppBackend::evaluateVaeSafetyDecision(sdxlModel, req, plan, fullCli);
            QCOMPARE(dec.strategy, VaeExecutionStrategy::GpuDirect);
            QVERIFY(!dec.useVaeTiling);
            QVERIFY(!dec.useCpuVae);
        }
        // 2) Low VRAM (2384 MB available) + tiling supported -> Priority 1: GpuTiled
        {
            const auto plan = makePlanWithVram(2384);
            QVERIFY(plan.isValid());
            const auto dec = SdCppBackend::evaluateVaeSafetyDecision(sdxlModel, req, plan, fullCli);
            QCOMPARE(dec.strategy, VaeExecutionStrategy::GpuTiled);
            QVERIFY(dec.useVaeTiling);
            QVERIFY(!dec.useCpuVae);
        }
        // 3) Low VRAM (2384 MB) + NO tiling + backend supports vae=cpu -> Priority 2: CpuOffload
        {
            SdCppCliContract noTilingCli = fullCli;
            noTilingCli.hasVaeTilingFlag = false;
            const auto plan = makePlanWithVram(2384);
            QVERIFY(plan.isValid());
            const auto dec = SdCppBackend::evaluateVaeSafetyDecision(sdxlModel, req, plan, noTilingCli);
            QCOMPARE(dec.strategy, VaeExecutionStrategy::CpuOffload);
            QVERIFY(!dec.useVaeTiling);
            QVERIFY(dec.useCpuVae);
        }
        // 4) Very low VRAM (1024 MB -> safeBudget 512 MB < tiledVae 900 MB) -> Priority 2: CpuOffloadTiled
        {
            const auto plan = makePlanWithVram(1024);
            QVERIFY(plan.isValid());
            const auto dec = SdCppBackend::evaluateVaeSafetyDecision(sdxlModel, req, plan, fullCli);
            QCOMPARE(dec.strategy, VaeExecutionStrategy::CpuOffloadTiled);
            QVERIFY(dec.useVaeTiling);
            QVERIFY(dec.useCpuVae);
        }
        // 5) Low VRAM + neither tiling nor CPU VAE supported -> Unsupported (fail before inference)
        {
            SdCppCliContract bareCli;
            const auto plan = makePlanWithVram(2384);
            QVERIFY(plan.isValid());
            const auto dec = SdCppBackend::evaluateVaeSafetyDecision(sdxlModel, req, plan, bareCli);
            QCOMPARE(dec.strategy, VaeExecutionStrategy::Unsupported);
            QVERIFY(!dec.reason.isEmpty());
        }
        // 6) Unknown/zero VRAM (0 MB) + CPU VAE supported -> CpuOffloadTiled
        {
            const auto plan = makePlanWithVram(0);
            QVERIFY(plan.isValid());
            const auto dec = SdCppBackend::evaluateVaeSafetyDecision(sdxlModel, req, plan, fullCli);
            QCOMPARE(dec.strategy, VaeExecutionStrategy::CpuOffloadTiled);
            QVERIFY(dec.useCpuVae);
            QVERIFY(dec.useVaeTiling);
        }
        // 7) Unknown/zero VRAM (0 MB) + NO CPU VAE + GPU tiling supported -> MUST be Unsupported!
        {
            SdCppCliContract tilingOnlyCli;
            tilingOnlyCli.hasVaeTilingFlag = true;
            const auto plan = makePlanWithVram(0);
            QVERIFY(plan.isValid());
            const auto dec = SdCppBackend::evaluateVaeSafetyDecision(sdxlModel, req, plan, tilingOnlyCli);
            QCOMPARE(dec.strategy, VaeExecutionStrategy::Unsupported);
            QVERIFY(!dec.useCpuVae);
            QVERIFY(!dec.useVaeTiling);
        }
        // 8) Unknown/zero VRAM (0 MB) + neither CPU VAE nor tiling -> Unsupported
        {
            SdCppCliContract bareCli;
            const auto plan = makePlanWithVram(0);
            QVERIFY(plan.isValid());
            const auto dec = SdCppBackend::evaluateVaeSafetyDecision(sdxlModel, req, plan, bareCli);
            QCOMPARE(dec.strategy, VaeExecutionStrategy::Unsupported);
        }
        // 9) Negative/unknown VRAM (-1 MB) -> planner rejects AND evaluateVaeSafetyDecision rejects without CPU VAE
        {
            const auto plan = makePlanWithVram(-1);
            QVERIFY(!plan.isValid());
            SdCppCliContract tilingOnlyCli;
            tilingOnlyCli.hasVaeTilingFlag = true;
            const auto dec = SdCppBackend::evaluateVaeSafetyDecision(sdxlModel, req, plan, tilingOnlyCli);
            QCOMPARE(dec.strategy, VaeExecutionStrategy::Unsupported);
            const auto decCpu = SdCppBackend::evaluateVaeSafetyDecision(sdxlModel, req, plan, fullCli);
            QCOMPARE(decCpu.strategy, VaeExecutionStrategy::CpuOffloadTiled);
            QVERIFY(decCpu.useCpuVae);
        }
    }

    void testOutputAnalysisAndGpuResetBlocksSuccess()
    {
        // 1) Pure parser test: memory precheck + GPU reset signals
        {
            const QByteArray out =
                "[W] device memory precheck on Vulkan0: need 3570.47 MB device / 3058.47 MB budget, "
                "available 2478.64 MB device / unlimited budget. Continuing with the backend allocation\n";
            const QByteArray err = "amdgpu: The CS has cancelled because the context is lost.\n";
            const auto a = SdCppBackend::analyzeBackendOutput(out, err);
            QVERIFY(a.memoryPrecheckExceeded);
            QVERIFY(a.memoryPrecheckDetail.contains(QStringLiteral("3570.47")));
            QVERIFY(a.gpuResetOrDeviceLossDetected);
            QVERIFY(a.gpuErrorSignal.contains(QStringLiteral("context is lost"), Qt::CaseInsensitive));
        }

        // 2) End-to-end executePlan: exitCode 0 + valid PNG + GPU reset signal -> MUST NOT succeed!
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const ModelCatalogEntry entry = createDummyModelFiles(dir, true);

        auto backend = std::make_shared<SdCppBackend>(dir.path(), fakeBinPath(), false);
        backend->setModelCatalog({entry});
        SdCppProbeSnapshot snap;
        QVERIFY(waitProbeAsync(*backend, &snap));
        QCOMPARE(snap.state, CapabilityState::Available);

        ZepicaBackendRegistry reg;
        reg.registerBackend(backend);
        GenerationRequest req = makeReq();
        req.modelId = entry.modelId;
        const auto plan = ZepicaResourcePlanner::buildExecutionPlan(
            req, entry, reg, makeHw(), QStringLiteral("sdcpp"), {}, true);
        QVERIFY2(plan.isValid(), qPrintable(plan.errorMessage()));

        {
            ScopedEnv env("FAKE_SDCPP_MODE", "gpu_reset_exit0");
            std::atomic_bool cancel{false};
            const auto res = backend->executePlan(plan, req, cancel, {});
            QVERIFY(!res.success);
            QVERIFY(!res.isRealModelInference);
            QVERIFY(res.pngArtifactValid);
            QVERIFY(res.diagnostics.pngArtifactValid);
            QVERIFY(res.diagnostics.memoryPrecheckExceeded);
            QVERIFY(res.diagnostics.gpuResetOrDeviceLossDetected);
            QCOMPARE(res.diagnostics.terminalReason, QStringLiteral("gpu_reset_or_device_loss"));
        }

        // 3) Wrong resolution PNG -> rejected even with exitCode 0
        {
            ScopedEnv env("FAKE_SDCPP_MODE", "wrong_resolution");
            std::atomic_bool cancel{false};
            const auto res = backend->executePlan(plan, req, cancel, {});
            QVERIFY(!res.success);
            QVERIFY(!res.pngArtifactValid);
            QCOMPARE(res.diagnostics.terminalReason, QStringLiteral("resolution_mismatch"));
        }

        // 4) Exit code 0 + valid PNG + matching resolution + NO GPU error -> Succeeded
        {
            ScopedEnv env("FAKE_SDCPP_MODE", "with_progress");
            std::atomic_bool cancel{false};
            const auto res = backend->executePlan(plan, req, cancel, {});
            QVERIFY(res.success);
            QVERIFY(res.pngArtifactValid);
            QVERIFY(res.diagnostics.pngArtifactValid);
            QVERIFY(!res.diagnostics.gpuResetOrDeviceLossDetected);
            QVERIFY(!res.diagnostics.vaeStrategy.isEmpty());
            QVERIFY(res.diagnostics.vramReliable);
            QVERIFY(!res.diagnostics.vaeDecisionReason.isEmpty());
            QCOMPARE(res.diagnostics.terminalReason, QStringLiteral("succeeded"));
        }
    }

    void borderConnectedBgRemovalPreservesCenterAndClearsCorners()
    {
        QImage img(64, 64, QImage::Format_ARGB32);
        img.fill(QColor(10, 15, 30, 255)); // dark navy studio backdrop
        // Draw bright metallic/cyan center badge with a dark interior core
        for (int y = 16; y < 48; ++y) {
            for (int x = 16; x < 48; ++x) {
                img.setPixelColor(x, y, QColor(0, 229, 255, 255));
            }
        }
        for (int y = 26; y < 38; ++y) {
            for (int x = 26; x < 38; ++x) {
                img.setPixelColor(x, y, QColor(10, 15, 30, 255)); // enclosed dark center must stay opaque!
            }
        }

        const QImage out = SdCppBackend::applyBorderConnectedBgRemoval(img);
        QCOMPARE(qAlpha(out.pixel(0, 0)), 0);
        QCOMPARE(qAlpha(out.pixel(63, 63)), 0);
        QCOMPARE(qAlpha(out.pixel(20, 20)), 255); // bright ring preserved
        QCOMPARE(qAlpha(out.pixel(32, 32)), 255); // enclosed dark center preserved (not punched out)
    }

    void testBorderBgRemovalPrunesDetachedThinHaloArcsAndSpeckles()
    {
        QImage img(128, 128, QImage::Format_ARGB32);
        img.fill(QColor(8, 12, 24, 255)); // dark studio backdrop

        // Main centered 3D circular emblem (radius 30 -> ~2827 px)
        for (int y = 0; y < 128; ++y) {
            for (int x = 0; x < 128; ++x) {
                const int dx = x - 64;
                const int dy = y - 64;
                const int r2 = dx * dx + dy * dy;
                if (r2 <= 30 * 30) {
                    img.setPixelColor(x, y, QColor(0, 230, 120, 255));
                }
            }
        }

        // Detached thin curved grey halo arc outside the emblem (radius 44..45, right quadrant)
        for (int y = 24; y < 104; ++y) {
            for (int x = 80; x < 118; ++x) {
                const int dx = x - 64;
                const int dy = y - 64;
                const int r2 = dx * dx + dy * dy;
                if (r2 >= 44 * 44 && r2 <= 45 * 45) {
                    img.setPixelColor(x, y, QColor(145, 150, 160, 255));
                }
            }
        }

        // Tiny stray speckle at (15, 15)
        for (int y = 14; y <= 16; ++y) {
            for (int x = 14; x <= 16; ++x) {
                img.setPixelColor(x, y, QColor(180, 185, 195, 255));
            }
        }

        const QImage out = SdCppBackend::applyBorderConnectedBgRemoval(img);
        QCOMPARE(qAlpha(out.pixel(64, 64)), 255); // main emblem preserved
        QCOMPARE(qAlpha(out.pixel(15, 15)), 0);   // stray speckle removed
        QCOMPARE(qAlpha(out.pixel(108, 64)), 0);  // detached thin halo arc removed
    }

    void testBorderBgRemovalClearsEnclosedWhitePocketsPreservingSpecularDot()
    {
        // Pure white studio backdrop with a closed metallic-blue ring (outer R=44, inner R=22)
        // enclosing a trapped white negative-space pocket at the center, plus a tiny 2x2 white
        // specular highlight dot on the ring itself at (64, 32).
        QImage img(128, 128, QImage::Format_ARGB32);
        img.fill(QColor(255, 255, 255, 255));

        for (int y = 0; y < 128; ++y) {
            for (int x = 0; x < 128; ++x) {
                const int dx = x - 64;
                const int dy = y - 64;
                const int d2 = dx * dx + dy * dy;
                if (d2 <= 44 * 44 && d2 >= 22 * 22) {
                    img.setPixelColor(x, y, QColor(24, 96, 220, 255));
                }
            }
        }
        // Tiny 2x2 specular glare dot on the top arc of the ring (area = 4 < minPocketArea)
        img.setPixelColor(64, 32, QColor(255, 255, 255, 255));
        img.setPixelColor(65, 32, QColor(255, 255, 255, 255));
        img.setPixelColor(64, 33, QColor(255, 255, 255, 255));
        img.setPixelColor(65, 33, QColor(255, 255, 255, 255));

        const QImage out = SdCppBackend::applyBorderConnectedBgRemoval(img);
        QCOMPARE(qAlpha(out.pixel(4, 4)), 0);     // exterior white removed
        QCOMPARE(qAlpha(out.pixel(64, 64)), 0);   // enclosed white pocket inside ring removed
        QCOMPARE(qAlpha(out.pixel(64, 96)), 255); // blue ring preserved
        QCOMPARE(qAlpha(out.pixel(64, 32)), 255); // tiny specular glare dot preserved
    }

    void testZepicaDesignerSelectiveRecolorCompositeAndIconPack()
    {
        ZepicaDesigner designer;

        // Base image: pure blue ring pixel at (10,10) + center teal pixel at (64,64)
        QImage base(128, 128, QImage::Format_ARGB32);
        base.fill(Qt::transparent);
        base.setPixelColor(10, 10, QColor(0, 90, 255, 255));  // pure ZCI blue (~219 deg)
        base.setPixelColor(64, 64, QColor(0, 220, 210, 255)); // center teal (~177 deg)
        designer.setBaseImageForTesting(base);

        // Apply selective center teal hue shift (-30 deg -> emerald) + darken gamma
        designer.setSelectiveColorRange(QStringLiteral("Merkez Turkuaz/Camgöbeği"));
        designer.setHueShiftDeg(-30);
        designer.setGamma(1.5);

        const QImage rendered = designer.renderFullComposite();
        QVERIFY(!rendered.isNull());
        // Outer blue pixel MUST stay untouched
        QCOMPARE(rendered.pixelColor(10, 10), QColor(0, 90, 255, 255));
        // Center teal pixel MUST shift toward emerald green (green > blue)
        const QColor centerCol = rendered.pixelColor(64, 64);
        QVERIFY(centerCol.green() > centerCol.blue() + 20);

        // Export hicolor icon pack (512/256/128/64)
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(designer.exportHicolorIconPack(dir.path(), QStringLiteral("zethropol-test-icon")));
        QVERIFY(QFile::exists(QDir(dir.path()).filePath(QStringLiteral("zethropol-test-icon.png"))));
        QVERIFY(QFile::exists(QDir(dir.path()).filePath(QStringLiteral("zethropol-test-icon-256.png"))));
        QVERIFY(QFile::exists(QDir(dir.path()).filePath(QStringLiteral("zethropol-test-icon-128.png"))));
        QVERIFY(QFile::exists(QDir(dir.path()).filePath(QStringLiteral("zethropol-test-icon-64.png"))));
    }

    void testKontextReferencePromptAndWhiteCanvasFlattening()
    {
        // 1) Help parser detects --guidance flag for FLUX.1 Kontext
        const SdCppCliContract cli = SdCppBackend::parseHelpOutput(
            QStringLiteral("--diffusion-model -p -o -W -H --steps --cfg-scale --guidance --ref-image --seed"));
        QVERIFY(cli.validSignature);
        QVERIFY(cli.hasGuidanceFlag);
        QVERIFY(cli.hasRefImageFlag);

        // 2) Nano-Banana-style structured reference prompt for 3D logos
        const StyleProfile logoProfile = resolveStyleProfile(StyleMode::Photorealistic, QStringLiteral("photo-logo-3d"));
        const QString prompt = SdCppBackend::buildKontextReferencePrompt(
            QStringLiteral("add an emerald crystal flame emblem in the center"), logoProfile, true);
        QVERIFY(prompt.contains(QStringLiteral("Using the reference logo")));
        QVERIFY(prompt.contains(QStringLiteral("emerald crystal flame emblem")));
        QVERIFY(prompt.contains(QStringLiteral("#FFFFFF")));
        QVERIFY(prompt.contains(QStringLiteral("no text")));

        // 3) Transparent base logo touching edges gets flattened onto pure white canvas with clean margin
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QImage transparentBase(128, 128, QImage::Format_ARGB32);
        transparentBase.fill(QColor(0, 0, 0, 0)); // hidden black RGB under alpha
        for (int y = 2; y < 126; ++y) {
            for (int x = 2; x < 126; ++x) {
                if (x >= 40 && x <= 88 && y >= 40 && y <= 88) {
                    transparentBase.setPixelColor(x, y, QColor(18, 110, 235, 255));
                }
            }
        }
        // Touch top border to exercise 6% safety padding
        transparentBase.setPixelColor(64, 1, QColor(18, 110, 235, 255));
        const QString srcPath = QDir(dir.path()).filePath(QStringLiteral("base_logo.png"));
        QVERIFY(transparentBase.save(srcPath, "PNG"));

        const QString preparedPath = SdCppBackend::prepareReferenceImageForKontext(srcPath, dir.path());
        QVERIFY(preparedPath != srcPath);
        QImage prepared(preparedPath);
        QVERIFY(!prepared.isNull());
        QCOMPARE(prepared.pixelColor(0, 0), QColor(255, 255, 255));
        QCOMPARE(prepared.pixelColor(64, 0), QColor(255, 255, 255));
        // Center blue emblem preserved
        const QColor center = prepared.pixelColor(64, 64);
        QVERIFY(center.blue() > 200 && center.red() < 60);
    }

    void testManualFluxEnforcesCfgOneAndSchnellStepsAndRawProfile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString unetRel = QStringLiteral("flux1-schnell-Q4_K_S.gguf");
        const QString licRel = QStringLiteral("apache-2.0-license.txt");
        writeValidGgufFile(dir.filePath(unetRel));
        {
            QFile lf(dir.filePath(licRel));
            QVERIFY(lf.open(QIODevice::WriteOnly));
            lf.write("Apache-2.0 test license");
        }

        ModelCatalogEntry fluxModel;
        fluxModel.modelId = QStringLiteral("flux1-schnell");
        fluxModel.displayName = QStringLiteral("FLUX.1 [schnell] GGUF");
        fluxModel.modelFamily = QStringLiteral("flux");
        fluxModel.expectedFiles = {unetRel};
        fluxModel.licenseFile = licRel;
        fluxModel.backendRequirements = {QStringLiteral("sdcpp")};
        fluxModel.supportedTaskTypes = {QStringLiteral("txt2img")};
        fluxModel.installationStatus = ModelInstallationStatus::Ready;
        fluxModel.licenseVerificationStatus = LicenseVerificationStatus::Verified;

        ZepicaEngine engine(dir.path());
        engine.registerSdCppBackend(dir.path(), fakeBinPath(), false, {fluxModel});
        auto backend = std::dynamic_pointer_cast<SdCppBackend>(
            engine.backendRegistry().findBackend(QStringLiteral("sdcpp")));
        QVERIFY(backend != nullptr);
        QVERIFY(waitProbeAsync(*backend));

        GenerationRequest req;
        req.prompt = QStringLiteral("Flat front-facing emblem logo of two muscular forearms");
        req.negativePrompt = QStringLiteral("text, watermark");
        req.mode = StyleMode::Anime;
        req.profileId = QStringLiteral("anime-raw");
        req.width = 1024;
        req.height = 1024;
        req.steps = 28;      // High SDXL-style default in manual mode
        req.cfgScale = 7.0;  // High SDXL-style CFG in manual mode
        req.seed = 12345;
        req.autoRouted = false; // Manual mode!

        const auto plan = ZepicaResourcePlanner::buildExecutionPlan(
            req, fluxModel, engine.backendRegistry(), makeHw(), QStringLiteral("sdcpp"));
        QVERIFY(plan.isValid());

        const QString outPng = dir.filePath(QStringLiteral("flux_manual_out.png"));
        QStringList args;
        QString err;
        QVERIFY2(backend->buildCliArguments(plan, req, fluxModel, outPng, args, nullptr, &err),
                 qPrintable(err));

        const int stepsIdx = args.indexOf(QStringLiteral("--steps"));
        QVERIFY(stepsIdx >= 0 && stepsIdx + 1 < args.size());
        QCOMPARE(args.at(stepsIdx + 1), QStringLiteral("4"));

        const int cfgIdx = args.indexOf(QStringLiteral("--cfg-scale"));
        QVERIFY(cfgIdx >= 0 && cfgIdx + 1 < args.size());
        QCOMPARE(args.at(cfgIdx + 1), QStringLiteral("1.00"));

        // Negative prompt must be omitted for FLUX at cfg 1.00
        QCOMPARE(args.indexOf(QStringLiteral("--negative-prompt")), -1);

        // anime-raw must pass the exact prompt without hidden style prefix
        const int promptIdx = args.indexOf(QStringLiteral("--prompt"));
        QVERIFY(promptIdx >= 0 && promptIdx + 1 < args.size());
        QCOMPARE(args.at(promptIdx + 1), req.prompt);
    }
};

QTEST_MAIN(SdCppBackendTest)
#include "SdCppBackendTest.moc"
