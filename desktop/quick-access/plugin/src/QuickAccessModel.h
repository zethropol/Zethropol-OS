#pragma once

#include "QuickAccessStore.h"

#include <QAbstractListModel>
#include <QString>
#include <QVector>
#include <QtQml/qqmlregistration.h>

namespace zethropol::quickaccess {

class QuickAccessModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString storagePath READ storagePath WRITE setStoragePath NOTIFY storagePathChanged)
    Q_PROPERTY(QString homeOverride READ homeOverride WRITE setHomeOverride NOTIFY homeOverrideChanged)
    Q_PROPERTY(bool dryRunOpen READ dryRunOpen WRITE setDryRunOpen NOTIFY dryRunOpenChanged)
    Q_PROPERTY(bool hideMissing READ hideMissing WRITE setHideMissing NOTIFY hideMissingChanged)
    Q_PROPERTY(QString filterMode READ filterMode WRITE setFilterMode NOTIFY filterModeChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY searchQueryChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countsChanged)
    Q_PROPERTY(int pinnedCount READ pinnedCount NOTIFY countsChanged)
    Q_PROPERTY(int filteredCount READ filteredCount NOTIFY countsChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QString lastOpenedName READ lastOpenedName NOTIFY openStateChanged)
    Q_PROPERTY(QString lastOpenedUrl READ lastOpenedUrl NOTIFY openStateChanged)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        NameRole,
        TargetRole,
        KindRole,
        KindLabelRole,
        PinnedRole,
        IsDefaultRole,
        ExistsRole
    };

    explicit QuickAccessModel(QObject *parent = nullptr);
    QuickAccessModel(const QString &storageFilePath,
                     const QString &homeOverride = QString(),
                     bool dryRunOpen = false,
                     QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString storagePath() const;
    void setStoragePath(const QString &path);

    QString homeOverride() const;
    void setHomeOverride(const QString &path);

    bool dryRunOpen() const;
    void setDryRunOpen(bool enabled);

    bool hideMissing() const;
    void setHideMissing(bool hide);

    QString filterMode() const;
    void setFilterMode(const QString &mode);

    QString searchQuery() const;
    void setSearchQuery(const QString &query);

    int totalCount() const;
    int pinnedCount() const;
    int filteredCount() const;
    QString lastError() const;
    QString lastOpenedName() const;
    QString lastOpenedUrl() const;

    Q_INVOKABLE QString addCustomItem(const QString &name,
                                      const QString &target,
                                      const QString &kind = QStringLiteral("auto"),
                                      bool pinned = false);
    Q_INVOKABLE bool togglePinned(const QString &id);
    Q_INVOKABLE bool moveItemUp(const QString &id);
    Q_INVOKABLE bool moveItemDown(const QString &id);
    Q_INVOKABLE bool removeItem(const QString &id);
    Q_INVOKABLE int restoreDefaults();
    Q_INVOKABLE bool openItem(const QString &id);
    Q_INVOKABLE bool reload();

signals:
    void storagePathChanged();
    void homeOverrideChanged();
    void dryRunOpenChanged();
    void hideMissingChanged();
    void filterModeChanged();
    void searchQueryChanged();
    void countsChanged();
    void lastErrorChanged();
    void openStateChanged();
    void opened(const QString &id, const QString &name, const QString &url);

private:
    void rebuildVisibleIndices();
    bool matchesFilter(const QuickAccessItem &item) const;
    bool persist();
    int findIndexById(const QString &id) const;
    void normalizeOrder();
    void setLastError(const QString &error);

    QuickAccessStore m_store;
    QString m_homeOverride;
    bool m_dryRunOpen = false;
    bool m_hideMissing = false;
    QVector<QuickAccessItem> m_items;
    QVector<int> m_visibleIndices;
    QString m_filterMode = QStringLiteral("all");
    QString m_searchQuery;
    QString m_lastError;
    QString m_lastOpenedName;
    QString m_lastOpenedUrl;
};

} // namespace zethropol::quickaccess
