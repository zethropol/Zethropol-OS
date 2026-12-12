#pragma once

#include <QByteArray>
#include <QString>
#include <QtGlobal>

namespace zethropol::devicecenter::agent {

/**
 * Deterministic canonical byte encoding per Stage 1.4.1-1.5.1.
 * Protobuf serialization bytes are NEVER used as cryptographic transcript inputs.
 */
class AgentCanonicalCodec {
public:
    static constexpr quint32 kProtocolVersionV1 = 1;
    static constexpr int kSessionIdBytes = 16;
    static constexpr int kInvitationNonceBytes = 16;
    static constexpr int kNonceBytes = 32;
    static constexpr int kHashBytes = 32;
    static constexpr int kP256SpkiDerBytes = 91;

    static bool isValidLowerUuidV4(const QString &uuid);

    static QByteArray u32Be(quint32 value);
    static QByteArray u64Be(quint64 value);
    static QByteArray lv(const QByteArray &bytes);

    static QByteArray buildT1(quint32 protocolVersion,
                              const QByteArray &sessionId,
                              const QByteArray &invitationNonce,
                              const QByteArray &serverCertSha256Pin,
                              const QString &serverDeviceId,
                              const QString &clientDeviceId,
                              const QByteArray &serverPubKeySpki,
                              const QByteArray &clientPubKeySpki,
                              const QByteArray &serverNonce,
                              const QByteArray &clientNonce);

    static QByteArray buildT2(const QByteArray &t1Hash,
                              const QByteArray &clientQrHmac,
                              const QByteArray &serverQrHmac);

    static QByteArray buildFinalizeInput(quint32 protocolVersion,
                                         const QByteArray &sessionId,
                                         const QString &clientDeviceId,
                                         const QString &serverDeviceId,
                                         const QByteArray &t2Hash);

    static QByteArray buildCertRotationInput(const QString &serverDeviceId,
                                             quint64 rotationSeq,
                                             const QByteArray &oldCertSha256Pin,
                                             const QByteArray &newCertSha256Pin,
                                             quint64 validFromEpoch,
                                             quint64 validUntilEpoch);

    static QByteArray buildConnContext(quint32 protocolVersion,
                                       const QByteArray &serverCertSha256Pin,
                                       const QString &serverDeviceId,
                                       const QString &clientDeviceId,
                                       const QByteArray &serverConnNonce,
                                       const QByteArray &clientConnNonce);

    static QByteArray buildAuthReadyRequestBytes(const QByteArray &connSessionId,
                                                 quint32 direction,
                                                 quint64 requestId,
                                                 const QString &senderDeviceId,
                                                 const QString &receiverDeviceId,
                                                 quint64 requestedCapabilities);

    static QByteArray buildClientAuthSigInput(const QByteArray &t2Hash);
    static QByteArray buildServerAuthSigInput(const QByteArray &t2Hash);
    static QByteArray buildSessionAuthClientSigInput(const QByteArray &connHash);
    static QByteArray buildSessionAuthServerSigInput(const QByteArray &connHash);
};

} // namespace zethropol::devicecenter::agent
