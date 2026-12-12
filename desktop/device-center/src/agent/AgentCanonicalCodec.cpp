#include "agent/AgentCanonicalCodec.h"

#include <QRegularExpression>

namespace zethropol::devicecenter::agent {

bool AgentCanonicalCodec::isValidLowerUuidV4(const QString &uuid)
{
    if (uuid.size() != 36) {
        return false;
    }
    static const QRegularExpression re(
        QStringLiteral("^[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$"));
    return re.match(uuid).hasMatch();
}

QByteArray AgentCanonicalCodec::u32Be(quint32 value)
{
    QByteArray out(4, '\0');
    out[0] = static_cast<char>((value >> 24) & 0xFFU);
    out[1] = static_cast<char>((value >> 16) & 0xFFU);
    out[2] = static_cast<char>((value >> 8) & 0xFFU);
    out[3] = static_cast<char>(value & 0xFFU);
    return out;
}

QByteArray AgentCanonicalCodec::u64Be(quint64 value)
{
    QByteArray out(8, '\0');
    out[0] = static_cast<char>((value >> 56) & 0xFFULL);
    out[1] = static_cast<char>((value >> 48) & 0xFFULL);
    out[2] = static_cast<char>((value >> 40) & 0xFFULL);
    out[3] = static_cast<char>((value >> 32) & 0xFFULL);
    out[4] = static_cast<char>((value >> 24) & 0xFFULL);
    out[5] = static_cast<char>((value >> 16) & 0xFFULL);
    out[6] = static_cast<char>((value >> 8) & 0xFFULL);
    out[7] = static_cast<char>(value & 0xFFULL);
    return out;
}

QByteArray AgentCanonicalCodec::lv(const QByteArray &bytes)
{
    QByteArray out;
    out.reserve(4 + bytes.size());
    out.append(u32Be(static_cast<quint32>(bytes.size())));
    out.append(bytes);
    return out;
}

QByteArray AgentCanonicalCodec::buildT1(quint32 protocolVersion,
                                        const QByteArray &sessionId,
                                        const QByteArray &invitationNonce,
                                        const QByteArray &serverCertSha256Pin,
                                        const QString &serverDeviceId,
                                        const QString &clientDeviceId,
                                        const QByteArray &serverPubKeySpki,
                                        const QByteArray &clientPubKeySpki,
                                        const QByteArray &serverNonce,
                                        const QByteArray &clientNonce)
{
    if (sessionId.size() != kSessionIdBytes || invitationNonce.size() != kInvitationNonceBytes
        || serverCertSha256Pin.size() != kHashBytes || !isValidLowerUuidV4(serverDeviceId)
        || !isValidLowerUuidV4(clientDeviceId) || serverPubKeySpki.size() != kP256SpkiDerBytes
        || clientPubKeySpki.size() != kP256SpkiDerBytes || serverNonce.size() != kNonceBytes
        || clientNonce.size() != kNonceBytes) {
        return {};
    }
    QByteArray out;
    out.reserve(426);
    out.append(lv(QByteArrayLiteral("ZETHROPOL-PAIR-T1-V1")));
    out.append(u32Be(protocolVersion));
    out.append(sessionId);
    out.append(invitationNonce);
    out.append(serverCertSha256Pin);
    out.append(lv(serverDeviceId.toLatin1()));
    out.append(lv(clientDeviceId.toLatin1()));
    out.append(lv(serverPubKeySpki));
    out.append(lv(clientPubKeySpki));
    out.append(serverNonce);
    out.append(clientNonce);
    return out;
}

QByteArray AgentCanonicalCodec::buildT2(const QByteArray &t1Hash,
                                        const QByteArray &clientQrHmac,
                                        const QByteArray &serverQrHmac)
{
    if (t1Hash.size() != kHashBytes || clientQrHmac.size() != kHashBytes || serverQrHmac.size() != kHashBytes) {
        return {};
    }
    QByteArray out;
    out.reserve(120);
    out.append(lv(QByteArrayLiteral("ZETHROPOL-PAIR-T2-V1")));
    out.append(t1Hash);
    out.append(clientQrHmac);
    out.append(serverQrHmac);
    return out;
}

QByteArray AgentCanonicalCodec::buildFinalizeInput(quint32 protocolVersion,
                                                   const QByteArray &sessionId,
                                                   const QString &clientDeviceId,
                                                   const QString &serverDeviceId,
                                                   const QByteArray &t2Hash)
{
    if (sessionId.size() != kSessionIdBytes || !isValidLowerUuidV4(clientDeviceId)
        || !isValidLowerUuidV4(serverDeviceId) || t2Hash.size() != kHashBytes) {
        return {};
    }
    QByteArray out;
    out.reserve(157);
    out.append(lv(QByteArrayLiteral("ZETHROPOL-FINALIZE-V1")));
    out.append(u32Be(protocolVersion));
    out.append(sessionId);
    out.append(lv(clientDeviceId.toLatin1()));
    out.append(lv(serverDeviceId.toLatin1()));
    out.append(t2Hash);
    return out;
}

QByteArray AgentCanonicalCodec::buildCertRotationInput(const QString &serverDeviceId,
                                                       quint64 rotationSeq,
                                                       const QByteArray &oldCertSha256Pin,
                                                       const QByteArray &newCertSha256Pin,
                                                       quint64 validFromEpoch,
                                                       quint64 validUntilEpoch)
{
    if (!isValidLowerUuidV4(serverDeviceId) || oldCertSha256Pin.size() != kHashBytes
        || newCertSha256Pin.size() != kHashBytes) {
        return {};
    }
    QByteArray out;
    out.reserve(153);
    out.append(lv(QByteArrayLiteral("ZETHROPOL-CERT-ROT-V1")));
    out.append(lv(serverDeviceId.toLatin1()));
    out.append(u64Be(rotationSeq));
    out.append(oldCertSha256Pin);
    out.append(newCertSha256Pin);
    out.append(u64Be(validFromEpoch));
    out.append(u64Be(validUntilEpoch));
    return out;
}

QByteArray AgentCanonicalCodec::buildConnContext(quint32 protocolVersion,
                                                 const QByteArray &serverCertSha256Pin,
                                                 const QString &serverDeviceId,
                                                 const QString &clientDeviceId,
                                                 const QByteArray &serverConnNonce,
                                                 const QByteArray &clientConnNonce)
{
    if (serverCertSha256Pin.size() != kHashBytes || !isValidLowerUuidV4(serverDeviceId)
        || !isValidLowerUuidV4(clientDeviceId) || serverConnNonce.size() != kNonceBytes
        || clientConnNonce.size() != kNonceBytes) {
        return {};
    }
    QByteArray out;
    out.reserve(205);
    out.append(lv(QByteArrayLiteral("ZETHROPOL-CONN-SID-V1")));
    out.append(u32Be(protocolVersion));
    out.append(serverCertSha256Pin);
    out.append(lv(serverDeviceId.toLatin1()));
    out.append(lv(clientDeviceId.toLatin1()));
    out.append(serverConnNonce);
    out.append(clientConnNonce);
    return out;
}

QByteArray AgentCanonicalCodec::buildAuthReadyRequestBytes(const QByteArray &connSessionId,
                                                           quint32 direction,
                                                           quint64 requestId,
                                                           const QString &senderDeviceId,
                                                           const QString &receiverDeviceId,
                                                           quint64 requestedCapabilities)
{
    if (connSessionId.size() != kSessionIdBytes || !isValidLowerUuidV4(senderDeviceId)
        || !isValidLowerUuidV4(receiverDeviceId)) {
        return {};
    }
    QByteArray out;
    out.reserve(141);
    out.append(lv(QByteArrayLiteral("ZETHROPOL-AUTH-REQ-V1")));
    out.append(connSessionId);
    out.append(u32Be(direction));
    out.append(u64Be(requestId));
    out.append(lv(senderDeviceId.toLatin1()));
    out.append(lv(receiverDeviceId.toLatin1()));
    out.append(u64Be(requestedCapabilities));
    return out;
}

QByteArray AgentCanonicalCodec::buildClientAuthSigInput(const QByteArray &t2Hash)
{
    QByteArray out = QByteArrayLiteral("ZETHROPOL-SIG-CLIENT-V1");
    out.append(t2Hash);
    return out;
}

QByteArray AgentCanonicalCodec::buildServerAuthSigInput(const QByteArray &t2Hash)
{
    QByteArray out = QByteArrayLiteral("ZETHROPOL-SIG-SERVER-V1");
    out.append(t2Hash);
    return out;
}

QByteArray AgentCanonicalCodec::buildSessionAuthClientSigInput(const QByteArray &connHash)
{
    QByteArray out = QByteArrayLiteral("ZETHROPOL-CONN-AUTH-CLIENT-V1");
    out.append(connHash);
    return out;
}

QByteArray AgentCanonicalCodec::buildSessionAuthServerSigInput(const QByteArray &connHash)
{
    QByteArray out = QByteArrayLiteral("ZETHROPOL-CONN-AUTH-SERVER-V1");
    out.append(connHash);
    return out;
}

} // namespace zethropol::devicecenter::agent
