#pragma once

#include "IZepicaBackend.h"
#include "IZepicaHardwareProbe.h"
#include "ZepicaBackendRegistry.h"

#include <QString>

namespace zethropol::zepica {

enum class OffloadPolicy {
    GpuOnly = 0,
    HybridCpuOffload = 1,
    CpuOnly = 2,
    None = 3
};

enum class ResourceCheckOutcome {
    Compatible = 0,
    InsufficientResources = 1,
    UnknownResources = 2,
    Incompatible = 3
};

struct ResourceEvaluation {
    ResourceCheckOutcome outcome = ResourceCheckOutcome::UnknownResources;
    OffloadPolicy offloadPolicy = OffloadPolicy::None;
    QString detail;
};

class GenerationExecutionPlan {
public:
    GenerationExecutionPlan() = default;

    bool isValid() const { return m_valid; }
    const QString &backendId() const { return m_backendId; }
    const QString &modelId() const { return m_modelId; }
    const QString &modelVersion() const { return m_modelVersion; }
    const BackendDeviceDescriptor &device() const { return m_device; }
    OffloadPolicy offloadPolicy() const { return m_offloadPolicy; }
    ResourceCheckOutcome resourceOutcome() const { return m_resourceOutcome; }
    const ResourceEstimateBreakdown &estimatedResources() const { return m_estimatedResources; }
    qint64 measuredPeakVramMb() const { return m_measuredPeakVramMb; }
    qint64 measuredPeakRamMb() const { return m_measuredPeakRamMb; }
    const QString &selectionReason() const { return m_selectionReason; }
    const QString &errorMessage() const { return m_errorMessage; }

private:
    friend class ZepicaResourcePlanner;

    bool m_valid = false;
    QString m_backendId;
    QString m_modelId;
    QString m_modelVersion;
    BackendDeviceDescriptor m_device;
    OffloadPolicy m_offloadPolicy = OffloadPolicy::None;
    ResourceCheckOutcome m_resourceOutcome = ResourceCheckOutcome::UnknownResources;
    ResourceEstimateBreakdown m_estimatedResources;
    // Measured values remain -1 until observed at runtime (never mixed with estimates)
    qint64 m_measuredPeakVramMb = -1;
    qint64 m_measuredPeakRamMb = -1;
    QString m_selectionReason;
    QString m_errorMessage;
};

struct PersistentDevicePreference {
    QString stableDeviceId;
    DeviceIdentitySource identitySource = DeviceIdentitySource::Unknown;

    bool isSpecified() const { return !stableDeviceId.trimmed().isEmpty(); }
    bool isValid() const
    {
        const QString id = stableDeviceId.trimmed();
        return !id.isEmpty()
            && id != QStringLiteral("Unknown")
            && identitySource != DeviceIdentitySource::Unknown;
    }
};

class ZepicaResourcePlanner {
public:
    static ResourceEvaluation evaluateResourceFit(const HardwareProfile &hardware,
                                                  const BackendDeviceDescriptor &device,
                                                  const ResourceEstimateBreakdown &estimate,
                                                  bool supportsOffload,
                                                  qint64 otherProcessReserveMb = 0);

    static GenerationExecutionPlan buildExecutionPlan(const GenerationRequest &request,
                                                      const ModelCatalogEntry &model,
                                                      const ZepicaBackendRegistry &registry,
                                                      const HardwareProfile &hardware,
                                                      const QString &preferredBackendId = QString(),
                                                      const PersistentDevicePreference &preferredDevice = {},
                                                      bool allowCpuFallback = false,
                                                      qint64 otherProcessReserveMb = 0);
};

} // namespace zethropol::zepica
