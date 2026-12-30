#include "apps/AppManager.h"

#include "transfer/TransferManager.h"

#include <QFile>
#include <QFileInfo>
#include <algorithm>

namespace zethropol::devicecenter {

AppManager::AppManager(DeviceRegistry *registry,
                       ConnectionManager *connectionManager,
                       IAppManagementAdapter *androidAdapter,
                       QObject *parent)
    : QObject(parent)
    , m_registry(registry)
    , m_connectionManager(connectionManager)
{
    m_adapters.insert(DevicePlatform::Android,
                      androidAdapter ? androidAdapter : new AdbAppManagementAdapter(nullptr, this));
    m_adapters.insert(DevicePlatform::IOS, new IOSAppManagementAdapter(nullptr, this));
}

void AppManager::registerAdapter(DevicePlatform platform, IAppManagementAdapter *adapter)
{
    if (adapter) {
        m_adapters.insert(platform, adapter);
    }
}

void AppManager::registerAgentAdapter(IAppManagementAdapter *agentAdapter)
{
    m_agentAdapter = agentAdapter;
}

IAppManagementAdapter *AppManager::adapterForPlatform(DevicePlatform platform) const
{
    return m_adapters.value(platform, nullptr);
}

AppPlatformCapabilities AppManager::capabilitiesForDevice(const QString &deviceId) const
{
    if (!m_registry) {
        return {};
    }
    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value() || recOpt->platform == DevicePlatform::Unknown) {
        return {};
    }
    if (recOpt->platform == DevicePlatform::Android && m_agentAdapter) {
        bool hasAdb = false;
        for (const DeviceConnectionInfo &c : recOpt->connections) {
            if (c.transport == TransportType::Adb && c.enabled && !c.transportDeviceId.trimmed().isEmpty()) {
                hasAdb = true;
                break;
            }
        }
        if (!hasAdb) {
            for (const IdentityEvidence &ev : recOpt->identityEvidences) {
                if (ev.tier == IdentityEvidenceTier::TrustedUnique
                    && ev.kind == QStringLiteral("agent_client_device_id")
                    && !ev.value.trimmed().isEmpty()) {
                    return m_agentAdapter->capabilities();
                }
            }
        }
    }
    if (IAppManagementAdapter *ad = adapterForPlatform(recOpt->platform)) {
        return ad->capabilities();
    }
    return {};
}

ApkInspectionResult AppManager::inspectApkFile(const QString &apkPath)
{
    ApkInspectionResult res;
    res.signatureStatus = QStringLiteral("Doğrulanmadı (imza aracı bağlı değil)");
    res.compatibilityStatus = QStringLiteral("Bilinmiyor (cihaz ABI/SDK kontrolü yapılmadı)");

    const DeviceError pathErr = TransferManager::validateSafePath(apkPath, false);
    if (!pathErr.isOk()) {
        res.errorMessage = pathErr.message;
        return res;
    }

    const QFileInfo fi(apkPath.trimmed());
    if (fi.isSymLink()) {
        res.errorMessage = QStringLiteral("Sembolik bağlantı APK olarak kurulamaz.");
        return res;
    }
    if (!fi.exists() || !fi.isFile() || !fi.isReadable()) {
        res.errorMessage = QStringLiteral("APK dosyası bulunamadı veya okunamıyor.");
        return res;
    }
    if (!fi.fileName().endsWith(QStringLiteral(".apk"), Qt::CaseInsensitive)) {
        res.errorMessage = QStringLiteral("Dosya uzantısı .apk değil.");
        return res;
    }

    // Read only first 4 bytes to verify ZIP/APK magic header (PK\x03\x04) without loading file into RAM
    QFile f(fi.canonicalFilePath());
    if (!f.open(QIODevice::ReadOnly)) {
        res.errorMessage = QStringLiteral("APK dosyası açılamadı.");
        return res;
    }
    const QByteArray magic = f.read(4);
    f.close();

    if (magic.size() != 4 || magic[0] != 'P' || magic[1] != 'K' || magic[2] != 0x03 || magic[3] != 0x04) {
        res.errorMessage = QStringLiteral("APK dosyası bozuk veya geçerli ZIP/APK başlığına sahip değil.");
        return res;
    }

    res.valid = true;
    res.canonicalPath = fi.canonicalFilePath();
    res.fileName = fi.fileName();
    res.fileSizeBytes = fi.size();
    res.hasValidZipMagic = true;
    return res;
}

DeviceError AppManager::resolveReadyAdapterAndEndpoint(const QString &deviceId,
                                                       IAppManagementAdapter **adapterOut,
                                                       QString *endpointIdOut) const
{
    if (!m_registry) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("DeviceRegistry bağlı değil."));
    }
    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    if (recOpt->platform == DevicePlatform::Unknown) {
        return DeviceError::make(
            DeviceErrorCode::UnsupportedCapability,
            QStringLiteral("Cihaz işletim sistemi bilinmiyor; uygulama yönetimi için tahmin yürütülmedi."));
    }
    IAppManagementAdapter *adapter = adapterForPlatform(recOpt->platform);
    if (!adapter) {
        return DeviceError::make(
            DeviceErrorCode::UnsupportedCapability,
            QStringLiteral("Bu işletim sistemi (%1) için uygulama yönetimi adaptörü bulunmuyor.")
                .arg(devicePlatformToString(recOpt->platform)));
    }
    if (recOpt->trustState != TrustState::Trusted) {
        return DeviceError::make(
            DeviceErrorCode::AuthenticationFailed,
            QStringLiteral("Güvenilir olmayan veya güveni iptal edilmiş cihazda uygulama yönetimi yapılamaz."));
    }

    QString endpointId;
    if (recOpt->platform == DevicePlatform::Android) {
        QString adbEndpoint;
        for (const DeviceConnectionInfo &c : recOpt->connections) {
            if (c.transport == TransportType::Adb && c.enabled && !c.transportDeviceId.trimmed().isEmpty()) {
                adbEndpoint = c.transportDeviceId.trimmed();
                break;
            }
        }
        bool adbReady = !adbEndpoint.isEmpty();
        if (adbReady && m_connectionManager) {
            const auto st = m_connectionManager->transportStatus(deviceId, TransportType::Adb).state;
            if (st != ConnectionState::Connected) {
                adbReady = false;
            }
        }

        if (adbReady) {
            endpointId = adbEndpoint;
        } else {
            // Stage 7: Fall back to authenticated Zethropol Android Agent when ADB is not connected.
            QString agentClientId;
            for (const IdentityEvidence &ev : recOpt->identityEvidences) {
                if (ev.tier == IdentityEvidenceTier::TrustedUnique
                    && ev.kind == QStringLiteral("agent_client_device_id")
                    && !ev.value.trimmed().isEmpty()) {
                    agentClientId = ev.value.trimmed().toLower();
                    break;
                }
            }
            if (m_agentAdapter && !agentClientId.isEmpty()) {
                if (!PermissionPolicy::isGranted(recOpt->permissions, Capability::AppManagement)) {
                    return DeviceError::make(
                        DeviceErrorCode::AuthenticationFailed,
                        QStringLiteral("Bu cihaz için Uygulama Yönetimi izni kapalı."));
                }
                if (adapterOut) *adapterOut = m_agentAdapter;
                if (endpointIdOut) *endpointIdOut = agentClientId;
                return DeviceError::ok();
            }

            if (adbEndpoint.isEmpty()) {
                return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Bu Android cihaz için ADB veya Zethropol Agent bağlantısı tanımlı değil."));
            }
            if (m_connectionManager) {
                const auto st = m_connectionManager->transportStatus(deviceId, TransportType::Adb).state;
                if (st == ConnectionState::AuthenticationRequired || st == ConnectionState::Unauthorized) {
                    return DeviceError::make(
                        DeviceErrorCode::AuthenticationFailed,
                        QStringLiteral("ADB cihazı yetkisiz; cihaz ekranından yetkilendirme onayı gerekli."));
                }
                if (st != ConnectionState::Connected) {
                    return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("ADB cihazı çevrimdışı veya erişilemiyor."));
                }
            }
            endpointId = adbEndpoint;
        }
    } else if (recOpt->platform == DevicePlatform::IOS) {
        for (const DeviceConnectionInfo &c : recOpt->connections) {
            if (c.enabled && !c.transportDeviceId.trimmed().isEmpty()) {
                endpointId = c.transportDeviceId.trimmed();
                break;
            }
        }
        if (endpointId.isEmpty()) {
            return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Bu iOS cihaz için USB/UDID bağlantısı tanımlı değil."));
        }
    }

    if (adapterOut) *adapterOut = adapter;
    if (endpointIdOut) *endpointIdOut = endpointId;
    return DeviceError::ok();
}

bool AppManager::requiresExtraRiskConfirmation(const QString &deviceId, const QString &packageName) const
{
    for (const AppInfo &a : m_appsByDevice.value(deviceId)) {
        if (a.packageName == packageName) {
            return a.isSystemApp || a.category == AppCategory::System || a.category == AppCategory::Unknown;
        }
    }
    return false;
}

void AppManager::refreshAppsForDevice(const QString &deviceId)
{
    IAppManagementAdapter *adapter = nullptr;
    QString endpointId;
    const DeviceError readyErr = resolveReadyAdapterAndEndpoint(deviceId, &adapter, &endpointId);
    if (!readyErr.isOk()) {
        m_lastError.insert(deviceId, readyErr.message);
        emit deviceAppsError(deviceId, readyErr.message);
        return;
    }

    adapter->listApps(deviceId, endpointId, [this, deviceId](const AppListResult &res) {
        if (!res.success) {
            m_lastError.insert(deviceId, res.errorMessage);
            emit deviceAppsError(deviceId, res.errorMessage);
            return;
        }
        m_lastError.remove(deviceId);
        m_appsByDevice.insert(deviceId, res.apps);
        emit appsUpdated(deviceId);
    });
}

QList<AppInfo> AppManager::appsForDevice(const QString &deviceId,
                                         const QString &searchQuery,
                                         const QString &filterType) const
{
    const QString q = searchQuery.trimmed().toLower();
    const QString f = filterType.trimmed().toLower();
    QList<AppInfo> out;
    for (const AppInfo &a : m_appsByDevice.value(deviceId)) {
        if (f == QStringLiteral("user") && a.isSystemApp) continue;
        if (f == QStringLiteral("system") && !a.isSystemApp) continue;
        if (!q.isEmpty()
            && !a.displayName.toLower().contains(q)
            && !a.packageName.toLower().contains(q)) {
            continue;
        }
        out.append(a);
    }
    std::sort(out.begin(), out.end(), [](const AppInfo &a, const AppInfo &b) {
        const int cmp = a.displayName.compare(b.displayName, Qt::CaseInsensitive);
        return cmp != 0 ? (cmp < 0) : (a.packageName < b.packageName);
    });
    return out;
}

DeviceError AppManager::launchApp(const QString &deviceId, const QString &packageName)
{
    IAppManagementAdapter *adapter = nullptr;
    QString endpointId;
    const DeviceError err = resolveReadyAdapterAndEndpoint(deviceId, &adapter, &endpointId);
    if (!err.isOk()) return err;
    if (!adapter->capabilities().launchApp) {
        return DeviceError::make(DeviceErrorCode::UnsupportedCapability,
                                 QStringLiteral("%1 platformunda uygulama başlatma desteklenmiyor.")
                                     .arg(adapter->capabilities().platformName));
    }

    adapter->launchApp(deviceId, endpointId, packageName, [this](const AppOperationResult &res) {
        emit operationCompleted(res);
    });
    return DeviceError::ok();
}

DeviceError AppManager::openAppInfo(const QString &deviceId, const QString &packageName)
{
    IAppManagementAdapter *adapter = nullptr;
    QString endpointId;
    const DeviceError err = resolveReadyAdapterAndEndpoint(deviceId, &adapter, &endpointId);
    if (!err.isOk()) return err;
    if (!adapter->capabilities().launchApp) {
        return DeviceError::make(DeviceErrorCode::UnsupportedCapability,
                                 QStringLiteral("%1 platformunda uygulama bilgisi açma desteklenmiyor.")
                                     .arg(adapter->capabilities().platformName));
    }

    adapter->openAppInfo(deviceId, endpointId, packageName, [this](const AppOperationResult &res) {
        emit operationCompleted(res);
    });
    return DeviceError::ok();
}

DeviceError AppManager::uninstallApp(const QString &deviceId,
                                     const QString &packageName,
                                     bool userConfirmed,
                                     bool systemAppWarningConfirmed)
{
    if (!userConfirmed) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument,
                                 QStringLiteral("Uygulama kaldırma işlemi kullanıcı onayı gerektirir."));
    }
    if (requiresExtraRiskConfirmation(deviceId, packageName) && !systemAppWarningConfirmed) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument,
                                 QStringLiteral("Sistem veya türü belirsiz uygulama kaldırma için ek uyarı onayı gereklidir."));
    }
    IAppManagementAdapter *adapter = nullptr;
    QString endpointId;
    const DeviceError err = resolveReadyAdapterAndEndpoint(deviceId, &adapter, &endpointId);
    if (!err.isOk()) return err;
    if (!adapter->capabilities().uninstallApp) {
        return DeviceError::make(DeviceErrorCode::UnsupportedCapability,
                                 QStringLiteral("Bu platformda uygulama kaldırma desteklenmiyor."));
    }

    adapter->uninstallApp(deviceId, endpointId, packageName, [this](const AppOperationResult &res) {
        emit operationCompleted(res);
    });
    return DeviceError::ok();
}

DeviceError AppManager::disableApp(const QString &deviceId,
                                   const QString &packageName,
                                   bool userConfirmed,
                                   bool systemAppWarningConfirmed)
{
    if (!userConfirmed) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument,
                                 QStringLiteral("Uygulama devre dışı bırakma kullanıcı onayı gerektirir."));
    }
    if (requiresExtraRiskConfirmation(deviceId, packageName) && !systemAppWarningConfirmed) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument,
                                 QStringLiteral("Sistem veya türü belirsiz uygulamayı devre dışı bırakmak için ek onay gereklidir."));
    }
    IAppManagementAdapter *adapter = nullptr;
    QString endpointId;
    const DeviceError err = resolveReadyAdapterAndEndpoint(deviceId, &adapter, &endpointId);
    if (!err.isOk()) return err;
    if (!adapter->capabilities().disableApp) {
        return DeviceError::make(DeviceErrorCode::UnsupportedCapability,
                                 QStringLiteral("%1 platformunda uygulama devre dışı bırakma desteklenmiyor.")
                                     .arg(adapter->capabilities().platformName));
    }

    adapter->disableApp(deviceId, endpointId, packageName, [this](const AppOperationResult &res) {
        emit operationCompleted(res);
    });
    return DeviceError::ok();
}

DeviceError AppManager::installApk(const QString &deviceId,
                                   const QString &apkPath,
                                   bool userConfirmed)
{
    if (!userConfirmed) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument,
                                 QStringLiteral("Uygulama yükleme işlemi kullanıcı onayı gerektirir."));
    }
    IAppManagementAdapter *adapter = nullptr;
    QString endpointId;
    const DeviceError err = resolveReadyAdapterAndEndpoint(deviceId, &adapter, &endpointId);
    if (!err.isOk()) return err;
    if (!adapter->capabilities().installApp) {
        return DeviceError::make(DeviceErrorCode::UnsupportedCapability,
                                 QStringLiteral("Bu platformda uygulama yükleme desteklenmiyor."));
    }

    const ApkInspectionResult pkg = (adapter->capabilities().platformName == QStringLiteral("iOS"))
        ? IOSAppManagementAdapter::inspectIpaFile(apkPath)
        : inspectApkFile(apkPath);
    if (!pkg.valid) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, pkg.errorMessage);
    }

    adapter->installApk(deviceId, endpointId, pkg.canonicalPath, [this](const AppOperationResult &res) {
        emit operationCompleted(res);
    });
    return DeviceError::ok();
}

QList<AppOperationResult> AppManager::uninstallAppBatch(const QStringList &deviceIds,
                                                        const QString &packageName,
                                                        bool userConfirmed)
{
    QList<AppOperationResult> results;
    for (const QString &devId : deviceIds) {
        const DeviceError err = uninstallApp(devId, packageName, userConfirmed, false);
        results.append({devId, packageName, QStringLiteral("uninstall"), err.isOk(), err.message});
    }
    return results;
}

} // namespace zethropol::devicecenter
