#include "notifications/NotificationGrouper.h"

namespace zethropol::devicecenter {

NotificationGrouper::NotificationGrouper(qint64 windowSeconds, qint64 debounceSeconds)
    : m_windowSeconds(windowSeconds > 0 ? windowSeconds : kDefaultWindowSeconds)
    , m_debounceSeconds(debounceSeconds >= 0 ? debounceSeconds : 0)
{
}

QString NotificationGrouper::compositeKey(const NotificationEvent &event)
{
    // Isolate by deviceId so different devices can never merge into the same group.
    const QString dev = event.deviceId.trimmed().isEmpty()
        ? QStringLiteral("__system__")
        : event.deviceId.trimmed();
    return QStringLiteral("%1|%2|%3")
        .arg(dev, notificationCategoryToString(event.category), event.groupingKey.trimmed());
}

GroupingOutcome NotificationGrouper::process(const NotificationEvent &event)
{
    GroupingOutcome outcome;
    const QDateTime ts = event.timestamp.isValid() ? event.timestamp.toUTC() : QDateTime::currentDateTimeUtc();

    // Critical security events are NEVER grouped and NEVER rate-limited.
    if (event.isCriticalSecurity() || event.groupingKey.trimmed().isEmpty()) {
        NotificationGroupSummary single;
        single.groupId = event.eventId;
        single.deviceId = event.deviceId;
        single.groupingKey = event.groupingKey;
        single.category = event.category;
        single.highestSeverity = event.severity;
        single.count = 1;
        single.firstTimestamp = ts;
        single.latestTimestamp = ts;
        single.latestEventId = event.eventId;
        single.eventIds = {event.eventId};
        single.title = event.title;
        single.summaryBody = event.toastSummary.isEmpty() ? event.description : event.toastSummary;
        outcome.grouped = false;
        outcome.rateLimited = false;
        outcome.summary = single;
        return outcome;
    }

    const QString key = compositeKey(event);
    auto it = m_buckets.find(key);
    if (it != m_buckets.end()) {
        const qint64 elapsed = it->summary.latestTimestamp.secsTo(ts);
        if (elapsed >= 0 && elapsed <= m_windowSeconds) {
            it->summary.count += 1;
            it->summary.latestTimestamp = ts;
            it->summary.latestEventId = event.eventId;
            it->summary.eventIds.append(event.eventId);
            if (static_cast<int>(event.severity) > static_cast<int>(it->summary.highestSeverity)) {
                it->summary.highestSeverity = event.severity;
            }
            it->summary.title = QStringLiteral("%1 (%2)").arg(event.title).arg(it->summary.count);
            it->summary.summaryBody = event.toastSummary.isEmpty() ? event.description : event.toastSummary;

            const qint64 sincePresented = it->lastPresentedAt.secsTo(ts);
            if (m_debounceSeconds > 0 && sincePresented >= 0 && sincePresented < m_debounceSeconds
                && event.severity != NotificationSeverity::Critical) {
                outcome.rateLimited = true;
            } else {
                it->lastPresentedAt = ts;
                outcome.rateLimited = false;
            }

            outcome.grouped = true;
            outcome.summary = it->summary;
            return outcome;
        }
    }

    GroupBucket bucket;
    bucket.summary.groupId = QStringLiteral("%1@%2").arg(key, QString::number(ts.toMSecsSinceEpoch()));
    bucket.summary.deviceId = event.deviceId;
    bucket.summary.groupingKey = event.groupingKey;
    bucket.summary.category = event.category;
    bucket.summary.highestSeverity = event.severity;
    bucket.summary.count = 1;
    bucket.summary.firstTimestamp = ts;
    bucket.summary.latestTimestamp = ts;
    bucket.summary.latestEventId = event.eventId;
    bucket.summary.eventIds = {event.eventId};
    bucket.summary.title = event.title;
    bucket.summary.summaryBody = event.toastSummary.isEmpty() ? event.description : event.toastSummary;
    bucket.lastPresentedAt = ts;

    m_buckets.insert(key, bucket);

    outcome.grouped = false;
    outcome.rateLimited = false;
    outcome.summary = bucket.summary;
    return outcome;
}

QList<NotificationGroupSummary> NotificationGrouper::activeGroups() const
{
    QList<NotificationGroupSummary> out;
    out.reserve(m_buckets.size());
    for (auto it = m_buckets.cbegin(); it != m_buckets.cend(); ++it) {
        out.append(it->summary);
    }
    return out;
}

void NotificationGrouper::clear()
{
    m_buckets.clear();
}

} // namespace zethropol::devicecenter
