#include "core/DeviceStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>
#include <QStandardPaths>

namespace zethropol::devicecenter {

DeviceStore::DeviceStore(const QString &baseDirOverride)
{
    if (!baseDirOverride.trimmed().isEmpty()) {
        m_baseDir = baseDirOverride.trimmed();
    } else {
        const QString dataRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        m_baseDir = dataRoot.isEmpty()
            ? QDir::homePath() + QStringLiteral("/.local/share/zethropol-device-center")
            : dataRoot;
    }
}

QString DeviceStore::registryFilePath() const
{
    return QDir(m_baseDir).filePath(QStringLiteral("registry.json"));
}

QString DeviceStore::configFilePath() const
{
    return QDir(m_baseDir).filePath(QStringLiteral("config.json"));
}

DeviceError DeviceStore::writeJsonAtomic(const QString &filePath, const QJsonObject &rootObj)
{
    const QFileInfo fi(filePath);
    if (!QDir().mkpath(fi.absolutePath())) {
        return DeviceError::make(
            DeviceErrorCode::StorageWriteError,
            QStringLiteral("Veri dizini oluşturulamadı: %1").arg(fi.absolutePath()));
    }

    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return DeviceError::make(
            DeviceErrorCode::StorageWriteError,
            QStringLiteral("Dosya yazma için açılamadı: %1").arg(file.errorString()));
    }

    const QByteArray payload = QJsonDocument(rootObj).toJson(QJsonDocument::Indented);
    if (file.write(payload) != payload.size()) {
        file.cancelWriting();
        return DeviceError::make(
            DeviceErrorCode::StorageWriteError,
            QStringLiteral("JSON verisi tam yazılamadı."));
    }

    if (!file.commit()) {
        return DeviceError::make(
            DeviceErrorCode::StorageWriteError,
            QStringLiteral("Atomik dosya kaydı başarısız: %1").arg(file.errorString()));
    }

    return DeviceError::ok();
}

QJsonObject DeviceStore::readJsonObject(const QString &filePath, bool *existsOut, DeviceError *errorOut)
{
    QFile file(filePath);
    if (!file.exists()) {
        if (existsOut) *existsOut = false;
        if (errorOut) *errorOut = DeviceError::ok();
        return {};
    }
    if (existsOut) *existsOut = true;

    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut) {
            *errorOut = DeviceError::make(
                DeviceErrorCode::StorageReadError,
                QStringLiteral("Dosya okunamadı: %1").arg(file.errorString()));
        }
        return {};
    }

    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) {
            *errorOut = DeviceError::make(
                DeviceErrorCode::CorruptedData,
                QStringLiteral("JSON verisi bozuk: %1").arg(parseErr.errorString()));
        }
        return {};
    }

    if (errorOut) *errorOut = DeviceError::ok();
    return doc.object();
}

QList<DeviceRecord> DeviceStore::loadRegistry(DeviceError *errorOut) const
{
    bool exists = false;
    DeviceError readErr;
    const QJsonObject root = readJsonObject(registryFilePath(), &exists, &readErr);
    if (!readErr.isOk()) {
        if (errorOut) *errorOut = readErr;
        return {};
    }
    if (!exists) {
        if (errorOut) *errorOut = DeviceError::ok();
        return {};
    }

    const int ver = root.value(QStringLiteral("schemaVersion")).toInt(-1);
    if (ver < kMinSupportedRegistrySchemaVersion || ver > kRegistrySchemaVersion) {
        if (errorOut) {
            *errorOut = DeviceError::make(
                DeviceErrorCode::UnsupportedSchemaVersion,
                QStringLiteral("Desteklenmeyen kayıt defteri şema sürümü: %1").arg(ver));
        }
        return {};
    }

    if (!root.value(QStringLiteral("devices")).isArray()) {
        if (errorOut) {
            *errorOut = DeviceError::make(
                DeviceErrorCode::CorruptedData,
                QStringLiteral("Kayıt defteri 'devices' dizisi eksik veya bozuk."));
        }
        return {};
    }

    QList<DeviceRecord> result;
    const QJsonArray arr = root.value(QStringLiteral("devices")).toArray();
    for (const QJsonValue &v : arr) {
        if (!v.isObject()) {
            continue;
        }
        bool ok = false;
        DeviceRecord rec = DeviceRecord::fromJson(v.toObject(), &ok);
        if (!ok) {
            continue;
        }
        // Backward-compatible migration from schema v1 -> v2:
        // attach explicit migration linkEvidence for legacy connections lacking evidence.
        if (ver == 1) {
            for (DeviceConnectionInfo &conn : rec.connections) {
                if (!conn.linkEvidence.isValid()) {
                    conn.linkEvidence.tier = IdentityEvidenceTier::UserConfirmed;
                    conn.linkEvidence.kind = QStringLiteral("migrated_v1_link");
                    conn.linkEvidence.value = conn.transportDeviceId;
                    conn.linkEvidence.source = QStringLiteral("migration");
                    conn.linkEvidence.recordedAtUtc = rec.updatedAtUtc.isValid()
                        ? rec.updatedAtUtc
                        : QDateTime::currentDateTimeUtc();
                }
            }
        }
        result.append(rec);
    }

    if (errorOut) *errorOut = DeviceError::ok();
    return result;
}

DeviceError DeviceStore::saveRegistry(const QList<DeviceRecord> &devices) const
{
    QJsonArray arr;
    for (const DeviceRecord &rec : devices) {
        arr.append(rec.toJson());
    }
    const QJsonObject root{
        {QStringLiteral("schemaVersion"), kRegistrySchemaVersion},
        {QStringLiteral("savedAtUtc"), QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
        {QStringLiteral("devices"), arr}
    };
    return writeJsonAtomic(registryFilePath(), root);
}

DeviceCenterConfig DeviceStore::loadConfig(DeviceError *errorOut) const
{
    bool exists = false;
    DeviceError readErr;
    const QJsonObject root = readJsonObject(configFilePath(), &exists, &readErr);
    if (!readErr.isOk()) {
        if (errorOut) *errorOut = readErr;
        return DeviceCenterConfig{};
    }
    if (!exists) {
        if (errorOut) *errorOut = DeviceError::ok();
        return DeviceCenterConfig{};
    }
    return DeviceCenterConfig::fromJson(root, errorOut);
}

DeviceError DeviceStore::saveConfig(const DeviceCenterConfig &config) const
{
    return writeJsonAtomic(configFilePath(), config.toJson());
}

} // namespace zethropol::devicecenter
