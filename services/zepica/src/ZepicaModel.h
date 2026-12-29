#pragma once

#include "ZepicaDesigner.h"
#include "ZepicaEngine.h"
#include "ZepicaModelManager.h"

#include <QAbstractListModel>
#include <QPointer>
#include <QProcess>
#include <QString>
#include <QThread>
#include <QVariantList>
#include <QVector>

#include <atomic>
#include <functional>
#include <deque>
#include <map>
#include <memory>

namespace zethropol::zepica {

struct SdCppProbeSnapshot;

class ZepicaModel : public QAbstractListModel {
    Q_OBJECT

    Q_PROPERTY(QString dataDir READ dataDir WRITE setDataDir NOTIFY dataDirChanged)
    Q_PROPERTY(QString activeMode READ activeMode WRITE setActiveMode NOTIFY activeModeChanged)
    Q_PROPERTY(QString filterMode READ filterMode WRITE setFilterMode NOTIFY filterModeChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countsChanged)
    Q_PROPERTY(int filteredCount READ filteredCount NOTIFY countsChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QString lastGeneratedImagePath READ lastGeneratedImagePath NOTIFY lastGeneratedChanged)
    Q_PROPERTY(QString lastGeneratedSummary READ lastGeneratedSummary NOTIFY lastGeneratedChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY asyncTaskChanged)
    Q_PROPERTY(QString activeTaskId READ activeTaskId NOTIFY asyncTaskChanged)
    Q_PROPERTY(QString activeTaskState READ activeTaskState NOTIFY asyncTaskChanged)
    Q_PROPERTY(int activeTaskProgress READ activeTaskProgress NOTIFY asyncTaskChanged)
    Q_PROPERTY(QString selectedModelId READ selectedModelId WRITE setSelectedModelId NOTIFY selectedModelIdChanged)
    Q_PROPERTY(bool autoModelRouting READ autoModelRouting WRITE setAutoModelRouting NOTIFY autoModelRoutingChanged)
    Q_PROPERTY(bool modelCatalogVerifying READ modelCatalogVerifying NOTIFY modelCatalogVerifyingChanged)
    Q_PROPERTY(bool modelDownloadActive READ modelDownloadActive NOTIFY modelDownloadChanged)
    Q_PROPERTY(QString downloadingModelId READ downloadingModelId NOTIFY modelDownloadChanged)
    Q_PROPERTY(int modelDownloadProgress READ modelDownloadProgress NOTIFY modelDownloadChanged)
    Q_PROPERTY(QString modelDownloadStatus READ modelDownloadStatus NOTIFY modelDownloadChanged)
    Q_PROPERTY(QString activeBackend READ activeBackend NOTIFY activeBackendChanged)
    Q_PROPERTY(QObject *designer READ designer CONSTANT)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        CreatedAtRole,
        PromptRole,
        NegativePromptRole,
        ModeRole,
        ModeLabelRole,
        ProfileIdRole,
        ProfileNameRole,
        WidthRole,
        HeightRole,
        StepsRole,
        CfgScaleRole,
        SeedRole,
        BackendRole,
        ImagePathRole,
        MetadataPathRole,
        StatusRole,
        BackendModeRole,
        OutputKindRole,
        EvidenceSourceRole,
        ModelIdRole,
        ModelVersionRole,
        Sha256Role,
        IsLocalPreviewRole,
        ImageExistsRole
    };

    explicit ZepicaModel(const QString &baseDataDir = QString(), QObject *parent = nullptr);
    ~ZepicaModel() override;

    void applyConfig(const ZepicaConfig &config);
    bool modelCatalogVerifying() const;
    QString activeBackend() const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString dataDir() const;
    void setDataDir(const QString &dir);

    QString activeMode() const;
    void setActiveMode(const QString &mode);

    QString filterMode() const;
    void setFilterMode(const QString &mode);

    int totalCount() const;
    int filteredCount() const;
    QString lastError() const;
    QString lastGeneratedImagePath() const;
    QString lastGeneratedSummary() const;

    bool busy() const;
    QString activeTaskId() const;
    QString activeTaskState() const;
    int activeTaskProgress() const;

    QString selectedModelId() const;
    void setSelectedModelId(const QString &modelId);

    bool autoModelRouting() const;
    void setAutoModelRouting(bool enabled);

    Q_INVOKABLE QVariantMap previewPipelineRoute(const QString &prompt,
                                                 const QString &mode,
                                                 const QString &initImagePath = QString(),
                                                 const QString &maskImagePath = QString()) const;

    ZepicaEngine &engine();
    ZepicaModelManager &modelManager();
    QObject *designer() { return &m_designer; }

    struct DeleteFileOps {
        std::function<bool(const QString &)> existsFn;
        std::function<bool(const QString &, const QString &)> renameFn;
        std::function<bool(const QString &)> removeFn;
    };
    void setDeleteFileOpsForTesting(DeleteFileOps ops);

    Q_INVOKABLE QVariantList modelCatalogEntries() const;
    Q_INVOKABLE void refreshModelCatalog();
    Q_INVOKABLE bool startModelDownload(const QString &modelId, bool licenseConsentAccepted = false);
    Q_INVOKABLE bool cancelModelDownload();
    bool modelDownloadActive() const;
    QString downloadingModelId() const;
    int modelDownloadProgress() const;
    QString modelDownloadStatus() const;
    Q_INVOKABLE QVariantList libraryRecords(const QString &searchText = QString(),
                                            const QString &modeFilter = QStringLiteral("all"),
                                            const QString &modelFilter = QStringLiteral("all"),
                                            const QString &backendFilter = QStringLiteral("all"),
                                            const QString &evidenceFilter = QStringLiteral("all"),
                                            const QString &dateFilter = QString()) const;
    Q_INVOKABLE QVariantMap verifyRecordIntegrity(const QString &recordId) const;
    Q_INVOKABLE QVariantList profilesForMode(const QString &mode) const;
    Q_INVOKABLE bool generateImage(const QString &prompt,
                                   const QString &negativePrompt,
                                   const QString &mode,
                                   const QString &profileId,
                                   int width,
                                   int height,
                                   int steps,
                                   double cfgScale,
                                   qint64 seed,
                                   const QString &backend = QStringLiteral("local-dev"),
                                   const QString &anchaEndpoint = QString());
    Q_INVOKABLE QVariantMap validateInputImage(const QString &filePathOrUrl) const;
    Q_INVOKABLE QVariantMap createCenterCircleMask(const QString &initImagePath, int diameterPct = 64) const;
    Q_INVOKABLE QString submitAsyncGeneration(const QString &prompt,
                                              const QString &negativePrompt,
                                              const QString &mode,
                                              const QString &profileId,
                                              int width,
                                              int height,
                                              int steps,
                                              double cfgScale,
                                              qint64 seed,
                                              const QString &modelId = QString(),
                                              const QString &preferredBackendId = QStringLiteral("auto"),
                                              bool allowCpuFallback = false,
                                              int timeoutMs = 0,
                                              const QString &initImagePath = QString(),
                                              const QString &maskImagePath = QString(),
                                              double strength = 0.75);
    Q_INVOKABLE bool cancelActiveTask();
    Q_INVOKABLE bool deleteRecord(const QString &id);
    Q_INVOKABLE QString diagnosticFilePath(const QString &taskId) const;
    Q_INVOKABLE QString diagnosticLog(const QString &taskId) const;
    Q_INVOKABLE bool deleteDiagnostic(const QString &taskId);
    Q_INVOKABLE bool reload();

signals:
    void dataDirChanged();
    void activeModeChanged();
    void filterModeChanged();
    void countsChanged();
    void lastErrorChanged();
    void lastGeneratedChanged();
    void asyncTaskChanged();
    void selectedModelIdChanged();
    void autoModelRoutingChanged();
    void modelCatalogChanged();
    void modelCatalogVerifyingChanged();
    void modelDownloadChanged();
    void activeBackendChanged();

private:
    struct PendingAsyncTask {
        GenerationRequest request;
        GenerationExecutionPlan plan;
    };

    struct PendingProbeRequest {
        GenerationRequest request;
        ModelCatalogEntry model;
        QString preferredBackendId;
        bool allowCpuFallback = false;
        int timeoutMs = 0;
    };

    struct ModelDownloadFile {
        QString fileName;
        QString url;
    };

    void connectAsyncRunnerSignals();
    void startNextModelDownloadFile();
    static QVector<ModelDownloadFile> downloadFilesForModel(const QString &modelId);
    QString submitPreparedAsync(const PendingProbeRequest &pending);
    void drainSdCppProbeQueue(const SdCppProbeSnapshot &snapshot);
    void rebuildVisibleIndices();
    void setLastError(const QString &err);

    ZepicaEngine m_engine;
    ZepicaModelManager m_modelManager;
    ZepicaDesigner m_designer;
    QVector<GenerationRecord> m_records;
    QVector<int> m_visibleIndices;
    QString m_activeMode = QStringLiteral("anime");
    QString m_filterMode = QStringLiteral("all");
    QString m_lastError;
    QString m_lastGeneratedImagePath;
    QString m_lastGeneratedSummary;

    bool m_busy = false;
    QString m_activeTaskId;
    bool m_modelCatalogVerifying = false;
    quint64 m_verifyGeneration = 0;
    QPointer<QThread> m_verifyThread;
    std::shared_ptr<std::atomic_bool> m_aliveFlag = std::make_shared<std::atomic_bool>(true);
    QString m_activeTaskState;
    int m_activeTaskProgress = 0;
    QString m_selectedModelId = QStringLiteral("illustrious-xl-v2.0");
    bool m_autoModelRouting = true;
    std::map<QString, PendingAsyncTask> m_pendingAsync;
    std::deque<PendingProbeRequest> m_pendingProbeRequests;
    bool m_sdCppProbeWaitActive = false;
    bool m_modelDownloadActive = false;
    QString m_downloadingModelId;
    int m_modelDownloadProgress = 0;
    QString m_modelDownloadStatus;
    QVector<ModelDownloadFile> m_downloadQueue;
    int m_downloadTotalFiles = 0;
    int m_downloadCompletedFiles = 0;
    QPointer<QProcess> m_downloadProcess;
    DeleteFileOps m_deleteFileOps;
};

} // namespace zethropol::zepica
