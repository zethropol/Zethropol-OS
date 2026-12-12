#pragma once

#include "core/DeviceTypes.h"

#include <QDateTime>
#include <QString>

namespace zethropol::devicecenter {

enum class AppCategory {
    Unknown,
    User,
    System
};

struct AppInfo {
    QString deviceId; // physical DeviceRecord::deviceId (never merged across devices)
    QString packageName;
    QString displayName;
    QString versionName;
    AppCategory category = AppCategory::Unknown;
    bool isSystemApp = false;
    QString apkPath;
    qint64 sizeBytes = -1; // -1 = unknown/unsupported
    QDateTime installDateUtc;
    QString source;
    QDateTime updatedAtUtc;
};

struct ApkInspectionResult {
    bool valid = false;
    QString canonicalPath;
    QString fileName;
    qint64 fileSizeBytes = -1;
    bool hasValidZipMagic = false;
    QString signatureStatus;     // never faked as verified
    QString compatibilityStatus; // never faked as compatible
    QString errorMessage;
};

struct AppPlatformCapabilities {
    QString platformName;
    bool listInstalledApps = false;
    bool getAppDetails = false;
    bool launchApp = false;
    bool uninstallApp = false;
    bool disableApp = false;
    bool installApp = false;
    bool updateApp = false;
    bool getAppSize = false;
    bool getAppIcon = false;
    bool getAppPermissions = false;
};

struct AppOperationResult {
    QString deviceId;
    QString packageName;
    QString operation;
    bool success = false;
    QString errorMessage;
};

} // namespace zethropol::devicecenter
