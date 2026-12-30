#pragma once

#include "apps/AdbAppManagementAdapter.h"
#include "apps/IOSAppManagementAdapter.h"
#include "core/DeviceRegistry.h"
#include "transports/ConnectionManager.h"

#include <QHash>
#include <QList>
#include <QObject>

namespace zethropol::devicecenter {

class AppManager : public QObject {
    Q_OBJECT

public:
    explicit AppManager(DeviceRegistry *registry,
                        ConnectionManager *connectionManager,
                        IAppManagementAdapter *androidAdapter = nullptr,
                        QObject *parent = nullptr);

    void registerAdapter(DevicePlatform platform, IAppManagementAdapter *adapter);
    void registerAgentAdapter(IAppManagementAdapter *agentAdapter);
    IAppManagementAdapter *adapterForPlatform(DevicePlatform platform) const;
    AppPlatformCapabilities capabilitiesForDevice(const QString &deviceId) const;

    /// Inspect a local APK file safely (no symlink, no path traversal, verifies ZIP magic bytes
    /// without loading whole file into RAM; never fakes signature or compatibility verification).
    static ApkInspectionResult inspectApkFile(const QString &apkPath);

    void refreshAppsForDevice(const QString &deviceId);

    QList<AppInfo> appsForDevice(const QString &deviceId,
                                 const QString &searchQuery = QString(),
                                 const QString &filterType = QStringLiteral("all")) const;

    DeviceError launchApp(const QString &deviceId, const QString &packageName);
    DeviceError openAppInfo(const QString &deviceId, const QString &packageName);

    DeviceError uninstallApp(const QString &deviceId,
                             const QString &packageName,
                             bool userConfirmed,
                             bool systemAppWarningConfirmed = false);

    DeviceError disableApp(const QString &deviceId,
                           const QString &packageName,
                           bool userConfirmed,
                           bool systemAppWarningConfirmed = false);

    DeviceError installApk(const QString &deviceId,
                           const QString &apkPath,
                           bool userConfirmed);

    /// Batch uninstall across multiple devices; returns independent per-device results.
    QList<AppOperationResult> uninstallAppBatch(const QStringList &deviceIds,
                                                const QString &packageName,
                                                bool userConfirmed);

    QString lastErrorForDevice(const QString &deviceId) const { return m_lastError.value(deviceId); }

signals:
    void appsUpdated(const QString &deviceId);
    void operationCompleted(const zethropol::devicecenter::AppOperationResult &result);
    void deviceAppsError(const QString &deviceId, const QString &errorMessage);

private:
    DeviceError resolveReadyAdapterAndEndpoint(const QString &deviceId,
                                               IAppManagementAdapter **adapterOut,
                                               QString *endpointIdOut) const;
    bool requiresExtraRiskConfirmation(const QString &deviceId, const QString &packageName) const;

    DeviceRegistry *m_registry = nullptr;
    ConnectionManager *m_connectionManager = nullptr;
    QHash<DevicePlatform, IAppManagementAdapter *> m_adapters;
    IAppManagementAdapter *m_agentAdapter = nullptr;
    QHash<QString, QList<AppInfo>> m_appsByDevice;
    QHash<QString, QString> m_lastError;
};

} // namespace zethropol::devicecenter
