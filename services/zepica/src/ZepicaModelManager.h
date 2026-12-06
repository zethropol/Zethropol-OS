#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace zethropol::zepica {

enum class LicenseVerificationStatus {
    Verified = 0,
    PendingReview = 1,
    Restricted = 2,
    Rejected = 3,
    Unknown = 4
};

enum class CommercialUseStatus {
    Allowed = 0,
    Restricted = 1,
    NonCommercial = 2,
    Unknown = 3,
    AllowedWithRestrictions = 4
};

enum class ModelInstallationStatus {
    NotInstalled = 0,
    Incomplete = 1,
    HashMismatch = 2,
    LicenseUnverified = 3,
    Ready = 4,
    SizeMismatch = 5
};

struct ModelComponentRecord {
    QString componentId;
    QString role; // checkpoint, vae, text-encoder, lora, ip-adapter, controlnet, gguf-quant
    QString relativePath;
    qint64 expectedSizeBytes = 0;
    qint64 installedSizeBytes = 0;
    QString expectedSha256;
    QString actualSha256;
    QString licenseId;
    QString licenseFile;
    LicenseVerificationStatus licenseVerificationStatus = LicenseVerificationStatus::Unknown;
    CommercialUseStatus commercialUseStatus = CommercialUseStatus::Unknown;
    bool required = true;
    bool installed = false;
    bool hashVerified = false;
};

struct ModelCatalogEntry {
    QString modelId;
    QString displayName;
    QString modelFamily;
    QString modelVersion;
    QString source;
    QString licenseId;
    QString licenseUrl;
    QString licenseFile;
    QString licenseSha256;
    LicenseVerificationStatus licenseVerificationStatus = LicenseVerificationStatus::PendingReview;
    CommercialUseStatus commercialUseStatus = CommercialUseStatus::Unknown;
    QStringList expectedFiles;
    qint64 expectedSizeBytes = 0;
    qint64 installedSizeBytes = 0;
    QString sha256;
    QStringList backendRequirements;
    int minimumRamMb = 8192;
    int minimumVramMb = 4096;
    QStringList supportedTaskTypes;
    ModelInstallationStatus installationStatus = ModelInstallationStatus::NotInstalled;
    QVector<ModelComponentRecord> components;
};

QString licenseVerificationToString(LicenseVerificationStatus s);
QString commercialUseToString(CommercialUseStatus s);
QString installationStatusToString(ModelInstallationStatus s);

class ZepicaModelManager {
public:
    explicit ZepicaModelManager(const QString &modelsDir = QString());

    QString modelsDir() const;
    void setModelsDir(const QString &dir);

    const QVector<ModelCatalogEntry> &catalog() const;
    void setCatalog(const QVector<ModelCatalogEntry> &entries);
    void registerModel(const ModelCatalogEntry &entry);
    const ModelCatalogEntry *findModel(const QString &modelId) const;

    static QVector<ModelCatalogEntry> builtinCandidateCatalog();
    static QString computeFileSha256(const QString &filePath, qint64 *sizeOut = nullptr, QString *errorOut = nullptr);

    // Enforces that commercial use status is Unknown unless licenseVerificationStatus == Verified.
    // Note: isEligibleForCommercialUse() returns true for both Allowed and AllowedWithRestrictions
    // once Verified with a readable licenseFile; a true result does NOT imply unconditional
    // commercial use. Callers must also inspect effectiveCommercialUseStatus() to preserve
    // license restriction distinctions (e.g. CreativeML Open RAIL-M).
    static CommercialUseStatus effectiveCommercialUseStatus(const ModelCatalogEntry &entry);
    static bool isEligibleForCommercialUse(const ModelCatalogEntry &entry,
                                           const QString &modelsDir,
                                           QString *reasonOut = nullptr);

    ModelInstallationStatus verifyModel(const QString &modelId, QStringList *issuesOut = nullptr);
    void verifyAllModels();

    static QJsonObject entryToJson(const ModelCatalogEntry &entry);

private:
    QString m_modelsDir;
    QVector<ModelCatalogEntry> m_catalog;
};

} // namespace zethropol::zepica
