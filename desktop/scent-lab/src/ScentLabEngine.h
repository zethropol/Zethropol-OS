#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class ScentLabEngine : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QStringList scentFamilies READ scentFamilies CONSTANT)
    Q_PROPERTY(QStringList concentrations READ concentrations CONSTANT)
    Q_PROPERTY(QStringList seasons READ seasons CONSTANT)
    Q_PROPERTY(QStringList sillageLevels READ sillageLevels CONSTANT)
    Q_PROPERTY(QStringList priceTiers READ priceTiers CONSTANT)
    Q_PROPERTY(QStringList occasions READ occasions CONSTANT)
    Q_PROPERTY(QStringList dressCodes READ dressCodes CONSTANT)
    Q_PROPERTY(QStringList desiredImpacts READ desiredImpacts CONSTANT)

    // Wardrobe & Test (Decant) List
    Q_PROPERTY(QVariantList collection READ collection NOTIFY dataChanged)
    Q_PROPERTY(QVariantList testList READ testList NOTIFY dataChanged)

    // Learned Scent DNA & Explicit Preferences
    Q_PROPERTY(QString dislikedNotes READ dislikedNotes WRITE setDislikedNotes NOTIFY dataChanged)
    Q_PROPERTY(QString preferredSeason READ preferredSeason WRITE setPreferredSeason NOTIFY dataChanged)
    Q_PROPERTY(QString budgetTier READ budgetTier WRITE setBudgetTier NOTIFY dataChanged)
    Q_PROPERTY(int minLongevityHours READ minLongevityHours WRITE setMinLongevityHours NOTIFY dataChanged)
    Q_PROPERTY(QVariantMap scentDna READ scentDna NOTIFY dataChanged)

    // Discovery recommendations & Knowledge guide
    Q_PROPERTY(QVariantList discoveryRecommendations READ discoveryRecommendations NOTIFY dataChanged)
    Q_PROPERTY(QVariantList scentGuide READ scentGuide CONSTANT)

    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)

public:
    explicit ScentLabEngine(const QString &customStorageDir = QString(), QObject *parent = nullptr);

    QStringList scentFamilies() const;
    QStringList concentrations() const;
    QStringList seasons() const;
    QStringList sillageLevels() const;
    QStringList priceTiers() const;
    QStringList occasions() const;
    QStringList dressCodes() const;
    QStringList desiredImpacts() const;

    QVariantList collection() const;
    QVariantList testList() const;

    QString dislikedNotes() const { return m_dislikedNotes; }
    void setDislikedNotes(const QString &notes);
    QString preferredSeason() const { return m_preferredSeason; }
    void setPreferredSeason(const QString &season);
    QString budgetTier() const { return m_budgetTier; }
    void setBudgetTier(const QString &tier);
    int minLongevityHours() const { return m_minLongevityHours; }
    void setMinLongevityHours(int hours);

    QVariantMap scentDna() const;
    QVariantList discoveryRecommendations() const;
    QVariantList scentGuide() const;
    QString statusMessage() const { return m_statusMessage; }

    // Wardrobe CRUD
    Q_INVOKABLE QString addPerfume(const QString &name,
                                   const QString &brand,
                                   const QString &concentration,
                                   const QString &family,
                                   const QString &topNotes,
                                   const QString &heartNotes,
                                   const QString &baseNotes,
                                   const QString &season,
                                   int longevityHours,
                                   const QString &sillage,
                                   const QString &priceTier,
                                   double rating,
                                   const QString &notes);
    Q_INVOKABLE bool wearToday(const QString &perfumeId);
    Q_INVOKABLE bool deletePerfume(const QString &perfumeId);

    // Occasion & Dress-Code Stylist (Own collection first + tailored discovery)
    Q_INVOKABLE QVariantMap recommendForOccasion(const QString &occasion,
                                                 const QString &dressCode,
                                                 const QString &season,
                                                 const QString &desiredImpact) const;

    // Decant / Test List
    Q_INVOKABLE bool addToTestList(const QString &name, const QString &brand, const QString &reason);
    Q_INVOKABLE bool toggleTestItem(const QString &itemId);
    Q_INVOKABLE bool deleteTestItem(const QString &itemId);

    // Export & Backup
    Q_INVOKABLE bool exportCollectionHtml(const QString &filePath);
    Q_INVOKABLE bool exportBackupJson(const QString &filePath);
    Q_INVOKABLE bool importBackupJson(const QString &filePath);
    Q_INVOKABLE QString defaultExportDirectory() const;

signals:
    void dataChanged();
    void statusChanged();

private:
    struct PerfumeEntry {
        QString id;
        QString name;
        QString brand;
        QString concentration; // EDC, EDT, EDP, Parfum, Extrait
        QString family;
        QString topNotes;
        QString heartNotes;
        QString baseNotes;
        QString season;
        int longevityHours = 7;
        QString sillage;       // Ten, Orta, Güçlü
        QString priceTier;     // Ekonomik, Orta / Designer, Niş / Lüks
        double rating = 8.0;
        int wearCount = 0;
        QString lastWornDateIso;
        QString notes;
    };

    struct TestListItem {
        QString id;
        QString name;
        QString brand;
        QString reason;
        bool tested = false;
    };

    void loadFromDisk();
    bool saveToDisk() const;
    void ensureSampleData();
    void setStatus(const QString &msg);

    QStringList parsedDislikedTokens() const;
    QMap<QString, double> computeFamilyWeights() const;
    bool containsDislikedNote(const QString &allNotesLower, const QStringList &disliked) const;
    bool ownsPerfume(const QString &name, const QString &brand) const;

    QString m_storageDir;
    QString m_storageFilePath;

    QString m_dislikedNotes;
    QString m_preferredSeason = QStringLiteral("4 Mevsim");
    QString m_budgetTier = QStringLiteral("Tümü");
    int m_minLongevityHours = 6;
    QString m_statusMessage;

    QList<PerfumeEntry> m_collection;
    QList<TestListItem> m_testList;
};
