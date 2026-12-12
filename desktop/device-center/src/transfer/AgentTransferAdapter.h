#pragma once

#include "agent/AgentTransferSession.h"
#include "transfer/ITransferAdapter.h"

#include <functional>

namespace zethropol::devicecenter {

/**
 * ITransferAdapter implementation bridging TransferManager to AgentTransferSession
 * over the existing Stage 1.5 TLS 1.3 + P-256 WebSocket session.
 * Does NOT affect CliTransferAdapter or KDE Connect transfers.
 */
class AgentTransferAdapter : public ITransferAdapter {
    Q_OBJECT

public:
    using ActiveConnSessionProvider = std::function<QByteArray(const QString &targetDeviceId)>;
    using PeerDeviceIdProvider = std::function<QString(const QString &targetDeviceId)>;

    explicit AgentTransferAdapter(agent::AgentTransferSession *session,
                                  ActiveConnSessionProvider connSessionProvider,
                                  QObject *parent = nullptr,
                                  PeerDeviceIdProvider peerDeviceIdProvider = {});

    TransportType transportType() const noexcept override { return TransportType::Tailscale; }
    bool supportsResume() const noexcept override { return true; }
    bool isBusy() const noexcept override;
    bool receiverDecidesFileTransferPermission() const noexcept override { return true; }

    void startSend(const TransferItem &item,
                   int timeoutMs,
                   CompletionCallback callback) override;
    void cancel() override;

    bool pause();
    bool resume();

private:
    agent::AgentTransferSession *m_session = nullptr;
    ActiveConnSessionProvider m_connSessionProvider;
    PeerDeviceIdProvider m_peerDeviceIdProvider;
    CompletionCallback m_activeCallback;
    QByteArray m_activeTransferId;
};

} // namespace zethropol::devicecenter
