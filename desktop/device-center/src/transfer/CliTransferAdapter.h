#pragma once

#include "transfer/ITransferAdapter.h"
#include "transports/IProcessRunner.h"

namespace zethropol::devicecenter {

/// Stream-based async CLI transfer adapter using existing system tools:
/// - KdeConnect: kdeconnect-cli --device <id> --share <localFile>
/// - Tailscale:  tailscale file cp <localFile> <targetIp>:
/// - Adb:        adb -s <serial> push <localFile> <remoteTarget>
/// Files are streamed directly by the CLI binary and NEVER loaded into RAM.
class CliTransferAdapter final : public ITransferAdapter {
    Q_OBJECT

public:
    explicit CliTransferAdapter(TransportType transport,
                                IProcessRunner *runner = nullptr,
                                QObject *parent = nullptr);

    TransportType transportType() const noexcept override { return m_transport; }
    bool supportsResume() const noexcept override { return false; }
    bool isBusy() const noexcept override { return m_runner && m_runner->isRunning(); }

    void startSend(const TransferItem &item,
                   int timeoutMs,
                   CompletionCallback callback) override;
    void cancel() override;

private:
    TransportType m_transport;
    IProcessRunner *m_runner = nullptr;
};

} // namespace zethropol::devicecenter
