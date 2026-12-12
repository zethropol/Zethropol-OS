#pragma once

#include "notifications/NotificationService.h"

#include <QAbstractListModel>

namespace zethropol::devicecenter {

class NotificationModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString deviceFilter READ deviceFilter WRITE setDeviceFilter NOTIFY filterChanged)
    Q_PROPERTY(QStringList deviceIdsFilter READ deviceIdsFilter WRITE setDeviceIdsFilter NOTIFY filterChanged)
    Q_PROPERTY(int categoryFilter READ categoryFilter WRITE setCategoryFilter NOTIFY filterChanged)
    Q_PROPERTY(int minimumSeverityFilter READ minimumSeverityFilter WRITE setMinimumSeverityFilter NOTIFY filterChanged)
    Q_PROPERTY(bool unreadOnly READ unreadOnly WRITE setUnreadOnly NOTIFY filterChanged)
    Q_PROPERTY(bool securityOnly READ securityOnly WRITE setSecurityOnly NOTIFY filterChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Roles {
        EventIdRole = Qt::UserRole + 1,
        SourceModuleRole,
        DeviceIdRole,
        CategoryRole,
        SeverityRole,
        TimestampRole,
        TitleRole,
        DescriptionRole,
        ToastSummaryRole,
        RelatedActionRole,
        ActionTargetRole,
        ReadStateRole,
        IsUnreadRole,
        GroupingKeyRole,
        PrivacyClassRole,
        ToastDismissedRole,
    };

    explicit NotificationModel(NotificationService *service, QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] QString deviceFilter() const { return m_deviceFilter; }
    void setDeviceFilter(const QString &deviceId);

    [[nodiscard]] QStringList deviceIdsFilter() const { return m_deviceIdsFilter; }
    void setDeviceIdsFilter(const QStringList &deviceIds);

    [[nodiscard]] int categoryFilter() const noexcept { return m_categoryFilter; }
    void setCategoryFilter(int category); // -1 = all

    [[nodiscard]] int minimumSeverityFilter() const noexcept { return m_minimumSeverityFilter; }
    void setMinimumSeverityFilter(int severity);

    [[nodiscard]] bool unreadOnly() const noexcept { return m_unreadOnly; }
    void setUnreadOnly(bool unreadOnly);

    [[nodiscard]] bool securityOnly() const noexcept { return m_securityOnly; }
    void setSecurityOnly(bool securityOnly);

public slots:
    void rebuild();

signals:
    void filterChanged();
    void countChanged();

private:
    NotificationService *m_service = nullptr;
    QString m_deviceFilter;
    QStringList m_deviceIdsFilter;
    int m_categoryFilter = -1;
    int m_minimumSeverityFilter = 0;
    bool m_unreadOnly = false;
    bool m_securityOnly = false;
    QList<NotificationEvent> m_rows;
};

} // namespace zethropol::devicecenter
