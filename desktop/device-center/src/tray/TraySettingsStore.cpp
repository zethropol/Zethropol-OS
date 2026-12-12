#include "tray/TraySettingsStore.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace zethropol::devicecenter {

TraySettingsStore::TraySettingsStore(const QString &storageDir)
    : m_storageDir(storageDir.isEmpty()
                       ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                       : storageDir)
{
}

QString TraySettingsStore::settingsFilePath() const
{
    return QDir(m_storageDir).filePath(QStringLiteral("tray_settings.json"));
}

bool TraySettingsStore::load(TraySettings &outSettings, QString *errorOut) const
{
    outSettings = TraySettings{};
    QFile file(settingsFilePath());
    if (!file.exists()) {
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut) *errorOut = file.errorString();
        return false;
    }

    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = err.errorString();
        return false;
    }
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("schemaVersion")).toInt(-1) != kSchemaVersion) {
        if (errorOut) *errorOut = QStringLiteral("Desteklenmeyen tray_settings şeması.");
        return false;
    }

    outSettings.startMinimizedToTray = root.value(QStringLiteral("startMinimizedToTray")).toBool(false);
    outSettings.minimizeToTrayOnClose = root.value(QStringLiteral("minimizeToTrayOnClose")).toBool(true);
    outSettings.showStatusIndicators = root.value(QStringLiteral("showStatusIndicators")).toBool(true);
    outSettings.showUnreadBadge = root.value(QStringLiteral("showUnreadBadge")).toBool(true);
    return true;
}

bool TraySettingsStore::save(const TraySettings &settings, QString *errorOut) const
{
    QDir().mkpath(m_storageDir);
    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), kSchemaVersion);
    root.insert(QStringLiteral("startMinimizedToTray"), settings.startMinimizedToTray);
    root.insert(QStringLiteral("minimizeToTrayOnClose"), settings.minimizeToTrayOnClose);
    root.insert(QStringLiteral("showStatusIndicators"), settings.showStatusIndicators);
    root.insert(QStringLiteral("showUnreadBadge"), settings.showUnreadBadge);

    QSaveFile file(settingsFilePath());
    if (!file.open(QIODevice::WriteOnly)) {
        if (errorOut) *errorOut = file.errorString();
        return false;
    }
    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(bytes) != bytes.size() || !file.commit()) {
        if (errorOut) *errorOut = file.errorString();
        return false;
    }
    return true;
}

} // namespace zethropol::devicecenter
