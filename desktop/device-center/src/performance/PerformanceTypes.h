#pragma once

#include "core/DeviceTypes.h"

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

namespace zethropol::devicecenter {

struct PerformanceCapabilities {
    QString platformName;
    bool canReadBattery = false;
    bool canReadRam = false;
    bool canReadCpu = false;
    bool canReadBatteryTemp = false;
    bool canReadSocTemp = false;
    bool canReadUptime = false;
};

struct PerformanceSnapshot {
    QString deviceId;
    double cpuPercent = -1.0;        // -1.0 = unknown (system-wide only)
    qint64 ramUsedMb = -1;           // -1 = unknown
    qint64 ramTotalMb = -1;          // -1 = unknown
    int batteryPercent = -1;         // -1 = unknown
    bool batteryChargingKnown = false;
    bool batteryCharging = false;
    double batteryTempC = -1.0;      // -1.0 = unknown (battery sensor)
    double socTempC = -1.0;          // -1.0 = unknown (SoC sensor, kept separate from batteryTempC)
    QString tempSource;
    qint64 uptimeSeconds = -1;       // -1 = unknown
    bool isStale = false;
    QString source;
    QDateTime sampledAtUtc;
};

struct PerformanceThresholds {
    double cpuHighPercent = 85.0;
    double ramHighPercent = 85.0;
    int batteryLowPercent = 15;
    double batteryTempHighC = 45.0;
    double socTempHighC = 75.0;
    double storageHighPercent = 90.0;
    int consecutiveSamplesRequired = 3;
};

struct PerformanceAlert {
    QString code;
    QString title;
    QString description;
    QString severity; // "warning" | "critical"
    QString deviceId;
};

struct OptimizationRecommendation {
    QString id;
    QString title;
    QString problemDescription;
    QString proposedAction;
    QString expectedBenefit;
    QString riskNote;
    QStringList requiredPermissions;
    bool reversible = true;
    QStringList supportedPlatforms;
    bool actionSupported = false;
};

} // namespace zethropol::devicecenter
