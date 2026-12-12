#pragma once

#include "notifications/NotificationTypes.h"

#include <QDateTime>
#include <QList>

namespace zethropol::devicecenter {

class NotificationHistory {
public:
    static constexpr int kNormalRetentionDays = 30;
    static constexpr int kSecurityRetentionDays = 90;
    static constexpr int kNormalMaxRecords = 2000;
    static constexpr int kSecurityMaxRecords = 5000;

    NotificationHistory() = default;

    void setNormalEvents(const QList<NotificationEvent> &events);
    void setSecurityEvents(const QList<NotificationEvent> &events);

    void append(const NotificationEvent &event);

    [[nodiscard]] const QList<NotificationEvent> &normalEvents() const noexcept { return m_normalEvents; }
    [[nodiscard]] const QList<NotificationEvent> &securityEvents() const noexcept { return m_securityEvents; }
    [[nodiscard]] QList<NotificationEvent> allEvents() const;

    [[nodiscard]] const NotificationEvent *findById(const QString &eventId) const;

    bool markRead(const QString &eventId);
    bool markUnread(const QString &eventId);
    int markAllNormalRead();
    bool dismissToast(const QString &eventId);
    bool removeNormalEvent(const QString &eventId);
    bool upsertNormalByGroupingKey(NotificationEvent &event, bool *changedOut = nullptr);
    QStringList removeNormalByDeviceAndGroupingKey(const QString &deviceId, const QString &groupingKey);

    // Clears ONLY normal history. NEVER touches security log.
    void clearNormalHistory();

    // Explicit security log clear (separate from normal clear).
    void clearSecurityLog();

    // Prunes expired records and enforces per-store record caps independently.
    bool prune(const QDateTime &utcNow);

    [[nodiscard]] int unreadCount() const;
    [[nodiscard]] int unreadSecurityCount() const;
    [[nodiscard]] int criticalUnreadCount() const;

    [[nodiscard]] NotificationExportSummary previewExport(const NotificationExportFilter &filter,
                                                          const QString &format) const;
    [[nodiscard]] NotificationExportResult exportJson(const NotificationExportFilter &filter) const;
    [[nodiscard]] NotificationExportResult exportCsv(const NotificationExportFilter &filter) const;

private:
    [[nodiscard]] QList<NotificationEvent> selectForExport(const NotificationExportFilter &filter) const;
    static bool pruneStore(QList<NotificationEvent> &list, int retentionDays, int maxRecords, const QDateTime &utcNow);

    QList<NotificationEvent> m_normalEvents;
    QList<NotificationEvent> m_securityEvents;
};

} // namespace zethropol::devicecenter
