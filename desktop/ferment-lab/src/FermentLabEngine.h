#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class FermentLabEngine : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QVariantList activeBatches READ activeBatches NOTIFY dataChanged)
    Q_PROPERTY(QVariantList archivedBatches READ archivedBatches NOTIFY dataChanged)
    Q_PROPERTY(QVariantList starters READ starters NOTIFY dataChanged)
    Q_PROPERTY(QVariantList recipes READ recipes NOTIFY recipesChanged)
    Q_PROPERTY(QVariantList safetyGuides READ safetyGuides CONSTANT)
    Q_PROPERTY(QVariantList troubleshootingGuides READ troubleshootingGuides CONSTANT)
    Q_PROPERTY(int activeBatchCount READ activeBatchCount NOTIFY dataChanged)
    Q_PROPERTY(int dueAlertCount READ dueAlertCount NOTIFY dataChanged)
    Q_PROPERTY(bool desktopNotificationsEnabled READ desktopNotificationsEnabled WRITE setDesktopNotificationsEnabled NOTIFY settingsChanged)
    Q_PROPERTY(bool webImportBusy READ webImportBusy NOTIFY webImportChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)
    Q_PROPERTY(QString recipeCategoryFilter READ recipeCategoryFilter WRITE setRecipeCategoryFilter NOTIFY recipesChanged)
    Q_PROPERTY(QString recipeSearchQuery READ recipeSearchQuery WRITE setRecipeSearchQuery NOTIFY recipesChanged)

public:
    explicit FermentLabEngine(const QString &dataDirOverride = QString(), QObject *parent = nullptr);

    QVariantList activeBatches() const;
    QVariantList archivedBatches() const;
    QVariantList starters() const;
    QVariantList recipes() const;
    QVariantList safetyGuides() const;
    QVariantList troubleshootingGuides() const;

    int activeBatchCount() const;
    int dueAlertCount() const;
    bool desktopNotificationsEnabled() const { return m_desktopNotificationsEnabled; }
    void setDesktopNotificationsEnabled(bool enabled);
    bool webImportBusy() const { return m_webImportBusy; }
    QString statusMessage() const { return m_statusMessage; }

    QString recipeCategoryFilter() const { return m_recipeCategoryFilter; }
    void setRecipeCategoryFilter(const QString &cat);
    QString recipeSearchQuery() const { return m_recipeSearchQuery; }
    void setRecipeSearchQuery(const QString &q);

    // Batch lifecycle
    Q_INVOKABLE QString startBatchFromRecipe(const QString &recipeId,
                                             const QString &customName = QString(),
                                             double ambientTempC = 22.0,
                                             const QString &notes = QString());
    Q_INVOKABLE QString startCustomBatch(const QString &name,
                                         const QString &category,
                                         double ambientTempC,
                                         double idealTempC,
                                         double stage1Hours,
                                         const QString &stage1Name,
                                         double burpIntervalHours = 0.0,
                                         const QString &notes = QString());
    Q_INVOKABLE bool advanceBatchStage(const QString &batchId);
    Q_INVOKABLE bool recordBurp(const QString &batchId);
    Q_INVOKABLE bool updateBatchTemp(const QString &batchId, double ambientTempC);
    Q_INVOKABLE bool addObservation(const QString &batchId,
                                    double tempC,
                                    double phValue,
                                    double volumeMultiplier,
                                    const QString &tags,
                                    const QString &note,
                                    const QString &photoPathOrUrl = QString());
    Q_INVOKABLE bool updateBatch(const QString &batchId,
                                 const QString &name,
                                 const QString &category,
                                 double ambientTempC,
                                 const QString &notes);
    Q_INVOKABLE bool finishBatch(const QString &batchId, bool succeeded, int rating, const QString &closingNote);
    Q_INVOKABLE QString repeatArchivedBatch(const QString &batchId);
    Q_INVOKABLE bool deleteBatch(const QString &batchId);

    // Sourdough Starter Special Mode
    Q_INVOKABLE QString addStarter(const QString &name,
                                   const QString &flourType,
                                   const QString &mode,
                                   const QString &ratio,
                                   int hydrationPct,
                                   double ambientTempC = 22.0);
    Q_INVOKABLE bool feedStarter(const QString &starterId,
                                 const QString &ratio = QString(),
                                 double peakRiseMultiplier = 0.0,
                                 const QString &note = QString());
    Q_INVOKABLE bool setStarterMode(const QString &starterId, const QString &mode);
    Q_INVOKABLE bool updateStarter(const QString &starterId,
                                   const QString &name,
                                   const QString &flourType,
                                   const QString &mode,
                                   const QString &ratio,
                                   int hydrationPct);
    Q_INVOKABLE bool deleteStarter(const QString &starterId);

    // Recipes (Manual + Web Search & URL Import)
    Q_INVOKABLE QString addCustomRecipe(const QString &title,
                                        const QString &category,
                                        const QString &summary,
                                        double idealTempC,
                                        double totalHours,
                                        const QString &ingredientsText,
                                        const QString &stepsText,
                                        double burpIntervalHours = 0.0,
                                        const QString &sourceUrl = QString());
    Q_INVOKABLE bool updateCustomRecipe(const QString &recipeId,
                                        const QString &title,
                                        const QString &category,
                                        double idealTempC,
                                        double totalHours,
                                        const QString &ingredientsText,
                                        const QString &stepsText,
                                        double burpIntervalHours = 0.0);
    Q_INVOKABLE bool deleteCustomRecipe(const QString &recipeId);
    Q_INVOKABLE void importRecipeFromUrl(const QString &urlText);
    Q_INVOKABLE void searchAndImportRecipe(const QString &query);

    // Backup & Export
    Q_INVOKABLE bool exportDataJson(const QString &filePathOrUrl) const;
    Q_INVOKABLE bool importDataJson(const QString &filePathOrUrl);
    Q_INVOKABLE bool exportJournalMarkdown(const QString &filePathOrUrl) const;

    // Calculators
    Q_INVOKABLE QVariantMap calculateBrine(double vegetableGrams, double waterGrams, double saltPct) const;
    Q_INVOKABLE QVariantMap calculateStarterFeed(double targetTotalGrams, int ratioParts, int hydrationPct) const;
    Q_INVOKABLE QVariantMap calculateKombucha(double liters) const;
    Q_INVOKABLE QVariantMap estimateTempDuration(double baseHours, double idealTempC, double actualTempC) const;

    // Notifications & Tick
    Q_INVOKABLE int checkDueReminders(bool sendNotifications = true);
    Q_INVOKABLE void sendTestNotification();

    // Pure helpers (also unit-tested)
    static double adjustedHoursForTemp(double baseHours, double idealTempC, double ambientTempC);
    static QVariantMap parseRecipeHtml(const QString &html, const QString &sourceUrl);

signals:
    void dataChanged();
    void recipesChanged();
    void settingsChanged();
    void webImportChanged();
    void statusChanged();

private:
    struct StageDef {
        QString name;
        double targetHours = 24.0;
        double burpIntervalHours = 0.0;
        QString note;
    };

    struct Observation {
        qint64 timestampMs = 0;
        double tempC = 22.0;
        double ph = 0.0;
        double volumeMultiplier = 1.0;
        QString tags;
        QString note;
        QString photoPath;
    };

    struct Batch {
        QString id;
        QString name;
        QString category;
        QString recipeId;
        QString status = QStringLiteral("active"); // active, completed, failed
        qint64 startedAtMs = 0;
        qint64 stageStartedAtMs = 0;
        qint64 finishedAtMs = 0;
        qint64 lastBurpMs = 0;
        int currentStageIndex = 0;
        double ambientTempC = 22.0;
        double idealTempC = 22.0;
        int rating = 0;
        QString notes;
        bool notifiedStageDone = false;
        bool notifiedBurpDue = false;
        QList<StageDef> stages;
        QList<Observation> observations;
    };

    struct Starter {
        QString id;
        QString name;
        QString flourType;
        QString mode = QStringLiteral("room"); // room, fridge
        int feedIntervalHours = 12;
        QString ratio = QStringLiteral("1:2:2");
        int hydrationPct = 100;
        double ambientTempC = 22.0;
        double peakRiseMultiplier = 2.0;
        qint64 lastFedMs = 0;
        int feedCount = 0;
        bool notifiedFeedDue = false;
        QString notes;
    };

    struct Recipe {
        QString id;
        QString title;
        QString category;
        QString summary;
        double idealTempC = 22.0;
        double totalHours = 24.0;
        double burpIntervalHours = 0.0;
        QStringList ingredients;
        QStringList steps;
        QList<StageDef> stages;
        QString sourceUrl;
        bool builtin = false;
    };

    void seedBuiltinRecipes();
    void loadState();
    void saveState() const;
    void setStatus(const QString &msg);
    void dispatchDesktopNotification(const QString &title, const QString &body) const;
    void fetchCandidateUrls(const QStringList &urls, int index);
    QVariantMap batchToVariant(const Batch &b, qint64 nowMs) const;
    QVariantMap starterToVariant(const Starter &s, qint64 nowMs) const;
    QVariantMap recipeToVariant(const Recipe &r) const;

    QString m_dataFilePath;
    QList<Batch> m_batches;
    QList<Starter> m_starters;
    QList<Recipe> m_recipes;
    bool m_desktopNotificationsEnabled = true;
    bool m_webImportBusy = false;
    QString m_statusMessage;
    QString m_recipeCategoryFilter = QStringLiteral("Tümü");
    QString m_recipeSearchQuery;
    QNetworkAccessManager m_nam;
    QTimer m_tickTimer;
};
