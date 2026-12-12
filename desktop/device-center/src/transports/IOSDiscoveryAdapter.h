#pragma once

#include "transports/IConnectionAdapter.h"
#include "transports/IProcessRunner.h"

namespace zethropol::devicecenter {

/// USB discovery adapter for iOS devices using libimobiledevice CLI tools
/// (idevice_id, ideviceinfo).
/// - Never assumes jailbreak or bypasses Apple trust dialog.
/// - Emits PlatformStable (ios_udid), NEVER TrustedUnique.
/// - Apple trust state is strictly separate from Device Center TrustState.
class IOSDiscoveryAdapter final : public IConnectionAdapter {
    Q_OBJECT

public:
    explicit IOSDiscoveryAdapter(IProcessRunner *runner = nullptr, QObject *parent = nullptr);

    TransportType transportType() const noexcept override { return TransportType::IosUsb; }
    AdapterState state() const noexcept override { return m_state; }
    bool isBusy() const noexcept override { return m_inFlight || (m_runner && m_runner->isRunning()); }

    void startDiscovery(int timeoutMs = 5000) override;
    void cancel() override;

    static QStringList parseUdidListOutput(const QString &stdoutText);
    static DiscoveredEndpoint parseIdeviceInfoOutput(const QString &udid,
                                                     const QString &stdoutText,
                                                     const QString &stderrText = QString());

private:
    void setState(AdapterState s);
    void fetchNextDeviceInfo(quint64 generation);

    IProcessRunner *m_runner = nullptr;
    AdapterState m_state = AdapterState::Unknown;
    quint64 m_discoveryGeneration = 0;
    bool m_inFlight = false;
    QString m_infoBin;
    int m_activeTimeoutMs = 5000;
    QStringList m_pendingUdids;
    QList<DiscoveredEndpoint> m_collectedEndpoints;
};

} // namespace zethropol::devicecenter
