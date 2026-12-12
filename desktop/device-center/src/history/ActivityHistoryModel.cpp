#include "history/ActivityHistoryModel.h"

namespace zethropol::devicecenter {

ActivityHistoryModel::ActivityHistoryModel(ActivityHistoryService *service, QObject *parent)
    : QAbstractListModel(parent)
    , m_service(service)
{
    if (m_service) {
        connect(m_service, &ActivityHistoryService::historyChanged,
                this, &ActivityHistoryModel::rebuild);
        rebuild();
    }
}

int ActivityHistoryModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    return m_rows.size();
}

QVariant ActivityHistoryModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) {
        return {};
    }
    const ActivityRecord &r = m_rows.at(index.row());
    switch (role) {
    case EventIdRole: return r.eventId;
    case TimestampRole: return r.timestampUtc;
    case DateGroupRole: return r.timestampUtc.toLocalTime().toString(QStringLiteral("yyyy-MM-dd"));
    case TimeLabelRole: return r.timestampUtc.toLocalTime().toString(QStringLiteral("HH:mm:ss"));
    case DeviceIdRole: return r.deviceId;
    case ModuleRole: return r.module;
    case ActionTypeRole: return r.actionType;
    case OutcomeRole: return static_cast<int>(r.outcome);
    case OutcomeLabelRole:
        switch (r.outcome) {
        case ActivityOutcome::Success: return QStringLiteral("Başarılı");
        case ActivityOutcome::Failed: return QStringLiteral("Başarısız");
        case ActivityOutcome::Cancelled: return QStringLiteral("İptal Edildi");
        case ActivityOutcome::Pending: return QStringLiteral("Beklemede");
        }
        return QStringLiteral("Başarılı");
    case SummaryRole: return r.summary;
    case PrivacyClassRole: return static_cast<int>(r.privacyClass);
    case PrivacyLabelRole: return activityPrivacyClassToString(r.privacyClass);
    default: return {};
    }
}

QHash<int, QByteArray> ActivityHistoryModel::roleNames() const
{
    return {
        {EventIdRole, "eventId"},
        {TimestampRole, "timestamp"},
        {DateGroupRole, "dateGroup"},
        {TimeLabelRole, "timeLabel"},
        {DeviceIdRole, "deviceId"},
        {ModuleRole, "module"},
        {ActionTypeRole, "actionType"},
        {OutcomeRole, "outcome"},
        {OutcomeLabelRole, "outcomeLabel"},
        {SummaryRole, "summary"},
        {PrivacyClassRole, "privacyClass"},
        {PrivacyLabelRole, "privacyLabel"},
    };
}

void ActivityHistoryModel::setDeviceFilter(const QString &deviceId)
{
    if (m_deviceFilter == deviceId) return;
    m_deviceFilter = deviceId;
    emit filterChanged();
    rebuild();
}

void ActivityHistoryModel::setModuleFilter(const QString &module)
{
    if (m_moduleFilter == module) return;
    m_moduleFilter = module;
    emit filterChanged();
    rebuild();
}

void ActivityHistoryModel::setOutcomeFilter(int outcome)
{
    if (m_outcomeFilter == outcome) return;
    m_outcomeFilter = outcome;
    emit filterChanged();
    rebuild();
}

void ActivityHistoryModel::setDaysRangeFilter(int days)
{
    if (m_daysRangeFilter == days) return;
    m_daysRangeFilter = days;
    emit filterChanged();
    rebuild();
}

void ActivityHistoryModel::clearFilters()
{
    if (!hasActiveFilters()) return;
    m_deviceFilter.clear();
    m_moduleFilter.clear();
    m_outcomeFilter = -1;
    m_daysRangeFilter = 0;
    emit filterChanged();
    rebuild();
}

bool ActivityHistoryModel::hasActiveFilters() const
{
    return !m_deviceFilter.isEmpty()
        || !m_moduleFilter.isEmpty()
        || m_outcomeFilter >= 0
        || m_daysRangeFilter > 0;
}

ActivityQueryFilter ActivityHistoryModel::currentFilter() const
{
    ActivityQueryFilter f;
    f.deviceId = m_deviceFilter.trimmed();
    f.module = m_moduleFilter.trimmed();
    if (m_outcomeFilter >= 0 && m_outcomeFilter <= static_cast<int>(ActivityOutcome::Pending)) {
        f.filterByOutcome = true;
        f.outcome = static_cast<ActivityOutcome>(m_outcomeFilter);
    }
    if (m_daysRangeFilter > 0 && m_service) {
        f.fromUtc = m_service->currentUtcTime().addDays(-m_daysRangeFilter);
    }
    return f;
}

void ActivityHistoryModel::rebuild()
{
    beginResetModel();
    m_rows = m_service ? m_service->query(currentFilter()) : QList<ActivityRecord>{};
    endResetModel();
    emit countChanged();
}

} // namespace zethropol::devicecenter
