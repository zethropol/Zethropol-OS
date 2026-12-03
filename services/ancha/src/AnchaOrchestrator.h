#pragma once

#include "AnchaStore.h"
#include "AnchaTypes.h"

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace zethropol::ancha {

class AnchaOrchestrator {
public:
    explicit AnchaOrchestrator(const QString &baseDataDir = QString());

    AnchaStore &store();
    const AnchaStore &store() const;

    ResourceBudget budget() const;
    void setResourceBudget(int totalVramMb, int totalRamMb);

    ExecutionProfile executionProfile() const;
    bool setExecutionProfile(ExecutionProfile profile, QString *errorOut = nullptr);

    OllamaRuntimeConfig ollamaConfig() const;
    void setOllamaConfig(const OllamaRuntimeConfig &config);

    bool allowMockExecution() const;
    void setAllowMockExecution(bool allow);

    const QVector<ModelWorkerInfo> &models() const;
    const QVector<AnchaJob> &jobs() const;

    bool registerModel(const ModelWorkerInfo &worker, QString *errorOut = nullptr);
    bool setModelHealth(const QString &modelId, bool healthy, QString *errorOut = nullptr);

    QString submitJob(const QJsonObject &envelope,
                      JobPriority priority = JobPriority::Normal,
                      const QString &pipelineId = QString(),
                      int stepIndex = 0,
                      const QString &dependsOnJobId = QString(),
                      QString *errorOut = nullptr);

    QString submitZepicaJob(const QString &prompt,
                            const QString &styleMode = QStringLiteral("anime"),
                            const QString &profileId = QString(),
                            int width = 768,
                            int height = 512,
                            int steps = 28,
                            JobPriority priority = JobPriority::Normal,
                            QString *errorOut = nullptr);

    QString submitZetoneJob(const QString &topic,
                            const QString &sampleVerse = QString(),
                            const QString &genreId = QStringLiteral("anatolian-synth"),
                            const QString &vocalProfileId = QStringLiteral("tr-female-clear"),
                            int tempoBpm = 112,
                            int durationSeconds = 12,
                            JobPriority priority = JobPriority::Normal,
                            QString *errorOut = nullptr);

    // Multi-step orchestration pipeline: ZCI concept -> ZETONE music + ZEPICA cover art
    QStringList submitCreativePipeline(const QString &themePrompt,
                                       const QString &genreId = QStringLiteral("anatolian-synth"),
                                       const QString &imageStyleMode = QStringLiteral("anime"),
                                       QString *pipelineIdOut = nullptr,
                                       QString *errorOut = nullptr);

    // Dispatches highest-priority eligible queued job; returns dispatched job ID or empty if none runnable
    QString dispatchNext(QString *errorOut = nullptr);
    int runAllPending(QString *errorOut = nullptr);
    bool cancelJob(const QString &jobId, QString *errorOut = nullptr);
    bool reload(QString *errorOut = nullptr);

    const AnchaJob *findJob(const QString &jobId) const;

private:
    int findModelIndexBySubsystem(const QString &subsystem) const;
    int findModelIndexById(const QString &modelId) const;
    int findJobIndexById(const QString &jobId) const;
    bool persist(QString *errorOut);
    QJsonObject executeWorker(const AnchaJob &job,
                              const ModelWorkerInfo &worker,
                              JobStatus *statusOut,
                              QString *errorOut) const;
    QJsonObject executeOllamaWorker(const AnchaJob &job,
                                    const ModelWorkerInfo &worker,
                                    JobStatus *statusOut,
                                    QString *errorOut) const;
    QJsonObject executeLocalMockWorker(const AnchaJob &job, const ModelWorkerInfo &worker) const;

    AnchaStore m_store;
    ResourceBudget m_budget;
    OllamaRuntimeConfig m_ollamaConfig;
    QVector<ModelWorkerInfo> m_models;
    QVector<AnchaJob> m_jobs;
};

} // namespace zethropol::ancha
