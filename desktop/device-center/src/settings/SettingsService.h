#pragma once

#include "performance/PerformanceManager.h"
#include "settings/AppSettingsStore.h"
#include "settings/AppSettingsTypes.h"

#include <QObject>
#include <QVariantMap>

namespace zethropol::devicecenter {

class SettingsService : public QObject {
    Q_OBJECT
public:
    explicit SettingsService(PerformanceManager *performanceManager,
                             const QString &storageDir = QString(),
                             QObject *parent = nullptr);

    bool load();

    [[nodiscard]] const AppSettings &settings() const noexcept { return m_settings; }
    [[nodiscard]] const AppSettingsStore &store() const noexcept { return m_store; }
    [[nodiscard]] QString lastStorageError() const { return m_lastStorageError; }
    [[nodiscard]] QVariantMap toVariantMap() const;

    bool updateGeneral(const GeneralSettings &next, QString *errorOut = nullptr);
    bool updateTransfer(const TransferSettings &next, QString *errorOut = nullptr);
    bool updatePerformance(const PerformanceSettings &next, QString *errorOut = nullptr);
    bool updateAdvanced(const AdvancedSettings &next, QString *errorOut = nullptr);

    // Resets ONLY app_settings.json preferences; NEVER touches registry, security, notifications, tray, or transfers.
    bool resetToDefaults(bool userConfirmed, QString *errorOut = nullptr);

signals:
    void settingsChanged();
    void storageError(const QString &message);

private:
    bool applyAndPersist(const AppSettings &candidate, QString *errorOut);
    void syncPerformanceManager();

    PerformanceManager *m_performanceManager = nullptr;
    AppSettingsStore m_store;
    AppSettings m_settings;
    QString m_lastStorageError;
};

} // namespace zethropol::devicecenter
