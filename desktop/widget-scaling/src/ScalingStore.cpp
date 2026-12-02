#include "ScalingStore.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

namespace zethropol::scaling {

ScalingStore::ScalingStore(const QString &configDir)
    : m_configDir(configDir.trimmed().isEmpty() ? defaultConfigDir() : configDir.trimmed())
{
}

QString ScalingStore::defaultConfigDir()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    if (!base.isEmpty()) {
        return QDir(base).filePath(QStringLiteral("zethropol"));
    }
    return QDir::home().filePath(QStringLiteral(".config/zethropol"));
}

QString ScalingStore::configFilePath() const
{
    return QDir(m_configDir).filePath(QStringLiteral("widget-scaling.json"));
}

bool ScalingStore::load(ScalingConfig *outConfig, QString *errorOut) const
{
    if (!outConfig) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz yapılandırma işaretçisi.");
        return false;
    }

    QFile f(configFilePath());
    if (!f.exists()) {
        *outConfig = ScalingConfig{};
        return true;
    }
    if (!f.open(QIODevice::ReadOnly)) {
        if (errorOut) *errorOut = QStringLiteral("Ölçekleme yapılandırması okunamadı: %1").arg(f.errorString());
        return false;
    }

    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("JSON ayrıştırma hatası: %1").arg(err.errorString());
        return false;
    }

    *outConfig = ScalingConfig::fromJson(doc.object());
    return true;
}

bool ScalingStore::save(const ScalingConfig &config, QString *errorOut) const
{
    QDir dir(m_configDir);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        if (errorOut) *errorOut = QStringLiteral("Yapılandırma dizini oluşturulamadı: %1").arg(m_configDir);
        return false;
    }

    const QByteArray payload = QJsonDocument(config.toJson()).toJson(QJsonDocument::Indented);
    QSaveFile saveFile(configFilePath());
    if (!saveFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorOut) *errorOut = QStringLiteral("Atomik kayıt açılamadı: %1").arg(saveFile.errorString());
        return false;
    }
    if (saveFile.write(payload) != payload.size()) {
        saveFile.cancelWriting();
        if (errorOut) *errorOut = QStringLiteral("Atomik kayıt yazma hatası: %1").arg(saveFile.errorString());
        return false;
    }
    if (!saveFile.commit()) {
        if (errorOut) *errorOut = QStringLiteral("Atomik kayıt commit hatası: %1").arg(saveFile.errorString());
        return false;
    }
    return true;
}

} // namespace zethropol::scaling
