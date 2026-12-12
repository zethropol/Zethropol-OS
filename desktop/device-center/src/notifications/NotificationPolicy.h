#pragma once

#include "notifications/NotificationTypes.h"

#include <QDateTime>

namespace zethropol::devicecenter {

class NotificationPolicy {
public:
    NotificationPolicy() = default;

    void setState(const NotificationPolicyState &state);
    [[nodiscard]] const NotificationPolicyState &state() const noexcept { return m_state; }

    void setManualProfile(NotificationProfile profile);
    void clearManualOverride();
    [[nodiscard]] bool isManualOverride() const noexcept { return m_state.manualOverride; }

    void setSoundEnabled(bool enabled);
    [[nodiscard]] bool isSoundEnabled() const noexcept { return m_state.soundEnabled; }

    void setMaskSensitiveFilenamesInToast(bool mask);
    [[nodiscard]] bool maskSensitiveFilenamesInToast() const noexcept { return m_state.maskSensitiveFilenamesInToast; }

    void setFilterConfig(const NotificationFilterConfig &filters);
    [[nodiscard]] const NotificationFilterConfig &filterConfig() const noexcept { return m_state.filters; }

    void setScheduledRules(const QList<ScheduledProfileRule> &rules);
    void addOrUpdateScheduledRule(const ScheduledProfileRule &rule);
    bool removeScheduledRule(const QString &ruleId);
    [[nodiscard]] const QList<ScheduledProfileRule> &scheduledRules() const noexcept { return m_state.scheduledRules; }

    [[nodiscard]] NotificationProfileResolution resolveProfile(const QDateTime &utcNow) const;
    [[nodiscard]] NotificationDecision evaluate(const NotificationEvent &event,
                                                const QDateTime &utcNow) const;

    [[nodiscard]] static bool ruleMatchesUtcTime(const ScheduledProfileRule &rule,
                                                 const QDateTime &utcNow);
    [[nodiscard]] static int profileRestrictiveness(NotificationProfile profile) noexcept;

private:
    NotificationPolicyState m_state;
};

} // namespace zethropol::devicecenter
