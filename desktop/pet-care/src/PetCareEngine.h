#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class PetCareEngine : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList pets READ pets NOTIFY petsChanged)
    Q_PROPERTY(QVariantMap selectedPet READ selectedPet NOTIFY selectionChanged)
    Q_PROPERTY(int selectedIndex READ selectedIndex WRITE setSelectedIndex NOTIFY selectionChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY petsChanged)
    Q_PROPERTY(QVariantList breedResults READ breedResults NOTIFY breedChanged)
    Q_PROPERTY(QVariantMap triageResult READ triageResult NOTIFY triageChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)

public:
    explicit PetCareEngine(QObject *parent = nullptr);

    QVariantList pets() const;
    QVariantMap selectedPet() const;
    int selectedIndex() const { return m_selectedIndex; }
    QString searchQuery() const { return m_searchQuery; }
    QVariantList breedResults() const { return m_breedResults; }
    QVariantMap triageResult() const { return m_triageResult; }
    QString statusMessage() const { return m_statusMessage; }

    void setSelectedIndex(int idx);
    void setSearchQuery(const QString &q);

    Q_INVOKABLE bool addPet(const QString &name,
                            const QString &speciesGroup,
                            const QString &breed,
                            const QString &birthDateIso,
                            const QString &microchip,
                            const QString &allergies,
                            const QString &vetClinic,
                            const QString &vetPhone,
                            const QString &foodNote);
    Q_INVOKABLE void deleteSelectedPet();
    Q_INVOKABLE void setSelectedPetPhoto(const QString &photoPathOrUrl);
    Q_INVOKABLE void markVaccineDone(int vaccineIndex);
    Q_INVOKABLE void addAppointment(const QString &dateText, const QString &clinic, const QString &reason);
    Q_INVOKABLE void addHealthLog(double weightKg, const QString &note);

    Q_INVOKABLE QVariantList identifyBreed(const QString &speciesGroup,
                                           const QString &coatLength,
                                           const QString &colorPattern,
                                           const QString &earFaceShape,
                                           const QString &sizeClass);
    Q_INVOKABLE bool addBreedToCatalog(const QString &speciesGroup,
                                       const QString &breedName,
                                       const QString &coatLength,
                                       const QString &colorPattern,
                                       const QString &earFaceShape,
                                       const QString &sizeClass,
                                       const QString &careTip);

    Q_INVOKABLE QVariantList symptomsForSpecies(const QString &speciesGroup) const;
    Q_INVOKABLE QVariantMap evaluateSymptoms(const QString &speciesGroup, const QStringList &symptomIds);
    Q_INVOKABLE void copyVetSummaryToClipboard();
    Q_INVOKABLE bool exportPassport(const QString &format, const QString &outputPathOrUrl);

    static int computeDaysUntilDue(const QString &lastDoneIso, int intervalDays);
    static QVariantList defaultVaccinesForSpecies(const QString &speciesGroup);

signals:
    void petsChanged();
    void selectionChanged();
    void breedChanged();
    void triageChanged();
    void statusMessageChanged();

private:
    void setStatus(const QString &msg);
    void seedBreedCatalog();
    void seedSamplePets();
    void loadFromDisk();
    void saveToDisk() const;
    QString storageFilePath() const;

    QVariantList m_breedCatalog;
    QVariantList m_allPets;
    QVariantList m_breedResults;
    QVariantMap m_triageResult;
    int m_selectedIndex = 0;
    QString m_searchQuery;
    QString m_statusMessage = QStringLiteral("Zethropol PetCare hazır.");
};
