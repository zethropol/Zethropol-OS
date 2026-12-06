#include "ZepicaResourcePlanner.h"

#include <algorithm>

namespace zethropol::zepica {

ResourceEvaluation ZepicaResourcePlanner::evaluateResourceFit(const HardwareProfile &hardware,
                                                              const BackendDeviceDescriptor &device,
                                                              const ResourceEstimateBreakdown &estimate,
                                                              bool supportsOffload,
                                                              qint64 otherProcessReserveMb)
{
    ResourceEvaluation eval;
    if (device.capabilityState != CapabilityState::Available) {
        eval.outcome = ResourceCheckOutcome::Incompatible;
        eval.detail = QStringLiteral("Cihaz kullanılabilir durumda değil (%1).")
                          .arg(capabilityStateToString(device.capabilityState));
        return eval;
    }

    const qint64 baseEstimated = estimate.totalEstimatedMb();
    if (baseEstimated < 0) {
        eval.outcome = ResourceCheckOutcome::UnknownResources;
        eval.detail = QStringLiteral("Model bellek tahmini bilinmiyor.");
        return eval;
    }
    const qint64 requiredMb = baseEstimated + std::max<qint64>(0, otherProcessReserveMb);

    if (device.isCpuDevice) {
        if (hardware.memory.availableRamMb < 0) {
            eval.outcome = ResourceCheckOutcome::UnknownResources;
            eval.offloadPolicy = OffloadPolicy::CpuOnly;
            eval.detail = QStringLiteral("Kullanılabilir sistem RAM bilgisi bilinmiyor.");
            return eval;
        }
        if (hardware.memory.availableRamMb >= requiredMb) {
            eval.outcome = ResourceCheckOutcome::Compatible;
            eval.offloadPolicy = OffloadPolicy::CpuOnly;
            eval.detail = QStringLiteral("CPU RAM bütçesi yeterli (%1 MB >= %2 MB).")
                              .arg(hardware.memory.availableRamMb)
                              .arg(requiredMb);
            return eval;
        }
        eval.outcome = ResourceCheckOutcome::InsufficientResources;
        eval.offloadPolicy = OffloadPolicy::CpuOnly;
        eval.detail = QStringLiteral("Yetersiz sistem RAM (%1 MB < %2 MB).")
                          .arg(hardware.memory.availableRamMb)
                          .arg(requiredMb);
        return eval;
    }

    // GPU device
    if (device.availableVramMb < 0) {
        eval.outcome = ResourceCheckOutcome::UnknownResources;
        eval.offloadPolicy = OffloadPolicy::GpuOnly;
        eval.detail = QStringLiteral("GPU kullanılabilir VRAM bilgisi bilinmiyor; kesin uyumluluk iddia edilemez.");
        return eval;
    }

    if (device.availableVramMb >= requiredMb) {
        eval.outcome = ResourceCheckOutcome::Compatible;
        eval.offloadPolicy = OffloadPolicy::GpuOnly;
        eval.detail = QStringLiteral("GPU VRAM bütçesi yeterli (%1 MB >= %2 MB).")
                          .arg(device.availableVramMb)
                          .arg(requiredMb);
        return eval;
    }

    if (supportsOffload && hardware.memory.availableRamMb >= requiredMb) {
        eval.outcome = ResourceCheckOutcome::Compatible;
        eval.offloadPolicy = OffloadPolicy::HybridCpuOffload;
        eval.detail = QStringLiteral("GPU VRAM yetersiz (%1 MB), hibrit CPU offload ile sistem RAM yeterli (%2 MB >= %3 MB).")
                          .arg(device.availableVramMb)
                          .arg(hardware.memory.availableRamMb)
                          .arg(requiredMb);
        return eval;
    }

    eval.outcome = ResourceCheckOutcome::InsufficientResources;
    eval.offloadPolicy = OffloadPolicy::GpuOnly;
    eval.detail = QStringLiteral("Yetersiz GPU VRAM (%1 MB < %2 MB).").arg(device.availableVramMb).arg(requiredMb);
    return eval;
}

GenerationExecutionPlan ZepicaResourcePlanner::buildExecutionPlan(const GenerationRequest &request,
                                                                  const ModelCatalogEntry &model,
                                                                  const ZepicaBackendRegistry &registry,
                                                                  const HardwareProfile &hardware,
                                                                  const QString &preferredBackendId,
                                                                  const PersistentDevicePreference &preferredDevice,
                                                                  bool allowCpuFallback,
                                                                  qint64 otherProcessReserveMb)
{
    GenerationExecutionPlan plan;
    plan.m_modelId = model.modelId;

    QString reqErr;
    if (!validateRequest(request, &reqErr)) {
        plan.m_errorMessage = reqErr;
        plan.m_resourceOutcome = ResourceCheckOutcome::Incompatible;
        return plan;
    }

    const bool hasPreferredDevice = preferredDevice.isSpecified();
    if (hasPreferredDevice && !preferredDevice.isValid()) {
        plan.m_valid = false;
        plan.m_resourceOutcome = ResourceCheckOutcome::Incompatible;
        plan.m_errorMessage = QStringLiteral(
            "Kalıcı cihaz kimliği için geçerli stableDeviceId ve DeviceIdentitySource (PciBdf/ApiDeviceUuid) zorunludur.");
        return plan;
    }

    QVector<std::shared_ptr<IZepicaBackend>> candidates;
    const QString wantedBackend = preferredBackendId.trimmed();
    if (!wantedBackend.isEmpty() && wantedBackend.compare(QStringLiteral("auto"), Qt::CaseInsensitive) != 0) {
        auto b = registry.findBackend(wantedBackend);
        if (!b) {
            plan.m_errorMessage = QStringLiteral("İstenen backend bulunamadı: %1").arg(wantedBackend);
            plan.m_resourceOutcome = ResourceCheckOutcome::Incompatible;
            return plan;
        }
        candidates.push_back(b);
    } else {
        candidates = registry.allBackends();
    }

    if (candidates.isEmpty()) {
        plan.m_errorMessage = QStringLiteral("Kayıtlı inference backend bulunamadı.");
        plan.m_resourceOutcome = ResourceCheckOutcome::Incompatible;
        return plan;
    }

    struct CandidateChoice {
        QString backendId;
        BackendDeviceDescriptor device;
        ResourceEvaluation eval;
        ResourceEstimateBreakdown est;
        int rankScore = 0;
    };
    QVector<CandidateChoice> validChoices;
    QString lastFailureReason;
    ResourceCheckOutcome lastOutcome = ResourceCheckOutcome::Incompatible;

    const QString trimmedPreferredDevice = preferredDevice.stableDeviceId.trimmed();

    for (const auto &backend : candidates) {
        if (!backend) continue;

        // Enforce model.backendRequirements as an "at least one matching backend" allow-list.
        // An empty backendRequirements list preserves legacy behavior (no backend ID restriction).
        if (!model.backendRequirements.isEmpty()
            && !model.backendRequirements.contains(backend->backendId(), Qt::CaseInsensitive)) {
            lastFailureReason = QStringLiteral("Backend (%1) modelin gereksinim listesinde (%2) yer almıyor.")
                                    .arg(backend->backendId(), model.backendRequirements.join(QStringLiteral(", ")));
            continue;
        }

        const BackendProbeResult pr = backend->probe();
        if (pr.state != CapabilityState::Available) {
            lastFailureReason = QStringLiteral("Backend (%1) kullanılamıyor: %2")
                                    .arg(backend->backendId(), pr.detail);
            continue;
        }

        const BackendCapabilities caps = backend->capabilities();
        const QVector<BackendDeviceDescriptor> devices = backend->discoverDevices();
        for (const BackendDeviceDescriptor &dev : devices) {
            if (hasPreferredDevice) {
                if (dev.deviceIdentitySource == DeviceIdentitySource::Unknown
                    || dev.identityConfidence != IdentityConfidence::High) {
                    continue;
                }
                if (dev.deviceIdentitySource != preferredDevice.identitySource) {
                    continue;
                }
                if (dev.stableDeviceId != trimmedPreferredDevice) {
                    continue;
                }
            }
            if (dev.isCpuDevice && !allowCpuFallback && !hasPreferredDevice) {
                // Skip CPU unless explicitly allowed or selected
                continue;
            }
            if (dev.capabilityState != CapabilityState::Available) {
                lastFailureReason = QStringLiteral("Cihaz (%1) backend (%2) tarafından desteklenmiyor.")
                                        .arg(dev.name, backend->backendId());
                continue;
            }

            QString compatErr;
            if (!backend->validateModelCompatibility(model, request, dev, &compatErr)) {
                lastFailureReason = compatErr;
                continue;
            }

            const ResourceEstimateBreakdown est = backend->estimatedResourceUsage(model, request, dev);
            const ResourceEvaluation eval = evaluateResourceFit(
                hardware, dev, est, caps.supportsOffload, otherProcessReserveMb);

            if (eval.outcome == ResourceCheckOutcome::InsufficientResources) {
                lastOutcome = ResourceCheckOutcome::InsufficientResources;
                lastFailureReason = eval.detail;
                continue;
            }
            if (eval.outcome == ResourceCheckOutcome::Incompatible) {
                lastFailureReason = eval.detail;
                continue;
            }

            // Rank deterministically: Compatible > UnknownResources, GPU > Hybrid > CPU, known VRAM tie-breaker
            int score = 0;
            if (eval.outcome == ResourceCheckOutcome::Compatible) score += 1000;
            else if (eval.outcome == ResourceCheckOutcome::UnknownResources) score += 500;
            if (eval.offloadPolicy == OffloadPolicy::GpuOnly) score += 300;
            else if (eval.offloadPolicy == OffloadPolicy::HybridCpuOffload) score += 150;
            else if (eval.offloadPolicy == OffloadPolicy::CpuOnly) score += 50;
            if (dev.identityConfidence == IdentityConfidence::High) score += 20;

            validChoices.push_back(CandidateChoice{backend->backendId(), dev, eval, est, score});
        }
    }

    if (validChoices.isEmpty()) {
        plan.m_valid = false;
        plan.m_resourceOutcome = lastOutcome;
        plan.m_errorMessage = lastFailureReason.isEmpty()
            ? QStringLiteral("Uygun backend/cihaz kombinasyonu bulunamadı.")
            : lastFailureReason;
        return plan;
    }

    std::stable_sort(validChoices.begin(), validChoices.end(),
                     [](const CandidateChoice &a, const CandidateChoice &b) {
        if (a.rankScore != b.rankScore) return a.rankScore > b.rankScore;
        if (a.device.availableVramMb != b.device.availableVramMb) {
            return a.device.availableVramMb > b.device.availableVramMb;
        }
        return a.device.stableDeviceId < b.device.stableDeviceId;
    });

    const CandidateChoice &best = validChoices.first();
    plan.m_valid = (best.eval.outcome == ResourceCheckOutcome::Compatible);
    plan.m_backendId = best.backendId;
    plan.m_modelVersion = model.modelVersion.trimmed();
    plan.m_device = best.device;
    plan.m_offloadPolicy = best.eval.offloadPolicy;
    plan.m_resourceOutcome = best.eval.outcome;
    plan.m_estimatedResources = best.est;
    plan.m_selectionReason = QStringLiteral("Backend=%1, Cihaz=%2 (id=%3, oturum=%4): %5")
                                 .arg(best.backendId,
                                      best.device.name,
                                      best.device.stableDeviceId,
                                      QString::number(best.device.sessionDeviceIndex),
                                      best.eval.detail);
    if (!plan.m_valid) {
        plan.m_errorMessage = best.eval.detail;
    }
    return plan;
}

} // namespace zethropol::zepica
