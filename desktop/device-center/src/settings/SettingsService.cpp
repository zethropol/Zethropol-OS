#include "settings/SettingsService.h"

namespace zethropol::devicecenter {

SettingsService::SettingsService(PerformanceManager *performanceManager,
                                 const QString &storageDir,
                                 QObject *parent)
    : QObject(parent)
    , m_performanceManager(performanceManager)
    , m_store(storageDir)
{
}

bool SettingsService::load()
{
    m_lastStorageError.clear();
    AppSettings loaded;
    const auto res = m_store.load(loaded);
    if (!res.ok) {
        m_lastStorageError = res.errorMessage;
        emit storageError(res.errorMessage);
        // Work with safe defaults without overwriting protected file
        m_settings = AppSettings{};
        syncPerformanceManager();
        emit settingsChanged();
        return false;
    }

    m_settings = loaded;
    syncPerformanceManager();
    emit settingsChanged();
    return true;
}

QVariantMap SettingsService::toVariantMap() const
{
    return QVariantMap{
        {QStringLiteral("defaultWorkspaceTab"), m_settings.general.defaultWorkspaceTab},
        {QStringLiteral("historyDefaultViewMode"), m_settings.general.historyDefaultViewMode},
        {QStringLiteral("rememberWindowSize"), m_settings.general.rememberWindowSize},
        {QStringLiteral("defaultDownloadDir"), m_settings.transfer.defaultDownloadDir},
        {QStringLiteral("alwaysConfirmOverwrite"), m_settings.transfer.alwaysConfirmOverwrite},
        {QStringLiteral("showTransferWindowOnEnqueue"), m_settings.transfer.showTransferWindowOnEnqueue},
        {QStringLiteral("cpuHighPercent"), m_settings.performance.cpuHighPercent},
        {QStringLiteral("ramHighPercent"), m_settings.performance.ramHighPercent},
        {QStringLiteral("batteryLowPercent"), m_settings.performance.batteryLowPercent},
        {QStringLiteral("batteryTempHighC"), m_settings.performance.batteryTempHighC},
        {QStringLiteral("storageHighPercent"), m_settings.performance.storageHighPercent},
        {QStringLiteral("monitoringIntervalSeconds"), m_settings.performance.monitoringIntervalSeconds},
        {QStringLiteral("diagnosticsLoggingEnabled"), m_settings.advanced.diagnosticsLoggingEnabled}
    };
}

bool SettingsService::applyAndPersist(const AppSettings &candidate, QString *errorOut)
{
    QString valErr;
    if (!candidate.validate(&valErr)) {
        if (errorOut) *errorOut = valErr;
        return false;
    }
    if (m_store.isProtectedDueToError()) {
        const QString err = QStringLiteral("Bozuk veya desteklenmeyen şemalı app_settings.json koruma altında; üzerine yazılmadı.");
        m_lastStorageError = err;
        if (errorOut) *errorOut = err;
        emit storageError(err);
        return false;
    }
    if (candidate == m_settings) {
        // No-op: do NOT write to disk needlessly
        return true;
    }

    QString saveErr;
    if (!m_store.save(candidate, &saveErr)) {
        m_lastStorageError = saveErr;
        if (errorOut) *errorOut = saveErr;
        emit storageError(saveErr);
        return false;
    }

    m_lastStorageError.clear();
    m_settings = candidate;
    syncPerformanceManager();
    emit settingsChanged();
    return true;
}

void SettingsService::syncPerformanceManager()
{
    if (m_performanceManager) {
        m_performanceManager->setThresholds(m_settings.performance.toPerformanceThresholds());
    }
}

bool SettingsService::updateGeneral(const GeneralSettings &next, QString *errorOut)
{
    AppSettings candidate = m_settings;
    candidate.general = next;
    return applyAndPersist(candidate, errorOut);
}

bool SettingsService::updateTransfer(const TransferSettings &next, QString *errorOut)
{
    AppSettings candidate = m_settings;
    candidate.transfer = next;
    return applyAndPersist(candidate, errorOut);
}

bool SettingsService::updatePerformance(const PerformanceSettings &next, QString *errorOut)
{
    AppSettings candidate = m_settings;
    candidate.performance = next;
    return applyAndPersist(candidate, errorOut);
}

bool SettingsService::updateAdvanced(const AdvancedSettings &next, QString *errorOut)
{
    AppSettings candidate = m_settings;
    candidate.advanced = next;
    return applyAndPersist(candidate, errorOut);
}

bool SettingsService::resetToDefaults(bool userConfirmed, QString *errorOut)
{
    if (!userConfirmed) {
        if (errorOut) *errorOut = QStringLiteral("Ayarları sıfırlamak için kullanıcı onayı gereklidir.");
        return false;
    }
    return applyAndPersist(AppSettings{}, errorOut);
}

} // namespace zethropol::devicecenter
