#pragma once

#include "LauncherStore.h"

#include <QAbstractListModel>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtQml/qqmlregistration.h>

namespace zethropol::quicklaunch {

class QuickLaunchModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString storagePath READ storagePath WRITE setStoragePath NOTIFY storagePathChanged)
    Q_PROPERTY(QStringList desktopDirs READ desktopDirs WRITE setDesktopDirs NOTIFY desktopDirsChanged)
    Q_PROPERTY(bool dryRunLaunch READ dryRunLaunch WRITE setDryRunLaunch NOTIFY dryRunLaunchChanged)
    Q_PROPERTY(QString viewMode READ viewMode WRITE setViewMode NOTIFY viewModeChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY searchQueryChanged)
    Q_PROPERTY(int favoritesCount READ favoritesCount NOTIFY countsChanged)
    Q_PROPERTY(int installedCount READ installedCount NOTIFY countsChanged)
    Q_PROPERTY(int filteredCount READ filteredCount NOTIFY countsChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QString lastLaunchedName READ lastLaunchedName NOTIFY launchStateChanged)
    Q_PROPERTY(QString lastLaunchedCommand READ lastLaunchedCommand NOTIFY launchStateChanged)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        NameRole,
        DescriptionRole,
        ExecRole,
        IconRole,
        CategoriesRole,
        IsCustomRole,
        IsFavoriteRole,
        PinnedRole
    };

    explicit QuickLaunchModel(QObject *parent = nullptr);
    QuickLaunchModel(const QString &storageFilePath,
                     const QStringList &desktopDirs,
                     bool dryRunLaunch = false,
                     QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString storagePath() const;
    void setStoragePath(const QString &path);

    QStringList desktopDirs() const;
    void setDesktopDirs(const QStringList &dirs);

    bool dryRunLaunch() const;
    void setDryRunLaunch(bool enabled);

    QString viewMode() const;
    void setViewMode(const QString &mode);

    QString searchQuery() const;
    void setSearchQuery(const QString &query);

    int favoritesCount() const;
    int installedCount() const;
    int filteredCount() const;
    QString lastError() const;
    QString lastLaunchedName() const;
    QString lastLaunchedCommand() const;

    Q_INVOKABLE void rescanApplications();
    Q_INVOKABLE bool addFavoriteFromApp(const QString &desktopId);
    Q_INVOKABLE QString addCustomLauncher(const QString &name,
                                          const QString &execCommand,
                                          const QString &description = QString(),
                                          const QString &icon = QStringLiteral("system-run"),
                                          bool pinned = false);
    Q_INVOKABLE bool togglePinned(const QString &id);
    Q_INVOKABLE bool moveFavoriteUp(const QString &id);
    Q_INVOKABLE bool moveFavoriteDown(const QString &id);
    Q_INVOKABLE bool removeFavorite(const QString &id);
    Q_INVOKABLE bool launchItem(const QString &id);
    Q_INVOKABLE bool isFavorite(const QString &id) const;
    Q_INVOKABLE bool reload();

signals:
    void storagePathChanged();
    void desktopDirsChanged();
    void dryRunLaunchChanged();
    void viewModeChanged();
    void searchQueryChanged();
    void countsChanged();
    void lastErrorChanged();
    void launchStateChanged();
    void launched(const QString &id, const QString &name, const QString &command);

private:
    void rebuildVisibleItems();
    bool matchesSearch(const LauncherEntry &entry) const;
    bool persistFavorites();
    int findFavoriteIndex(const QString &id) const;
    int findInstalledIndex(const QString &id) const;
    void normalizeFavoriteOrder();
    void setLastError(const QString &error);

    LauncherStore m_store;
    QStringList m_desktopDirs;
    bool m_dryRunLaunch = false;
    QVector<LauncherEntry> m_favorites;
    QVector<LauncherEntry> m_installed;
    QVector<LauncherEntry> m_visibleItems;
    QString m_viewMode = QStringLiteral("favorites");
    QString m_searchQuery;
    QString m_lastError;
    QString m_lastLaunchedName;
    QString m_lastLaunchedCommand;
};

} // namespace zethropol::quicklaunch
