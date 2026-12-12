#pragma once

#include "notifications/NotificationGrouper.h"
#include "notifications/NotificationHistory.h"
#include "notifications/NotificationPolicy.h"
#include "notifications/NotificationStore.h"
#include "notifications/NotificationTypes.h"

#include <QObject>
#include <functional>

namespace zethropol::devicecenter {

struct NotificationPublishResult {
    NotificationEvent event;
    NotificationDecision decision;
    GroupingOutcome grouping;
};

class NotificationService : public QObject {
    Q_OBJECT
public:
    using ClockFn = std::function<QDateTime()>;

    explicit NotificationService(const QString &storageDir = QString(),
                                 QObject *parent = nullptr);

    void setClock(ClockFn clockFn);
    [[nodiscard]] QDateTime currentUtcTime() const;

    bool load();

    NotificationPublishResult publish(NotificationEvent event);
    NotificationPublishResult publishOrUpdateNormalByGroupingKey(NotificationEvent event);

    bool markRead(const QString &eventId);
    bool markUnread(const QString &eventId);
    int markAllNormalRead();
    bool dismissToast(const QString &eventId);
    bool removeNormalEvent(const QString &eventId);
    int removeNormalByGroupingKey(const QString &deviceId, const QString &groupingKey);

    void clearNormalHistory();
    void clearSecurityLog();
    bool pruneHistory();

    // Policy & scheduling
    void setManualProfile(NotificationProfile profile);
    void clearManualOverride();
    void setSoundEnabled(bool enabled);
    void setMaskSensitiveFilenamesInToast(bool mask);
    void setFilterConfig(const NotificationFilterConfig &filters);
    void setScheduledRules(const QList<ScheduledProfileRule> &rules);
    void addOrUpdateScheduledRule(const ScheduledProfileRule &rule);
    bool removeScheduledRule(const QString &ruleId);

    [[nodiscard]] NotificationProfileResolution resolveCurrentProfile() const;
    [[nodiscard]] const NotificationPolicy &policy() const noexcept { return m_policy; }
    [[nodiscard]] const NotificationHistory &history() const noexcept { return m_history; }
    [[nodiscard]] const NotificationGrouper &grouper() const noexcept { return m_grouper; }
    [[nodiscard]] NotificationGrouper &grouper() noexcept { return m_grouper; }
    [[nodiscard]] const NotificationStore &store() const noexcept { return m_store; }

    [[nodiscard]] int unreadCount() const { return m_history.unreadCount(); }
    [[nodiscard]] int unreadSecurityCount() const { return m_history.unreadSecurityCount(); }
    [[nodiscard]] int criticalUnreadCount() const { return m_history.criticalUnreadCount(); }

    [[nodiscard]] NotificationExportSummary previewExport(const NotificationExportFilter &filter,
                                                          const QString &format) const;
    [[nodiscard]] NotificationExportResult exportJson(const NotificationExportFilter &filter) const;
    [[nodiscard]] NotificationExportResult exportCsv(const NotificationExportFilter &filter) const;

    [[nodiscard]] QString lastStorageError() const { return m_lastStorageError; }

signals:
    void eventPublished(const zethropol::devicecenter::NotificationEvent &event,
                        const zethropol::devicecenter::NotificationDecision &decision,
                        const zethropol::devicecenter::GroupingOutcome &grouping);
    void eventRemoved(const QString &eventId);
    void historyChanged();
    void policyChanged();
    void storageError(const QString &message);

private:
    void persistNormal();
    void persistSecurity();
    void persistPolicy();

    NotificationStore m_store;
    NotificationPolicy m_policy;
    NotificationGrouper m_grouper;
    NotificationHistory m_history;
    ClockFn m_clock;
    QString m_lastStorageError;
};

} // namespace zethropol::devicecenter
