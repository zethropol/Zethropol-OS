#include "notifications/NotificationModel.h"

namespace zethropol::devicecenter {

NotificationModel::NotificationModel(NotificationService *service, QObject *parent)
    : QAbstractListModel(parent)
    , m_service(service)
{
    if (m_service) {
        connect(m_service, &NotificationService::historyChanged,
                this, &NotificationModel::rebuild);
        rebuild();
    }
}

int NotificationModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_rows.size();
}

QVariant NotificationModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) {
        return {};
    }
    const NotificationEvent &e = m_rows.at(index.row());
    switch (role) {
    case EventIdRole: return e.eventId;
    case SourceModuleRole: return e.sourceModule;
    case DeviceIdRole: return e.deviceId;
    case CategoryRole: return static_cast<int>(e.category);
    case SeverityRole: return static_cast<int>(e.severity);
    case TimestampRole: return e.timestamp;
    case TitleRole: return e.title;
    case DescriptionRole: return e.description;
    case ToastSummaryRole: return e.toastSummary;
    case RelatedActionRole: return static_cast<int>(e.relatedAction);
    case ActionTargetRole: return e.actionTarget;
    case ReadStateRole: return static_cast<int>(e.readState);
    case IsUnreadRole: return e.readState == NotificationReadState::Unread;
    case GroupingKeyRole: return e.groupingKey;
    case PrivacyClassRole: return static_cast<int>(e.privacyClass);
    case ToastDismissedRole: return e.toastDismissed;
    default: return {};
    }
}

QHash<int, QByteArray> NotificationModel::roleNames() const
{
    return {
        {EventIdRole, "eventId"},
        {SourceModuleRole, "sourceModule"},
        {DeviceIdRole, "deviceId"},
        {CategoryRole, "category"},
        {SeverityRole, "severity"},
        {TimestampRole, "timestamp"},
        {TitleRole, "title"},
        {DescriptionRole, "description"},
        {ToastSummaryRole, "toastSummary"},
        {RelatedActionRole, "relatedAction"},
        {ActionTargetRole, "actionTarget"},
        {ReadStateRole, "readState"},
        {IsUnreadRole, "isUnread"},
        {GroupingKeyRole, "groupingKey"},
        {PrivacyClassRole, "privacyClass"},
        {ToastDismissedRole, "toastDismissed"},
    };
}

void NotificationModel::setDeviceFilter(const QString &deviceId)
{
    if (m_deviceFilter == deviceId) {
        return;
    }
    m_deviceFilter = deviceId;
    emit filterChanged();
    rebuild();
}

void NotificationModel::setDeviceIdsFilter(const QStringList &deviceIds)
{
    if (m_deviceIdsFilter == deviceIds) {
        return;
    }
    m_deviceIdsFilter = deviceIds;
    emit filterChanged();
    rebuild();
}

void NotificationModel::setCategoryFilter(int category)
{
    if (m_categoryFilter == category) {
        return;
    }
    m_categoryFilter = category;
    emit filterChanged();
    rebuild();
}

void NotificationModel::setMinimumSeverityFilter(int severity)
{
    if (m_minimumSeverityFilter == severity) {
        return;
    }
    m_minimumSeverityFilter = severity;
    emit filterChanged();
    rebuild();
}

void NotificationModel::setUnreadOnly(bool unreadOnly)
{
    if (m_unreadOnly == unreadOnly) {
        return;
    }
    m_unreadOnly = unreadOnly;
    emit filterChanged();
    rebuild();
}

void NotificationModel::setSecurityOnly(bool securityOnly)
{
    if (m_securityOnly == securityOnly) {
        return;
    }
    m_securityOnly = securityOnly;
    emit filterChanged();
    rebuild();
}

void NotificationModel::rebuild()
{
    beginResetModel();
    m_rows.clear();
    if (m_service) {
        const QList<NotificationEvent> source = m_securityOnly
            ? m_service->history().securityEvents()
            : m_service->history().allEvents();
        for (const auto &e : source) {
            if (!m_deviceFilter.isEmpty() && e.deviceId != m_deviceFilter) {
                continue;
            }
            if (!m_deviceIdsFilter.isEmpty() && !m_deviceIdsFilter.contains(e.deviceId)) {
                continue;
            }
            if (m_categoryFilter >= 0 && static_cast<int>(e.category) != m_categoryFilter) {
                continue;
            }
            if (static_cast<int>(e.severity) < m_minimumSeverityFilter) {
                continue;
            }
            if (m_unreadOnly && e.readState != NotificationReadState::Unread) {
                continue;
            }
            m_rows.append(e);
        }
    }
    endResetModel();
    emit countChanged();
}

} // namespace zethropol::devicecenter
