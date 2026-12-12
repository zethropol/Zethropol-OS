#include "notifications/NotificationService.h"

namespace zethropol::devicecenter {

NotificationService::NotificationService(const QString &storageDir, QObject *parent)
    : QObject(parent)
    , m_store(storageDir)
    , m_clock([]() { return QDateTime::currentDateTimeUtc(); })
{
}

void NotificationService::setClock(ClockFn clockFn)
{
    m_clock = clockFn ? std::move(clockFn) : []() { return QDateTime::currentDateTimeUtc(); };
}

QDateTime NotificationService::currentUtcTime() const
{
    return m_clock ? m_clock().toUTC() : QDateTime::currentDateTimeUtc();
}

bool NotificationService::load()
{
    bool allOk = true;
    m_lastStorageError.clear();

    QList<NotificationEvent> normalEvents;
    const auto normalRes = m_store.loadNormalEvents(normalEvents);
    if (!normalRes.ok) {
        allOk = false;
        m_lastStorageError = normalRes.errorMessage;
        emit storageError(normalRes.errorMessage);
    } else {
        m_history.setNormalEvents(normalEvents);
    }

    QList<NotificationEvent> securityEvents;
    const auto secRes = m_store.loadSecurityEvents(securityEvents);
    if (!secRes.ok) {
        allOk = false;
        m_lastStorageError = secRes.errorMessage;
        emit storageError(secRes.errorMessage);
    } else {
        m_history.setSecurityEvents(securityEvents);
    }

    NotificationPolicyState policyState;
    const auto polRes = m_store.loadPolicy(policyState);
    if (!polRes.ok) {
        allOk = false;
        m_lastStorageError = polRes.errorMessage;
        emit storageError(polRes.errorMessage);
    } else {
        m_policy.setState(policyState);
    }

    if (m_history.prune(currentUtcTime())) {
        if (normalRes.ok) {
            persistNormal();
        }
        if (secRes.ok) {
            persistSecurity();
        }
    }

    emit policyChanged();
    emit historyChanged();
    return allOk;
}

NotificationPublishResult NotificationService::publish(NotificationEvent event)
{
    const QDateTime now = currentUtcTime();

    if (event.eventId.trimmed().isEmpty()) {
        event.eventId = generateNotificationUuid();
    }
    if (!event.timestamp.isValid()) {
        event.timestamp = now;
    } else {
        event.timestamp = event.timestamp.toUTC();
    }

    // Transfer-sourced file events default to SensitiveFilename privacy class.
    if (event.privacyClass == NotificationPrivacyClass::Public
        && (event.category == NotificationCategory::FileTransfer
            || event.sourceModule.compare(QStringLiteral("TransferManager"), Qt::CaseInsensitive) == 0)) {
        event.privacyClass = NotificationPrivacyClass::SensitiveFilename;
    }

    // SecuritySensitive events MUST NEVER persist raw secrets/tokens/keys.
    if (event.privacyClass == NotificationPrivacyClass::SecuritySensitive) {
        event.title = sanitizeSecuritySensitiveText(event.title);
        event.description = sanitizeSecuritySensitiveText(event.description);
        if (!event.toastSummary.isEmpty()) {
            event.toastSummary = sanitizeSecuritySensitiveText(event.toastSummary);
        }
    } else if (event.privacyClass == NotificationPrivacyClass::SensitiveFilename) {
        if (event.toastSummary.isEmpty()) {
            event.toastSummary = redactSensitiveFilenameText(event.title, event.deviceId);
        }
    }

    NotificationDecision decision = m_policy.evaluate(event, now);
    GroupingOutcome grouping = m_grouper.process(event);

    if (grouping.rateLimited) {
        decision.rateLimited = true;
        decision.showToast = false;
        decision.playSound = false;
    }

    // Always preserve the underlying event in history (never dropped by rate-limiting or grouping).
    m_history.append(event);
    m_history.prune(now);

    if (event.isSecurityEvent()) {
        persistSecurity();
    } else {
        persistNormal();
    }

    emit eventPublished(event, decision, grouping);
    emit historyChanged();

    NotificationPublishResult result;
    result.event = event;
    result.decision = decision;
    result.grouping = grouping;
    return result;
}

NotificationPublishResult NotificationService::publishOrUpdateNormalByGroupingKey(NotificationEvent event)
{
    const QDateTime now = currentUtcTime();
    if (event.eventId.trimmed().isEmpty()) {
        event.eventId = generateNotificationUuid();
    }
    if (!event.timestamp.isValid()) {
        event.timestamp = now;
    } else {
        event.timestamp = event.timestamp.toUTC();
    }

    if (event.privacyClass == NotificationPrivacyClass::SecuritySensitive) {
        event.title = sanitizeSecuritySensitiveText(event.title);
        event.description = sanitizeSecuritySensitiveText(event.description);
        if (!event.toastSummary.isEmpty()) {
            event.toastSummary = sanitizeSecuritySensitiveText(event.toastSummary);
        }
    }

    bool changed = true;
    m_history.upsertNormalByGroupingKey(event, &changed);
    if (!changed) {
        NotificationPublishResult dupRes;
        dupRes.event = event;
        dupRes.decision.showToast = false;
        dupRes.decision.playSound = false;
        dupRes.decision.updateUnreadCount = false;
        return dupRes;
    }

    NotificationDecision decision = m_policy.evaluate(event, now);
    GroupingOutcome grouping = m_grouper.process(event);
    if (grouping.rateLimited) {
        decision.rateLimited = true;
        decision.showToast = false;
        decision.playSound = false;
    }

    m_history.prune(now);
    persistNormal();

    emit eventPublished(event, decision, grouping);
    emit historyChanged();

    NotificationPublishResult result;
    result.event = event;
    result.decision = decision;
    result.grouping = grouping;
    return result;
}

bool NotificationService::markRead(const QString &eventId)
{
    const NotificationEvent *existing = m_history.findById(eventId);
    if (!existing) {
        return false;
    }
    const bool isSec = existing->isSecurityEvent();
    if (!m_history.markRead(eventId)) {
        return false;
    }
    if (isSec) {
        persistSecurity();
    } else {
        persistNormal();
    }
    emit historyChanged();
    return true;
}

bool NotificationService::markUnread(const QString &eventId)
{
    const NotificationEvent *existing = m_history.findById(eventId);
    if (!existing) return false;
    const bool isSec = existing->isSecurityEvent();
    if (!m_history.markUnread(eventId)) return false;
    if (isSec) {
        persistSecurity();
    } else {
        persistNormal();
    }
    emit historyChanged();
    return true;
}

int NotificationService::markAllNormalRead()
{
    const int changed = m_history.markAllNormalRead();
    if (changed > 0) {
        persistNormal();
        emit historyChanged();
    }
    return changed;
}

bool NotificationService::dismissToast(const QString &eventId)
{
    const NotificationEvent *existing = m_history.findById(eventId);
    if (!existing) {
        return false;
    }
    const bool isSec = existing->isSecurityEvent();
    if (!m_history.dismissToast(eventId)) {
        return false;
    }
    if (isSec) {
        persistSecurity();
    } else {
        persistNormal();
    }
    emit historyChanged();
    return true;
}

bool NotificationService::removeNormalEvent(const QString &eventId)
{
    if (!m_history.removeNormalEvent(eventId)) {
        return false;
    }
    persistNormal();
    emit eventRemoved(eventId);
    emit historyChanged();
    return true;
}

int NotificationService::removeNormalByGroupingKey(const QString &deviceId, const QString &groupingKey)
{
    const QStringList removedIds = m_history.removeNormalByDeviceAndGroupingKey(deviceId, groupingKey);
    if (removedIds.isEmpty()) {
        return 0;
    }
    persistNormal();
    for (const QString &id : removedIds) {
        emit eventRemoved(id);
    }
    emit historyChanged();
    return removedIds.size();
}

void NotificationService::clearNormalHistory()
{
    m_history.clearNormalHistory();
    persistNormal();
    emit historyChanged();
}

void NotificationService::clearSecurityLog()
{
    m_history.clearSecurityLog();
    persistSecurity();
    emit historyChanged();
}

bool NotificationService::pruneHistory()
{
    if (!m_history.prune(currentUtcTime())) {
        return false;
    }
    persistNormal();
    persistSecurity();
    emit historyChanged();
    return true;
}

void NotificationService::setManualProfile(NotificationProfile profile)
{
    m_policy.setManualProfile(profile);
    persistPolicy();
    emit policyChanged();
}

void NotificationService::clearManualOverride()
{
    m_policy.clearManualOverride();
    persistPolicy();
    emit policyChanged();
}

void NotificationService::setSoundEnabled(bool enabled)
{
    m_policy.setSoundEnabled(enabled);
    persistPolicy();
    emit policyChanged();
}

void NotificationService::setMaskSensitiveFilenamesInToast(bool mask)
{
    m_policy.setMaskSensitiveFilenamesInToast(mask);
    persistPolicy();
    emit policyChanged();
}

void NotificationService::setFilterConfig(const NotificationFilterConfig &filters)
{
    m_policy.setFilterConfig(filters);
    persistPolicy();
    emit policyChanged();
}

void NotificationService::setScheduledRules(const QList<ScheduledProfileRule> &rules)
{
    m_policy.setScheduledRules(rules);
    persistPolicy();
    emit policyChanged();
}

void NotificationService::addOrUpdateScheduledRule(const ScheduledProfileRule &rule)
{
    m_policy.addOrUpdateScheduledRule(rule);
    persistPolicy();
    emit policyChanged();
}

bool NotificationService::removeScheduledRule(const QString &ruleId)
{
    if (!m_policy.removeScheduledRule(ruleId)) {
        return false;
    }
    persistPolicy();
    emit policyChanged();
    return true;
}

NotificationProfileResolution NotificationService::resolveCurrentProfile() const
{
    return m_policy.resolveProfile(currentUtcTime());
}

NotificationExportSummary NotificationService::previewExport(const NotificationExportFilter &filter,
                                                             const QString &format) const
{
    return m_history.previewExport(filter, format);
}

NotificationExportResult NotificationService::exportJson(const NotificationExportFilter &filter) const
{
    return m_history.exportJson(filter);
}

NotificationExportResult NotificationService::exportCsv(const NotificationExportFilter &filter) const
{
    return m_history.exportCsv(filter);
}

void NotificationService::persistNormal()
{
    QString err;
    if (!m_store.saveNormalEvents(m_history.normalEvents(), &err)) {
        m_lastStorageError = err;
        emit storageError(err);
    }
}

void NotificationService::persistSecurity()
{
    QString err;
    if (!m_store.saveSecurityEvents(m_history.securityEvents(), &err)) {
        m_lastStorageError = err;
        emit storageError(err);
    }
}

void NotificationService::persistPolicy()
{
    QString err;
    if (!m_store.savePolicy(m_policy.state(), &err)) {
        m_lastStorageError = err;
        emit storageError(err);
    }
}

} // namespace zethropol::devicecenter
