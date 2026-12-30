#include "agent/AgentWireDispatcher.h"
#include "agent/AgentCanonicalCodec.h"
#include "agent/AgentCrypto.h"
#include "zethropol_agent_pairing_v1.pb.h"

#include <QDateTime>
#include <QUuid>
#include <limits>
#include <openssl/rand.h>

namespace zethropol::devicecenter::agent {

namespace pb = zethropol::agent::pairing::v1;

AgentWireDispatcher::AgentWireDispatcher(AgentTlsServer *server,
                                         AgentProtocolSession *protocolSession,
                                         DeviceRegistry *registry,
                                         NotificationService *notificationService,
                                         QObject *parent)
    : QObject(parent)
    , m_server(server)
    , m_proto(protocolSession)
    , m_registry(registry)
    , m_notifications(notificationService)
{
    if (m_server) {
        connect(m_server, &AgentTlsServer::binaryFrameReceived, this, &AgentWireDispatcher::onBinaryFrame);
        connect(m_server, &AgentTlsServer::clientDisconnected, this, [this](QWebSocket *ws) {
            m_serverMsgIds.remove(ws);
            const auto sess = m_socketSessions.take(ws);
            if (m_proto && !sess.connSessionId.isEmpty()) {
                m_proto->invalidateConnectionSession(sess.connSessionId);
            }
            if (!sess.clientDeviceId.isEmpty() && !sess.connSessionId.isEmpty()) {
                if (m_transferSession) {
                    m_transferSession->onConnectionLost(sess.clientDeviceId);
                }
                emit sessionDisconnected(sess.clientDeviceId, sess.connSessionId);
            }
            if (m_activePairingSocket == ws) {
                m_activePairingSocket = nullptr;
            }
        });
    }
}

void AgentWireDispatcher::recordAuditEvent(const QString &deviceId,
                                           const QString &title,
                                           const QString &description,
                                           NotificationSeverity severity)
{
    if (!m_notifications) {
        return;
    }
    NotificationEvent ev;
    ev.eventId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    ev.sourceModule = QStringLiteral("AndroidAgentServer");
    ev.deviceId = deviceId;
    ev.category = NotificationCategory::Security;
    ev.severity = severity;
    ev.timestamp = QDateTime::currentDateTimeUtc();
    ev.title = title;
    ev.description = description;
    ev.toastSummary = title;
    ev.privacyClass = NotificationPrivacyClass::SecuritySensitive;
    m_notifications->publish(ev);
}

quint64 AgentWireDispatcher::capabilityMaskFromPermissions(const DevicePermissionSet &perms)
{
    quint64 mask = 0ULL;
    if (PermissionPolicy::isGranted(perms, Capability::FileTransfer)) {
        mask |= AgentProtocolSession::kCapFileTransferBit;
    }
    if (PermissionPolicy::isGranted(perms, Capability::Notifications)) {
        mask |= AgentProtocolSession::kCapNotificationsBit;
    }
    if (PermissionPolicy::isGranted(perms, Capability::DeviceInfo)) {
        mask |= AgentProtocolSession::kCapDeviceInfoBit;
    }
    if (PermissionPolicy::isGranted(perms, Capability::AppManagement)) {
        mask |= AgentProtocolSession::kCapAppManagementBit;
    }
    if (PermissionPolicy::isGranted(perms, Capability::RemoteControl)) {
        mask |= AgentProtocolSession::kCapRemoteControlBit;
    }
    return mask;
}

int AgentWireDispatcher::restorePeersFromRegistry()
{
    if (!m_registry) {
        return 0;
    }
    int count = 0;
    for (const DeviceRecord &rec : m_registry->devices()) {
        if (rec.trustState != TrustState::Trusted) {
            continue;
        }
        QString spkiHex;
        QString clientDeviceId;
        for (const IdentityEvidence &ev : rec.identityEvidences) {
            if (ev.tier != IdentityEvidenceTier::TrustedUnique) {
                continue;
            }
            if (ev.kind == QStringLiteral("agent_p256_spki")) {
                spkiHex = ev.value.trimmed();
            } else if (ev.kind == QStringLiteral("agent_client_device_id")) {
                clientDeviceId = ev.value.trimmed().toLower();
            }
        }
        if (spkiHex.isEmpty() || clientDeviceId.isEmpty()) {
            // Fail-closed: never guess missing client_device_id on legacy/corrupt records
            continue;
        }
        const QByteArray spkiDer = QByteArray::fromHex(spkiHex.toLatin1());
        const quint64 capMask = capabilityMaskFromPermissions(rec.permissions);
        if (m_proto) {
            if (m_proto->restoreTrustedPeer(clientDeviceId, spkiDer, capMask, capMask).isOk()) {
                ++count;
            }
        } else if (spkiDer.size() == 91 && AgentCanonicalCodec::isValidLowerUuidV4(clientDeviceId)) {
            ++count;
        }
    }
    return count;
}

QString AgentWireDispatcher::sanitizeDeviceName(const QString &rawName)
{
    QString out;
    out.reserve(qMin(rawName.size(), 64));
    bool lastSpace = false;
    for (const QChar ch : rawName) {
        if (ch.isSpace()) {
            if (!out.isEmpty() && !lastSpace) {
                out.append(QLatin1Char(' '));
                lastSpace = true;
            }
        } else if (ch.unicode() < 0x20 || ch.unicode() == 0x7F) {
            continue;
        } else {
            out.append(ch);
            lastSpace = false;
        }
        if (out.size() >= 64) {
            break;
        }
    }
    return out.trimmed();
}

QString AgentWireDispatcher::findRegistryDeviceIdForClient(const QString &clientDeviceId) const
{
    if (!m_registry || clientDeviceId.isEmpty()) {
        return {};
    }
    const QString cleanId = clientDeviceId.trimmed().toLower();
    IdentityEvidence idEv;
    idEv.tier = IdentityEvidenceTier::TrustedUnique;
    idEv.kind = QStringLiteral("agent_client_device_id");
    idEv.value = cleanId;
    const QStringList ids = m_registry->findDeviceIdsByTrustedEvidence(idEv);
    if (!ids.isEmpty()) {
        return ids.first();
    }
    return {};
}

void AgentWireDispatcher::applyVerifiedDeviceName(const QString &clientDeviceId, const QString &sanitizedName)
{
    if (!m_registry || sanitizedName.isEmpty()) {
        return;
    }
    const QString regDeviceId = findRegistryDeviceIdForClient(clientDeviceId);
    if (regDeviceId.isEmpty()) {
        return;
    }
    const auto rec = m_registry->findByDeviceId(regDeviceId);
    if (!rec.has_value()) {
        return;
    }
    // Only upgrade automatic default names ("Android Agent..."); NEVER overwrite a user-customized name!
    if (rec->displayName.startsWith(QStringLiteral("Android Agent")) && rec->displayName != sanitizedName) {
        DeviceRecord updated = *rec;
        updated.displayName = sanitizedName;
        m_registry->updateDevice(updated);
    }
}

DeviceError AgentWireDispatcher::persistPeerTrust(const QString &clientDeviceId, bool isFinalTrusted)
{
    if (!m_registry || !m_proto) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Registry veya protokol bağlı değil."));
    }
    const AgentPairedPeer *p = m_proto->peer(clientDeviceId);
    if (!p) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Eşleşen istemci bulunamadı."));
    }

    const QString spkiHex = QString::fromLatin1(p->clientPubKeySpkiDer.toHex());
    const QString fpHex = QString::fromLatin1(AgentCrypto::sha256(p->clientPubKeySpkiDer).toHex());
    IdentityEvidence ev;
    ev.tier = IdentityEvidenceTier::TrustedUnique;
    ev.kind = QStringLiteral("agent_p256_spki");
    ev.value = spkiHex;
    ev.source = QStringLiteral("zethropol_agent_v1");
    ev.recordedAtUtc = QDateTime::currentDateTimeUtc();

    IdentityEvidence idEv;
    idEv.tier = IdentityEvidenceTier::TrustedUnique;
    idEv.kind = QStringLiteral("agent_client_device_id");
    idEv.value = clientDeviceId.trimmed().toLower();
    idEv.source = QStringLiteral("zethropol_agent_v1");
    idEv.recordedAtUtc = ev.recordedAtUtc;

    const QStringList existingIds = m_registry->findDeviceIdsByTrustedEvidence(ev);
    QString targetDeviceId;
    if (!existingIds.isEmpty()) {
        targetDeviceId = existingIds.first();
        m_registry->addIdentityEvidence(targetDeviceId, idEv);
    } else {
        const QString verifiedName = m_pendingClientNames.value(clientDeviceId);
        DeviceRecord rec;
        rec.displayName = verifiedName.isEmpty()
            ? QStringLiteral("Android Agent (%1)").arg(clientDeviceId.left(8))
            : verifiedName;
        rec.type = DeviceType::Phone;
        rec.platform = DevicePlatform::Android;
        rec.preferredTransport = TransportType::Tailscale;
        rec.autoSwitchTransport = false;
        rec.trustState = isFinalTrusted ? TrustState::Trusted : TrustState::PendingPairing;
        rec.verifiedFingerprint = isFinalTrusted ? fpHex : QString();
        rec.identityEvidences.append(ev);
        rec.identityEvidences.append(idEv);
        const DeviceError addErr = m_registry->addDevice(rec, &targetDeviceId);
        if (!addErr.isOk()) {
            return addErr;
        }
    }

    const DeviceError trustErr = m_registry->setTrustState(
        targetDeviceId,
        isFinalTrusted ? TrustState::Trusted : TrustState::PendingPairing,
        isFinalTrusted ? fpHex : QString());
    if (!trustErr.isOk()) {
        return trustErr;
    }

    if (isFinalTrusted) {
        const QString verifiedName = m_pendingClientNames.take(clientDeviceId);
        if (!verifiedName.isEmpty()) {
            applyVerifiedDeviceName(clientDeviceId, verifiedName);
        }
        if (m_proto) {
            const auto updatedRec = m_registry->findByDeviceId(targetDeviceId);
            const quint64 capMask = updatedRec.has_value()
                ? capabilityMaskFromPermissions(updatedRec->permissions)
                : 0ULL;
            m_proto->setPeerCapabilityPolicy(clientDeviceId, capMask, capMask);
        }
        recordAuditEvent(targetDeviceId,
                         QStringLiteral("Android Agent güveni tamamlandı"),
                         QStringLiteral("Kalıcı P-256 kimlik doğrulandı ve Trusted olarak kaydedildi."));
        emit peerFinalizedTrusted(clientDeviceId);
    }
    return DeviceError::ok();
}

void AgentWireDispatcher::sendEnvelope(QWebSocket *socket, const QByteArray &serialized)
{
    if (socket && socket->isValid()) {
        socket->sendBinaryMessage(serialized);
    }
}

void AgentWireDispatcher::sendAbortAndClose(QWebSocket *socket,
                                            const QByteArray &sessionId,
                                            int errorCode,
                                            const QString &detailCode)
{
    if (!socket) {
        return;
    }
    pb::PairingEnvelope env;
    env.set_protocol_version(AgentCanonicalCodec::kProtocolVersionV1);
    if (sessionId.size() == 16) {
        env.set_session_id(sessionId.constData(), static_cast<size_t>(sessionId.size()));
    }
    const quint32 nextSrvId = m_serverMsgIds.value(socket, 0) + 1;
    m_serverMsgIds.insert(socket, nextSrvId);
    env.set_server_msg_id(nextSrvId);
    auto *ab = env.mutable_pair_abort();
    ab->set_error_code(static_cast<pb::PairErrorCode>(errorCode));
    ab->set_detail_code(detailCode.toStdString());

    std::string bytes;
    if (env.SerializeToString(&bytes)) {
        sendEnvelope(socket, QByteArray(bytes.data(), static_cast<int>(bytes.size())));
    }
    socket->close(QWebSocketProtocol::CloseCodePolicyViolated, detailCode);
}

void AgentWireDispatcher::sendPairCompleteIfReady(QWebSocket *socket)
{
    if (!socket || !m_proto || m_proto->pairingStage() != ServerPairingStage::PendingTrust) {
        return;
    }
    const QString clientId = m_proto->activeClientDeviceId();
    if (!clientId.isEmpty()) {
        persistPeerTrust(clientId, /*isFinalTrusted=*/false);
    }
    const QByteArray sid = m_proto->activeSessionId();
    const QByteArray t2 = m_proto->t2Hash();
    const quint32 curSrvId = m_serverMsgIds.value(socket, 0);
    if (curSrvId == std::numeric_limits<quint32>::max()) {
        emit wireProtocolError(QStringLiteral("SERVER_MSG_ID_EXHAUSTED"));
        sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_SESSION, QStringLiteral("SERVER_MSG_ID_EXHAUSTED"));
        return;
    }
    const quint32 nextSrvId = curSrvId + 1;
    m_serverMsgIds.insert(socket, nextSrvId);

    pb::PairingEnvelope compEnv;
    compEnv.set_protocol_version(AgentCanonicalCodec::kProtocolVersionV1);
    if (sid.size() == 16) {
        compEnv.set_session_id(sid.constData(), static_cast<size_t>(sid.size()));
    }
    compEnv.set_server_msg_id(nextSrvId);
    compEnv.mutable_pair_complete()->set_transcript_hash(t2.constData(), static_cast<size_t>(t2.size()));
    std::string bytes;
    if (compEnv.SerializeToString(&bytes)) {
        sendEnvelope(socket, QByteArray(bytes.data(), static_cast<int>(bytes.size())));
    }
}

bool AgentWireDispatcher::submitLocalSasConfirmation(bool approved)
{
    if (!m_proto || !m_activePairingSocket) {
        return false;
    }
    const QByteArray sid = m_proto->activeSessionId();
    const DeviceError err = m_proto->submitLocalUserConfirmation(approved);
    if (!err.isOk()) {
        if (!approved) {
            sendAbortAndClose(m_activePairingSocket, sid, pb::PAIR_ERROR_USER_REJECTED, QStringLiteral("USER_REJECTED"));
        }
        return false;
    }
    if (!approved) {
        sendAbortAndClose(m_activePairingSocket, sid, pb::PAIR_ERROR_USER_REJECTED, QStringLiteral("USER_REJECTED"));
        return true;
    }

    const QByteArray t2 = m_proto->t2Hash();
    const QByteArray tag = m_proto->sasTag();
    const quint32 nextSrvId = m_serverMsgIds.value(m_activePairingSocket, 0) + 1;
    m_serverMsgIds.insert(m_activePairingSocket, nextSrvId);

    pb::PairingEnvelope confEnv;
    confEnv.set_protocol_version(AgentCanonicalCodec::kProtocolVersionV1);
    if (sid.size() == 16) {
        confEnv.set_session_id(sid.constData(), static_cast<size_t>(sid.size()));
    }
    confEnv.set_server_msg_id(nextSrvId);
    auto *conf = confEnv.mutable_pair_user_confirmation();
    conf->set_approver_device_id(m_proto->serverDeviceId().toStdString());
    conf->set_peer_device_id(m_proto->activeClientDeviceId().toStdString());
    conf->set_transcript_hash(t2.constData(), static_cast<size_t>(t2.size()));
    conf->set_sas_confirmation_tag(tag.constData(), static_cast<size_t>(tag.size()));
    conf->set_approved(true);

    std::string bytes;
    if (confEnv.SerializeToString(&bytes)) {
        sendEnvelope(m_activePairingSocket, QByteArray(bytes.data(), static_cast<int>(bytes.size())));
    }
    sendPairCompleteIfReady(m_activePairingSocket);
    return true;
}

void AgentWireDispatcher::setTransferSession(AgentTransferSession *session)
{
    m_transferSession = session;
}

bool AgentWireDispatcher::sendTransferEnvelopeForClient(const QString &clientDeviceId,
                                                        const QByteArray &serializedTransferEnv)
{
    if (clientDeviceId.isEmpty() || serializedTransferEnv.isEmpty()
        || serializedTransferEnv.size() > kMaxWireFrameBytes) {
        return false;
    }
    QWebSocket *targetSocket = nullptr;
    for (auto it = m_socketSessions.constBegin(); it != m_socketSessions.constEnd(); ++it) {
        if (it.value().stage == SocketSessionStage::Authenticated
            && it.value().clientDeviceId == clientDeviceId
            && it.key() && it.key()->isValid()) {
            targetSocket = it.key();
            break;
        }
    }
    if (!targetSocket) {
        return false;
    }

    zethropol::agent::transfer::v1::TransferEnvelope tEnv;
    if (!tEnv.ParseFromArray(serializedTransferEnv.constData(), serializedTransferEnv.size())) {
        return false;
    }

    const quint32 nextSrvId = m_serverMsgIds.value(targetSocket, 0) + 1;
    m_serverMsgIds.insert(targetSocket, nextSrvId);

    pb::PairingEnvelope out;
    out.set_protocol_version(AgentCanonicalCodec::kProtocolVersionV1);
    out.set_server_msg_id(nextSrvId);
    *out.mutable_transfer_envelope() = std::move(tEnv);

    std::string bytes;
    if (!out.SerializeToString(&bytes) || static_cast<int>(bytes.size()) > kMaxWireFrameBytes) {
        return false;
    }
    sendEnvelope(targetSocket, QByteArray(bytes.data(), static_cast<int>(bytes.size())));
    return true;
}

bool AgentWireDispatcher::sendDeviceInfoRequestForClient(const QString &clientDeviceId)
{
    if (clientDeviceId.isEmpty()) {
        return false;
    }
    QWebSocket *targetSocket = nullptr;
    QByteArray activeConnId;
    for (auto it = m_socketSessions.constBegin(); it != m_socketSessions.constEnd(); ++it) {
        if (it.value().stage == SocketSessionStage::Authenticated
            && it.value().clientDeviceId == clientDeviceId
            && it.key() && it.key()->isValid()) {
            targetSocket = it.key();
            activeConnId = it.value().connSessionId;
            break;
        }
    }
    if (!targetSocket || activeConnId.size() != 16) {
        return false;
    }

    const quint32 nextSrvId = m_serverMsgIds.value(targetSocket, 0) + 1;
    m_serverMsgIds.insert(targetSocket, nextSrvId);

    pb::PairingEnvelope out;
    out.set_protocol_version(AgentCanonicalCodec::kProtocolVersionV1);
    out.set_server_msg_id(nextSrvId);
    auto *dEnv = out.mutable_device_info_envelope();
    dEnv->set_protocol_version(AgentCanonicalCodec::kProtocolVersionV1);
    dEnv->set_conn_session_id(activeConnId.constData(), 16);
    dEnv->set_seq(nextSrvId);
    dEnv->set_timestamp_epoch_ms(QDateTime::currentMSecsSinceEpoch());
    dEnv->mutable_request();

    std::string bytes;
    if (!out.SerializeToString(&bytes) || static_cast<int>(bytes.size()) > kMaxPairingFrameBytes) {
        return false;
    }
    sendEnvelope(targetSocket, QByteArray(bytes.data(), static_cast<int>(bytes.size())));
    return true;
}

bool AgentWireDispatcher::hasAuthenticatedSessionForClient(const QString &clientDeviceId) const
{
    return activeConnSessionIdForClient(clientDeviceId).size() == 16;
}

QByteArray AgentWireDispatcher::activeConnSessionIdForClient(const QString &clientDeviceId) const
{
    if (clientDeviceId.isEmpty()) {
        return {};
    }
    for (auto it = m_socketSessions.constBegin(); it != m_socketSessions.constEnd(); ++it) {
        if (it.value().stage == SocketSessionStage::Authenticated
            && it.value().clientDeviceId == clientDeviceId
            && it.key() && it.key()->isValid()) {
            return it.value().connSessionId;
        }
    }
    return {};
}

bool AgentWireDispatcher::sendAppManagementEnvelopeForClient(const QString &clientDeviceId,
                                                             const QByteArray &serializedAppMgmtEnv)
{
    if (clientDeviceId.isEmpty() || serializedAppMgmtEnv.isEmpty()) {
        return false;
    }
    QWebSocket *targetSocket = nullptr;
    QByteArray activeConnId;
    for (auto it = m_socketSessions.constBegin(); it != m_socketSessions.constEnd(); ++it) {
        if (it.value().stage == SocketSessionStage::Authenticated
            && it.value().clientDeviceId == clientDeviceId
            && it.key() && it.key()->isValid()) {
            targetSocket = it.key();
            activeConnId = it.value().connSessionId;
            break;
        }
    }
    if (!targetSocket || activeConnId.size() != 16) {
        return false;
    }

    zethropol::agent::apps::v1::AppManagementEnvelope aEnv;
    if (!aEnv.ParseFromArray(serializedAppMgmtEnv.constData(), serializedAppMgmtEnv.size())) {
        return false;
    }

    const quint32 nextSrvId = m_serverMsgIds.value(targetSocket, 0) + 1;
    m_serverMsgIds.insert(targetSocket, nextSrvId);

    pb::PairingEnvelope out;
    out.set_protocol_version(AgentCanonicalCodec::kProtocolVersionV1);
    out.set_session_id(activeConnId.constData(), 16);
    out.set_server_msg_id(nextSrvId);
    *out.mutable_app_management_envelope() = std::move(aEnv);

    std::string bytes;
    if (!out.SerializeToString(&bytes) || static_cast<int>(bytes.size()) > kMaxWireFrameBytes) {
        return false;
    }
    sendEnvelope(targetSocket, QByteArray(bytes.data(), static_cast<int>(bytes.size())));
    return true;
}

bool AgentWireDispatcher::sendRemoteControlEnvelopeForClient(const QString &clientDeviceId,
                                                             const QByteArray &serializedCtrlEnv)
{
    if (clientDeviceId.isEmpty() || serializedCtrlEnv.isEmpty()) {
        return false;
    }
    QWebSocket *targetSocket = nullptr;
    QByteArray activeConnId;
    for (auto it = m_socketSessions.constBegin(); it != m_socketSessions.constEnd(); ++it) {
        if (it.value().stage == SocketSessionStage::Authenticated
            && it.value().clientDeviceId == clientDeviceId
            && it.key() && it.key()->isValid()) {
            targetSocket = it.key();
            activeConnId = it.value().connSessionId;
            break;
        }
    }
    if (!targetSocket || activeConnId.size() != 16) {
        return false;
    }

    zethropol::agent::controls::v1::RemoteControlEnvelope cEnv;
    if (!cEnv.ParseFromArray(serializedCtrlEnv.constData(), serializedCtrlEnv.size())) {
        return false;
    }

    const quint32 nextSrvId = m_serverMsgIds.value(targetSocket, 0) + 1;
    m_serverMsgIds.insert(targetSocket, nextSrvId);

    pb::PairingEnvelope out;
    out.set_protocol_version(AgentCanonicalCodec::kProtocolVersionV1);
    out.set_session_id(activeConnId.constData(), 16);
    out.set_server_msg_id(nextSrvId);
    *out.mutable_remote_control_envelope() = std::move(cEnv);

    std::string bytes;
    if (!out.SerializeToString(&bytes) || static_cast<int>(bytes.size()) > kMaxWireFrameBytes) {
        return false;
    }
    sendEnvelope(targetSocket, QByteArray(bytes.data(), static_cast<int>(bytes.size())));
    return true;
}

bool AgentWireDispatcher::sendCapabilityRevokedNoticeForClient(const QString &clientDeviceId,
                                                               quint32 affectedDirection,
                                                               quint64 revokedCapabilities)
{
    if (clientDeviceId.isEmpty() || revokedCapabilities == 0ULL || !m_proto) {
        return false;
    }
    QWebSocket *targetSocket = nullptr;
    QByteArray activeConnId;
    for (auto it = m_socketSessions.constBegin(); it != m_socketSessions.constEnd(); ++it) {
        if (it.value().stage == SocketSessionStage::Authenticated
            && it.value().clientDeviceId == clientDeviceId
            && it.key() && it.key()->isValid()) {
            targetSocket = it.key();
            activeConnId = it.value().connSessionId;
            break;
        }
    }
    if (!targetSocket || activeConnId.size() != 16) {
        return false;
    }

    const quint32 nextSrvId = m_serverMsgIds.value(targetSocket, 0) + 1;
    m_serverMsgIds.insert(targetSocket, nextSrvId);

    pb::PairingEnvelope out;
    out.set_protocol_version(AgentCanonicalCodec::kProtocolVersionV1);
    out.set_server_msg_id(nextSrvId);
    auto *notice = out.mutable_capability_revoked_notice();
    notice->set_affected_direction(affectedDirection == 1
                                       ? pb::AUTH_DIRECTION_DESKTOP_TO_ANDROID
                                       : pb::AUTH_DIRECTION_ANDROID_TO_DESKTOP);
    notice->set_conn_session_id(activeConnId.constData(), 16);
    notice->set_revoker_device_id(m_proto->serverDeviceId().toStdString());
    notice->set_revocation_seq(nextSrvId);
    notice->set_revoked_capabilities(revokedCapabilities);

    std::string bytes;
    if (!out.SerializeToString(&bytes) || static_cast<int>(bytes.size()) > kMaxPairingFrameBytes) {
        return false;
    }
    sendEnvelope(targetSocket, QByteArray(bytes.data(), static_cast<int>(bytes.size())));
    return true;
}

bool AgentWireDispatcher::sendSessionHello(QWebSocket *socket)
{
    if (!socket || !m_proto) {
        return false;
    }
    // Invalidate any prior session state on this socket
    const auto prev = m_socketSessions.take(socket);
    if (!prev.connSessionId.isEmpty()) {
        m_proto->invalidateConnectionSession(prev.connSessionId);
    }

    QByteArray srvNonce(32, '\0');
    if (RAND_bytes(reinterpret_cast<unsigned char *>(srvNonce.data()), 32) != 1) {
        return false;
    }

    SocketSessionState st;
    st.stage = SocketSessionStage::HelloSent;
    st.serverConnNonce = srvNonce;
    m_socketSessions.insert(socket, st);

    const quint32 curSrvId = m_serverMsgIds.value(socket, 0);
    if (curSrvId == std::numeric_limits<quint32>::max()) {
        emit wireProtocolError(QStringLiteral("SERVER_MSG_ID_EXHAUSTED"));
        socket->close();
        return false;
    }
    const quint32 nextSrvId = curSrvId + 1;
    m_serverMsgIds.insert(socket, nextSrvId);

    pb::PairingEnvelope env;
    env.set_protocol_version(AgentCanonicalCodec::kProtocolVersionV1);
    env.set_server_msg_id(nextSrvId);
    auto *hello = env.mutable_session_hello();
    hello->set_server_device_id(m_proto->serverDeviceId().toStdString());
    hello->set_server_conn_nonce(srvNonce.constData(), static_cast<size_t>(srvNonce.size()));

    std::string bytes;
    if (!env.SerializeToString(&bytes)) {
        return false;
    }
    sendEnvelope(socket, QByteArray(bytes.data(), static_cast<int>(bytes.size())));
    return true;
}

void AgentWireDispatcher::onBinaryFrame(QWebSocket *socket, const QByteArray &frame)
{
    if (!socket || !m_proto) {
        return;
    }
    if (frame.isEmpty() || frame.size() > kMaxWireFrameBytes) {
        recordAuditEvent(QString(), QStringLiteral("Geçersiz çerçeve boyutu"),
                         QStringLiteral("Aşırı büyük veya boş WebSocket ikili çerçevesi reddedildi."),
                         NotificationSeverity::Warning);
        emit wireProtocolError(QStringLiteral("FRAME_SIZE_REJECTED"));
        sendAbortAndClose(socket, {}, pb::PAIR_ERROR_INVALID_FORMAT, QStringLiteral("FRAME_SIZE_REJECTED"));
        return;
    }

    pb::PairingEnvelope in;
    if (!in.ParseFromArray(frame.constData(), frame.size())) {
        recordAuditEvent(QString(), QStringLiteral("Bozuk Protobuf çerçevesi"),
                         QStringLiteral("Ayrıştırılamayan Protobuf mesajı reddedildi."),
                         NotificationSeverity::Warning);
        emit wireProtocolError(QStringLiteral("PROTOBUF_PARSE_FAILED"));
        sendAbortAndClose(socket, {}, pb::PAIR_ERROR_INVALID_FORMAT, QStringLiteral("PROTOBUF_PARSE_FAILED"));
        return;
    }

    const QByteArray sid(in.session_id().data(), static_cast<int>(in.session_id().size()));
    if (in.protocol_version() != AgentCanonicalCodec::kProtocolVersionV1) {
        sendAbortAndClose(socket, sid, pb::PAIR_ERROR_UNSUPPORTED_VERSION, QStringLiteral("UNSUPPORTED_VERSION"));
        return;
    }
    if (in.payload_case() == pb::PairingEnvelope::PAYLOAD_NOT_SET) {
        sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_FORMAT, QStringLiteral("EMPTY_PAYLOAD"));
        return;
    }
    if (in.payload_case() != pb::PairingEnvelope::kTransferEnvelope && frame.size() > kMaxPairingFrameBytes) {
        emit wireProtocolError(QStringLiteral("PAIRING_FRAME_SIZE_REJECTED"));
        sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_FORMAT, QStringLiteral("PAIRING_FRAME_SIZE_REJECTED"));
        return;
    }
    if (in.server_msg_id() != 0 || in.client_msg_id() == 0) {
        sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_STATE, QStringLiteral("INVALID_DIRECTION_COUNTER"));
        return;
    }
    auto activeSessIt = m_socketSessions.find(socket);
    if (activeSessIt != m_socketSessions.end()
        && activeSessIt->stage == SocketSessionStage::Authenticated
        && in.payload_case() != pb::PairingEnvelope::kSessionHello) {
        if (in.client_msg_id() <= activeSessIt->lastClientMsgId) {
            emit wireProtocolError(QStringLiteral("STALE_OR_DUPLICATE_CLIENT_MSG_ID"));
            return;
        }
        activeSessIt->lastClientMsgId = in.client_msg_id();
    }

    const qint64 now = QDateTime::currentSecsSinceEpoch();
    pb::PairingEnvelope out;
    out.set_protocol_version(AgentCanonicalCodec::kProtocolVersionV1);
    if (!sid.isEmpty()) {
        out.set_session_id(sid.constData(), static_cast<size_t>(sid.size()));
    }
    const quint32 curSrvId = m_serverMsgIds.value(socket, 0);
    if (curSrvId == std::numeric_limits<quint32>::max()) {
        emit wireProtocolError(QStringLiteral("SERVER_MSG_ID_EXHAUSTED"));
        sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_SESSION, QStringLiteral("SERVER_MSG_ID_EXHAUSTED"));
        return;
    }
    const quint32 nextSrvId = curSrvId + 1;

    switch (in.payload_case()) {
    case pb::PairingEnvelope::kPairHello: {
        const auto &h = in.pair_hello();
        QByteArray srvNonce;
        const DeviceError err = m_proto->handlePairHello(
            in.client_msg_id(), sid,
            QString::fromStdString(h.client_device_id()),
            QByteArray(h.client_nonce().data(), static_cast<int>(h.client_nonce().size())),
            QByteArray(h.client_pub_key_spki().data(), static_cast<int>(h.client_pub_key_spki().size())),
            now, &srvNonce);
        if (!err.isOk()) {
            recordAuditEvent(QString::fromStdString(h.client_device_id()),
                             QStringLiteral("PairHello reddedildi"), err.message, NotificationSeverity::Warning);
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_STATE, QStringLiteral("PAIR_HELLO_REJECTED"));
            return;
        }
        m_activePairingSocket = socket;
        const QString sanitizedName = sanitizeDeviceName(QString::fromStdString(h.client_device_name()));
        if (!sanitizedName.isEmpty()) {
            m_pendingClientNames.insert(QString::fromStdString(h.client_device_id()), sanitizedName);
        }
        const QByteArray srvSpki = m_proto->serverPublicKeySpkiDer();
        auto *ack = out.mutable_pair_hello_ack();
        ack->set_server_device_id(m_proto->serverDeviceId().toStdString());
        ack->set_server_nonce(srvNonce.constData(), static_cast<size_t>(srvNonce.size()));
        ack->set_server_pub_key_spki(srvSpki.constData(), static_cast<size_t>(srvSpki.size()));
        ack->set_capabilities(0x3f);
        break;
    }
    case pb::PairingEnvelope::kPairProof: {
        QByteArray srvHmac;
        const auto &p = in.pair_proof();
        const DeviceError err = m_proto->handlePairProof(
            in.client_msg_id(),
            QByteArray(p.client_qr_hmac().data(), static_cast<int>(p.client_qr_hmac().size())),
            &srvHmac);
        if (!err.isOk()) {
            recordAuditEvent(QString(), QStringLiteral("PairProof HMAC hatası"), err.message, NotificationSeverity::Warning);
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_HMAC, QStringLiteral("INVALID_HMAC"));
            return;
        }
        out.mutable_pair_proof_ack()->set_server_qr_hmac(srvHmac.constData(), static_cast<size_t>(srvHmac.size()));
        break;
    }
    case pb::PairingEnvelope::kPairAuth: {
        QByteArray srvSig, sasTag;
        const auto &a = in.pair_auth();
        const DeviceError err = m_proto->handlePairAuth(
            in.client_msg_id(),
            QByteArray(a.client_signature_der().data(), static_cast<int>(a.client_signature_der().size())),
            &srvSig, &sasTag);
        if (!err.isOk()) {
            recordAuditEvent(QString(), QStringLiteral("PairAuth imza hatası"), err.message, NotificationSeverity::Warning);
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_SIGNATURE, QStringLiteral("INVALID_SIGNATURE"));
            return;
        }
        out.mutable_pair_auth_ack()->set_server_signature_der(srvSig.constData(), static_cast<size_t>(srvSig.size()));
        m_serverMsgIds.insert(socket, nextSrvId);
        out.set_server_msg_id(nextSrvId);
        {
            std::string serializedAuthAck;
            if (out.SerializeToString(&serializedAuthAck)) {
                sendEnvelope(socket, QByteArray(serializedAuthAck.data(), static_cast<int>(serializedAuthAck.size())));
            }
        }
        // Immediately follow PairAuthAck with PairSas carrying sas_confirmation_tag
        const quint32 sasSrvId = nextSrvId + 1;
        m_serverMsgIds.insert(socket, sasSrvId);
        pb::PairingEnvelope sasEnv;
        sasEnv.set_protocol_version(AgentCanonicalCodec::kProtocolVersionV1);
        if (!sid.isEmpty()) {
            sasEnv.set_session_id(sid.constData(), static_cast<size_t>(sid.size()));
        }
        sasEnv.set_server_msg_id(sasSrvId);
        sasEnv.mutable_pair_sas()->set_sas_confirmation_tag(sasTag.constData(), static_cast<size_t>(sasTag.size()));
        std::string serializedSas;
        if (sasEnv.SerializeToString(&serializedSas)) {
            sendEnvelope(socket, QByteArray(serializedSas.data(), static_cast<int>(serializedSas.size())));
        }
        emit pairingSasReady(m_proto->sasCode());
        return;
    }
    case pb::PairingEnvelope::kPairUserConfirmation: {
        const auto &c = in.pair_user_confirmation();
        const DeviceError err = m_proto->handleRemoteUserConfirmation(
            in.client_msg_id(),
            QString::fromStdString(c.approver_device_id()),
            QString::fromStdString(c.peer_device_id()),
            QByteArray(c.transcript_hash().data(), static_cast<int>(c.transcript_hash().size())),
            QByteArray(c.sas_confirmation_tag().data(), static_cast<int>(c.sas_confirmation_tag().size())),
            c.approved(),
            now);
        if (!err.isOk()) {
            recordAuditEvent(QString::fromStdString(c.approver_device_id()),
                             QStringLiteral("Uzaktan SAS onayı reddedildi"), err.message, NotificationSeverity::Warning);
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_USER_REJECTED, QStringLiteral("REMOTE_SAS_REJECTED"));
            return;
        }
        sendPairCompleteIfReady(socket);
        return;
    }
    case pb::PairingEnvelope::kPairCompleteAck: {
        const auto &ca = in.pair_complete_ack();
        const QByteArray tHash(ca.transcript_hash().data(), static_cast<int>(ca.transcript_hash().size()));
        const DeviceError err = m_proto->handlePairCompleteAck(in.client_msg_id(), tHash, ca.ack(), now);
        if (!err.isOk()) {
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_STATE, QStringLiteral("PAIR_COMPLETE_ACK_REJECTED"));
            return;
        }
        auto *fin = out.mutable_pair_finalized();
        fin->set_transcript_hash(tHash.constData(), static_cast<size_t>(tHash.size()));
        fin->set_trust_established(true);
        break;
    }
    case pb::PairingEnvelope::kPairFinalizedAck: {
        const auto &fa = in.pair_finalized_ack();
        const QByteArray tHash(fa.transcript_hash().data(), static_cast<int>(fa.transcript_hash().size()));
        const DeviceError err = m_proto->handlePairFinalizedAck(in.client_msg_id(), tHash, fa.ack());
        if (!err.isOk()) {
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_STATE, QStringLiteral("PAIR_FINALIZED_ACK_REJECTED"));
            return;
        }
        const QString clientId = m_proto->activeClientDeviceId();
        if (!clientId.isEmpty()) {
            persistPeerTrust(clientId, /*isFinalTrusted=*/true);
        }
        return;
    }
    case pb::PairingEnvelope::kSessionHello: {
        // Client-triggered reconnect request: respond with fresh server SessionHello
        if (!sendSessionHello(socket)) {
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_STATE, QStringLiteral("SESSION_HELLO_FAILED"));
        }
        return;
    }
    case pb::PairingEnvelope::kSessionHelloAck: {
        auto it = m_socketSessions.find(socket);
        if (it == m_socketSessions.end() || it->stage != SocketSessionStage::HelloSent) {
            emit wireProtocolError(QStringLiteral("UNEXPECTED_SESSION_HELLO_ACK"));
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_STATE, QStringLiteral("UNEXPECTED_SESSION_HELLO_ACK"));
            return;
        }
        const auto &ack = in.session_hello_ack();
        const QString clientId = QString::fromStdString(ack.client_device_id());
        const QByteArray clientNonce(ack.client_conn_nonce().data(), static_cast<int>(ack.client_conn_nonce().size()));
        if (!AgentCanonicalCodec::isValidLowerUuidV4(clientId) || clientNonce.size() != 32) {
            emit wireProtocolError(QStringLiteral("INVALID_SESSION_HELLO_ACK"));
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_FORMAT, QStringLiteral("INVALID_SESSION_HELLO_ACK"));
            return;
        }
        const AgentPairedPeer *peer = m_proto->peer(clientId);
        if (!peer || peer->trustState != AgentPeerTrustState::Trusted) {
            emit wireProtocolError(QStringLiteral("UNTRUSTED_PEER_SESSION"));
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_SESSION, QStringLiteral("UNTRUSTED_PEER_SESSION"));
            return;
        }
        it->clientDeviceId = clientId;
        it->clientConnNonce = clientNonce;
        it->clientDeviceName = sanitizeDeviceName(QString::fromStdString(ack.client_device_name()));
        it->stage = SocketSessionStage::HelloAcked;
        return;
    }
    case pb::PairingEnvelope::kSessionAuth: {
        auto it = m_socketSessions.find(socket);
        if (it == m_socketSessions.end() || it->stage != SocketSessionStage::HelloAcked) {
            emit wireProtocolError(QStringLiteral("UNEXPECTED_SESSION_AUTH"));
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_STATE, QStringLiteral("UNEXPECTED_SESSION_AUTH"));
            return;
        }
        const auto &sa = in.session_auth();
        const QByteArray claimedConnId(sa.conn_session_id().data(), static_cast<int>(sa.conn_session_id().size()));
        const QByteArray clientSig(sa.client_signature_der().data(), static_cast<int>(sa.client_signature_der().size()));
        if (claimedConnId.size() != 16 || clientSig.isEmpty()) {
            emit wireProtocolError(QStringLiteral("INVALID_SESSION_AUTH_FIELDS"));
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_FORMAT, QStringLiteral("INVALID_SESSION_AUTH_FIELDS"));
            return;
        }
        QByteArray computedConnId;
        QByteArray srvSig;
        const DeviceError err = m_proto->verifyClientSessionAuth(
            it->clientDeviceId, it->serverConnNonce, it->clientConnNonce, clientSig,
            &computedConnId, &srvSig);
        if (!err.isOk() || !AgentCrypto::constantTimeEquals(computedConnId, claimedConnId)) {
            emit wireProtocolError(QStringLiteral("SESSION_AUTH_FAILED"));
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_SIGNATURE, QStringLiteral("SESSION_AUTH_FAILED"));
            return;
        }
        it->connSessionId = computedConnId;
        it->stage = SocketSessionStage::Authenticated;
        it->lastClientMsgId = in.client_msg_id();
        it->lastDeviceInfoSeq = 0;
        it->lastNotificationSeq = 0;
        if (!it->clientDeviceName.isEmpty()) {
            applyVerifiedDeviceName(it->clientDeviceId, it->clientDeviceName);
        }
        auto *ack = out.mutable_session_auth_ack();
        ack->set_conn_session_id(computedConnId.constData(), static_cast<size_t>(computedConnId.size()));
        ack->set_server_signature_der(srvSig.constData(), static_cast<size_t>(srvSig.size()));
        emit sessionAuthenticated(it->clientDeviceId, computedConnId);
        break;
    }
    case pb::PairingEnvelope::kAuthReadyRequest: {
        const auto &r = in.auth_ready_request();
        const QByteArray reqConnId(r.conn_session_id().data(), static_cast<int>(r.conn_session_id().size()));
        const auto sessIt = m_socketSessions.constFind(socket);
        if (sessIt != m_socketSessions.constEnd()
            && (sessIt->stage != SocketSessionStage::Authenticated
                || !AgentCrypto::constantTimeEquals(sessIt->connSessionId, reqConnId))) {
            emit wireProtocolError(QStringLiteral("AUTH_READY_SESSION_MISMATCH"));
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_SESSION, QStringLiteral("AUTH_READY_SESSION_MISMATCH"));
            return;
        }
        const QString reqSenderId = QString::fromStdString(r.sender_device_id());
        const QString reqReceiverId = QString::fromStdString(r.receiver_device_id());
        const QString peerId = (reqSenderId == m_proto->serverDeviceId()) ? reqReceiverId : reqSenderId;
        if (sessIt != m_socketSessions.constEnd() && peerId != sessIt->clientDeviceId) {
            emit wireProtocolError(QStringLiteral("AUTH_READY_PEER_MISMATCH"));
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_SESSION, QStringLiteral("AUTH_READY_PEER_MISMATCH"));
            return;
        }
        QByteArray digest;
        quint64 granted = 0;
        bool ready = false;
        const DeviceError err = m_proto->handleAuthReadyRequest(
            static_cast<quint32>(r.direction()),
            reqConnId,
            r.request_id(),
            reqSenderId,
            reqReceiverId,
            r.requested_capabilities(),
            &digest, &granted, &ready);
        if (!err.isOk()) {
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_SESSION, QStringLiteral("AUTH_READY_REJECTED"));
            return;
        }
        auto *ack = out.mutable_auth_ready_ack();
        ack->set_direction(r.direction());
        ack->set_conn_session_id(r.conn_session_id());
        ack->set_request_id(r.request_id());
        ack->set_request_digest(digest.constData(), static_cast<size_t>(digest.size()));
        ack->set_responder_device_id(m_proto->serverDeviceId().toStdString());
        ack->set_peer_device_id(peerId.toStdString());
        ack->set_granted_capabilities(granted);
        ack->set_ready(ready);
        if (ready && sessIt != m_socketSessions.constEnd()) {
            emit sessionAuthorized(sessIt->clientDeviceId, reqConnId);
        }
        break;
    }
    case pb::PairingEnvelope::kTransferEnvelope: {
        const auto sessIt = m_socketSessions.constFind(socket);
        if (sessIt == m_socketSessions.constEnd() || sessIt->stage != SocketSessionStage::Authenticated) {
            emit wireProtocolError(QStringLiteral("UNAUTHENTICATED_TRANSFER_FRAME"));
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_SESSION, QStringLiteral("UNAUTHENTICATED_TRANSFER_FRAME"));
            return;
        }
        const auto &tEnv = in.transfer_envelope();
        const QByteArray tConnId(tEnv.conn_session_id().data(), static_cast<int>(tEnv.conn_session_id().size()));
        if (tConnId.size() != 16 || !AgentCrypto::constantTimeEquals(tConnId, sessIt->connSessionId)) {
            emit wireProtocolError(QStringLiteral("TRANSFER_SESSION_MISMATCH"));
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_SESSION, QStringLiteral("TRANSFER_SESSION_MISMATCH"));
            return;
        }
        if (!m_transferSession) {
            emit wireProtocolError(QStringLiteral("TRANSFER_SESSION_UNAVAILABLE"));
            return;
        }
        std::string serializedTransfer;
        if (tEnv.SerializeToString(&serializedTransfer)) {
            m_transferSession->handleIncomingFrame(
                sessIt->clientDeviceId,
                QByteArray(serializedTransfer.data(), static_cast<int>(serializedTransfer.size())));
        }
        return;
    }
    case pb::PairingEnvelope::kCapabilityRevokedNotice: {
        const auto sessIt = m_socketSessions.constFind(socket);
        if (sessIt == m_socketSessions.constEnd() || sessIt->stage != SocketSessionStage::Authenticated) {
            emit wireProtocolError(QStringLiteral("UNAUTHENTICATED_REVOKE_NOTICE"));
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_SESSION, QStringLiteral("UNAUTHENTICATED_REVOKE_NOTICE"));
            return;
        }
        const auto &notice = in.capability_revoked_notice();
        const QByteArray nConnId(notice.conn_session_id().data(), static_cast<int>(notice.conn_session_id().size()));
        if (nConnId.size() != 16 || !AgentCrypto::constantTimeEquals(nConnId, sessIt->connSessionId)
            || QString::fromStdString(notice.revoker_device_id()) != sessIt->clientDeviceId) {
            emit wireProtocolError(QStringLiteral("REVOKE_SESSION_MISMATCH"));
            return;
        }
        const quint64 revokedBits = notice.revoked_capabilities();
        if (revokedBits != 0ULL) {
            m_proto->revokeCapabilityForSession(
                sessIt->connSessionId,
                static_cast<quint32>(notice.affected_direction()),
                revokedBits);
            emit capabilityRevokedByPeer(
                sessIt->clientDeviceId,
                static_cast<quint32>(notice.affected_direction()),
                revokedBits);
        }
        return;
    }
    case pb::PairingEnvelope::kDeviceInfoEnvelope: {
        auto sessIt = m_socketSessions.find(socket);
        if (sessIt == m_socketSessions.end() || sessIt->stage != SocketSessionStage::Authenticated) {
            emit wireProtocolError(QStringLiteral("UNAUTHENTICATED_DEVICE_INFO_FRAME"));
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_SESSION, QStringLiteral("UNAUTHENTICATED_DEVICE_INFO_FRAME"));
            return;
        }
        const auto &dEnv = in.device_info_envelope();
        const QByteArray dConnId(dEnv.conn_session_id().data(), static_cast<int>(dEnv.conn_session_id().size()));
        if (dEnv.protocol_version() != AgentCanonicalCodec::kProtocolVersionV1
            || dConnId.size() != 16
            || !AgentCrypto::constantTimeEquals(dConnId, sessIt->connSessionId)) {
            emit wireProtocolError(QStringLiteral("DEVICE_INFO_SESSION_MISMATCH"));
            return;
        }
        if (!m_proto->canExecuteIncomingOperation(
                sessIt->clientDeviceId, dConnId, 2 /*ANDROID_TO_DESKTOP*/, AgentProtocolSession::kCapDeviceInfoBit)) {
            emit wireProtocolError(QStringLiteral("DEVICE_INFO_PERMISSION_DENIED"));
            return;
        }
        if (dEnv.seq() == 0 || dEnv.seq() <= sessIt->lastDeviceInfoSeq) {
            emit wireProtocolError(QStringLiteral("STALE_OR_DUPLICATE_DEVICE_INFO_SEQ"));
            return;
        }
        sessIt->lastDeviceInfoSeq = dEnv.seq();
        std::string serializedDeviceInfo;
        if (dEnv.SerializeToString(&serializedDeviceInfo)) {
            emit deviceInfoEnvelopeReceived(
                sessIt->clientDeviceId,
                QByteArray(serializedDeviceInfo.data(), static_cast<int>(serializedDeviceInfo.size())));
        }
        return;
    }
    case pb::PairingEnvelope::kNotificationEnvelope: {
        auto sessIt = m_socketSessions.find(socket);
        if (sessIt == m_socketSessions.end() || sessIt->stage != SocketSessionStage::Authenticated) {
            emit wireProtocolError(QStringLiteral("UNAUTHENTICATED_NOTIFICATION_FRAME"));
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_SESSION, QStringLiteral("UNAUTHENTICATED_NOTIFICATION_FRAME"));
            return;
        }
        const auto &nEnv = in.notification_envelope();
        const QByteArray nConnId(nEnv.conn_session_id().data(), static_cast<int>(nEnv.conn_session_id().size()));
        if (nEnv.protocol_version() != AgentCanonicalCodec::kProtocolVersionV1
            || nConnId.size() != 16
            || !AgentCrypto::constantTimeEquals(nConnId, sessIt->connSessionId)) {
            emit wireProtocolError(QStringLiteral("NOTIFICATION_SESSION_MISMATCH"));
            return;
        }
        if (!m_proto->canExecuteIncomingOperation(
                sessIt->clientDeviceId, nConnId, 2 /*ANDROID_TO_DESKTOP*/, AgentProtocolSession::kCapNotificationsBit)) {
            emit wireProtocolError(QStringLiteral("NOTIFICATION_PERMISSION_DENIED"));
            sendCapabilityRevokedNoticeForClient(
                sessIt->clientDeviceId, 2 /*ANDROID_TO_DESKTOP*/, AgentProtocolSession::kCapNotificationsBit);
            return;
        }
        if (nEnv.seq() == 0 || nEnv.seq() <= sessIt->lastNotificationSeq) {
            emit wireProtocolError(QStringLiteral("STALE_OR_DUPLICATE_NOTIFICATION_SEQ"));
            return;
        }
        sessIt->lastNotificationSeq = nEnv.seq();
        std::string serializedNotif;
        if (nEnv.SerializeToString(&serializedNotif)) {
            emit notificationEnvelopeReceived(
                sessIt->clientDeviceId,
                QByteArray(serializedNotif.data(), static_cast<int>(serializedNotif.size())));
        }
        return;
    }
    case pb::PairingEnvelope::kAppManagementEnvelope: {
        auto sessIt = m_socketSessions.find(socket);
        if (sessIt == m_socketSessions.end() || sessIt->stage != SocketSessionStage::Authenticated) {
            emit wireProtocolError(QStringLiteral("UNAUTHENTICATED_APP_MANAGEMENT_FRAME"));
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_SESSION, QStringLiteral("UNAUTHENTICATED_APP_MANAGEMENT_FRAME"));
            return;
        }
        const auto &aEnv = in.app_management_envelope();
        const QByteArray aConnId(aEnv.conn_session_id().data(), static_cast<int>(aEnv.conn_session_id().size()));
        if (aEnv.protocol_version() != AgentCanonicalCodec::kProtocolVersionV1
            || aConnId.size() != 16
            || !AgentCrypto::constantTimeEquals(aConnId, sessIt->connSessionId)) {
            emit wireProtocolError(QStringLiteral("APP_MANAGEMENT_SESSION_MISMATCH"));
            return;
        }
        if (aEnv.seq() == 0 || aEnv.seq() <= sessIt->lastAppManagementSeq) {
            emit wireProtocolError(QStringLiteral("STALE_OR_DUPLICATE_APP_MANAGEMENT_SEQ"));
            return;
        }
        sessIt->lastAppManagementSeq = aEnv.seq();
        std::string serializedAppMgmt;
        if (aEnv.SerializeToString(&serializedAppMgmt)) {
            emit appManagementEnvelopeReceived(
                sessIt->clientDeviceId,
                QByteArray(serializedAppMgmt.data(), static_cast<int>(serializedAppMgmt.size())));
        }
        return;
    }
    case pb::PairingEnvelope::kRemoteControlEnvelope: {
        auto sessIt = m_socketSessions.find(socket);
        if (sessIt == m_socketSessions.end() || sessIt->stage != SocketSessionStage::Authenticated) {
            emit wireProtocolError(QStringLiteral("UNAUTHENTICATED_REMOTE_CONTROL_FRAME"));
            sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_SESSION, QStringLiteral("UNAUTHENTICATED_REMOTE_CONTROL_FRAME"));
            return;
        }
        const auto &cEnv = in.remote_control_envelope();
        const QByteArray cConnId(cEnv.conn_session_id().data(), static_cast<int>(cEnv.conn_session_id().size()));
        if (cEnv.protocol_version() != AgentCanonicalCodec::kProtocolVersionV1
            || cConnId.size() != 16
            || !AgentCrypto::constantTimeEquals(cConnId, sessIt->connSessionId)) {
            emit wireProtocolError(QStringLiteral("REMOTE_CONTROL_SESSION_MISMATCH"));
            return;
        }
        if (cEnv.seq() == 0 || cEnv.seq() <= sessIt->lastRemoteControlSeq) {
            emit wireProtocolError(QStringLiteral("STALE_OR_DUPLICATE_REMOTE_CONTROL_SEQ"));
            return;
        }
        sessIt->lastRemoteControlSeq = cEnv.seq();
        std::string serializedCtrl;
        if (cEnv.SerializeToString(&serializedCtrl)) {
            emit remoteControlEnvelopeReceived(
                sessIt->clientDeviceId,
                QByteArray(serializedCtrl.data(), static_cast<int>(serializedCtrl.size())));
        }
        return;
    }
    default:
        sendAbortAndClose(socket, sid, pb::PAIR_ERROR_INVALID_STATE, QStringLiteral("UNEXPECTED_MESSAGE"));
        return;
    }

    m_serverMsgIds.insert(socket, nextSrvId);
    out.set_server_msg_id(nextSrvId);
    std::string serialized;
    if (out.SerializeToString(&serialized)) {
        sendEnvelope(socket, QByteArray(serialized.data(), static_cast<int>(serialized.size())));
    }
}

} // namespace zethropol::devicecenter::agent
