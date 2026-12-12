#include "history/ActivityHistoryService.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>

namespace zethropol::devicecenter {

namespace {

QString csvEscapeActivity(const QString &value)
{
    QString out = value;
    out.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    if (out.contains(QLatin1Char(',')) || out.contains(QLatin1Char('"'))
        || out.contains(QLatin1Char('\n')) || out.contains(QLatin1Char('\r'))) {
        return QStringLiteral("\"%1\"").arg(out);
    }
    return out;
}

} // namespace

ActivityHistoryService::ActivityHistoryService(const QString &storageDir, QObject *parent)
    : QObject(parent)
    , m_store(storageDir)
    , m_clock([]() { return QDateTime::currentDateTimeUtc(); })
{
}

void ActivityHistoryService::setClock(ClockFn clockFn)
{
    m_clock = clockFn ? std::move(clockFn) : []() { return QDateTime::currentDateTimeUtc(); };
}

QDateTime ActivityHistoryService::currentUtcTime() const
{
    return m_clock ? m_clock().toUTC() : QDateTime::currentDateTimeUtc();
}

void ActivityHistoryService::rebuildIndex()
{
    m_eventIds.clear();
    m_eventIds.reserve(m_records.size());
    for (const auto &r : m_records) {
        m_eventIds.insert(r.eventId);
    }
}

bool ActivityHistoryService::load()
{
    m_lastStorageError.clear();
    QList<ActivityRecord> loaded;
    const auto res = m_store.load(loaded);
    if (!res.ok) {
        m_lastStorageError = res.errorMessage;
        emit storageError(res.errorMessage);
        return false;
    }

    m_records = std::move(loaded);
    if (pruneInternal(currentUtcTime())) {
        persist();
    } else {
        rebuildIndex();
    }
    emit historyChanged();
    return true;
}

bool ActivityHistoryService::recordActivity(ActivityRecord record, QString *errorOut)
{
    const QString mod = record.module.trimmed();
    if (mod.isEmpty() || record.actionType.trimmed().isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("Modül ve işlem türü zorunludur.");
        return false;
    }

    // Security events MUST stay exclusively in security_events.json (never copied here).
    if (mod.compare(QStringLiteral("Security"), Qt::CaseInsensitive) == 0
        || mod.compare(QStringLiteral("SecurityAuditService"), Qt::CaseInsensitive) == 0) {
        if (errorOut) *errorOut = QStringLiteral("Güvenlik olayları activity_history.json içine kopyalanamaz.");
        return false;
    }

    if (record.eventId.trimmed().isEmpty()) {
        record.eventId = generateActivityUuid();
    }
    if (m_eventIds.contains(record.eventId)) {
        if (errorOut) *errorOut = QStringLiteral("Yinelenen eventId reddedildi: %1").arg(record.eventId);
        return false;
    }

    const QDateTime now = currentUtcTime();
    if (!record.timestampUtc.isValid()) {
        record.timestampUtc = now;
    } else {
        record.timestampUtc = record.timestampUtc.toUTC();
    }

    // Privacy sanitization: never persist tokens, keys, passwords, or raw secrets.
    record.summary = sanitizeSecuritySensitiveText(record.summary);
    if (record.privacyClass == ActivityPrivacyClass::SensitiveFilename) {
        record.summary = redactSensitiveFilenameText(record.actionType, record.deviceId);
    }

    m_records.append(record);
    m_eventIds.insert(record.eventId);
    pruneInternal(now);

    const bool saved = persist(errorOut);
    emit historyChanged();
    return saved;
}

bool ActivityHistoryService::recordFromModule(const QString &module,
                                              const QString &actionType,
                                              const QString &deviceId,
                                              ActivityOutcome outcome,
                                              const QString &summary,
                                              ActivityPrivacyClass privacyClass,
                                              const QVariantMap &metadata,
                                              QString *errorOut)
{
    ActivityRecord rec;
    rec.module = module;
    rec.actionType = actionType;
    rec.deviceId = deviceId;
    rec.outcome = outcome;
    rec.summary = summary;
    rec.privacyClass = privacyClass;
    rec.metadata = metadata;
    return recordActivity(rec, errorOut);
}

QList<ActivityRecord> ActivityHistoryService::query(const ActivityQueryFilter &filter) const
{
    QList<ActivityRecord> out;
    out.reserve(m_records.size());
    for (const auto &r : m_records) {
        if (!filter.deviceId.isEmpty() && r.deviceId != filter.deviceId) continue;
        if (!filter.module.isEmpty() && r.module.compare(filter.module, Qt::CaseInsensitive) != 0) continue;
        if (filter.filterByOutcome && r.outcome != filter.outcome) continue;
        if (filter.fromUtc.isValid() && r.timestampUtc < filter.fromUtc.toUTC()) continue;
        if (filter.toUtc.isValid() && r.timestampUtc > filter.toUtc.toUTC()) continue;
        out.append(r);
    }
    std::stable_sort(out.begin(), out.end(), [](const ActivityRecord &a, const ActivityRecord &b) {
        return a.timestampUtc > b.timestampUtc;
    });
    return out;
}

bool ActivityHistoryService::clearHistory(QString *errorOut)
{
    m_records.clear();
    m_eventIds.clear();
    const bool saved = persist(errorOut);
    emit historyChanged();
    return saved;
}

bool ActivityHistoryService::prune()
{
    if (!pruneInternal(currentUtcTime())) {
        return false;
    }
    const bool saved = persist();
    emit historyChanged();
    return saved;
}

bool ActivityHistoryService::pruneInternal(const QDateTime &utcNow)
{
    const QDateTime now = utcNow.isValid() ? utcNow.toUTC() : QDateTime::currentDateTimeUtc();
    const QDateTime cutoff = now.addDays(-kRetentionDays);

    bool changed = false;
    QList<ActivityRecord> kept;
    kept.reserve(m_records.size());
    for (const auto &r : m_records) {
        if (r.timestampUtc.isValid() && r.timestampUtc.toUTC() < cutoff) {
            changed = true;
            continue;
        }
        kept.append(r);
    }

    if (kept.size() > kMaxRecords) {
        std::stable_sort(kept.begin(), kept.end(), [](const ActivityRecord &a, const ActivityRecord &b) {
            return a.timestampUtc < b.timestampUtc;
        });
        const int toDrop = kept.size() - kMaxRecords;
        kept.erase(kept.begin(), kept.begin() + toDrop);
        changed = true;
    }

    if (changed) {
        m_records = std::move(kept);
        rebuildIndex();
    }
    return changed;
}

bool ActivityHistoryService::persist(QString *errorOut)
{
    QString err;
    if (!m_store.save(m_records, &err)) {
        m_lastStorageError = err;
        if (errorOut) *errorOut = err;
        emit storageError(err);
        return false;
    }
    m_lastStorageError.clear();
    return true;
}

ActivityExportResult ActivityHistoryService::exportJson(const ActivityQueryFilter &filter) const
{
    ActivityExportResult res;
    res.format = QStringLiteral("json");
    const auto rows = query(filter);
    res.recordCount = rows.size();

    QJsonArray arr;
    for (const auto &r : rows) {
        QJsonObject obj;
        obj.insert(QStringLiteral("eventId"), r.eventId);
        obj.insert(QStringLiteral("timestampUtc"), r.timestampUtc.toUTC().toString(Qt::ISODateWithMs));
        obj.insert(QStringLiteral("deviceId"), r.deviceId);
        obj.insert(QStringLiteral("module"), r.module);
        obj.insert(QStringLiteral("actionType"), r.actionType);
        obj.insert(QStringLiteral("outcome"), activityOutcomeToString(r.outcome));
        obj.insert(QStringLiteral("summary"), r.summary);
        obj.insert(QStringLiteral("privacyClass"), activityPrivacyClassToString(r.privacyClass));
        arr.append(obj);
    }

    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), ActivityHistoryStore::kSchemaVersion);
    root.insert(QStringLiteral("recordCount"), rows.size());
    root.insert(QStringLiteral("records"), arr);
    res.content = QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
    res.ok = true;
    return res;
}

ActivityExportResult ActivityHistoryService::exportCsv(const ActivityQueryFilter &filter) const
{
    ActivityExportResult res;
    res.format = QStringLiteral("csv");
    const auto rows = query(filter);
    res.recordCount = rows.size();

    QStringList lines;
    lines.append(QStringLiteral("eventId,timestampUtc,deviceId,module,actionType,outcome,privacyClass,summary"));
    for (const auto &r : rows) {
        const QStringList cols = {
            csvEscapeActivity(r.eventId),
            csvEscapeActivity(r.timestampUtc.toUTC().toString(Qt::ISODateWithMs)),
            csvEscapeActivity(r.deviceId),
            csvEscapeActivity(r.module),
            csvEscapeActivity(r.actionType),
            csvEscapeActivity(activityOutcomeToString(r.outcome)),
            csvEscapeActivity(activityPrivacyClassToString(r.privacyClass)),
            csvEscapeActivity(r.summary),
        };
        lines.append(cols.join(QLatin1Char(',')));
    }
    res.content = lines.join(QLatin1Char('\n'));
    res.ok = true;
    return res;
}

} // namespace zethropol::devicecenter
