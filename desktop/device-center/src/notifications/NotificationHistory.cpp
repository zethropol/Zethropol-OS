#include "notifications/NotificationHistory.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>

namespace zethropol::devicecenter {

namespace {

QString csvEscape(const QString &value)
{
    QString out = value;
    out.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    if (out.contains(QLatin1Char(',')) || out.contains(QLatin1Char('"'))
        || out.contains(QLatin1Char('\n')) || out.contains(QLatin1Char('\r'))) {
        return QStringLiteral("\"%1\"").arg(out);
    }
    return out;
}

QString exportDescriptionFor(const NotificationEvent &e, bool maskSensitive)
{
    if (e.privacyClass == NotificationPrivacyClass::SecuritySensitive) {
        return sanitizeSecuritySensitiveText(e.description);
    }
    if (maskSensitive && e.privacyClass == NotificationPrivacyClass::SensitiveFilename) {
        return e.toastSummary.isEmpty()
            ? redactSensitiveFilenameText(e.title, e.deviceId)
            : e.toastSummary;
    }
    return e.description;
}

} // namespace

void NotificationHistory::setNormalEvents(const QList<NotificationEvent> &events)
{
    m_normalEvents = events;
}

void NotificationHistory::setSecurityEvents(const QList<NotificationEvent> &events)
{
    m_securityEvents = events;
}

void NotificationHistory::append(const NotificationEvent &event)
{
    if (event.isSecurityEvent()) {
        m_securityEvents.append(event);
    } else {
        m_normalEvents.append(event);
    }
}

QList<NotificationEvent> NotificationHistory::allEvents() const
{
    QList<NotificationEvent> combined;
    combined.reserve(m_normalEvents.size() + m_securityEvents.size());
    combined.append(m_normalEvents);
    combined.append(m_securityEvents);
    std::stable_sort(combined.begin(), combined.end(),
                     [](const NotificationEvent &a, const NotificationEvent &b) {
                         return a.timestamp > b.timestamp;
                     });
    return combined;
}

const NotificationEvent *NotificationHistory::findById(const QString &eventId) const
{
    for (const auto &e : m_normalEvents) {
        if (e.eventId == eventId) {
            return &e;
        }
    }
    for (const auto &e : m_securityEvents) {
        if (e.eventId == eventId) {
            return &e;
        }
    }
    return nullptr;
}

bool NotificationHistory::markRead(const QString &eventId)
{
    for (auto &e : m_normalEvents) {
        if (e.eventId == eventId) {
            if (e.readState == NotificationReadState::Read) {
                return false;
            }
            e.readState = NotificationReadState::Read;
            return true;
        }
    }
    for (auto &e : m_securityEvents) {
        if (e.eventId == eventId) {
            if (e.readState == NotificationReadState::Read) {
                return false;
            }
            // Reading a security event marks readState only; never approves any security action.
            e.readState = NotificationReadState::Read;
            return true;
        }
    }
    return false;
}

bool NotificationHistory::markUnread(const QString &eventId)
{
    for (auto &e : m_normalEvents) {
        if (e.eventId == eventId) {
            if (e.readState == NotificationReadState::Unread) return false;
            e.readState = NotificationReadState::Unread;
            return true;
        }
    }
    for (auto &e : m_securityEvents) {
        if (e.eventId == eventId) {
            if (e.readState == NotificationReadState::Unread) return false;
            e.readState = NotificationReadState::Unread;
            return true;
        }
    }
    return false;
}

int NotificationHistory::markAllNormalRead()
{
    int changed = 0;
    for (auto &e : m_normalEvents) {
        if (e.readState == NotificationReadState::Unread) {
            e.readState = NotificationReadState::Read;
            ++changed;
        }
    }
    return changed;
}

bool NotificationHistory::dismissToast(const QString &eventId)
{
    // Toast dismissal is strictly independent of readState and never deletes the event.
    for (auto &e : m_normalEvents) {
        if (e.eventId == eventId) {
            if (e.toastDismissed) {
                return false;
            }
            e.toastDismissed = true;
            return true;
        }
    }
    for (auto &e : m_securityEvents) {
        if (e.eventId == eventId) {
            if (e.toastDismissed) {
                return false;
            }
            e.toastDismissed = true;
            return true;
        }
    }
    return false;
}

bool NotificationHistory::removeNormalEvent(const QString &eventId)
{
    for (int i = 0; i < m_normalEvents.size(); ++i) {
        if (m_normalEvents[i].eventId == eventId) {
            m_normalEvents.removeAt(i);
            return true;
        }
    }
    return false;
}

bool NotificationHistory::upsertNormalByGroupingKey(NotificationEvent &event, bool *changedOut)
{
    if (changedOut) *changedOut = true;
    if (event.isSecurityEvent() || event.deviceId.isEmpty() || event.groupingKey.isEmpty()) {
        append(event);
        return false; // inserted
    }
    for (auto &existing : m_normalEvents) {
        if (existing.deviceId == event.deviceId && existing.groupingKey == event.groupingKey) {
            const bool sameContent = (existing.title == event.title
                                      && existing.description == event.description
                                      && existing.toastSummary == event.toastSummary
                                      && existing.privacyClass == event.privacyClass);
            event.eventId = existing.eventId;
            if (sameContent) {
                if (changedOut) *changedOut = false;
                return true; // matched existing, unchanged
            }
            existing.title = event.title;
            existing.description = event.description;
            existing.toastSummary = event.toastSummary;
            existing.privacyClass = event.privacyClass;
            existing.timestamp = event.timestamp;
            existing.readState = NotificationReadState::Unread;
            existing.toastDismissed = false;
            return true; // updated in place
        }
    }
    append(event);
    return false; // inserted
}

QStringList NotificationHistory::removeNormalByDeviceAndGroupingKey(const QString &deviceId,
                                                                   const QString &groupingKey)
{
    QStringList removedIds;
    if (deviceId.isEmpty() || groupingKey.isEmpty()) {
        return removedIds;
    }
    for (int i = m_normalEvents.size() - 1; i >= 0; --i) {
        if (m_normalEvents[i].deviceId == deviceId
            && m_normalEvents[i].groupingKey == groupingKey) {
            removedIds.append(m_normalEvents[i].eventId);
            m_normalEvents.removeAt(i);
        }
    }
    return removedIds;
}

void NotificationHistory::clearNormalHistory()
{
    m_normalEvents.clear();
}

void NotificationHistory::clearSecurityLog()
{
    m_securityEvents.clear();
}

bool NotificationHistory::pruneStore(QList<NotificationEvent> &list, int retentionDays,
                                     int maxRecords, const QDateTime &utcNow)
{
    const QDateTime now = utcNow.isValid() ? utcNow.toUTC() : QDateTime::currentDateTimeUtc();
    const QDateTime cutoff = now.addDays(-retentionDays);

    bool changed = false;
    QList<NotificationEvent> kept;
    kept.reserve(list.size());
    for (const auto &e : list) {
        if (e.timestamp.isValid() && e.timestamp.toUTC() < cutoff) {
            changed = true;
            continue;
        }
        kept.append(e);
    }

    if (kept.size() > maxRecords) {
        // Keep the newest maxRecords entries
        std::stable_sort(kept.begin(), kept.end(),
                         [](const NotificationEvent &a, const NotificationEvent &b) {
                             return a.timestamp < b.timestamp;
                         });
        const int toDrop = kept.size() - maxRecords;
        kept.erase(kept.begin(), kept.begin() + toDrop);
        changed = true;
    }

    if (changed) {
        list = std::move(kept);
    }
    return changed;
}

bool NotificationHistory::prune(const QDateTime &utcNow)
{
    const bool normalChanged = pruneStore(m_normalEvents, kNormalRetentionDays, kNormalMaxRecords, utcNow);
    const bool secChanged = pruneStore(m_securityEvents, kSecurityRetentionDays, kSecurityMaxRecords, utcNow);
    return normalChanged || secChanged;
}

int NotificationHistory::unreadCount() const
{
    int count = 0;
    for (const auto &e : m_normalEvents) {
        if (e.readState == NotificationReadState::Unread) {
            ++count;
        }
    }
    for (const auto &e : m_securityEvents) {
        if (e.readState == NotificationReadState::Unread) {
            ++count;
        }
    }
    return count;
}

int NotificationHistory::unreadSecurityCount() const
{
    int count = 0;
    for (const auto &e : m_securityEvents) {
        if (e.readState == NotificationReadState::Unread) {
            ++count;
        }
    }
    return count;
}

int NotificationHistory::criticalUnreadCount() const
{
    int count = 0;
    for (const auto &e : m_normalEvents) {
        if (e.readState == NotificationReadState::Unread && e.severity == NotificationSeverity::Critical) {
            ++count;
        }
    }
    for (const auto &e : m_securityEvents) {
        if (e.readState == NotificationReadState::Unread && e.severity == NotificationSeverity::Critical) {
            ++count;
        }
    }
    return count;
}

QList<NotificationEvent> NotificationHistory::selectForExport(const NotificationExportFilter &filter) const
{
    QList<NotificationEvent> pool;
    if (filter.securityOnly) {
        pool = m_securityEvents;
    } else {
        pool = m_normalEvents;
        if (filter.includeSecurityEvents) {
            pool.append(m_securityEvents);
        }
    }

    QList<NotificationEvent> selected;
    selected.reserve(pool.size());
    for (const auto &e : pool) {
        if (!filter.deviceId.isEmpty() && e.deviceId != filter.deviceId) {
            continue;
        }
        if (filter.filterByCategory && e.category != filter.category) {
            continue;
        }
        if (filter.filterBySeverity
            && static_cast<int>(e.severity) < static_cast<int>(filter.minimumSeverity)) {
            continue;
        }
        if (filter.unreadOnly && e.readState != NotificationReadState::Unread) {
            continue;
        }
        selected.append(e);
    }

    std::stable_sort(selected.begin(), selected.end(),
                     [](const NotificationEvent &a, const NotificationEvent &b) {
                         return a.timestamp > b.timestamp;
                     });
    return selected;
}

NotificationExportSummary NotificationHistory::previewExport(const NotificationExportFilter &filter,
                                                             const QString &format) const
{
    const QList<NotificationEvent> rows = selectForExport(filter);
    NotificationExportSummary summary;
    summary.recordCount = rows.size();
    summary.sensitiveFieldsMasked = filter.maskSensitiveFields;
    summary.format = format;
    for (const auto &e : rows) {
        if (e.isSecurityEvent()) {
            summary.includesSecurityEvents = true;
        }
        if (e.privacyClass != NotificationPrivacyClass::Public) {
            summary.hasSensitiveData = true;
        }
    }
    return summary;
}

NotificationExportResult NotificationHistory::exportJson(const NotificationExportFilter &filter) const
{
    NotificationExportResult result;
    const QList<NotificationEvent> rows = selectForExport(filter);
    result.summary = previewExport(filter, QStringLiteral("json"));

    QJsonArray arr;
    for (const auto &e : rows) {
        QJsonObject obj;
        obj.insert(QStringLiteral("eventId"), e.eventId);
        obj.insert(QStringLiteral("sourceModule"), e.sourceModule);
        obj.insert(QStringLiteral("deviceId"), e.deviceId);
        obj.insert(QStringLiteral("category"), notificationCategoryToString(e.category));
        obj.insert(QStringLiteral("severity"), notificationSeverityToString(e.severity));
        obj.insert(QStringLiteral("timestamp"), e.timestamp.toUTC().toString(Qt::ISODateWithMs));
        obj.insert(QStringLiteral("title"), e.title);
        obj.insert(QStringLiteral("description"), exportDescriptionFor(e, filter.maskSensitiveFields));
        obj.insert(QStringLiteral("readState"), notificationReadStateToString(e.readState));
        obj.insert(QStringLiteral("privacyClass"), notificationPrivacyClassToString(e.privacyClass));
        arr.append(obj);
    }

    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), 1);
    root.insert(QStringLiteral("recordCount"), rows.size());
    root.insert(QStringLiteral("includesSecurityEvents"), result.summary.includesSecurityEvents);
    root.insert(QStringLiteral("sensitiveFieldsMasked"), result.summary.sensitiveFieldsMasked);
    root.insert(QStringLiteral("events"), arr);

    result.ok = true;
    result.content = QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return result;
}

NotificationExportResult NotificationHistory::exportCsv(const NotificationExportFilter &filter) const
{
    NotificationExportResult result;
    const QList<NotificationEvent> rows = selectForExport(filter);
    result.summary = previewExport(filter, QStringLiteral("csv"));

    QStringList lines;
    lines.append(QStringLiteral("eventId,timestamp,sourceModule,deviceId,category,severity,readState,privacyClass,title,description"));
    for (const auto &e : rows) {
        const QStringList cols = {
            csvEscape(e.eventId),
            csvEscape(e.timestamp.toUTC().toString(Qt::ISODateWithMs)),
            csvEscape(e.sourceModule),
            csvEscape(e.deviceId),
            csvEscape(notificationCategoryToString(e.category)),
            csvEscape(notificationSeverityToString(e.severity)),
            csvEscape(notificationReadStateToString(e.readState)),
            csvEscape(notificationPrivacyClassToString(e.privacyClass)),
            csvEscape(e.title),
            csvEscape(exportDescriptionFor(e, filter.maskSensitiveFields)),
        };
        lines.append(cols.join(QLatin1Char(',')));
    }

    result.ok = true;
    result.content = lines.join(QLatin1Char('\n'));
    return result;
}

} // namespace zethropol::devicecenter
