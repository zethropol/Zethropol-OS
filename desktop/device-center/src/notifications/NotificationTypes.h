#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTime>
#include <QUuid>

namespace zethropol::devicecenter {

enum class NotificationCategory {
    DeviceNotifications = 0,
    FileTransfer = 1,
    Security = 2,
    AppManagement = 3,
    System = 4,
};

enum class NotificationSeverity {
    Information = 0,
    Warning = 1,
    Critical = 2,
};

enum class NotificationReadState {
    Unread = 0,
    Read = 1,
};

enum class NotificationPrivacyClass {
    Public = 0,
    SensitiveFilename = 1,
    SecuritySensitive = 2,
};

enum class NotificationProfile {
    Normal = 0,
    Silent = 1,
    DoNotDisturb = 2,
};

enum class NotificationProfileSource {
    Default = 0,
    ManualOverride = 1,
    ScheduledRule = 2,
};

enum class NotificationAction {
    None = 0,
    OpenDevice = 1,
    OpenTransfers = 2,
    OpenApps = 3,
    OpenStorage = 4,
    OpenPerformance = 5,
    OpenSecurity = 6,
    OpenNotifications = 7,
};

inline size_t qHash(NotificationCategory key, size_t seed = 0) noexcept
{
    return ::qHash(static_cast<int>(key), seed);
}

inline size_t qHash(NotificationSeverity key, size_t seed = 0) noexcept
{
    return ::qHash(static_cast<int>(key), seed);
}

struct NotificationEvent {
    QString eventId;
    QString sourceModule;
    QString deviceId;
    NotificationCategory category = NotificationCategory::System;
    NotificationSeverity severity = NotificationSeverity::Information;
    QDateTime timestamp; // UTC
    QString title;
    QString description;
    QString toastSummary; // Safe user-facing summary for toast presentation
    NotificationAction relatedAction = NotificationAction::None;
    QString actionTarget;
    NotificationReadState readState = NotificationReadState::Unread;
    QString groupingKey;
    NotificationPrivacyClass privacyClass = NotificationPrivacyClass::Public;
    bool toastDismissed = false; // Strictly independent from readState

    [[nodiscard]] bool isCriticalSecurity() const noexcept
    {
        return category == NotificationCategory::Security
            && severity == NotificationSeverity::Critical;
    }

    [[nodiscard]] bool isSecurityEvent() const noexcept
    {
        return category == NotificationCategory::Security;
    }
};

struct ScheduledProfileRule {
    QString ruleId;
    QString name;
    bool enabled = true;
    NotificationProfile profile = NotificationProfile::DoNotDisturb;
    QSet<int> daysOfWeek; // Qt::DayOfWeek values: 1 (Mon) .. 7 (Sun)
    QTime startTime;
    QTime endTime;
    QByteArray timeZoneId; // Empty => system local time zone
};

struct NotificationFilterConfig {
    QSet<QString> mutedDeviceIds;
    QSet<NotificationCategory> disabledCategories;
    NotificationSeverity minimumSeverity = NotificationSeverity::Information;
};

struct NotificationPolicyState {
    NotificationProfile profile = NotificationProfile::Normal;
    bool manualOverride = false;
    bool soundEnabled = true;
    bool maskSensitiveFilenamesInToast = true;
    NotificationFilterConfig filters;
    QList<ScheduledProfileRule> scheduledRules;
};

struct NotificationProfileResolution {
    NotificationProfile profile = NotificationProfile::Normal;
    NotificationProfileSource source = NotificationProfileSource::Default;
    QString activeRuleId;
    QString activeRuleName;
};

struct NotificationDecision {
    bool showToast = false;
    bool playSound = false;
    bool updateUnreadCount = true;
    bool suppressedByFilter = false;
    bool suppressedByProfile = false;
    bool rateLimited = false;
    NotificationProfile effectiveProfile = NotificationProfile::Normal;
    NotificationProfileSource profileSource = NotificationProfileSource::Default;
    QString activeRuleId;
    QString toastTitle;
    QString toastBody;
};

struct NotificationGroupSummary {
    QString groupId;
    QString deviceId;
    QString groupingKey;
    NotificationCategory category = NotificationCategory::System;
    NotificationSeverity highestSeverity = NotificationSeverity::Information;
    int count = 0;
    QDateTime firstTimestamp;
    QDateTime latestTimestamp;
    QString latestEventId;
    QStringList eventIds;
    QString title;
    QString summaryBody;
};

struct NotificationExportFilter {
    bool includeSecurityEvents = false;
    bool securityOnly = false;
    QString deviceId;
    bool filterByCategory = false;
    NotificationCategory category = NotificationCategory::System;
    bool filterBySeverity = false;
    NotificationSeverity minimumSeverity = NotificationSeverity::Information;
    bool unreadOnly = false;
    bool maskSensitiveFields = true;
};

struct NotificationExportSummary {
    int recordCount = 0;
    bool includesSecurityEvents = false;
    bool hasSensitiveData = false;
    bool sensitiveFieldsMasked = true;
    QString format;
};

struct NotificationExportResult {
    bool ok = false;
    QString content;
    QString errorMessage;
    NotificationExportSummary summary;
};

inline QString notificationCategoryToString(NotificationCategory c)
{
    switch (c) {
    case NotificationCategory::DeviceNotifications: return QStringLiteral("device_notifications");
    case NotificationCategory::FileTransfer: return QStringLiteral("file_transfer");
    case NotificationCategory::Security: return QStringLiteral("security");
    case NotificationCategory::AppManagement: return QStringLiteral("app_management");
    case NotificationCategory::System: return QStringLiteral("system");
    }
    return QStringLiteral("system");
}

inline NotificationCategory notificationCategoryFromString(const QString &s, bool *ok = nullptr)
{
    if (ok) *ok = true;
    if (s == QLatin1String("device_notifications")) return NotificationCategory::DeviceNotifications;
    if (s == QLatin1String("file_transfer")) return NotificationCategory::FileTransfer;
    if (s == QLatin1String("security")) return NotificationCategory::Security;
    if (s == QLatin1String("app_management")) return NotificationCategory::AppManagement;
    if (s == QLatin1String("system")) return NotificationCategory::System;
    if (ok) *ok = false;
    return NotificationCategory::System;
}

inline QString notificationSeverityToString(NotificationSeverity s)
{
    switch (s) {
    case NotificationSeverity::Information: return QStringLiteral("information");
    case NotificationSeverity::Warning: return QStringLiteral("warning");
    case NotificationSeverity::Critical: return QStringLiteral("critical");
    }
    return QStringLiteral("information");
}

inline NotificationSeverity notificationSeverityFromString(const QString &s, bool *ok = nullptr)
{
    if (ok) *ok = true;
    if (s == QLatin1String("information")) return NotificationSeverity::Information;
    if (s == QLatin1String("warning")) return NotificationSeverity::Warning;
    if (s == QLatin1String("critical")) return NotificationSeverity::Critical;
    if (ok) *ok = false;
    return NotificationSeverity::Information;
}

inline QString notificationReadStateToString(NotificationReadState r)
{
    switch (r) {
    case NotificationReadState::Unread: return QStringLiteral("unread");
    case NotificationReadState::Read: return QStringLiteral("read");
    }
    return QStringLiteral("unread");
}

inline NotificationReadState notificationReadStateFromString(const QString &s, bool *ok = nullptr)
{
    if (ok) *ok = true;
    if (s == QLatin1String("unread")) return NotificationReadState::Unread;
    if (s == QLatin1String("read")) return NotificationReadState::Read;
    if (ok) *ok = false;
    return NotificationReadState::Unread;
}

inline QString notificationPrivacyClassToString(NotificationPrivacyClass p)
{
    switch (p) {
    case NotificationPrivacyClass::Public: return QStringLiteral("public");
    case NotificationPrivacyClass::SensitiveFilename: return QStringLiteral("sensitive_filename");
    case NotificationPrivacyClass::SecuritySensitive: return QStringLiteral("security_sensitive");
    }
    return QStringLiteral("public");
}

inline NotificationPrivacyClass notificationPrivacyClassFromString(const QString &s, bool *ok = nullptr)
{
    if (ok) *ok = true;
    if (s == QLatin1String("public")) return NotificationPrivacyClass::Public;
    if (s == QLatin1String("sensitive_filename")) return NotificationPrivacyClass::SensitiveFilename;
    if (s == QLatin1String("security_sensitive")) return NotificationPrivacyClass::SecuritySensitive;
    if (ok) *ok = false;
    return NotificationPrivacyClass::Public;
}

inline QString notificationProfileToString(NotificationProfile p)
{
    switch (p) {
    case NotificationProfile::Normal: return QStringLiteral("normal");
    case NotificationProfile::Silent: return QStringLiteral("silent");
    case NotificationProfile::DoNotDisturb: return QStringLiteral("do_not_disturb");
    }
    return QStringLiteral("normal");
}

inline NotificationProfile notificationProfileFromString(const QString &s, bool *ok = nullptr)
{
    if (ok) *ok = true;
    if (s == QLatin1String("normal")) return NotificationProfile::Normal;
    if (s == QLatin1String("silent")) return NotificationProfile::Silent;
    if (s == QLatin1String("do_not_disturb")) return NotificationProfile::DoNotDisturb;
    if (ok) *ok = false;
    return NotificationProfile::Normal;
}

inline QString notificationActionToString(NotificationAction a)
{
    switch (a) {
    case NotificationAction::None: return QStringLiteral("none");
    case NotificationAction::OpenDevice: return QStringLiteral("open_device");
    case NotificationAction::OpenTransfers: return QStringLiteral("open_transfers");
    case NotificationAction::OpenApps: return QStringLiteral("open_apps");
    case NotificationAction::OpenStorage: return QStringLiteral("open_storage");
    case NotificationAction::OpenPerformance: return QStringLiteral("open_performance");
    case NotificationAction::OpenSecurity: return QStringLiteral("open_security");
    case NotificationAction::OpenNotifications: return QStringLiteral("open_notifications");
    }
    return QStringLiteral("none");
}

inline NotificationAction notificationActionFromString(const QString &s, bool *ok = nullptr)
{
    if (ok) *ok = true;
    if (s == QLatin1String("none")) return NotificationAction::None;
    if (s == QLatin1String("open_device")) return NotificationAction::OpenDevice;
    if (s == QLatin1String("open_transfers")) return NotificationAction::OpenTransfers;
    if (s == QLatin1String("open_apps")) return NotificationAction::OpenApps;
    if (s == QLatin1String("open_storage")) return NotificationAction::OpenStorage;
    if (s == QLatin1String("open_performance")) return NotificationAction::OpenPerformance;
    if (s == QLatin1String("open_security")) return NotificationAction::OpenSecurity;
    if (s == QLatin1String("open_notifications")) return NotificationAction::OpenNotifications;
    if (ok) *ok = false;
    return NotificationAction::None;
}

inline QString generateNotificationUuid()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

inline QString sanitizeSecuritySensitiveText(const QString &input)
{
    QString out = input;
    // Strip PEM private key blocks
    static const QRegularExpression pemRe(
        QStringLiteral("-----BEGIN [A-Z0-9 ]*PRIVATE KEY-----[\\s\\S]*?-----END [A-Z0-9 ]*PRIVATE KEY-----"));
    out.replace(pemRe, QStringLiteral("[REDACTED_PRIVATE_KEY]"));

    // Strip Bearer / Basic auth headers
    static const QRegularExpression bearerRe(
        QStringLiteral("(?i)(bearer|basic)\\s+[A-Za-z0-9._~+/=-]{6,}"));
    out.replace(bearerRe, QStringLiteral("\\1 [REDACTED]"));

    // Strip key=value secrets (token, secret, password, passwd, api_key, private_key, auth, session)
    static const QRegularExpression kvRe(
        QStringLiteral("(?i)\\b(token|access_token|refresh_token|secret|password|passwd|api_key|private_key|auth_key|session_id|credential)\\s*[:=]\\s*[^\\s,;\"']+"));
    out.replace(kvRe, QStringLiteral("\\1=[REDACTED]"));

    // Strip long hex/base64-like secret blobs (>= 32 contiguous chars)
    static const QRegularExpression hexRe(QStringLiteral("\\b[0-9a-fA-F]{32,}\\b"));
    out.replace(hexRe, QStringLiteral("[REDACTED_KEY]"));

    return out;
}

inline QString redactSensitiveFilenameText(const QString &title, const QString &deviceId)
{
    const QString baseTitle = title.trimmed().isEmpty()
        ? QStringLiteral("Dosya aktarımı bildirimi")
        : title.trimmed();
    if (!deviceId.trimmed().isEmpty()) {
        return QStringLiteral("%1 (%2)").arg(baseTitle, deviceId.trimmed());
    }
    return baseTitle;
}

} // namespace zethropol::devicecenter
