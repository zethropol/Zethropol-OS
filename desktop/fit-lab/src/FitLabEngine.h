#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class FitLabEngine : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QVariantList exercises READ exercises NOTIFY exerciseFilterChanged)
    Q_PROPERTY(QVariantList programs READ programs NOTIFY profileChanged)
    Q_PROPERTY(QVariantList supplements READ supplements NOTIFY supplementFilterChanged)
    Q_PROPERTY(QVariantList workoutLogs READ workoutLogs NOTIFY dataChanged)
    Q_PROPERTY(QVariantList personalRecords READ personalRecords NOTIFY dataChanged)
    Q_PROPERTY(QVariantList bodyMeasurements READ bodyMeasurements NOTIFY dataChanged)
    Q_PROPERTY(QVariantMap bodySummary READ bodySummary NOTIFY dataChanged)
    Q_PROPERTY(QVariantList scienceArticles READ scienceArticles CONSTANT)
    Q_PROPERTY(QVariantList glossaryTerms READ glossaryTerms NOTIFY glossaryFilterChanged)
    Q_PROPERTY(QVariantMap profile READ profile NOTIFY profileChanged)
    Q_PROPERTY(QVariantMap activeProgramPlan READ activeProgramPlan NOTIFY profileChanged)
    Q_PROPERTY(QVariantMap stats READ stats NOTIFY dataChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)
    Q_PROPERTY(bool desktopNotificationsEnabled READ desktopNotificationsEnabled WRITE setDesktopNotificationsEnabled NOTIFY settingsChanged)

    // Exercise filters
    Q_PROPERTY(QString energyFilter READ energyFilter WRITE setEnergyFilter NOTIFY exerciseFilterChanged)
    Q_PROPERTY(QString envFilter READ envFilter WRITE setEnvFilter NOTIFY exerciseFilterChanged)
    Q_PROPERTY(QString equipFilter READ equipFilter WRITE setEquipFilter NOTIFY exerciseFilterChanged)
    Q_PROPERTY(QString exerciseSearch READ exerciseSearch WRITE setExerciseSearch NOTIFY exerciseFilterChanged)
    Q_PROPERTY(bool favoritesOnly READ favoritesOnly WRITE setFavoritesOnly NOTIFY exerciseFilterChanged)

    // Supplement & Glossary filters
    Q_PROPERTY(QString supplementCategoryFilter READ supplementCategoryFilter WRITE setSupplementCategoryFilter NOTIFY supplementFilterChanged)
    Q_PROPERTY(QString supplementEvidenceFilter READ supplementEvidenceFilter WRITE setSupplementEvidenceFilter NOTIFY supplementFilterChanged)
    Q_PROPERTY(QString supplementSearch READ supplementSearch WRITE setSupplementSearch NOTIFY supplementFilterChanged)
    Q_PROPERTY(QString glossarySearch READ glossarySearch WRITE setGlossarySearch NOTIFY glossaryFilterChanged)

    // Live Rest / HIIT Timer
    Q_PROPERTY(bool timerRunning READ timerRunning NOTIFY timerChanged)
    Q_PROPERTY(QString timerMode READ timerMode NOTIFY timerChanged)
    Q_PROPERTY(QString timerPhase READ timerPhase NOTIFY timerChanged)
    Q_PROPERTY(int timerRemainingSeconds READ timerRemainingSeconds NOTIFY timerChanged)
    Q_PROPERTY(QString timerDisplay READ timerDisplay NOTIFY timerChanged)
    Q_PROPERTY(int timerCurrentRound READ timerCurrentRound NOTIFY timerChanged)
    Q_PROPERTY(int timerTotalRounds READ timerTotalRounds NOTIFY timerChanged)

public:
    explicit FitLabEngine(const QString &dataDirOverride = QString(), QObject *parent = nullptr);

    QVariantList exercises() const;
    QVariantList programs() const;
    QVariantList supplements() const;
    QVariantList workoutLogs() const;
    QVariantList personalRecords() const;
    QVariantList bodyMeasurements() const;
    QVariantMap bodySummary() const;
    QVariantList scienceArticles() const;
    QVariantList glossaryTerms() const;
    QVariantMap profile() const;
    QVariantMap activeProgramPlan() const;
    QVariantMap stats() const;
    QString statusMessage() const { return m_statusMessage; }

    bool desktopNotificationsEnabled() const { return m_desktopNotificationsEnabled; }
    void setDesktopNotificationsEnabled(bool enabled);

    QString energyFilter() const { return m_energyFilter; }
    void setEnergyFilter(const QString &v);
    QString envFilter() const { return m_envFilter; }
    void setEnvFilter(const QString &v);
    QString equipFilter() const { return m_equipFilter; }
    void setEquipFilter(const QString &v);
    QString exerciseSearch() const { return m_exerciseSearch; }
    void setExerciseSearch(const QString &v);
    bool favoritesOnly() const { return m_favoritesOnly; }
    void setFavoritesOnly(bool v);

    QString supplementCategoryFilter() const { return m_supplementCategoryFilter; }
    void setSupplementCategoryFilter(const QString &v);
    QString supplementEvidenceFilter() const { return m_supplementEvidenceFilter; }
    void setSupplementEvidenceFilter(const QString &v);
    QString supplementSearch() const { return m_supplementSearch; }
    void setSupplementSearch(const QString &v);
    QString glossarySearch() const { return m_glossarySearch; }
    void setGlossarySearch(const QString &v);

    bool timerRunning() const { return m_timerRunning; }
    QString timerMode() const { return m_timerMode; }
    QString timerPhase() const { return m_timerPhase; }
    int timerRemainingSeconds() const { return m_timerRemainingSeconds; }
    QString timerDisplay() const;
    int timerCurrentRound() const { return m_timerCurrentRound; }
    int timerTotalRounds() const { return m_timerTotalRounds; }

    // Profile & Program actions
    Q_INVOKABLE void updateProfile(const QString &goal,
                                   const QString &environment,
                                   const QString &level,
                                   const QString &equipment,
                                   int weeklyDays,
                                   int sessionMinutes);
    Q_INVOKABLE bool selectActiveProgram(const QString &programId);
    Q_INVOKABLE QString generateCustomProgram(const QString &title,
                                              const QString &goal,
                                              const QString &environment,
                                              const QString &equipment,
                                              int weeklyDays,
                                              bool useBodyMeasurements);
    Q_INVOKABLE bool deleteCustomProgram(const QString &programId);

    // Exercise actions
    Q_INVOKABLE bool toggleFavoriteExercise(const QString &exerciseId);
    Q_INVOKABLE QVariantMap exerciseById(const QString &exerciseId) const;

    // Workout logging & PR tracking
    Q_INVOKABLE QString logStrengthWorkout(const QString &exerciseName,
                                           int sets,
                                           int reps,
                                           double weightKg,
                                           int durationMin,
                                           int rpe,
                                           int recoveryScore,
                                           const QString &notes = QString());
    Q_INVOKABLE QString logCardioWorkout(const QString &activityName,
                                         int durationMin,
                                         double distanceKm,
                                         int rpe,
                                         int recoveryScore,
                                         const QString &notes = QString());
    Q_INVOKABLE bool deleteWorkoutLog(const QString &logId);

    // Body Composition & Document Tracking (Tanita / InBody compatible)
    Q_INVOKABLE QString addBodyMeasurement(const QString &dateText,
                                           double weightKg,
                                           double heightCm,
                                           double bodyFatPct,
                                           double muscleMassPct,
                                           double visceralFat,
                                           const QString &notes = QString(),
                                           const QString &attachmentPath = QString(),
                                           double muscleMassKg = 0.0,
                                           double bodyWaterPct = 0.0,
                                           double boneMassKg = 0.0,
                                           int bmrKcal = 0,
                                           int metabolicAge = 0);
    Q_INVOKABLE bool deleteBodyMeasurement(const QString &measurementId);
    Q_INVOKABLE bool openAttachment(const QString &path) const;

    // Live Timer & Notifications
    Q_INVOKABLE void startRestTimer(int seconds);
    Q_INVOKABLE void startHiitTimer(int workSeconds, int restSeconds, int rounds);
    Q_INVOKABLE void toggleTimerPause();
    Q_INVOKABLE void stopTimer();
    Q_INVOKABLE void sendTestNotification();

signals:
    void dataChanged();
    void profileChanged();
    void exerciseFilterChanged();
    void supplementFilterChanged();
    void glossaryFilterChanged();
    void settingsChanged();
    void statusChanged();
    void timerChanged();

private:
    struct Exercise {
        QString id;
        QString name;
        QString energySystem; // Aerobik, Anaerobik, Karma
        QString environment;  // Ev, Salon, Açık Alan, İkisi
        QString equipment;    // Ekipmansız, Dambıl, Direnç Bandı, Bar/Makine, Kardiyo
        QString difficulty;   // Başlangıç, Orta, İleri
        QString primaryMuscles;
        QString secondaryMuscles;
        QString movementType;
        QStringList formSteps;
        QStringList commonMistakes;
        QString safetyNote;
        QString alternativeId;
        QString alternativeLabel;
    };

    struct ProgramDay {
        QString dayName;
        QString focus;
        QStringList exerciseIds;
        QString note;
    };

    struct Program {
        QString id;
        QString title;
        QString goal;
        QString level;
        QString defaultEnv;
        QString summary;
        QList<ProgramDay> days;
    };

    struct Supplement {
        QString id;
        QString name;
        QString category;
        QString evidenceGrade; // A, B, C, D
        QString evidenceScope;
        QString bestFor;       // Aerobik, Anaerobik, Genel
        QString mechanism;
        QString researchSummary;
        QString usageContext;
        QString cautions;
        QString qualityNote;
        QString myths;
        QString sources;
    };

    struct WorkoutLog {
        QString id;
        qint64 timestampMs = 0;
        QString kind; // strength, cardio
        QString title;
        int sets = 0;
        int reps = 0;
        double weightKg = 0.0;
        int durationMin = 0;
        double distanceKm = 0.0;
        int rpe = 7;
        int recoveryScore = 4; // 1-5
        QString notes;
    };

    struct BodyMeasurement {
        QString id;
        QString dateText; // YYYY-MM-DD
        double weightKg = 0.0;
        double heightCm = 0.0;
        double bmi = 0.0;
        double bodyFatPct = 0.0;
        double muscleMassPct = 0.0;
        double muscleMassKg = 0.0;
        double bodyWaterPct = 0.0;
        double boneMassKg = 0.0;
        double visceralFat = 0.0;
        int bmrKcal = 0;
        int metabolicAge = 0;
        QString notes;
        QString attachmentPath;
    };

    void seedExercises();
    void seedPrograms();
    void seedSupplements();
    void seedScienceAndGlossary();
    void loadState();
    void saveState() const;
    void setStatus(const QString &msg);
    void dispatchNotification(const QString &title, const QString &body) const;
    int computeStreakDays() const;
    QString adaptExerciseForProfile(const QString &exerciseId) const;
    QVariantMap exerciseToVariant(const Exercise &e) const;

    QString m_dataFilePath;
    QList<Exercise> m_exercises;
    QList<Program> m_programs;
    QList<Program> m_customPrograms;
    QList<Supplement> m_supplements;
    QVariantList m_scienceArticles;
    QVariantList m_glossaryTerms;
    QList<WorkoutLog> m_logs;
    QList<BodyMeasurement> m_bodyMeasurements;
    QSet<QString> m_favoriteIds;

    // Profile
    QString m_goal = QStringLiteral("Genel Fitness");
    QString m_environment = QStringLiteral("Ev");
    QString m_level = QStringLiteral("Başlangıç");
    QString m_equipment = QStringLiteral("Ekipmansız");
    int m_weeklyDays = 3;
    int m_sessionMinutes = 45;
    QString m_activeProgramId = QStringLiteral("prog-home-general");
    bool m_desktopNotificationsEnabled = true;

    // Filters
    QString m_energyFilter = QStringLiteral("Tümü");
    QString m_envFilter = QStringLiteral("Tümü");
    QString m_equipFilter = QStringLiteral("Tümü");
    QString m_exerciseSearch;
    bool m_favoritesOnly = false;
    QString m_supplementCategoryFilter = QStringLiteral("Tümü");
    QString m_supplementEvidenceFilter = QStringLiteral("Tümü");
    QString m_supplementSearch;
    QString m_glossarySearch;
    QString m_statusMessage;

    // Timer
    QTimer m_timer;
    bool m_timerRunning = false;
    QString m_timerMode = QStringLiteral("rest"); // rest, hiit
    QString m_timerPhase = QStringLiteral("Hazır");
    int m_timerRemainingSeconds = 0;
    int m_hiitWorkSec = 40;
    int m_hiitRestSec = 20;
    int m_timerCurrentRound = 0;
    int m_timerTotalRounds = 0;
};
