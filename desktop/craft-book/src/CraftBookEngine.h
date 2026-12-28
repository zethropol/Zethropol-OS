#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class CraftBookEngine : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QStringList craftCategories READ craftCategories CONSTANT)
    Q_PROPERTY(QStringList projectStatuses READ projectStatuses CONSTANT)
    Q_PROPERTY(QString filterCategory READ filterCategory WRITE setFilterCategory NOTIFY filterChanged)
    Q_PROPERTY(QString filterStatus READ filterStatus WRITE setFilterStatus NOTIFY filterChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY filterChanged)

    Q_PROPERTY(QVariantList projects READ projects NOTIFY dataChanged)
    Q_PROPERTY(QVariantList completedProjects READ completedProjects NOTIFY dataChanged)
    Q_PROPERTY(QString activeProjectId READ activeProjectId NOTIFY dataChanged)
    Q_PROPERTY(QVariantMap activeProject READ activeProject NOTIFY dataChanged)
    Q_PROPERTY(QVariantMap studioSummary READ studioSummary NOTIFY dataChanged)

    // Live work timer
    Q_PROPERTY(bool workTimerRunning READ workTimerRunning NOTIFY timerChanged)
    Q_PROPERTY(QString workTimerElapsedText READ workTimerElapsedText NOTIFY timerChanged)

    // Inventory & shopping
    Q_PROPERTY(QVariantList inventory READ inventory NOTIFY dataChanged)
    Q_PROPERTY(QVariantList shoppingList READ shoppingList NOTIFY dataChanged)

    // 2-Level Craft Learning Guide (Academy)
    Q_PROPERTY(QStringList learnMainCategories READ learnMainCategories CONSTANT)
    Q_PROPERTY(QString selectedLearnMainCategory READ selectedLearnMainCategory WRITE setSelectedLearnMainCategory NOTIFY learnChanged)
    Q_PROPERTY(QString learnSearchQuery READ learnSearchQuery WRITE setLearnSearchQuery NOTIFY learnChanged)
    Q_PROPERTY(QVariantList learnSubcrafts READ learnSubcrafts NOTIFY learnChanged)
    Q_PROPERTY(QString selectedSubcraftId READ selectedSubcraftId WRITE setSelectedSubcraftId NOTIFY learnChanged)
    Q_PROPERTY(QVariantMap selectedSubcraftDetail READ selectedSubcraftDetail NOTIFY learnChanged)

    // Offline technique glossary & needle/hook table
    Q_PROPERTY(QString glossaryQuery READ glossaryQuery WRITE setGlossaryQuery NOTIFY glossaryChanged)
    Q_PROPERTY(QVariantList techniqueGlossary READ techniqueGlossary NOTIFY glossaryChanged)
    Q_PROPERTY(QVariantList needleSizeTable READ needleSizeTable CONSTANT)

    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)

public:
    explicit CraftBookEngine(const QString &customStorageDir = QString(), QObject *parent = nullptr);

    QStringList craftCategories() const;
    QStringList projectStatuses() const;

    QString filterCategory() const { return m_filterCategory; }
    void setFilterCategory(const QString &cat);
    QString filterStatus() const { return m_filterStatus; }
    void setFilterStatus(const QString &status);
    QString searchQuery() const { return m_searchQuery; }
    void setSearchQuery(const QString &query);

    QVariantList projects() const;
    QVariantList completedProjects() const;
    QString activeProjectId() const { return m_activeProjectId; }
    QVariantMap activeProject() const;
    QVariantMap studioSummary() const;

    bool workTimerRunning() const { return m_workTimerRunning; }
    QString workTimerElapsedText() const;

    QVariantList inventory() const;
    QVariantList shoppingList() const;

    // Learning Guide
    QStringList learnMainCategories() const;
    QString selectedLearnMainCategory() const { return m_selectedLearnMainCategory; }
    void setSelectedLearnMainCategory(const QString &cat);
    QString learnSearchQuery() const { return m_learnSearchQuery; }
    void setLearnSearchQuery(const QString &q);
    QVariantList learnSubcrafts() const;
    QString selectedSubcraftId() const { return m_selectedSubcraftId; }
    void setSelectedSubcraftId(const QString &id);
    QVariantMap selectedSubcraftDetail() const;

    // Glossary
    QString glossaryQuery() const { return m_glossaryQuery; }
    void setGlossaryQuery(const QString &q);
    QVariantList techniqueGlossary() const;
    QVariantList needleSizeTable() const;

    QString statusMessage() const { return m_statusMessage; }

    // Project CRUD
    Q_INVOKABLE QString createProject(const QString &title,
                                      const QString &category,
                                      const QString &subcraft,
                                      const QString &recipient,
                                      const QString &dueDateIso,
                                      const QString &techNotes);
    Q_INVOKABLE bool selectProject(const QString &projectId);
    Q_INVOKABLE bool updateActiveProjectMeta(const QString &title,
                                             const QString &category,
                                             const QString &status,
                                             const QString &recipient,
                                             const QString &dueDateIso,
                                             const QString &techNotes,
                                             const QString &photoPath,
                                             const QString &nextTimeNotes);
    Q_INVOKABLE bool deleteProject(const QString &projectId);
    Q_INVOKABLE QString startProjectFromGuide(const QString &subcraftId);

    // Live work timer
    Q_INVOKABLE void startWorkTimer();
    Q_INVOKABLE bool stopAndSaveWorkTimer();
    Q_INVOKABLE void cancelWorkTimer();
    Q_INVOKABLE bool addManualWorkMinutes(int minutes);

    // Steps / stages
    Q_INVOKABLE bool addStep(const QString &title);
    Q_INVOKABLE bool toggleStep(const QString &stepId);
    Q_INVOKABLE bool deleteStep(const QString &stepId);

    // Knitting/crochet row & stitch counters
    Q_INVOKABLE bool addCounter(const QString &label, int target = 0);
    Q_INVOKABLE bool adjustCounter(const QString &counterId, int delta);
    Q_INVOKABLE bool resetCounter(const QString &counterId);
    Q_INVOKABLE bool deleteCounter(const QString &counterId);

    // Sewing / woodworking cut & measurement list
    Q_INVOKABLE bool addMeasurement(const QString &partName, const QString &dimensions, int qty, const QString &note);
    Q_INVOKABLE bool toggleMeasurementDone(const QString &measId);
    Q_INVOKABLE bool deleteMeasurement(const QString &measId);

    // Project materials (BOM)
    Q_INVOKABLE bool addProjectMaterial(const QString &name, const QString &qtySpec, double unitCost, bool inStock);
    Q_INVOKABLE bool toggleProjectMaterialStock(const QString &matId);
    Q_INVOKABLE bool deleteProjectMaterial(const QString &matId);
    Q_INVOKABLE int sendMissingMaterialsToShoppingList();

    // Studio inventory (Stash) & Shopping list
    Q_INVOKABLE bool addInventoryItem(const QString &name,
                                      const QString &category,
                                      const QString &colorLot,
                                      const QString &quantity,
                                      const QString &notes);
    Q_INVOKABLE bool deleteInventoryItem(const QString &itemId);

    Q_INVOKABLE bool addShoppingItem(const QString &name, const QString &qtySpec, const QString &projectRef);
    Q_INVOKABLE bool toggleShoppingItem(const QString &itemId);
    Q_INVOKABLE bool deleteShoppingItem(const QString &itemId);

    // Calculators
    Q_INVOKABLE static QVariantMap calculateGaugeStitches(double swatchStitchesPer10Cm,
                                                          double swatchRowsPer10Cm,
                                                          double targetWidthCm,
                                                          double targetHeightCm);
    Q_INVOKABLE static QVariantMap calculateCraftPrice(double materialCost,
                                                       double hoursWorked,
                                                       double hourlyRate,
                                                       double profitMarginPct);

    // Export & backup
    Q_INVOKABLE bool exportProjectCardHtml(const QString &filePath);
    Q_INVOKABLE bool exportBackupJson(const QString &filePath);
    Q_INVOKABLE bool importBackupJson(const QString &filePath);
    Q_INVOKABLE QString defaultExportDirectory() const;

signals:
    void dataChanged();
    void filterChanged();
    void timerChanged();
    void learnChanged();
    void glossaryChanged();
    void statusChanged();

private:
    struct ProjectStep {
        QString id;
        QString title;
        bool done = false;
    };

    struct RowCounter {
        QString id;
        QString label;
        int value = 0;
        int target = 0;
    };

    struct MeasurementItem {
        QString id;
        QString partName;
        QString dimensions;
        int qty = 1;
        QString note;
        bool done = false;
    };

    struct MaterialItem {
        QString id;
        QString name;
        QString qtySpec;
        double unitCost = 0.0;
        bool inStock = false;
    };

    struct CraftProject {
        QString id;
        QString title;
        QString category;
        QString subcraft;
        QString status; // Fikir, Malzeme Bekliyor, Devam Ediyor, Beklemede, Tamamlandı
        QString recipient;
        QString dueDateIso;
        QString createdDateIso;
        QString completedDateIso;
        QString techNotes;
        QString photoPath;
        QString nextTimeNotes;
        int workedMinutes = 0;
        QList<ProjectStep> steps;
        QList<RowCounter> counters;
        QList<MeasurementItem> measurements;
        QList<MaterialItem> materials;
    };

    struct InventoryItem {
        QString id;
        QString name;
        QString category;
        QString colorLot;
        QString quantity;
        QString notes;
    };

    struct ShoppingItem {
        QString id;
        QString name;
        QString qtySpec;
        QString projectRef;
        bool bought = false;
    };

    void loadFromDisk();
    bool saveToDisk() const;
    void ensureSampleProject();
    void setStatus(const QString &msg);

    CraftProject *findActiveProjectMutable();
    const CraftProject *findActiveProject() const;
    static int computeProgressPercent(const CraftProject &p);
    static double computeMaterialTotal(const CraftProject &p);
    QVariantMap projectToVariantMap(const CraftProject &p) const;

    QString m_storageDir;
    QString m_storageFilePath;
    QString m_activeProjectId;
    QString m_filterCategory = QStringLiteral("Tümü");
    QString m_filterStatus = QStringLiteral("Tümü");
    QString m_searchQuery;

    QString m_selectedLearnMainCategory = QStringLiteral("Örgü & İplik");
    QString m_learnSearchQuery;
    QString m_selectedSubcraftId = QStringLiteral("sub_knitting");
    QString m_glossaryQuery;
    QString m_statusMessage;

    QList<CraftProject> m_projects;
    QList<InventoryItem> m_inventory;
    QList<ShoppingItem> m_shoppingList;

    QTimer m_tickTimer;
    bool m_workTimerRunning = false;
    QDateTime m_workStartedAt;
};
