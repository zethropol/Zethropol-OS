#include "storage/StorageManager.h"

#include "transfer/TransferManager.h"

#include <algorithm>

namespace zethropol::devicecenter {

StorageManager::StorageManager(DeviceRegistry *registry,
                               ConnectionManager *connectionManager,
                               QObject *parent)
    : QObject(parent)
    , m_registry(registry)
    , m_connectionManager(connectionManager)
{
    m_adapters.insert(DevicePlatform::Android, new AndroidStorageAdapter(nullptr, this));
    m_adapters.insert(DevicePlatform::IOS, new IOSStorageAdapter(nullptr, this));
}

void StorageManager::registerAdapter(DevicePlatform platform, IStorageAdapter *adapter)
{
    if (adapter) {
        m_adapters.insert(platform, adapter);
    }
}

IStorageAdapter *StorageManager::adapterForPlatform(DevicePlatform platform) const
{
    return m_adapters.value(platform, nullptr);
}

StorageCapabilities StorageManager::capabilitiesForDevice(const QString &deviceId) const
{
    if (!m_registry) return {};
    const auto rec = m_registry->findByDeviceId(deviceId);
    if (!rec.has_value() || rec->platform == DevicePlatform::Unknown) return {};
    if (IStorageAdapter *ad = adapterForPlatform(rec->platform)) {
        return ad->capabilities();
    }
    return {};
}

DeviceError StorageManager::resolveReadyAdapterAndEndpoint(const QString &deviceId,
                                                           IStorageAdapter **adapterOut,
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
        return DeviceError::make(DeviceErrorCode::UnsupportedCapability,
                                 QStringLiteral("Cihaz işletim sistemi bilinmiyor; depolama yönetimi desteklenmiyor."));
    }
    IStorageAdapter *adapter = adapterForPlatform(recOpt->platform);
    if (!adapter) {
        return DeviceError::make(DeviceErrorCode::UnsupportedCapability,
                                 QStringLiteral("Bu platform için depolama adaptörü bulunmuyor."));
    }
    if (recOpt->trustState != TrustState::Trusted) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed,
                                 QStringLiteral("Güvenilir olmayan cihazda depolama erişimi engellendi."));
    }

    QString endpointId;
    if (recOpt->platform == DevicePlatform::Android) {
        for (const DeviceConnectionInfo &c : recOpt->connections) {
            if (c.transport == TransportType::Adb && c.enabled && !c.transportDeviceId.isEmpty()) {
                endpointId = c.transportDeviceId;
                break;
            }
        }
        if (endpointId.isEmpty()) {
            return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("ADB bağlantısı tanımlı değil."));
        }
        if (m_connectionManager && m_connectionManager->transportStatus(deviceId, TransportType::Adb).state != ConnectionState::Connected) {
            return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Android cihaz çevrimdışı veya yetkisiz."));
        }
    } else if (recOpt->platform == DevicePlatform::IOS) {
        for (const DeviceConnectionInfo &c : recOpt->connections) {
            if (c.enabled && !c.transportDeviceId.isEmpty()) {
                endpointId = c.transportDeviceId;
                break;
            }
        }
        if (endpointId.isEmpty()) {
            return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("iOS USB bağlantısı tanımlı değil."));
        }
    }

    if (adapterOut) *adapterOut = adapter;
    if (endpointIdOut) *endpointIdOut = endpointId;
    return DeviceError::ok();
}

void StorageManager::refreshSummary(const QString &deviceId)
{
    IStorageAdapter *adapter = nullptr;
    QString endpointId;
    const DeviceError err = resolveReadyAdapterAndEndpoint(deviceId, &adapter, &endpointId);
    if (!err.isOk()) {
        emit storageError(deviceId, err.message);
        return;
    }
    adapter->fetchSummary(deviceId, endpointId, [this, deviceId](const StorageSummaryResult &res) {
        if (!res.success) {
            emit storageError(deviceId, res.errorMessage);
            return;
        }
        m_summaries.insert(deviceId, res.summary);
        emit summaryUpdated(deviceId);
    });
}

void StorageManager::refreshFiles(const QString &deviceId, const QString &directoryPath)
{
    const DeviceError pathErr = TransferManager::validateSafePath(directoryPath, false);
    if (!pathErr.isOk()) {
        emit storageError(deviceId, pathErr.message);
        return;
    }
    IStorageAdapter *adapter = nullptr;
    QString endpointId;
    const DeviceError err = resolveReadyAdapterAndEndpoint(deviceId, &adapter, &endpointId);
    if (!err.isOk()) {
        emit storageError(deviceId, err.message);
        return;
    }
    if (!adapter->capabilities().canListFiles) {
        emit storageError(deviceId, QStringLiteral("Bu platformda dosya listeleme desteklenmiyor."));
        return;
    }
    adapter->listFiles(deviceId, endpointId, directoryPath, [this, deviceId](const StorageFileListResult &res) {
        if (!res.success) {
            emit storageError(deviceId, res.errorMessage);
            return;
        }
        m_files.insert(deviceId, res.entries);
        emit filesUpdated(deviceId);
    });
}

StorageSummary StorageManager::summaryForDevice(const QString &deviceId) const
{
    StorageSummary s = m_summaries.value(deviceId);
    if (s.deviceId.isEmpty()) {
        s.deviceId = deviceId;
    }
    if (m_connectionManager && m_summaries.contains(deviceId)) {
        const bool connected = m_connectionManager->deviceConnectionState(deviceId) == ConnectionState::Connected;
        s.isStale = !connected;
    }
    return s;
}

QList<StorageFileEntry> StorageManager::filesForDevice(const QString &deviceId,
                                                       const QString &categoryFilter,
                                                       qint64 minSizeBytes) const
{
    const QString cat = categoryFilter.trimmed().toLower();
    QList<StorageFileEntry> out;
    for (const StorageFileEntry &e : m_files.value(deviceId)) {
        if (!cat.isEmpty() && cat != QStringLiteral("all") && e.category != cat) continue;
        if (minSizeBytes > 0 && e.sizeBytes < minSizeBytes) continue;
        out.append(e);
    }
    std::sort(out.begin(), out.end(), [](const StorageFileEntry &a, const StorageFileEntry &b) {
        return a.sizeBytes > b.sizeBytes;
    });
    return out;
}

QList<CleanupSuggestion> StorageManager::cleanupSuggestions(const QString &deviceId,
                                                            qint64 largeFileThresholdBytes) const
{
    QList<CleanupSuggestion> out;
    for (const StorageFileEntry &e : m_files.value(deviceId)) {
        if (e.isDir || e.isSystemProtected || e.sizeBytes <= 0) continue;
        if (e.category == QStringLiteral("temp")) {
            out.append({e.path, e.sizeBytes, QStringLiteral("Geçici dosya")});
        } else if (e.sizeBytes >= largeFileThresholdBytes) {
            out.append({e.path, e.sizeBytes, QStringLiteral("Büyük dosya")});
        }
    }
    return out;
}

DeviceError StorageManager::deleteUserFile(const QString &deviceId,
                                           const QString &filePath,
                                           bool userConfirmed)
{
    if (!userConfirmed) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument,
                                 QStringLiteral("Dosya silme işlemi açık kullanıcı onayı gerektirir (geri alınamayabilir)."));
    }
    const DeviceError pathErr = TransferManager::validateSafePath(filePath, false);
    if (!pathErr.isOk()) return pathErr;

    const QString clean = filePath.trimmed();
    if (!clean.startsWith(QStringLiteral("/sdcard/"))) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument,
                                 QStringLiteral("Sistem veya korunan dizinlerdeki dosyalar silinemez."));
    }

    IStorageAdapter *adapter = nullptr;
    QString endpointId;
    const DeviceError err = resolveReadyAdapterAndEndpoint(deviceId, &adapter, &endpointId);
    if (!err.isOk()) return err;
    if (!adapter->capabilities().canDeleteUserFiles) {
        return DeviceError::make(DeviceErrorCode::UnsupportedCapability,
                                 QStringLiteral("Bu platformda dosya silme desteklenmiyor."));
    }

    adapter->deleteUserFile(deviceId, endpointId, clean, [this, deviceId](const StorageDeleteResult &res) {
        emit fileDeleted(deviceId, res.path, res.success, res.errorMessage);
    });
    return DeviceError::ok();
}

} // namespace zethropol::devicecenter
