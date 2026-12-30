#pragma once

#include "agent/AgentProtocolSession.h"
#include "agent/AgentTlsServer.h"
#include "agent/AgentTransferSession.h"
#include "core/DeviceRegistry.h"
#include "notifications/NotificationService.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QWebSocket>

namespace zethropol::devicecenter::agent {

/**
 * Connects AgentTlsServer binary WebSocket frames to Protobuf PairingEnvelope parsing,
 * routes validated messages to AgentProtocolSession, persists trust transitions to
 * DeviceRegistry, and records security audit events (without ever logging secrets).
 */
class AgentWireDispatcher : public QObject {
    Q_OBJECT

public:
    static constexpr int kMaxWireFrameBytes = 131072;    // 128 KiB (supports 64 KiB transfer chunks + envelope overhead)
    static constexpr int kMaxPairingFrameBytes = 65536;  // 64 KiB cap preserved for pairing/session messages

    AgentWireDispatcher(AgentTlsServer *server,
                        AgentProtocolSession *protocolSession,
                        DeviceRegistry *registry,
                        NotificationService *notificationService = nullptr,
                        QObject *parent = nullptr);

    /// Restores previously persisted Trusted / PendingPairing peers from DeviceRegistry on startup.
    int restorePeersFromRegistry();

    /// Computes protocol capability bitmask from persisted DevicePermissionSet (fail-closed for file transfer).
    static quint64 capabilityMaskFromPermissions(const DevicePermissionSet &perms);

    /// Records a security audit event (never contains private keys, QR secrets, or session secrets).
    void recordAuditEvent(const QString &deviceId,
                          const QString &title,
                          const QString &description,
                          NotificationSeverity severity = NotificationSeverity::Information);

    /// Persists a finalized Trusted peer into DeviceRegistry without overwriting unrelated devices.
    DeviceError persistPeerTrust(const QString &clientDeviceId, bool isFinalTrusted);

    /// Submits local desktop user's SAS approval/rejection and drives PairUserConfirmation / PairComplete.
    bool submitLocalSasConfirmation(bool approved);

    /// Initiates a fresh SessionHello (server_device_id + 32-byte server_conn_nonce) on a connected socket.
    bool sendSessionHello(QWebSocket *socket);

    /// Binds a non-owning guarded AgentTransferSession for TransferEnvelope routing.
    void setTransferSession(AgentTransferSession *session);

    /// Wraps a serialized TransferEnvelope inside PairingEnvelope(35) and sends it to the active authenticated socket.
    bool sendTransferEnvelopeForClient(const QString &clientDeviceId, const QByteArray &serializedTransferEnv);

    /// Sends a DeviceInfoRequest (PairingEnvelope field 36) to an active authenticated peer.
    bool sendDeviceInfoRequestForClient(const QString &clientDeviceId);

    /// Wraps a serialized AppManagementEnvelope inside PairingEnvelope(38) and sends it to the active authenticated socket.
    bool sendAppManagementEnvelopeForClient(const QString &clientDeviceId, const QByteArray &serializedAppMgmtEnv);

    /// Wraps a serialized RemoteControlEnvelope inside PairingEnvelope(39) and sends it to the active authenticated socket.
    bool sendRemoteControlEnvelopeForClient(const QString &clientDeviceId, const QByteArray &serializedCtrlEnv);

    /// Returns true if clientDeviceId currently has an authenticated TLS+P-256 WebSocket session.
    bool hasAuthenticatedSessionForClient(const QString &clientDeviceId) const;

    /// Returns the active 16-byte conn_session_id for clientDeviceId, or empty if not authenticated.
    QByteArray activeConnSessionIdForClient(const QString &clientDeviceId) const;

    /// Sends a CapabilityRevokedNotice (PairingEnvelope field 34) to an active authenticated peer.
    bool sendCapabilityRevokedNoticeForClient(const QString &clientDeviceId,
                                              quint32 affectedDirection,
                                              quint64 revokedCapabilities);

    /// Maps a verified client_device_id to its persisted DeviceRegistry deviceId (if any).
    QString findRegistryDeviceIdForClient(const QString &clientDeviceId) const;

    static QString sanitizeDeviceName(const QString &rawName);

signals:
    void pairingSasReady(const QString &sasCode);
    void peerFinalizedTrusted(const QString &clientDeviceId);
    void sessionAuthenticated(const QString &clientDeviceId, const QByteArray &connSessionId);
    void sessionAuthorized(const QString &clientDeviceId, const QByteArray &connSessionId);
    void sessionDisconnected(const QString &clientDeviceId, const QByteArray &connSessionId);
    void wireProtocolError(const QString &reason);
    void deviceInfoEnvelopeReceived(const QString &clientDeviceId, const QByteArray &serializedDeviceInfoEnv);
    void notificationEnvelopeReceived(const QString &clientDeviceId, const QByteArray &serializedNotificationEnv);
    void appManagementEnvelopeReceived(const QString &clientDeviceId, const QByteArray &serializedAppMgmtEnv);
    void remoteControlEnvelopeReceived(const QString &clientDeviceId, const QByteArray &serializedCtrlEnv);
    void capabilityRevokedByPeer(const QString &clientDeviceId, quint32 direction, quint64 revokedCapabilities);

private:
    enum class SocketSessionStage {
        None,
        HelloSent,
        HelloAcked,
        Authenticated
    };

    struct SocketSessionState {
        SocketSessionStage stage = SocketSessionStage::None;
        QByteArray serverConnNonce;
        QByteArray clientConnNonce;
        QString clientDeviceId;
        QString clientDeviceName;
        QByteArray connSessionId;
        quint32 lastClientMsgId = 0;
        quint64 lastDeviceInfoSeq = 0;
        quint64 lastNotificationSeq = 0;
        quint64 lastAppManagementSeq = 0;
        quint64 lastRemoteControlSeq = 0;
    };

    void onBinaryFrame(QWebSocket *socket, const QByteArray &frame);
    void sendAbortAndClose(QWebSocket *socket, const QByteArray &sessionId, int errorCode, const QString &detailCode);
    void sendEnvelope(QWebSocket *socket, const QByteArray &serialized);
    void sendPairCompleteIfReady(QWebSocket *socket);
    void applyVerifiedDeviceName(const QString &clientDeviceId, const QString &sanitizedName);

    AgentTlsServer *m_server = nullptr;
    AgentProtocolSession *m_proto = nullptr;
    DeviceRegistry *m_registry = nullptr;
    NotificationService *m_notifications = nullptr;
    QPointer<AgentTransferSession> m_transferSession;
    QWebSocket *m_activePairingSocket = nullptr;
    QHash<QWebSocket *, quint32> m_serverMsgIds;
    QHash<QWebSocket *, SocketSessionState> m_socketSessions;
    QHash<QString, QString> m_pendingClientNames;
};

} // namespace zethropol::devicecenter::agent
