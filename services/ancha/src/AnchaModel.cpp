#include "AnchaModel.h"

#include <QVariantMap>

namespace zethropol::ancha {

AnchaModel::AnchaModel(const QString &baseDataDir, QObject *parent)
    : QAbstractListModel(parent)
    , m_orch(baseDataDir)
{
}

int AnchaModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    return m_orch.jobs().size();
}

QVariant AnchaModel::data(const QModelIndex &index, int role) const
{
    const auto &jobs = m_orch.jobs();
    if (!index.isValid() || index.row() < 0 || index.row() >= jobs.size()) {
        return {};
    }
    // Show newest jobs first
    const AnchaJob &j = jobs.at(jobs.size() - 1 - index.row());
    switch (role) {
    case IdRole: return j.id;
    case PipelineIdRole: return j.pipelineId;
    case StepIndexRole: return j.stepIndex;
    case SubsystemRole: return j.subsystem;
    case SchemaRole: return j.schema;
    case PriorityLabelRole: return priorityLabelTr(j.priority);
    case StatusRole: return statusToString(j.status);
    case StatusLabelRole: return statusLabelTr(j.status);
    case ErrorRole: return j.errorMessage;
    case CreatedAtRole: return j.createdAt;
    case ExecutionBackendRole: return jobExecutionBackend(j);
    case ExecutionModeLabelRole: return jobExecutionModeLabelTr(j);
    case UsedModelRole: return jobUsedModel(j);
    case FallbackUsedRole: return jobFallbackUsed(j);
    case FallbackReasonRole: return jobFallbackReason(j);
    case ArtifactPathsRole: return jobArtifactPaths(j).join(QStringLiteral(" | "));
    default: return {};
    }
}

QHash<int, QByteArray> AnchaModel::roleNames() const
{
    return {
        {IdRole, "jobId"},
        {PipelineIdRole, "pipelineId"},
        {StepIndexRole, "stepIndex"},
        {SubsystemRole, "subsystem"},
        {SchemaRole, "schema"},
        {PriorityLabelRole, "priorityLabel"},
        {StatusRole, "status"},
        {StatusLabelRole, "statusLabel"},
        {ErrorRole, "errorMessage"},
        {CreatedAtRole, "createdAt"},
        {ExecutionBackendRole, "executionBackend"},
        {ExecutionModeLabelRole, "executionModeLabel"},
        {UsedModelRole, "usedModel"},
        {FallbackUsedRole, "fallbackUsed"},
        {FallbackReasonRole, "fallbackReason"},
        {ArtifactPathsRole, "artifactPaths"}
    };
}

QString AnchaModel::dataDir() const
{
    return m_orch.store().baseDataDir();
}

QString AnchaModel::executionProfile() const
{
    return executionProfileToString(m_orch.executionProfile());
}

QString AnchaModel::executionProfileLabel() const
{
    return executionProfileLabelTr(m_orch.executionProfile());
}

void AnchaModel::setExecutionProfile(const QString &profile)
{
    bool ok = false;
    const ExecutionProfile parsed = executionProfileFromString(profile, &ok);
    if (!ok) {
        setLastError(QStringLiteral("Geçersiz ANCHA çalışma profili (dev-pc veya ancha-prod kullanın)."));
        return;
    }
    QString err;
    m_orch.setExecutionProfile(parsed, &err);
    setLastError(err);
    emit stateChanged();
}

void AnchaModel::setDataDir(const QString &dir)
{
    if (m_orch.store().baseDataDir() == dir) return;
    beginResetModel();
    m_orch.store().setBaseDataDir(dir);
    QString err;
    m_orch.reload(&err);
    endResetModel();
    setLastError(err);
    emit dataDirChanged();
    emit stateChanged();
}

int AnchaModel::totalJobs() const
{
    return m_orch.jobs().size();
}

int AnchaModel::queuedJobs() const
{
    int c = 0;
    for (const AnchaJob &j : m_orch.jobs()) {
        if (j.status == JobStatus::Queued) ++c;
    }
    return c;
}

int AnchaModel::completedJobs() const
{
    int c = 0;
    for (const AnchaJob &j : m_orch.jobs()) {
        if (j.status == JobStatus::Completed) ++c;
    }
    return c;
}

int AnchaModel::degradedJobs() const
{
    int c = 0;
    for (const AnchaJob &j : m_orch.jobs()) {
        if (j.status == JobStatus::CompletedDegraded) ++c;
    }
    return c;
}

int AnchaModel::mockedJobs() const
{
    int c = 0;
    for (const AnchaJob &j : m_orch.jobs()) {
        if (j.status == JobStatus::Mocked) ++c;
    }
    return c;
}

int AnchaModel::failedJobs() const
{
    int c = 0;
    for (const AnchaJob &j : m_orch.jobs()) {
        if (j.status == JobStatus::Failed) ++c;
    }
    return c;
}

bool AnchaModel::allowMockExecution() const
{
    return m_orch.allowMockExecution();
}

void AnchaModel::setAllowMockExecution(bool allow)
{
    if (m_orch.allowMockExecution() == allow) return;
    m_orch.setAllowMockExecution(allow);
    emit stateChanged();
}

int AnchaModel::totalVramMb() const
{
    return m_orch.budget().totalVramMb;
}

int AnchaModel::totalRamMb() const
{
    return m_orch.budget().totalRamMb;
}

QString AnchaModel::lastError() const
{
    return m_lastError;
}

QVariantList AnchaModel::modelWorkers() const
{
    QVariantList out;
    for (const ModelWorkerInfo &m : m_orch.models()) {
        out.append(QVariantMap{
            {QStringLiteral("id"), m.id},
            {QStringLiteral("displayName"), m.displayName},
            {QStringLiteral("subsystem"), m.subsystem},
            {QStringLiteral("schemaVersion"), m.schemaVersion},
            {QStringLiteral("vramMbRequired"), m.vramMbRequired},
            {QStringLiteral("ramMbRequired"), m.ramMbRequired},
            {QStringLiteral("healthy"), m.healthy}
        });
    }
    return out;
}

bool AnchaModel::startCreativePipeline(const QString &themePrompt,
                                       const QString &genreId,
                                       const QString &imageStyleMode)
{
    QString pipeId;
    QString err;
    beginResetModel();
    const QStringList ids = m_orch.submitCreativePipeline(themePrompt, genreId, imageStyleMode, &pipeId, &err);
    endResetModel();
    setLastError(err);
    emit stateChanged();
    return !ids.isEmpty();
}

int AnchaModel::runQueue()
{
    QString err;
    beginResetModel();
    const int processed = m_orch.runAllPending(&err);
    endResetModel();
    setLastError(err);
    emit stateChanged();
    return processed;
}

bool AnchaModel::toggleModelHealth(const QString &modelId)
{
    bool nextHealthy = true;
    for (const ModelWorkerInfo &m : m_orch.models()) {
        if (m.id == modelId) {
            nextHealthy = !m.healthy;
            break;
        }
    }
    QString err;
    const bool ok = m_orch.setModelHealth(modelId, nextHealthy, &err);
    setLastError(err);
    emit stateChanged();
    return ok;
}

bool AnchaModel::reload()
{
    QString err;
    beginResetModel();
    const bool ok = m_orch.reload(&err);
    endResetModel();
    setLastError(err);
    emit stateChanged();
    return ok;
}

void AnchaModel::setLastError(const QString &err)
{
    if (m_lastError == err) return;
    m_lastError = err;
    emit lastErrorChanged();
}

} // namespace zethropol::ancha
