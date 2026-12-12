#pragma once

#include "notifications/NotificationTypes.h"

#include <QDateTime>
#include <QHash>
#include <QList>

namespace zethropol::devicecenter {

struct GroupingOutcome {
    bool grouped = false;
    bool rateLimited = false;
    NotificationGroupSummary summary;
};

class NotificationGrouper {
public:
    static constexpr qint64 kDefaultWindowSeconds = 300; // 5 minutes
    static constexpr qint64 kDefaultDebounceSeconds = 3; // presentation rate-limit

    explicit NotificationGrouper(qint64 windowSeconds = kDefaultWindowSeconds,
                                 qint64 debounceSeconds = kDefaultDebounceSeconds);

    void setWindowSeconds(qint64 seconds) noexcept { m_windowSeconds = seconds > 0 ? seconds : kDefaultWindowSeconds; }
    [[nodiscard]] qint64 windowSeconds() const noexcept { return m_windowSeconds; }

    void setDebounceSeconds(qint64 seconds) noexcept { m_debounceSeconds = seconds >= 0 ? seconds : 0; }
    [[nodiscard]] qint64 debounceSeconds() const noexcept { return m_debounceSeconds; }

    // Processes an event without ever dropping the underlying event.
    // Returns whether it merged into an active group and whether toast presentation
    // should be rate-limited/debounced.
    GroupingOutcome process(const NotificationEvent &event);

    [[nodiscard]] QList<NotificationGroupSummary> activeGroups() const;
    void clear();

private:
    struct GroupBucket {
        NotificationGroupSummary summary;
        QDateTime lastPresentedAt;
    };

    [[nodiscard]] static QString compositeKey(const NotificationEvent &event);

    qint64 m_windowSeconds = kDefaultWindowSeconds;
    qint64 m_debounceSeconds = kDefaultDebounceSeconds;
    QHash<QString, GroupBucket> m_buckets;
};

} // namespace zethropol::devicecenter
