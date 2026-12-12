#pragma once

#include "core/DeviceTypes.h"

#include <QList>
#include <QObject>
#include <QString>

namespace zethropol::devicecenter {

enum class AdapterState {
    Unknown,
    Available,
    MissingTool,
    DaemonStopped,
    Error
};

enum class DiscoveredDeviceState {
    Online,
    Offline,
    Unauthorized,
    Unknown
};

struct DiscoveredEndpoint {
    TransportType transport = TransportType::KdeConnect;
    QString transportDeviceId;
    QString displayName;
    QString endpointLabel; // e.g., IP, USB/Wi-Fi label
    DiscoveredDeviceState state = DiscoveredDeviceState::Unknown;
    int signalQualityPercent = -1; // -1 = unsupported/unknown
    bool isWireless = false;
    DevicePlatform platform = DevicePlatform::Unknown;
    QList<IdentityEvidence> identityEvidences;
};

struct AdapterDiscoveryResult {
    TransportType transport = TransportType::KdeConnect;
    AdapterState adapterState = AdapterState::Unknown;
    QList<DiscoveredEndpoint> endpoints;
    DeviceError error = DeviceError::ok();
    bool timedOut = false;
    bool cancelled = false;
};

/// Abstract, UI-independent connection adapter interface.
class IConnectionAdapter : public QObject {
    Q_OBJECT

public:
    explicit IConnectionAdapter(QObject *parent = nullptr) : QObject(parent) {}
    ~IConnectionAdapter() override = default;

    virtual TransportType transportType() const noexcept = 0;
    virtual AdapterState state() const noexcept = 0;
    virtual bool isBusy() const noexcept = 0;

    /// Asynchronous availability & device discovery with timeout.
    virtual void startDiscovery(int timeoutMs = 5000) = 0;
    /// Cancel any in-flight discovery process cleanly.
    virtual void cancel() = 0;

signals:
    void stateChanged(zethropol::devicecenter::TransportType transport,
                      zethropol::devicecenter::AdapterState newState);
    void discoveryFinished(const zethropol::devicecenter::AdapterDiscoveryResult &result);
};

} // namespace zethropol::devicecenter
