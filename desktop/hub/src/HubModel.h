#pragma once

#include "HubPackage.h"

#include <QAbstractListModel>
#include <QList>
#include <QProcess>
#include <QString>

namespace zethropol::hub {

class HubModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString activeCategory READ activeCategory WRITE setActiveCategory NOTIFY activeCategoryChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY searchQueryChanged)
    Q_PROPERTY(QString statusFilter READ statusFilter WRITE setStatusFilter NOTIFY statusFilterChanged)
    Q_PROPERTY(QString repoDirectory READ repoDirectory NOTIFY catalogChanged)
    Q_PROPERTY(int appsCount READ appsCount NOTIFY catalogChanged)
    Q_PROPERTY(int widgetsCount READ widgetsCount NOTIFY catalogChanged)
    Q_PROPERTY(int themesCount READ themesCount NOTIFY catalogChanged)
    Q_PROPERTY(int updatesCount READ updatesCount NOTIFY catalogChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(QString logOutput READ logOutput NOTIFY logOutputChanged)

public:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        DisplayNameRole,
        DescriptionRole,
        RepoVersionRole,
        InstalledVersionRole,
        PackageFilePathRole,
        ArchRole,
        CategoryKeyRole,
        StateKeyRole,
        CanInstallOrUpdateRole
    };

    explicit HubModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString activeCategory() const { return m_activeCategory; }
    void setActiveCategory(const QString &category);

    QString searchQuery() const { return m_searchQuery; }
    void setSearchQuery(const QString &query);

    QString statusFilter() const { return m_statusFilter; }
    void setStatusFilter(const QString &filter);

    QString repoDirectory() const { return m_repoDir; }
    int appsCount() const { return m_appsCount; }
    int widgetsCount() const { return m_widgetsCount; }
    int themesCount() const { return m_themesCount; }
    int updatesCount() const { return m_updatesCount; }
    bool busy() const { return m_busy; }
    QString statusMessage() const { return m_statusMessage; }
    QString logOutput() const { return m_logOutput; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void installOrUpdatePackage(const QString &pkgName);
    Q_INVOKABLE void removePackage(const QString &pkgName);
    Q_INVOKABLE void launchPackage(const QString &pkgName);
    Q_INVOKABLE void applyThemePackage(const QString &pkgName);
    Q_INVOKABLE void updateAllAvailable();
    Q_INVOKABLE void restartPlasma();
    Q_INVOKABLE void clearLog();

signals:
    void activeCategoryChanged();
    void searchQueryChanged();
    void statusFilterChanged();
    void catalogChanged();
    void busyChanged();
    void statusMessageChanged();
    void logOutputChanged();

private:
    void rebuildFiltered();
    void runPacmanInstall(const QStringList &pkgFiles, const QString &label);
    void runPacmanSyncInstall(const QStringList &pkgNames, const QString &label);
    void appendLog(const QString &text);
    void setBusy(bool b);
    void setStatusMessage(const QString &msg);

    QString m_repoDir;
    QString m_activeCategory = QStringLiteral("apps");
    QString m_searchQuery;
    QString m_statusFilter = QStringLiteral("all");

    QList<HubPackage> m_allPackages;
    QList<HubPackage> m_filtered;

    int m_appsCount = 0;
    int m_widgetsCount = 0;
    int m_themesCount = 0;
    int m_updatesCount = 0;

    bool m_busy = false;
    QString m_statusMessage;
    QString m_logOutput;
    QProcess *m_process = nullptr;
};

} // namespace zethropol::hub
