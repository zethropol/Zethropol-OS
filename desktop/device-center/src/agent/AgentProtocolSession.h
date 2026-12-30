#pragma once

#include "agent/AgentCrypto.h"
#include "agent/AgentIdentityStore.h"
#include "core/DeviceTypes.h"

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QStringList>

namespace zethropol::devicecenter::agent {

enum class AgentPeerTrustState {
    Untrusted,
    PendingTrust,
    Trusted,
    Revoked,
    Expired
};

struct AgentPairedPeer {
    QString clientDeviceId;
    QByteArray clientPubKeySpkiDer;
    AgentPeerTrustState trustState = AgentPeerTrustState::Untrusted;
    bool permissionsActive = false;
    QByteArray pendingSessionId;
    QByteArray pendingT2Hash;
    qint64 pendingTrustExpiresAtEpoch = 0;
    quint64 allowedCapabilitiesDesktopToAndroid = 0;
    quint64 allowedCapabilitiesAndroidToDesktop = 0;
};

struct AgentQrInvitation {
    QByteArray sessionId;
    QByteArray qrSecret;
    QByteArray invitationNonce;
    qint64 expiresAtEpoch = 0;
    QString qrUri;
};

enum class ServerPairingStage {
    Idle,
    InvitationActive,
    HelloAcked,
    ProofAcked,
    SasPending,
    UserConfirming,
    PendingTrust,
    TrustedAwaitingFinalAck,
    TrustedActive,
    Aborted
};

/**
 * Server-side Stage 1.5 pairing, PendingTrust recovery, SessionAuth, AuthReady,
 * CapabilityRevokedNotice, and CertRotationNotice protocol controller.
 */
class AgentProtocolSession {
public:
    AgentProtocolSession(const QString &serverDeviceId,
                         const AgentIdentityStore *identityStore,
                         const QByteArray &serverCertSha256Pin);
    ~AgentProtocolSession();

    static constexpr qint64 kMaxQrTtlSeconds = 120;
    static constexpr qint64 kPendingTrustTtlSeconds = 24 * 3600;
    static constexpr quint64 kCapFileTransferBit = 0x01ULL;
    static constexpr quint64 kCapNotificationsBit = 0x02ULL;
    static constexpr quint64 kCapDeviceInfoBit = 0x04ULL;
    static constexpr quint64 kCapAppManagementBit = 0x08ULL;
    static constexpr quint64 kCapRemoteControlBit = 0x10ULL;

    AgentQrInvitation createQrInvitation(const QStringList &endpoints,
                                         quint64 capabilities,
                                         qint64 nowEpochSeconds);

    ServerPairingStage pairingStage() const { return m_stage; }
    QString sasCode() const { return m_sasCode; }
    QByteArray t2Hash() const { return m_t2Hash; }
    QByteArray sasTag() const { return m_sasTag; }
    QString serverDeviceId() const { return m_serverDeviceId; }
    QByteArray serverPublicKeySpkiDer() const { return m_identityStore ? m_identityStore->publicKeySpkiDer() : QByteArray(); }
    QString activeClientDeviceId() const { return m_activeClientId; }
    QByteArray activeSessionId() const { return m_invitation.sessionId; }
    const AgentQrInvitation &activeQrInvitation() const { return m_invitation; }

    DeviceError handlePairHello(quint32 clientMsgId,
                                const QByteArray &sessionId,
                                const QString &clientDeviceId,
                                const QByteArray &clientNonce,
                                const QByteArray &clientPubKeySpki,
                                qint64 nowEpochSeconds,
                                QByteArray *outServerNonce);

    DeviceError handlePairProof(quint32 clientMsgId,
                                const QByteArray &clientQrHmac,
                                QByteArray *outServerQrHmac);

    DeviceError handlePairAuth(quint32 clientMsgId,
                               const QByteArray &clientSignatureDer,
                               QByteArray *outServerSignatureDer,
                               QByteArray *outSasTag);

    DeviceError submitLocalUserConfirmation(bool approved);
    DeviceError handleRemoteUserConfirmation(quint32 clientMsgId,
                                             const QString &approverDeviceId,
                                             const QString &peerDeviceId,
                                             const QByteArray &transcriptHash,
                                             const QByteArray &receivedSasTag,
                                             bool approved,
                                             qint64 nowEpochSeconds);

    DeviceError handlePairCompleteAck(quint32 clientMsgId,
                                      const QByteArray &transcriptHash,
                                      bool ack,
                                      qint64 nowEpochSeconds);

    DeviceError handlePairFinalizedAck(quint32 clientMsgId,
                                       const QByteArray &transcriptHash,
                                       bool ack);

    DeviceError handlePairFinalizeSync(const QByteArray &sessionId,
                                       const QString &clientDeviceId,
                                       const QByteArray &transcriptHash,
                                       const QByteArray &clientSignatureDer,
                                       qint64 nowEpochSeconds);

    /// Per-connection SessionHello/SessionAuth verification
    DeviceError restoreTrustedPeer(const QString &clientDeviceId,
                                   const QByteArray &clientPubKeySpkiDer,
                                   quint64 allowedDesktopToAndroid = 0ULL,
                                   quint64 allowedAndroidToDesktop = 0ULL);
    DeviceError verifyClientSessionAuth(const QString &clientDeviceId,
                                        const QByteArray &serverConnNonce,
                                        const QByteArray &clientConnNonce,
                                        const QByteArray &clientSignatureDer,
                                        QByteArray *outConnSessionId,
                                        QByteArray *outServerSignatureDer);
    void invalidateConnectionSession(const QByteArray &connSessionId);

    /// Per-session AuthReady & Capability revocation
    DeviceError handleAuthReadyRequest(quint32 direction,
                                       const QByteArray &connSessionId,
                                       quint64 requestId,
                                       const QString &senderDeviceId,
                                       const QString &receiverDeviceId,
                                       quint64 requestedCapabilities,
                                       QByteArray *outRequestDigest,
                                       quint64 *outGrantedCapabilities,
                                       bool *outReady);

    DeviceError revokeCapabilityForSession(const QByteArray &connSessionId, quint32 direction, quint64 capabilityBit);
    bool hasActiveTrustedSession(const QString &clientDeviceId,
                                 const QByteArray &connSessionId) const;
    bool canExecuteIncomingOperation(const QString &clientDeviceId,
                                     const QByteArray &connSessionId,
                                     quint32 direction,
                                     quint64 capabilityBit) const;

    /// Signed CertRotationNotice generation using persistent P-256 identity key
    DeviceError createSignedCertRotationNotice(quint64 rotationSeq,
                                               const QByteArray &oldPin,
                                               const QByteArray &newPin,
                                               quint64 validFromEpoch,
                                               quint64 validUntilEpoch,
                                               QByteArray *outSignatureDer) const;

    void setPeerCapabilityPolicy(const QString &clientDeviceId, quint64 desktopToAndroid, quint64 androidToDesktop);
    void revokePeerTrust(const QString &clientDeviceId);
    const AgentPairedPeer *peer(const QString &clientDeviceId) const;
    void abortPairing();

private:
    bool acceptClientMsgId(quint32 msgId);

    QString m_serverDeviceId;
    const AgentIdentityStore *m_identityStore = nullptr;
    QByteArray m_serverCertSha256Pin;

    ServerPairingStage m_stage = ServerPairingStage::Idle;
    quint32 m_lastClientMsgId = 0;
    AgentQrInvitation m_invitation;
    QString m_activeClientId;
    QByteArray m_clientNonce;
    QByteArray m_serverNonce;
    QByteArray m_clientSpki;
    QByteArray m_t1Hash;
    QByteArray m_clientQrHmac;
    QByteArray m_serverQrHmac;
    QByteArray m_t2Hash;
    QString m_sasCode;
    QByteArray m_sasTag;
    bool m_localApproved = false;
    bool m_remoteApproved = false;

    QHash<QString, QByteArray> m_activeSessionsByPeer;
    QHash<QString, AgentPairedPeer> m_peers;
    QHash<QByteArray, QHash<quint32, quint64>> m_revokedMasksBySession;
};

} // namespace zethropol::devicecenter::agent
