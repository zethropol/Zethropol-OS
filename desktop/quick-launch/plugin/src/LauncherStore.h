#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace zethropol::quicklaunch {

struct LauncherEntry {
    QString id;
    QString name;
    QString description;
    QString exec;
    QString icon;
    QString categories;
    QString desktopFilePath;
    bool isCustom = false;
    bool pinned = false;
    int order = 0;
};

struct ParsedCommand {
    QString program;
    QStringList arguments;
    bool valid = false;
};

ParsedCommand parseExecCommand(const QString &execLine);

class LauncherStore {
public:
    explicit LauncherStore(const QString &storageFilePath = QString());

    QString storageFilePath() const;
    void setStorageFilePath(const QString &storageFilePath);

    bool loadFavorites(QVector<LauncherEntry> &outFavorites, QString *errorOut = nullptr) const;
    bool saveFavorites(const QVector<LauncherEntry> &favorites, QString *errorOut = nullptr) const;

    static QVector<LauncherEntry> scanDesktopApplications(const QStringList &searchDirs = QStringList());
    static QStringList defaultDesktopDirs();
    static QString defaultStorageFilePath();

private:
    QString m_storageFilePath;
};

} // namespace zethropol::quicklaunch
