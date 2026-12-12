#include "workspace/WorkspaceLayoutStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>
#include <QStandardPaths>

namespace zethropol::devicecenter {

WorkspaceLayoutStore::WorkspaceLayoutStore(const QString &baseDirOverride)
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

QString WorkspaceLayoutStore::workspaceFilePath() const
{
    return QDir(m_baseDir).filePath(QStringLiteral("workspace.json"));
}

WorkspaceLayoutState WorkspaceLayoutStore::load(DeviceError *errorOut, bool *fileExistsOut) const
{
    QFile file(workspaceFilePath());
    if (!file.exists()) {
        if (fileExistsOut) *fileExistsOut = false;
        if (errorOut) *errorOut = DeviceError::ok();
        return WorkspaceLayoutState::createDefault();
    }
    if (fileExistsOut) *fileExistsOut = true;

    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut) {
            *errorOut = DeviceError::make(
                DeviceErrorCode::StorageReadError,
                QStringLiteral("Çalışma alanı dosyası okunamadı: %1").arg(file.errorString()));
        }
        return WorkspaceLayoutState::createDefault();
    }

    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) {
            *errorOut = DeviceError::make(
                DeviceErrorCode::CorruptedData,
                QStringLiteral("workspace.json bozuk: %1").arg(parseErr.errorString()));
        }
        return WorkspaceLayoutState::createDefault();
    }

    return WorkspaceLayoutState::fromJson(doc.object(), errorOut);
}

DeviceError WorkspaceLayoutStore::save(const WorkspaceLayoutState &state) const
{
    const QString path = workspaceFilePath();
    const QFileInfo fi(path);
    if (!QDir().mkpath(fi.absolutePath())) {
        return DeviceError::make(
            DeviceErrorCode::StorageWriteError,
            QStringLiteral("Çalışma alanı dizini oluşturulamadı: %1").arg(fi.absolutePath()));
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return DeviceError::make(
            DeviceErrorCode::StorageWriteError,
            QStringLiteral("workspace.json yazma için açılamadı: %1").arg(file.errorString()));
    }

    const QByteArray payload = QJsonDocument(state.toJson()).toJson(QJsonDocument::Indented);
    if (file.write(payload) != payload.size()) {
        file.cancelWriting();
        return DeviceError::make(
            DeviceErrorCode::StorageWriteError,
            QStringLiteral("workspace.json verisi tam yazılamadı."));
    }

    if (!file.commit()) {
        return DeviceError::make(
            DeviceErrorCode::StorageWriteError,
            QStringLiteral("workspace.json atomik kaydı başarısız: %1").arg(file.errorString()));
    }
    return DeviceError::ok();
}

} // namespace zethropol::devicecenter
