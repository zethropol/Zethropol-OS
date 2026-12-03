#include "AnchaOrchestrator.h"

#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <QTimer>
#include <QUrl>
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

ExecutionProfile AnchaOrchestrator::executionProfile() const
{
    return m_budget.profile;
}

bool AnchaOrchestrator::setExecutionProfile(ExecutionProfile profile, QString *errorOut)
{
    const ResourceBudget next = budgetForExecutionProfile(profile);
    m_budget.profile = next.profile;
    m_budget.totalVramMb = next.totalVramMb;
    m_budget.totalRamMb = next.totalRamMb;
    for (ModelWorkerInfo &worker : m_models) {
        if (profile == ExecutionProfile::AnchaProduction) {
            worker.maxConcurrentJobs = (worker.subsystem == QStringLiteral("ZCI")) ? 4 : 2;
        } else {
            worker.maxConcurrentJobs = (worker.subsystem == QStringLiteral("ZCI")) ? 2 : 1;
        }
    }
    return persist(errorOut);
}

OllamaRuntimeConfig AnchaOrchestrator::ollamaConfig() const
{
    return m_ollamaConfig;
}

void AnchaOrchestrator::setOllamaConfig(const OllamaRuntimeConfig &config)
{
    m_ollamaConfig = config;
    if (m_ollamaConfig.timeoutMs < 200) {
        m_ollamaConfig.timeoutMs = 200;
    }
    if (m_ollamaConfig.prodTimeoutMs < 200) {
        m_ollamaConfig.prodTimeoutMs = 200;
    }
}

bool AnchaOrchestrator::allowMockExecution() const
{
    return m_ollamaConfig.allowMockExecution;
}

void AnchaOrchestrator::setAllowMockExecution(bool allow)
{
    m_ollamaConfig.allowMockExecution = allow;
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

QString AnchaOrchestrator::submitZepicaJob(const QString &prompt,
                                           const QString &styleMode,
                                           const QString &profileId,
                                           int width,
                                           int height,
                                           int steps,
                                           JobPriority priority,
                                           QString *errorOut)
{
    const QString mode = styleMode.trimmed().isEmpty() ? QStringLiteral("anime") : styleMode.trimmed().toLower();
    QJsonObject params{
        {QStringLiteral("prompt"), prompt.trimmed()},
        {QStringLiteral("styleMode"), mode},
        {QStringLiteral("width"), width},
        {QStringLiteral("height"), height},
        {QStringLiteral("steps"), steps}
    };
    if (!profileId.trimmed().isEmpty()) {
        params.insert(QStringLiteral("profileId"), profileId.trimmed());
    }
    const QJsonObject env{
        {QStringLiteral("schema"), QStringLiteral("zethropol.zepica.ancha-job.v1")},
        {QStringLiteral("subsystem"), QStringLiteral("ZEPICA")},
        {QStringLiteral("parameters"), params}
    };
    return submitJob(env, priority, QString(), 0, QString(), errorOut);
}

QString AnchaOrchestrator::submitZetoneJob(const QString &topic,
                                           const QString &sampleVerse,
                                           const QString &genreId,
                                           const QString &vocalProfileId,
                                           int tempoBpm,
                                           int durationSeconds,
                                           JobPriority priority,
                                           QString *errorOut)
{
    QJsonObject params{
        {QStringLiteral("topic"), topic.trimmed()},
        {QStringLiteral("genreId"), genreId.trimmed().isEmpty() ? QStringLiteral("anatolian-synth") : genreId.trimmed()},
        {QStringLiteral("vocalProfileId"), vocalProfileId.trimmed().isEmpty() ? QStringLiteral("tr-female-clear") : vocalProfileId.trimmed()},
        {QStringLiteral("tempoBpm"), tempoBpm},
        {QStringLiteral("durationSeconds"), durationSeconds}
    };
    if (!sampleVerse.trimmed().isEmpty()) {
        params.insert(QStringLiteral("sampleVerse"), sampleVerse.trimmed());
    }
    const QJsonObject env{
        {QStringLiteral("schema"), QStringLiteral("zethropol.zetone.ancha-job.v1")},
        {QStringLiteral("subsystem"), QStringLiteral("ZETONE")},
        {QStringLiteral("parameters"), params}
    };
    return submitJob(env, priority, QString(), 0, QString(), errorOut);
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

    // First propagate upstream dependency failures and degraded-continuation blocks cleanly
    bool changed = false;
    for (AnchaJob &job : m_jobs) {
        if (job.status != JobStatus::Queued || job.dependsOnJobId.isEmpty()) continue;
        const int depIdx = findJobIndexById(job.dependsOnJobId);
        if (depIdx < 0) continue;
        const JobStatus depStatus = m_jobs.at(depIdx).status;
        if (depStatus == JobStatus::Failed || depStatus == JobStatus::Cancelled) {
            job.status = JobStatus::Failed;
            job.errorMessage = QStringLiteral("Üst bağımlılık başarısız oldu: %1").arg(job.dependsOnJobId);
            job.updatedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
            changed = true;
        } else if (!m_ollamaConfig.allowMockExecution
                   && (depStatus == JobStatus::Mocked || depStatus == JobStatus::CompletedDegraded)) {
            job.status = JobStatus::Failed;
            job.errorMessage = QStringLiteral("Üst bağımlılık sahte/yedek (mock/degraded) modda tamamlandı; üretim politikasında devam engellendi: %1")
                                   .arg(job.dependsOnJobId);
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
            if (depIdx < 0 || !isJobStatusSatisfied(m_jobs.at(depIdx).status, m_ollamaConfig.allowMockExecution)) {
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

    // Execute via real backend (Ollama / local-cli); mock/fallback only when explicitly enabled
    JobStatus execStatus = JobStatus::Completed;
    QString execErr;
    job.result = executeWorker(job, worker, &execStatus, &execErr);

    // Preserve degraded/mock lineage when continuing from a non-production upstream job
    if (!job.dependsOnJobId.isEmpty()) {
        const int depIdx = findJobIndexById(job.dependsOnJobId);
        if (depIdx >= 0) {
            const AnchaJob &dep = m_jobs.at(depIdx);
            if (dep.status == JobStatus::Mocked || dep.status == JobStatus::CompletedDegraded || jobDegradedUpstream(dep)) {
                job.result.insert(QStringLiteral("degradedUpstream"), true);
                job.result.insert(QStringLiteral("upstreamJobId"), dep.id);
                job.result.insert(QStringLiteral("upstreamStatus"), statusToString(dep.status));
                if (execStatus == JobStatus::Completed) {
                    execStatus = JobStatus::CompletedDegraded;
                    if (job.result.value(QStringLiteral("fallbackReason")).toString().trimmed().isEmpty()) {
                        job.result.insert(QStringLiteral("fallbackReason"),
                                          QStringLiteral("Üst iş (%1) sahte/yedek (%2) çıktısına dayanıyor")
                                              .arg(dep.subsystem, statusToString(dep.status)));
                    }
                }
            }
        }
    }

    job.status = execStatus;
    job.errorMessage = execErr;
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
    m_ollamaConfig = m_store.loadRuntimeConfig();
    ExecutionProfile loadedProfile = ExecutionProfile::DevPc;
    bool migrated = false;
    const bool ok = m_store.loadState(m_jobs, m_models, &loadedProfile, errorOut, &migrated);
    if (ok) {
        const ResourceBudget next = budgetForExecutionProfile(loadedProfile);
        m_budget.profile = next.profile;
        m_budget.totalVramMb = next.totalVramMb;
        m_budget.totalRamMb = next.totalRamMb;
        if (migrated) {
            persist(errorOut);
        }
    }
    return ok;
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
    return m_store.saveState(m_jobs, m_models, m_budget.profile, errorOut);
}

QJsonObject AnchaOrchestrator::executeWorker(const AnchaJob &job,
                                             const ModelWorkerInfo &worker,
                                             JobStatus *statusOut,
                                             QString *errorOut) const
{
    if (statusOut) *statusOut = JobStatus::Completed;
    if (errorOut) errorOut->clear();

    if ((job.subsystem == QStringLiteral("ZCI") || job.subsystem == QStringLiteral("ZEKANS"))
        && (worker.endpoint.startsWith(QStringLiteral("ollama://"))
            || worker.endpoint.startsWith(QStringLiteral("http://"))
            || worker.endpoint.startsWith(QStringLiteral("https://")))) {
        return executeOllamaWorker(job, worker, statusOut, errorOut);
    }

    if (worker.endpoint.startsWith(QStringLiteral("local-cli://"))) {
        const QString binaryName = worker.endpoint.mid(QStringLiteral("local-cli://").size()).trimmed();
        QString cliPath;
        if (job.subsystem == QStringLiteral("ZEPICA")) {
            const QString envPath = qEnvironmentVariable("ZETHROPOL_ZEPICA_CLI").trimmed();
            if (!envPath.isEmpty()) {
                cliPath = QFileInfo::exists(envPath) ? envPath : QString();
            } else if (!binaryName.isEmpty()) {
                cliPath = QStandardPaths::findExecutable(binaryName);
            }
        } else if (job.subsystem == QStringLiteral("ZETONE")) {
            const QString envPath = qEnvironmentVariable("ZETHROPOL_ZETONE_CLI").trimmed();
            if (!envPath.isEmpty()) {
                cliPath = QFileInfo::exists(envPath) ? envPath : QString();
            } else if (!binaryName.isEmpty()) {
                cliPath = QStandardPaths::findExecutable(binaryName);
            }
        } else if (!binaryName.isEmpty()) {
            cliPath = QStandardPaths::findExecutable(binaryName);
        }

        if (cliPath.isEmpty()) {
            const QString missingReason = QStringLiteral("ANCHA CLI işçisi bulunamadı: %1").arg(binaryName);
            if (m_ollamaConfig.allowMockExecution) {
                QJsonObject res = executeLocalMockWorker(job, worker);
                res.insert(QStringLiteral("executionBackend"), QStringLiteral("local-mock-fallback"));
                res.insert(QStringLiteral("fallbackUsed"), true);
                res.insert(QStringLiteral("fallbackReason"), missingReason);
                if (statusOut) *statusOut = JobStatus::CompletedDegraded;
                if (errorOut) *errorOut = missingReason;
                return res;
            }
            if (statusOut) *statusOut = JobStatus::Failed;
            if (errorOut) *errorOut = missingReason;
            return QJsonObject{
                {QStringLiteral("workerId"), worker.id},
                {QStringLiteral("endpoint"), worker.endpoint},
                {QStringLiteral("executionBackend"), QStringLiteral("local-cli")},
                {QStringLiteral("executionProfile"), executionProfileToString(m_budget.profile)},
                {QStringLiteral("fallbackUsed"), false},
                {QStringLiteral("subsystem"), job.subsystem},
                {QStringLiteral("executedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}
            };
        }

        QTemporaryFile tmpFile(QDir::tempPath() + QStringLiteral("/ancha-job-XXXXXX.json"));
        if (!tmpFile.open()) {
            if (statusOut) *statusOut = JobStatus::Failed;
            if (errorOut) *errorOut = QStringLiteral("Geçici ANCHA iş dosyası oluşturulamadı.");
            return QJsonObject{
                {QStringLiteral("workerId"), worker.id},
                {QStringLiteral("endpoint"), worker.endpoint},
                {QStringLiteral("executionBackend"), QStringLiteral("local-cli")},
                {QStringLiteral("fallbackUsed"), false},
                {QStringLiteral("subsystem"), job.subsystem}
            };
        }
        tmpFile.write(QJsonDocument(job.payload).toJson(QJsonDocument::Indented));
        tmpFile.flush();

        const QString artifactRoot = QDir(m_store.baseDataDir())
            .filePath(QStringLiteral("artifacts/") + job.subsystem.toLower());
        auto runCli = [&](const QStringList &args, QByteArray *stdoutOut, QString *stderrOut) -> bool {
            QProcess proc;
            proc.setProgram(cliPath);
            proc.setArguments(args);
            QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
            env.insert(QStringLiteral("ZETHROPOL_PROFILE"), executionProfileToString(m_budget.profile));
            proc.setProcessEnvironment(env);
            proc.start();
            if (!proc.waitForFinished(30000) || proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
                if (stderrOut) {
                    const QString errText = QString::fromUtf8(proc.readAllStandardError()).trimmed();
                    *stderrOut = errText.isEmpty() ? QStringLiteral("çıkış kodu %1").arg(proc.exitCode()) : errText;
                }
                return false;
            }
            if (stdoutOut) *stdoutOut = proc.readAllStandardOutput();
            return true;
        };

        QByteArray rawStdout;
        QString stderrText;
        bool ran = runCli({
            QStringLiteral("--ancha-job"), tmpFile.fileName(),
            QStringLiteral("--output-dir"), artifactRoot
        }, &rawStdout, &stderrText);

        // Backward-compatible fallback for older host CLI binaries (0.1.0-2) without --ancha-job
        if (!ran && stderrText.contains(QStringLiteral("ancha-job"), Qt::CaseInsensitive)) {
            const QJsonObject params = job.payload.value(QStringLiteral("parameters")).toObject();
            QStringList legacyArgs;
            if (job.subsystem == QStringLiteral("ZEPICA")) {
                legacyArgs << QStringLiteral("--prompt") << params.value(QStringLiteral("prompt")).toString()
                           << QStringLiteral("--mode") << params.value(QStringLiteral("styleMode")).toString(QStringLiteral("anime"))
                           << QStringLiteral("--width") << QString::number(params.value(QStringLiteral("width")).toInt(768))
                           << QStringLiteral("--height") << QString::number(params.value(QStringLiteral("height")).toInt(512))
                           << QStringLiteral("--steps") << QString::number(params.value(QStringLiteral("steps")).toInt(28))
                           << QStringLiteral("--output-dir") << artifactRoot
                           << QStringLiteral("--json");
                const QString profId = params.value(QStringLiteral("profileId")).toString().trimmed();
                if (!profId.isEmpty()) legacyArgs << QStringLiteral("--profile") << profId;
            } else if (job.subsystem == QStringLiteral("ZETONE")) {
                legacyArgs << QStringLiteral("--topic") << params.value(QStringLiteral("topic")).toString()
                           << QStringLiteral("--genre") << params.value(QStringLiteral("genreId")).toString(QStringLiteral("anatolian-synth"))
                           << QStringLiteral("--vocal") << params.value(QStringLiteral("vocalProfileId")).toString(QStringLiteral("tr-female-clear"))
                           << QStringLiteral("--tempo") << QString::number(params.value(QStringLiteral("tempoBpm")).toInt(112))
                           << QStringLiteral("--duration") << QString::number(params.value(QStringLiteral("durationSeconds")).toInt(12))
                           << QStringLiteral("--output-dir") << artifactRoot
                           << QStringLiteral("--json");
                const QString verse = params.value(QStringLiteral("sampleVerse")).toString().trimmed();
                if (!verse.isEmpty()) legacyArgs << QStringLiteral("--verse") << verse;
            }
            if (!legacyArgs.isEmpty()) {
                stderrText.clear();
                ran = runCli(legacyArgs, &rawStdout, &stderrText);
            }
        }

        if (!ran) {
            if (statusOut) *statusOut = JobStatus::Failed;
            if (errorOut) {
                *errorOut = QStringLiteral("ANCHA CLI işçisi (%1) başarısız oldu: %2")
                                .arg(binaryName, stderrText);
            }
            return QJsonObject{
                {QStringLiteral("workerId"), worker.id},
                {QStringLiteral("endpoint"), worker.endpoint},
                {QStringLiteral("executionBackend"), QStringLiteral("local-cli")},
                {QStringLiteral("executionProfile"), executionProfileToString(m_budget.profile)},
                {QStringLiteral("fallbackUsed"), false},
                {QStringLiteral("subsystem"), job.subsystem},
                {QStringLiteral("executedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}
            };
        }

        const QJsonDocument outDoc = QJsonDocument::fromJson(rawStdout);
        if (!outDoc.isObject()) {
            if (statusOut) *statusOut = JobStatus::Failed;
            if (errorOut) *errorOut = QStringLiteral("ANCHA CLI işçisi geçerli JSON döndürmedi: %1").arg(binaryName);
            return QJsonObject{
                {QStringLiteral("workerId"), worker.id},
                {QStringLiteral("endpoint"), worker.endpoint},
                {QStringLiteral("executionBackend"), QStringLiteral("local-cli")},
                {QStringLiteral("executionProfile"), executionProfileToString(m_budget.profile)},
                {QStringLiteral("fallbackUsed"), false},
                {QStringLiteral("subsystem"), job.subsystem},
                {QStringLiteral("executedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}
            };
        }

        QJsonObject res = outDoc.object();
        res.insert(QStringLiteral("workerId"), worker.id);
        res.insert(QStringLiteral("endpoint"), worker.endpoint);
        res.insert(QStringLiteral("executionBackend"), QStringLiteral("local-cli"));
        res.insert(QStringLiteral("executionProfile"), executionProfileToString(m_budget.profile));
        res.insert(QStringLiteral("fallbackUsed"), false);
        res.insert(QStringLiteral("executedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
        if (statusOut) *statusOut = JobStatus::Completed;
        return res;
    }

    if (!m_ollamaConfig.allowMockExecution) {
        if (statusOut) *statusOut = JobStatus::Failed;
        if (errorOut) {
            *errorOut = QStringLiteral("Sahte (mock) yürütme devre dışı; gerçek yürütme uç noktası gerekli (%1).")
                            .arg(worker.endpoint);
        }
        return QJsonObject{
            {QStringLiteral("workerId"), worker.id},
            {QStringLiteral("endpoint"), worker.endpoint},
            {QStringLiteral("executionBackend"), QStringLiteral("local-mock")},
            {QStringLiteral("executionProfile"), executionProfileToString(m_budget.profile)},
            {QStringLiteral("fallbackUsed"), false},
            {QStringLiteral("subsystem"), job.subsystem},
            {QStringLiteral("executedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}
        };
    }

    if (statusOut) *statusOut = JobStatus::Mocked;
    return executeLocalMockWorker(job, worker);
}

QJsonObject AnchaOrchestrator::executeOllamaWorker(const AnchaJob &job,
                                                   const ModelWorkerInfo &worker,
                                                   JobStatus *statusOut,
                                                   QString *errorOut) const
{
    const bool isProd = (m_budget.profile == ExecutionProfile::AnchaProduction);
    const bool isZekans = (job.subsystem == QStringLiteral("ZEKANS"));

    QString endpoint = isProd ? m_ollamaConfig.prodEndpoint : m_ollamaConfig.devPcEndpoint;
    QString model = isProd
        ? (isZekans ? m_ollamaConfig.prodZekansModel : m_ollamaConfig.prodZciModel)
        : (isZekans ? m_ollamaConfig.devPcZekansModel : m_ollamaConfig.devPcZciModel);

    // Environment overrides for operator/CI configuration
    const QString envEndpoint = isProd
        ? qEnvironmentVariable("ANCHA_PROD_OLLAMA_URL").trimmed()
        : qEnvironmentVariable("ANCHA_OLLAMA_URL").trimmed();
    if (!envEndpoint.isEmpty()) {
        endpoint = envEndpoint;
    } else if (worker.endpoint.startsWith(QStringLiteral("http://"))
               || worker.endpoint.startsWith(QStringLiteral("https://"))) {
        endpoint = worker.endpoint;
    }

    const QString envModel = isProd
        ? qEnvironmentVariable(isZekans ? "ANCHA_PROD_ZEKANS_MODEL" : "ANCHA_PROD_ZCI_MODEL").trimmed()
        : qEnvironmentVariable(isZekans ? "ANCHA_ZEKANS_MODEL" : "ANCHA_ZCI_MODEL").trimmed();
    if (!envModel.isEmpty()) {
        model = envModel;
    }

    int timeoutMs = isProd ? m_ollamaConfig.prodTimeoutMs : m_ollamaConfig.timeoutMs;
    const int envTimeout = qEnvironmentVariableIntValue("ANCHA_OLLAMA_TIMEOUT_MS");
    if (envTimeout >= 200 && envTimeout <= 120000) {
        timeoutMs = envTimeout;
    }

    auto handleFailure = [&](const QString &reason) -> QJsonObject {
        if (m_ollamaConfig.allowMockExecution) {
            QJsonObject res = executeLocalMockWorker(job, worker);
            res.insert(QStringLiteral("executionBackend"), QStringLiteral("local-mock-fallback"));
            res.insert(QStringLiteral("fallbackUsed"), true);
            res.insert(QStringLiteral("fallbackReason"), reason);
            res.insert(QStringLiteral("ollamaEndpoint"), endpoint);
            res.insert(QStringLiteral("ollamaModel"), model);
            res.insert(QStringLiteral("keepAlive"), QStringLiteral("5m"));
            res.insert(QStringLiteral("passiveStandby"), false);
            if (statusOut) *statusOut = JobStatus::CompletedDegraded;
            if (errorOut) *errorOut = reason;
            return res;
        }
        if (statusOut) *statusOut = JobStatus::Failed;
        if (errorOut) *errorOut = reason;
        return QJsonObject{
            {QStringLiteral("workerId"), worker.id},
            {QStringLiteral("endpoint"), endpoint},
            {QStringLiteral("executionBackend"), QStringLiteral("ollama")},
            {QStringLiteral("executionProfile"), executionProfileToString(m_budget.profile)},
            {QStringLiteral("executedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
            {QStringLiteral("subsystem"), job.subsystem},
            {QStringLiteral("ollamaEndpoint"), endpoint},
            {QStringLiteral("ollamaModel"), model},
            {QStringLiteral("keepAlive"), QStringLiteral("5m")},
            {QStringLiteral("passiveStandby"), false},
            {QStringLiteral("fallbackUsed"), false}
        };
    };

    const QUrl url(endpoint);
    if (!url.isValid() || (url.scheme() != QStringLiteral("http") && url.scheme() != QStringLiteral("https"))) {
        return handleFailure(QStringLiteral("Geçersiz Ollama uç noktası: %1").arg(endpoint));
    }

    const QJsonObject params = job.payload.value(QStringLiteral("parameters")).toObject();
    QString prompt = params.value(QStringLiteral("prompt")).toString().trimmed();
    if (prompt.isEmpty()) {
        prompt = params.value(QStringLiteral("task")).toString().trimmed();
    }
    if (prompt.isEmpty()) {
        prompt = QStringLiteral("Zethropol OS görevi");
    }

    QJsonObject options{
        {QStringLiteral("temperature"), isZekans ? 0.15 : 0.35}
    };
    if (!isZekans) {
        options.insert(QStringLiteral("num_predict"), 256);
    }

    QJsonObject reqBody{
        {QStringLiteral("model"), model},
        {QStringLiteral("prompt"), prompt},
        {QStringLiteral("stream"), false},
        {QStringLiteral("keep_alive"), QStringLiteral("5m")},
        {QStringLiteral("options"), options}
    };
    if (!isZekans) {
        reqBody.insert(QStringLiteral("think"), false);
    }

    QNetworkAccessManager nam;
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool timedOut = false;
    QNetworkReply *reply = nam.post(req, QJsonDocument(reqBody).toJson(QJsonDocument::Compact));
    QObject::connect(reply, &QNetworkReply::finished, &loop, [&]() {
        timer.stop();
        loop.quit();
    });
    QObject::connect(&timer, &QTimer::timeout, &loop, [&]() {
        timedOut = true;
        if (reply->isRunning()) {
            reply->abort();
        }
        loop.quit();
    });
    timer.start(timeoutMs);
    loop.exec();

    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QNetworkReply::NetworkError netErr = reply->error();
    const QString errStr = reply->errorString();
    const QByteArray raw = reply->isOpen() ? reply->readAll() : QByteArray();
    reply->deleteLater();

    if (timedOut) {
        return handleFailure(QStringLiteral("Ollama isteği zaman aşımına uğradı (%1 ms)").arg(timeoutMs));
    }

    if (netErr != QNetworkReply::NoError || httpStatus < 200 || httpStatus >= 300) {
        const QJsonDocument errDoc = QJsonDocument::fromJson(raw);
        const QString apiErr = errDoc.isObject()
            ? errDoc.object().value(QStringLiteral("error")).toString().trimmed()
            : QString();
        const QString detail = apiErr.isEmpty() ? errStr : apiErr;
        return handleFailure(QStringLiteral("Ollama erişilemedi veya model hazır değil (HTTP %1: %2)")
                                 .arg(httpStatus)
                                 .arg(detail));
    }

    const QJsonDocument doc = QJsonDocument::fromJson(raw);
    if (!doc.isObject()) {
        return handleFailure(QStringLiteral("Ollama geçersiz JSON yanıtı döndürdü."));
    }

    const QJsonObject obj = doc.object();
    const QString text = obj.value(QStringLiteral("response")).toString().trimmed();
    if (text.isEmpty()) {
        const QString apiErr = obj.value(QStringLiteral("error")).toString().trimmed();
        return handleFailure(apiErr.isEmpty()
            ? QStringLiteral("Ollama boş yanıt döndürdü.")
            : QStringLiteral("Ollama hatası: %1").arg(apiErr));
    }

    QJsonObject res;
    res.insert(QStringLiteral("workerId"), worker.id);
    res.insert(QStringLiteral("endpoint"), endpoint);
    res.insert(QStringLiteral("executionBackend"), QStringLiteral("ollama"));
    res.insert(QStringLiteral("executionProfile"), executionProfileToString(m_budget.profile));
    res.insert(QStringLiteral("executedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    res.insert(QStringLiteral("subsystem"), job.subsystem);
    res.insert(QStringLiteral("ollamaEndpoint"), endpoint);
    res.insert(QStringLiteral("ollamaModel"), model);
    res.insert(QStringLiteral("keepAlive"), QStringLiteral("5m"));
    res.insert(QStringLiteral("passiveStandby"), false);
    res.insert(QStringLiteral("fallbackUsed"), false);
    res.insert(QStringLiteral("response"), text);
    if (job.subsystem == QStringLiteral("ZCI")) {
        res.insert(QStringLiteral("conceptSummary"), text);
    } else {
        res.insert(QStringLiteral("statusDetail"), QStringLiteral("Zekans Ollama modeli ile görev üretildi"));
    }
    if (statusOut) *statusOut = JobStatus::Completed;
    return res;
}

QJsonObject AnchaOrchestrator::executeLocalMockWorker(const AnchaJob &job, const ModelWorkerInfo &worker) const
{
    QJsonObject res;
    res.insert(QStringLiteral("workerId"), worker.id);
    res.insert(QStringLiteral("endpoint"), worker.endpoint);
    res.insert(QStringLiteral("executionBackend"), QStringLiteral("local-mock"));
    res.insert(QStringLiteral("executionProfile"), executionProfileToString(m_budget.profile));
    res.insert(QStringLiteral("executedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    res.insert(QStringLiteral("subsystem"), job.subsystem);

    if (job.subsystem == QStringLiteral("ZCI")) {
        res.insert(QStringLiteral("conceptSummary"),
                   QStringLiteral("ZCI tarafından zenginleştirilmiş konsept: ")
                       + job.payload.value(QStringLiteral("parameters")).toObject().value(QStringLiteral("prompt")).toString());
    } else if (job.subsystem == QStringLiteral("ZEPICA")) {
        const QString styleMode = job.payload.value(QStringLiteral("parameters")).toObject()
                                      .value(QStringLiteral("styleMode")).toString(QStringLiteral("anime"));
        res.insert(QStringLiteral("artifactType"), QStringLiteral("image/png"));
        res.insert(QStringLiteral("mode"), styleMode);
        res.insert(QStringLiteral("statusDetail"), QStringLiteral("ZEPICA görsel üretim sözleşmesi doğrulandı ve yürütüldü"));
    } else if (job.subsystem == QStringLiteral("ZETONE")) {
        res.insert(QStringLiteral("artifactType"), QStringLiteral("audio/wav"));
        res.insert(QStringLiteral("turkishPhoneticsApplied"), true);
        res.insert(QStringLiteral("statusDetail"), QStringLiteral("ZETONE Türkçe söz/beste sözleşmesi doğrulandı ve yürütüldü"));
    } else {
        res.insert(QStringLiteral("statusDetail"), QStringLiteral("Model işçisi görevi başarıyla tamamladı"));
    }
    return res;
}

} // namespace zethropol::ancha
