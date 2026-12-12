#include "performance/PerformanceManager.h"

namespace zethropol::devicecenter {

PerformanceManager::PerformanceManager(DeviceRegistry *registry,
                                       ConnectionManager *connectionManager,
                                       StorageManager *storageManager,
                                       QObject *parent)
    : QObject(parent)
    , m_registry(registry)
    , m_connectionManager(connectionManager)
    , m_storageManager(storageManager)
{
    m_adapters.insert(DevicePlatform::Android, new AndroidPerformanceAdapter(nullptr, this));
    m_adapters.insert(DevicePlatform::IOS, new IOSPerformanceAdapter(nullptr, this));

    if (m_connectionManager) {
        connect(m_connectionManager, &ConnectionManager::connectionStatusChanged,
                this, [this](const QString &deviceId, TransportType, ConnectionState newState) {
                    if (newState != ConnectionState::Connected) {
                        markDeviceSamplesStale(deviceId);
                    }
                });
    }
}

PerformanceManager::~PerformanceManager()
{
    cancelAll();
}

void PerformanceManager::registerAdapter(DevicePlatform platform, IPerformanceAdapter *adapter)
{
    if (adapter) {
        m_adapters.insert(platform, adapter);
    }
}

IPerformanceAdapter *PerformanceManager::adapterForPlatform(DevicePlatform platform) const
{
    return m_adapters.value(platform, nullptr);
}

PerformanceCapabilities PerformanceManager::capabilitiesForDevice(const QString &deviceId) const
{
    if (!m_registry) return {};
    const auto rec = m_registry->findByDeviceId(deviceId);
    if (!rec.has_value() || rec->platform == DevicePlatform::Unknown) return {};
    if (IPerformanceAdapter *ad = adapterForPlatform(rec->platform)) {
        return ad->capabilities();
    }
    return {};
}

void PerformanceManager::setThresholds(const PerformanceThresholds &thresholds)
{
    m_thresholds = thresholds;
}

void PerformanceManager::cancelAll()
{
    for (auto it = m_adapters.constBegin(); it != m_adapters.constEnd(); ++it) {
        if (it.value()) {
            it.value()->cancel();
        }
    }
}

void PerformanceManager::markDeviceSamplesStale(const QString &deviceId)
{
    auto it = m_samplesByDevice.find(deviceId);
    if (it == m_samplesByDevice.end() || it->isEmpty()) {
        return;
    }
    it->last().isStale = true;
    emit sampleUpdated(deviceId);
}

void PerformanceManager::recordSample(const PerformanceSnapshot &snapshot)
{
    if (snapshot.deviceId.trimmed().isEmpty()) {
        return;
    }
    auto &list = m_samplesByDevice[snapshot.deviceId];
    list.append(snapshot);
    while (list.size() > kMaxSamplesPerDevice) {
        list.removeFirst();
    }
    emit sampleUpdated(snapshot.deviceId);
}

DeviceError PerformanceManager::resolveReadyAdapterAndEndpoint(const QString &deviceId,
                                                               IPerformanceAdapter **adapterOut,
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
                                 QStringLiteral("Cihaz işletim sistemi bilinmiyor; performans izleme desteklenmiyor."));
    }
    IPerformanceAdapter *adapter = adapterForPlatform(recOpt->platform);
    if (!adapter) {
        return DeviceError::make(DeviceErrorCode::UnsupportedCapability,
                                 QStringLiteral("Bu platform için performans adaptörü bulunmuyor."));
    }
    if (recOpt->trustState != TrustState::Trusted) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed,
                                 QStringLiteral("Güvenilir olmayan cihazda performans izleme engellendi."));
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

DeviceError PerformanceManager::sampleNow(const QString &deviceId)
{
    IPerformanceAdapter *adapter = nullptr;
    QString endpointId;
    const DeviceError err = resolveReadyAdapterAndEndpoint(deviceId, &adapter, &endpointId);
    if (!err.isOk()) {
        emit performanceError(deviceId, err.message);
        return err;
    }

    adapter->fetchSnapshot(deviceId, endpointId, [this, deviceId](const PerformanceFetchResult &res) {
        if (!res.success) {
            emit performanceError(deviceId, res.errorMessage);
            return;
        }
        recordSample(res.snapshot);
    });
    return DeviceError::ok();
}

QList<PerformanceSnapshot> PerformanceManager::samplesForDevice(const QString &deviceId) const
{
    return m_samplesByDevice.value(deviceId);
}

PerformanceAnalysisResult PerformanceManager::analyzeDevice(const QString &deviceId) const
{
    const StorageSummary storageSum = m_storageManager
        ? m_storageManager->summaryForDevice(deviceId)
        : StorageSummary{};
    return PerformanceAnalyzer::analyze(deviceId, m_samplesByDevice.value(deviceId), storageSum, m_thresholds);
}

} // namespace zethropol::devicecenter
