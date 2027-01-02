#pragma once

#include <QDateTime>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class CoffeeLabEngine : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QStringList brewMethods READ brewMethods CONSTANT)
    Q_PROPERTY(QStringList roastLevels READ roastLevels CONSTANT)
    Q_PROPERTY(QStringList processMethods READ processMethods CONSTANT)
    Q_PROPERTY(QStringList extractionVerdicts READ extractionVerdicts CONSTANT)
    Q_PROPERTY(QStringList moodOptions READ moodOptions CONSTANT)

    Q_PROPERTY(QVariantList beans READ beans NOTIFY dataChanged)
    Q_PROPERTY(QString activeBeanId READ activeBeanId NOTIFY dataChanged)
    Q_PROPERTY(QVariantMap activeBean READ activeBean NOTIFY dataChanged)

    Q_PROPERTY(QVariantList brews READ brews NOTIFY dataChanged)
    Q_PROPERTY(QVariantMap labStats READ labStats NOTIFY dataChanged)

    // Live brew timer
    Q_PROPERTY(bool brewTimerRunning READ brewTimerRunning NOTIFY timerChanged)
    Q_PROPERTY(int brewTimerSeconds READ brewTimerSeconds NOTIFY timerChanged)
    Q_PROPERTY(QString brewTimerText READ brewTimerText NOTIFY timerChanged)
    Q_PROPERTY(QString brewPhaseLabel READ brewPhaseLabel NOTIFY timerChanged)

    // Side-by-side A/B comparison
    Q_PROPERTY(QString compareBrewAId READ compareBrewAId WRITE setCompareBrewAId NOTIFY compareChanged)
    Q_PROPERTY(QString compareBrewBId READ compareBrewBId WRITE setCompareBrewBId NOTIFY compareChanged)
    Q_PROPERTY(QVariantMap compareBrewA READ compareBrewA NOTIFY compareChanged)
    Q_PROPERTY(QVariantMap compareBrewB READ compareBrewB NOTIFY compareChanged)
    Q_PROPERTY(QVariantMap compareDelta READ compareDelta NOTIFY compareChanged)

    // Nearby cafes (OpenStreetMap Nominatim + Overpass) & local favorites
    Q_PROPERTY(QStringList turkeyCities READ turkeyCities CONSTANT)
    Q_PROPERTY(QString selectedCity READ selectedCity WRITE setSelectedCity NOTIFY locationChanged)
    Q_PROPERTY(QStringList currentCityDistricts READ currentCityDistricts NOTIFY locationChanged)
    Q_PROPERTY(QString selectedDistrict READ selectedDistrict WRITE setSelectedDistrict NOTIFY locationChanged)
    Q_PROPERTY(QStringList currentDistrictNeighborhoods READ currentDistrictNeighborhoods NOTIFY neighborhoodsChanged)
    Q_PROPERTY(QString selectedNeighborhood READ selectedNeighborhood WRITE setSelectedNeighborhood NOTIFY neighborhoodsChanged)
    Q_PROPERTY(bool neighborhoodsBusy READ neighborhoodsBusy NOTIFY neighborhoodsChanged)
    Q_PROPERTY(bool cafeSearchBusy READ cafeSearchBusy NOTIFY cafesChanged)
    Q_PROPERTY(QString cafeSearchStatus READ cafeSearchStatus NOTIFY cafesChanged)
    Q_PROPERTY(QVariantList nearbyCafes READ nearbyCafes NOTIFY cafesChanged)
    Q_PROPERTY(QVariantList favoriteCafes READ favoriteCafes NOTIFY dataChanged)

    // 2-Level Coffee Knowledge Lab
    Q_PROPERTY(QStringList guideCategories READ guideCategories CONSTANT)
    Q_PROPERTY(QString selectedGuideCategory READ selectedGuideCategory WRITE setSelectedGuideCategory NOTIFY guideChanged)
    Q_PROPERTY(QVariantList guideTopics READ guideTopics NOTIFY guideChanged)
    Q_PROPERTY(QString selectedGuideTopicId READ selectedGuideTopicId WRITE setSelectedGuideTopicId NOTIFY guideChanged)
    Q_PROPERTY(QVariantMap selectedGuideDetail READ selectedGuideDetail NOTIFY guideChanged)

    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)

public:
    explicit CoffeeLabEngine(const QString &customStorageDir = QString(), QObject *parent = nullptr);

    QStringList brewMethods() const;
    QStringList roastLevels() const;
    QStringList processMethods() const;
    QStringList extractionVerdicts() const;
    QStringList moodOptions() const;

    QVariantList beans() const;
    QString activeBeanId() const { return m_activeBeanId; }
    QVariantMap activeBean() const;

    QVariantList brews() const;
    QVariantMap labStats() const;

    bool brewTimerRunning() const { return m_brewTimerRunning; }
    int brewTimerSeconds() const;
    QString brewTimerText() const;
    QString brewPhaseLabel() const;

    QString compareBrewAId() const { return m_compareBrewAId; }
    void setCompareBrewAId(const QString &id);
    QString compareBrewBId() const { return m_compareBrewBId; }
    void setCompareBrewBId(const QString &id);
    QVariantMap compareBrewA() const;
    QVariantMap compareBrewB() const;
    QVariantMap compareDelta() const;

    QStringList turkeyCities() const;
    QString selectedCity() const { return m_selectedCity; }
    void setSelectedCity(const QString &city);
    QStringList currentCityDistricts() const;
    QString selectedDistrict() const { return m_selectedDistrict; }
    void setSelectedDistrict(const QString &district);
    QStringList currentDistrictNeighborhoods() const { return m_neighborhoods; }
    QString selectedNeighborhood() const { return m_selectedNeighborhood; }
    void setSelectedNeighborhood(const QString &neighborhood);
    bool neighborhoodsBusy() const { return m_neighborhoodsBusy; }
    Q_INVOKABLE QStringList districtsForCity(const QString &city) const;
    Q_INVOKABLE void fetchNeighborhoodsForCurrentDistrict();
    Q_INVOKABLE void openCafeInBrowser(const QString &name, double lat, double lon);
    Q_INVOKABLE static QString buildCafeMapUrl(const QString &name, double lat, double lon);
    Q_INVOKABLE static QStringList parseOverpassNeighborhoodsJson(const QByteArray &jsonBytes);

    bool cafeSearchBusy() const { return m_cafeSearchBusy; }
    QString cafeSearchStatus() const { return m_cafeSearchStatus; }
    QVariantList nearbyCafes() const { return m_nearbyCafes; }
    QVariantList favoriteCafes() const;

    QStringList guideCategories() const;
    QString selectedGuideCategory() const { return m_selectedGuideCategory; }
    void setSelectedGuideCategory(const QString &cat);
    QVariantList guideTopics() const;
    QString selectedGuideTopicId() const { return m_selectedGuideTopicId; }
    void setSelectedGuideTopicId(const QString &id);
    QVariantMap selectedGuideDetail() const;

    QString statusMessage() const { return m_statusMessage; }

    // Bean Vault CRUD
    Q_INVOKABLE QString addBean(const QString &name,
                                const QString &roaster,
                                const QString &origin,
                                const QString &process,
                                const QString &roastLevel,
                                const QString &roastDateIso,
                                double gramsRemaining,
                                const QString &tastingNotes);
    Q_INVOKABLE bool selectBean(const QString &beanId);
    Q_INVOKABLE bool adjustBeanGrams(const QString &beanId, double deltaGrams);
    Q_INVOKABLE bool deleteBean(const QString &beanId);

    // Live Brew Timer
    Q_INVOKABLE void startBrewTimer();
    Q_INVOKABLE int stopBrewTimer();
    Q_INVOKABLE void resetBrewTimer();

    // Brew Logging & Dial-In
    Q_INVOKABLE QString logBrew(const QString &beanId,
                                const QString &method,
                                double doseGrams,
                                double waterMl,
                                double waterTempC,
                                const QString &grindSetting,
                                int durationSec,
                                const QString &extractionVerdict,
                                int acidity,
                                int sweetness,
                                int body,
                                int aftertaste,
                                int balance,
                                double overallScore,
                                const QString &flavorTags,
                                const QString &notes,
                                bool isReference);
    Q_INVOKABLE bool toggleBrewReference(const QString &brewId);
    Q_INVOKABLE bool deleteBrew(const QString &brewId);

    // Dial-In, Ratio & Mood Recommendation Engine
    Q_INVOKABLE static QString dialInAdvice(const QString &extractionVerdict,
                                            const QString &method,
                                            double waterTempC);
    Q_INVOKABLE static QVariantMap calculateBrewRatio(double doseGrams, double waterMl);
    Q_INVOKABLE static QVariantMap recommendForMood(const QString &mood,
                                                    const QString &tempPref,
                                                    const QString &milkPref,
                                                    const QString &caffeinePref);
    Q_INVOKABLE static QString evaluateRoastFreshness(const QString &roastDateIso,
                                                      const QDate &referenceDate = QDate::currentDate());

    // Nearby Cafes (OSM Nominatim + Overpass) & Favorites
    Q_INVOKABLE void searchNearbyCafes(const QString &city,
                                       const QString &district,
                                       const QString &neighborhood = QString());
    Q_INVOKABLE bool saveFavoriteCafe(const QString &name,
                                      const QString &address,
                                      const QString &cityDistrict,
                                      double lat,
                                      double lon,
                                      const QString &notes);
    Q_INVOKABLE bool deleteFavoriteCafe(const QString &favId);
    Q_INVOKABLE static QVariantList parseOverpassCafesJson(const QByteArray &jsonBytes,
                                                           double centerLat,
                                                           double centerLon);

    // Export & Backup
    Q_INVOKABLE bool exportBrewJournalHtml(const QString &filePath);
    Q_INVOKABLE bool exportBackupJson(const QString &filePath);
    Q_INVOKABLE bool importBackupJson(const QString &filePath);
    Q_INVOKABLE QString defaultExportDirectory() const;

signals:
    void dataChanged();
    void timerChanged();
    void compareChanged();
    void cafesChanged();
    void locationChanged();
    void neighborhoodsChanged();
    void guideChanged();
    void statusChanged();

private:
    struct CoffeeBean {
        QString id;
        QString name;
        QString roaster;
        QString origin;
        QString process;
        QString roastLevel;
        QString roastDateIso;
        double gramsRemaining = 250.0;
        QString tastingNotes;
    };

    struct BrewLog {
        QString id;
        QString beanId;
        QString beanName;
        QString method;
        double doseGrams = 18.0;
        double waterMl = 280.0;
        double waterTempC = 93.0;
        QString grindSetting;
        int durationSec = 165;
        QString extractionVerdict; // Eksik / Ekşi, Dengeli (Sweet Spot), Aşırı / Acı
        int acidity = 3;
        int sweetness = 4;
        int body = 3;
        int aftertaste = 4;
        int balance = 4;
        double overallScore = 8.0;
        QString flavorTags;
        QString notes;
        bool isReference = false;
        QString timestampIso;
    };

    struct FavoriteCafe {
        QString id;
        QString name;
        QString address;
        QString cityDistrict;
        double lat = 0.0;
        double lon = 0.0;
        QString notes;
    };

    void loadFromDisk();
    bool saveToDisk() const;
    void ensureSampleData();
    void setStatus(const QString &msg);
    void queryOverpassForCafes(double lat, double lon, int radiusMeters, const QString &areaLabel);

    QVariantMap beanToVariantMap(const CoffeeBean &b) const;
    QVariantMap brewToVariantMap(const BrewLog &b) const;
    const BrewLog *findBrewById(const QString &id) const;

    QString m_storageDir;
    QString m_storageFilePath;
    QString m_activeBeanId;
    QString m_compareBrewAId;
    QString m_compareBrewBId;
    QString m_selectedGuideCategory = QStringLiteral("Demleme Yöntemleri");
    QString m_selectedGuideTopicId = QStringLiteral("guide_v60");
    QString m_statusMessage;

    QList<CoffeeBean> m_beans;
    QList<BrewLog> m_brews;
    QList<FavoriteCafe> m_favoriteCafes;

    // Live timer
    QTimer m_tickTimer;
    bool m_brewTimerRunning = false;
    QDateTime m_brewStartedAt;
    int m_accumulatedTimerSec = 0;

    // OSM network
    QNetworkAccessManager m_nam;
    QString m_selectedCity = QStringLiteral("İstanbul");
    QString m_selectedDistrict = QStringLiteral("Kadıköy");
    QStringList m_neighborhoods = {QStringLiteral("Tüm İlçe")};
    QString m_selectedNeighborhood = QStringLiteral("Tüm İlçe");
    bool m_neighborhoodsBusy = false;
    bool m_cafeSearchBusy = false;
    QString m_cafeSearchStatus;
    QVariantList m_nearbyCafes;
};
