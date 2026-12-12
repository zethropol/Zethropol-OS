#pragma once

#include "agent/AgentTlsServer.h"
#include "transports/IConnectionAdapter.h"

namespace zethropol::devicecenter::agent {

/**
 * Non-intrusive connection adapter wrapping AgentTlsServer.
 * Preserves existing KDE Connect, Tailscale, ADB, and iOS adapters without modification.
 */
class AgentConnectionAdapter final : public IConnectionAdapter {
    Q_OBJECT

public:
    explicit AgentConnectionAdapter(AgentTlsServer *server, QObject *parent = nullptr);

    TransportType transportType() const noexcept override { return TransportType::Tailscale; }
    AdapterState state() const noexcept override { return m_state; }
    bool isBusy() const noexcept override { return false; }

    void startDiscovery(int timeoutMs = 5000) override;
    void cancel() override;

    AgentTlsServer *server() const { return m_server; }

private:
    AgentTlsServer *m_server = nullptr;
    AdapterState m_state = AdapterState::Unknown;
};

} // namespace zethropol::devicecenter::agent
