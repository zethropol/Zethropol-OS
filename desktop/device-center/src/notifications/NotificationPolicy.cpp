#include "notifications/NotificationPolicy.h"

#include <QTimeZone>

namespace zethropol::devicecenter {

void NotificationPolicy::setState(const NotificationPolicyState &state)
{
    m_state = state;
}

void NotificationPolicy::setManualProfile(NotificationProfile profile)
{
    m_state.profile = profile;
    m_state.manualOverride = true;
}

void NotificationPolicy::clearManualOverride()
{
    m_state.manualOverride = false;
}

void NotificationPolicy::setSoundEnabled(bool enabled)
{
    m_state.soundEnabled = enabled;
}

void NotificationPolicy::setMaskSensitiveFilenamesInToast(bool mask)
{
    m_state.maskSensitiveFilenamesInToast = mask;
}

void NotificationPolicy::setFilterConfig(const NotificationFilterConfig &filters)
{
    m_state.filters = filters;
}

void NotificationPolicy::setScheduledRules(const QList<ScheduledProfileRule> &rules)
{
    m_state.scheduledRules = rules;
}

void NotificationPolicy::addOrUpdateScheduledRule(const ScheduledProfileRule &rule)
{
    for (int i = 0; i < m_state.scheduledRules.size(); ++i) {
        if (m_state.scheduledRules[i].ruleId == rule.ruleId) {
            m_state.scheduledRules[i] = rule;
            return;
        }
    }
    m_state.scheduledRules.append(rule);
}

bool NotificationPolicy::removeScheduledRule(const QString &ruleId)
{
    for (int i = 0; i < m_state.scheduledRules.size(); ++i) {
        if (m_state.scheduledRules[i].ruleId == ruleId) {
            m_state.scheduledRules.removeAt(i);
            return true;
        }
    }
    return false;
}

int NotificationPolicy::profileRestrictiveness(NotificationProfile profile) noexcept
{
    switch (profile) {
    case NotificationProfile::Normal: return 0;
    case NotificationProfile::Silent: return 1;
    case NotificationProfile::DoNotDisturb: return 2;
    }
    return 0;
}

bool NotificationPolicy::ruleMatchesUtcTime(const ScheduledProfileRule &rule,
                                            const QDateTime &utcNow)
{
    if (!rule.enabled || !rule.startTime.isValid() || !rule.endTime.isValid() || rule.daysOfWeek.isEmpty()) {
        return false;
    }
    const QDateTime utc = utcNow.isValid() ? utcNow.toUTC() : QDateTime::currentDateTimeUtc();
    const QTimeZone tz = rule.timeZoneId.isEmpty()
        ? QTimeZone::systemTimeZone()
        : QTimeZone(rule.timeZoneId);
    const QDateTime local = tz.isValid() ? utc.toTimeZone(tz) : utc.toLocalTime();

    const QTime t = local.time();
    const int today = local.date().dayOfWeek();

    if (rule.startTime == rule.endTime) {
        // 24-hour rule on matching days
        return rule.daysOfWeek.contains(today);
    }

    if (rule.startTime < rule.endTime) {
        // Same-day window: [startTime, endTime)
        return rule.daysOfWeek.contains(today) && t >= rule.startTime && t < rule.endTime;
    }

    // Overnight window crossing midnight:
    // Matches today from [startTime, 24:00) if today is in daysOfWeek,
    // OR matches [00:00, endTime) if yesterday was in daysOfWeek.
    if (t >= rule.startTime) {
        return rule.daysOfWeek.contains(today);
    }
    if (t < rule.endTime) {
        const int yesterday = local.date().addDays(-1).dayOfWeek();
        return rule.daysOfWeek.contains(yesterday);
    }
    return false;
}

NotificationProfileResolution NotificationPolicy::resolveProfile(const QDateTime &utcNow) const
{
    NotificationProfileResolution res;
    if (m_state.manualOverride) {
        res.profile = m_state.profile;
        res.source = NotificationProfileSource::ManualOverride;
        return res;
    }

    bool matched = false;
    for (const auto &rule : m_state.scheduledRules) {
        if (!ruleMatchesUtcTime(rule, utcNow)) {
            continue;
        }
        if (!matched || profileRestrictiveness(rule.profile) > profileRestrictiveness(res.profile)) {
            matched = true;
            res.profile = rule.profile;
            res.source = NotificationProfileSource::ScheduledRule;
            res.activeRuleId = rule.ruleId;
            res.activeRuleName = rule.name;
        }
    }

    if (!matched) {
        res.profile = NotificationProfile::Normal;
        res.source = NotificationProfileSource::Default;
    }
    return res;
}

NotificationDecision NotificationPolicy::evaluate(const NotificationEvent &event,
                                                  const QDateTime &utcNow) const
{
    NotificationDecision decision;
    const NotificationProfileResolution resolved = resolveProfile(utcNow);
    decision.effectiveProfile = resolved.profile;
    decision.profileSource = resolved.source;
    decision.activeRuleId = resolved.activeRuleId;
    decision.updateUnreadCount = true;

    // Build safe toast title/body according to privacyClass
    decision.toastTitle = event.title;
    if (event.privacyClass == NotificationPrivacyClass::SensitiveFilename
        && m_state.maskSensitiveFilenamesInToast) {
        decision.toastBody = event.toastSummary.isEmpty()
            ? redactSensitiveFilenameText(event.title, event.deviceId)
            : event.toastSummary;
    } else if (event.privacyClass == NotificationPrivacyClass::SecuritySensitive) {
        decision.toastTitle = sanitizeSecuritySensitiveText(event.title);
        decision.toastBody = sanitizeSecuritySensitiveText(
            event.toastSummary.isEmpty() ? event.description : event.toastSummary);
    } else {
        decision.toastBody = event.toastSummary.isEmpty() ? event.description : event.toastSummary;
    }

    const bool isCritical = (event.severity == NotificationSeverity::Critical);

    // Filter checks (Critical events are never suppressed by user filters)
    if (!isCritical) {
        if (!event.deviceId.isEmpty() && m_state.filters.mutedDeviceIds.contains(event.deviceId)) {
            decision.suppressedByFilter = true;
            decision.showToast = false;
            decision.playSound = false;
            return decision;
        }
        if (m_state.filters.disabledCategories.contains(event.category)) {
            decision.suppressedByFilter = true;
            decision.showToast = false;
            decision.playSound = false;
            return decision;
        }
        if (static_cast<int>(event.severity) < static_cast<int>(m_state.filters.minimumSeverity)) {
            decision.suppressedByFilter = true;
            decision.showToast = false;
            decision.playSound = false;
            return decision;
        }
    }

    // Profile evaluation
    switch (resolved.profile) {
    case NotificationProfile::Normal:
        decision.showToast = true;
        decision.playSound = m_state.soundEnabled;
        break;
    case NotificationProfile::Silent:
        decision.showToast = true;
        decision.playSound = false;
        break;
    case NotificationProfile::DoNotDisturb:
        if (isCritical) {
            decision.showToast = true;
            decision.playSound = m_state.soundEnabled;
        } else {
            decision.suppressedByProfile = true;
            decision.showToast = false;
            decision.playSound = false;
        }
        break;
    }

    return decision;
}

} // namespace zethropol::devicecenter
