#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class GardenEngine : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList plants READ plants NOTIFY plantsChanged)
    Q_PROPERTY(QVariantMap selectedPlant READ selectedPlant NOTIFY selectionChanged)
    Q_PROPERTY(int selectedIndex READ selectedIndex WRITE setSelectedIndex NOTIFY selectionChanged)
    Q_PROPERTY(bool onlyDueWatering READ onlyDueWatering WRITE setOnlyDueWatering NOTIFY plantsChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY plantsChanged)
    Q_PROPERTY(int dueCount READ dueCount NOTIFY plantsChanged)
    Q_PROPERTY(QString seasonalTip READ seasonalTip CONSTANT)
    Q_PROPERTY(QVariantList identifyResults READ identifyResults NOTIFY identifyChanged)
    Q_PROPERTY(QString detectedPhotoFlowerColor READ detectedPhotoFlowerColor NOTIFY identifyChanged)
    Q_PROPERTY(QString identifyPhotoUrl READ identifyPhotoUrl NOTIFY identifyChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)

public:
    explicit GardenEngine(QObject *parent = nullptr);

    QVariantList plants() const;
    QVariantMap selectedPlant() const;
    int selectedIndex() const { return m_selectedIndex; }
    bool onlyDueWatering() const { return m_onlyDueWatering; }
    QString searchQuery() const { return m_searchQuery; }
    int dueCount() const;
    QString seasonalTip() const;
    QVariantList identifyResults() const { return m_identifyResults; }
    QString detectedPhotoFlowerColor() const { return m_detectedPhotoFlowerColor; }
    QString identifyPhotoUrl() const { return m_identifyPhotoUrl; }
    QString statusMessage() const { return m_statusMessage; }

    void setSelectedIndex(int idx);
    void setOnlyDueWatering(bool v);
    void setSearchQuery(const QString &q);

    Q_INVOKABLE bool addPlant(const QString &name,
                              const QString &species,
                              const QString &location,
                              const QString &lightNeed,
                              int wateringDays,
                              const QString &careTip,
                              int fertilizeDays = 30);
    Q_INVOKABLE bool updateSelectedPlant(const QString &name,
                                         const QString &species,
                                         const QString &location,
                                         const QString &lightNeed,
                                         int wateringDays,
                                         int fertilizeDays,
                                         const QString &careTip);
    Q_INVOKABLE void waterSelectedPlant();
    Q_INVOKABLE void waterAllDuePlants();
    Q_INVOKABLE void fertilizeSelectedPlant();
    Q_INVOKABLE void setSelectedPlantPhoto(const QString &photoPathOrUrl);
    Q_INVOKABLE void addGrowthLog(const QString &note, int heightCm);
    Q_INVOKABLE void deleteSelectedPlant();

    Q_INVOKABLE QVariantList identifyByTraits(const QString &leafShape,
                                              const QString &flowerColor,
                                              const QString &form,
                                              const QString &specialTrait);
    Q_INVOKABLE QString analyzePlantPhoto(const QString &photoPathOrUrl);
    Q_INVOKABLE bool addSpeciesToCatalog(const QString &species,
                                         const QString &leafShape,
                                         const QString &flowerColor,
                                         const QString &form,
                                         const QString &specialTrait,
                                         int wateringDays,
                                         const QString &lightNeed,
                                         const QString &careTip);

    static int computeDaysUntilWatering(const QString &lastWateredIso, int wateringDays);

signals:
    void plantsChanged();
    void selectionChanged();
    void identifyChanged();
    void statusMessageChanged();

private:
    void setStatus(const QString &msg);
    void seedCatalog();
    void seedSamplePlants();
    void loadFromDisk();
    void saveToDisk() const;
    QString storageFilePath() const;

    QVariantList m_catalog;
    QVariantList m_allPlants;
    QVariantList m_identifyResults;
    QString m_detectedPhotoFlowerColor = QStringLiteral("Çiçeksiz");
    QString m_identifyPhotoUrl;
    int m_selectedIndex = 0;
    bool m_onlyDueWatering = false;
    QString m_searchQuery;
    QString m_statusMessage = QStringLiteral("Zethropol Garden hazır.");
};
