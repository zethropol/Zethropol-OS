#include "IZepicaBackend.h"
#include "IZepicaHardwareProbe.h"
#include "LinuxHardwareProbe.h"
#include "ZepicaBackendRegistry.h"
#include "ZepicaResourcePlanner.h"

#include <QtTest>

using namespace zethropol::zepica;

namespace {

class FakeBackend : public IZepicaBackend {
public:
    QString id;
    QString name;
    BackendProbeResult probeRes;
    QVector<BackendDeviceDescriptor> devices;
    BackendCapabilities caps;
    ResourceEstimateBreakdown est;
    bool compatible = true;
    QString incompatReason;

    QString backendId() const override { return id; }
    QString displayName() const override { return name; }
    BackendProbeResult probe() const override { return probeRes; }
    QVector<BackendDeviceDescriptor> discoverDevices() const override { return devices; }
    BackendCapabilities capabilities() const override { return caps; }

    bool validateModelCompatibility(const ModelCatalogEntry &,
                                    const GenerationRequest &,
                                    const BackendDeviceDescriptor &,
                                    QString *reasonOut) const override
    {
        if (!compatible && reasonOut) *reasonOut = incompatReason;
        return compatible;
    }

    ResourceEstimateBreakdown estimatedResourceUsage(const ModelCatalogEntry &,
                                                     const GenerationRequest &,
                                                     const BackendDeviceDescriptor &) const override
    {
        return est;
    }
};

GenerationRequest makeSampleRequest()
{
    GenerationRequest req;
    req.prompt = QStringLiteral("Neon anime cityscape");
    req.width = 768;
    req.height = 512;
    req.steps = 28;
    return req;
}

ModelCatalogEntry makeSampleModel()
{
    ModelCatalogEntry m;
    m.modelId = QStringLiteral("sample-sdxl");
    m.modelFamily = QStringLiteral("sdxl");
    m.supportedTaskTypes = {QStringLiteral("txt2img")};
    return m;
}

ResourceEstimateBreakdown makeEstimate(qint64 weightsMb, qint64 encVaeMb, qint64 actMb)
{
    ResourceEstimateBreakdown e;
    e.modelWeightsMb = weightsMb;
    e.textEncoderAndVaeMb = encVaeMb;
    e.activationsAndWorkspaceMb = actMb;
    e.safetyHeadroomMb = 1024;
    return e;
}

} // namespace

class ZepicaPlanningTest : public QObject {
    Q_OBJECT

private slots:
    void testMeminfoParsingAndSafeUnknownStates()
    {
        const MemoryInfo parsed = LinuxHardwareProbe::parseMeminfo(
            QStringLiteral("MemTotal:       32768000 kB\nMemAvailable:   16384000 kB\n"));
        QCOMPARE(parsed.totalRamMb, qint64(32000));
        QCOMPARE(parsed.availableRamMb, qint64(16000));

        const MemoryInfo missing = LinuxHardwareProbe::parseMeminfo(
            QStringLiteral("MemTotal: 1024 kB\nSwapTotal: 2048 kB\n"));
        QCOMPARE(missing.totalRamMb, qint64(1));
        QCOMPARE(missing.availableRamMb, qint64(-1));

        const MemoryInfo corrupt = LinuxHardwareProbe::parseMeminfo(
            QStringLiteral("MemTotal: not-a-number kB\nMemAvailable: 12 bananas\n"));
        QCOMPARE(corrupt.totalRamMb, qint64(-1));
        QCOMPARE(corrupt.availableRamMb, qint64(-1));
    }

    void testCpuOnlyRequiresExplicitCpuFallback()
    {
        HardwareProfile hw;
        hw.memory.totalRamMb = 32768;
        hw.memory.availableRamMb = 16384;

        auto b = std::make_shared<FakeBackend>();
        b->id = QStringLiteral("fake-cpu");
        b->probeRes = {CapabilityState::Available, QStringLiteral("1.0"), QStringLiteral("ok")};
        b->caps.supportsCpu = true;
        b->est = makeEstimate(4096, 1024, 1024); // total = 7168 MB

        BackendDeviceDescriptor cpuDev;
        cpuDev.backendId = b->id;
        cpuDev.stableDeviceId = QStringLiteral("cpu:host");
        cpuDev.sessionDeviceIndex = 0;
        cpuDev.name = QStringLiteral("Host CPU");
        cpuDev.capabilityState = CapabilityState::Available;
        cpuDev.isCpuDevice = true;
        b->devices = {cpuDev};

        ZepicaBackendRegistry reg;
        reg.registerBackend(b);

        // Without allowCpuFallback -> no GPU found
        const GenerationExecutionPlan blocked = ZepicaResourcePlanner::buildExecutionPlan(
            makeSampleRequest(), makeSampleModel(), reg, hw, QStringLiteral("auto"), {}, false);
        QVERIFY(!blocked.isValid());

        // With allowCpuFallback=true -> valid CpuOnly plan
        const GenerationExecutionPlan allowed = ZepicaResourcePlanner::buildExecutionPlan(
            makeSampleRequest(), makeSampleModel(), reg, hw, QStringLiteral("auto"), {}, true);
        QVERIFY(allowed.isValid());
        QCOMPARE(allowed.offloadPolicy(), OffloadPolicy::CpuOnly);
        QCOMPARE(allowed.resourceOutcome(), ResourceCheckOutcome::Compatible);
        QCOMPARE(allowed.measuredPeakVramMb(), -1);
    }

    void testSingleGpuAndHybridCpuOffload()
    {
        HardwareProfile hw;
        hw.memory.totalRamMb = 32768;
        hw.memory.availableRamMb = 20000;

        auto b = std::make_shared<FakeBackend>();
        b->id = QStringLiteral("fake-single-gpu");
        b->probeRes = {CapabilityState::Available, QStringLiteral("1.0"), QStringLiteral("ok")};
        b->caps.supportsGpu = true;
        b->caps.supportsOffload = true;
        b->est = makeEstimate(4096, 1024, 1024); // 7168 MB

        BackendDeviceDescriptor gpu;
        gpu.backendId = b->id;
        gpu.stableDeviceId = QStringLiteral("pci:0000:03:00.0");
        gpu.deviceIdentitySource = DeviceIdentitySource::PciBdf;
        gpu.identityConfidence = IdentityConfidence::High;
        gpu.sessionDeviceIndex = 0;
        gpu.name = QStringLiteral("Single GPU 12GB");
        gpu.totalVramMb = 12288;
        gpu.availableVramMb = 10000;
        gpu.capabilityState = CapabilityState::Available;
        b->devices = {gpu};

        ZepicaBackendRegistry reg;
        reg.registerBackend(b);

        // Single GPU with sufficient VRAM -> GpuOnly
        const GenerationExecutionPlan gpuOnly = ZepicaResourcePlanner::buildExecutionPlan(
            makeSampleRequest(), makeSampleModel(), reg, hw);
        QVERIFY(gpuOnly.isValid());
        QCOMPARE(gpuOnly.backendId(), QStringLiteral("fake-single-gpu"));
        QCOMPARE(gpuOnly.offloadPolicy(), OffloadPolicy::GpuOnly);
        QCOMPARE(gpuOnly.resourceOutcome(), ResourceCheckOutcome::Compatible);

        // Lower GPU VRAM below estimate while RAM is sufficient and supportsOffload=true -> HybridCpuOffload
        b->devices[0].availableVramMb = 4096;
        const GenerationExecutionPlan hybrid = ZepicaResourcePlanner::buildExecutionPlan(
            makeSampleRequest(), makeSampleModel(), reg, hw);
        QVERIFY(hybrid.isValid());
        QCOMPARE(hybrid.offloadPolicy(), OffloadPolicy::HybridCpuOffload);
        QCOMPARE(hybrid.resourceOutcome(), ResourceCheckOutcome::Compatible);
    }

    void testMultiGpuDeterministicSelectionAndUnsupportedGpuIgnored()
    {
        HardwareProfile hw;
        hw.memory.totalRamMb = 32768;
        hw.memory.availableRamMb = 20000;

        auto b = std::make_shared<FakeBackend>();
        b->id = QStringLiteral("fake-gpu");
        b->probeRes = {CapabilityState::Available, QStringLiteral("1.0"), QStringLiteral("ok")};
        b->caps.supportsGpu = true;
        b->est = makeEstimate(4096, 1024, 1024); // 7168 MB

        BackendDeviceDescriptor unsupported;
        unsupported.backendId = b->id;
        unsupported.stableDeviceId = QStringLiteral("pci:0000:01:00.0");
        unsupported.deviceIdentitySource = DeviceIdentitySource::PciBdf;
        unsupported.identityConfidence = IdentityConfidence::High;
        unsupported.sessionDeviceIndex = 0;
        unsupported.name = QStringLiteral("Huge Unsupported GPU");
        unsupported.totalVramMb = 24576;
        unsupported.availableVramMb = 22000;
        unsupported.capabilityState = CapabilityState::Unsupported;

        BackendDeviceDescriptor gpuA;
        gpuA.backendId = b->id;
        gpuA.stableDeviceId = QStringLiteral("uuid:gpu-a");
        gpuA.deviceIdentitySource = DeviceIdentitySource::ApiDeviceUuid;
        gpuA.identityConfidence = IdentityConfidence::High;
        gpuA.sessionDeviceIndex = 1;
        gpuA.name = QStringLiteral("GPU A 12GB");
        gpuA.totalVramMb = 12288;
        gpuA.availableVramMb = 10000;
        gpuA.capabilityState = CapabilityState::Available;

        BackendDeviceDescriptor gpuB;
        gpuB.backendId = b->id;
        gpuB.stableDeviceId = QStringLiteral("pci:0000:02:00.0");
        gpuB.deviceIdentitySource = DeviceIdentitySource::PciBdf;
        gpuB.identityConfidence = IdentityConfidence::High;
        gpuB.sessionDeviceIndex = 2;
        gpuB.name = QStringLiteral("GPU B 16GB");
        gpuB.totalVramMb = 16384;
        gpuB.availableVramMb = 14000;
        gpuB.capabilityState = CapabilityState::Available;

        b->devices = {unsupported, gpuA, gpuB};

        ZepicaBackendRegistry reg;
        reg.registerBackend(b);

        // Must ignore unsupported 24GB GPU and pick compatible 16GB GPU B deterministically
        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeSampleRequest(), makeSampleModel(), reg, hw);
        QVERIFY(plan.isValid());
        QCOMPARE(plan.device().stableDeviceId, QStringLiteral("pci:0000:02:00.0"));
        QCOMPARE(plan.device().sessionDeviceIndex, 2);
        QVERIFY(!plan.selectionReason().isEmpty());

        // Session index changes between runs (gpuA moves from 1 -> 0), stableDeviceId + source still matches gpuA
        b->devices[1].sessionDeviceIndex = 0;
        b->devices[2].sessionDeviceIndex = 1;
        const GenerationExecutionPlan pinned = ZepicaResourcePlanner::buildExecutionPlan(
            makeSampleRequest(), makeSampleModel(), reg, hw, QStringLiteral("auto"),
            PersistentDevicePreference{QStringLiteral("uuid:gpu-a"), DeviceIdentitySource::ApiDeviceUuid});
        QVERIFY(pinned.isValid());
        QCOMPARE(pinned.device().stableDeviceId, QStringLiteral("uuid:gpu-a"));
        QCOMPARE(pinned.device().sessionDeviceIndex, 0);

        // Same raw ID string with Unknown identity source must be rejected
        const GenerationExecutionPlan unknownSource = ZepicaResourcePlanner::buildExecutionPlan(
            makeSampleRequest(), makeSampleModel(), reg, hw, QStringLiteral("auto"),
            PersistentDevicePreference{QStringLiteral("uuid:gpu-a"), DeviceIdentitySource::Unknown});
        QVERIFY(!unknownSource.isValid());
        QCOMPARE(unknownSource.resourceOutcome(), ResourceCheckOutcome::Incompatible);

        // Same raw ID string with mismatched DeviceIdentitySource must be rejected
        const GenerationExecutionPlan wrongSource = ZepicaResourcePlanner::buildExecutionPlan(
            makeSampleRequest(), makeSampleModel(), reg, hw, QStringLiteral("auto"),
            PersistentDevicePreference{QStringLiteral("uuid:gpu-a"), DeviceIdentitySource::PciBdf});
        QVERIFY(!wrongSource.isValid());
    }

    void testPersistentIdentityRejectsUnknownOrLowConfidenceDevice()
    {
        HardwareProfile hw;
        hw.memory.totalRamMb = 16384;
        hw.memory.availableRamMb = 12000;

        auto b = std::make_shared<FakeBackend>();
        b->id = QStringLiteral("fake-low-conf");
        b->probeRes = {CapabilityState::Available, QStringLiteral("1.0"), QStringLiteral("ok")};
        b->est = makeEstimate(2048, 512, 512);

        BackendDeviceDescriptor lowConfDev;
        lowConfDev.backendId = b->id;
        lowConfDev.stableDeviceId = QStringLiteral("gpu-0");
        lowConfDev.deviceIdentitySource = DeviceIdentitySource::Unknown;
        lowConfDev.identityConfidence = IdentityConfidence::Unknown;
        lowConfDev.sessionDeviceIndex = 0;
        lowConfDev.totalVramMb = 8192;
        lowConfDev.availableVramMb = 7000;
        lowConfDev.capabilityState = CapabilityState::Available;
        b->devices = {lowConfDev};

        ZepicaBackendRegistry reg;
        reg.registerBackend(b);

        // Must NOT match persistent preferredStableDeviceId when device source/confidence is Unknown
        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeSampleRequest(), makeSampleModel(), reg, hw, QStringLiteral("auto"),
            PersistentDevicePreference{QStringLiteral("gpu-0"), DeviceIdentitySource::PciBdf});
        QVERIFY(!plan.isValid());
    }

    void testUnknownVramAndUnknownIdentityNotTreatedAsCompatible()
    {
        HardwareProfile hw;
        hw.memory.totalRamMb = 16384;
        hw.memory.availableRamMb = 12000;

        auto b = std::make_shared<FakeBackend>();
        b->id = QStringLiteral("fake-unknown");
        b->probeRes = {CapabilityState::Available, QStringLiteral("1.0"), QStringLiteral("ok")};
        b->est = makeEstimate(4096, 1024, 1024);

        BackendDeviceDescriptor unknownVramDev;
        unknownVramDev.backendId = b->id;
        unknownVramDev.stableDeviceId = QStringLiteral("Unknown");
        unknownVramDev.deviceIdentitySource = DeviceIdentitySource::Unknown;
        unknownVramDev.identityConfidence = IdentityConfidence::Unknown;
        unknownVramDev.sessionDeviceIndex = 0;
        unknownVramDev.name = QStringLiteral("Unknown VRAM GPU");
        unknownVramDev.totalVramMb = -1;
        unknownVramDev.availableVramMb = -1;
        unknownVramDev.capabilityState = CapabilityState::Available;
        b->devices = {unknownVramDev};

        ZepicaBackendRegistry reg;
        reg.registerBackend(b);

        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            makeSampleRequest(), makeSampleModel(), reg, hw);
        // Unknown VRAM must NOT be treated as verified Compatible
        QVERIFY(!plan.isValid());
        QCOMPARE(plan.resourceOutcome(), ResourceCheckOutcome::UnknownResources);
        QCOMPARE(plan.device().stableDeviceId, QStringLiteral("Unknown"));
    }

    void testInsufficientResourcesAndMissingBackendRejected()
    {
        HardwareProfile hw;
        hw.memory.totalRamMb = 8192;
        hw.memory.availableRamMb = 4096;

        auto b = std::make_shared<FakeBackend>();
        b->id = QStringLiteral("fake-small");
        b->probeRes = {CapabilityState::Available, QStringLiteral("1.0"), QStringLiteral("ok")};
        b->caps.supportsGpu = true;
        b->caps.supportsOffload = false;
        b->est = makeEstimate(6144, 1024, 1024); // 9216 MB

        BackendDeviceDescriptor smallGpu;
        smallGpu.backendId = b->id;
        smallGpu.stableDeviceId = QStringLiteral("pci:0000:01:00.0");
        smallGpu.deviceIdentitySource = DeviceIdentitySource::PciBdf;
        smallGpu.identityConfidence = IdentityConfidence::High;
        smallGpu.sessionDeviceIndex = 0;
        smallGpu.totalVramMb = 4096;
        smallGpu.availableVramMb = 3500;
        smallGpu.capabilityState = CapabilityState::Available;
        b->devices = {smallGpu};

        ZepicaBackendRegistry reg;
        reg.registerBackend(b);

        const GenerationExecutionPlan oomPlan = ZepicaResourcePlanner::buildExecutionPlan(
            makeSampleRequest(), makeSampleModel(), reg, hw);
        QVERIFY(!oomPlan.isValid());
        QCOMPARE(oomPlan.resourceOutcome(), ResourceCheckOutcome::InsufficientResources);

        const GenerationExecutionPlan missingBackend = ZepicaResourcePlanner::buildExecutionPlan(
            makeSampleRequest(), makeSampleModel(), reg, hw, QStringLiteral("nonexistent-backend"));
        QVERIFY(!missingBackend.isValid());
        QCOMPARE(missingBackend.resourceOutcome(), ResourceCheckOutcome::Incompatible);
    }

    void testComputeApiLibraryPresenceClassification()
    {
        // 1. Library found -> Available (even without helper tool)
        LibraryProbeStats foundStats;
        foundStats.libraryFound = true;
        foundStats.dynamicLoaderChecked = true;
        foundStats.discoveredSearchPaths = 2;
        foundStats.verifiedSearchPaths = 2;
        QCOMPARE(LinuxHardwareProbe::classifyLibraryPresence(foundStats), CapabilityState::Available);

        // 2. All discovered search paths reliably verified, no library, no helper tool -> Unavailable
        LibraryProbeStats reliableAbsent;
        reliableAbsent.libraryFound = false;
        reliableAbsent.helperToolFound = false;
        reliableAbsent.dynamicLoaderChecked = true;
        reliableAbsent.discoveredSearchPaths = 3;
        reliableAbsent.verifiedSearchPaths = 3;
        reliableAbsent.unreadableSearchPaths = 0;
        QCOMPARE(LinuxHardwareProbe::classifyLibraryPresence(reliableAbsent), CapabilityState::Unavailable);

        // 3. Only one search path verified, others unreadable/uncertain -> Unknown
        LibraryProbeStats partialCheck;
        partialCheck.libraryFound = false;
        partialCheck.helperToolFound = false;
        partialCheck.dynamicLoaderChecked = true;
        partialCheck.discoveredSearchPaths = 3;
        partialCheck.verifiedSearchPaths = 1;
        partialCheck.unreadableSearchPaths = 2;
        QCOMPARE(LinuxHardwareProbe::classifyLibraryPresence(partialCheck), CapabilityState::Unknown);

        // 4. Helper tool present without loadable library -> Unknown
        LibraryProbeStats toolOnly;
        toolOnly.libraryFound = false;
        toolOnly.helperToolFound = true;
        toolOnly.dynamicLoaderChecked = true;
        toolOnly.discoveredSearchPaths = 3;
        toolOnly.verifiedSearchPaths = 3;
        QCOMPARE(LinuxHardwareProbe::classifyLibraryPresence(toolOnly), CapabilityState::Unknown);

        // 5. Search paths cannot be discovered -> Unknown
        LibraryProbeStats noPaths;
        noPaths.libraryFound = false;
        noPaths.helperToolFound = false;
        noPaths.dynamicLoaderChecked = true;
        noPaths.discoveredSearchPaths = 0;
        noPaths.verifiedSearchPaths = 0;
        QCOMPARE(LinuxHardwareProbe::classifyLibraryPresence(noPaths), CapabilityState::Unknown);
    }

    void testLinuxHardwareProbeRunsSafelyWithoutAssumptions()
    {
        LinuxHardwareProbe probe;
        const HardwareProfile hw = probe.detect();
        QVERIFY(!hw.cpu.architecture.isEmpty());
        QCOMPARE(hw.computeApis.cpu, CapabilityState::Available);
        QVERIFY(hw.computeApis.openCl == CapabilityState::Available
                || hw.computeApis.openCl == CapabilityState::Unavailable
                || hw.computeApis.openCl == CapabilityState::Unknown);
        QVERIFY(hw.computeApis.vulkan == CapabilityState::Available
                || hw.computeApis.vulkan == CapabilityState::Unavailable
                || hw.computeApis.vulkan == CapabilityState::Unknown);
    }
};

QTEST_GUILESS_MAIN(ZepicaPlanningTest)
#include "ZepicaPlanningTest.moc"
