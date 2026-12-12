#pragma once

#include "agent/AgentProtocolSession.h"
#include "agent/TransferProtocolValidator.h"
#include "zethropol_agent_transfer_v1.pb.h"

#include <QByteArray>
#include <QFile>
#include <QObject>
#include <QString>
#include <QTimer>
#include <functional>

namespace zethropol::devicecenter::agent {

/**
 * Bidirectional chunked file transfer engine (Stage 2.5.2) over the existing
 * Stage 1.5 TLS 1.3 + P-256 WebSocket session (zethropol_agent_transfer_v1.proto).
 *
 * Security invariants:
 * - Requires AgentProtocolSession::canExecuteIncomingOperation() (Trusted + active conn_session_id
 *   + AuthReady + Capability::FileTransfer).
 * - Enforces basename-only paths, symlink protection (O_NOFOLLOW/lstat), disk space check,
 *   overwrite confirmation, and full-file SHA-256 verification before atomic rename.
 * - Max 1 active transfer per device, 64 KiB chunks, 128 KiB wire frame cap, window-credit backpressure.
 */
class AgentTransferSession : public QObject {
    Q_OBJECT

public:
    struct CompletedIncomingTransferInfo {
        QByteArray transferId;
        QString peerDeviceId;
        QString fileName;
        QString finalPath;
        quint64 totalBytes = 0;
        QString sha256Hex;
        bool valid = false;
    };

    static constexpr quint64 kCapFileTransferBit = 0x01ULL;
    static constexpr int kMaxAckRetries = 3;

    using SendEnvelopeFn = std::function<bool(const QString &peerDeviceId, const QByteArray &serializedEnvelope)>;

    /// Resolves the incoming file receive base directory:
    /// 1) Explicit user-configured defaultDownloadDir (preserved verbatim)
    /// 2) System QStandardPaths::DownloadLocation, unless it equals HOME
    /// 3) Fallback to <HOME>/Downloads
    static QString resolveReceiveBaseDir(const QString &configuredDefaultDownloadDir,
                                         const QString &systemDownloadLocation,
                                         const QString &homePath);

    explicit AgentTransferSession(AgentProtocolSession *protocolSession,
                                  const QString &receiveBaseDir,
                                  SendEnvelopeFn sendFn,
                                  QObject *parent = nullptr);
    ~AgentTransferSession() override;

    bool hasActiveTransfer() const noexcept { return m_active; }
    bool isOutboundTransfer() const noexcept { return m_active && m_isOutbound; }
    QByteArray activeTransferId() const { return m_transferId; }
    QString activePeerDeviceId() const { return m_peerDeviceId; }
    QString receiveBaseDir() const { return m_receiveBaseDir; }
    void setReceiveBaseDir(const QString &receiveBaseDir);
    CompletedIncomingTransferInfo lastCompletedIncomingInfo() const { return m_lastCompletedIncoming; }
    bool isPaused() const noexcept { return m_paused; }
    quint64 transferredBytes() const noexcept { return m_transferredBytes; }
    quint64 totalBytes() const noexcept { return m_totalBytes; }

    void setAckTimeoutMs(int ms);
    void setSimulatedAvailableDiskBytes(qint64 bytes); // < 0 uses real QStorageInfo

    /// Process an incoming serialized TransferEnvelope binary frame.
    bool handleIncomingFrame(const QString &clientDeviceId,
                             const QByteArray &rawFrame);

    /// Start an outbound Desktop -> Android file transfer.
    bool startOutboundTransfer(const QString &peerDeviceId,
                               const QByteArray &transferId,
                               const QByteArray &connSessionId,
                               const QString &localFilePath,
                               const QString &remoteFileName,
                               bool overwriteRequested);

    bool pauseTransfer();
    bool resumeTransfer();
    bool cancelTransfer();
    /// Immediately terminates an active INBOUND (Android -> Linux) transfer for peerDeviceId
    /// when Linux file transfer permission is revoked, sending TRANSFER_REJECT_PERMISSION_DENIED
    /// and cleaning up .part/.part.meta without affecting outbound transfers or other devices.
    bool rejectActiveIncomingPermissionDenied(const QString &peerDeviceId);
    void onConnectionLost(const QString &clientDeviceId = QString());

signals:
    void transferProgress(const QByteArray &transferId, quint64 transferred, quint64 total);
    void transferCompleted(const QByteArray &transferId, const QString &finalPath);
    void transferFailed(const QByteArray &transferId, const QString &reason);
    void transferCancelled(const QByteArray &transferId);

private:
    bool handleOffer(const QString &clientDeviceId,
                     const QByteArray &connSessionId,
                     const zethropol::agent::transfer::v1::TransferOffer &offer);
    bool handleAccept(const zethropol::agent::transfer::v1::TransferAccept &accept);
    bool handleReject(const zethropol::agent::transfer::v1::TransferReject &reject);
    bool handleChunk(const zethropol::agent::transfer::v1::TransferChunk &chunk);
    bool handleChunkAck(const zethropol::agent::transfer::v1::TransferChunkAck &ack);
    bool handleControl(const zethropol::agent::transfer::v1::TransferControl &ctrl);
    bool handleComplete(const zethropol::agent::transfer::v1::TransferComplete &comp);
    bool handleVerifyAck(const zethropol::agent::transfer::v1::TransferVerifyAck &ack);

    void sendNextOutboundChunks();
    void sendReject(const QString &targetPeerDeviceId,
                    const QByteArray &transferId,
                    const QByteArray &connSessionId,
                    zethropol::agent::transfer::v1::TransferRejectReason reason,
                    const QString &detailCode);
    bool sendEnvelope(zethropol::agent::transfer::v1::TransferEnvelope &env);

    QString partFilePath(const QByteArray &transferId) const;
    QString metaFilePath(const QByteArray &transferId) const;
    bool writeResumeMetadata() const;
    bool verifyResumeMetadata(const QString &clientDeviceId,
                              const zethropol::agent::transfer::v1::TransferOffer &offer,
                              quint64 *resumeOffsetOut) const;
    static QByteArray computeFileSha256(const QString &filePath);
    static bool isSymlinkPath(const QString &path);
    void cleanupActiveState(bool removePartFiles);

    AgentProtocolSession *m_proto = nullptr;
    QString m_receiveBaseDir;
    SendEnvelopeFn m_sendFn;

    bool m_active = false;
    bool m_isOutbound = false;
    bool m_awaitingAccept = false;
    bool m_paused = false;
    bool m_overwriteRequested = false;
    QByteArray m_transferId;
    QByteArray m_connSessionId;
    QString m_peerDeviceId;
    QString m_fileName;
    QString m_localSourcePath;
    QByteArray m_expectedSha256;
    quint64 m_totalBytes = 0;
    quint64 m_transferredBytes = 0;
    quint32 m_chunkSize = TransferProtocolValidator::kDefaultChunkSize;
    quint64 m_nextMsgSeq = 0;
    quint64 m_nextChunkIndex = 0;
    quint32 m_windowCredits = 0;
    int m_inFlightChunks = 0;
    int m_ackRetryCount = 0;
    int m_ackTimeoutMs = TransferProtocolValidator::kAckTimeoutMs;
    qint64 m_simulatedDiskBytes = -1;
    CompletedIncomingTransferInfo m_lastCompletedIncoming;

    QFile m_partFile;
    QFile m_sourceFile;
    QTimer m_ackTimer;
};

} // namespace zethropol::devicecenter::agent
