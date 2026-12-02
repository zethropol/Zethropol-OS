#pragma once

#include "AnchaOrchestrator.h"

#include <QAbstractListModel>
#include <QString>
#include <QVariantList>

namespace zethropol::ancha {

class AnchaModel : public QAbstractListModel {
    Q_OBJECT

    Q_PROPERTY(QString dataDir READ dataDir WRITE setDataDir NOTIFY dataDirChanged)
    Q_PROPERTY(QString executionProfile READ executionProfile WRITE setExecutionProfile NOTIFY stateChanged)
    Q_PROPERTY(QString executionProfileLabel READ executionProfileLabel NOTIFY stateChanged)
    Q_PROPERTY(int totalJobs READ totalJobs NOTIFY stateChanged)
    Q_PROPERTY(int queuedJobs READ queuedJobs NOTIFY stateChanged)
    Q_PROPERTY(int completedJobs READ completedJobs NOTIFY stateChanged)
    Q_PROPERTY(int failedJobs READ failedJobs NOTIFY stateChanged)
    Q_PROPERTY(int totalVramMb READ totalVramMb NOTIFY stateChanged)
    Q_PROPERTY(int totalRamMb READ totalRamMb NOTIFY stateChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        PipelineIdRole,
        StepIndexRole,
        SubsystemRole,
        SchemaRole,
        PriorityLabelRole,
        StatusRole,
        StatusLabelRole,
        ErrorRole,
        CreatedAtRole
    };

    explicit AnchaModel(const QString &baseDataDir = QString(), QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString dataDir() const;
    void setDataDir(const QString &dir);

    QString executionProfile() const;
    QString executionProfileLabel() const;
    void setExecutionProfile(const QString &profile);

    int totalJobs() const;
    int queuedJobs() const;
    int completedJobs() const;
    int failedJobs() const;
    int totalVramMb() const;
    int totalRamMb() const;
    QString lastError() const;

    Q_INVOKABLE QVariantList modelWorkers() const;
    Q_INVOKABLE bool startCreativePipeline(const QString &themePrompt,
                                           const QString &genreId = QStringLiteral("anatolian-synth"),
                                           const QString &imageStyleMode = QStringLiteral("anime"));
    Q_INVOKABLE int runQueue();
    Q_INVOKABLE bool toggleModelHealth(const QString &modelId);
    Q_INVOKABLE bool reload();

signals:
    void dataDirChanged();
    void stateChanged();
    void lastErrorChanged();

private:
    void setLastError(const QString &err);

    AnchaOrchestrator m_orch;
    QString m_lastError;
};

} // namespace zethropol::ancha
