#include "ZepicaModel.h"
#include "LinuxHardwareProbe.h"
#include "SdCppBackend.h"
#include "ZepicaPipelineRouter.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QPainter>
#include <QRadialGradient>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QVariantMap>
#include <algorithm>

namespace zethropol::zepica {

ZepicaModel::ZepicaModel(const QString &baseDataDir, QObject *parent)
    : QAbstractListModel(parent)
    , m_engine(baseDataDir)
{
    connectAsyncRunnerSignals();
    m_modelManager.setModelsDir(m_engine.config().modelDir);
    reload();
}

ZepicaModel::~ZepicaModel()
{
    m_aliveFlag->store(false);
    if (m_downloadProcess) {
        m_downloadProcess->disconnect(this);
        if (m_downloadProcess->state() != QProcess::NotRunning) {
            m_downloadProcess->terminate();
            if (!m_downloadProcess->waitForFinished(500)) {
                m_downloadProcess->kill();
                m_downloadProcess->waitForFinished(300);
            }
        }
        m_downloadProcess->deleteLater();
        m_downloadProcess = nullptr;
    }
    if (m_verifyThread && m_verifyThread->isRunning()) {
        ZepicaWorkerReaper::instance().adopt(m_verifyThread);
    }
}

void ZepicaModel::applyConfig(const ZepicaConfig &config)
{
    m_engine.setConfig(config);
    m_modelManager.setModelsDir(m_engine.config().modelDir);
    emit activeBackendChanged();
    refreshModelCatalog();
}

bool ZepicaModel::modelCatalogVerifying() const
{
    return m_modelCatalogVerifying;
}

QString ZepicaModel::activeBackend() const
{
    return m_engine.config().defaultBackend;
}

void ZepicaModel::refreshModelCatalog()
{
    const QString modelsDir = m_modelManager.modelsDir();
    const QVector<ModelCatalogEntry> currentCatalog = m_modelManager.catalog();
    const quint64 gen = ++m_verifyGeneration;

    if (!m_modelCatalogVerifying) {
        m_modelCatalogVerifying = true;
        emit modelCatalogVerifyingChanged();
    }

    auto alive = m_aliveFlag;
    QThread *worker = QThread::create([this, alive, modelsDir, currentCatalog, gen]() {
        ZepicaModelManager localMgr(modelsDir);
        localMgr.setCatalog(currentCatalog);
        localMgr.verifyAllModels();
        const QVector<ModelCatalogEntry> verifiedCatalog = localMgr.catalog();
        if (!alive->load()) {
            return;
        }
        QMetaObject::invokeMethod(this, [this, alive, verifiedCatalog, modelsDir, gen]() {
            if (!alive->load() || gen != m_verifyGeneration) {
                return;
            }
            if (m_modelManager.modelsDir() == modelsDir) {
                for (const ModelCatalogEntry &verified : verifiedCatalog) {
                    if (m_modelManager.findModel(verified.modelId)) {
                        m_modelManager.registerModel(verified);
                    }
                }
            }
            m_modelCatalogVerifying = false;
            emit modelCatalogVerifyingChanged();
            emit modelCatalogChanged();
        }, Qt::QueuedConnection);
    });
    m_verifyThread = worker;
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();

    // Also refresh SdCppBackend probe asynchronously if registered so Model Hub reflects real devices.
    if (const auto backend = m_engine.backendRegistry().findBackend(QStringLiteral("sdcpp"))) {
        if (const auto sdBackend = std::dynamic_pointer_cast<SdCppBackend>(backend)) {
            if (sdBackend->probe().state == CapabilityState::Unknown) {
                sdBackend->refreshProbeAsync(
                    [this, alive](const SdCppProbeSnapshot &) {
                        if (!alive->load()) return;
                        emit modelCatalogChanged();
                    }, this);
            }
        }
    }
}

int ZepicaModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    return m_visibleIndices.size();
}

QVariant ZepicaModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visibleIndices.size()) {
        return {};
    }
    const int idx = m_visibleIndices.at(index.row());
    if (idx < 0 || idx >= m_records.size()) {
        return {};
    }
    const GenerationRecord &r = m_records.at(idx);
    switch (role) {
    case IdRole: return r.id;
    case CreatedAtRole: return r.createdAt;
    case PromptRole: return r.prompt;
    case NegativePromptRole: return r.negativePrompt;
    case ModeRole: return styleModeToString(r.mode);
    case ModeLabelRole: return styleModeLabelTr(r.mode);
    case ProfileIdRole: return r.profileId;
    case ProfileNameRole: return r.profileName;
    case WidthRole: return r.width;
    case HeightRole: return r.height;
    case StepsRole: return r.steps;
    case CfgScaleRole: return r.cfgScale;
    case SeedRole: return r.seed;
    case BackendRole: return backendKindToString(r.backend);
    case ImagePathRole: return r.imagePath;
    case MetadataPathRole: return r.metadataPath;
    case StatusRole: return r.status;
    case BackendModeRole: return r.backendMode;
    case OutputKindRole: return r.outputKind;
    case EvidenceSourceRole: return r.evidenceSource;
    case ModelIdRole: return r.modelId;
    case ModelVersionRole: return r.modelVersion;
    case Sha256Role: return r.sha256;
    case IsLocalPreviewRole: return r.isLocalPreview;
    case ImageExistsRole: return !r.imagePath.isEmpty() && QFile::exists(r.imagePath);
    default: return {};
    }
}

QHash<int, QByteArray> ZepicaModel::roleNames() const
{
    return {
        {IdRole, "recordId"},
        {CreatedAtRole, "createdAt"},
        {PromptRole, "prompt"},
        {NegativePromptRole, "negativePrompt"},
        {ModeRole, "mode"},
        {ModeLabelRole, "modeLabel"},
        {ProfileIdRole, "profileId"},
        {ProfileNameRole, "profileName"},
        {WidthRole, "imgWidth"},
        {HeightRole, "imgHeight"},
        {StepsRole, "steps"},
        {CfgScaleRole, "cfgScale"},
        {SeedRole, "seed"},
        {BackendRole, "backend"},
        {ImagePathRole, "imagePath"},
        {MetadataPathRole, "metadataPath"},
        {StatusRole, "status"},
        {BackendModeRole, "backendMode"},
        {OutputKindRole, "outputKind"},
        {EvidenceSourceRole, "evidenceSource"},
        {ModelIdRole, "modelId"},
        {ModelVersionRole, "modelVersion"},
        {Sha256Role, "sha256"},
        {IsLocalPreviewRole, "isLocalPreview"},
        {ImageExistsRole, "imageExists"}
    };
}

QString ZepicaModel::dataDir() const
{
    return m_engine.store().baseDataDir();
}

void ZepicaModel::setDataDir(const QString &dir)
{
    const QString prev = m_engine.store().baseDataDir();
    m_engine.store().setBaseDataDir(dir);
    if (m_engine.store().baseDataDir() == prev) {
        return;
    }
    emit dataDirChanged();
    reload();
}

QString ZepicaModel::activeMode() const
{
    return m_activeMode;
}

void ZepicaModel::setActiveMode(const QString &mode)
{
    const QString normalized = (mode.trimmed().toLower() == QStringLiteral("photorealistic"))
        ? QStringLiteral("photorealistic")
        : QStringLiteral("anime");
    if (m_activeMode == normalized) return;
    m_activeMode = normalized;
    emit activeModeChanged();
}

QString ZepicaModel::filterMode() const
{
    return m_filterMode;
}

void ZepicaModel::setFilterMode(const QString &mode)
{
    const QString m = mode.trimmed().toLower();
    const QString normalized = (m == QStringLiteral("anime") || m == QStringLiteral("photorealistic"))
        ? m
        : QStringLiteral("all");
    if (m_filterMode == normalized) return;
    m_filterMode = normalized;
    rebuildVisibleIndices();
    emit filterModeChanged();
    emit countsChanged();
}

int ZepicaModel::totalCount() const
{
    return m_records.size();
}

int ZepicaModel::filteredCount() const
{
    return m_visibleIndices.size();
}

QString ZepicaModel::lastError() const
{
    return m_lastError;
}

QString ZepicaModel::lastGeneratedImagePath() const
{
    return m_lastGeneratedImagePath;
}

QString ZepicaModel::lastGeneratedSummary() const
{
    return m_lastGeneratedSummary;
}

QVariantList ZepicaModel::profilesForMode(const QString &mode) const
{
    const StyleMode targetMode = styleModeFromString(mode);
    QVariantList out;
    for (const StyleProfile &p : builtinStyleProfiles()) {
        if (p.mode == targetMode) {
            out.append(QVariantMap{
                {QStringLiteral("id"), p.id},
                {QStringLiteral("displayName"), p.displayName},
                {QStringLiteral("description"), p.description},
                {QStringLiteral("recommendedSteps"), p.recommendedSteps},
                {QStringLiteral("recommendedCfg"), p.recommendedCfg},
                {QStringLiteral("defaultWidth"), p.defaultWidth},
                {QStringLiteral("defaultHeight"), p.defaultHeight}
            });
        }
    }
    return out;
}

bool ZepicaModel::generateImage(const QString &prompt,
                                const QString &negativePrompt,
                                const QString &mode,
                                const QString &profileId,
                                int width,
                                int height,
                                int steps,
                                double cfgScale,
                                qint64 seed,
                                const QString &backend,
                                const QString &anchaEndpoint)
{
    GenerationRequest req;
    req.prompt = prompt;
    req.negativePrompt = negativePrompt;
    req.mode = styleModeFromString(mode);
    req.profileId = profileId;
    req.width = width;
    req.height = height;
    req.steps = steps;
    req.cfgScale = cfgScale;
    req.seed = seed;
    req.backend = backendKindFromString(backend);
    req.anchaEndpoint = anchaEndpoint;

    GenerationRecord rec;
    QString err;
    if (!m_engine.generate(req, rec, &err)) {
        setLastError(err);
        return false;
    }

    setLastError(QString());
    m_lastGeneratedImagePath = rec.imagePath;
    m_lastGeneratedSummary = QStringLiteral("%1 • %2x%3 • Adım %4 • Seed %5")
                                 .arg(rec.profileName)
                                 .arg(rec.width)
                                 .arg(rec.height)
                                 .arg(rec.steps)
                                 .arg(rec.seed);
    emit lastGeneratedChanged();

    reload();
    return true;
}

void ZepicaModel::setDeleteFileOpsForTesting(DeleteFileOps ops)
{
    m_deleteFileOps = std::move(ops);
}

bool ZepicaModel::deleteRecord(const QString &id)
{
    int idx = -1;
    for (int i = 0; i < m_records.size(); ++i) {
        if (m_records.at(i).id == id) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        setLastError(QStringLiteral("Silinecek kayıt bulunamadı: %1").arg(id));
        return false;
    }

    auto fileExists = [&](const QString &p) -> bool {
        return m_deleteFileOps.existsFn ? m_deleteFileOps.existsFn(p) : QFile::exists(p);
    };
    auto fileRename = [&](const QString &from, const QString &to) -> bool {
        return m_deleteFileOps.renameFn ? m_deleteFileOps.renameFn(from, to) : QFile::rename(from, to);
    };
    auto fileRemove = [&](const QString &p) -> bool {
        return m_deleteFileOps.removeFn ? m_deleteFileOps.removeFn(p) : QFile::remove(p);
    };

    const GenerationRecord removed = m_records.at(idx);

    auto isSharedPath = [&](const QString &path) -> bool {
        if (path.isEmpty()) return false;
        for (int i = 0; i < m_records.size(); ++i) {
            if (i == idx) continue;
            if (m_records.at(i).imagePath == path || m_records.at(i).metadataPath == path) {
                return true;
            }
        }
        return false;
    };

    const bool canDeleteImg = !removed.imagePath.isEmpty() && !isSharedPath(removed.imagePath) && fileExists(removed.imagePath);
    const bool canDeleteMeta = !removed.metadataPath.isEmpty() && !isSharedPath(removed.metadataPath) && fileExists(removed.metadataPath);

    const QString quarantinedImg = canDeleteImg ? (removed.imagePath + QStringLiteral(".deleting")) : QString();
    const QString quarantinedMeta = canDeleteMeta ? (removed.metadataPath + QStringLiteral(".deleting")) : QString();

    // Step 1: Quarantine-rename files before touching history.json so we can roll back cleanly
    if (canDeleteImg) {
        if (fileExists(quarantinedImg)) fileRemove(quarantinedImg);
        if (!fileRename(removed.imagePath, quarantinedImg)) {
            setLastError(QStringLiteral("Görsel dosyası silme için karantinaya alınamadı: %1").arg(removed.imagePath));
            return false;
        }
    }
    if (canDeleteMeta) {
        if (fileExists(quarantinedMeta)) fileRemove(quarantinedMeta);
        if (!fileRename(removed.metadataPath, quarantinedMeta)) {
            QString msg = QStringLiteral("Metadata dosyası silme için karantinaya alınamadı: %1").arg(removed.metadataPath);
            if (canDeleteImg && !fileRename(quarantinedImg, removed.imagePath)) {
                msg += QStringLiteral(" | Rollback başarısız: %1 geri alınamadı.").arg(quarantinedImg);
            }
            setLastError(msg);
            return false;
        }
    }

    // Step 2: Atomically persist updated history.json; rollback quarantined files on failure
    m_records.removeAt(idx);
    QString err;
    if (!m_engine.store().saveHistory(m_records, &err)) {
        m_records.insert(idx, removed);
        QString msg = err.isEmpty()
            ? QStringLiteral("history.json güncellenemedi; silme geri alındı.")
            : err;
        QStringList rollbackFailures;
        if (canDeleteMeta && !fileRename(quarantinedMeta, removed.metadataPath)) {
            rollbackFailures.push_back(quarantinedMeta);
        }
        if (canDeleteImg && !fileRename(quarantinedImg, removed.imagePath)) {
            rollbackFailures.push_back(quarantinedImg);
        }
        if (!rollbackFailures.isEmpty()) {
            msg += QStringLiteral(" | Rollback başarısız (karantinada kaldı): %1")
                       .arg(rollbackFailures.join(QStringLiteral(", ")));
        }
        setLastError(msg);
        return false;
    }

    // Step 3: Final removal of quarantined files (partial completion if cleanup fails)
    QStringList remainingQuarantined;
    if (canDeleteImg && fileExists(quarantinedImg) && !fileRemove(quarantinedImg)) {
        remainingQuarantined.push_back(quarantinedImg);
    }
    if (canDeleteMeta && fileExists(quarantinedMeta) && !fileRemove(quarantinedMeta)) {
        remainingQuarantined.push_back(quarantinedMeta);
    }

    rebuildVisibleIndices();
    emit countsChanged();

    if (!remainingQuarantined.isEmpty()) {
        setLastError(QStringLiteral("Kısmi tamamlanma: Kayıt geçmişten kaldırıldı ancak karantina temizliği başarısız (kalan dosyalar): %1")
                         .arg(remainingQuarantined.join(QStringLiteral(", "))));
        return true;
    }

    setLastError(QString());
    return true;
}

QString ZepicaModel::diagnosticFilePath(const QString &taskId) const
{
    return m_engine.store().diagnosticPath(taskId);
}

QString ZepicaModel::diagnosticLog(const QString &taskId) const
{
    QFile file(m_engine.store().diagnosticPath(taskId));
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QString::fromUtf8(file.readAll());
}

bool ZepicaModel::deleteDiagnostic(const QString &taskId)
{
    QString error;
    const bool ok = m_engine.store().deleteDiagnostic(taskId, &error);
    if (!ok) setLastError(error);
    return ok;
}

bool ZepicaModel::reload()
{
    QVector<GenerationRecord> loaded;
    QString err;
    const bool ok = m_engine.store().loadHistory(loaded, &err);
    setLastError(err);
    if (!ok) {
        return false;
    }
    m_records = std::move(loaded);
    rebuildVisibleIndices();
    emit countsChanged();
    return true;
}

void ZepicaModel::rebuildVisibleIndices()
{
    beginResetModel();
    m_visibleIndices.clear();
    for (int i = 0; i < m_records.size(); ++i) {
        const QString m = styleModeToString(m_records.at(i).mode);
        if (m_filterMode == QStringLiteral("all") || m == m_filterMode) {
            m_visibleIndices.push_back(i);
        }
    }
    endResetModel();
}

void ZepicaModel::setLastError(const QString &err)
{
    if (m_lastError == err) return;
    m_lastError = err;
    emit lastErrorChanged();
}

bool ZepicaModel::busy() const
{
    return m_busy;
}

QString ZepicaModel::activeTaskId() const
{
    return m_activeTaskId;
}

QString ZepicaModel::activeTaskState() const
{
    return m_activeTaskState;
}

int ZepicaModel::activeTaskProgress() const
{
    return m_activeTaskProgress;
}

QString ZepicaModel::selectedModelId() const
{
    return m_selectedModelId;
}

void ZepicaModel::setSelectedModelId(const QString &modelId)
{
    const QString trimmed = modelId.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    if (trimmed.compare(QStringLiteral("auto"), Qt::CaseInsensitive) == 0) {
        setAutoModelRouting(true);
        return;
    }
    if (!m_modelManager.findModel(trimmed)) {
        return;
    }
    if (m_autoModelRouting) {
        m_autoModelRouting = false;
        emit autoModelRoutingChanged();
    }
    if (trimmed == m_selectedModelId) {
        return;
    }
    m_selectedModelId = trimmed;
    emit selectedModelIdChanged();
}

bool ZepicaModel::autoModelRouting() const
{
    return m_autoModelRouting;
}

void ZepicaModel::setAutoModelRouting(bool enabled)
{
    if (m_autoModelRouting == enabled) {
        return;
    }
    m_autoModelRouting = enabled;
    emit autoModelRoutingChanged();
}

QVariantMap ZepicaModel::previewPipelineRoute(const QString &prompt,
                                              const QString &mode,
                                              const QString &initImagePath,
                                              const QString &maskImagePath) const
{
    GenerationRequest probeReq;
    probeReq.prompt = prompt;
    bool modeOk = false;
    probeReq.mode = styleModeFromString(mode, &modeOk);
    if (!modeOk) {
        probeReq.mode = StyleMode::Anime;
    }
    probeReq.initImagePath = initImagePath.trimmed();
    probeReq.maskImagePath = maskImagePath.trimmed();
    const PipelineRoutePlan plan = ZepicaPipelineRouter::route(probeReq, m_modelManager.catalog());
    return plan.toVariantMap();
}

QVariantList ZepicaModel::modelCatalogEntries() const
{
    QVariantList out;
    const auto backends = m_engine.backendRegistry().allBackends();
    LinuxHardwareProbe hwProbe;
    const HardwareProfile hw = hwProbe.detect();

    for (const ModelCatalogEntry &e : m_modelManager.catalog()) {
        const bool filesInstalled = (e.installationStatus != ModelInstallationStatus::NotInstalled
                                     && e.installationStatus != ModelInstallationStatus::Incomplete);
        const bool integrityVerified = (e.installationStatus == ModelInstallationStatus::Ready
                                        || e.installationStatus == ModelInstallationStatus::LicenseUnverified);
        const bool licenseVerified = (e.licenseVerificationStatus == LicenseVerificationStatus::Verified
                                      && !e.licenseFile.trimmed().isEmpty());

        QString backendStatus = QStringLiteral("unknown");
        QString resourceStatus = QStringLiteral("unknown");
        QString executionPath = QStringLiteral("unknown");
        int bestPathRank = 0; // 3 = gpu_only, 2 = hybrid_cpu_offload, 1 = cpu_only
        if (!backends.isEmpty()) {
            bool anyBackendCompatible = false;
            bool anyBackendIncompatible = false;
            bool anyResourceFit = false;
            bool anyResourceInsufficient = false;
            GenerationRequest probeReq;
            probeReq.prompt = QStringLiteral("probe");
            probeReq.modelId = e.modelId;

            for (const auto &b : backends) {
                if (!b) continue;
                if (!e.backendRequirements.isEmpty()
                    && !e.backendRequirements.contains(b->backendId(), Qt::CaseInsensitive)) {
                    anyBackendIncompatible = true;
                    continue;
                }
                const auto pr = b->probe();
                if (pr.state == CapabilityState::Unknown) {
                    continue;
                }
                if (pr.state != CapabilityState::Available) {
                    anyBackendIncompatible = true;
                    continue;
                }
                const auto caps = b->capabilities();
                bool thisBackendMatchedDevice = false;
                for (const auto &dev : b->discoverDevices()) {
                    if (dev.capabilityState != CapabilityState::Available) continue;
                    QString compatErr;
                    if (!b->validateModelCompatibility(e, probeReq, dev, &compatErr)) {
                        anyBackendIncompatible = true;
                        continue;
                    }
                    thisBackendMatchedDevice = true;
                    anyBackendCompatible = true;
                    const auto est = b->estimatedResourceUsage(e, probeReq, dev);
                    const auto eval = ZepicaResourcePlanner::evaluateResourceFit(
                        hw, dev, est, caps.supportsOffload, 0);
                    if (eval.outcome == ResourceCheckOutcome::Compatible) {
                        anyResourceFit = true;
                        if (eval.offloadPolicy == OffloadPolicy::GpuOnly && bestPathRank < 3) {
                            bestPathRank = 3;
                            executionPath = QStringLiteral("gpu_only");
                        } else if (eval.offloadPolicy == OffloadPolicy::HybridCpuOffload && bestPathRank < 2) {
                            bestPathRank = 2;
                            executionPath = QStringLiteral("hybrid_cpu_offload");
                        } else if (eval.offloadPolicy == OffloadPolicy::CpuOnly && bestPathRank < 1) {
                            bestPathRank = 1;
                            executionPath = QStringLiteral("cpu_only");
                        }
                    } else if (eval.outcome == ResourceCheckOutcome::InsufficientResources) {
                        anyResourceInsufficient = true;
                    }
                }
                if (!thisBackendMatchedDevice) {
                    anyBackendIncompatible = true;
                }
            }
            if (anyBackendCompatible) {
                backendStatus = QStringLiteral("compatible");
            } else if (anyBackendIncompatible) {
                backendStatus = QStringLiteral("incompatible");
            }
            if (anyResourceFit) {
                resourceStatus = QStringLiteral("sufficient");
            } else if (anyResourceInsufficient) {
                resourceStatus = QStringLiteral("insufficient");
            }
        }

        const bool isReady = (e.installationStatus == ModelInstallationStatus::Ready)
                             && licenseVerified
                             && (backendStatus == QStringLiteral("compatible"))
                             && (resourceStatus == QStringLiteral("sufficient"));

        QVariantMap row;
        row.insert(QStringLiteral("modelId"), e.modelId);
        row.insert(QStringLiteral("displayName"), e.displayName);
        row.insert(QStringLiteral("modelFamily"), e.modelFamily);
        row.insert(QStringLiteral("modelVersion"), e.modelVersion);
        row.insert(QStringLiteral("source"), e.source);
        row.insert(QStringLiteral("licenseId"), e.licenseId);
        row.insert(QStringLiteral("licenseUrl"), e.licenseUrl);
        row.insert(QStringLiteral("installationStatus"), installationStatusToString(e.installationStatus));
        row.insert(QStringLiteral("filesInstalled"), filesInstalled);
        row.insert(QStringLiteral("integrityVerified"), integrityVerified);
        row.insert(QStringLiteral("licenseVerificationStatus"), licenseVerificationToString(e.licenseVerificationStatus));
        row.insert(QStringLiteral("licenseVerified"), licenseVerified);
        row.insert(QStringLiteral("commercialUseStatus"),
                   commercialUseToString(ZepicaModelManager::effectiveCommercialUseStatus(e)));
        row.insert(QStringLiteral("declaredCommercialUseStatus"),
                   commercialUseToString(e.commercialUseStatus));
        row.insert(QStringLiteral("expectedSizeBytes"), e.expectedSizeBytes);
        row.insert(QStringLiteral("backendStatus"), backendStatus);
        row.insert(QStringLiteral("resourceStatus"), resourceStatus);
        row.insert(QStringLiteral("executionPath"), executionPath);
        row.insert(QStringLiteral("ready"), isReady);
        row.insert(QStringLiteral("downloadSupported"), !downloadFilesForModel(e.modelId).isEmpty());
        row.insert(QStringLiteral("minimumRamMb"), e.minimumRamMb);
        row.insert(QStringLiteral("minimumVramMb"), e.minimumVramMb);
        out.push_back(row);
    }
    return out;
}

bool ZepicaModel::modelDownloadActive() const
{
    return m_modelDownloadActive;
}

QString ZepicaModel::downloadingModelId() const
{
    return m_downloadingModelId;
}

int ZepicaModel::modelDownloadProgress() const
{
    return m_modelDownloadProgress;
}

QString ZepicaModel::modelDownloadStatus() const
{
    return m_modelDownloadStatus;
}

QVector<ZepicaModel::ModelDownloadFile> ZepicaModel::downloadFilesForModel(const QString &modelId)
{
    if (modelId == QStringLiteral("flux-kontext-dev-gguf")) {
        return {
            {QStringLiteral("flux1-kontext-dev-Q4_K_M.gguf"),
             QStringLiteral("https://huggingface.co/unsloth/FLUX.1-Kontext-dev-GGUF/resolve/main/flux1-kontext-dev-Q4_K_M.gguf")},
            {QStringLiteral("t5-v1_1-xxl-encoder-Q4_K_M.gguf"),
             QStringLiteral("https://huggingface.co/city96/t5-v1_1-xxl-encoder-gguf/resolve/main/t5-v1_1-xxl-encoder-Q4_K_M.gguf")},
            {QStringLiteral("clip_l.safetensors"),
             QStringLiteral("https://huggingface.co/comfyanonymous/flux_text_encoders/resolve/main/clip_l.safetensors")},
            {QStringLiteral("ae.safetensors"),
             QStringLiteral("https://huggingface.co/black-forest-labs/FLUX.1-schnell/resolve/main/ae.safetensors")},
            {QStringLiteral("flux-1-dev-non-commercial-license.txt"),
             QStringLiteral("https://raw.githubusercontent.com/black-forest-labs/flux/main/model_licenses/LICENSE-FLUX1-dev")}
        };
    }
    if (modelId == QStringLiteral("flux1-schnell")) {
        return {
            {QStringLiteral("flux1-schnell-Q4_K_S.gguf"),
             QStringLiteral("https://huggingface.co/city96/FLUX.1-schnell-gguf/resolve/main/flux1-schnell-Q4_K_S.gguf")},
            {QStringLiteral("t5-v1_1-xxl-encoder-Q4_K_M.gguf"),
             QStringLiteral("https://huggingface.co/city96/t5-v1_1-xxl-encoder-gguf/resolve/main/t5-v1_1-xxl-encoder-Q4_K_M.gguf")},
            {QStringLiteral("clip_l.safetensors"),
             QStringLiteral("https://huggingface.co/comfyanonymous/flux_text_encoders/resolve/main/clip_l.safetensors")},
            {QStringLiteral("ae.safetensors"),
             QStringLiteral("https://huggingface.co/black-forest-labs/FLUX.1-schnell/resolve/main/ae.safetensors")},
            {QStringLiteral("apache-2.0-license.txt"),
             QStringLiteral("https://www.apache.org/licenses/LICENSE-2.0.txt")}
        };
    }
    if (modelId == QStringLiteral("juggernaut-xl-ragnarok")) {
        return {
            {QStringLiteral("juggernaut-xl-ragnarok.safetensors"),
             QStringLiteral("https://huggingface.co/RunDiffusion/Juggernaut-XL-v9/resolve/main/Juggernaut-XL_v9_RunDiffusionPhoto_v2.safetensors")}
        };
    }
    if (modelId == QStringLiteral("illustrious-xl-v2.0")) {
        return {
            {QStringLiteral("Illustrious-XL-v2.0.safetensors"),
             QStringLiteral("https://huggingface.co/OnomaAIResearch/Illustrious-XL-v2.0/resolve/main/Illustrious-XL-v2.0.safetensors")}
        };
    }
    if (modelId == QStringLiteral("animagine-xl-4.0")) {
        return {
            {QStringLiteral("animagine-xl-4.0.safetensors"),
             QStringLiteral("https://huggingface.co/cagliostrolab/animagine-xl-4.0/resolve/main/animagine-xl-4.0.safetensors")}
        };
    }
    if (modelId == QStringLiteral("realesrgan-x4plus")) {
        return {
            {QStringLiteral("RealESRGAN_x4plus.pth"),
             QStringLiteral("https://github.com/xinntao/Real-ESRGAN/releases/download/v0.1.0/RealESRGAN_x4plus.pth")},
            {QStringLiteral("bsd-3-clause-license.txt"),
             QStringLiteral("https://raw.githubusercontent.com/xinntao/Real-ESRGAN/master/LICENSE")}
        };
    }
    return {};
}

bool ZepicaModel::startModelDownload(const QString &modelId, bool licenseConsentAccepted)
{
    if (!licenseConsentAccepted) {
        setLastError(QStringLiteral("Model indirme başlatmak için açık lisans ve sorumluluk onayı gereklidir."));
        return false;
    }
    if (m_modelDownloadActive) {
        setLastError(QStringLiteral("Zaten devam eden bir model indirme işlemi var (%1).").arg(m_downloadingModelId));
        return false;
    }

    const QVector<ModelDownloadFile> allFiles = downloadFilesForModel(modelId);
    if (allFiles.isEmpty()) {
        setLastError(QStringLiteral("Bu model için doğrulanmış indirme kaynağı henüz tanımlı değil: %1").arg(modelId));
        return false;
    }

    const QString curlPath = QStandardPaths::findExecutable(QStringLiteral("curl"));
    if (curlPath.isEmpty()) {
        setLastError(QStringLiteral("Model indirme için 'curl' aracı sistemde bulunamadı."));
        return false;
    }

    const QDir modelsDir(m_modelManager.modelsDir());
    if (!modelsDir.exists() && !QDir().mkpath(modelsDir.absolutePath())) {
        setLastError(QStringLiteral("Model dizini oluşturulamadı: %1").arg(modelsDir.absolutePath()));
        return false;
    }

    m_downloadQueue.clear();
    for (const ModelDownloadFile &f : allFiles) {
        const QFileInfo fi(modelsDir.filePath(f.fileName));
        if (!fi.exists() || fi.size() <= 0) {
            m_downloadQueue.push_back(f);
        }
    }

    if (m_downloadQueue.isEmpty()) {
        m_modelDownloadStatus = QStringLiteral("Tüm dosyalar zaten mevcut; doğrulama yenileniyor...");
        emit modelDownloadChanged();
        refreshModelCatalog();
        return true;
    }

    m_modelDownloadActive = true;
    m_downloadingModelId = modelId;
    m_downloadTotalFiles = m_downloadQueue.size();
    m_downloadCompletedFiles = 0;
    m_modelDownloadProgress = 0;
    m_modelDownloadStatus = QStringLiteral("İndirme başlatılıyor (%1 dosya)...").arg(m_downloadTotalFiles);
    setLastError(QString());
    emit modelDownloadChanged();

    startNextModelDownloadFile();
    return true;
}

void ZepicaModel::startNextModelDownloadFile()
{
    if (!m_modelDownloadActive) {
        return;
    }
    if (m_downloadQueue.isEmpty()) {
        const QString finishedId = m_downloadingModelId;
        m_modelDownloadActive = false;
        m_downloadingModelId.clear();
        m_modelDownloadProgress = 100;
        m_modelDownloadStatus = QStringLiteral("%1 indirildi, SHA-256 doğrulaması yapılıyor...").arg(finishedId);
        emit modelDownloadChanged();
        refreshModelCatalog();
        return;
    }

    const ModelDownloadFile nextFile = m_downloadQueue.takeFirst();
    const QString destPath = QDir(m_modelManager.modelsDir()).filePath(nextFile.fileName);
    m_modelDownloadStatus = QStringLiteral("İndiriliyor (%1/%2): %3")
                                .arg(m_downloadCompletedFiles + 1)
                                .arg(m_downloadTotalFiles)
                                .arg(nextFile.fileName);
    emit modelDownloadChanged();

    auto *proc = new QProcess(this);
    m_downloadProcess = proc;
    proc->setProcessChannelMode(QProcess::MergedChannels);

    connect(proc, &QProcess::readyReadStandardOutput, this, [this, proc]() {
        const QString chunk = QString::fromUtf8(proc->readAllStandardOutput());
        static const QRegularExpression pctRx(QStringLiteral("(\\d{1,3})(?:\\.\\d+)?%"));
        auto it = pctRx.globalMatch(chunk);
        int lastPct = -1;
        while (it.hasNext()) {
            const int v = it.next().captured(1).toInt();
            if (v >= 0 && v <= 100) {
                lastPct = v;
            }
        }
        if (lastPct >= 0 && m_downloadTotalFiles > 0) {
            const int overall = qBound(0,
                                       (m_downloadCompletedFiles * 100 + lastPct) / m_downloadTotalFiles,
                                       99);
            if (overall != m_modelDownloadProgress) {
                m_modelDownloadProgress = overall;
                emit modelDownloadChanged();
            }
        }
    });

    connect(proc, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [this, proc, nextFile](int exitCode, QProcess::ExitStatus exitStatus) {
        if (m_downloadProcess == proc) {
            m_downloadProcess = nullptr;
        }
        proc->deleteLater();

        if (!m_modelDownloadActive) {
            return;
        }
        if (exitStatus != QProcess::NormalExit || exitCode != 0) {
            m_modelDownloadActive = false;
            m_downloadingModelId.clear();
            m_downloadQueue.clear();
            m_modelDownloadStatus = QStringLiteral("İndirme başarısız: %1 (çıkış=%2)").arg(nextFile.fileName).arg(exitCode);
            setLastError(m_modelDownloadStatus);
            emit modelDownloadChanged();
            return;
        }

        ++m_downloadCompletedFiles;
        m_modelDownloadProgress = qBound(0, (m_downloadCompletedFiles * 100) / qMax(1, m_downloadTotalFiles), 100);
        emit modelDownloadChanged();
        startNextModelDownloadFile();
    });

    const QString curlPath = QStandardPaths::findExecutable(QStringLiteral("curl"));
    proc->start(curlPath, {
        QStringLiteral("-fL"),
        QStringLiteral("-C"), QStringLiteral("-"),
        QStringLiteral("--retry"), QStringLiteral("3"),
        QStringLiteral("-#"),
        QStringLiteral("-o"), destPath,
        nextFile.url
    });
}

bool ZepicaModel::cancelModelDownload()
{
    if (!m_modelDownloadActive) {
        return false;
    }
    m_modelDownloadActive = false;
    m_downloadingModelId.clear();
    m_downloadQueue.clear();
    if (m_downloadProcess) {
        m_downloadProcess->terminate();
        if (!m_downloadProcess->waitForFinished(500)) {
            m_downloadProcess->kill();
        }
        m_downloadProcess = nullptr;
    }
    m_modelDownloadStatus = QStringLiteral("Model indirme kullanıcı tarafından iptal edildi.");
    emit modelDownloadChanged();
    return true;
}

QVariantList ZepicaModel::libraryRecords(const QString &searchText,
                                         const QString &modeFilter,
                                         const QString &modelFilter,
                                         const QString &backendFilter,
                                         const QString &evidenceFilter,
                                         const QString &dateFilter) const
{
    QVariantList out;
    const QString q = searchText.trimmed();
    const QString mFilt = modeFilter.trimmed().toLower();
    const QString modFilt = modelFilter.trimmed().toLower();
    const QString bFilt = backendFilter.trimmed().toLower();
    const QString eFilt = evidenceFilter.trimmed().toLower();
    const QString dFilt = dateFilter.trimmed();

    for (const GenerationRecord &r : m_records) {
        // Only completed records belong in the image library (never failed/cancelled/temporary)
        if (r.status != QStringLiteral("completed")) {
            continue;
        }
        const QString modeStr = styleModeToString(r.mode);
        if (!mFilt.isEmpty() && mFilt != QStringLiteral("all") && modeStr.compare(mFilt, Qt::CaseInsensitive) != 0) {
            continue;
        }
        if (!modFilt.isEmpty() && modFilt != QStringLiteral("all")
            && r.modelId.trimmed().compare(modFilt, Qt::CaseInsensitive) != 0) {
            continue;
        }
        if (!bFilt.isEmpty() && bFilt != QStringLiteral("all")
            && r.backendMode.trimmed().compare(bFilt, Qt::CaseInsensitive) != 0) {
            continue;
        }
        const QString effEvidence = r.evidenceSource.trimmed().isEmpty()
            ? (r.outputKind == QStringLiteral("local-preview") ? QStringLiteral("local-preview") : QStringLiteral("unknown"))
            : r.evidenceSource.trimmed();
        if (!eFilt.isEmpty() && eFilt != QStringLiteral("all")
            && effEvidence.compare(eFilt, Qt::CaseInsensitive) != 0) {
            continue;
        }
        if (!dFilt.isEmpty() && !r.createdAt.startsWith(dFilt)) {
            continue;
        }
        if (!q.isEmpty() && !r.prompt.contains(q, Qt::CaseInsensitive)
            && !r.negativePrompt.contains(q, Qt::CaseInsensitive)
            && !r.modelId.contains(q, Qt::CaseInsensitive)) {
            continue;
        }

        QVariantMap row;
        row.insert(QStringLiteral("recordId"), r.id);
        row.insert(QStringLiteral("createdAt"), r.createdAt);
        row.insert(QStringLiteral("prompt"), r.prompt);
        row.insert(QStringLiteral("negativePrompt"), r.negativePrompt);
        row.insert(QStringLiteral("mode"), modeStr);
        row.insert(QStringLiteral("modeLabel"), styleModeLabelTr(r.mode));
        row.insert(QStringLiteral("profileId"), r.profileId);
        row.insert(QStringLiteral("profileName"), r.profileName);
        row.insert(QStringLiteral("imgWidth"), r.width);
        row.insert(QStringLiteral("imgHeight"), r.height);
        row.insert(QStringLiteral("steps"), r.steps);
        row.insert(QStringLiteral("cfgScale"), r.cfgScale);
        row.insert(QStringLiteral("seed"), r.seed);
        row.insert(QStringLiteral("backendMode"), r.backendMode.isEmpty() ? QStringLiteral("unknown") : r.backendMode);
        row.insert(QStringLiteral("outputKind"), r.outputKind.isEmpty() ? QStringLiteral("unknown") : r.outputKind);
        row.insert(QStringLiteral("evidenceSource"), r.evidenceSource.isEmpty() ? QStringLiteral("unknown") : r.evidenceSource);
        row.insert(QStringLiteral("modelId"), r.modelId.isEmpty() ? QStringLiteral("Unknown") : r.modelId);
        row.insert(QStringLiteral("modelVersion"), r.modelVersion.isEmpty() ? QStringLiteral("Unknown") : r.modelVersion);
        row.insert(QStringLiteral("imagePath"), r.imagePath);
        row.insert(QStringLiteral("metadataPath"), r.metadataPath);
        row.insert(QStringLiteral("diagnosticsPath"), r.diagnosticsPath);
        row.insert(QStringLiteral("diagnosticsPersisted"), r.diagnosticsPersisted);
        row.insert(QStringLiteral("diagnosticsError"), r.diagnosticsError);
        row.insert(QStringLiteral("sha256"), r.sha256);
        row.insert(QStringLiteral("isLocalPreview"), r.isLocalPreview);
        row.insert(QStringLiteral("imageExists"), !r.imagePath.isEmpty() && QFile::exists(r.imagePath));
        out.push_back(row);
    }
    return out;
}

QVariantMap ZepicaModel::verifyRecordIntegrity(const QString &recordId) const
{
    QVariantMap res;
    res.insert(QStringLiteral("status"), QStringLiteral("unknown"));
    res.insert(QStringLiteral("detail"), QStringLiteral("Kayıt bulunamadı."));
    res.insert(QStringLiteral("actualSha256"), QString());

    const GenerationRecord *rec = nullptr;
    for (const GenerationRecord &r : m_records) {
        if (r.id == recordId) {
            rec = &r;
            break;
        }
    }
    if (!rec) {
        return res;
    }

    if (rec->imagePath.trimmed().isEmpty() || !QFile::exists(rec->imagePath)) {
        res.insert(QStringLiteral("status"), QStringLiteral("missing"));
        res.insert(QStringLiteral("detail"), QStringLiteral("Görsel dosyası diskte bulunamadı."));
        return res;
    }

    QFile f(rec->imagePath);
    if (!f.open(QIODevice::ReadOnly)) {
        res.insert(QStringLiteral("status"), QStringLiteral("invalid"));
        res.insert(QStringLiteral("detail"), QStringLiteral("Görsel dosyası okunamadı."));
        return res;
    }
    const QByteArray rawBytes = f.readAll();
    if (rawBytes.isEmpty() || !rawBytes.startsWith("\x89PNG")) {
        res.insert(QStringLiteral("status"), QStringLiteral("invalid"));
        res.insert(QStringLiteral("detail"), QStringLiteral("Dosya geçerli bir PNG başlığı içermiyor."));
        return res;
    }
    QImage decoded;
    if (!decoded.loadFromData(rawBytes, "PNG") || decoded.isNull()) {
        res.insert(QStringLiteral("status"), QStringLiteral("invalid"));
        res.insert(QStringLiteral("detail"), QStringLiteral("PNG dosyası çözümlenemedi (bozuk)."));
        return res;
    }

    const QString actualSha = QString::fromLatin1(
        QCryptographicHash::hash(rawBytes, QCryptographicHash::Sha256).toHex());
    res.insert(QStringLiteral("actualSha256"), actualSha);

    const QString expectedSha = rec->sha256.trimmed().toLower();
    if (expectedSha.size() != 64) {
        res.insert(QStringLiteral("status"), QStringLiteral("unknown"));
        res.insert(QStringLiteral("detail"), QStringLiteral("Kayıtta doğrulanabilir SHA-256 bulunmuyor."));
        return res;
    }

    if (actualSha.compare(expectedSha, Qt::CaseInsensitive) != 0) {
        res.insert(QStringLiteral("status"), QStringLiteral("mismatch"));
        res.insert(QStringLiteral("detail"), QStringLiteral("Diskteki dosya SHA-256 değeri kayıtlı değerle uyuşmuyor."));
        return res;
    }

    res.insert(QStringLiteral("status"), QStringLiteral("verified"));
    res.insert(QStringLiteral("detail"), QStringLiteral("PNG geçerli ve SHA-256 doğrulandı."));
    return res;
}

ZepicaEngine &ZepicaModel::engine()
{
    return m_engine;
}

ZepicaModelManager &ZepicaModel::modelManager()
{
    return m_modelManager;
}

void ZepicaModel::connectAsyncRunnerSignals()
{
    auto &runner = m_engine.asyncRunner();

    connect(&runner, &ZepicaAsyncRunner::taskStateChanged, this,
            [this](const QString &taskId, ZepicaTaskState state) {
        if (m_activeTaskId.isEmpty() || m_activeTaskId == taskId) {
            m_activeTaskId = taskId;
            m_activeTaskState = zepicaTaskStateToString(state);
            m_busy = !isTerminalTaskState(state) || !m_pendingAsync.empty();
            emit asyncTaskChanged();
        }
    });

    connect(&runner, &ZepicaAsyncRunner::taskProgressChanged, this,
            [this](const QString &taskId, int percent) {
        if (m_activeTaskId == taskId) {
            m_activeTaskProgress = percent;
            emit asyncTaskChanged();
        }
    });

    connect(&runner, &ZepicaAsyncRunner::taskFinished, this,
            [this](const ZepicaTaskResult &result) {
        DiagnosticRecord diagnostics = result.diagnostics;
        diagnostics.taskId = result.taskId;
        QString diagnosticsError;
        const bool diagnosticsOk = m_engine.store().saveDiagnosticAtomic(diagnostics, &diagnosticsError);
        m_engine.asyncRunner().setDiagnosticsPersistence(result.taskId, diagnosticsOk, diagnosticsError);
        if (!diagnosticsOk) {
            setLastError(QStringLiteral("Diagnostics kaydedilemedi: %1").arg(diagnosticsError));
        }
        auto it = m_pendingAsync.find(result.taskId);
        PendingAsyncTask ctx;
        const bool hadCtx = (it != m_pendingAsync.end());
        if (hadCtx) {
            ctx = std::move(it->second);
            m_pendingAsync.erase(it);
        }

        if (result.finalState == ZepicaTaskState::Succeeded && hadCtx) {
            GenerationRecord rec;
            QString storeErr;
            ZepicaTaskResult persistedResult = result;
            persistedResult.diagnosticsPersisted = diagnosticsOk;
            persistedResult.diagnosticsError = diagnosticsError;
            if (m_engine.persistCompletedTaskResult(ctx.request, ctx.plan, persistedResult, rec, &storeErr)) {
                m_lastGeneratedImagePath = rec.imagePath;
                m_lastGeneratedSummary = QStringLiteral("%1 • %2x%3 • %4")
                                             .arg(rec.profileName)
                                             .arg(rec.width)
                                             .arg(rec.height)
                                             .arg(rec.outputKind);
                setLastError(QString());
                emit lastGeneratedChanged();
                reload();
            } else {
                setLastError(storeErr);
            }
        } else if (result.finalState != ZepicaTaskState::Succeeded) {
            setLastError(result.errorMessage.isEmpty()
                             ? QStringLiteral("Görev sonlandı: %1").arg(zepicaTaskStateToString(result.finalState))
                             : result.errorMessage);
        }

        if (m_activeTaskId == result.taskId) {
            m_activeTaskState = zepicaTaskStateToString(result.finalState);
            if (result.finalState == ZepicaTaskState::Succeeded) {
                m_activeTaskProgress = 100;
            }
        }
        m_busy = !m_pendingAsync.empty();
        emit asyncTaskChanged();
    });
}


QString ZepicaModel::submitPreparedAsync(const PendingProbeRequest &pending)
{
    LinuxHardwareProbe hwProbe;
    const HardwareProfile hw = hwProbe.detect();
    const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
        pending.request, pending.model, m_engine.backendRegistry(), hw,
        pending.preferredBackendId, {}, pending.allowCpuFallback);
    if (!plan.isValid()) {
        setLastError(plan.errorMessage());
        return {};
    }

    QString err;
    const int effTimeout = (pending.timeoutMs > 0)
        ? pending.timeoutMs : m_engine.effectiveInferenceTimeoutMs();
    const QString taskId = m_engine.asyncRunner().submitTask(
        plan, pending.request, effTimeout, &err);
    if (taskId.isEmpty()) {
        setLastError(err);
        return {};
    }

    m_pendingAsync[taskId] = PendingAsyncTask{pending.request, plan};
    m_activeTaskId = taskId;
    m_activeTaskState = QStringLiteral("queued");
    m_activeTaskProgress = 0;
    m_busy = true;
    setLastError(QString());
    emit asyncTaskChanged();
    return taskId;
}

void ZepicaModel::drainSdCppProbeQueue(const SdCppProbeSnapshot &snapshot)
{
    m_sdCppProbeWaitActive = false;
    if (snapshot.state != CapabilityState::Available) {
        m_pendingProbeRequests.clear();
        m_busy = false;
        setLastError(snapshot.detail.isEmpty()
                         ? QStringLiteral("stable-diffusion.cpp probe başarısız oldu.")
                         : snapshot.detail);
        emit asyncTaskChanged();
        return;
    }

    while (!m_pendingProbeRequests.empty()) {
        PendingProbeRequest pending = std::move(m_pendingProbeRequests.front());
        m_pendingProbeRequests.pop_front();
        if (submitPreparedAsync(pending).isEmpty()) {
            break;
        }
    }
    m_busy = !m_pendingProbeRequests.empty() || !m_pendingAsync.empty();
    emit asyncTaskChanged();
}

QVariantMap ZepicaModel::validateInputImage(const QString &filePathOrUrl) const
{
    QVariantMap out;
    out.insert(QStringLiteral("ok"), false);

    QString localPath = filePathOrUrl.trimmed();
    if (localPath.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive)) {
        localPath = QUrl(localPath).toLocalFile();
    }
    if (localPath.isEmpty()) {
        out.insert(QStringLiteral("error"), QStringLiteral("Görsel dosyası seçilmedi."));
        return out;
    }

    const QFileInfo fi(localPath);
    if (!fi.exists() || !fi.isFile() || !fi.isReadable()) {
        out.insert(QStringLiteral("error"), QStringLiteral("Görsel dosyası okunamadı."));
        return out;
    }

    constexpr qint64 kMaxInputImageBytes = 25LL * 1024LL * 1024LL;
    if (fi.size() <= 0 || fi.size() > kMaxInputImageBytes) {
        out.insert(QStringLiteral("error"), QStringLiteral("Görsel boyutu 25 MB sınırını aşıyor veya boş."));
        return out;
    }

    const QString ext = fi.suffix().toLower();
    if (ext != QLatin1String("png") && ext != QLatin1String("jpg")
        && ext != QLatin1String("jpeg") && ext != QLatin1String("webp")) {
        out.insert(QStringLiteral("error"), QStringLiteral("Desteklenen biçimler: PNG, JPG, JPEG, WebP."));
        return out;
    }

    QImageReader reader(fi.absoluteFilePath());
    const QSize sz = reader.size();
    if (!reader.canRead() || !sz.isValid() || sz.width() <= 0 || sz.height() <= 0) {
        out.insert(QStringLiteral("error"), QStringLiteral("Geçersiz veya bozuk görsel dosyası."));
        return out;
    }

    out.insert(QStringLiteral("ok"), true);
    out.insert(QStringLiteral("path"), fi.absoluteFilePath());
    out.insert(QStringLiteral("fileName"), fi.fileName());
    out.insert(QStringLiteral("width"), sz.width());
    out.insert(QStringLiteral("height"), sz.height());
    out.insert(QStringLiteral("sizeBytes"), fi.size());
    out.insert(QStringLiteral("format"), ext.toUpper());
    return out;
}

QVariantMap ZepicaModel::createCenterCircleMask(const QString &initImagePath, int diameterPct) const
{
    QVariantMap out;
    out.insert(QStringLiteral("ok"), false);

    const QVariantMap validated = validateInputImage(initImagePath);
    if (!validated.value(QStringLiteral("ok")).toBool()) {
        out.insert(QStringLiteral("error"),
                   validated.value(QStringLiteral("error"), QStringLiteral("Önce geçerli bir kaynak görsel seçin.")).toString());
        return out;
    }

    const int clampedPct = qBound(40, diameterPct, 80);
    const int w = qBound(256, validated.value(QStringLiteral("width")).toInt(), 2048);
    const int h = qBound(256, validated.value(QStringLiteral("height")).toInt(), 2048);

    QImage mask(w, h, QImage::Format_Grayscale8);
    mask.fill(Qt::black);

    const qreal cx = w * 0.5;
    const qreal cy = h * 0.5;
    const qreal outerRadius = (qMin(w, h) * clampedPct) / 200.0;
    const qreal featherRatio = 0.88; // inner 88% solid white, outer 12% smooth radial transition to black

    QRadialGradient grad(cx, cy, outerRadius);
    grad.setColorAt(0.0, Qt::white);
    grad.setColorAt(featherRatio, Qt::white);
    grad.setColorAt(1.0, Qt::black);

    QPainter painter(&mask);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(grad);
    painter.drawEllipse(QPointF(cx, cy), outerRadius, outerRadius);
    painter.end();

    QDir maskDir(m_engine.store().baseDataDir() + QStringLiteral("/masks"));
    if (!maskDir.exists() && !maskDir.mkpath(QStringLiteral("."))) {
        out.insert(QStringLiteral("error"), QStringLiteral("Maske dizini oluşturulamadı."));
        return out;
    }

    const QString fileName = QStringLiteral("center_circle_mask_%1pct.png").arg(clampedPct);
    const QString fullPath = maskDir.filePath(fileName);
    if (!mask.save(fullPath, "PNG")) {
        out.insert(QStringLiteral("error"), QStringLiteral("Merkez maskesi kaydedilemedi: %1").arg(fullPath));
        return out;
    }

    out.insert(QStringLiteral("ok"), true);
    out.insert(QStringLiteral("path"), fullPath);
    out.insert(QStringLiteral("fileName"), fileName);
    out.insert(QStringLiteral("width"), w);
    out.insert(QStringLiteral("height"), h);
    out.insert(QStringLiteral("diameterPct"), clampedPct);
    return out;
}

QString ZepicaModel::submitAsyncGeneration(const QString &prompt,
                                           const QString &negativePrompt,
                                           const QString &mode,
                                           const QString &profileId,
                                           int width,
                                           int height,
                                           int steps,
                                           double cfgScale,
                                           qint64 seed,
                                           const QString &modelId,
                                           const QString &preferredBackendId,
                                           bool allowCpuFallback,
                                           int timeoutMs,
                                           const QString &initImagePath,
                                           const QString &maskImagePath,
                                           double strength)
{
    GenerationRequest req;
    req.prompt = prompt;
    req.negativePrompt = negativePrompt;
    bool modeOk = false;
    req.mode = styleModeFromString(mode, &modeOk);
    if (!modeOk) req.mode = StyleMode::Anime;
    req.profileId = profileId;
    req.width = width;
    req.height = height;
    req.steps = steps;
    req.cfgScale = cfgScale;
    req.seed = seed;
    req.modelId = modelId;
    req.initImagePath = initImagePath.trimmed();
    req.maskImagePath = maskImagePath.trimmed();
    req.strength = std::clamp(strength, 0.05, 1.0);

    QString wantedModelId = modelId.trimmed();
    if (wantedModelId.compare(QStringLiteral("auto"), Qt::CaseInsensitive) == 0) {
        const PipelineRoutePlan routePlan = ZepicaPipelineRouter::route(req, m_modelManager.catalog());
        if (routePlan.selectedModelId.isEmpty()) {
            setLastError(QStringLiteral("Otomatik yönlendirme için uygun model bulunamadı."));
            return {};
        }
        wantedModelId = routePlan.selectedModelId;
        req.modelId = wantedModelId;
        req.autoRouted = true;
        req.pipelineIntent = routePlan.intentId;
        req.pipelineStages = routePlan.pipelineStages;
        if (!routePlan.recommendedProfileId.trimmed().isEmpty()) {
            req.mode = routePlan.recommendedMode;
            req.profileId = routePlan.recommendedProfileId;
        }
    }
    if (wantedModelId.isEmpty()) {
        setLastError(QStringLiteral("Asenkron üretim için geçerli bir model kimliği (modelId) zorunludur."));
        return {};
    }
    const ModelCatalogEntry *found = m_modelManager.findModel(wantedModelId);
    if (!found) {
        setLastError(QStringLiteral("Model katalogda bulunamadı: %1").arg(wantedModelId));
        return {};
    }
    const ModelCatalogEntry modelEntry = *found;

    const QString requestedBackend = preferredBackendId.trimmed().toLower();
    if (requestedBackend == QStringLiteral("sdcpp")
        || requestedBackend == QStringLiteral("sdcpp-vulkan")) {
        const auto backend = m_engine.backendRegistry().findBackend(QStringLiteral("sdcpp"));
        const auto sdBackend = std::dynamic_pointer_cast<SdCppBackend>(backend);
        if (!sdBackend) {
            setLastError(QStringLiteral("stable-diffusion.cpp backend kayıtlı değil."));
            return {};
        }
        const BackendProbeResult probe = sdBackend->probe();
        if (probe.state != CapabilityState::Available) {
            m_pendingProbeRequests.push_back(PendingProbeRequest{
                req, modelEntry, preferredBackendId, allowCpuFallback, timeoutMs});
            m_busy = true;
            m_activeTaskId.clear();
            m_activeTaskState = QStringLiteral("preparing");
            m_activeTaskProgress = 0;
            setLastError(QStringLiteral("stable-diffusion.cpp probe tamamlanıyor; üretim bekletiliyor."));
            emit asyncTaskChanged();
            if (!m_sdCppProbeWaitActive) {
                m_sdCppProbeWaitActive = true;
                sdBackend->refreshProbeAsync(
                    [this](const SdCppProbeSnapshot &snapshot) {
                        drainSdCppProbeQueue(snapshot);
                    }, this);
            }
            return {};
        }
    }

    return submitPreparedAsync(PendingProbeRequest{
        req, modelEntry, preferredBackendId, allowCpuFallback, timeoutMs});
}

bool ZepicaModel::cancelActiveTask()
{
    if (!m_pendingProbeRequests.empty()) {
        m_pendingProbeRequests.clear();
        m_busy = !m_pendingAsync.empty();
        m_activeTaskId.clear();
        m_activeTaskState = QStringLiteral("cancelled");
        setLastError(QStringLiteral("Bekleyen üretim iptal edildi."));
        emit asyncTaskChanged();
        return true;
    }
    if (m_activeTaskId.isEmpty()) {
        return false;
    }
    QString reason;
    const bool ok = m_engine.asyncRunner().cancelTask(m_activeTaskId, &reason);
    if (!ok && !reason.isEmpty()) {
        setLastError(reason);
    }
    return ok;
}

} // namespace zethropol::zepica
