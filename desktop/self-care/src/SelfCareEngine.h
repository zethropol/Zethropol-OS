#pragma once

#include <QDate>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class SelfCareEngine : public QObject
{
    Q_OBJECT

    // Profile options & state
    Q_PROPERTY(QStringList skinTypes READ skinTypes CONSTANT)
    Q_PROPERTY(QStringList hairTypes READ hairTypes CONSTANT)
    Q_PROPERTY(QStringList bodyTypes READ bodyTypes CONSTANT)
    Q_PROPERTY(QStringList careAreas READ careAreas CONSTANT)
    Q_PROPERTY(QStringList productCategories READ productCategories CONSTANT)
    Q_PROPERTY(QStringList routineSlots READ routineSlots CONSTANT)

    Q_PROPERTY(QString skinType READ skinType WRITE setSkinType NOTIFY dataChanged)
    Q_PROPERTY(QString hairType READ hairType WRITE setHairType NOTIFY dataChanged)
    Q_PROPERTY(QString bodyType READ bodyType WRITE setBodyType NOTIFY dataChanged)
    Q_PROPERTY(QString careGoals READ careGoals WRITE setCareGoals NOTIFY dataChanged)
    Q_PROPERTY(QString sensitivities READ sensitivities WRITE setSensitivities NOTIFY dataChanged)

    // Routines & consistency
    Q_PROPERTY(QVariantList morningSteps READ morningSteps NOTIFY dataChanged)
    Q_PROPERTY(QVariantList eveningSteps READ eveningSteps NOTIFY dataChanged)
    Q_PROPERTY(QVariantList weeklySteps READ weeklySteps NOTIFY dataChanged)
    Q_PROPERTY(QVariantMap routineStats READ routineStats NOTIFY dataChanged)

    // Product shelf & PAO/EXP
    Q_PROPERTY(QString shelfAreaFilter READ shelfAreaFilter WRITE setShelfAreaFilter NOTIFY filterChanged)
    Q_PROPERTY(QVariantList products READ products NOTIFY dataChanged)

    // Compatibility engine & personalized recommendations
    Q_PROPERTY(QVariantList compatibilityWarnings READ compatibilityWarnings NOTIFY dataChanged)
    Q_PROPERTY(QVariantList compatibilitySynergies READ compatibilitySynergies NOTIFY dataChanged)
    Q_PROPERTY(QVariantList personalizedTips READ personalizedTips NOTIFY dataChanged)

    // Offline guides (Hair Shampoo/Conditioner, Body Wash/Soap, Supplements, Ingredient Glossary)
    Q_PROPERTY(QVariantMap hairCareRecommendation READ hairCareRecommendation NOTIFY dataChanged)
    Q_PROPERTY(QVariantList allHairGuides READ allHairGuides CONSTANT)
    Q_PROPERTY(QVariantMap bodyWashRecommendation READ bodyWashRecommendation NOTIFY dataChanged)
    Q_PROPERTY(QVariantList allBodyWashGuides READ allBodyWashGuides CONSTANT)
    Q_PROPERTY(QVariantList supplementGuide READ supplementGuide CONSTANT)
    Q_PROPERTY(QString ingredientQuery READ ingredientQuery WRITE setIngredientQuery NOTIFY filterChanged)
    Q_PROPERTY(QVariantList ingredientGlossary READ ingredientGlossary NOTIFY filterChanged)

    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)

public:
    explicit SelfCareEngine(const QString &customStorageDir = QString(), QObject *parent = nullptr);

    QStringList skinTypes() const;
    QStringList hairTypes() const;
    QStringList bodyTypes() const;
    QStringList careAreas() const;
    QStringList productCategories() const;
    QStringList routineSlots() const;

    QString skinType() const { return m_skinType; }
    void setSkinType(const QString &v);
    QString hairType() const { return m_hairType; }
    void setHairType(const QString &v);
    QString bodyType() const { return m_bodyType; }
    void setBodyType(const QString &v);
    QString careGoals() const { return m_careGoals; }
    void setCareGoals(const QString &v);
    QString sensitivities() const { return m_sensitivities; }
    void setSensitivities(const QString &v);

    QVariantList morningSteps() const;
    QVariantList eveningSteps() const;
    QVariantList weeklySteps() const;
    QVariantMap routineStats() const;

    QString shelfAreaFilter() const { return m_shelfAreaFilter; }
    void setShelfAreaFilter(const QString &area);
    QVariantList products() const;

    QVariantList compatibilityWarnings() const;
    QVariantList compatibilitySynergies() const;
    QVariantList personalizedTips() const;

    QVariantMap hairCareRecommendation() const;
    QVariantList allHairGuides() const;
    QVariantMap bodyWashRecommendation() const;
    QVariantList allBodyWashGuides() const;
    QVariantList supplementGuide() const;

    QString ingredientQuery() const { return m_ingredientQuery; }
    void setIngredientQuery(const QString &q);
    QVariantList ingredientGlossary() const;

    QString statusMessage() const { return m_statusMessage; }

    // Routine actions
    Q_INVOKABLE bool addRoutineStep(const QString &slot,
                                    const QString &area,
                                    const QString &title,
                                    const QString &productNote);
    Q_INVOKABLE bool toggleRoutineStepToday(const QString &stepId);
    Q_INVOKABLE bool deleteRoutineStep(const QString &stepId);

    // Product shelf CRUD
    Q_INVOKABLE QString addProduct(const QString &name,
                                   const QString &brand,
                                   const QString &area,
                                   const QString &category,
                                   const QString &routineSlot,
                                   const QString &actives,
                                   const QString &openedDateIso,
                                   int paoMonths,
                                   const QString &expiryDateIso);
    Q_INVOKABLE bool deleteProduct(const QString &productId);

    // Static helpers for testing
    Q_INVOKABLE static QVariantMap evaluateProductFreshness(const QString &openedDateIso,
                                                            int paoMonths,
                                                            const QString &expiryDateIso,
                                                            const QDate &referenceDate = QDate::currentDate());
    Q_INVOKABLE static QVariantList analyzeRoutineCompatibility(const QStringList &activesList,
                                                                const QString &routineSlot,
                                                                bool hasMorningSpf);

    // Export & backup
    Q_INVOKABLE bool exportRoutineReportHtml(const QString &filePath);
    Q_INVOKABLE bool exportBackupJson(const QString &filePath);
    Q_INVOKABLE bool importBackupJson(const QString &filePath);
    Q_INVOKABLE QString defaultExportDirectory() const;

signals:
    void dataChanged();
    void filterChanged();
    void statusChanged();

private:
    struct RoutineStep {
        QString id;
        QString slot;        // Sabah, Akşam, Haftalık
        QString area;        // Cilt, Saç, Vücut, Genel
        QString title;
        QString productNote;
        int orderIndex = 0;
        QStringList completedDates; // YYYY-MM-DD
    };

    struct CareProduct {
        QString id;
        QString name;
        QString brand;
        QString area;        // Cilt, Saç, Vücut, Genel
        QString category;
        QString routineSlot; // Sabah, Akşam, Sabah & Akşam, Haftalık
        QString actives;     // e.g. "Retinol, Seramid"
        QString openedDateIso;
        int paoMonths = 12;
        QString expiryDateIso;
    };

    void loadFromDisk();
    bool saveToDisk() const;
    void ensureSampleData();
    void setStatus(const QString &msg);

    QVariantList stepsForSlot(const QString &slot) const;
    bool hasMorningSpfProduct() const;

    QString m_storageDir;
    QString m_storageFilePath;

    QString m_skinType = QStringLiteral("Karma");
    QString m_hairType = QStringLiteral("Normal / Dalgalı");
    QString m_bodyType = QStringLiteral("Normal / Günlük");
    QString m_careGoals = QStringLiteral("Nem dengesi, bariyer koruma, sağlıklı saç");
    QString m_sensitivities;

    QString m_shelfAreaFilter = QStringLiteral("Tümü");
    QString m_ingredientQuery;
    QString m_statusMessage;

    QList<RoutineStep> m_steps;
    QList<CareProduct> m_products;
};
