#include "settings/AutostartManager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

namespace zethropol::devicecenter {

AutostartManager::AutostartManager(const QString &xdgConfigHomeOverride)
    : m_configHome(xdgConfigHomeOverride.trimmed().isEmpty()
                       ? QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                       : xdgConfigHomeOverride.trimmed())
{
}

QString AutostartManager::desktopFilePath() const
{
    return QDir(m_configHome).filePath(QStringLiteral("autostart/org.zethropol.device-center.desktop"));
}

bool AutostartManager::isEnabled() const
{
    const QFileInfo fi(desktopFilePath());
    return fi.exists() && fi.isFile() && !fi.isSymLink();
}

bool AutostartManager::setEnabled(bool enabled, QString *errorOut) const
{
    const QString path = desktopFilePath();
    if (!enabled) {
        if (!QFile::exists(path)) {
            if (errorOut) errorOut->clear();
            return true;
        }
        if (!QFile::remove(path)) {
            if (errorOut) *errorOut = QStringLiteral("Otomatik başlatma dosyası kaldırılamadı.");
            return false;
        }
        if (errorOut) errorOut->clear();
        return true;
    }

    const QString dirPath = QFileInfo(path).absolutePath();
    if (!QDir().mkpath(dirPath)) {
        if (errorOut) *errorOut = QStringLiteral("Otomatik başlatma dizini oluşturulamadı.");
        return false;
    }

    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorOut) *errorOut = QStringLiteral("Otomatik başlatma dosyası açılamadı.");
        return false;
    }

    const QByteArray content =
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=Zethropol Device Center\n"
        "Comment=Zethropol OS multi-protocol device manager\n"
        "Exec=/usr/bin/zethropol-device-center --minimized\n"
        "Icon=zethropol-device-center\n"
        "Terminal=false\n"
        "Categories=System;Utility;\n"
        "X-GNOME-Autostart-enabled=true\n";

    if (out.write(content) != content.size() || !out.commit()) {
        if (errorOut) *errorOut = QStringLiteral("Otomatik başlatma dosyası kaydedilemedi.");
        return false;
    }
    if (errorOut) errorOut->clear();
    return true;
}

} // namespace zethropol::devicecenter
