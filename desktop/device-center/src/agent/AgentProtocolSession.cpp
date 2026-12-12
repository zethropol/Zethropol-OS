#include "agent/AgentProtocolSession.h"
#include "agent/AgentCanonicalCodec.h"

#include <QUrl>
#include <openssl/rand.h>

namespace zethropol::devicecenter::agent {

namespace {
QByteArray randomBytes(int n)
{
    QByteArray b(n, '\0');
    RAND_bytes(reinterpret_cast<unsigned char *>(b.data()), n);
    return b;
}

QString toBase64UrlNoPad(const QByteArray &b)
{
    return QString::fromLatin1(b.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}
} // namespace

AgentProtocolSession::AgentProtocolSession(const QString &serverDeviceId,
                                           const AgentIdentityStore *identityStore,
                                           const QByteArray &serverCertSha256Pin)
    : m_serverDeviceId(serverDeviceId)
    , m_identityStore(identityStore)
    , m_serverCertSha256Pin(serverCertSha256Pin)
{
}

AgentProtocolSession::~AgentProtocolSession()
{
    AgentCrypto::secureCleanse(m_invitation.qrSecret);
}

AgentQrInvitation AgentProtocolSession::createQrInvitation(const QStringList &endpoints,
                                                           quint64 capabilities,
                                                           qint64 nowEpochSeconds)
{
    abortPairing();
    m_invitation.sessionId = randomBytes(16);
    m_invitation.qrSecret = randomBytes(32);
    m_invitation.invitationNonce = randomBytes(16);
    m_invitation.expiresAtEpoch = nowEpochSeconds + kMaxQrTtlSeconds;

    const QString epEncoded = QString::fromUtf8(QUrl::toPercentEncoding(endpoints.join(QLatin1Char(','))));
    m_invitation.qrUri = QStringLiteral("zethropol-pair://v1?sid=%1&sec=%2&exp=%3&did=%4&ep=%5&fp=%6&n=%7&cap=%8")
                             .arg(toBase64UrlNoPad(m_invitation.sessionId),
                                  toBase64UrlNoPad(m_invitation.qrSecret),
                                  QString::number(m_invitation.expiresAtEpoch),
                                  m_serverDeviceId,
                                  epEncoded,
                                  toBase64UrlNoPad(m_serverCertSha256Pin),
                                  toBase64UrlNoPad(m_invitation.invitationNonce),
                                  QString::number(capabilities, 16));
    m_stage = ServerPairingStage::InvitationActive;
    m_lastClientMsgId = 0;
    return m_invitation;
}

bool AgentProtocolSession::acceptClientMsgId(quint32 msgId)
{
    if (msgId != m_lastClientMsgId + 1) {
        return false;
    }
    m_lastClientMsgId = msgId;
    return true;
}

void AgentProtocolSession::abortPairing()
{
    AgentCrypto::secureCleanse(m_invitation.qrSecret);
    m_stage = ServerPairingStage::Aborted;
    m_lastClientMsgId = 0;
    m_localApproved = false;
    m_remoteApproved = false;
    m_sasCode.clear();
    m_sasTag.clear();
}

DeviceError AgentProtocolSession::handlePairHello(quint32 clientMsgId,
                                                  const QByteArray &sessionId,
                                                  const QString &clientDeviceId,
                                                  const QByteArray &clientNonce,
                                                  const QByteArray &clientPubKeySpki,
                                                  qint64 nowEpochSeconds,
                                                  QByteArray *outServerNonce)
{
    if (m_stage != ServerPairingStage::InvitationActive || !acceptClientMsgId(clientMsgId)) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Geçersiz PairHello durumu veya sayaç."));
    }
    if (nowEpochSeconds > m_invitation.expiresAtEpoch) {
        abortPairing();
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("QR daveti süresi dolmuş."));
    }
    if (!AgentCrypto::constantTimeEquals(sessionId, m_invitation.sessionId)
        || !AgentCanonicalCodec::isValidLowerUuidV4(clientDeviceId)
        || clientNonce.size() != 32 || clientPubKeySpki.size() != 91) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Geçersiz PairHello parametreleri."));
    }

    m_activeClientId = clientDeviceId;
    m_clientNonce = clientNonce;
    m_clientSpki = clientPubKeySpki;
    m_serverNonce = randomBytes(32);

    const QByteArray t1 = AgentCanonicalCodec::buildT1(
        AgentCanonicalCodec::kProtocolVersionV1,
        m_invitation.sessionId,
        m_invitation.invitationNonce,
        m_serverCertSha256Pin,
        m_serverDeviceId,
        m_activeClientId,
        m_identityStore->publicKeySpkiDer(),
        m_clientSpki,
        m_serverNonce,
        m_clientNonce);
    m_t1Hash = AgentCrypto::sha256(t1);
    m_stage = ServerPairingStage::HelloAcked;
    if (outServerNonce) {
        *outServerNonce = m_serverNonce;
    }
    return DeviceError::ok();
}

DeviceError AgentProtocolSession::handlePairProof(quint32 clientMsgId,
                                                  const QByteArray &clientQrHmac,
                                                  QByteArray *outServerQrHmac)
{
    if (m_stage != ServerPairingStage::HelloAcked || !acceptClientMsgId(clientMsgId)) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Geçersiz PairProof durumu."));
    }
    const QByteArray expected = AgentCrypto::computeClientQrHmac(m_invitation.qrSecret, m_t1Hash);
    if (!AgentCrypto::constantTimeEquals(expected, clientQrHmac)) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed, QStringLiteral("Geçersiz client_qr_hmac."));
    }
    m_clientQrHmac = clientQrHmac;
    m_serverQrHmac = AgentCrypto::computeServerQrHmac(m_invitation.qrSecret, m_t1Hash, m_clientQrHmac);
    m_t2Hash = AgentCrypto::sha256(AgentCanonicalCodec::buildT2(m_t1Hash, m_clientQrHmac, m_serverQrHmac));
    m_stage = ServerPairingStage::ProofAcked;
    if (outServerQrHmac) {
        *outServerQrHmac = m_serverQrHmac;
    }
    return DeviceError::ok();
}

DeviceError AgentProtocolSession::handlePairAuth(quint32 clientMsgId,
                                                 const QByteArray &clientSignatureDer,
                                                 QByteArray *outServerSignatureDer,
                                                 QByteArray *outSasTag)
{
    if (m_stage != ServerPairingStage::ProofAcked || !acceptClientMsgId(clientMsgId)) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Geçersiz PairAuth durumu."));
    }
    if (!AgentCrypto::verifyP256EcdsaDer(m_clientSpki, AgentCanonicalCodec::buildClientAuthSigInput(m_t2Hash), clientSignatureDer)) {
        abortPairing();
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed, QStringLiteral("Geçersiz istemci ECDSA imzası."));
    }
    QByteArray srvSig;
    const DeviceError sigErr = m_identityStore->signSha256Ecdsa(AgentCanonicalCodec::buildServerAuthSigInput(m_t2Hash), &srvSig);
    if (!sigErr.isOk()) {
        abortPairing();
        return sigErr;
    }
    const SasResult sas = AgentCrypto::deriveSasAndTag(m_invitation.qrSecret, m_serverNonce, m_clientNonce, m_t2Hash);
    if (!sas.ok) {
        abortPairing();
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("SAS üretilemedi."));
    }
    m_sasCode = sas.sasCode;
    m_sasTag = sas.sasConfirmationTag;
    m_stage = ServerPairingStage::SasPending;
    if (outServerSignatureDer) *outServerSignatureDer = srvSig;
    if (outSasTag) *outSasTag = m_sasTag;
    return DeviceError::ok();
}

DeviceError AgentProtocolSession::submitLocalUserConfirmation(bool approved)
{
    if (m_stage != ServerPairingStage::SasPending && m_stage != ServerPairingStage::UserConfirming) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("SAS onay aşamasında değil."));
    }
    if (!approved) {
        abortPairing();
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed, QStringLiteral("Kullanıcı SAS onayını reddetti."));
    }
    m_localApproved = true;
    m_stage = ServerPairingStage::UserConfirming;
    return DeviceError::ok();
}

DeviceError AgentProtocolSession::handleRemoteUserConfirmation(quint32 clientMsgId,
                                                               const QString &approverDeviceId,
                                                               const QString &peerDeviceId,
                                                               const QByteArray &transcriptHash,
                                                               const QByteArray &receivedSasTag,
                                                               bool approved,
                                                               qint64 nowEpochSeconds)
{
    if ((m_stage != ServerPairingStage::SasPending && m_stage != ServerPairingStage::UserConfirming)
        || !acceptClientMsgId(clientMsgId)) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Geçersiz onay durumu."));
    }
    if (!approved || approverDeviceId != m_activeClientId || peerDeviceId != m_serverDeviceId
        || !AgentCrypto::constantTimeEquals(transcriptHash, m_t2Hash)
        || !AgentCrypto::constantTimeEquals(receivedSasTag, m_sasTag)) {
        abortPairing();
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed, QStringLiteral("Uzak kullanıcı onayı geçersiz."));
    }
    m_remoteApproved = true;
    if (m_localApproved && m_remoteApproved) {
        AgentPairedPeer &p = m_peers[m_activeClientId];
        p.clientDeviceId = m_activeClientId;
        p.clientPubKeySpkiDer = m_clientSpki;
        p.trustState = AgentPeerTrustState::PendingTrust;
        p.permissionsActive = false;
        p.pendingSessionId = m_invitation.sessionId;
        p.pendingT2Hash = m_t2Hash;
        p.pendingTrustExpiresAtEpoch = nowEpochSeconds + kPendingTrustTtlSeconds;
        m_stage = ServerPairingStage::PendingTrust;
    } else {
        m_stage = ServerPairingStage::UserConfirming;
    }
    return DeviceError::ok();
}

DeviceError AgentProtocolSession::handlePairCompleteAck(quint32 clientMsgId,
                                                        const QByteArray &transcriptHash,
                                                        bool ack,
                                                        qint64 nowEpochSeconds)
{
    if (m_stage != ServerPairingStage::PendingTrust || !acceptClientMsgId(clientMsgId) || !ack
        || !AgentCrypto::constantTimeEquals(transcriptHash, m_t2Hash)) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Geçersiz PairCompleteAck."));
    }
    auto it = m_peers.find(m_activeClientId);
    if (it == m_peers.end() || nowEpochSeconds > it->pendingTrustExpiresAtEpoch) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed, QStringLiteral("PendingTrust süresi dolmuş."));
    }
    it->trustState = AgentPeerTrustState::Trusted;
    it->permissionsActive = false; // Remains false until PairFinalizedAck!
    m_stage = ServerPairingStage::TrustedAwaitingFinalAck;
    return DeviceError::ok();
}

DeviceError AgentProtocolSession::handlePairFinalizedAck(quint32 clientMsgId,
                                                         const QByteArray &transcriptHash,
                                                         bool ack)
{
    if (m_stage != ServerPairingStage::TrustedAwaitingFinalAck || !acceptClientMsgId(clientMsgId) || !ack
        || !AgentCrypto::constantTimeEquals(transcriptHash, m_t2Hash)) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Geçersiz PairFinalizedAck."));
    }
    auto it = m_peers.find(m_activeClientId);
    if (it == m_peers.end()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    it->permissionsActive = true;
    it->pendingSessionId.clear();
    it->pendingT2Hash.clear();
    AgentCrypto::secureCleanse(m_invitation.qrSecret);
    m_stage = ServerPairingStage::TrustedActive;
    return DeviceError::ok();
}

DeviceError AgentProtocolSession::handlePairFinalizeSync(const QByteArray &sessionId,
                                                         const QString &clientDeviceId,
                                                         const QByteArray &transcriptHash,
                                                         const QByteArray &clientSignatureDer,
                                                         qint64 nowEpochSeconds)
{
    auto it = m_peers.find(clientDeviceId);
    if (it == m_peers.end()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("PendingTrust kaydı yok."));
    }
    if (it->trustState == AgentPeerTrustState::PendingTrust && nowEpochSeconds > it->pendingTrustExpiresAtEpoch) {
        it->trustState = AgentPeerTrustState::Expired;
        it->permissionsActive = false;
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed, QStringLiteral("PendingTrust 24 saat süresi dolmuş."));
    }
    if (!AgentCrypto::constantTimeEquals(it->pendingSessionId, sessionId)
        || !AgentCrypto::constantTimeEquals(it->pendingT2Hash, transcriptHash)) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed, QStringLiteral("PairFinalizeSync oturum/transkript uyuşmuyor."));
    }
    const QByteArray finIn = AgentCanonicalCodec::buildFinalizeInput(
        AgentCanonicalCodec::kProtocolVersionV1, sessionId, clientDeviceId, m_serverDeviceId, transcriptHash);
    if (!AgentCrypto::verifyP256EcdsaDer(it->clientPubKeySpkiDer, finIn, clientSignatureDer)) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed, QStringLiteral("Geçersiz PairFinalizeSync imzası."));
    }
    it->trustState = AgentPeerTrustState::Trusted;
    it->permissionsActive = true;
    return DeviceError::ok();
}

DeviceError AgentProtocolSession::restoreTrustedPeer(const QString &clientDeviceId,
                                                     const QByteArray &clientPubKeySpkiDer,
                                                     quint64 allowedDesktopToAndroid,
                                                     quint64 allowedAndroidToDesktop)
{
    if (!AgentCanonicalCodec::isValidLowerUuidV4(clientDeviceId) || clientPubKeySpkiDer.size() != 91) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument,
                                 QStringLiteral("Geçersiz Trusted peer kimliği veya P-256 SPKI anahtarı."));
    }
    const auto existing = m_peers.constFind(clientDeviceId);
    if (existing != m_peers.constEnd()
        && !AgentCrypto::constantTimeEquals(existing->clientPubKeySpkiDer, clientPubKeySpkiDer)) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed,
                                 QStringLiteral("Aynı client_device_id için çakışan P-256 açık anahtar reddedildi."));
    }
    AgentPairedPeer peer;
    peer.clientDeviceId = clientDeviceId;
    peer.clientPubKeySpkiDer = clientPubKeySpkiDer;
    peer.trustState = AgentPeerTrustState::Trusted;
    peer.permissionsActive = true;
    peer.allowedCapabilitiesDesktopToAndroid = allowedDesktopToAndroid;
    peer.allowedCapabilitiesAndroidToDesktop = allowedAndroidToDesktop;
    m_peers.insert(clientDeviceId, peer);
    return DeviceError::ok();
}

DeviceError AgentProtocolSession::verifyClientSessionAuth(const QString &clientDeviceId,
                                                          const QByteArray &serverConnNonce,
                                                          const QByteArray &clientConnNonce,
                                                          const QByteArray &clientSignatureDer,
                                                          QByteArray *outConnSessionId,
                                                          QByteArray *outServerSignatureDer)
{
    auto it = m_peers.find(clientDeviceId);
    if (it == m_peers.end() || it->trustState != AgentPeerTrustState::Trusted) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed, QStringLiteral("Cihaz Trusted değil."));
    }
    const QByteArray ctx = AgentCanonicalCodec::buildConnContext(
        AgentCanonicalCodec::kProtocolVersionV1, m_serverCertSha256Pin, m_serverDeviceId,
        clientDeviceId, serverConnNonce, clientConnNonce);
    const QByteArray connHash = AgentCrypto::sha256(ctx);
    if (!AgentCrypto::verifyP256EcdsaDer(it->clientPubKeySpkiDer,
                                         AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash),
                                         clientSignatureDer)) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed, QStringLiteral("Geçersiz SessionAuth imzası."));
    }
    QByteArray srvSig;
    const DeviceError err = m_identityStore->signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthServerSigInput(connHash), &srvSig);
    if (!err.isOk()) {
        return err;
    }
    const QByteArray newConnSessionId = connHash.left(16);
    const auto prevIt = m_activeSessionsByPeer.constFind(clientDeviceId);
    if (prevIt != m_activeSessionsByPeer.constEnd() && !prevIt->isEmpty()) {
        m_revokedMasksBySession.remove(*prevIt);
    }
    m_activeSessionsByPeer.insert(clientDeviceId, newConnSessionId);
    m_revokedMasksBySession.remove(newConnSessionId);
    if (outConnSessionId) *outConnSessionId = newConnSessionId;
    if (outServerSignatureDer) *outServerSignatureDer = srvSig;
    return DeviceError::ok();
}

void AgentProtocolSession::invalidateConnectionSession(const QByteArray &connSessionId)
{
    if (connSessionId.isEmpty()) {
        m_activeSessionsByPeer.clear();
        m_revokedMasksBySession.clear();
        return;
    }
    for (auto it = m_activeSessionsByPeer.begin(); it != m_activeSessionsByPeer.end(); ) {
        if (AgentCrypto::constantTimeEquals(it.value(), connSessionId)) {
            it = m_activeSessionsByPeer.erase(it);
        } else {
            ++it;
        }
    }
    m_revokedMasksBySession.remove(connSessionId);
}

DeviceError AgentProtocolSession::handleAuthReadyRequest(quint32 direction,
                                                         const QByteArray &connSessionId,
                                                         quint64 requestId,
                                                         const QString &senderDeviceId,
                                                         const QString &receiverDeviceId,
                                                         quint64 requestedCapabilities,
                                                         QByteArray *outRequestDigest,
                                                         quint64 *outGrantedCapabilities,
                                                         bool *outReady)
{
    const QString peerId = (senderDeviceId == m_serverDeviceId) ? receiverDeviceId : senderDeviceId;
    const auto activeIt = m_activeSessionsByPeer.constFind(peerId);
    if (activeIt == m_activeSessionsByPeer.constEnd()
        || activeIt->isEmpty()
        || !AgentCrypto::constantTimeEquals(*activeIt, connSessionId)) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed, QStringLiteral("Geçersiz veya eski conn_session_id."));
    }
    const QByteArray reqBytes = AgentCanonicalCodec::buildAuthReadyRequestBytes(
        connSessionId, direction, requestId, senderDeviceId, receiverDeviceId, requestedCapabilities);
    if (reqBytes.isEmpty()) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Geçersiz AuthReadyRequest."));
    }
    const QByteArray digest = AgentCrypto::sha256(reqBytes);
    auto it = m_peers.find(peerId);
    const bool ready = (it != m_peers.end() && it->trustState == AgentPeerTrustState::Trusted && it->permissionsActive);
    const quint64 policyMask = (it == m_peers.end()) ? 0ULL
        : (direction == 1 ? it->allowedCapabilitiesDesktopToAndroid : it->allowedCapabilitiesAndroidToDesktop);
    const quint64 granted = ready ? (requestedCapabilities & policyMask) : 0ULL;
    if (granted != 0ULL) {
        auto revIt = m_revokedMasksBySession.find(connSessionId);
        if (revIt != m_revokedMasksBySession.end()) {
            (*revIt)[direction] = revIt->value(direction, 0ULL) & ~granted;
        }
    }

    if (outRequestDigest) *outRequestDigest = digest;
    if (outGrantedCapabilities) *outGrantedCapabilities = granted;
    if (outReady) *outReady = ready;
    return DeviceError::ok();
}

DeviceError AgentProtocolSession::revokeCapabilityForSession(const QByteArray &connSessionId,
                                                             quint32 direction,
                                                             quint64 capabilityBit)
{
    if (connSessionId.isEmpty()) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Geçersiz conn_session_id."));
    }
    auto &dirMap = m_revokedMasksBySession[connSessionId];
    dirMap[direction] = dirMap.value(direction, 0ULL) | capabilityBit;
    return DeviceError::ok();
}

bool AgentProtocolSession::hasActiveTrustedSession(const QString &clientDeviceId,
                                                   const QByteArray &connSessionId) const
{
    const auto activeIt = m_activeSessionsByPeer.constFind(clientDeviceId);
    if (activeIt == m_activeSessionsByPeer.constEnd()
        || activeIt->isEmpty()
        || !AgentCrypto::constantTimeEquals(*activeIt, connSessionId)) {
        return false;
    }
    const auto it = m_peers.constFind(clientDeviceId);
    return (it != m_peers.constEnd() && it->trustState == AgentPeerTrustState::Trusted && it->permissionsActive);
}

bool AgentProtocolSession::canExecuteIncomingOperation(const QString &clientDeviceId,
                                                       const QByteArray &connSessionId,
                                                       quint32 direction,
                                                       quint64 capabilityBit) const
{
    if (!hasActiveTrustedSession(clientDeviceId, connSessionId)) {
        return false;
    }
    const auto it = m_peers.constFind(clientDeviceId);
    const quint64 policyMask = (direction == 1)
        ? it->allowedCapabilitiesDesktopToAndroid
        : it->allowedCapabilitiesAndroidToDesktop;
    const quint64 revoked = m_revokedMasksBySession.value(connSessionId).value(direction, 0ULL);
    return ((policyMask & ~revoked) & capabilityBit) == capabilityBit;
}

DeviceError AgentProtocolSession::createSignedCertRotationNotice(quint64 rotationSeq,
                                                                 const QByteArray &oldPin,
                                                                 const QByteArray &newPin,
                                                                 quint64 validFromEpoch,
                                                                 quint64 validUntilEpoch,
                                                                 QByteArray *outSignatureDer) const
{
    const QByteArray rotIn = AgentCanonicalCodec::buildCertRotationInput(
        m_serverDeviceId, rotationSeq, oldPin, newPin, validFromEpoch, validUntilEpoch);
    if (rotIn.isEmpty()) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Geçersiz CertRotationNotice girdisi."));
    }
    return m_identityStore->signSha256Ecdsa(rotIn, outSignatureDer);
}

void AgentProtocolSession::setPeerCapabilityPolicy(const QString &clientDeviceId,
                                                   quint64 desktopToAndroid,
                                                   quint64 androidToDesktop)
{
    auto it = m_peers.find(clientDeviceId);
    if (it != m_peers.end()) {
        it->allowedCapabilitiesDesktopToAndroid = desktopToAndroid;
        it->allowedCapabilitiesAndroidToDesktop = androidToDesktop;
    }
}

void AgentProtocolSession::revokePeerTrust(const QString &clientDeviceId)
{
    auto it = m_peers.find(clientDeviceId);
    if (it != m_peers.end()) {
        it->trustState = AgentPeerTrustState::Revoked;
        it->permissionsActive = false;
        it->allowedCapabilitiesDesktopToAndroid = 0ULL;
        it->allowedCapabilitiesAndroidToDesktop = 0ULL;
    }
    const QByteArray activeConnId = m_activeSessionsByPeer.take(clientDeviceId);
    if (!activeConnId.isEmpty()) {
        m_revokedMasksBySession.remove(activeConnId);
    }
}

const AgentPairedPeer *AgentProtocolSession::peer(const QString &clientDeviceId) const
{
    const auto it = m_peers.constFind(clientDeviceId);
    return (it == m_peers.constEnd()) ? nullptr : &(*it);
}

} // namespace zethropol::devicecenter::agent
