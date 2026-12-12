#include "ui/DeviceListModel.h"

namespace zethropol::devicecenter {

DeviceListModel::DeviceListModel(DeviceRegistry *registry,
                                 ConnectionManager *connectionManager,
                                 QObject *parent)
    : QAbstractListModel(parent)
    , m_registry(registry)
    , m_connectionManager(connectionManager)
{
    refresh();
}

int DeviceListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_items.size();
}

QHash<int, QByteArray> DeviceListModel::roleNames() const
{
    return {
        {DeviceIdRole, "deviceId"},
        {DisplayNameRole, "displayName"},
        {DeviceTypeRole, "deviceType"},
        {PreferredTransportRole, "preferredTransport"},
        {ConnectionStateRole, "connectionState"},
        {IsOnlineRole, "isOnline"},
        {ConnectionCountRole, "connectionCount"},
        {ConnectionsSummaryRole, "connectionsSummary"},
        {IsSelectedRole, "isSelected"},
        {PermNotificationsRole, "permNotifications"},
        {PermFileTransferRole, "permFileTransfer"},
        {PermClipboardSyncRole, "permClipboardSync"},
        {TrustStateRole, "trustState"},
        {ConnectionQualityRole, "connectionQuality"},
        {LastErrorRole, "lastError"},
        {LastSeenRole, "lastSeen"}
    };
}

QVariant DeviceListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) {
        return {};
    }
    const DeviceRecord &rec = m_items.at(index.row());
    const bool online = m_connectionManager
        && (m_connectionManager->deviceConnectionState(rec.deviceId) == ConnectionState::Connected
            || m_connectionManager->checkSelectedTransport(rec.deviceId).isOk());

    switch (role) {
    case DeviceIdRole:
        return rec.deviceId;
    case DisplayNameRole:
        return rec.displayName;
    case DeviceTypeRole:
        return deviceTypeToString(rec.type);
    case PreferredTransportRole:
        return transportTypeToString(rec.preferredTransport);
    case ConnectionStateRole:
        return m_connectionManager
            ? connectionStateToUserLabel(m_connectionManager->deviceConnectionState(rec.deviceId))
            : (online ? QStringLiteral("Bağlı") : QStringLiteral("Bağlı Değil"));
    case IsOnlineRole:
        return online;
    case ConnectionCountRole:
        return rec.connections.size();
    case ConnectionsSummaryRole: {
        QStringList labels;
        for (const DeviceConnectionInfo &c : rec.connections) {
            labels.append(QStringLiteral("%1 (%2)")
                              .arg(transportTypeToString(c.transport), c.transportDeviceId));
        }
        return labels.isEmpty() ? QStringLiteral("Bağlantı yok") : labels.join(QStringLiteral(" • "));
    }
    case IsSelectedRole:
        return m_selectedIds.contains(rec.deviceId);
    case PermNotificationsRole:
        return PermissionPolicy::isGranted(rec.permissions, Capability::Notifications);
    case PermFileTransferRole:
        return PermissionPolicy::isGranted(rec.permissions, Capability::FileTransfer);
    case PermClipboardSyncRole:
        return PermissionPolicy::isGranted(rec.permissions, Capability::ClipboardSync);
    case TrustStateRole:
        return trustStateToString(rec.trustState);
    case ConnectionQualityRole:
        return m_connectionManager
            ? connectionQualityToUserLabel(
                  m_connectionManager->transportStatus(rec.deviceId, rec.preferredTransport).quality)
            : QStringLiteral("Bilinmiyor");
    case LastErrorRole:
        return m_connectionManager ? m_connectionManager->lastErrorForDevice(rec.deviceId).userMessage : QString();
    case LastSeenRole: {
        if (!m_connectionManager) {
            return QStringLiteral("Bilinmiyor");
        }
        const auto ts = m_connectionManager->transportStatus(rec.deviceId, rec.preferredTransport).lastSuccessfulCommsUtc;
        return ts.isValid() ? ts.toLocalTime().toString(QStringLiteral("HH:mm:ss")) : QStringLiteral("Bilinmiyor");
    }
    default:
        return {};
    }
}

void DeviceListModel::refresh()
{
    beginResetModel();
    m_items = m_registry ? m_registry->devices() : QList<DeviceRecord>{};
    // Drop selections for removed devices
    QSet<QString> validIds;
    for (const DeviceRecord &rec : m_items) {
        validIds.insert(rec.deviceId);
    }
    const int prevSel = m_selectedIds.size();
    m_selectedIds.intersect(validIds);
    endResetModel();

    emit countChanged();
    if (m_selectedIds.size() != prevSel) {
        emit selectionChanged();
    }
}

void DeviceListModel::replaceSelectionId(const QString &oldDeviceId, const QString &newDeviceId)
{
    if (oldDeviceId.isEmpty() || newDeviceId.isEmpty() || oldDeviceId == newDeviceId) {
        return;
    }
    if (m_selectedIds.remove(oldDeviceId)) {
        m_selectedIds.insert(newDeviceId);
        emit selectionChanged();
    }
}

void DeviceListModel::toggleSelection(const QString &deviceId)
{
    const QString id = deviceId.trimmed();
    int row = -1;
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).deviceId == id) {
            row = i;
            break;
        }
    }
    if (row < 0) {
        return;
    }
    if (m_selectedIds.contains(id)) {
        m_selectedIds.remove(id);
    } else {
        m_selectedIds.insert(id);
    }
    const QModelIndex idx = index(row, 0);
    emit dataChanged(idx, idx, {IsSelectedRole});
    emit selectionChanged();
}

void DeviceListModel::clearSelection()
{
    if (m_selectedIds.isEmpty()) {
        return;
    }
    m_selectedIds.clear();
    if (!m_items.isEmpty()) {
        emit dataChanged(index(0, 0), index(m_items.size() - 1, 0), {IsSelectedRole});
    }
    emit selectionChanged();
}

bool DeviceListModel::isSelected(const QString &deviceId) const
{
    return m_selectedIds.contains(deviceId.trimmed());
}

QStringList DeviceListModel::selectedDeviceIds() const
{
    return QStringList(m_selectedIds.cbegin(), m_selectedIds.cend());
}

} // namespace zethropol::devicecenter
