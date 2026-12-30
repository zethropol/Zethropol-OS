#include <QtTest>

#include "agent/AgentCanonicalCodec.h"
#include "agent/AgentConnectionAdapter.h"
#include "agent/AgentCrypto.h"
#include "agent/AgentIdentityStore.h"
#include "agent/AgentProtocolSession.h"
#include "agent/AgentTlsServer.h"
#include "agent/AgentWireDispatcher.h"
#include "agent/TransferProtocolValidator.h"
#include "transports/ConnectionManager.h"
#include "core/DeviceRegistry.h"
#include "notifications/NotificationService.h"
#include "ui/DeviceCenterController.h"
#include "zethropol_agent_pairing_v1.pb.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QSslConfiguration>
#include <QTemporaryDir>
#include <QWebSocket>

#include <sys/stat.h>

using namespace zethropol::devicecenter;
using namespace zethropol::devicecenter::agent;

class DeviceCenterAgentTest : public QObject {
    Q_OBJECT

private slots:
    void identityStoreAtomicAndCorruptPreservation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString subDir = dir.filePath(QStringLiteral("agent-id"));

        AgentIdentityStore store1(subDir);
        QVERIFY(store1.ensureOrLoad().isOk());
        QVERIFY(store1.isLoaded());
        QCOMPARE(store1.publicKeySpkiDer().size(), 91);

        // Verify 0700 directory and 0600 key permissions
        struct stat dst{};
        QCOMPARE(::stat(subDir.toUtf8().constData(), &dst), 0);
        QCOMPARE(dst.st_mode & 0777, mode_t(0700));
        struct stat kst{};
        QCOMPARE(::stat(store1.identityKeyPath().toUtf8().constData(), &kst), 0);
        QCOMPARE(kst.st_mode & 0777, mode_t(0600));

        // Reloading preserves exact same SPKI
        AgentIdentityStore store2(subDir);
        QVERIFY(store2.ensureOrLoad().isOk());
        QCOMPARE(store2.publicKeySpkiDer(), store1.publicKeySpkiDer());

        // Sign & verify roundtrip
        QByteArray sig;
        const QByteArray msg = QByteArrayLiteral("ZETHROPOL-TEST-ROUNDTRIP");
        QVERIFY(store2.signSha256Ecdsa(msg, &sig).isOk());
        QVERIFY(AgentCrypto::verifyP256EcdsaDer(store2.publicKeySpkiDer(), msg, sig));

        // Corrupt file must NOT be overwritten
        QTemporaryDir dir2;
        QVERIFY(dir2.isValid());
        const QString corruptPath = dir2.filePath(QStringLiteral("identity_p256.pem"));
        {
            QFile f(corruptPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("CORRUPT_KEY_DO_NOT_OVERWRITE");
        }
        AgentIdentityStore storeCorrupt(dir2.path());
        QVERIFY(!storeCorrupt.ensureOrLoad().isOk());
        QFile fCheck(corruptPath);
        QVERIFY(fCheck.open(QIODevice::ReadOnly));
        QCOMPARE(fCheck.readAll(), QByteArrayLiteral("CORRUPT_KEY_DO_NOT_OVERWRITE"));
    }

    void stage15VectorsAndSignatures()
    {
        const QString vecPath = QStringLiteral(QT_TESTCASE_SOURCEDIR) + QStringLiteral("/../../tests/vectors/pairing_test_vectors_v1.json");
        QFile f(vecPath);
        QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(vecPath));
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        const QJsonObject inp = root.value(QStringLiteral("inputs")).toObject();
        const QJsonObject can = root.value(QStringLiteral("canonical_inputs")).toObject();
        const QJsonObject exp = root.value(QStringLiteral("expected_outputs")).toObject();

        const QByteArray sid = QByteArray::fromHex(inp.value(QStringLiteral("session_id_hex")).toString().toLatin1());
        const QByteArray invN = QByteArray::fromHex(inp.value(QStringLiteral("invitation_nonce_hex")).toString().toLatin1());
        const QByteArray qrSec = QByteArray::fromHex(inp.value(QStringLiteral("qr_secret_hex")).toString().toLatin1());
        const QByteArray pin = QByteArray::fromHex(inp.value(QStringLiteral("server_cert_sha256_pin_hex")).toString().toLatin1());
        const QByteArray newPin = QByteArray::fromHex(inp.value(QStringLiteral("new_cert_sha256_pin_hex")).toString().toLatin1());
        const QString srvId = inp.value(QStringLiteral("server_device_id")).toString();
        const QString cliId = inp.value(QStringLiteral("client_device_id")).toString();
        const QByteArray srvN = QByteArray::fromHex(inp.value(QStringLiteral("server_nonce_hex")).toString().toLatin1());
        const QByteArray cliN = QByteArray::fromHex(inp.value(QStringLiteral("client_nonce_hex")).toString().toLatin1());
        const QByteArray srvSpki = QByteArray::fromHex(inp.value(QStringLiteral("server_pub_key_spki_hex")).toString().toLatin1());
        const QByteArray cliSpki = QByteArray::fromHex(inp.value(QStringLiteral("client_pub_key_spki_hex")).toString().toLatin1());

        const QByteArray t1 = AgentCanonicalCodec::buildT1(1, sid, invN, pin, srvId, cliId, srvSpki, cliSpki, srvN, cliN);
        QCOMPARE(t1.size(), 426);
        QCOMPARE(QString::fromLatin1(t1.toHex()), can.value(QStringLiteral("t1_hex")).toString());
        const QByteArray t1Hash = AgentCrypto::sha256(t1);
        QCOMPARE(QString::fromLatin1(t1Hash.toHex()), exp.value(QStringLiteral("t1_hash_hex")).toString());

        const QByteArray cliHmac = AgentCrypto::computeClientQrHmac(qrSec, t1Hash);
        const QByteArray srvHmac = AgentCrypto::computeServerQrHmac(qrSec, t1Hash, cliHmac);
        QCOMPARE(QString::fromLatin1(cliHmac.toHex()), exp.value(QStringLiteral("client_qr_hmac_hex")).toString());
        QCOMPARE(QString::fromLatin1(srvHmac.toHex()), exp.value(QStringLiteral("server_qr_hmac_hex")).toString());

        const QByteArray t2 = AgentCanonicalCodec::buildT2(t1Hash, cliHmac, srvHmac);
        QCOMPARE(t2.size(), 120);
        QCOMPARE(QString::fromLatin1(t2.toHex()), can.value(QStringLiteral("t2_hex")).toString());
        const QByteArray t2Hash = AgentCrypto::sha256(t2);
        QCOMPARE(QString::fromLatin1(t2Hash.toHex()), exp.value(QStringLiteral("t2_hash_hex")).toString());

        const SasResult sas = AgentCrypto::deriveSasAndTag(qrSec, srvN, cliN, t2Hash);
        QVERIFY(sas.ok);
        QCOMPARE(QString::fromLatin1(sas.prk.toHex()), exp.value(QStringLiteral("hkdf_prk_hex")).toString());
        QCOMPARE(QString::fromLatin1(sas.sasConfirmKey.toHex()), exp.value(QStringLiteral("sas_confirm_key_hex")).toString());
        QCOMPARE(sas.sasCode, exp.value(QStringLiteral("sas_code")).toString());
        QCOMPARE(QString::fromLatin1(sas.sasConfirmationTag.toHex()), exp.value(QStringLiteral("sas_confirmation_tag_hex")).toString());

        const QByteArray fin = AgentCanonicalCodec::buildFinalizeInput(1, sid, cliId, srvId, t2Hash);
        QCOMPARE(fin.size(), 157);
        QCOMPARE(QString::fromLatin1(fin.toHex()), can.value(QStringLiteral("finalize_input_hex")).toString());

        const QByteArray rot = AgentCanonicalCodec::buildCertRotationInput(srvId, 2, pin, newPin, 1765000000ULL, 1796536000ULL);
        QCOMPARE(rot.size(), 153);
        QCOMPARE(QString::fromLatin1(rot.toHex()), can.value(QStringLiteral("cert_rot_input_hex")).toString());

        const QByteArray conn = AgentCanonicalCodec::buildConnContext(1, pin, srvId, cliId, srvN, cliN);
        QCOMPARE(conn.size(), 205);
        QCOMPARE(QString::fromLatin1(conn.toHex()), can.value(QStringLiteral("conn_context_hex")).toString());
        const QByteArray connHash = AgentCrypto::sha256(conn);
        QCOMPARE(QString::fromLatin1(connHash.toHex()), exp.value(QStringLiteral("conn_hash_hex")).toString());

        const QByteArray authReq = AgentCanonicalCodec::buildAuthReadyRequestBytes(connHash.left(16), 1, 1, srvId, cliId, 63);
        QCOMPARE(authReq.size(), 141);
        QCOMPARE(QString::fromLatin1(AgentCrypto::sha256(authReq).toHex()), exp.value(QStringLiteral("auth_req_digest_hex")).toString());

        // 6/6 positive DER signatures
        const QJsonArray pos = root.value(QStringLiteral("signature_vectors")).toObject().value(QStringLiteral("positive")).toArray();
        QCOMPARE(pos.size(), 6);
        QByteArray firstSig, firstMsg, firstPk;
        for (int i = 0; i < pos.size(); ++i) {
            const QJsonObject v = pos[i].toObject();
            const QByteArray pk = QByteArray::fromHex(inp.value(v.value(QStringLiteral("public_key_ref")).toString()).toString().toLatin1());
            const QByteArray sig = QByteArray::fromHex(v.value(QStringLiteral("signature_der_hex")).toString().toLatin1());
            QByteArray msg;
            if (v.contains(QStringLiteral("message_ref"))) {
                msg = QByteArray::fromHex(can.value(v.value(QStringLiteral("message_ref")).toString()).toString().toLatin1());
            } else {
                msg = v.value(QStringLiteral("message_ascii_prefix")).toString().toLatin1()
                    + QByteArray::fromHex(exp.value(v.value(QStringLiteral("message_suffix_ref")).toString()).toString().toLatin1());
            }
            QVERIFY(AgentCrypto::verifyP256EcdsaDer(pk, msg, sig));
            if (i == 0) { firstSig = sig; firstMsg = msg; firstPk = pk; }
        }

        // 3/3 negative + trailing byte
        QByteArray badSig = firstSig;
        badSig[badSig.size() - 1] = static_cast<char>(badSig[badSig.size() - 1] ^ 0x01);
        QVERIFY(!AgentCrypto::verifyP256EcdsaDer(firstPk, firstMsg, badSig));
        QVERIFY(!AgentCrypto::verifyP256EcdsaDer(srvSpki, firstMsg, firstSig));
        QByteArray badMsg = firstMsg;
        badMsg[badMsg.size() - 1] = static_cast<char>(badMsg[badMsg.size() - 1] ^ 0x01);
        QVERIFY(!AgentCrypto::verifyP256EcdsaDer(firstPk, badMsg, firstSig));
        QByteArray trailingSig = firstSig;
        trailingSig.append('\0');
        QVERIFY(!AgentCrypto::verifyP256EcdsaDer(firstPk, firstMsg, trailingSig));
    }

    void tls13WebSocketServerAndPinCheck()
    {
        AgentTlsServer server;
        QVERIFY(server.startListening(QHostAddress::LocalHost, 0));
        QVERIFY(server.isListening());
        QCOMPARE(server.certSha256Pin().size(), 32);

        AgentConnectionAdapter adapter(&server);
        QCOMPARE(adapter.state(), AdapterState::Available);

        QWebSocket client;
        QSslConfiguration clientSsl = QSslConfiguration::defaultConfiguration();
        clientSsl.setProtocol(QSsl::TlsV1_3);
        clientSsl.setPeerVerifyMode(QSslSocket::VerifyNone); // Pin verified manually below
        client.setSslConfiguration(clientSsl);

        QSignalSpy srvRecvSpy(&server, &AgentTlsServer::binaryFrameReceived);
        QSignalSpy cliConnSpy(&client, &QWebSocket::connected);
        client.open(QUrl(QStringLiteral("wss://127.0.0.1:%1").arg(server.serverPort())));
        QVERIFY(cliConnSpy.wait(3000));

        const QSslCertificate peerCert = client.sslConfiguration().peerCertificate();
        QVERIFY(!peerCert.isNull());
        QCOMPARE(AgentCrypto::sha256(peerCert.toDer()), server.certSha256Pin());

        client.sendBinaryMessage(QByteArrayLiteral("ping-tls13"));
        QVERIFY(srvRecvSpy.wait(3000));
        QCOMPARE(srvRecvSpy.first().at(1).toByteArray(), QByteArrayLiteral("ping-tls13"));
        client.close();
    }

    void pairingPendingTrustRecoverySessionAuthAndRevocation()
    {
        QTemporaryDir srvDir, cliDir;
        QVERIFY(srvDir.isValid() && cliDir.isValid());
        AgentIdentityStore srvIdStore(srvDir.path());
        AgentIdentityStore cliIdStore(cliDir.path());
        QVERIFY(srvIdStore.ensureOrLoad().isOk());
        QVERIFY(cliIdStore.ensureOrLoad().isOk());

        const QString srvId = QStringLiteral("11111111-1111-4111-8111-111111111111");
        const QString cliId = QStringLiteral("22222222-2222-4222-8222-222222222222");
        const QByteArray certPin(32, 0x41);
        AgentProtocolSession proto(srvId, &srvIdStore, certPin);

        const qint64 now = 1770000000LL;
        const AgentQrInvitation inv = proto.createQrInvitation({QStringLiteral("127.0.0.1:54321")}, 0x3f, now);
        QVERIFY(inv.qrUri.startsWith(QStringLiteral("zethropol-pair://v1?")));

        const QByteArray cliNonce(32, 0x22);
        QByteArray srvNonce;
        QVERIFY(proto.handlePairHello(1, inv.sessionId, cliId, cliNonce, cliIdStore.publicKeySpkiDer(), now, &srvNonce).isOk());
        // Replay msg_id=1 rejected
        QVERIFY(!proto.handlePairHello(1, inv.sessionId, cliId, cliNonce, cliIdStore.publicKeySpkiDer(), now, &srvNonce).isOk());

        const QByteArray t1 = AgentCanonicalCodec::buildT1(1, inv.sessionId, inv.invitationNonce, certPin, srvId, cliId,
                                                           srvIdStore.publicKeySpkiDer(), cliIdStore.publicKeySpkiDer(), srvNonce, cliNonce);
        const QByteArray t1Hash = AgentCrypto::sha256(t1);
        const QByteArray cliHmac = AgentCrypto::computeClientQrHmac(inv.qrSecret, t1Hash);
        QByteArray srvHmac;
        QVERIFY(proto.handlePairProof(2, cliHmac, &srvHmac).isOk());

        const QByteArray t2Hash = AgentCrypto::sha256(AgentCanonicalCodec::buildT2(t1Hash, cliHmac, srvHmac));
        QByteArray cliSig;
        QVERIFY(cliIdStore.signSha256Ecdsa(AgentCanonicalCodec::buildClientAuthSigInput(t2Hash), &cliSig).isOk());
        QByteArray srvSig, sasTag;
        QVERIFY(proto.handlePairAuth(3, cliSig, &srvSig, &sasTag).isOk());
        QVERIFY(AgentCrypto::verifyP256EcdsaDer(srvIdStore.publicKeySpkiDer(), AgentCanonicalCodec::buildServerAuthSigInput(t2Hash), srvSig));

        QVERIFY(proto.submitLocalUserConfirmation(true).isOk());
        QVERIFY(proto.handleRemoteUserConfirmation(4, cliId, srvId, t2Hash, sasTag, true, now).isOk());
        QCOMPARE(proto.pairingStage(), ServerPairingStage::PendingTrust);
        QVERIFY(!proto.peer(cliId)->permissionsActive);

        // Simulate disconnect before PairCompleteAck -> recover via PairFinalizeSync
        QByteArray finSig;
        const QByteArray finIn = AgentCanonicalCodec::buildFinalizeInput(1, inv.sessionId, cliId, srvId, t2Hash);
        QVERIFY(cliIdStore.signSha256Ecdsa(finIn, &finSig).isOk());
        QVERIFY(proto.handlePairFinalizeSync(inv.sessionId, cliId, t2Hash, finSig, now + 60).isOk());
        QCOMPARE(proto.peer(cliId)->trustState, AgentPeerTrustState::Trusted);
        QVERIFY(proto.peer(cliId)->permissionsActive);

        // SessionAuth + AuthReady + CapabilityRevoked
        proto.setPeerCapabilityPolicy(cliId, 0x03, 0x03);
        const QByteArray sNonce(32, 0x55), cNonce(32, 0x66);
        const QByteArray connHash = AgentCrypto::sha256(AgentCanonicalCodec::buildConnContext(1, certPin, srvId, cliId, sNonce, cNonce));
        QByteArray cliSessSig, connSid, srvSessSig;
        QVERIFY(cliIdStore.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash), &cliSessSig).isOk());
        QVERIFY(proto.verifyClientSessionAuth(cliId, sNonce, cNonce, cliSessSig, &connSid, &srvSessSig).isOk());

        QByteArray reqDigest;
        quint64 granted = 0;
        bool ready = false;
        QVERIFY(proto.handleAuthReadyRequest(1, connSid, 1, srvId, cliId, 0x01, &reqDigest, &granted, &ready).isOk());
        QVERIFY(ready);
        QCOMPARE(granted, quint64(0x01));
        QVERIFY(proto.canExecuteIncomingOperation(cliId, connSid, 1, 0x01));

        QVERIFY(proto.revokeCapabilityForSession(connSid, 1, 0x01).isOk());
        QVERIFY(!proto.canExecuteIncomingOperation(cliId, connSid, 1, 0x01));

        // CertRotationNotice signing & verification
        const QByteArray newPin(32, 0x61);
        QByteArray rotSig;
        QVERIFY(proto.createSignedCertRotationNotice(2, certPin, newPin, 1765000000ULL, 1796536000ULL, &rotSig).isOk());
        const QByteArray rotIn = AgentCanonicalCodec::buildCertRotationInput(srvId, 2, certPin, newPin, 1765000000ULL, 1796536000ULL);
        QVERIFY(AgentCrypto::verifyP256EcdsaDer(srvIdStore.publicKeySpkiDer(), rotIn, rotSig));
    }

    void wireDispatcherProtobufRoutingRegistryAndAudit()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        NotificationService notif(dir.path());
        AgentIdentityStore srvStore(dir.filePath(QStringLiteral("srv-id")));
        AgentIdentityStore cliStore(dir.filePath(QStringLiteral("cli-id")));
        QVERIFY(srvStore.ensureOrLoad().isOk());
        QVERIFY(cliStore.ensureOrLoad().isOk());

        AgentTlsServer server;
        QVERIFY(server.startListening(QHostAddress::LocalHost, 0));

        // Port conflict isolation: second server on same port fails gracefully without crashing
        AgentTlsServer conflictServer;
        QVERIFY(!conflictServer.startListening(QHostAddress::LocalHost, server.serverPort()));

        const QString srvId = QStringLiteral("11111111-1111-4111-8111-111111111111");
        const QString cliId = QStringLiteral("22222222-2222-4222-8222-222222222222");
        AgentProtocolSession proto(srvId, &srvStore, server.certSha256Pin());
        AgentWireDispatcher dispatcher(&server, &proto, &reg, &notif);
        const AgentQrInvitation inv = proto.createQrInvitation({QStringLiteral("127.0.0.1:54321")}, 0x3f, QDateTime::currentSecsSinceEpoch());

        // 1. Valid Protobuf PairHello over TLS 1.3 WebSocket -> PairHelloAck
        QWebSocket ws1, ws2;
        QSslConfiguration ssl = QSslConfiguration::defaultConfiguration();
        ssl.setProtocol(QSsl::TlsV1_3);
        ssl.setPeerVerifyMode(QSslSocket::VerifyNone);
        ws1.setSslConfiguration(ssl);
        ws2.setSslConfiguration(ssl);

        QSignalSpy conn1(&ws1, &QWebSocket::connected);
        QSignalSpy conn2(&ws2, &QWebSocket::connected);
        QSignalSpy msg1(&ws1, &QWebSocket::binaryMessageReceived);
        QSignalSpy errSpy(&dispatcher, &AgentWireDispatcher::wireProtocolError);

        const QUrl url(QStringLiteral("wss://127.0.0.1:%1").arg(server.serverPort()));
        ws1.open(url);
        ws2.open(url);
        if (conn1.isEmpty()) QVERIFY(conn1.wait(3000));
        if (conn2.isEmpty()) QVERIFY(conn2.wait(3000));
        QCOMPARE(server.connectedClientCount(), 2); // Simultaneous connections

        zethropol::agent::pairing::v1::PairingEnvelope helloEnv;
        helloEnv.set_protocol_version(1);
        helloEnv.set_session_id(inv.sessionId.constData(), static_cast<size_t>(inv.sessionId.size()));
        helloEnv.set_client_msg_id(1);
        auto *h = helloEnv.mutable_pair_hello();
        h->set_client_device_id(cliId.toStdString());
        const QByteArray cNonce(32, 0x33);
        h->set_client_nonce(cNonce.constData(), static_cast<size_t>(cNonce.size()));
        h->set_client_pub_key_spki(cliStore.publicKeySpkiDer().constData(), static_cast<size_t>(cliStore.publicKeySpkiDer().size()));
        std::string wire;
        QVERIFY(helloEnv.SerializeToString(&wire));
        ws1.sendBinaryMessage(QByteArray(wire.data(), static_cast<int>(wire.size())));
        QVERIFY(msg1.wait(3000));

        zethropol::agent::pairing::v1::PairingEnvelope ackEnv;
        const QByteArray ackBytes = msg1.first().at(0).toByteArray();
        QVERIFY(ackEnv.ParseFromArray(ackBytes.constData(), ackBytes.size()));
        QCOMPARE(ackEnv.payload_case(), zethropol::agent::pairing::v1::PairingEnvelope::kPairHelloAck);
        QCOMPARE(ackEnv.server_msg_id(), 1U);

        // 2. Malformed protobuf on ws2 rejected and audited
        ws2.sendBinaryMessage(QByteArrayLiteral("\xff\xff\xff\xff\xffinvalid_proto"));
        QVERIFY(errSpy.wait(3000));
        QVERIFY(!notif.history().securityEvents().isEmpty());

        // 3. Persist Trusted peer into DeviceRegistry and verify reload across restart
        QByteArray t1 = AgentCanonicalCodec::buildT1(1, inv.sessionId, inv.invitationNonce, server.certSha256Pin(),
                                                     srvId, cliId, srvStore.publicKeySpkiDer(), cliStore.publicKeySpkiDer(),
                                                     QByteArray(ackEnv.pair_hello_ack().server_nonce().data(), 32), cNonce);
        QByteArray t1Hash = AgentCrypto::sha256(t1);
        QByteArray cliHmac = AgentCrypto::computeClientQrHmac(inv.qrSecret, t1Hash);
        QByteArray srvHmac;
        QVERIFY(proto.handlePairProof(2, cliHmac, &srvHmac).isOk());
        QByteArray t2Hash = AgentCrypto::sha256(AgentCanonicalCodec::buildT2(t1Hash, cliHmac, srvHmac));
        QByteArray cliSig, srvSig, sasTag;
        QVERIFY(cliStore.signSha256Ecdsa(AgentCanonicalCodec::buildClientAuthSigInput(t2Hash), &cliSig).isOk());
        QVERIFY(proto.handlePairAuth(3, cliSig, &srvSig, &sasTag).isOk());
        QVERIFY(proto.submitLocalUserConfirmation(true).isOk());
        QVERIFY(proto.handleRemoteUserConfirmation(4, cliId, srvId, t2Hash, sasTag, true, QDateTime::currentSecsSinceEpoch()).isOk());
        QVERIFY(dispatcher.persistPeerTrust(cliId, false).isOk()); // PendingPairing
        QVERIFY(proto.handlePairCompleteAck(5, t2Hash, true, QDateTime::currentSecsSinceEpoch()).isOk());
        QVERIFY(proto.handlePairFinalizedAck(6, t2Hash, true).isOk());
        QVERIFY(dispatcher.persistPeerTrust(cliId, true).isOk()); // Trusted

        DeviceRegistry regReloaded(dir.path());
        QVERIFY(regReloaded.reload().isOk());
        QCOMPARE(regReloaded.count(), 1);
        QCOMPARE(regReloaded.devices().first().trustState, TrustState::Trusted);

        // Fresh AgentProtocolSession after simulated restart restores Trusted peer into m_peers
        AgentProtocolSession protoReloaded(srvId, &srvStore, server.certSha256Pin());
        AgentWireDispatcher dispatcherReloaded(nullptr, &protoReloaded, &regReloaded, nullptr);
        QCOMPARE(dispatcherReloaded.restorePeersFromRegistry(), 1);
        QVERIFY(protoReloaded.peer(cliId) != nullptr);
        QCOMPARE(protoReloaded.peer(cliId)->trustState, AgentPeerTrustState::Trusted);

        // Conflicting SPKI for same client_device_id must be rejected (fail-closed)
        QByteArray badSpki = cliStore.publicKeySpkiDer();
        badSpki[badSpki.size() - 1] = static_cast<char>(badSpki[badSpki.size() - 1] ^ 0xFF);
        QVERIFY(!protoReloaded.restoreTrustedPeer(cliId, badSpki).isOk());

        // Unknown client_device_id cannot authenticate
        QByteArray dummyConnId, dummySrvSig;
        QVERIFY(!protoReloaded.verifyClientSessionAuth(
            QStringLiteral("99999999-9999-4999-8999-999999999999"),
            QByteArray(32, '\x01'), QByteArray(32, '\x02'), QByteArray(64, '\x03'),
            &dummyConnId, &dummySrvSig).isOk());

        ws1.close();
        ws2.close();
    }

    void sessionHelloAuthWireFlowAndOldSessionRejection()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AgentIdentityStore srvStore(dir.path() + QStringLiteral("/srv"));
        AgentIdentityStore cliStore(dir.path() + QStringLiteral("/cli"));
        QVERIFY(srvStore.ensureOrLoad().isOk());
        QVERIFY(cliStore.ensureOrLoad().isOk());

        AgentTlsServer server;
        QVERIFY(server.startListening(QHostAddress::LocalHost, 0));

        const QString srvId = QStringLiteral("11111111-1111-4111-8111-111111111111");
        const QString cliId = QStringLiteral("22222222-2222-4222-8222-222222222222");
        AgentProtocolSession proto(srvId, &srvStore, server.certSha256Pin());
        DeviceRegistry reg(dir.path());
        AgentWireDispatcher dispatcher(&server, &proto, &reg, nullptr);

        // Establish Trusted peer first
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        const auto inv = proto.createQrInvitation({QStringLiteral("127.0.0.1:%1").arg(server.serverPort())}, 0x3f, now);
        const QByteArray cNonce(32, '\x21');
        QByteArray sNonce;
        QVERIFY(proto.handlePairHello(1, inv.sessionId, cliId, cNonce, cliStore.publicKeySpkiDer(), now, &sNonce).isOk());
        const QByteArray t1 = AgentCanonicalCodec::buildT1(1, inv.sessionId, inv.invitationNonce, server.certSha256Pin(),
                                                           srvId, cliId, srvStore.publicKeySpkiDer(), cliStore.publicKeySpkiDer(),
                                                           sNonce, cNonce);
        const QByteArray t1Hash = AgentCrypto::sha256(t1);
        const QByteArray cliHmac = AgentCrypto::computeClientQrHmac(inv.qrSecret, t1Hash);
        QByteArray srvHmac;
        QVERIFY(proto.handlePairProof(2, cliHmac, &srvHmac).isOk());
        const QByteArray t2Hash = AgentCrypto::sha256(AgentCanonicalCodec::buildT2(t1Hash, cliHmac, srvHmac));
        QByteArray cliSig, srvSig, sasTag;
        QVERIFY(cliStore.signSha256Ecdsa(AgentCanonicalCodec::buildClientAuthSigInput(t2Hash), &cliSig).isOk());
        QVERIFY(proto.handlePairAuth(3, cliSig, &srvSig, &sasTag).isOk());
        QVERIFY(proto.submitLocalUserConfirmation(true).isOk());
        QVERIFY(proto.handleRemoteUserConfirmation(4, cliId, srvId, t2Hash, sasTag, true, now).isOk());
        QVERIFY(proto.handlePairCompleteAck(5, t2Hash, true, now).isOk());
        QVERIFY(proto.handlePairFinalizedAck(6, t2Hash, true).isOk());

        auto configureClientSsl = [&](QWebSocket &ws) {
            QSslConfiguration ssl = QSslConfiguration::defaultConfiguration();
            ssl.setProtocol(QSsl::TlsV1_3);
            ssl.setPeerVerifyMode(QSslSocket::VerifyNone);
            ws.setSslConfiguration(ssl);
        };
        const QUrl url(QStringLiteral("wss://127.0.0.1:%1").arg(server.serverPort()));

        // 1. Valid SessionHello -> SessionHelloAck -> SessionAuth -> SessionAuthAck -> AuthReady
        QWebSocket ws1;
        configureClientSsl(ws1);
        QSignalSpy conn1(&ws1, &QWebSocket::connected);
        QSignalSpy msg1(&ws1, &QWebSocket::binaryMessageReceived);
        ws1.open(url);
        QVERIFY(conn1.wait(3000));

        // Client triggers SessionHello
        {
            zethropol::agent::pairing::v1::PairingEnvelope req;
            req.set_protocol_version(1);
            req.set_client_msg_id(1);
            req.mutable_session_hello();
            std::string b;
            QVERIFY(req.SerializeToString(&b));
            ws1.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
        }
        QVERIFY(msg1.wait(3000));
        zethropol::agent::pairing::v1::PairingEnvelope helloEnv;
        const QByteArray helloBytes = msg1.takeFirst().at(0).toByteArray();
        QVERIFY(helloEnv.ParseFromArray(helloBytes.constData(), helloBytes.size()));
        QCOMPARE(helloEnv.payload_case(), zethropol::agent::pairing::v1::PairingEnvelope::kSessionHello);
        const QByteArray srvConnNonce(helloEnv.session_hello().server_conn_nonce().data(), 32);

        // Send SessionHelloAck
        const QByteArray cliConnNonce1(32, '\x33');
        {
            zethropol::agent::pairing::v1::PairingEnvelope ack;
            ack.set_protocol_version(1);
            ack.set_client_msg_id(2);
            ack.mutable_session_hello_ack()->set_client_device_id(cliId.toStdString());
            ack.mutable_session_hello_ack()->set_client_conn_nonce(cliConnNonce1.constData(), 32);
            std::string b;
            QVERIFY(ack.SerializeToString(&b));
            ws1.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
        }

        // Send SessionAuth
        const QByteArray ctx1 = AgentCanonicalCodec::buildConnContext(
            1, server.certSha256Pin(), srvId, cliId, srvConnNonce, cliConnNonce1);
        const QByteArray connHash1 = AgentCrypto::sha256(ctx1);
        const QByteArray connSessionId1 = connHash1.left(16);
        QByteArray cliAuthSig1;
        QVERIFY(cliStore.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash1), &cliAuthSig1).isOk());
        {
            zethropol::agent::pairing::v1::PairingEnvelope sa;
            sa.set_protocol_version(1);
            sa.set_client_msg_id(3);
            sa.mutable_session_auth()->set_conn_session_id(connSessionId1.constData(), 16);
            sa.mutable_session_auth()->set_client_signature_der(cliAuthSig1.constData(), cliAuthSig1.size());
            std::string b;
            QVERIFY(sa.SerializeToString(&b));
            ws1.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
        }
        QVERIFY(msg1.wait(3000));
        zethropol::agent::pairing::v1::PairingEnvelope saAckEnv;
        const QByteArray saAckBytes = msg1.takeFirst().at(0).toByteArray();
        QVERIFY(saAckEnv.ParseFromArray(saAckBytes.constData(), saAckBytes.size()));
        QCOMPARE(saAckEnv.payload_case(), zethropol::agent::pairing::v1::PairingEnvelope::kSessionAuthAck);

        // Send AuthReadyRequest with valid connSessionId1
        {
            zethropol::agent::pairing::v1::PairingEnvelope ar;
            ar.set_protocol_version(1);
            ar.set_client_msg_id(4);
            auto *r = ar.mutable_auth_ready_request();
            r->set_direction(zethropol::agent::pairing::v1::AUTH_DIRECTION_ANDROID_TO_DESKTOP);
            r->set_conn_session_id(connSessionId1.constData(), 16);
            r->set_request_id(1);
            r->set_sender_device_id(cliId.toStdString());
            r->set_receiver_device_id(srvId.toStdString());
            r->set_requested_capabilities(0x01);
            std::string b;
            QVERIFY(ar.SerializeToString(&b));
            ws1.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
        }
        QVERIFY(msg1.wait(3000));
        zethropol::agent::pairing::v1::PairingEnvelope arAckEnv;
        const QByteArray arAckBytes = msg1.takeFirst().at(0).toByteArray();
        QVERIFY(arAckEnv.ParseFromArray(arAckBytes.constData(), arAckBytes.size()));
        QCOMPARE(arAckEnv.payload_case(), zethropol::agent::pairing::v1::PairingEnvelope::kAuthReadyAck);
        QVERIFY(arAckEnv.auth_ready_ack().ready());

        // Disconnect ws1 -> session & permissions must be invalidated
        QSignalSpy discSpy(&server, &AgentTlsServer::clientDisconnected);
        ws1.close();
        QVERIFY(discSpy.wait(3000));
        QVERIFY(!proto.canExecuteIncomingOperation(cliId, connSessionId1, 2, 0x01));

        // 2. Out-of-order SessionAuth without SessionHello must be rejected
        QWebSocket ws2;
        configureClientSsl(ws2);
        QSignalSpy conn2(&ws2, &QWebSocket::connected);
        QSignalSpy errSpy(&dispatcher, &AgentWireDispatcher::wireProtocolError);
        ws2.open(url);
        QVERIFY(conn2.wait(3000));
        {
            zethropol::agent::pairing::v1::PairingEnvelope badOrder;
            badOrder.set_protocol_version(1);
            badOrder.set_client_msg_id(1);
            badOrder.mutable_session_auth()->set_conn_session_id(connSessionId1.constData(), 16);
            badOrder.mutable_session_auth()->set_client_signature_der(cliAuthSig1.constData(), cliAuthSig1.size());
            std::string b;
            QVERIFY(badOrder.SerializeToString(&b));
            ws2.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
        }
        QVERIFY(errSpy.wait(3000));
        QCOMPARE(errSpy.first().at(0).toString(), QStringLiteral("UNEXPECTED_SESSION_AUTH"));
        ws2.close();
        server.stop();
    }

    void heartbeatPingPongAndCleanupOnStop()
    {
        AgentTlsServer server;
        server.setHeartbeatIntervalMs(80);
        QVERIFY(server.startListening(QHostAddress::LocalHost, 0));

        QWebSocket ws;
        QSslConfiguration ssl = QSslConfiguration::defaultConfiguration();
        ssl.setProtocol(QSsl::TlsV1_3);
        ssl.setPeerVerifyMode(QSslSocket::VerifyNone);
        ws.setSslConfiguration(ssl);

        QSignalSpy connSpy(&ws, &QWebSocket::connected);
        QSignalSpy pongSpy(&server, &AgentTlsServer::clientPongReceived);
        ws.open(QUrl(QStringLiteral("wss://127.0.0.1:%1").arg(server.serverPort())));
        QVERIFY(connSpy.wait(3000));
        QCOMPARE(server.activeHeartbeatTimerCount(), 1);

        // Real Qt QWebSocket responds to server ping with pong
        QVERIFY(pongSpy.wait(2000));

        // Stopping server cleans up all timers and sockets immediately
        server.stop();
        QCOMPARE(server.activeHeartbeatTimerCount(), 0);
        QCOMPARE(server.connectedClientCount(), 0);
    }

    void deviceNameUpgradePreservesUserRenameAndStaleDisconnectGuard()
    {
        QCOMPARE(AgentWireDispatcher::sanitizeDeviceName(QStringLiteral("  Samsung\tGalaxy A04s\n")),
                 QStringLiteral("Samsung Galaxy A04s"));
        QCOMPARE(AgentWireDispatcher::sanitizeDeviceName(QStringLiteral("   \x01\x02  ")), QString());

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager connMgr(&reg);

        DeviceRecord rec;
        rec.displayName = QStringLiteral("Android Agent (22222222)");
        rec.type = DeviceType::Phone;
        rec.platform = DevicePlatform::Android;
        rec.trustState = TrustState::Trusted;
        QString devId;
        QVERIFY(reg.addDevice(rec, &devId).isOk());

        // Trusted alone is NOT Connected
        QCOMPARE(connMgr.deviceConnectionState(devId), ConnectionState::Disconnected);

        const QByteArray sess1(16, '\x11');
        const QByteArray sess2(16, '\x22');
        connMgr.setAgentSessionConnected(devId, sess1);
        QCOMPARE(connMgr.deviceConnectionState(devId), ConnectionState::Connected);

        // New session replaces old; delayed disconnect from sess1 MUST NOT close sess2
        connMgr.setAgentSessionConnected(devId, sess2);
        connMgr.setAgentSessionDisconnected(devId, sess1);
        QCOMPARE(connMgr.deviceConnectionState(devId), ConnectionState::Connected);

        // Matching disconnect from sess2 cleanly transitions to Disconnected
        connMgr.setAgentSessionDisconnected(devId, sess2);
        QCOMPARE(connMgr.deviceConnectionState(devId), ConnectionState::Disconnected);
    }

    void persistentTlsCertPreservesPinAcrossRestartsAndGuardsSecurity()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString persistDir = dir.path() + QStringLiteral("/agent_tls");

        // 1. First launch creates tls_server_cert.pem and tls_server_key.pem (0600) in 0700 dir
        QByteArray firstPin;
        {
            AgentTlsServer s1;
            QVERIFY(s1.startListening(QHostAddress::LocalHost, 0, QStringLiteral("zethropol-test"), persistDir));
            firstPin = s1.certSha256Pin();
            QCOMPARE(firstPin.size(), 32);
            s1.stop();
        }
        const QString certPath = persistDir + QStringLiteral("/tls_server_cert.pem");
        const QString keyPath = persistDir + QStringLiteral("/tls_server_key.pem");
        QVERIFY(QFileInfo::exists(certPath));
        QVERIFY(QFileInfo::exists(keyPath));
        QCOMPARE(QFileInfo(keyPath).permissions() & (QFileDevice::ReadGroup | QFileDevice::WriteGroup
                                                     | QFileDevice::ReadOther | QFileDevice::WriteOther),
                 QFileDevice::Permissions{});

        // 2. Second launch reloads exact same cert & SHA-256 pin
        {
            AgentTlsServer s2;
            QVERIFY(s2.startListening(QHostAddress::LocalHost, 0, QStringLiteral("zethropol-test"), persistDir));
            QCOMPARE(s2.certSha256Pin(), firstPin);
            s2.stop();
        }

        // 3. Corrupt cert triggers controlled regeneration (new valid pin)
        {
            QFile f(certPath);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write("CORRUPT_PEM_DATA");
            f.close();
            AgentTlsServer s3;
            QVERIFY(s3.startListening(QHostAddress::LocalHost, 0, QStringLiteral("zethropol-test"), persistDir));
            QCOMPARE(s3.certSha256Pin().size(), 32);
            QVERIFY(s3.certSha256Pin() != firstPin);
            const QByteArray regeneratedPin = s3.certSha256Pin();
            s3.stop();

            // 4. Mismatched key triggers controlled regeneration
            const auto otherMat = AgentCrypto::generateSelfSignedTlsCertP256(QStringLiteral("other"), 365);
            QVERIFY(otherMat.ok);
            QFile kf(keyPath);
            QVERIFY(kf.open(QIODevice::WriteOnly | QIODevice::Truncate));
            kf.write(otherMat.keyPem);
            kf.close();
            AgentTlsServer s4;
            QVERIFY(s4.startListening(QHostAddress::LocalHost, 0, QStringLiteral("zethropol-test"), persistDir));
            QVERIFY(s4.certSha256Pin() != regeneratedPin);
            s4.stop();
        }

        // 5. Symlink attack on key path MUST fail-closed (no overwrite, no ephemeral fallback)
        QVERIFY(QFile::remove(keyPath));
        QVERIFY(QFile::link(QStringLiteral("/etc/passwd"), keyPath));
        {
            AgentTlsServer s5;
            QCOMPARE(s5.startListening(QHostAddress::LocalHost, 0, QStringLiteral("zethropol-test"), persistDir), false);
            QVERIFY(!s5.isListening());
        }
    }

    void transferProtocolV1SerializationAndBoundaryValidation()
    {
        namespace tb = zethropol::agent::transfer::v1;
        const std::string tid(16, '\x11');
        const std::string cid(16, '\x22');
        const std::string sha(32, '\x33');

        tb::TransferEnvelope env;
        env.set_protocol_version(TransferProtocolValidator::kProtocolVersionV1);
        env.set_conn_session_id(cid);
        env.set_transfer_id(tid);
        env.set_msg_seq(1);
        auto *offer = env.mutable_transfer_offer();
        offer->set_transfer_id(tid);
        offer->set_conn_session_id(cid);
        offer->set_direction(tb::TRANSFER_DIRECTION_ANDROID_TO_DESKTOP);
        offer->set_file_name("report.pdf");
        offer->set_total_bytes(70000);
        offer->set_mime_type("application/pdf");
        offer->set_chunk_size(TransferProtocolValidator::kDefaultChunkSize);
        offer->set_expected_sha256(sha);
        offer->set_overwrite_requested(false);

        std::string serialized;
        QVERIFY(env.SerializeToString(&serialized));
        QVERIFY(TransferProtocolValidator::validateWireFrameSize(static_cast<int>(serialized.size())));

        tb::TransferEnvelope decoded;
        QVERIFY(decoded.ParseFromString(serialized));
        QCOMPARE(decoded.payload_case(), tb::TransferEnvelope::kTransferOffer);
        QVERIFY(TransferProtocolValidator::validateOffer(decoded.transfer_offer()));

        // Path traversal & oversized chunk rejection
        QVERIFY(!TransferProtocolValidator::isSafeBaseFileName(QStringLiteral("../etc/passwd")));
        QVERIFY(!TransferProtocolValidator::isSafeBaseFileName(QStringLiteral("sub/file.txt")));
        QVERIFY(!TransferProtocolValidator::validateWireFrameSize(TransferProtocolValidator::kMaxWireFrameBytes + 1));

        // Chunk validation: full 64 KiB first chunk + smaller final chunk
        tb::TransferChunk ch0;
        ch0.set_transfer_id(tid);
        ch0.set_chunk_index(0);
        ch0.set_offset(0);
        ch0.set_data(std::string(65536, 'A'));
        QVERIFY(TransferProtocolValidator::validateChunk(ch0, 0, 70000, 65536));

        tb::TransferChunk ch1;
        ch1.set_transfer_id(tid);
        ch1.set_chunk_index(1);
        ch1.set_offset(65536);
        ch1.set_data(std::string(4464, 'B'));
        QVERIFY(TransferProtocolValidator::validateChunk(ch1, 65536, 70000, 65536));

        // Wrong offset rejected
        QVERIFY(!TransferProtocolValidator::validateChunk(ch1, 0, 70000, 65536));
        QVERIFY(TransferProtocolValidator::validateResumeOffset(65536, 70000));
        QVERIFY(!TransferProtocolValidator::validateResumeOffset(70001, 70000));
    }

    void wireDispatcherRoutesTransferEnvelopeAndRejectsUnauthorized()
    {
        namespace pb = zethropol::agent::pairing::v1;
        namespace tb = zethropol::agent::transfer::v1;

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AgentIdentityStore srvStore(dir.path() + QStringLiteral("/srv"));
        AgentIdentityStore cliStore(dir.path() + QStringLiteral("/cli"));
        QVERIFY(srvStore.ensureOrLoad().isOk());
        QVERIFY(cliStore.ensureOrLoad().isOk());

        AgentTlsServer server;
        QVERIFY(server.startListening(QHostAddress::LocalHost, 0));

        const QString srvId = QStringLiteral("11111111-1111-4111-8111-111111111111");
        const QString cliId = QStringLiteral("22222222-2222-4222-8222-222222222222");
        AgentProtocolSession proto(srvId, &srvStore, server.certSha256Pin());
        QVERIFY(proto.restoreTrustedPeer(cliId, cliStore.publicKeySpkiDer(), 0x3f, 0x3f).isOk());

        DeviceRegistry reg(dir.path());
        AgentWireDispatcher dispatcher(&server, &proto, &reg, nullptr);
        AgentTransferSession transferSession(
            &proto,
            dir.path() + QStringLiteral("/recv"),
            [&](const QString &peerId, const QByteArray &serializedTransfer) {
                return dispatcher.sendTransferEnvelopeForClient(peerId, serializedTransfer);
            });
        dispatcher.setTransferSession(&transferSession);

        auto configureSsl = [](QWebSocket &ws) {
            QSslConfiguration ssl = QSslConfiguration::defaultConfiguration();
            ssl.setProtocol(QSsl::TlsV1_3);
            ssl.setPeerVerifyMode(QSslSocket::VerifyNone);
            ws.setSslConfiguration(ssl);
        };
        const QUrl url(QStringLiteral("wss://127.0.0.1:%1").arg(server.serverPort()));

        // 1. Unauthenticated socket sending TransferEnvelope MUST be rejected
        {
            QWebSocket wsUnauth;
            configureSsl(wsUnauth);
            QSignalSpy connSpy(&wsUnauth, &QWebSocket::connected);
            QSignalSpy errSpy(&dispatcher, &AgentWireDispatcher::wireProtocolError);
            wsUnauth.open(url);
            QVERIFY(connSpy.wait(3000));

            pb::PairingEnvelope env;
            env.set_protocol_version(1);
            env.set_client_msg_id(1);
            env.mutable_transfer_envelope()->set_protocol_version(1);
            std::string b;
            QVERIFY(env.SerializeToString(&b));
            wsUnauth.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
            QVERIFY(errSpy.wait(3000));
            QCOMPARE(errSpy.first().at(0).toString(), QStringLiteral("UNAUTHENTICATED_TRANSFER_FRAME"));
            wsUnauth.close();
        }

        // 2. Oversized > 128 KiB frame rejected before parsing
        {
            QWebSocket wsBig;
            configureSsl(wsBig);
            QSignalSpy connSpy(&wsBig, &QWebSocket::connected);
            QSignalSpy errSpy(&dispatcher, &AgentWireDispatcher::wireProtocolError);
            wsBig.open(url);
            QVERIFY(connSpy.wait(3000));
            wsBig.sendBinaryMessage(QByteArray(AgentWireDispatcher::kMaxWireFrameBytes + 16, 'X'));
            QVERIFY(errSpy.wait(3000));
            QCOMPARE(errSpy.first().at(0).toString(), QStringLiteral("FRAME_SIZE_REJECTED"));
            wsBig.close();
        }

        // 3. Authenticated SessionHello -> SessionAuth -> AuthReady -> TransferOffer accepted via PairingEnvelope(35)
        QWebSocket ws;
        configureSsl(ws);
        QSignalSpy connSpy(&ws, &QWebSocket::connected);
        QSignalSpy msgSpy(&ws, &QWebSocket::binaryMessageReceived);
        ws.open(url);
        QVERIFY(connSpy.wait(3000));

        // Trigger SessionHello
        {
            pb::PairingEnvelope req;
            req.set_protocol_version(1);
            req.set_client_msg_id(1);
            req.mutable_session_hello();
            std::string b;
            QVERIFY(req.SerializeToString(&b));
            ws.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
        }
        QVERIFY(msgSpy.wait(3000));
        pb::PairingEnvelope helloEnv;
        const QByteArray helloBytes = msgSpy.takeFirst().at(0).toByteArray();
        QVERIFY(helloEnv.ParseFromArray(helloBytes.constData(), helloBytes.size()));
        const QByteArray srvNonce(helloEnv.session_hello().server_conn_nonce().data(), 32);
        const QByteArray cliNonce(32, '\x55');

        // Send SessionHelloAck + SessionAuth
        {
            pb::PairingEnvelope ack;
            ack.set_protocol_version(1);
            ack.set_client_msg_id(2);
            ack.mutable_session_hello_ack()->set_client_device_id(cliId.toStdString());
            ack.mutable_session_hello_ack()->set_client_conn_nonce(cliNonce.constData(), 32);
            std::string b;
            QVERIFY(ack.SerializeToString(&b));
            ws.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
        }
        const QByteArray ctx = AgentCanonicalCodec::buildConnContext(1, server.certSha256Pin(), srvId, cliId, srvNonce, cliNonce);
        const QByteArray connHash = AgentCrypto::sha256(ctx);
        const QByteArray connId = connHash.left(16);
        QByteArray cliSig;
        QVERIFY(cliStore.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash), &cliSig).isOk());
        {
            pb::PairingEnvelope sa;
            sa.set_protocol_version(1);
            sa.set_client_msg_id(3);
            sa.mutable_session_auth()->set_conn_session_id(connId.constData(), 16);
            sa.mutable_session_auth()->set_client_signature_der(cliSig.constData(), cliSig.size());
            std::string b;
            QVERIFY(sa.SerializeToString(&b));
            ws.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
        }
        QVERIFY(msgSpy.wait(3000));
        msgSpy.clear();

        // AuthReadyRequest
        {
            pb::PairingEnvelope ar;
            ar.set_protocol_version(1);
            ar.set_client_msg_id(4);
            auto *r = ar.mutable_auth_ready_request();
            r->set_direction(pb::AUTH_DIRECTION_ANDROID_TO_DESKTOP);
            r->set_conn_session_id(connId.constData(), 16);
            r->set_request_id(1);
            r->set_sender_device_id(cliId.toStdString());
            r->set_receiver_device_id(srvId.toStdString());
            r->set_requested_capabilities(0x01);
            std::string b;
            QVERIFY(ar.SerializeToString(&b));
            ws.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
        }
        QVERIFY(msgSpy.wait(3000));
        msgSpy.clear();

        // Send TransferOffer wrapped in PairingEnvelope(35)
        const QByteArray tid(16, '\x99');
        const QByteArray sha(32, '\xAA');
        {
            pb::PairingEnvelope env;
            env.set_protocol_version(1);
            env.set_client_msg_id(5);
            auto *te = env.mutable_transfer_envelope();
            te->set_protocol_version(1);
            te->set_conn_session_id(connId.constData(), 16);
            te->set_transfer_id(tid.constData(), 16);
            te->set_msg_seq(1);
            auto *offer = te->mutable_transfer_offer();
            offer->set_transfer_id(tid.constData(), 16);
            offer->set_conn_session_id(connId.constData(), 16);
            offer->set_direction(tb::TRANSFER_DIRECTION_ANDROID_TO_DESKTOP);
            offer->set_file_name("wire_test.txt");
            offer->set_total_bytes(1024);
            offer->set_chunk_size(65536);
            offer->set_expected_sha256(sha.constData(), 32);
            std::string b;
            QVERIFY(env.SerializeToString(&b));
            ws.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
        }
        QVERIFY(msgSpy.wait(3000));
        pb::PairingEnvelope resp;
        const QByteArray respBytes = msgSpy.takeFirst().at(0).toByteArray();
        QVERIFY(resp.ParseFromArray(respBytes.constData(), respBytes.size()));
        QCOMPARE(resp.payload_case(), pb::PairingEnvelope::kTransferEnvelope);
        QCOMPARE(resp.transfer_envelope().payload_case(), tb::TransferEnvelope::kTransferAccept);
        QVERIFY(transferSession.hasActiveTransfer());

        // Disconnect -> triggers AgentTransferSession::onConnectionLost()
        QSignalSpy failSpy(&transferSession, &AgentTransferSession::transferFailed);
        ws.close();
        QVERIFY(failSpy.wait(3000));
        QVERIFY(!transferSession.hasActiveTransfer());
        server.stop();
    }

    void stage25111ProtocolAndCapabilityContract()
    {
        namespace pb = zethropol::agent::pairing::v1;
        namespace ev = zethropol::agent::events::v1;
        using namespace zethropol::devicecenter;
        using namespace zethropol::devicecenter::agent;

        // 1. Legacy JSON without deviceInfo loads fail-closed (false)
        const QJsonObject legacyJson{
            {QStringLiteral("notifications"), false},
            {QStringLiteral("fileTransfer"), true},
            {QStringLiteral("clipboardSync"), false}
        };
        const DevicePermissionSet legacyPerms = DevicePermissionSet::fromJson(legacyJson);
        QCOMPARE(legacyPerms.fileTransfer, true);
        QCOMPARE(legacyPerms.notifications, false);
        QCOMPARE(legacyPerms.deviceInfo, false);

        // 2. Independent capability bit mapping (0x01, 0x02, 0x04)
        DevicePermissionSet perms;
        QCOMPARE(AgentWireDispatcher::capabilityMaskFromPermissions(perms), 0ULL);
        QVERIFY(PermissionPolicy::grant(perms, Capability::Notifications).isOk());
        QCOMPARE(AgentWireDispatcher::capabilityMaskFromPermissions(perms), AgentProtocolSession::kCapNotificationsBit);
        QVERIFY(PermissionPolicy::grant(perms, Capability::DeviceInfo).isOk());
        QCOMPARE(AgentWireDispatcher::capabilityMaskFromPermissions(perms),
                 AgentProtocolSession::kCapNotificationsBit | AgentProtocolSession::kCapDeviceInfoBit);
        PermissionPolicy::revoke(perms, Capability::Notifications);
        QCOMPARE(AgentWireDispatcher::capabilityMaskFromPermissions(perms), AgentProtocolSession::kCapDeviceInfoBit);
        QCOMPARE(perms.fileTransfer, false);

        // 3. Protobuf fields 36 (DeviceInfoEnvelope) & 37 (NotificationEnvelope) round-trip + fields 1..35 preserved
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AgentIdentityStore srvStore(dir.path() + QStringLiteral("/srv"));
        AgentIdentityStore cliStore(dir.path() + QStringLiteral("/cli"));
        QVERIFY(srvStore.ensureOrLoad().isOk());
        QVERIFY(cliStore.ensureOrLoad().isOk());

        AgentTlsServer server;
        QVERIFY(server.startListening(QHostAddress::LocalHost, 0, QStringLiteral("zethropol-agent-test"), dir.path() + QStringLiteral("/tls")));

        const QString srvId = QStringLiteral("11111111-1111-4111-8111-111111111111");
        const QString cliId = QStringLiteral("22222222-2222-4222-8222-222222222222");
        AgentProtocolSession proto(srvId, &srvStore, server.certSha256Pin());
        QVERIFY(proto.restoreTrustedPeer(cliId, cliStore.publicKeySpkiDer(), 0ULL, 0ULL).isOk());

        DeviceRegistry reg(dir.path() + QStringLiteral("/reg"));
        AgentWireDispatcher dispatcher(&server, &proto, &reg, nullptr);

        QWebSocket ws;
        QSslConfiguration ssl = QSslConfiguration::defaultConfiguration();
        ssl.setProtocol(QSsl::TlsV1_3);
        ssl.setPeerVerifyMode(QSslSocket::VerifyNone);
        ws.setSslConfiguration(ssl);

        QSignalSpy connectedSpy(&ws, &QWebSocket::connected);
        QSignalSpy msgSpy(&ws, &QWebSocket::binaryMessageReceived);
        ws.open(QUrl(QStringLiteral("wss://127.0.0.1:%1/").arg(server.serverPort())));
        QVERIFY(connectedSpy.wait(3000));

        // Authenticate session
        pb::PairingEnvelope trig;
        trig.set_protocol_version(1);
        trig.set_client_msg_id(1);
        trig.mutable_session_hello();
        std::string raw;
        QVERIFY(trig.SerializeToString(&raw));
        ws.sendBinaryMessage(QByteArray(raw.data(), static_cast<int>(raw.size())));
        QVERIFY(msgSpy.wait(3000));
        const QByteArray srvHelloBytes = msgSpy.takeFirst().at(0).toByteArray();
        pb::PairingEnvelope srvHello;
        QVERIFY(srvHello.ParseFromArray(srvHelloBytes.constData(), srvHelloBytes.size()));
        const QByteArray srvNonce(srvHello.session_hello().server_conn_nonce().data(), 32);
        const QByteArray cliNonce(32, '\x22');

        pb::PairingEnvelope helloAck;
        helloAck.set_protocol_version(1);
        helloAck.set_client_msg_id(2);
        helloAck.mutable_session_hello_ack()->set_client_device_id(cliId.toStdString());
        helloAck.mutable_session_hello_ack()->set_client_conn_nonce(cliNonce.constData(), 32);
        QVERIFY(helloAck.SerializeToString(&raw));
        ws.sendBinaryMessage(QByteArray(raw.data(), static_cast<int>(raw.size())));

        const QByteArray connHash = AgentCrypto::sha256(
            AgentCanonicalCodec::buildConnContext(1, server.certSha256Pin(), srvId, cliId, srvNonce, cliNonce));
        const QByteArray connId = connHash.left(16);
        QByteArray cliSig;
        QVERIFY(cliStore.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash), &cliSig).isOk());

        pb::PairingEnvelope authEnv;
        authEnv.set_protocol_version(1);
        authEnv.set_client_msg_id(3);
        authEnv.mutable_session_auth()->set_conn_session_id(connId.constData(), 16);
        authEnv.mutable_session_auth()->set_client_signature_der(cliSig.constData(), static_cast<size_t>(cliSig.size()));
        QVERIFY(authEnv.SerializeToString(&raw));
        ws.sendBinaryMessage(QByteArray(raw.data(), static_cast<int>(raw.size())));
        QVERIFY(msgSpy.wait(3000));
        msgSpy.takeFirst();

        QSignalSpy devInfoSpy(&dispatcher, &AgentWireDispatcher::deviceInfoEnvelopeReceived);
        QSignalSpy notifSpy(&dispatcher, &AgentWireDispatcher::notificationEnvelopeReceived);
        QSignalSpy errSpy(&dispatcher, &AgentWireDispatcher::wireProtocolError);

        auto sendDeviceInfo = [&](quint32 msgId, const QByteArray &sid) {
            pb::PairingEnvelope env;
            env.set_protocol_version(1);
            env.set_client_msg_id(msgId);
            auto *d = env.mutable_device_info_envelope();
            d->set_protocol_version(1);
            d->set_conn_session_id(sid.constData(), 16);
            d->set_seq(1);
            d->mutable_snapshot()->set_manufacturer("Samsung");
            d->mutable_snapshot()->set_model("SM-A045F");
            d->mutable_snapshot()->set_battery_percent(85);
            std::string b;
            QVERIFY(env.SerializeToString(&b));
            ws.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
        };

        auto sendNotification = [&](quint32 msgId, const QByteArray &sid) {
            pb::PairingEnvelope env;
            env.set_protocol_version(1);
            env.set_client_msg_id(msgId);
            auto *n = env.mutable_notification_envelope();
            n->set_protocol_version(1);
            n->set_conn_session_id(sid.constData(), 16);
            n->set_seq(1);
            auto *ne = n->mutable_event();
            ne->set_notification_key("k1");
            ne->set_event_type(ev::NOTIFICATION_EVENT_POSTED);
            ne->set_package_name("org.example");
            ne->set_app_name("Example");
            ne->set_visibility(ev::NOTIFICATION_VISIBILITY_PUBLIC);
            std::string b;
            QVERIFY(env.SerializeToString(&b));
            ws.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
        };

        // 4. Denied when permissions are OFF (0ULL)
        sendDeviceInfo(4, connId);
        QVERIFY(errSpy.wait(2000));
        QCOMPARE(errSpy.takeFirst().at(0).toString(), QStringLiteral("DEVICE_INFO_PERMISSION_DENIED"));
        QCOMPARE(devInfoSpy.size(), 0);

        sendNotification(5, connId);
        QVERIFY(errSpy.wait(2000));
        QCOMPARE(errSpy.takeFirst().at(0).toString(), QStringLiteral("NOTIFICATION_PERMISSION_DENIED"));
        QCOMPARE(notifSpy.size(), 0);

        // 5. Grant ONLY DeviceInfo (0x04): DeviceInfo accepted, Notification still denied, stale conn_session_id rejected
        proto.setPeerCapabilityPolicy(cliId, 0ULL, AgentProtocolSession::kCapDeviceInfoBit);
        sendDeviceInfo(6, QByteArray(16, '\xFF')); // stale conn_session_id
        QVERIFY(errSpy.wait(2000));
        QCOMPARE(errSpy.takeFirst().at(0).toString(), QStringLiteral("DEVICE_INFO_SESSION_MISMATCH"));
        QCOMPARE(devInfoSpy.size(), 0);

        sendDeviceInfo(7, connId);
        QVERIFY(devInfoSpy.wait(2000));
        QCOMPARE(devInfoSpy.size(), 1);
        QCOMPARE(devInfoSpy.first().at(0).toString(), cliId);

        sendNotification(8, connId);
        QVERIFY(errSpy.wait(2000));
        QCOMPARE(errSpy.takeFirst().at(0).toString(), QStringLiteral("NOTIFICATION_PERMISSION_DENIED"));

        // 6. Grant Notifications (0x02) + send CapabilityRevokedNotice from peer -> revokes ONLY Notifications
        proto.setPeerCapabilityPolicy(cliId, 0ULL,
                                      AgentProtocolSession::kCapDeviceInfoBit | AgentProtocolSession::kCapNotificationsBit);
        sendNotification(9, connId);
        QVERIFY(notifSpy.wait(2000));
        QCOMPARE(notifSpy.size(), 1);

        QSignalSpy revSpy(&dispatcher, &AgentWireDispatcher::capabilityRevokedByPeer);
        pb::PairingEnvelope revEnv;
        revEnv.set_protocol_version(1);
        revEnv.set_client_msg_id(10);
        auto *rev = revEnv.mutable_capability_revoked_notice();
        rev->set_affected_direction(pb::AUTH_DIRECTION_ANDROID_TO_DESKTOP);
        rev->set_conn_session_id(connId.constData(), 16);
        rev->set_revoker_device_id(cliId.toStdString());
        rev->set_revocation_seq(1);
        rev->set_revoked_capabilities(AgentProtocolSession::kCapNotificationsBit);
        QVERIFY(revEnv.SerializeToString(&raw));
        ws.sendBinaryMessage(QByteArray(raw.data(), static_cast<int>(raw.size())));
        QVERIFY(revSpy.wait(2000));
        // B-2: Session-level revoke disables Notifications (0x02) while preserving DeviceInfo (0x04)
        // and keeping Linux's persistent DeviceRegistry policy intact for future re-enable.
        QVERIFY(!proto.canExecuteIncomingOperation(cliId, connId, 2, AgentProtocolSession::kCapNotificationsBit));
        QVERIFY(proto.canExecuteIncomingOperation(cliId, connId, 2, AgentProtocolSession::kCapDeviceInfoBit));
        QCOMPARE(proto.peer(cliId)->allowedCapabilitiesAndroidToDesktop,
                 AgentProtocolSession::kCapNotificationsBit | AgentProtocolSession::kCapDeviceInfoBit);

        ws.close();
        server.stop();
    }

    void stage25112DeviceInfoEndToEndAndIsolation()
    {
        namespace ev = zethropol::agent::events::v1;
        using namespace zethropol::devicecenter;
        using namespace zethropol::devicecenter::agent;

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AgentIdentityStore srvStore(dir.path() + QStringLiteral("/srv"));
        AgentIdentityStore cliStoreA(dir.path() + QStringLiteral("/cliA"));
        AgentIdentityStore cliStoreB(dir.path() + QStringLiteral("/cliB"));
        QVERIFY(srvStore.ensureOrLoad().isOk());
        QVERIFY(cliStoreA.ensureOrLoad().isOk());
        QVERIFY(cliStoreB.ensureOrLoad().isOk());

        const QString devA = QStringLiteral("aaaaaaaa-aaaa-4aaa-8aaa-aaaaaaaaaaaa");
        const QString devB = QStringLiteral("bbbbbbbb-bbbb-4bbb-8bbb-bbbbbbbbbbbb");

        DeviceRegistry reg(dir.path() + QStringLiteral("/reg_25112"));
        auto addTrusted = [&](const QString &name, const QString &cliId, const QByteArray &spki, bool devInfoOn) -> QString {
            DeviceRecord rec;
            rec.displayName = name;
            rec.type = DeviceType::Phone;
            rec.platform = DevicePlatform::Android;
            rec.preferredTransport = TransportType::Tailscale;
            rec.trustState = TrustState::Trusted;
            rec.verifiedFingerprint = QStringLiteral("fp_") + cliId.left(8);
            rec.permissions.deviceInfo = devInfoOn;
            IdentityEvidence spkiEv;
            spkiEv.tier = IdentityEvidenceTier::TrustedUnique;
            spkiEv.kind = QStringLiteral("agent_p256_spki");
            spkiEv.value = QString::fromLatin1(spki.toHex());
            IdentityEvidence idEv;
            idEv.tier = IdentityEvidenceTier::TrustedUnique;
            idEv.kind = QStringLiteral("agent_client_device_id");
            idEv.value = cliId;
            rec.identityEvidences.append(spkiEv);
            rec.identityEvidences.append(idEv);
            QString regId;
            return reg.addDevice(rec, &regId).isOk() ? regId : QString();
        };

        const QString regIdA = addTrusted(QStringLiteral("Galaxy A04s"), devA, cliStoreA.publicKeySpkiDer(), true);
        const QString regIdB = addTrusted(QStringLiteral("Other Phone"), devB, cliStoreB.publicKeySpkiDer(), false);
        QVERIFY(!regIdA.isEmpty());
        QVERIFY(!regIdB.isEmpty());

        AgentTlsServer tlsServer;
        QVERIFY(tlsServer.startListening(QHostAddress::LocalHost, 0, QStringLiteral("zethropol"), dir.path() + QStringLiteral("/tls")));

        ConnectionManager cm(&reg);
        DeviceCenterController ctrl(&reg, &cm);
        ctrl.attachAgentServer(&srvStore, &tlsServer);

        auto *disp = ctrl.agentWireDispatcher();
        QVERIFY(disp != nullptr);

        // 1. Valid snapshot emitted for devA populates deviceTelemetry(regIdA) and leaves devB untouched
        ev::DeviceInfoEnvelope validEnv;
        validEnv.set_protocol_version(1);
        validEnv.set_conn_session_id(std::string(16, '\x11'));
        validEnv.set_seq(1);
        auto *snap = validEnv.mutable_snapshot();
        snap->set_manufacturer("Samsung");
        snap->set_model("SM-A045F");
        snap->set_android_version("14");
        snap->set_android_api_level(34);
        snap->set_battery_percent(82);
        snap->set_battery_charging_known(true);
        snap->set_battery_charging(true);
        snap->set_storage_total_bytes(64ULL * 1024ULL * 1024ULL * 1024ULL);
        snap->set_storage_available_bytes(32ULL * 1024ULL * 1024ULL * 1024ULL);
        snap->set_network_type("wifi");
        std::string rawValid;
        QVERIFY(validEnv.SerializeToString(&rawValid));
        emit disp->deviceInfoEnvelopeReceived(devA, QByteArray(rawValid.data(), static_cast<int>(rawValid.size())));

        const QVariantMap telA = ctrl.deviceTelemetry(regIdA);
        QCOMPARE(telA.value(QStringLiteral("hasData")).toBool(), true);
        QCOMPARE(telA.value(QStringLiteral("manufacturer")).toString(), QStringLiteral("Samsung"));
        QCOMPARE(telA.value(QStringLiteral("model")).toString(), QStringLiteral("SM-A045F"));
        QCOMPARE(telA.value(QStringLiteral("os")).toString(), QStringLiteral("Android 14 (API 34)"));
        QCOMPARE(telA.value(QStringLiteral("battery")).toString(), QStringLiteral("%82 (Şarj oluyor)"));
        QCOMPARE(telA.value(QStringLiteral("storage")).toString(), QStringLiteral("32.0 / 64.0 GB"));
        QCOMPARE(telA.value(QStringLiteral("network")).toString(), QStringLiteral("Wi-Fi"));
        QVERIFY(telA.value(QStringLiteral("updatedAt")).toString() != QStringLiteral("Bilinmiyor"));

        // devB MUST remain isolated (no data leaked from devA)
        QCOMPARE(ctrl.deviceTelemetry(regIdB).value(QStringLiteral("hasData")).toBool(), false);

        // 2. Invalid bounds (battery=150) MUST be rejected without overwriting valid telemetry
        ev::DeviceInfoEnvelope badEnv = validEnv;
        badEnv.mutable_snapshot()->set_battery_percent(150);
        std::string rawBad;
        QVERIFY(badEnv.SerializeToString(&rawBad));
        emit disp->deviceInfoEnvelopeReceived(devA, QByteArray(rawBad.data(), static_cast<int>(rawBad.size())));
        QCOMPARE(ctrl.deviceTelemetry(regIdA).value(QStringLiteral("battery")).toString(), QStringLiteral("%82 (Şarj oluyor)"));

        // 3. Live permission revoke via Security Center path updates protocol mask immediately
        const QVariantMap revRes = ctrl.setDevicePermissionConfirmed(regIdA, QStringLiteral("device_info"), false, true);
        QCOMPARE(revRes.value(QStringLiteral("ok")).toBool(), true);
        QCOMPARE(ctrl.agentProtocolSession()->peer(devA)->allowedCapabilitiesAndroidToDesktop, 0ULL);

        tlsServer.stop();
    }

    void stage25113NotificationForwardingEndToEndAndSecurity()
    {
        namespace ev = zethropol::agent::events::v1;

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AgentIdentityStore srvStore(dir.path() + QStringLiteral("/srv"));
        AgentIdentityStore cliStoreA(dir.path() + QStringLiteral("/cliA"));
        AgentIdentityStore cliStoreB(dir.path() + QStringLiteral("/cliB"));
        QVERIFY(srvStore.ensureOrLoad().isOk());
        QVERIFY(cliStoreA.ensureOrLoad().isOk());
        QVERIFY(cliStoreB.ensureOrLoad().isOk());

        const QString devA = QStringLiteral("33333333-3333-4333-8333-333333333333");
        const QString devB = QStringLiteral("44444444-4444-4444-8444-444444444444");

        DeviceRegistry reg(dir.path() + QStringLiteral("/reg_25113"));
        auto addTrustedAgent = [&](const QString &name, const QString &cliId, const QByteArray &spki) -> QString {
            DeviceRecord rec;
            rec.displayName = name;
            rec.type = DeviceType::Phone;
            rec.platform = DevicePlatform::Android;
            rec.preferredTransport = TransportType::Tailscale;
            rec.trustState = TrustState::Trusted;
            rec.verifiedFingerprint = QStringLiteral("fp_") + cliId.left(8);
            rec.permissions.notifications = true;
            rec.permissions.fileTransfer = true;
            rec.permissions.deviceInfo = true;
            IdentityEvidence spkiEv;
            spkiEv.tier = IdentityEvidenceTier::TrustedUnique;
            spkiEv.kind = QStringLiteral("agent_p256_spki");
            spkiEv.value = QString::fromLatin1(spki.toHex());
            IdentityEvidence idEv;
            idEv.tier = IdentityEvidenceTier::TrustedUnique;
            idEv.kind = QStringLiteral("agent_client_device_id");
            idEv.value = cliId;
            rec.identityEvidences.append(spkiEv);
            rec.identityEvidences.append(idEv);
            QString regId;
            return reg.addDevice(rec, &regId).isOk() ? regId : QString();
        };

        const QString regIdA = addTrustedAgent(QStringLiteral("Samsung A04s"), devA, cliStoreA.publicKeySpkiDer());
        const QString regIdB = addTrustedAgent(QStringLiteral("Other Phone"), devB, cliStoreB.publicKeySpkiDer());
        QVERIFY(!regIdA.isEmpty());
        QVERIFY(!regIdB.isEmpty());

        AgentTlsServer tlsServer;
        QVERIFY(tlsServer.startListening(QHostAddress::LocalHost, 0, QStringLiteral("zethropol"), dir.path() + QStringLiteral("/tls")));

        ConnectionManager cm(&reg);
        DeviceCenterController ctrl(&reg, &cm);
        ctrl.attachAgentServer(&srvStore, &tlsServer);
        auto *disp = ctrl.agentWireDispatcher();
        QVERIFY(disp != nullptr);

        auto serializeNotif = [](const QString &key,
                                 ev::NotificationEventType type,
                                 const QString &pkg,
                                 const QString &app,
                                 const QString &title,
                                 const QString &text,
                                 ev::NotificationVisibilityLevel vis) -> QByteArray {
            ev::NotificationEnvelope env;
            env.set_protocol_version(1);
            env.set_conn_session_id(std::string(16, '\x07'));
            env.set_seq(1);
            env.set_timestamp_epoch_ms(QDateTime::currentMSecsSinceEpoch());
            auto *e = env.mutable_event();
            e->set_notification_key(key.toStdString());
            e->set_event_type(type);
            e->set_package_name(pkg.toStdString());
            e->set_app_name(app.toStdString());
            e->set_title(title.toStdString());
            e->set_text_preview(text.toStdString());
            e->set_visibility(vis);
            e->set_posted_at_epoch_ms(QDateTime::currentMSecsSinceEpoch());
            std::string raw;
            if (!env.SerializeToString(&raw)) {
                return {};
            }
            return QByteArray(raw.data(), static_cast<int>(raw.size()));
        };

        auto *notifSvc = ctrl.notificationService();
        QVERIFY(notifSvc != nullptr);
        notifSvc->clearNormalHistory();

        // 1. POSTED notification arrives for Peer A
        const QString sharedKey = QStringLiteral("0|com.chat|1");
        emit disp->notificationEnvelopeReceived(
            devA, serializeNotif(sharedKey, ev::NOTIFICATION_EVENT_POSTED,
                                 QStringLiteral("com.chat.app"), QStringLiteral("Chat"),
                                 QStringLiteral("Ali"), QStringLiteral("Selam!"),
                                 ev::NOTIFICATION_VISIBILITY_PUBLIC));
        QCOMPARE(notifSvc->history().normalEvents().size(), 1);
        QCOMPARE(notifSvc->history().normalEvents().first().deviceId, regIdA);
        QCOMPARE(notifSvc->history().normalEvents().first().title, QStringLiteral("Chat — Ali"));
        QCOMPARE(notifSvc->history().normalEvents().first().description, QStringLiteral("Selam!"));

        // 2. Duplicate POSTED with identical payload -> still 1 record
        emit disp->notificationEnvelopeReceived(
            devA, serializeNotif(sharedKey, ev::NOTIFICATION_EVENT_POSTED,
                                 QStringLiteral("com.chat.app"), QStringLiteral("Chat"),
                                 QStringLiteral("Ali"), QStringLiteral("Selam!"),
                                 ev::NOTIFICATION_VISIBILITY_PUBLIC));
        QCOMPARE(notifSvc->history().normalEvents().size(), 1);

        // 3. UPDATED with same key updates in-place (still 1 record, new description)
        emit disp->notificationEnvelopeReceived(
            devA, serializeNotif(sharedKey, ev::NOTIFICATION_EVENT_UPDATED,
                                 QStringLiteral("com.chat.app"), QStringLiteral("Chat"),
                                 QStringLiteral("Ali"), QStringLiteral("Güncellenmiş mesaj"),
                                 ev::NOTIFICATION_VISIBILITY_PUBLIC));
        QCOMPARE(notifSvc->history().normalEvents().size(), 1);
        QCOMPARE(notifSvc->history().normalEvents().first().description, QStringLiteral("Güncellenmiş mesaj"));

        // 4. Multi-device isolation: Peer B posts with the SAME notification_key
        emit disp->notificationEnvelopeReceived(
            devB, serializeNotif(sharedKey, ev::NOTIFICATION_EVENT_POSTED,
                                 QStringLiteral("com.chat.app"), QStringLiteral("Chat"),
                                 QStringLiteral("Veli"), QStringLiteral("Peer B mesajı"),
                                 ev::NOTIFICATION_VISIBILITY_PUBLIC));
        QCOMPARE(notifSvc->history().normalEvents().size(), 2);

        // 5. REMOVED for Peer A removes ONLY Peer A's notification & toast, never Peer B's
        emit disp->notificationEnvelopeReceived(
            devA, serializeNotif(sharedKey, ev::NOTIFICATION_EVENT_REMOVED,
                                 QStringLiteral("com.chat.app"), QString(),
                                 QString(), QString(),
                                 ev::NOTIFICATION_VISIBILITY_UNSPECIFIED));
        QCOMPARE(notifSvc->history().normalEvents().size(), 1);
        QCOMPARE(notifSvc->history().normalEvents().first().deviceId, regIdB);

        // 6. PRIVATE visibility is masked as SecuritySensitive
        emit disp->notificationEnvelopeReceived(
            devA, serializeNotif(QStringLiteral("0|com.mail|9"), ev::NOTIFICATION_EVENT_POSTED,
                                 QStringLiteral("com.mail.app"), QStringLiteral("Mail"),
                                 QStringLiteral("LEAK_TITLE"), QStringLiteral("LEAK_BODY"),
                                 ev::NOTIFICATION_VISIBILITY_PRIVATE));
        QCOMPARE(notifSvc->history().normalEvents().size(), 2);
        const NotificationEvent &privEv = notifSvc->history().normalEvents().last();
        QCOMPARE(privEv.privacyClass, NotificationPrivacyClass::SecuritySensitive);
        QVERIFY(!privEv.title.contains(QStringLiteral("LEAK_TITLE")));
        QVERIFY(!privEv.description.contains(QStringLiteral("LEAK_BODY")));
        QCOMPARE(privEv.description, QStringLiteral("Gizli bildirim içeriği gizlendi"));

        // 7. SECRET visibility is completely rejected (never stored)
        emit disp->notificationEnvelopeReceived(
            devA, serializeNotif(QStringLiteral("0|com.sec|10"), ev::NOTIFICATION_EVENT_POSTED,
                                 QStringLiteral("com.sec.app"), QStringLiteral("Sec"),
                                 QStringLiteral("SECRET"), QStringLiteral("TOP_SECRET"),
                                 ev::NOTIFICATION_VISIBILITY_SECRET));
        QCOMPARE(notifSvc->history().normalEvents().size(), 2);

        // 8. Oversized notification_key (>128) is rejected
        emit disp->notificationEnvelopeReceived(
            devA, serializeNotif(QString(129, QLatin1Char('k')), ev::NOTIFICATION_EVENT_POSTED,
                                 QStringLiteral("com.app"), QStringLiteral("App"),
                                 QStringLiteral("T"), QStringLiteral("B"),
                                 ev::NOTIFICATION_VISIBILITY_PUBLIC));
        QCOMPARE(notifSvc->history().normalEvents().size(), 2);

        // 9. Runtime permission revoke disables ONLY CAP_NOTIFICATIONS_BIT for Peer A,
        // preserving CAP_FILE_TRANSFER_BIT and CAP_DEVICE_INFO_BIT, and never affecting Peer B
        const QVariantMap revRes = ctrl.setDevicePermissionConfirmed(
            regIdA, QStringLiteral("notifications"), false, true);
        QCOMPARE(revRes.value(QStringLiteral("ok")).toBool(), true);
        const quint64 maskA = ctrl.agentProtocolSession()->peer(devA)->allowedCapabilitiesAndroidToDesktop;
        QCOMPARE(maskA & AgentProtocolSession::kCapNotificationsBit, 0ULL);
        QVERIFY((maskA & AgentProtocolSession::kCapFileTransferBit) != 0ULL);
        QVERIFY((maskA & AgentProtocolSession::kCapDeviceInfoBit) != 0ULL);
        const quint64 maskB = ctrl.agentProtocolSession()->peer(devB)->allowedCapabilitiesAndroidToDesktop;
        QVERIFY((maskB & AgentProtocolSession::kCapNotificationsBit) != 0ULL);

        tlsServer.stop();
    }

    void stage261MultiDeviceConcurrentSessionIsolation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AgentIdentityStore srvIdStore(dir.path() + QStringLiteral("/srv"));
        QVERIFY(srvIdStore.ensureOrLoad().isOk());
        AgentIdentityStore cliAStore(dir.path() + QStringLiteral("/cli_a"));
        QVERIFY(cliAStore.ensureOrLoad().isOk());
        AgentIdentityStore cliBStore(dir.path() + QStringLiteral("/cli_b"));
        QVERIFY(cliBStore.ensureOrLoad().isOk());

        const QString srvId = QStringLiteral("11111111-1111-4111-8111-111111111111");
        const QString devA = QStringLiteral("aaaaaaaa-aaaa-4aaa-8aaa-aaaaaaaaaaaa");
        const QString devB = QStringLiteral("bbbbbbbb-bbbb-4bbb-8bbb-bbbbbbbbbbbb");
        const QByteArray certPin(32, 0x24);
        const quint64 allCaps = AgentProtocolSession::kCapFileTransferBit
            | AgentProtocolSession::kCapNotificationsBit
            | AgentProtocolSession::kCapDeviceInfoBit;

        AgentProtocolSession proto(srvId, &srvIdStore, certPin);
        QVERIFY(proto.restoreTrustedPeer(devA, cliAStore.publicKeySpkiDer(), allCaps, allCaps).isOk());
        QVERIFY(proto.restoreTrustedPeer(devB, cliBStore.publicKeySpkiDer(), allCaps, allCaps).isOk());

        auto authPeer = [&](const QString &peerId, const AgentIdentityStore &peerStore,
                            char sByte, char cByte, QByteArray *outConnId) {
            const QByteArray sNonce(32, sByte);
            const QByteArray cNonce(32, cByte);
            const QByteArray ctx = AgentCanonicalCodec::buildConnContext(1, certPin, srvId, peerId, sNonce, cNonce);
            const QByteArray connHash = AgentCrypto::sha256(ctx);
            QByteArray cliSig;
            QVERIFY(peerStore.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash), &cliSig).isOk());
            QByteArray srvSig;
            QVERIFY(proto.verifyClientSessionAuth(peerId, sNonce, cNonce, cliSig, outConnId, &srvSig).isOk());
        };

        QByteArray connA, connB;
        authPeer(devA, cliAStore, 0x11, 0x21, &connA);
        authPeer(devB, cliBStore, 0x12, 0x22, &connB);
        QVERIFY(connA != connB);

        // Both Trusted devices are simultaneously active and authorized
        QVERIFY(proto.hasActiveTrustedSession(devA, connA));
        QVERIFY(proto.hasActiveTrustedSession(devB, connB));
        QVERIFY(proto.canExecuteIncomingOperation(devA, connA, 2, AgentProtocolSession::kCapNotificationsBit));
        QVERIFY(proto.canExecuteIncomingOperation(devB, connB, 2, AgentProtocolSession::kCapNotificationsBit));

        // Cross-session IDs are rejected
        QVERIFY(!proto.hasActiveTrustedSession(devA, connB));
        QVERIFY(!proto.hasActiveTrustedSession(devB, connA));

        // Revoking NOTIFICATIONS on devA does NOT affect devB or devA's other capabilities
        QVERIFY(proto.revokeCapabilityForSession(connA, 2, AgentProtocolSession::kCapNotificationsBit).isOk());
        QVERIFY(!proto.canExecuteIncomingOperation(devA, connA, 2, AgentProtocolSession::kCapNotificationsBit));
        QVERIFY(proto.canExecuteIncomingOperation(devA, connA, 2, AgentProtocolSession::kCapFileTransferBit));
        QVERIFY(proto.canExecuteIncomingOperation(devA, connA, 2, AgentProtocolSession::kCapDeviceInfoBit));
        QVERIFY(proto.canExecuteIncomingOperation(devB, connB, 2, AgentProtocolSession::kCapNotificationsBit));

        // Disconnecting devA does NOT invalidate devB
        proto.invalidateConnectionSession(connA);
        QVERIFY(!proto.hasActiveTrustedSession(devA, connA));
        QVERIFY(proto.hasActiveTrustedSession(devB, connB));
        QVERIFY(proto.canExecuteIncomingOperation(devB, connB, 2, AgentProtocolSession::kCapNotificationsBit));

        // Revoking trust for devA does NOT affect devB
        proto.revokePeerTrust(devA);
        QVERIFY(proto.hasActiveTrustedSession(devB, connB));
        QVERIFY(proto.canExecuteIncomingOperation(devB, connB, 2, AgentProtocolSession::kCapNotificationsBit));
    }

    void stage261CapabilityRevokeReenableAuthReadyAndReplayProtection()
    {
        namespace pb = zethropol::agent::pairing::v1;
        namespace ev = zethropol::agent::events::v1;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AgentIdentityStore srvIdStore(dir.path() + QStringLiteral("/srv"));
        QVERIFY(srvIdStore.ensureOrLoad().isOk());
        AgentIdentityStore cliStore(dir.path() + QStringLiteral("/cli"));
        QVERIFY(cliStore.ensureOrLoad().isOk());

        AgentTlsServer tlsServer;
        QVERIFY(tlsServer.startListening(QHostAddress::LocalHost, 0, QStringLiteral("zethropol-agent-test"), dir.path() + QStringLiteral("/tls")));
        const QByteArray certPin = tlsServer.certSha256Pin();

        const QString srvId = QStringLiteral("22222222-2222-4222-8222-222222222222");
        const QString cliId = QStringLiteral("dddddddd-dddd-4ddd-8ddd-dddddddddddd");
        const quint64 allCaps = AgentProtocolSession::kCapFileTransferBit
            | AgentProtocolSession::kCapNotificationsBit
            | AgentProtocolSession::kCapDeviceInfoBit;

        DeviceRegistry reg(dir.path());
        AgentProtocolSession proto(srvId, &srvIdStore, certPin);
        QVERIFY(proto.restoreTrustedPeer(cliId, cliStore.publicKeySpkiDer(), allCaps, allCaps).isOk());
        AgentWireDispatcher dispatcher(&tlsServer, &proto, &reg);

        QSignalSpy errSpy(&dispatcher, &AgentWireDispatcher::wireProtocolError);
        QSignalSpy notifSpy(&dispatcher, &AgentWireDispatcher::notificationEnvelopeReceived);
        QSignalSpy devInfoSpy(&dispatcher, &AgentWireDispatcher::deviceInfoEnvelopeReceived);

        auto connectAndAuth = [&](QWebSocket &ws, QList<pb::PairingEnvelope> &rxList, QByteArray &outConnId) {
            QSslConfiguration sslCfg = QSslConfiguration::defaultConfiguration();
            sslCfg.setPeerVerifyMode(QSslSocket::VerifyNone);
            ws.setSslConfiguration(sslCfg);
            QSignalSpy connSpy(&ws, &QWebSocket::connected);
            QSignalSpy binSpy(&ws, &QWebSocket::binaryMessageReceived);
            QObject::connect(&ws, &QWebSocket::binaryMessageReceived, [&](const QByteArray &msg) {
                pb::PairingEnvelope e;
                if (e.ParseFromArray(msg.constData(), msg.size())) {
                    rxList.append(e);
                }
            });
            ws.open(QUrl(QStringLiteral("wss://127.0.0.1:%1").arg(tlsServer.serverPort())));
            QVERIFY(connSpy.wait(3000));

            // 1. Trigger SessionHello
            pb::PairingEnvelope helloReq;
            helloReq.set_protocol_version(1);
            helloReq.set_client_msg_id(1);
            helloReq.mutable_session_hello();
            std::string b;
            QVERIFY(helloReq.SerializeToString(&b));
            ws.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
            QTRY_VERIFY_WITH_TIMEOUT(!rxList.isEmpty(), 3000);
            const auto srvHello = rxList.takeFirst().session_hello();
            const QByteArray srvNonce(srvHello.server_conn_nonce().data(), static_cast<int>(srvHello.server_conn_nonce().size()));
            const QByteArray cliNonce(32, 0x55);

            // 2. SessionHelloAck
            pb::PairingEnvelope helloAck;
            helloAck.set_protocol_version(1);
            helloAck.set_client_msg_id(2);
            helloAck.mutable_session_hello_ack()->set_client_device_id(cliId.toStdString());
            helloAck.mutable_session_hello_ack()->set_client_conn_nonce(cliNonce.constData(), 32);
            QVERIFY(helloAck.SerializeToString(&b));
            ws.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));

            // 3. SessionAuth
            const QByteArray ctx = AgentCanonicalCodec::buildConnContext(1, certPin, srvId, cliId, srvNonce, cliNonce);
            const QByteArray connHash = AgentCrypto::sha256(ctx);
            outConnId = connHash.left(16);
            QByteArray cliSig;
            QVERIFY(cliStore.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash), &cliSig).isOk());
            pb::PairingEnvelope sAuth;
            sAuth.set_protocol_version(1);
            sAuth.set_client_msg_id(3);
            sAuth.mutable_session_auth()->set_conn_session_id(outConnId.constData(), 16);
            sAuth.mutable_session_auth()->set_client_signature_der(cliSig.constData(), static_cast<size_t>(cliSig.size()));
            QVERIFY(sAuth.SerializeToString(&b));
            ws.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
            QTRY_VERIFY_WITH_TIMEOUT(!rxList.isEmpty(), 3000);
            QCOMPARE(rxList.takeFirst().payload_case(), pb::PairingEnvelope::kSessionAuthAck);
        };

        QWebSocket ws1;
        QList<pb::PairingEnvelope> rx1;
        QByteArray connId1;
        connectAndAuth(ws1, rx1, connId1);

        // B-5: AuthReadyRequest -> AuthReadyAck must populate responder_device_id & peer_device_id
        auto sendAuthReady = [&](QWebSocket &ws, quint32 msgId, const QByteArray &cid, quint64 reqId, quint64 reqCaps) {
            pb::PairingEnvelope env;
            env.set_protocol_version(1);
            env.set_client_msg_id(msgId);
            auto *ar = env.mutable_auth_ready_request();
            ar->set_direction(pb::AUTH_DIRECTION_ANDROID_TO_DESKTOP);
            ar->set_conn_session_id(cid.constData(), 16);
            ar->set_request_id(reqId);
            ar->set_sender_device_id(cliId.toStdString());
            ar->set_receiver_device_id(srvId.toStdString());
            ar->set_requested_capabilities(reqCaps);
            std::string b;
            QVERIFY(env.SerializeToString(&b));
            ws.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
        };

        sendAuthReady(ws1, 4, connId1, 1, allCaps);
        QTRY_VERIFY_WITH_TIMEOUT(!rx1.isEmpty(), 3000);
        const auto ack1 = rx1.takeFirst().auth_ready_ack();
        QVERIFY(ack1.ready());
        QCOMPARE(QString::fromStdString(ack1.responder_device_id()), srvId);
        QCOMPARE(QString::fromStdString(ack1.peer_device_id()), cliId);
        QCOMPARE(ack1.granted_capabilities(), allCaps);

        // B-2: Android sends CapabilityRevokedNotice for NOTIFICATIONS (0x02)
        {
            pb::PairingEnvelope rev;
            rev.set_protocol_version(1);
            rev.set_client_msg_id(5);
            auto *n = rev.mutable_capability_revoked_notice();
            n->set_affected_direction(pb::AUTH_DIRECTION_ANDROID_TO_DESKTOP);
            n->set_conn_session_id(connId1.constData(), 16);
            n->set_revoker_device_id(cliId.toStdString());
            n->set_revocation_seq(1);
            n->set_revoked_capabilities(AgentProtocolSession::kCapNotificationsBit);
            std::string b;
            QVERIFY(rev.SerializeToString(&b));
            ws1.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
        }
        QTRY_VERIFY_WITH_TIMEOUT(!proto.canExecuteIncomingOperation(cliId, connId1, 2, AgentProtocolSession::kCapNotificationsBit), 3000);
        // Linux persistent policy must NOT be wiped, and FILE_TRANSFER/DEVICE_INFO stay active
        QVERIFY((proto.peer(cliId)->allowedCapabilitiesAndroidToDesktop & AgentProtocolSession::kCapNotificationsBit) != 0ULL);
        QVERIFY(proto.canExecuteIncomingOperation(cliId, connId1, 2, AgentProtocolSession::kCapFileTransferBit));
        QVERIFY(proto.canExecuteIncomingOperation(cliId, connId1, 2, AgentProtocolSession::kCapDeviceInfoBit));

        // B-2: Android re-enables NOTIFICATIONS -> fresh AuthReadyRequest restores 0x02 without reconnect!
        sendAuthReady(ws1, 6, connId1, 2, allCaps);
        QTRY_VERIFY_WITH_TIMEOUT(!rx1.isEmpty(), 3000);
        const auto ack2 = rx1.takeFirst().auth_ready_ack();
        QVERIFY(ack2.ready());
        QCOMPARE(ack2.granted_capabilities(), allCaps);
        QVERIFY(proto.canExecuteIncomingOperation(cliId, connId1, 2, AgentProtocolSession::kCapNotificationsBit));

        // B-4: Valid NotificationEnvelope (msgId=7, seq=1) accepted
        auto sendNotif = [&](QWebSocket &ws, quint32 msgId, const QByteArray &cid, quint64 seq) {
            pb::PairingEnvelope env;
            env.set_protocol_version(1);
            env.set_client_msg_id(msgId);
            auto *ne = env.mutable_notification_envelope();
            ne->set_protocol_version(1);
            ne->set_conn_session_id(cid.constData(), 16);
            ne->set_seq(seq);
            ne->mutable_event()->set_notification_key("k1");
            ne->mutable_event()->set_event_type(ev::NOTIFICATION_EVENT_POSTED);
            ne->mutable_event()->set_package_name("org.example");
            ne->mutable_event()->set_app_name("Example");
            ne->mutable_event()->set_visibility(ev::NOTIFICATION_VISIBILITY_PUBLIC);
            std::string b;
            QVERIFY(env.SerializeToString(&b));
            ws.sendBinaryMessage(QByteArray(b.data(), static_cast<int>(b.size())));
        };

        sendNotif(ws1, 7, connId1, 1);
        QTRY_COMPARE_WITH_TIMEOUT(notifSpy.size(), 1, 3000);

        // B-4: Duplicate client_msg_id=7 rejected
        sendNotif(ws1, 7, connId1, 2);
        QTRY_VERIFY_WITH_TIMEOUT(!errSpy.isEmpty(), 3000);
        QCOMPARE(errSpy.takeFirst().at(0).toString(), QStringLiteral("STALE_OR_DUPLICATE_CLIENT_MSG_ID"));
        QCOMPARE(notifSpy.size(), 1);

        // B-4: Duplicate NotificationEnvelope.seq=1 with new client_msg_id=8 rejected
        sendNotif(ws1, 8, connId1, 1);
        QTRY_VERIFY_WITH_TIMEOUT(!errSpy.isEmpty(), 3000);
        QCOMPARE(errSpy.takeFirst().at(0).toString(), QStringLiteral("STALE_OR_DUPLICATE_NOTIFICATION_SEQ"));
        QCOMPARE(notifSpy.size(), 1);

        // B-4: Reconnect resets counters cleanly
        ws1.close();
        QWebSocket ws2;
        QList<pb::PairingEnvelope> rx2;
        QByteArray connId2;
        connectAndAuth(ws2, rx2, connId2);
        sendNotif(ws2, 4, connId2, 1);
        QTRY_COMPARE_WITH_TIMEOUT(notifSpy.size(), 2, 3000);

        ws2.close();
        tlsServer.stop();
    }

    void stage272TelemetryStalenessAndFreshness()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path() + QStringLiteral("/reg"));
        ConnectionManager conn(&reg);
        DeviceCenterController ctrl(&reg, &conn);

        DeviceRecord dev;
        dev.displayName = QStringLiteral("Galaxy A04s");
        dev.trustState = TrustState::Trusted;
        dev.permissions.deviceInfo = true;
        QString regId;
        QVERIFY(reg.addDevice(dev, &regId).isOk());
        QVERIFY(!regId.isEmpty());

        const QByteArray sessId(16, '\x55');
        conn.setAgentSessionConnected(regId, sessId);

        auto setTelemetry = [&](const DeviceTelemetrySnapshot &snap) {
            ctrl.updateDeviceTelemetry(regId, snap);
        };

        // 1. Fresh snapshot (< 15 min) while online -> isStale == false
        DeviceTelemetrySnapshot fresh;
        fresh.manufacturer = QStringLiteral("Samsung");
        fresh.model = QStringLiteral("SM-A045F");
        fresh.batteryPercent = 82;
        fresh.updatedAtUtc = QDateTime::currentDateTimeUtc();
        setTelemetry(fresh);
        QVariantMap t1 = ctrl.deviceTelemetry(regId);
        QCOMPARE(t1.value(QStringLiteral("hasData")).toBool(), true);
        QCOMPARE(t1.value(QStringLiteral("isStale")).toBool(), false);

        // 2. Aged snapshot (> 15 min) while still online -> isStale == true
        DeviceTelemetrySnapshot aged = fresh;
        aged.updatedAtUtc = QDateTime::currentDateTimeUtc().addSecs(-1000);
        setTelemetry(aged);
        QVariantMap t2 = ctrl.deviceTelemetry(regId);
        QCOMPARE(t2.value(QStringLiteral("isStale")).toBool(), true);

        // 3. Invalid updatedAtUtc while online -> safe fallback (ageStale == false)
        DeviceTelemetrySnapshot invalidTs = fresh;
        invalidTs.updatedAtUtc = QDateTime();
        setTelemetry(invalidTs);
        QVariantMap t3 = ctrl.deviceTelemetry(regId);
        QCOMPARE(t3.value(QStringLiteral("isStale")).toBool(), false);

        // 4. Offline device with fresh timestamp -> isStale == true
        setTelemetry(fresh);
        conn.setAgentSessionDisconnected(regId, sessId);
        QVariantMap t4 = ctrl.deviceTelemetry(regId);
        QCOMPARE(t4.value(QStringLiteral("isStale")).toBool(), true);

        // 5. Reconnected + new snapshot -> isStale cleared back to false
        conn.setAgentSessionConnected(regId, QByteArray(16, '\x66'));
        fresh.updatedAtUtc = QDateTime::currentDateTimeUtc();
        setTelemetry(fresh);
        QVariantMap t5 = ctrl.deviceTelemetry(regId);
        QCOMPARE(t5.value(QStringLiteral("isStale")).toBool(), false);
    }
};

QTEST_MAIN(DeviceCenterAgentTest)
#include "DeviceCenterAgentTest.moc"
