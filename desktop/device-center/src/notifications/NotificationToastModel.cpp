#include "notifications/NotificationToastModel.h"

namespace zethropol::devicecenter {

NotificationToastModel::NotificationToastModel(NotificationService *service, QObject *parent)
    : QAbstractListModel(parent)
    , m_service(service)
{
    m_tickTimer.setInterval(kTickIntervalMs);
    connect(&m_tickTimer, &QTimer::timeout, this, [this]() {
        advanceTimeMs(kTickIntervalMs);
    });

    if (m_service) {
        connect(m_service, &NotificationService::eventPublished,
                this, &NotificationToastModel::onEventPublished);
        connect(m_service, &NotificationService::eventRemoved,
                this, &NotificationToastModel::onEventRemoved);
        connect(m_service, &NotificationService::policyChanged,
                this, &NotificationToastModel::onPolicyChanged);
    }
}

int NotificationToastModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    return m_visible.size();
}

QVariant NotificationToastModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visible.size()) {
        return {};
    }
    const NotificationToastItem &item = m_visible.at(index.row());
    switch (role) {
    case EventIdRole: return item.eventId;
    case DeviceIdRole: return item.deviceId;
    case CategoryRole: return static_cast<int>(item.category);
    case SeverityRole: return static_cast<int>(item.severity);
    case TitleRole: return item.title;
    case BodyRole: return item.body;
    case RelatedActionRole: return static_cast<int>(item.relatedAction);
    case ActionTargetRole: return item.actionTarget;
    case GroupCountRole: return item.groupCount;
    case RemainingMsRole: return item.remainingMs;
    case TotalDurationMsRole: return item.totalDurationMs;
    case HoveredRole: return item.hovered;
    case PersistentRole: return item.persistent;
    default: return {};
    }
}

QHash<int, QByteArray> NotificationToastModel::roleNames() const
{
    return {
        {EventIdRole, "eventId"},
        {DeviceIdRole, "deviceId"},
        {CategoryRole, "category"},
        {SeverityRole, "severity"},
        {TitleRole, "title"},
        {BodyRole, "body"},
        {RelatedActionRole, "relatedAction"},
        {ActionTargetRole, "actionTarget"},
        {GroupCountRole, "groupCount"},
        {RemainingMsRole, "remainingMs"},
        {TotalDurationMsRole, "totalDurationMs"},
        {HoveredRole, "hovered"},
        {PersistentRole, "persistent"},
    };
}

int NotificationToastModel::durationForSeverity(NotificationSeverity severity) noexcept
{
    switch (severity) {
    case NotificationSeverity::Information: return kInfoDurationMs;
    case NotificationSeverity::Warning: return kWarningDurationMs;
    case NotificationSeverity::Critical: return 0; // persistent until user closes
    }
    return kInfoDurationMs;
}

void NotificationToastModel::onEventPublished(const NotificationEvent &event,
                                              const NotificationDecision &decision,
                                              const GroupingOutcome &grouping)
{
    if (!decision.showToast) {
        return;
    }

    // Update existing visible toast in-place if same (deviceId, groupingKey) and not Critical Security
    if (!event.isCriticalSecurity() && !event.groupingKey.trimmed().isEmpty()) {
        for (int i = 0; i < m_visible.size(); ++i) {
            auto &v = m_visible[i];
            if (v.deviceId == event.deviceId && v.groupingKey == event.groupingKey
                && v.category == event.category) {
                v.eventId = event.eventId;
                v.groupCount = grouping.summary.count;
                v.title = grouping.grouped ? grouping.summary.title : decision.toastTitle;
                v.body = decision.toastBody;
                if (static_cast<int>(event.severity) > static_cast<int>(v.severity)) {
                    v.severity = event.severity;
                    v.totalDurationMs = durationForSeverity(v.severity);
                    v.persistent = (v.severity == NotificationSeverity::Critical);
                }
                v.remainingMs = v.totalDurationMs;
                const QModelIndex idx = index(i, 0);
                emit dataChanged(idx, idx);
                return;
            }
        }
    }

    NotificationToastItem item;
    item.eventId = event.eventId;
    item.deviceId = event.deviceId;
    item.groupingKey = event.groupingKey;
    item.category = event.category;
    item.severity = event.severity;
    item.title = grouping.grouped ? grouping.summary.title : decision.toastTitle;
    item.body = decision.toastBody;
    item.relatedAction = event.relatedAction;
    item.actionTarget = event.actionTarget;
    item.groupCount = grouping.summary.count;
    item.totalDurationMs = durationForSeverity(event.severity);
    item.remainingMs = item.totalDurationMs;
    item.persistent = (event.severity == NotificationSeverity::Critical);

    if (m_visible.size() < kMaxVisibleToasts) {
        // Insert Critical at top, otherwise append
        const int insertRow = item.persistent ? 0 : m_visible.size();
        beginInsertRows(QModelIndex(), insertRow, insertRow);
        m_visible.insert(insertRow, item);
        endInsertRows();
        emit countChanged();
        updateTimerState();
    } else {
        enqueueItem(item);
        emit countChanged();
    }
}

void NotificationToastModel::enqueueItem(const NotificationToastItem &item)
{
    // Priority order: Critical (2) > Warning (1) > Information (0), FIFO within same priority
    int pos = m_queue.size();
    for (int i = 0; i < m_queue.size(); ++i) {
        if (static_cast<int>(item.severity) > static_cast<int>(m_queue[i].severity)) {
            pos = i;
            break;
        }
    }
    m_queue.insert(pos, item);
}

void NotificationToastModel::dismissToast(const QString &eventId)
{
    for (int i = 0; i < m_visible.size(); ++i) {
        if (m_visible[i].eventId == eventId) {
            beginRemoveRows(QModelIndex(), i, i);
            m_visible.removeAt(i);
            endRemoveRows();
            if (m_service) {
                // Strictly marks toastDismissed only; NEVER changes readState or deletes history.
                m_service->dismissToast(eventId);
            }
            promoteFromQueue();
            emit countChanged();
            updateTimerState();
            return;
        }
    }
}

void NotificationToastModel::setToastHovered(const QString &eventId, bool hovered)
{
    for (int i = 0; i < m_visible.size(); ++i) {
        if (m_visible[i].eventId == eventId) {
            if (m_visible[i].hovered == hovered) return;
            m_visible[i].hovered = hovered;
            const QModelIndex idx = index(i, 0);
            emit dataChanged(idx, idx, {HoveredRole});
            return;
        }
    }
}

void NotificationToastModel::advanceTimeMs(int elapsedMs)
{
    if (elapsedMs <= 0 || m_visible.isEmpty()) return;

    QStringList expiredIds;
    for (int i = 0; i < m_visible.size(); ++i) {
        auto &item = m_visible[i];
        if (item.persistent || item.hovered) {
            continue;
        }
        item.remainingMs -= elapsedMs;
        if (item.remainingMs <= 0) {
            expiredIds.append(item.eventId);
        } else {
            const QModelIndex idx = index(i, 0);
            emit dataChanged(idx, idx, {RemainingMsRole});
        }
    }

    for (const QString &id : expiredIds) {
        dismissToast(id);
    }
}

void NotificationToastModel::onEventRemoved(const QString &eventId)
{
    if (eventId.isEmpty()) return;
    bool changed = false;
    for (int i = m_queue.size() - 1; i >= 0; --i) {
        if (m_queue[i].eventId == eventId) {
            m_queue.removeAt(i);
            changed = true;
        }
    }
    for (int i = m_visible.size() - 1; i >= 0; --i) {
        if (m_visible[i].eventId == eventId) {
            beginRemoveRows(QModelIndex(), i, i);
            m_visible.removeAt(i);
            endRemoveRows();
            changed = true;
        }
    }
    if (changed) {
        promoteFromQueue();
        emit countChanged();
        updateTimerState();
    }
}

void NotificationToastModel::onPolicyChanged()
{
    if (!m_service) return;
    const auto resolved = m_service->resolveCurrentProfile();
    if (resolved.profile != NotificationProfile::DoNotDisturb) {
        return;
    }

    // Under DND: suppress non-Critical queued & visible toasts; Critical stays untouched.
    for (int i = m_queue.size() - 1; i >= 0; --i) {
        if (m_queue[i].severity != NotificationSeverity::Critical) {
            m_queue.removeAt(i);
        }
    }

    bool removedAny = false;
    for (int i = m_visible.size() - 1; i >= 0; --i) {
        if (m_visible[i].severity != NotificationSeverity::Critical) {
            beginRemoveRows(QModelIndex(), i, i);
            m_visible.removeAt(i);
            endRemoveRows();
            removedAny = true;
        }
    }

    if (removedAny) {
        promoteFromQueue();
        emit countChanged();
        updateTimerState();
    }
}

void NotificationToastModel::promoteFromQueue()
{
    while (m_visible.size() < kMaxVisibleToasts && !m_queue.isEmpty()) {
        const NotificationToastItem next = m_queue.takeFirst();
        const int insertRow = next.persistent ? 0 : m_visible.size();
        beginInsertRows(QModelIndex(), insertRow, insertRow);
        m_visible.insert(insertRow, next);
        endInsertRows();
    }
}

void NotificationToastModel::updateTimerState()
{
    bool needTimer = false;
    for (const auto &item : m_visible) {
        if (!item.persistent) {
            needTimer = true;
            break;
        }
    }
    if (needTimer && !m_tickTimer.isActive()) {
        m_tickTimer.start();
    } else if (!needTimer && m_tickTimer.isActive()) {
        m_tickTimer.stop();
    }
}

} // namespace zethropol::devicecenter
