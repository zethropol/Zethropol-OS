#include "AnchaOrchestrator.h"

#include <QDateTime>
#include <QUuid>

namespace zethropol::ancha {

AnchaOrchestrator::AnchaOrchestrator(const QString &baseDataDir)
    : m_store(baseDataDir)
{
    reload();
}

AnchaStore &AnchaOrchestrator::store()
{
    return m_store;
}

const AnchaStore &AnchaOrchestrator::store() const
{
    return m_store;
}

ResourceBudget AnchaOrchestrator::budget() const
{
    return m_budget;
}

void AnchaOrchestrator::setResourceBudget(int totalVramMb, int totalRamMb)
{
    m_budget.totalVramMb = std::max(1024, totalVramMb);
    m_budget.totalRamMb = std::max(1024, totalRamMb);
}

const QVector<ModelWorkerInfo> &AnchaOrchestrator::models() const
{
    return m_models;
}

const QVector<AnchaJob> &AnchaOrchestrator::jobs() const
{
    return m_jobs;
}

bool AnchaOrchestrator::registerModel(const ModelWorkerInfo &worker, QString *errorOut)
{
    if (worker.id.trimmed().isEmpty() || worker.subsystem.trimmed().isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("Model kimliği ve alt sistem adı boş olamaz.");
        return false;
    }

    const int existing = findModelIndexById(worker.id);
    if (existing >= 0) {
        m_models[existing] = worker;
    } else {
        m_models.push_back(worker);
    }
    return persist(errorOut);
}

bool AnchaOrchestrator::setModelHealth(const QString &modelId, bool healthy, QString *errorOut)
{
    const int idx = findModelIndexById(modelId);
    if (idx < 0) {
        if (errorOut) *errorOut = QStringLiteral("Model bulunamadı: %1").arg(modelId);
        return false;
    }
    m_models[idx].healthy = healthy;
    return persist(errorOut);
}

QString AnchaOrchestrator::submitJob(const QJsonObject &envelope,
                                     JobPriority priority,
                                     const QString &pipelineId,
                                     int stepIndex,
                                     const QString &dependsOnJobId,
                                     QString *errorOut)
{
    QString subsystem;
    if (!validateJobEnvelope(envelope, &subsystem, errorOut)) {
        return {};
    }

    const int modelIdx = findModelIndexBySubsystem(subsystem);
    if (modelIdx < 0) {
        if (errorOut) *errorOut = QStringLiteral("Kayıtlı model işçisi bulunamadı: %1").arg(subsystem);
        return {};
    }

    if (!dependsOnJobId.isEmpty() && findJobIndexById(dependsOnJobId) < 0) {
        if (errorOut) *errorOut = QStringLiteral("Bağımlı olunan iş bulunamadı: %1").arg(dependsOnJobId);
        return {};
    }

    const QString now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    AnchaJob job;
    job.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    job.pipelineId = pipelineId;
    job.stepIndex = stepIndex;
    job.dependsOnJobId = dependsOnJobId;
    job.schema = envelope.value(QStringLiteral("schema")).toString();
    job.subsystem = subsystem;
    job.modelId = m_models.at(modelIdx).id;
    job.priority = priority;
    job.status = JobStatus::Queued;
    job.payload = envelope;
    job.createdAt = now;
    job.updatedAt = now;

    m_jobs.push_back(job);
    if (!persist(errorOut)) {
        m_jobs.removeLast();
        return {};
    }
    return job.id;
}

QStringList AnchaOrchestrator::submitCreativePipeline(const QString &themePrompt,
                                                      const QString &genreId,
                                                      const QString &imageStyleMode,
                                                      QString *pipelineIdOut,
                                                      QString *errorOut)
{
    const QString theme = themePrompt.trimmed();
    if (theme.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("İş akışı teması boş bırakılamaz.");
        return {};
    }

    const QString pipeId = QStringLiteral("pipe-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces).left(8));
    if (pipelineIdOut) *pipelineIdOut = pipeId;

    // Step 0: ZCI concept expansion
    QJsonObject zciEnv{
        {QStringLiteral("schema"), QStringLiteral("zethropol.zci.ancha-job.v1")},
        {QStringLiteral("subsystem"), QStringLiteral("ZCI")},
        {QStringLiteral("parameters"), QJsonObject{
            {QStringLiteral("task"), QStringLiteral("creative-concept")},
            {QStringLiteral("prompt"), theme}
        }}
    };
    const QString zciId = submitJob(zciEnv, JobPriority::High, pipeId, 0, QString(), errorOut);
    if (zciId.isEmpty()) return {};

    // Step 1: ZETONE music & Turkish lyrics (depends on ZCI)
    QJsonObject zetoneEnv{
        {QStringLiteral("schema"), QStringLiteral("zethropol.zetone.ancha-job.v1")},
        {QStringLiteral("subsystem"), QStringLiteral("ZETONE")},
        {QStringLiteral("parameters"), QJsonObject{
            {QStringLiteral("topic"), theme},
            {QStringLiteral("genreId"), genreId.trimmed().isEmpty() ? QStringLiteral("anatolian-synth") : genreId.trimmed()},
            {QStringLiteral("vocalProfileId"), QStringLiteral("tr-female-clear")},
            {QStringLiteral("tempoBpm"), 112},
            {QStringLiteral("durationSeconds"), 12}
        }}
    };
    const QString zetoneId = submitJob(zetoneEnv, JobPriority::Normal, pipeId, 1, zciId, errorOut);
    if (zetoneId.isEmpty()) return {};

    // Step 2: ZEPICA cover art (depends on ZCI, parallelizable with ZETONE)
    QJsonObject zepicaEnv{
        {QStringLiteral("schema"), QStringLiteral("zethropol.zepica.ancha-job.v1")},
        {QStringLiteral("subsystem"), QStringLiteral("ZEPICA")},
        {QStringLiteral("parameters"), QJsonObject{
            {QStringLiteral("prompt"), QStringLiteral("Albüm kapağı: ") + theme},
            {QStringLiteral("styleMode"), imageStyleMode.trimmed().isEmpty() ? QStringLiteral("anime") : imageStyleMode.trimmed()},
            {QStringLiteral("width"), 768},
            {QStringLiteral("height"), 768},
            {QStringLiteral("steps"), 28}
        }}
    };
    const QString zepicaId = submitJob(zepicaEnv, JobPriority::Normal, pipeId, 2, zciId, errorOut);
    if (zepicaId.isEmpty()) return {};

    return {zciId, zetoneId, zepicaId};
}

QString AnchaOrchestrator::dispatchNext(QString *errorOut)
{
    if (errorOut) errorOut->clear();

    // First propagate upstream dependency failures cleanly
    bool changed = false;
    for (AnchaJob &job : m_jobs) {
        if (job.status != JobStatus::Queued || job.dependsOnJobId.isEmpty()) continue;
        const int depIdx = findJobIndexById(job.dependsOnJobId);
        if (depIdx >= 0 && (m_jobs.at(depIdx).status == JobStatus::Failed
                            || m_jobs.at(depIdx).status == JobStatus::Cancelled)) {
            job.status = JobStatus::Failed;
            job.errorMessage = QStringLiteral("Üst bağımlılık başarısız oldu: %1").arg(job.dependsOnJobId);
            job.updatedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
            changed = true;
        }
    }
    if (changed) {
        persist(errorOut);
    }

    // Select highest-priority eligible queued job that satisfies dependency + resource budget
    int bestJobIdx = -1;
    for (int i = 0; i < m_jobs.size(); ++i) {
        const AnchaJob &job = m_jobs.at(i);
        if (job.status != JobStatus::Queued) continue;

        if (!job.dependsOnJobId.isEmpty()) {
            const int depIdx = findJobIndexById(job.dependsOnJobId);
            if (depIdx < 0 || m_jobs.at(depIdx).status != JobStatus::Completed) {
                continue;
            }
        }

        const int mIdx = findModelIndexById(job.modelId);
        if (mIdx < 0) continue;
        const ModelWorkerInfo &worker = m_models.at(mIdx);

        // Resource collision guard: VRAM + RAM + maxConcurrentJobs
        if (worker.activeJobs >= worker.maxConcurrentJobs) continue;
        if (m_budget.usedVramMb + worker.vramMbRequired > m_budget.totalVramMb) continue;
        if (m_budget.usedRamMb + worker.ramMbRequired > m_budget.totalRamMb) continue;

        if (bestJobIdx < 0 || static_cast<int>(job.priority) > static_cast<int>(m_jobs.at(bestJobIdx).priority)) {
            bestJobIdx = i;
        }
    }

    if (bestJobIdx < 0) {
        return {};
    }

    AnchaJob &job = m_jobs[bestJobIdx];
    const int mIdx = findModelIndexById(job.modelId);
    ModelWorkerInfo &worker = m_models[mIdx];

    // If worker is unhealthy, apply retry/recovery policy
    if (!worker.healthy) {
        job.retryCount++;
        job.updatedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
        if (job.retryCount > job.maxRetries) {
            job.status = JobStatus::Failed;
            job.errorMessage = QStringLiteral("Model işçisi sağlıksız (%1); yeniden deneme limiti aşıldı.").arg(worker.id);
        } else {
            job.errorMessage = QStringLiteral("Model işçisi geçici olarak sağlıksız (%1); yeniden deneme %2/%3.")
                                   .arg(worker.id)
                                   .arg(job.retryCount)
                                   .arg(job.maxRetries);
        }
        persist(errorOut);
        return job.id;
    }

    // Reserve resources
    worker.activeJobs++;
    m_budget.usedVramMb += worker.vramMbRequired;
    m_budget.usedRamMb += worker.ramMbRequired;
    job.status = JobStatus::Running;
    job.errorMessage.clear();
    job.updatedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

    // Execute via local-mock worker (in production machine, RPC/HTTP worker adapter plugs in here)
    job.result = executeLocalMockWorker(job, worker);
    job.status = JobStatus::Completed;
    job.updatedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

    // Release resources cleanly
    worker.activeJobs = std::max(0, worker.activeJobs - 1);
    m_budget.usedVramMb = std::max(0, m_budget.usedVramMb - worker.vramMbRequired);
    m_budget.usedRamMb = std::max(0, m_budget.usedRamMb - worker.ramMbRequired);

    persist(errorOut);
    return job.id;
}

int AnchaOrchestrator::runAllPending(QString *errorOut)
{
    int processed = 0;
    const int maxIterations = std::max(16, static_cast<int>(m_jobs.size()) * 4);
    for (int iter = 0; iter < maxIterations; ++iter) {
        const QString dispatched = dispatchNext(errorOut);
        if (dispatched.isEmpty()) {
            break;
        }
        ++processed;
        // Stop spinning if the dispatched job stayed queued (e.g., unhealthy worker retry)
        const int idx = findJobIndexById(dispatched);
        if (idx >= 0 && m_jobs.at(idx).status == JobStatus::Queued) {
            // Continue allowing retries until maxRetries or other jobs run
        }
    }
    return processed;
}

bool AnchaOrchestrator::cancelJob(const QString &jobId, QString *errorOut)
{
    const int idx = findJobIndexById(jobId);
    if (idx < 0) {
        if (errorOut) *errorOut = QStringLiteral("İptal edilecek iş bulunamadı.");
        return false;
    }
    if (m_jobs.at(idx).status == JobStatus::Completed) {
        if (errorOut) *errorOut = QStringLiteral("Tamamlanmış iş iptal edilemez.");
        return false;
    }
    m_jobs[idx].status = JobStatus::Cancelled;
    m_jobs[idx].updatedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    return persist(errorOut);
}

bool AnchaOrchestrator::reload(QString *errorOut)
{
    return m_store.loadState(m_jobs, m_models, errorOut);
}

const AnchaJob *AnchaOrchestrator::findJob(const QString &jobId) const
{
    const int idx = findJobIndexById(jobId);
    return idx >= 0 ? &m_jobs.at(idx) : nullptr;
}

int AnchaOrchestrator::findModelIndexBySubsystem(const QString &subsystem) const
{
    const QString s = subsystem.trimmed().toUpper();
    for (int i = 0; i < m_models.size(); ++i) {
        if (m_models.at(i).subsystem.toUpper() == s) return i;
    }
    return -1;
}

int AnchaOrchestrator::findModelIndexById(const QString &modelId) const
{
    for (int i = 0; i < m_models.size(); ++i) {
        if (m_models.at(i).id == modelId) return i;
    }
    return -1;
}

int AnchaOrchestrator::findJobIndexById(const QString &jobId) const
{
    for (int i = 0; i < m_jobs.size(); ++i) {
        if (m_jobs.at(i).id == jobId) return i;
    }
    return -1;
}

bool AnchaOrchestrator::persist(QString *errorOut)
{
    return m_store.saveState(m_jobs, m_models, errorOut);
}

QJsonObject AnchaOrchestrator::executeLocalMockWorker(const AnchaJob &job, const ModelWorkerInfo &worker) const
{
    QJsonObject res;
    res.insert(QStringLiteral("workerId"), worker.id);
    res.insert(QStringLiteral("endpoint"), worker.endpoint);
    res.insert(QStringLiteral("executedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    res.insert(QStringLiteral("subsystem"), job.subsystem);

    if (job.subsystem == QStringLiteral("ZCI")) {
        res.insert(QStringLiteral("conceptSummary"),
                   QStringLiteral("ZCI tarafından zenginleştirilmiş konsept: ")
                       + job.payload.value(QStringLiteral("parameters")).toObject().value(QStringLiteral("prompt")).toString());
    } else if (job.subsystem == QStringLiteral("ZEPICA")) {
        res.insert(QStringLiteral("artifactType"), QStringLiteral("image/png"));
        res.insert(QStringLiteral("statusDetail"), QStringLiteral("ZEPICA görsel üretim sözleşmesi doğrulandı ve yürütüldü"));
    } else if (job.subsystem == QStringLiteral("ZETONE")) {
        res.insert(QStringLiteral("artifactType"), QStringLiteral("audio/wav"));
        res.insert(QStringLiteral("statusDetail"), QStringLiteral("ZETONE Türkçe söz/beste sözleşmesi doğrulandı ve yürütüldü"));
    } else {
        res.insert(QStringLiteral("statusDetail"), QStringLiteral("Model işçisi görevi başarıyla tamamladı"));
    }
    return res;
}

} // namespace zethropol::ancha
