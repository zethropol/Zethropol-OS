#include "agent/AgentConnectionAdapter.h"

namespace zethropol::devicecenter::agent {

AgentConnectionAdapter::AgentConnectionAdapter(AgentTlsServer *server, QObject *parent)
    : IConnectionAdapter(parent)
    , m_server(server)
{
    m_state = (m_server && m_server->isListening()) ? AdapterState::Available : AdapterState::DaemonStopped;
}

void AgentConnectionAdapter::startDiscovery(int)
{
    const AdapterState next = (m_server && m_server->isListening())
        ? AdapterState::Available
        : AdapterState::DaemonStopped;
    if (m_state != next) {
        m_state = next;
        emit stateChanged(transportType(), m_state);
    }
    AdapterDiscoveryResult res;
    res.transport = transportType();
    res.adapterState = m_state;
    emit discoveryFinished(res);
}

void AgentConnectionAdapter::cancel()
{
    // Passive TLS server listener does not spawn external CLI discovery processes.
}

} // namespace zethropol::devicecenter::agent
