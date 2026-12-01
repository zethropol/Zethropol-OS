#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

namespace zethropol::ancha {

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
    Cancelled = 4
};

struct ModelWorkerInfo {
    QString id;
    QString displayName;
    QString subsystem;     // ZCI, ZEKANS, ZEPICA, ZETONE
    QString schemaVersion; // e.g. zethropol.zepica.ancha-job.v1
    QString endpoint;      // local-mock://... or http(s)://...
    int vramMbRequired = 2048;
    int ramMbRequired = 2048;
    int maxConcurrentJobs = 1;
    int activeJobs = 0;
    bool healthy = true;
};

struct ResourceBudget {
    int totalVramMb = 16384;
    int totalRamMb = 32768;
    int usedVramMb = 0;
    int usedRamMb = 0;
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

QString priorityToString(JobPriority p);
JobPriority priorityFromString(const QString &value);
QString priorityLabelTr(JobPriority p);

QString statusToString(JobStatus s);
JobStatus statusFromString(const QString &value);
QString statusLabelTr(JobStatus s);

QVector<ModelWorkerInfo> defaultModelRegistry();
bool validateJobEnvelope(const QJsonObject &envelope, QString *subsystemOut, QString *errorOut);

} // namespace zethropol::ancha
