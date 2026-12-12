#pragma once

#include "performance/PerformanceTypes.h"
#include "transfer/TransferManager.h"

#include <QString>

namespace zethropol::devicecenter {

struct GeneralSettings {
    QString defaultWorkspaceTab = QStringLiteral("devices"); // "devices" | "interaction" | "security" | "history"
    QString historyDefaultViewMode = QStringLiteral("timeline"); // "timeline" | "list"
    bool rememberWindowSize = true;

    bool operator==(const GeneralSettings &other) const noexcept = default;
};

struct TransferSettings {
    QString defaultDownloadDir; // Empty => system default; if set, must pass validateSafePath
    bool alwaysConfirmOverwrite = true;
    bool showTransferWindowOnEnqueue = true;

    bool operator==(const TransferSettings &other) const noexcept = default;
};

struct PerformanceSettings {
    double cpuHighPercent = 85.0;        // 50.0 .. 100.0
    double ramHighPercent = 85.0;        // 50.0 .. 100.0
    int batteryLowPercent = 15;          // 5 .. 50
    double batteryTempHighC = 45.0;      // 35.0 .. 65.0
    double storageHighPercent = 90.0;    // 60.0 .. 99.0
    int monitoringIntervalSeconds = 5;   // 3 .. 60

    bool operator==(const PerformanceSettings &other) const noexcept = default;

    [[nodiscard]] PerformanceThresholds toPerformanceThresholds() const noexcept
    {
        PerformanceThresholds t;
        t.cpuHighPercent = cpuHighPercent;
        t.ramHighPercent = ramHighPercent;
        t.batteryLowPercent = batteryLowPercent;
        t.batteryTempHighC = batteryTempHighC;
        t.storageHighPercent = storageHighPercent;
        return t;
    }
};

struct AdvancedSettings {
    bool diagnosticsLoggingEnabled = false; // Strictly OFF by default; never logs secrets

    bool operator==(const AdvancedSettings &other) const noexcept = default;
};

struct AppSettings {
    GeneralSettings general;
    TransferSettings transfer;
    PerformanceSettings performance;
    AdvancedSettings advanced;

    bool operator==(const AppSettings &other) const noexcept = default;

    [[nodiscard]] bool validate(QString *errorOut = nullptr) const
    {
        const QString tab = general.defaultWorkspaceTab;
        if (tab != QLatin1String("devices") && tab != QLatin1String("interaction")
            && tab != QLatin1String("security") && tab != QLatin1String("history")) {
            if (errorOut) *errorOut = QStringLiteral("Geçersiz başlangıç sekmesi: %1").arg(tab);
            return false;
        }
        const QString hMode = general.historyDefaultViewMode;
        if (hMode != QLatin1String("timeline") && hMode != QLatin1String("list")) {
            if (errorOut) *errorOut = QStringLiteral("Geçersiz geçmiş görünüm modu: %1").arg(hMode);
            return false;
        }
        if (!transfer.defaultDownloadDir.isEmpty()
            && !TransferManager::validateSafePath(transfer.defaultDownloadDir, true).isOk()) {
            if (errorOut) *errorOut = QStringLiteral("Güvensiz indirme klasörü yolu reddedildi.");
            return false;
        }
        if (performance.monitoringIntervalSeconds < 3 || performance.monitoringIntervalSeconds > 60) {
            if (errorOut) *errorOut = QStringLiteral("İzleme aralığı 3 ile 60 saniye arasında olmalıdır.");
            return false;
        }
        if (performance.cpuHighPercent < 50.0 || performance.cpuHighPercent > 100.0
            || performance.ramHighPercent < 50.0 || performance.ramHighPercent > 100.0
            || performance.batteryLowPercent < 5 || performance.batteryLowPercent > 50
            || performance.batteryTempHighC < 35.0 || performance.batteryTempHighC > 65.0
            || performance.storageHighPercent < 60.0 || performance.storageHighPercent > 99.0) {
            if (errorOut) *errorOut = QStringLiteral("Performans eşik değerleri geçerli aralık dışında.");
            return false;
        }
        return true;
    }
};

} // namespace zethropol::devicecenter
