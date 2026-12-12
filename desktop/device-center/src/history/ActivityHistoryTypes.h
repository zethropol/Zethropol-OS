#pragma once

#include "notifications/NotificationTypes.h"

#include <QDateTime>
#include <QString>
#include <QUuid>
#include <QVariantMap>

namespace zethropol::devicecenter {

enum class ActivityOutcome {
    Success = 0,
    Failed = 1,
    Cancelled = 2,
    Pending = 3,
};

enum class ActivityPrivacyClass {
    Public = 0,
    SensitiveFilename = 1,
    Redacted = 2,
};

struct ActivityRecord {
    QString eventId;         // UUID
    QDateTime timestampUtc;  // UTC
    QString deviceId;        // Physical deviceId (empty for system-wide)
    QString module;          // e.g. "Connection", "Transfer", "Apps", "Storage", "Performance"
    QString actionType;      // e.g. "file_send", "app_install", "storage_cleanup"
    ActivityOutcome outcome = ActivityOutcome::Success;
    QString summary;         // Privacy-safe short summary (NEVER secrets/file/clipboard content)
    ActivityPrivacyClass privacyClass = ActivityPrivacyClass::Public;
    QVariantMap metadata;    // Extensible non-sensitive metadata
};

struct ActivityQueryFilter {
    QString deviceId;
    QString module;
    bool filterByOutcome = false;
    ActivityOutcome outcome = ActivityOutcome::Success;
    QDateTime fromUtc;
    QDateTime toUtc;
};

struct ActivityExportResult {
    bool ok = false;
    QString content;
    int recordCount = 0;
    QString format;
    QString errorMessage;
};

inline QString activityOutcomeToString(ActivityOutcome o)
{
    switch (o) {
    case ActivityOutcome::Success: return QStringLiteral("success");
    case ActivityOutcome::Failed: return QStringLiteral("failed");
    case ActivityOutcome::Cancelled: return QStringLiteral("cancelled");
    case ActivityOutcome::Pending: return QStringLiteral("pending");
    }
    return QStringLiteral("success");
}

inline ActivityOutcome activityOutcomeFromString(const QString &s, bool *ok = nullptr)
{
    if (ok) *ok = true;
    if (s == QLatin1String("success")) return ActivityOutcome::Success;
    if (s == QLatin1String("failed")) return ActivityOutcome::Failed;
    if (s == QLatin1String("cancelled")) return ActivityOutcome::Cancelled;
    if (s == QLatin1String("pending")) return ActivityOutcome::Pending;
    if (ok) *ok = false;
    return ActivityOutcome::Success;
}

inline QString activityPrivacyClassToString(ActivityPrivacyClass p)
{
    switch (p) {
    case ActivityPrivacyClass::Public: return QStringLiteral("public");
    case ActivityPrivacyClass::SensitiveFilename: return QStringLiteral("sensitive_filename");
    case ActivityPrivacyClass::Redacted: return QStringLiteral("redacted");
    }
    return QStringLiteral("public");
}

inline ActivityPrivacyClass activityPrivacyClassFromString(const QString &s, bool *ok = nullptr)
{
    if (ok) *ok = true;
    if (s == QLatin1String("public")) return ActivityPrivacyClass::Public;
    if (s == QLatin1String("sensitive_filename")) return ActivityPrivacyClass::SensitiveFilename;
    if (s == QLatin1String("redacted")) return ActivityPrivacyClass::Redacted;
    if (ok) *ok = false;
    return ActivityPrivacyClass::Public;
}

inline QString generateActivityUuid()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

} // namespace zethropol::devicecenter
