#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class BabyCareEngine : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QVariantList babies READ babies NOTIFY dataChanged)
    Q_PROPERTY(QString activeBabyId READ activeBabyId NOTIFY dataChanged)
    Q_PROPERTY(QVariantMap activeBaby READ activeBaby NOTIFY dataChanged)
    Q_PROPERTY(QString activeBabyAgeLabel READ activeBabyAgeLabel NOTIFY dataChanged)

    Q_PROPERTY(QStringList caregivers READ caregivers NOTIFY dataChanged)
    Q_PROPERTY(QString activeCaregiver READ activeCaregiver WRITE setActiveCaregiver NOTIFY dataChanged)
    Q_PROPERTY(QString deviceId READ deviceId CONSTANT)
    Q_PROPERTY(QString sharedFolderPath READ sharedFolderPath NOTIFY dataChanged)

    Q_PROPERTY(bool nightMode READ nightMode WRITE setNightMode NOTIFY uiStateChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)
    Q_PROPERTY(QString doubleDoseWarning READ doubleDoseWarning NOTIFY dataChanged)

    Q_PROPERTY(bool feedingTimerRunning READ feedingTimerRunning NOTIFY timerChanged)
    Q_PROPERTY(QString feedingTimerSide READ feedingTimerSide NOTIFY timerChanged)
    Q_PROPERTY(QString feedingTimerElapsedText READ feedingTimerElapsedText NOTIFY timerChanged)

    Q_PROPERTY(bool sleepTimerRunning READ sleepTimerRunning NOTIFY timerChanged)
    Q_PROPERTY(QString sleepTimerElapsedText READ sleepTimerElapsedText NOTIFY timerChanged)

    Q_PROPERTY(QVariantMap todayStats READ todayStats NOTIFY dataChanged)
    Q_PROPERTY(QVariantList recentEvents READ recentEvents NOTIFY dataChanged)
    Q_PROPERTY(QVariantList feedingEvents READ feedingEvents NOTIFY dataChanged)
    Q_PROPERTY(QVariantList sleepEvents READ sleepEvents NOTIFY dataChanged)
    Q_PROPERTY(QVariantList healthEvents READ healthEvents NOTIFY dataChanged)
    Q_PROPERTY(QVariantList growthRecords READ growthRecords NOTIFY dataChanged)
    Q_PROPERTY(QVariantList milestones READ milestones NOTIFY dataChanged)
    Q_PROPERTY(QVariantList vaccines READ vaccines NOTIFY dataChanged)

    Q_PROPERTY(QString illnessQuery READ illnessQuery WRITE setIllnessQuery NOTIFY guideFilterChanged)
    Q_PROPERTY(QString illnessCategory READ illnessCategory WRITE setIllnessCategory NOTIFY guideFilterChanged)
    Q_PROPERTY(QStringList illnessCategories READ illnessCategories CONSTANT)
    Q_PROPERTY(QVariantList illnessGuide READ illnessGuide NOTIFY guideFilterChanged)
    Q_PROPERTY(QVariantList supplementGuide READ supplementGuide CONSTANT)
    Q_PROPERTY(QStringList emergencyRedFlags READ emergencyRedFlags CONSTANT)

public:
    explicit BabyCareEngine(const QString &customStorageDir = QString(), QObject *parent = nullptr);

    QVariantList babies() const;
    QString activeBabyId() const { return m_activeBabyId; }
    QVariantMap activeBaby() const;
    QString activeBabyAgeLabel() const;

    QStringList caregivers() const { return m_caregivers; }
    QString activeCaregiver() const { return m_activeCaregiver; }
    void setActiveCaregiver(const QString &name);
    QString deviceId() const { return m_deviceId; }
    QString sharedFolderPath() const { return m_sharedFolderPath; }

    bool nightMode() const { return m_nightMode; }
    void setNightMode(bool enabled);
    QString statusMessage() const { return m_statusMessage; }
    QString doubleDoseWarning() const;

    bool feedingTimerRunning() const { return m_feedingTimerRunning; }
    QString feedingTimerSide() const { return m_feedingTimerSide; }
    QString feedingTimerElapsedText() const;

    bool sleepTimerRunning() const { return m_sleepTimerRunning; }
    QString sleepTimerElapsedText() const;

    QVariantMap todayStats() const;
    QVariantList recentEvents() const;
    QVariantList feedingEvents() const;
    QVariantList sleepEvents() const;
    QVariantList healthEvents() const;
    QVariantList growthRecords() const;
    QVariantList milestones() const;
    QVariantList vaccines() const;

    QString illnessQuery() const { return m_illnessQuery; }
    void setIllnessQuery(const QString &query);
    QString illnessCategory() const { return m_illnessCategory; }
    void setIllnessCategory(const QString &category);
    QStringList illnessCategories() const;
    QVariantList illnessGuide() const;
    QVariantList supplementGuide() const;
    QStringList emergencyRedFlags() const;

    // Profile management
    Q_INVOKABLE QString addBabyProfile(const QString &name,
                                       const QString &birthDateIso,
                                       const QString &dueDateIso,
                                       const QString &sex,
                                       const QString &bloodType,
                                       const QString &allergies,
                                       const QString &doctorNotes);
    Q_INVOKABLE bool updateBabyProfile(const QString &babyId,
                                       const QString &name,
                                       const QString &birthDateIso,
                                       const QString &dueDateIso,
                                       const QString &sex,
                                       const QString &bloodType,
                                       const QString &allergies,
                                       const QString &doctorNotes);
    Q_INVOKABLE bool selectBaby(const QString &babyId);
    Q_INVOKABLE bool deleteBabyProfile(const QString &babyId);

    // Caregiver management
    Q_INVOKABLE bool addCaregiver(const QString &name);

    // Live timers
    Q_INVOKABLE void startFeedingTimer(const QString &side);
    Q_INVOKABLE bool stopAndSaveFeedingTimer(const QString &notes = QString());
    Q_INVOKABLE void cancelFeedingTimer();

    Q_INVOKABLE void startSleepTimer();
    Q_INVOKABLE bool stopAndSaveSleepTimer(const QString &sleepType = QStringLiteral("nap"),
                                           const QString &notes = QString());
    Q_INVOKABLE void cancelSleepTimer();

    // Event logging
    Q_INVOKABLE QString logFeeding(const QString &mode,
                                   const QString &side,
                                   int amountMl,
                                   int durationMinutes,
                                   const QString &foodNote,
                                   const QString &notes);
    Q_INVOKABLE QString logSleep(const QString &sleepType,
                                 int durationMinutes,
                                 const QString &notes);
    Q_INVOKABLE QString logDiaper(const QString &kind,
                                  const QString &colorNote,
                                  const QString &notes);
    Q_INVOKABLE QString logCareRoutine(const QString &kind,
                                       const QString &detail,
                                       double valueNum,
                                       const QString &notes);
    Q_INVOKABLE bool deleteEvent(const QString &eventId);

    // Safety & growth & milestones & vaccines
    Q_INVOKABLE QString checkDoubleDoseWarning(const QString &kind, const QString &detail) const;
    Q_INVOKABLE QString addGrowthRecord(const QString &dateIso,
                                        double weightKg,
                                        double heightCm,
                                        double headCm,
                                        const QString &notes);
    Q_INVOKABLE bool toggleMilestone(const QString &milestoneId, const QString &note = QString());
    Q_INVOKABLE bool toggleVaccine(const QString &vaccineId, const QString &note = QString());

    // WHO reference helpers (0..24 months)
    Q_INVOKABLE static QString evaluateWhoWeightPercentile(double ageMonths, const QString &sex, double weightKg);
    Q_INVOKABLE static QString evaluateWhoHeightPercentile(double ageMonths, const QString &sex, double heightCm);
    Q_INVOKABLE static QString formatAgeLabel(const QString &birthDateIso,
                                              const QString &dueDateIso,
                                              const QDate &referenceDate = QDate::currentDate());

    // Multi-caregiver lossless sync & printable doctor report
    Q_INVOKABLE bool exportSyncPackage(const QString &filePath);
    Q_INVOKABLE int importAndMergeSyncPackage(const QString &filePath);
    Q_INVOKABLE bool setSharedFolderPath(const QString &dirPath);
    Q_INVOKABLE int syncWithSharedFolder();
    Q_INVOKABLE bool exportDoctorReportHtml(const QString &filePath, int days = 14);
    Q_INVOKABLE QString defaultExportDirectory() const;

    QString storageFilePath() const { return m_storageFilePath; }

signals:
    void dataChanged();
    void uiStateChanged();
    void statusChanged();
    void timerChanged();
    void guideFilterChanged();

private:
    struct BabyProfile {
        QString id;
        QString name;
        QString birthDateIso;
        QString dueDateIso; // optional, for preterm corrected age
        QString sex;        // "girl" or "boy"
        QString bloodType;
        QString allergies;
        QString doctorNotes;
        qint64 updatedAtMs = 0;
        bool deleted = false;
    };

    struct CareEvent {
        QString id;
        QString babyId;
        QString category;   // feeding, sleep, diaper, care
        QString subtype;    // breast, bottle_breastmilk, bottle_formula, solid, nap, night, wet, dirty, mixed, bath, nails, tummy_time, vitamin_d, medication, fever
        QString side;       // left, right, both
        int amountMl = 0;
        int durationMinutes = 0;
        double valueNum = 0.0; // e.g., fever temperature in C
        QString detail;        // food name, diaper color, medication name
        QString notes;
        QString caregiver;
        QString deviceId;
        QString timestampIso;  // UTC ISO-8601
        qint64 updatedAtMs = 0;
        bool deleted = false;
    };

    struct GrowthRecord {
        QString id;
        QString babyId;
        QString dateIso;
        double weightKg = 0.0;
        double heightCm = 0.0;
        double headCm = 0.0;
        QString notes;
        QString caregiver;
        qint64 updatedAtMs = 0;
        bool deleted = false;
    };

    struct StateEntry {
        QString key;        // babyId + ":" + itemId
        QString babyId;
        QString itemId;
        bool done = false;
        QString dateIso;
        QString note;
        QString caregiver;
        qint64 updatedAtMs = 0;
    };

    void loadFromDisk();
    bool saveToDisk() const;
    void ensureDefaultProfile();
    void setStatus(const QString &msg);

    const BabyProfile *findActiveBaby() const;
    BabyProfile *findBabyMutable(const QString &babyId);
    double activeBabyAgeMonths() const;
    QString recommendedWakeWindowForMonths(double months) const;
    QVariantList buildEventList(const QString &categoryFilter, int maxItems) const;

    QJsonObject serializeStateToJson() const;
    int mergeStateFromJson(const QJsonObject &root);

    QString m_storageDir;
    QString m_storageFilePath;
    QString m_deviceId;
    QString m_activeBabyId;
    QStringList m_caregivers;
    QString m_activeCaregiver;
    QString m_sharedFolderPath;
    bool m_nightMode = false;
    QString m_statusMessage;
    QString m_illnessQuery;
    QString m_illnessCategory = QStringLiteral("Tümü");

    QList<BabyProfile> m_babies;
    QList<CareEvent> m_events;
    QList<GrowthRecord> m_growthRecords;
    QList<StateEntry> m_milestoneStates;
    QList<StateEntry> m_vaccineStates;

    // Live timers
    QTimer m_tickTimer;
    bool m_feedingTimerRunning = false;
    QString m_feedingTimerSide = QStringLiteral("left");
    QDateTime m_feedingStartedAt;

    bool m_sleepTimerRunning = false;
    QDateTime m_sleepStartedAt;
};
