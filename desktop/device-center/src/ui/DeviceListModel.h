#pragma once

#include "core/DeviceRegistry.h"
#include "transports/ConnectionManager.h"

#include <QAbstractListModel>
#include <QSet>
#include <QString>

namespace zethropol::devicecenter {

class DeviceListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged)

public:
    enum Roles {
        DeviceIdRole = Qt::UserRole + 1,
        DisplayNameRole,
        DeviceTypeRole,
        PreferredTransportRole,
        ConnectionStateRole,
        IsOnlineRole,
        ConnectionCountRole,
        ConnectionsSummaryRole,
        IsSelectedRole,
        PermNotificationsRole,
        PermFileTransferRole,
        PermClipboardSyncRole,
        TrustStateRole,
        ConnectionQualityRole,
        LastErrorRole,
        LastSeenRole
    };

    explicit DeviceListModel(DeviceRegistry *registry,
                             ConnectionManager *connectionManager,
                             QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int selectedCount() const { return m_selectedIds.size(); }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void toggleSelection(const QString &deviceId);
    Q_INVOKABLE void clearSelection();
    void replaceSelectionId(const QString &oldDeviceId, const QString &newDeviceId);
    Q_INVOKABLE bool isSelected(const QString &deviceId) const;
    Q_INVOKABLE QStringList selectedDeviceIds() const;

signals:
    void countChanged();
    void selectionChanged();

private:
    DeviceRegistry *m_registry = nullptr;
    ConnectionManager *m_connectionManager = nullptr;
    QList<DeviceRecord> m_items;
    QSet<QString> m_selectedIds;
};

} // namespace zethropol::devicecenter
