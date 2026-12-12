#pragma once

#include "core/DeviceRegistry.h"
#include "performance/AndroidPerformanceAdapter.h"
#include "performance/IOSPerformanceAdapter.h"
#include "performance/PerformanceAnalyzer.h"
#include "storage/StorageManager.h"
#include "transports/ConnectionManager.h"

#include <QHash>
#include <QObject>

namespace zethropol::devicecenter {

class PerformanceManager : public QObject {
    Q_OBJECT

public:
    static constexpr int kMaxSamplesPerDevice = 30;

    explicit PerformanceManager(DeviceRegistry *registry,
                                ConnectionManager *connectionManager,
                                StorageManager *storageManager = nullptr,
                                QObject *parent = nullptr);
    ~PerformanceManager() override;

    void registerAdapter(DevicePlatform platform, IPerformanceAdapter *adapter);
    IPerformanceAdapter *adapterForPlatform(DevicePlatform platform) const;
    PerformanceCapabilities capabilitiesForDevice(const QString &deviceId) const;

    void setThresholds(const PerformanceThresholds &thresholds);
    PerformanceThresholds thresholds() const { return m_thresholds; }

    DeviceError sampleNow(const QString &deviceId);
    void cancelAll();

    QList<PerformanceSnapshot> samplesForDevice(const QString &deviceId) const;
    PerformanceAnalysisResult analyzeDevice(const QString &deviceId) const;

    /// Helper for injecting a verified sample into the bounded ring buffer (max 30).
    void recordSample(const PerformanceSnapshot &snapshot);

signals:
    void sampleUpdated(const QString &deviceId);
    void performanceError(const QString &deviceId, const QString &message);

private:
    DeviceError resolveReadyAdapterAndEndpoint(const QString &deviceId,
                                               IPerformanceAdapter **adapterOut,
                                               QString *endpointIdOut) const;
    void markDeviceSamplesStale(const QString &deviceId);

    DeviceRegistry *m_registry = nullptr;
    ConnectionManager *m_connectionManager = nullptr;
    StorageManager *m_storageManager = nullptr;
    PerformanceThresholds m_thresholds;
    QHash<DevicePlatform, IPerformanceAdapter *> m_adapters;
    QHash<QString, QList<PerformanceSnapshot>> m_samplesByDevice;
};

} // namespace zethropol::devicecenter
