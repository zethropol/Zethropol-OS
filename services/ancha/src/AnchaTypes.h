#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace zethropol::ancha {

enum class ExecutionProfile {
    DevPc = 0,
    AnchaProduction = 1
};

enum class JobPriority {
    Low = 0,
    Normal = 1,
    High = 2,
    Critical = 3
};

enum class JobStatus {
    Queued = 0,
    Running = 1,
    Completed = 2,
    Failed = 3,
    Cancelled = 4,
    Mocked = 5,
    CompletedDegraded = 6
};

struct ModelWorkerInfo {
    QString id;
    QString displayName;
    QString subsystem;     // ZCI, ZEKANS, ZEPICA, ZETONE
    QString schemaVersion; // e.g. zethropol.zepica.ancha-job.v1
    QString endpoint;      // local-cli://..., local-mock://..., or http(s)://...
    QStringList capabilities;
    int vramMbRequired = 2048;
    int ramMbRequired = 2048;
    int maxConcurrentJobs = 1;
    int activeJobs = 0;
    bool healthy = true;
};

struct ResourceBudget {
    ExecutionProfile profile = ExecutionProfile::DevPc;
    int totalVramMb = 16384;
    int totalRamMb = 32768;
    int usedVramMb = 0;
    int usedRamMb = 0;
};

struct OllamaRuntimeConfig {
    QString devPcEndpoint = QStringLiteral("http://127.0.0.1:11434/api/generate");
    QString devPcZciModel = QStringLiteral("gemma3:4b");
    QString devPcZekansModel = QStringLiteral("gemma3:4b");
    QString prodEndpoint = QStringLiteral("http://127.0.0.1:11434/api/generate");
    QString prodZciModel = QStringLiteral("gemma3:12b");
    QString prodZekansModel = QStringLiteral("qwen2.5-coder:14b");
    int timeoutMs = 4000;
    int prodTimeoutMs = 15000;
    bool allowMockExecution = false;
    QString configSource;
};

struct AnchaJob {
    QString id;
    QString pipelineId;
    int stepIndex = 0;
    QString dependsOnJobId;
    QString schema;
    QString subsystem;
    QString modelId;
    JobPriority priority = JobPriority::Normal;
    JobStatus status = JobStatus::Queued;
    QJsonObject payload;
    QJsonObject result;
    QString errorMessage;
    int retryCount = 0;
    int maxRetries = 2;
    QString createdAt;
    QString updatedAt;
};

QString executionProfileToString(ExecutionProfile p);
ExecutionProfile executionProfileFromString(const QString &value, bool *ok = nullptr);
QString executionProfileLabelTr(ExecutionProfile p);
ResourceBudget budgetForExecutionProfile(ExecutionProfile p);

QString priorityToString(JobPriority p);
JobPriority priorityFromString(const QString &value);
QString priorityLabelTr(JobPriority p);

QString statusToString(JobStatus s);
JobStatus statusFromString(const QString &value);
QString statusLabelTr(JobStatus s);
bool isJobStatusSatisfied(JobStatus s, bool allowDegradedContinuation = false);
bool jobDegradedUpstream(const AnchaJob &job);

QString jobExecutionBackend(const AnchaJob &job);
QString jobUsedModel(const AnchaJob &job);
bool jobFallbackUsed(const AnchaJob &job);
QString jobFallbackReason(const AnchaJob &job);
QString jobExecutionModeLabelTr(const AnchaJob &job);
QStringList jobArtifactPaths(const AnchaJob &job);

QVector<ModelWorkerInfo> defaultModelRegistry();
bool validateJobEnvelope(const QJsonObject &envelope, QString *subsystemOut, QString *errorOut);

} // namespace zethropol::ancha
