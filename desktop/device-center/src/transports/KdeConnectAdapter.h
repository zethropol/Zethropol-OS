#pragma once

#include "transports/IConnectionAdapter.h"
#include "transports/IProcessRunner.h"

namespace zethropol::devicecenter {

class KdeConnectAdapter final : public IConnectionAdapter {
    Q_OBJECT

public:
    explicit KdeConnectAdapter(IProcessRunner *runner = nullptr, QObject *parent = nullptr);

    TransportType transportType() const noexcept override { return TransportType::KdeConnect; }
    AdapterState state() const noexcept override { return m_state; }
    bool isBusy() const noexcept override { return m_runner && m_runner->isRunning(); }

    void startDiscovery(int timeoutMs = 5000) override;
    void cancel() override;

    static QList<DiscoveredEndpoint> parseDevicesOutput(const QString &stdoutText);

private:
    void setState(AdapterState s);

    IProcessRunner *m_runner = nullptr;
    AdapterState m_state = AdapterState::Unknown;
    quint64 m_discoveryGeneration = 0;
    bool m_pendingRefresh = false;
    int m_pendingTimeoutMs = 5000;
};

} // namespace zethropol::devicecenter
