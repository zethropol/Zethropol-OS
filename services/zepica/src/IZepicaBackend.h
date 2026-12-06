#pragma once

#include "IZepicaHardwareProbe.h"
#include "ZepicaModelManager.h"
#include "ZepicaTypes.h"

#include <QImage>
#include <QString>
#include <QStringList>
#include <QVector>

#include <atomic>
#include <functional>

namespace zethropol::zepica {

class GenerationExecutionPlan;

struct DiagnosticRecord {
    QString taskId;
    QString backendId;
    QString modelId;
    QString modelVersion;
    QString modelSha256;
    QString diagnosticLevel = QStringLiteral("normal");
    QStringList redactedArgv;
    QStringList redactionNeedles;
    QByteArray stdoutBytes;
    QByteArray stderrBytes;
    QString startedAt;
    QString finishedAt;
    qint64 durationMs = -1;
    int exitCode = -1;
    QString exitStatus;
    QString terminalReason;
    QString vaeStrategy;
    bool vramReliable = false;
    QString vaeDecisionReason;
    bool memoryPrecheckExceeded = false;
    QString memoryPrecheckDetail;
    bool gpuResetOrDeviceLossDetected = false;
    QString gpuErrorSignal;
    bool pngArtifactValid = false;
    bool truncated = false;
    bool persisted = false;
    QString persistError;
};

QByteArray sanitizeDiagnosticBytes(const QByteArray &input, const QStringList &needles);
QStringList sanitizeDiagnosticArgv(const QStringList &argv);

struct BackendExecutionResult {
    bool success = false;
    bool cancelled = false;
    bool isRealModelInference = false; // True ONLY when all 6 real-inference evidence criteria hold
    bool modelComponentsVerified = false;
    bool inferenceProcessSucceeded = false;
    bool pngArtifactValid = false;
    bool isTestFixture = false;
    QString modelId;
    QString modelVersion;
    QString artifactSha256;
    QString evidenceSource; // "local-verified", "remote-self-attested", "test-fixture", "unknown"
    QByteArray pngBytes;    // Exact validated PNG bytes produced by backend
    QImage image;
    QString errorMessage;
    qint64 peakVramMb = -1;
    qint64 peakRamMb = -1;
    DiagnosticRecord diagnostics;
    bool diagnosticsPersisted = false;
    QString diagnosticsError;
};

enum class DeviceIdentitySource {
    Unknown = 0,
    PciBdf = 1,
    ApiDeviceUuid = 2
};

enum class IdentityConfidence {
    Unknown = 0,
    High = 1
};

struct BackendDeviceDescriptor {
    QString backendId;
    QString stableDeviceId = QStringLiteral("Unknown");
    DeviceIdentitySource deviceIdentitySource = DeviceIdentitySource::Unknown;
    IdentityConfidence identityConfidence = IdentityConfidence::Unknown;
    int sessionDeviceIndex = -1;
    QString vendor = QStringLiteral("Unknown");
    QString name = QStringLiteral("Unknown");
    QString architecture = QStringLiteral("Unknown");
    qint64 totalVramMb = -1;
    qint64 availableVramMb = -1;
    CapabilityState capabilityState = CapabilityState::Unknown;
    bool isCpuDevice = false;
};

struct BackendProbeResult {
    CapabilityState state = CapabilityState::Unknown;
    QString version;
    QString detail;
};

struct BackendCapabilities {
    QStringList supportedModelFormats; // e.g. "safetensors", "gguf", "diffusers"
    QStringList supportedTaskTypes;    // e.g. "txt2img", "img2img"
    bool supportsGpu = false;
    bool supportsCpu = false;
    bool supportsOffload = false;
    bool supportsProgress = false;
    bool supportsCancel = false;
    bool supportsDiagnosticLevel = false;
};

struct ResourceEstimateBreakdown {
    qint64 modelWeightsMb = -1;
    qint64 textEncoderAndVaeMb = -1;
    qint64 activationsAndWorkspaceMb = -1;
    qint64 safetyHeadroomMb = 1024;
    qint64 concurrentTasksMb = 0;

    qint64 totalEstimatedMb() const
    {
        if (modelWeightsMb < 0 || textEncoderAndVaeMb < 0 || activationsAndWorkspaceMb < 0) {
            return -1;
        }
        return modelWeightsMb + textEncoderAndVaeMb + activationsAndWorkspaceMb + safetyHeadroomMb + concurrentTasksMb;
    }
};

class IZepicaBackend {
public:
    virtual ~IZepicaBackend() = default;

    virtual QString backendId() const = 0;
    virtual QString displayName() const = 0;
    virtual BackendProbeResult probe() const = 0;
    virtual QVector<BackendDeviceDescriptor> discoverDevices() const = 0;
    virtual BackendCapabilities capabilities() const = 0;

    virtual bool validateModelCompatibility(const ModelCatalogEntry &model,
                                            const GenerationRequest &request,
                                            const BackendDeviceDescriptor &device,
                                            QString *reasonOut = nullptr) const = 0;

    virtual ResourceEstimateBreakdown estimatedResourceUsage(const ModelCatalogEntry &model,
                                                             const GenerationRequest &request,
                                                             const BackendDeviceDescriptor &device) const = 0;

    // Optional execution hook invoked by ZepicaAsyncRunner on a worker thread (never GUI thread).
    // Backends that do not yet implement real inference return an explicit unsupported error.
    virtual BackendExecutionResult executePlan(const GenerationExecutionPlan &plan,
                                               const GenerationRequest &request,
                                               const std::atomic_bool &cancelRequested,
                                               const std::function<void(int)> &onProgress)
    {
        Q_UNUSED(plan);
        Q_UNUSED(request);
        Q_UNUSED(cancelRequested);
        Q_UNUSED(onProgress);
        BackendExecutionResult res;
        res.success = false;
        res.errorMessage = QStringLiteral("Backend (%1) henüz yürütme (executePlan) desteğine sahip değil.")
                               .arg(backendId());
        return res;
    }
};

QString deviceIdentitySourceToString(DeviceIdentitySource s);

} // namespace zethropol::zepica
