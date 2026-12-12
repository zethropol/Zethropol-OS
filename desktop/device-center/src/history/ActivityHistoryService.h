#pragma once

#include "history/ActivityHistoryStore.h"
#include "history/ActivityHistoryTypes.h"

#include <QObject>
#include <QSet>
#include <functional>

namespace zethropol::devicecenter {

class ActivityHistoryService : public QObject {
    Q_OBJECT
public:
    static constexpr int kRetentionDays = 30;
    static constexpr int kMaxRecords = 3000;

    using ClockFn = std::function<QDateTime()>;

    explicit ActivityHistoryService(const QString &storageDir = QString(),
                                    QObject *parent = nullptr);

    void setClock(ClockFn clockFn);
    [[nodiscard]] QDateTime currentUtcTime() const;

    bool load();

    // Central recording entry point.
    // - Rejects Security module records (security events remain exclusively in security_events.json).
    // - Rejects duplicate eventId.
    // - Sanitizes summary and enforces 30d / 3000-record caps.
    bool recordActivity(ActivityRecord record, QString *errorOut = nullptr);

    // Clean module integration helper for future controlled module wiring.
    bool recordFromModule(const QString &module,
                          const QString &actionType,
                          const QString &deviceId,
                          ActivityOutcome outcome,
                          const QString &summary,
                          ActivityPrivacyClass privacyClass = ActivityPrivacyClass::Public,
                          const QVariantMap &metadata = {},
                          QString *errorOut = nullptr);

    [[nodiscard]] const QList<ActivityRecord> &allRecords() const noexcept { return m_records; }
    [[nodiscard]] QList<ActivityRecord> query(const ActivityQueryFilter &filter) const;

    // Clears ONLY activity_history.json; NEVER touches security_events.json.
    bool clearHistory(QString *errorOut = nullptr);
    bool prune();

    [[nodiscard]] ActivityExportResult exportJson(const ActivityQueryFilter &filter) const;
    [[nodiscard]] ActivityExportResult exportCsv(const ActivityQueryFilter &filter) const;

    [[nodiscard]] const ActivityHistoryStore &store() const noexcept { return m_store; }
    [[nodiscard]] QString lastStorageError() const { return m_lastStorageError; }

signals:
    void historyChanged();
    void storageError(const QString &message);

private:
    bool persist(QString *errorOut = nullptr);
    bool pruneInternal(const QDateTime &utcNow);
    void rebuildIndex();

    ActivityHistoryStore m_store;
    ClockFn m_clock;
    QList<ActivityRecord> m_records;
    QSet<QString> m_eventIds;
    QString m_lastStorageError;
};

} // namespace zethropol::devicecenter
