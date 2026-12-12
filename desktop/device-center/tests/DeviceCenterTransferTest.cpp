#include "core/DeviceRegistry.h"
#include "transfer/CliTransferAdapter.h"
#include "agent/AgentCanonicalCodec.h"
#include "agent/AgentCrypto.h"
#include "agent/AgentIdentityStore.h"
#include "agent/AgentProtocolSession.h"
#include "agent/AgentIdentityStore.h"
#include "agent/AgentTlsServer.h"
#include "agent/AgentTransferSession.h"
#include "agent/AgentWireDispatcher.h"
#include "transfer/AgentTransferAdapter.h"
#include "ui/DeviceCenterController.h"
#include "transfer/TransferManager.h"
#include "transports/ConnectionManager.h"
#include "transports/IProcessRunner.h"
#include "transports/TailscaleAdapter.h"
#include "ui/DeviceCenterController.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

namespace {

class TransferMockRunner final : public IProcessRunner {
public:
    explicit TransferMockRunner(QObject *parent = nullptr) : IProcessRunner(parent) {}

    QString bin = QStringLiteral("/usr/bin/kdeconnect-cli");
    ProcessRunResult next{true, false, false, 0, {}, {}, {}};
    bool holdOpen = false;
    bool running = false;
    Callback pendingCb;

    QString findExecutable(const QString &) const override { return bin; }
    bool isRunning() const override { return running; }

    void runAsync(const QString &, const QStringList &, int, Callback cb) override
    {
        if (holdOpen) {
            running = true;
            pendingCb = std::move(cb);
            return;
        }
        if (cb) cb(next);
    }

    void cancel() override
    {
        if (running) {
            running = false;
            if (pendingCb) {
                Callback cb = std::move(pendingCb);
                cb({true, false, true, -1, {}, {}, QStringLiteral("İptal edildi.")});
            }
        }
    }
};

} // namespace

class DeviceCenterTransferTest : public QObject {
    Q_OBJECT

private slots:
    void securityPathValidationTrustPermissionAndOverwriteConfirmation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString sampleFile = dir.path() + QStringLiteral("/photo.jpg");
        {
            QFile f(sampleFile);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("sample-image-bytes");
        }

        DeviceRegistry reg(dir.path());
        ConnectionManager connMgr(&reg);
        TransferManager tm(&reg, &connMgr);

        TransferMockRunner runner;
        CliTransferAdapter kdeTransfer(TransportType::KdeConnect, &runner);
        tm.registerTransferAdapter(&kdeTransfer);

        // Path traversal rejected
        QCOMPARE(TransferManager::validateSafePath(QStringLiteral("/tmp/../etc/passwd")).code,
                 DeviceErrorCode::InvalidArgument);
        QCOMPARE(TransferManager::validateSafePath(QStringLiteral("..\\secret")).code,
                 DeviceErrorCode::InvalidArgument);

        // Untrusted device rejected
        DeviceRecord dev;
        dev.displayName = QStringLiteral("Galaxy A04s");
        dev.preferredTransport = TransportType::KdeConnect;
        dev.trustState = TrustState::Untrusted;
        dev.connections.append({TransportType::KdeConnect, QStringLiteral("kde_1"), QStringLiteral("LAN"), true, {}, {}});
        QString devId;
        QVERIFY(reg.addDevice(dev, &devId).isOk());

        QCOMPARE(tm.enqueueFileTransfer(devId, sampleFile).code, DeviceErrorCode::AuthenticationFailed);

        // Trusted device WITHOUT FileTransfer permission -> rejected
        QVERIFY(reg.setTrustState(devId, TrustState::Trusted).isOk());
        QCOMPARE(tm.enqueueFileTransfer(devId, sampleFile).code, DeviceErrorCode::UnsupportedCapability);

        // Grant FileTransfer permission -> overwrite without confirmation rejected
        QVERIFY(reg.grantPermission(devId, Capability::FileTransfer).isOk());
        QCOMPARE(tm.enqueueFileTransfer(devId, sampleFile, {}, /*destinationExists=*/true, /*overwriteConfirmed=*/false).code,
                 DeviceErrorCode::InvalidArgument);

        // Confirmed overwrite -> succeeds!
        QString tid;
        QVERIFY(tm.enqueueFileTransfer(devId, sampleFile, {}, true, true, &tid).isOk());
        const auto item = tm.findTransfer(tid);
        QVERIFY(item.has_value());
        QCOMPARE(item->state, TransferState::Completed);
        QCOMPARE(item->transferredBytes, item->totalBytes);
        QCOMPARE(tm.hasActiveTransfers(), false);
    }

    void multiFileQueueTransportLockCancelAndConnectionLoss()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString f1 = dir.path() + QStringLiteral("/a.bin");
        const QString f2 = dir.path() + QStringLiteral("/b.bin");
        for (const QString &p : {f1, f2}) {
            QFile f(p);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("payload");
        }

        DeviceRegistry reg(dir.path());
        DeviceRecord dev;
        dev.displayName = QStringLiteral("Galaxy A04s");
        dev.preferredTransport = TransportType::Tailscale;
        dev.trustState = TrustState::Trusted;
        dev.connections.append({TransportType::Tailscale, QStringLiteral("100.64.0.47"), QStringLiteral("TS"), true, {}, {}});
        dev.connections.append({TransportType::KdeConnect, QStringLiteral("kde_1"), QStringLiteral("LAN"), true, {}, {}});
        QString devId;
        QVERIFY(reg.addDevice(dev, &devId).isOk());
        QVERIFY(reg.grantPermission(devId, Capability::FileTransfer).isOk());

        ConnectionManager connMgr(&reg);
        TransferManager tm(&reg, &connMgr);

        TransferMockRunner tsRunner;
        tsRunner.bin = QStringLiteral("/usr/bin/tailscale");
        tsRunner.holdOpen = true;
        CliTransferAdapter tsTransfer(TransportType::Tailscale, &tsRunner);
        tm.registerTransferAdapter(&tsTransfer);

        // Enqueue 2 files: 1st is Transferring, 2nd is Pending in queue
        QString tid1, tid2;
        QVERIFY(tm.enqueueFileTransfer(devId, f1, {}, false, false, &tid1).isOk());
        QVERIFY(tm.enqueueFileTransfer(devId, f2, {}, false, false, &tid2).isOk());
        QCOMPARE(tm.findTransfer(tid1)->state, TransferState::Transferring);
        QCOMPARE(tm.findTransfer(tid2)->state, TransferState::Pending);
        QVERIFY(tm.hasActiveTransfers());

        // Switching preferredTransport during active transfer MUST be blocked!
        QCOMPARE(connMgr.setPreferredTransport(devId, TransportType::KdeConnect).code,
                 DeviceErrorCode::InvalidArgument);

        // Cancel pending 2nd transfer and active 1st transfer cleanly
        QVERIFY(tm.cancelTransfer(tid2).isOk());
        QCOMPARE(tm.findTransfer(tid2)->state, TransferState::Cancelled);
        QVERIFY(tm.cancelTransfer(tid1).isOk());
        QCOMPARE(tm.findTransfer(tid1)->state, TransferState::Cancelled);
        QVERIFY(!tm.hasActiveTransfers());

        // Once no active transfer, preferredTransport can be changed by user
        QVERIFY(connMgr.setPreferredTransport(devId, TransportType::KdeConnect).isOk());
    }

    void stage51SymlinkRejectionCliErrorsHistoryRestartAndLocalFileExplorer()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString realFile = dir.path() + QStringLiteral("/doc.txt");
        {
            QFile f(realFile);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("hello-zethropol");
        }
        const QString symFile = dir.path() + QStringLiteral("/link.txt");
        QVERIFY(QFile::link(realFile, symFile));

        DeviceRegistry reg(dir.path());
        DeviceRecord dev;
        dev.displayName = QStringLiteral("Galaxy A04s");
        dev.preferredTransport = TransportType::KdeConnect;
        dev.trustState = TrustState::Trusted;
        dev.connections.append({TransportType::KdeConnect, QStringLiteral("kde_1"), QStringLiteral("LAN"), true, {}, {}});
        QString devId;
        QVERIFY(reg.addDevice(dev, &devId).isOk());
        QVERIFY(reg.grantPermission(devId, Capability::FileTransfer).isOk());

        ConnectionManager connMgr(&reg);
        TransferManager tm(&reg, &connMgr);

        TransferMockRunner runner;
        CliTransferAdapter kdeTransfer(TransportType::KdeConnect, &runner);
        tm.registerTransferAdapter(&kdeTransfer);

        // 1. Symlink MUST be rejected
        QCOMPARE(tm.enqueueFileTransfer(devId, symFile).code, DeviceErrorCode::InvalidArgument);

        // 2. CLI non-zero exit code -> Failed with errorMessage
        runner.next = {true, false, false, 2, {}, QStringLiteral("connection refused"), {}};
        QString failTid;
        QVERIFY(tm.enqueueFileTransfer(devId, realFile, {}, false, false, &failTid).isOk());
        QCOMPARE(tm.findTransfer(failTid)->state, TransferState::Failed);
        QCOMPARE(tm.findTransfer(failTid)->errorMessage, QStringLiteral("connection refused"));

        // 3. CLI success -> Completed & persisted to transfers.json
        runner.next = {true, false, false, 0, {}, {}, {}};
        QString okTid;
        QVERIFY(tm.enqueueFileTransfer(devId, realFile, {}, false, false, &okTid).isOk());
        QCOMPARE(tm.findTransfer(okTid)->state, TransferState::Completed);

        // 4. Reload history after restart: Completed & Failed preserved
        {
            TransferManager reloaded(&reg, &connMgr);
            QVERIFY(reloaded.reloadHistory().isOk());
            QCOMPARE(reloaded.allTransfers().size(), 2);
            QCOMPARE(reloaded.findTransfer(okTid)->state, TransferState::Completed);
            QCOMPARE(reloaded.findTransfer(failTid)->state, TransferState::Failed);
        }

        // 5. Stale "transferring" record in transfers.json from previous crash -> marked Failed, NEVER auto-resumed
        {
            QFile hf(tm.historyFilePath());
            QVERIFY(hf.open(QIODevice::WriteOnly | QIODevice::Truncate));
            hf.write(R"({"schemaVersion":1,"transfers":[{"transferId":"stale-1","sourceDeviceId":"local","targetDeviceId":"d1","transport":"kdeconnect","fileName":"x.bin","totalBytes":100,"transferredBytes":20,"state":"transferring"}]})");
            hf.close();
            TransferManager afterCrash(&reg, &connMgr);
            QVERIFY(afterCrash.reloadHistory().isOk());
            QCOMPARE(afterCrash.findTransfer(QStringLiteral("stale-1"))->state, TransferState::Failed);
            QVERIFY(!afterCrash.hasActiveTransfers());
        }

        // 6. Local file explorer lists real files and skips symlinks
        DeviceCenterController ctrl(&reg, &connMgr);
        const QVariantList entries = ctrl.listLocalDirectory(dir.path());
        bool foundReal = false;
        bool foundSym = false;
        for (const QVariant &v : entries) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("name")).toString() == QStringLiteral("doc.txt")) foundReal = true;
            if (m.value(QStringLiteral("name")).toString() == QStringLiteral("link.txt")) foundSym = true;
        }
        QVERIFY(foundReal);
        QVERIFY(!foundSym);
    }

    void multiTargetFileSharingIsolatesPerTargetResultsAndSecurity()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager connMgr(&reg);
        DeviceCenterController ctrl(&reg, &connMgr);

        // Register deterministic local stub adapter for KdeConnect (no adapter for IosUsb)
        class LocalStubAdapter : public ITransferAdapter {
        public:
            explicit LocalStubAdapter(TransportType t, QObject *p) : ITransferAdapter(p), m_t(t) {}
            TransportType transportType() const noexcept override { return m_t; }
            bool supportsResume() const noexcept override { return false; }
            bool isBusy() const noexcept override { return m_busy; }
            void startSend(const TransferItem &, int, CompletionCallback) override { m_busy = true; }
            void cancel() override { m_busy = false; }
        private:
            TransportType m_t;
            bool m_busy = false;
        };
        ctrl.transferManager()->registerTransferAdapter(new LocalStubAdapter(TransportType::KdeConnect, ctrl.transferManager()));

        const QString realFile = dir.filePath(QStringLiteral("shared.txt"));
        {
            QFile f(realFile);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("hello multi-target");
        }

        auto addDev = [&](const QString &name, TrustState trust, bool filePerm, TransportType tr) -> QString {
            DeviceRecord d;
            d.displayName = name;
            d.trustState = trust;
            d.preferredTransport = tr;
            d.permissions.fileTransfer = filePerm;
            DeviceConnectionInfo ci;
            ci.transport = tr;
            ci.transportDeviceId = name + QStringLiteral("-ep");
            d.connections.append(ci);
            QString id;
            (void)reg.addDevice(d, &id);
            return id;
        };

        const QString idOk1 = addDev(QStringLiteral("Android-1"), TrustState::Trusted, true, TransportType::KdeConnect);
        const QString idOk2 = addDev(QStringLiteral("Android-2"), TrustState::Trusted, true, TransportType::KdeConnect);
        const QString idUntrusted = addDev(QStringLiteral("Untrusted-Dev"), TrustState::Untrusted, true, TransportType::KdeConnect);
        const QString idNoPerm = addDev(QStringLiteral("NoPerm-Dev"), TrustState::Trusted, false, TransportType::KdeConnect);
        const QString idIosUnsupported = addDev(QStringLiteral("iPhone-USB"), TrustState::Trusted, true, TransportType::IosUsb);

        // Pass idOk1 twice to verify duplicate physical device deduplication
        const QVariantList results = ctrl.enqueueMultiTargetFileTransfer(
            {idOk1, idOk1, idUntrusted, idNoPerm, idIosUnsupported, idOk2},
            realFile);

        // 5 unique targets (duplicate idOk1 collapsed)
        QCOMPARE(results.size(), 5);

        QMap<QString, QVariantMap> byId;
        for (const QVariant &v : results) {
            const QVariantMap m = v.toMap();
            byId.insert(m.value(QStringLiteral("deviceId")).toString(), m);
        }

        // Both valid targets queued with distinct transferIds despite failures in other targets
        QCOMPARE(byId[idOk1].value(QStringLiteral("status")).toString(), QStringLiteral("queued"));
        QCOMPARE(byId[idOk2].value(QStringLiteral("status")).toString(), QStringLiteral("queued"));
        const QString tid1 = byId[idOk1].value(QStringLiteral("transferId")).toString();
        const QString tid2 = byId[idOk2].value(QStringLiteral("transferId")).toString();
        QVERIFY(!tid1.isEmpty());
        QVERIFY(!tid2.isEmpty());
        QVERIFY(tid1 != tid2);

        // Untrusted and NoPerm targets failed independently
        QCOMPARE(byId[idUntrusted].value(QStringLiteral("status")).toString(), QStringLiteral("failed"));
        QCOMPARE(byId[idNoPerm].value(QStringLiteral("status")).toString(), QStringLiteral("failed"));

        // iOS USB without transfer adapter reported explicitly as unsupported
        QCOMPARE(byId[idIosUnsupported].value(QStringLiteral("status")).toString(), QStringLiteral("unsupported"));
        QCOMPARE(byId[idIosUnsupported].value(QStringLiteral("supported")).toBool(), false);
    }

    void agentTransferSessionEndToEndResumeSecurityAndBackpressure()
    {
        namespace tb = zethropol::agent::transfer::v1;
        using namespace zethropol::devicecenter::agent;

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AgentIdentityStore srvStore(dir.path() + QStringLiteral("/srv"));
        AgentIdentityStore cliStore(dir.path() + QStringLiteral("/cli"));
        QVERIFY(srvStore.ensureOrLoad().isOk());
        QVERIFY(cliStore.ensureOrLoad().isOk());

        const QString srvId = QStringLiteral("11111111-1111-4111-8111-111111111111");
        const QString cliId = QStringLiteral("22222222-2222-4222-8222-222222222222");
        const QByteArray pin(32, '\x44');
        AgentProtocolSession proto(srvId, &srvStore, pin);
        QVERIFY(proto.restoreTrustedPeer(cliId, cliStore.publicKeySpkiDer(), 0x3f, 0x3f).isOk());

        // Authenticate session + AuthReady for FileTransfer
        const QByteArray sNonce(32, '\x11');
        const QByteArray cNonce(32, '\x22');
        const QByteArray ctx = AgentCanonicalCodec::buildConnContext(1, pin, srvId, cliId, sNonce, cNonce);
        const QByteArray connHash = AgentCrypto::sha256(ctx);
        QByteArray cliSig, connId, srvSig;
        QVERIFY(cliStore.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash), &cliSig).isOk());
        QVERIFY(proto.verifyClientSessionAuth(cliId, sNonce, cNonce, cliSig, &connId, &srvSig).isOk());
        QByteArray digest;
        quint64 granted = 0;
        bool ready = false;
        QVERIFY(proto.handleAuthReadyRequest(2, connId, 1, cliId, srvId, 0x01, &digest, &granted, &ready).isOk());
        QVERIFY(ready);

        // Prepare a 70000-byte payload (64 KiB + 4464-byte final chunk)
        QByteArray payload(70000, '\0');
        for (int i = 0; i < payload.size(); ++i) {
            payload[i] = static_cast<char>((i * 31) & 0xFF);
        }
        const QByteArray expectedSha = QCryptographicHash::hash(payload, QCryptographicHash::Sha256);

        const QString recvDir = dir.path() + QStringLiteral("/recv");
        QList<tb::TransferEnvelope> sentByServer;
        AgentTransferSession session(&proto, recvDir, [&](const QString &, const QByteArray &bytes) {
            tb::TransferEnvelope e;
            if (e.ParseFromArray(bytes.constData(), bytes.size())) {
                sentByServer.append(e);
            }
            return true;
        });

        auto sendFrame = [&](const tb::TransferEnvelope &env, const QString &sender = QString()) -> bool {
            std::string b;
            if (!env.SerializeToString(&b)) {
                return false;
            }
            return session.handleIncomingFrame(sender.isEmpty() ? cliId : sender,
                                               QByteArray(b.data(), static_cast<int>(b.size())));
        };

        const QByteArray tid(16, '\x7A');

        // 1. Unauthorized / wrong conn_session_id rejected
        {
            tb::TransferEnvelope bad;
            bad.set_protocol_version(1);
            bad.set_conn_session_id(std::string(16, '\xFF'));
            bad.set_transfer_id(tid.constData(), 16);
            bad.mutable_transfer_offer()->set_transfer_id(tid.constData(), 16);
            QCOMPARE(sendFrame(bad), false);
            QCOMPARE(sentByServer.last().payload_case(), tb::TransferEnvelope::kTransferReject);
        }

        // 2. Path traversal rejected
        {
            tb::TransferEnvelope badPath;
            badPath.set_protocol_version(1);
            badPath.set_conn_session_id(connId.constData(), 16);
            badPath.set_transfer_id(tid.constData(), 16);
            auto *o = badPath.mutable_transfer_offer();
            o->set_transfer_id(tid.constData(), 16);
            o->set_conn_session_id(connId.constData(), 16);
            o->set_direction(tb::TRANSFER_DIRECTION_ANDROID_TO_DESKTOP);
            o->set_file_name("../evil.bin");
            o->set_total_bytes(70000);
            o->set_chunk_size(65536);
            o->set_expected_sha256(expectedSha.constData(), 32);
            QCOMPARE(sendFrame(badPath), false);
        }

        // 3. Insufficient disk space rejected
        session.setSimulatedAvailableDiskBytes(1024);
        tb::TransferEnvelope validOffer;
        validOffer.set_protocol_version(1);
        validOffer.set_conn_session_id(connId.constData(), 16);
        validOffer.set_transfer_id(tid.constData(), 16);
        {
            auto *o = validOffer.mutable_transfer_offer();
            o->set_transfer_id(tid.constData(), 16);
            o->set_conn_session_id(connId.constData(), 16);
            o->set_direction(tb::TRANSFER_DIRECTION_ANDROID_TO_DESKTOP);
            o->set_file_name("sample.bin");
            o->set_total_bytes(70000);
            o->set_chunk_size(65536);
            o->set_expected_sha256(expectedSha.constData(), 32);
            o->set_overwrite_requested(false);
        }
        QCOMPARE(sendFrame(validOffer), false);
        QCOMPARE(sentByServer.last().transfer_reject().reason(), tb::TRANSFER_REJECT_STORAGE_FULL);
        session.setSimulatedAvailableDiskBytes(-1);

        // 4. Valid offer accepted -> send chunk 0 (64 KiB) -> duplicate chunk 0 idempotent -> simulate disconnect -> resume!
        QVERIFY(sendFrame(validOffer));
        QCOMPARE(sentByServer.last().payload_case(), tb::TransferEnvelope::kTransferAccept);
        QCOMPARE(sentByServer.last().transfer_accept().resume_offset(), 0ULL);

        tb::TransferEnvelope ch0;
        ch0.set_protocol_version(1);
        ch0.set_conn_session_id(connId.constData(), 16);
        ch0.set_transfer_id(tid.constData(), 16);
        ch0.mutable_transfer_chunk()->set_transfer_id(tid.constData(), 16);
        ch0.mutable_transfer_chunk()->set_chunk_index(0);
        ch0.mutable_transfer_chunk()->set_offset(0);
        ch0.mutable_transfer_chunk()->set_data(payload.constData(), 65536);
        QVERIFY(sendFrame(ch0));
        QCOMPARE(sentByServer.last().transfer_chunk_ack().acked_offset(), 65536ULL);

        // Idempotent duplicate chunk 0 accepted
        QVERIFY(sendFrame(ch0));
        QCOMPARE(sentByServer.last().transfer_chunk_ack().acked_offset(), 65536ULL);

        // Simulate connection loss -> .part and .part.meta preserved
        session.onConnectionLost();
        QVERIFY(!session.hasActiveTransfer());

        // Re-offer same transfer -> resumes at 65536!
        QVERIFY(sendFrame(validOffer));
        QCOMPARE(sentByServer.last().payload_case(), tb::TransferEnvelope::kTransferAccept);
        QCOMPARE(sentByServer.last().transfer_accept().resume_offset(), 65536ULL);

        // Send final short chunk (4464 bytes) + TransferComplete -> SHA-256 verified + atomic rename!
        tb::TransferEnvelope ch1;
        ch1.set_protocol_version(1);
        ch1.set_conn_session_id(connId.constData(), 16);
        ch1.set_transfer_id(tid.constData(), 16);
        ch1.mutable_transfer_chunk()->set_transfer_id(tid.constData(), 16);
        ch1.mutable_transfer_chunk()->set_chunk_index(1);
        ch1.mutable_transfer_chunk()->set_offset(65536);
        ch1.mutable_transfer_chunk()->set_data(payload.constData() + 65536, 4464);
        QVERIFY(sendFrame(ch1));

        tb::TransferEnvelope comp;
        comp.set_protocol_version(1);
        comp.set_conn_session_id(connId.constData(), 16);
        comp.set_transfer_id(tid.constData(), 16);
        comp.mutable_transfer_complete()->set_transfer_id(tid.constData(), 16);
        comp.mutable_transfer_complete()->set_final_sha256(expectedSha.constData(), 32);
        comp.mutable_transfer_complete()->set_total_bytes_sent(70000);
        QVERIFY(sendFrame(comp));
        QCOMPARE(sentByServer.last().payload_case(), tb::TransferEnvelope::kTransferVerifyAck);
        QVERIFY(sentByServer.last().transfer_verify_ack().verified());

        // Verify final file exists and matches exact payload
        QFile finalFile(recvDir + QStringLiteral("/sample.bin"));
        QVERIFY(finalFile.open(QIODevice::ReadOnly));
        QCOMPARE(finalFile.readAll(), payload);
        finalFile.close();

        // 5. Overwrite without confirmation rejected
        QCOMPARE(sendFrame(validOffer), false);
        QCOMPARE(sentByServer.last().transfer_reject().reason(), tb::TRANSFER_REJECT_OVERWRITE_REQUIRED);

        // 6. AgentTransferAdapter basic properties
        AgentTransferAdapter adapter(&session, [&](const QString &) { return connId; });
        QVERIFY(adapter.supportsResume());
        QVERIFY(!adapter.isBusy());
    }

    void liveRuntimeWiringAndMultiDeviceIsolation()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        DeviceRegistry reg(tempDir.path() + QStringLiteral("/reg.json"));
        ConnectionManager connMgr(&reg);

        agent::AgentIdentityStore idStore(tempDir.path() + QStringLiteral("/agent"));
        QVERIFY(idStore.ensureOrLoad().isOk());

        agent::AgentTlsServer tlsServer;
        QVERIFY(tlsServer.startListening(QHostAddress::LocalHost, 0, QStringLiteral("test-host"), idStore.baseDirectory()));

        {
            DeviceCenterController controller(&reg, &connMgr);
            // KDE Connect adapter is registered before attachAgentServer
            ITransferAdapter *kdeBefore = controller.transferManager()->transferAdapter(TransportType::KdeConnect);
            QVERIFY(kdeBefore != nullptr);

            controller.attachAgentServer(&idStore, &tlsServer);
            QVERIFY(controller.agentWireDispatcher() != nullptr);
            QVERIFY(controller.agentTransferSession() != nullptr);
            QVERIFY(controller.agentTransferAdapter() != nullptr);

            // AgentTransferAdapter is registered in TransferManager & KDE Connect adapter is preserved
            QCOMPARE(controller.transferManager()->transferAdapter(TransportType::Tailscale),
                     static_cast<ITransferAdapter *>(controller.agentTransferAdapter()));
            QCOMPARE(controller.transferManager()->transferAdapter(TransportType::KdeConnect), kdeBefore);

            // Idempotent re-registration does not duplicate
            controller.transferManager()->registerTransferAdapter(controller.agentTransferAdapter());
            QCOMPARE(controller.transferManager()->transferAdapter(TransportType::Tailscale),
                     static_cast<ITransferAdapter *>(controller.agentTransferAdapter()));

            // Multi-device disconnect isolation: disconnecting an unrelated device does NOT cancel active transfer
            const QString recvDir = tempDir.path() + QStringLiteral("/iso_recv");
            QDir().mkpath(recvDir);
            agent::AgentIdentityStore cliStore(tempDir.path() + QStringLiteral("/cli_iso"));
            QVERIFY(cliStore.ensureOrLoad().isOk());
            const QString srvId = QStringLiteral("11111111-1111-4111-8111-111111111111");
            const QString devA = QStringLiteral("22222222-2222-4222-8222-222222222222");
            const QByteArray pin = tlsServer.certSha256Pin();
            agent::AgentProtocolSession proto(srvId, &idStore, pin);
            QVERIFY(proto.restoreTrustedPeer(devA, cliStore.publicKeySpkiDer(), 0x3f, 0x3f).isOk());

            const QByteArray sNonce(32, '\x11');
            const QByteArray cNonce(32, '\x22');
            const QByteArray ctx = agent::AgentCanonicalCodec::buildConnContext(1, pin, srvId, devA, sNonce, cNonce);
            const QByteArray connHash = agent::AgentCrypto::sha256(ctx);
            QByteArray cliSig, connId, srvSig;
            QVERIFY(cliStore.signSha256Ecdsa(agent::AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash), &cliSig).isOk());
            QVERIFY(proto.verifyClientSessionAuth(devA, sNonce, cNonce, cliSig, &connId, &srvSig).isOk());
            QByteArray digest;
            quint64 granted = 0;
            bool ready = false;
            QVERIFY(proto.handleAuthReadyRequest(2, connId, 1, devA, srvId, 0x01, &digest, &granted, &ready).isOk());
            QVERIFY(ready);

            agent::AgentTransferSession isoSession(&proto, recvDir, [](const QString &, const QByteArray &) { return true; });
            const QByteArray tid = QByteArray::fromHex("a0a1a2a3a4a5a6a7a8a9aaabacadaeaf");
            zethropol::agent::transfer::v1::TransferEnvelope offerEnv;
            offerEnv.set_protocol_version(1);
            offerEnv.set_conn_session_id(connId.constData(), 16);
            offerEnv.set_transfer_id(tid.constData(), 16);
            auto *o = offerEnv.mutable_transfer_offer();
            o->set_transfer_id(tid.constData(), 16);
            o->set_conn_session_id(connId.constData(), 16);
            o->set_direction(zethropol::agent::transfer::v1::TRANSFER_DIRECTION_ANDROID_TO_DESKTOP);
            o->set_file_name("iso.bin");
            o->set_total_bytes(1024);
            o->set_chunk_size(65536);
            const QByteArray sha(32, '\x11');
            o->set_expected_sha256(sha.constData(), 32);
            std::string raw;
            QVERIFY(offerEnv.SerializeToString(&raw));
            QVERIFY(isoSession.handleIncomingFrame(devA, QByteArray(raw.data(), static_cast<int>(raw.size()))));
            QVERIFY(isoSession.hasActiveTransfer());

            // Unrelated device-B disconnects -> device-A transfer MUST remain active
            isoSession.onConnectionLost(QStringLiteral("device-B"));
            QVERIFY(isoSession.hasActiveTransfer());

            // device-A disconnects -> device-A transfer pauses/fails cleanly
            isoSession.onConnectionLost(devA);
            QVERIFY(!isoSession.hasActiveTransfer());
        } // controller destroyed cleanly without dangling pointers

        tlsServer.stop();
    }

    void agentOutboundTransferPeerIdAndIsolation()
    {
        namespace tb = zethropol::agent::transfer::v1;
        using namespace zethropol::devicecenter::agent;

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AgentIdentityStore srvStore(dir.path() + QStringLiteral("/srv"));
        AgentIdentityStore cliStoreA(dir.path() + QStringLiteral("/cliA"));
        AgentIdentityStore cliStoreB(dir.path() + QStringLiteral("/cliB"));
        QVERIFY(srvStore.ensureOrLoad().isOk());
        QVERIFY(cliStoreA.ensureOrLoad().isOk());
        QVERIFY(cliStoreB.ensureOrLoad().isOk());

        const QString srvId = QStringLiteral("11111111-1111-4111-8111-111111111111");
        const QString devA = QStringLiteral("aaaaaaaa-aaaa-4aaa-8aaa-aaaaaaaaaaaa");
        const QString devB = QStringLiteral("bbbbbbbb-bbbb-4bbb-8bbb-bbbbbbbbbbbb");
        const QByteArray pin(32, '\x44');
        AgentProtocolSession proto(srvId, &srvStore, pin);
        QVERIFY(proto.restoreTrustedPeer(devA, cliStoreA.publicKeySpkiDer(), 0x3f, 0x3f).isOk());
        QVERIFY(proto.restoreTrustedPeer(devB, cliStoreB.publicKeySpkiDer(), 0x3f, 0x3f).isOk());

        const QByteArray sNonce(32, '\x11');
        const QByteArray cNonce(32, '\x22');
        const QByteArray ctx = AgentCanonicalCodec::buildConnContext(1, pin, srvId, devA, sNonce, cNonce);
        const QByteArray connHash = AgentCrypto::sha256(ctx);
        QByteArray cliSig, connId, srvSig;
        QVERIFY(cliStoreA.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash), &cliSig).isOk());
        QVERIFY(proto.verifyClientSessionAuth(devA, sNonce, cNonce, cliSig, &connId, &srvSig).isOk());

        const QByteArray sNonceB(32, '\x33'), cNonceB(32, '\x44');
        const QByteArray connHashB = AgentCrypto::sha256(
            AgentCanonicalCodec::buildConnContext(1, pin, srvId, devB, sNonceB, cNonceB));
        QByteArray cliSigB, connIdB, srvSigB;
        QVERIFY(cliStoreB.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHashB), &cliSigB).isOk());
        QVERIFY(proto.verifyClientSessionAuth(devB, sNonceB, cNonceB, cliSigB, &connIdB, &srvSigB).isOk());

        // Create a small local file to send
        const QString srcFile = dir.path() + QStringLiteral("/outbound.bin");
        {
            QFile f(srcFile);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(QByteArray(16384, '\x5A'));
            f.close();
        }

        QString routedPeerId;
        QList<tb::TransferEnvelope> sentEnvelopes;
        AgentTransferSession session(&proto, dir.path() + QStringLiteral("/recv"), [&](const QString &peerId, const QByteArray &bytes) {
            routedPeerId = peerId;
            if (routedPeerId.isEmpty()) {
                return false;
            }
            tb::TransferEnvelope e;
            if (e.ParseFromArray(bytes.constData(), bytes.size())) {
                sentEnvelopes.append(e);
            }
            return true;
        });

        const QByteArray tid = QByteArray::fromHex("0102030405060708090a0b0c0d0e0f10");

        // 1. Empty peerDeviceId MUST be rejected
        QCOMPARE(session.startOutboundTransfer(QString(), tid, connId, srcFile, QStringLiteral("outbound.bin"), false), false);
        QVERIFY(!session.hasActiveTransfer());
        QVERIFY(sentEnvelopes.isEmpty());

        // 2. Unknown / untrusted peerDeviceId MUST be rejected
        QCOMPARE(session.startOutboundTransfer(QStringLiteral("cccccccc-cccc-4ccc-8ccc-cccccccccccc"), tid, connId, srcFile, QStringLiteral("outbound.bin"), false), false);
        QVERIFY(!session.hasActiveTransfer());

        // 3. Valid peerDeviceId MUST set activePeerDeviceId() BEFORE sendFn runs and emit TransferOffer
        QVERIFY(session.startOutboundTransfer(devA, tid, connId, srcFile, QStringLiteral("outbound.bin"), false));
        QCOMPARE(session.activePeerDeviceId(), devA);
        QCOMPARE(routedPeerId, devA);
        QCOMPARE(sentEnvelopes.size(), 1);
        QCOMPARE(sentEnvelopes.first().payload_case(), tb::TransferEnvelope::kTransferOffer);

        // 4. Multi-device isolation: frame from devB MUST be rejected while devA transfer is active
        tb::TransferEnvelope spoofedCancel;
        spoofedCancel.set_protocol_version(1);
        spoofedCancel.set_conn_session_id(connId.constData(), 16);
        spoofedCancel.set_transfer_id(tid.constData(), 16);
        spoofedCancel.mutable_transfer_control()->set_transfer_id(tid.constData(), 16);
        spoofedCancel.mutable_transfer_control()->set_action(tb::TRANSFER_CONTROL_CANCEL);
        std::string rawCancel;
        QVERIFY(spoofedCancel.SerializeToString(&rawCancel));
        QCOMPARE(session.handleIncomingFrame(devB, QByteArray(rawCancel.data(), static_cast<int>(rawCancel.size()))), false);
        QVERIFY(session.hasActiveTransfer());
        QCOMPARE(session.activePeerDeviceId(), devA);

        // Clean up active transfer
        QVERIFY(session.cancelTransfer());
        QVERIFY(!session.hasActiveTransfer());

        // 5. AgentTransferAdapter resolves registry targetDeviceId -> peerDeviceId via PeerDeviceIdProvider
        routedPeerId.clear();
        sentEnvelopes.clear();
        AgentTransferAdapter adapter(
            &session,
            [&](const QString &targetId) {
                return targetId == QStringLiteral("reg_dev_a") ? connId : QByteArray();
            },
            nullptr,
            [&](const QString &targetId) {
                return targetId == QStringLiteral("reg_dev_a") ? devA : QString();
            });
        TransferItem item;
        item.transferId = QStringLiteral("tx_adapter_1");
        item.targetDeviceId = QStringLiteral("reg_dev_a");
        item.localFilePath = srcFile;
        item.fileName = QStringLiteral("outbound.bin");
        bool callbackCalled = false;
        adapter.startSend(item, 5000, [&](const auto &) { callbackCalled = true; });
        QVERIFY(!callbackCalled);
        QVERIFY(session.hasActiveTransfer());
        QCOMPARE(session.activePeerDeviceId(), devA);
        QCOMPARE(routedPeerId, devA);
        QCOMPARE(sentEnvelopes.size(), 1);
        adapter.cancel();
    }

    void stage259ReceiveDirVerificationHistoryAndPermissions()
    {
        namespace tb = zethropol::agent::transfer::v1;
        using namespace zethropol::devicecenter::agent;

        // 1. Default system download dir preserved when distinct from HOME
        QCOMPARE(AgentTransferSession::resolveReceiveBaseDir(
                     QString(), QStringLiteral("/home/testuser/Downloads"), QStringLiteral("/home/testuser")),
                 QStringLiteral("/home/testuser/Downloads"));

        // 2. When system DownloadLocation equals HOME, fallback to ~/Downloads
        QCOMPARE(AgentTransferSession::resolveReceiveBaseDir(
                     QString(), QStringLiteral("/home/testuser"), QStringLiteral("/home/testuser")),
                 QStringLiteral("/home/testuser/Downloads"));

        // 3. Explicit custom user download dir is preserved verbatim
        QCOMPARE(AgentTransferSession::resolveReceiveBaseDir(
                     QStringLiteral("/mnt/data/custom_incoming"),
                     QStringLiteral("/home/testuser"),
                     QStringLiteral("/home/testuser")),
                 QStringLiteral("/mnt/data/custom_incoming"));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AgentIdentityStore srvStore(dir.path() + QStringLiteral("/srv"));
        AgentIdentityStore cliStore(dir.path() + QStringLiteral("/cli"));
        QVERIFY(srvStore.ensureOrLoad().isOk());
        QVERIFY(cliStore.ensureOrLoad().isOk());

        const QString srvId = QStringLiteral("11111111-1111-4111-8111-111111111111");
        const QString cliId = QStringLiteral("22222222-2222-4222-8222-222222222222");
        const QByteArray pin(32, '\x44');

        // 4. Target directory creation failure MUST reject offer and never report success
        {
            const QString blockingFile = dir.path() + QStringLiteral("/not_a_dir");
            QFile bf(blockingFile);
            QVERIFY(bf.open(QIODevice::WriteOnly));
            bf.write("x");
            bf.close();

            AgentProtocolSession proto(srvId, &srvStore, pin);
            QVERIFY(proto.restoreTrustedPeer(cliId, cliStore.publicKeySpkiDer(),
                                             AgentTransferSession::kCapFileTransferBit,
                                             AgentTransferSession::kCapFileTransferBit).isOk());
            const QByteArray sNonce(32, '\x11'), cNonce(32, '\x22');
            const QByteArray connHash = AgentCrypto::sha256(
                AgentCanonicalCodec::buildConnContext(1, pin, srvId, cliId, sNonce, cNonce));
            QByteArray cliSig, connId, srvSig;
            QVERIFY(cliStore.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash), &cliSig).isOk());
            QVERIFY(proto.verifyClientSessionAuth(cliId, sNonce, cNonce, cliSig, &connId, &srvSig).isOk());

            QList<tb::TransferEnvelope> sent;
            AgentTransferSession badDirSession(&proto, blockingFile + QStringLiteral("/sub"), [&](const QString &, const QByteArray &b) {
                tb::TransferEnvelope e;
                if (e.ParseFromArray(b.constData(), b.size())) sent.append(e);
                return true;
            });

            const QByteArray tid = QByteArray::fromHex("11111111111111111111111111111111");
            tb::TransferEnvelope offerEnv;
            offerEnv.set_protocol_version(1);
            offerEnv.set_conn_session_id(connId.constData(), 16);
            offerEnv.set_transfer_id(tid.constData(), 16);
            auto *o = offerEnv.mutable_transfer_offer();
            o->set_transfer_id(tid.constData(), 16);
            o->set_conn_session_id(connId.constData(), 16);
            o->set_direction(tb::TRANSFER_DIRECTION_ANDROID_TO_DESKTOP);
            o->set_file_name("blocked.bin");
            o->set_total_bytes(64);
            o->set_chunk_size(65536);
            o->set_expected_sha256(std::string(32, '\x22'));
            std::string raw;
            QVERIFY(offerEnv.SerializeToString(&raw));
            QCOMPARE(badDirSession.handleIncomingFrame(cliId, QByteArray(raw.data(), static_cast<int>(raw.size()))), false);
            QVERIFY(!badDirSession.hasActiveTransfer());
            QVERIFY(!sent.isEmpty());
            QCOMPARE(sent.last().payload_case(), tb::TransferEnvelope::kTransferReject);
        }

        // 5, 6, 7. Post-rename existence, size & SHA-256 verification + deduplicated history with exact finalPath
        {
            const QString recvDir = dir.path() + QStringLiteral("/verified_recv");
            AgentProtocolSession proto(srvId, &srvStore, pin);
            QVERIFY(proto.restoreTrustedPeer(cliId, cliStore.publicKeySpkiDer(),
                                             AgentTransferSession::kCapFileTransferBit,
                                             AgentTransferSession::kCapFileTransferBit).isOk());
            const QByteArray sNonce(32, '\x31'), cNonce(32, '\x32');
            const QByteArray connHash = AgentCrypto::sha256(
                AgentCanonicalCodec::buildConnContext(1, pin, srvId, cliId, sNonce, cNonce));
            QByteArray cliSig, connId, srvSig;
            QVERIFY(cliStore.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash), &cliSig).isOk());
            QVERIFY(proto.verifyClientSessionAuth(cliId, sNonce, cNonce, cliSig, &connId, &srvSig).isOk());

            QList<tb::TransferEnvelope> sent;
            QString completedPath;
            AgentTransferSession session(&proto, recvDir, [&](const QString &, const QByteArray &b) {
                tb::TransferEnvelope e;
                if (e.ParseFromArray(b.constData(), b.size())) sent.append(e);
                return true;
            });
            QObject::connect(&session, &AgentTransferSession::transferCompleted,
                             [&](const QByteArray &, const QString &p) { completedPath = p; });

            const QByteArray payload("stage-2-5-9-verified-payload-data");
            const QByteArray expectedSha = QCryptographicHash::hash(payload, QCryptographicHash::Sha256);
            const QByteArray tid = QByteArray::fromHex("22222222222222222222222222222222");

            auto sendFrame = [&](const tb::TransferEnvelope &env) {
                std::string raw;
                if (!env.SerializeToString(&raw)) {
                    return false;
                }
                return session.handleIncomingFrame(cliId, QByteArray(raw.data(), static_cast<int>(raw.size())));
            };

            tb::TransferEnvelope offerEnv;
            offerEnv.set_protocol_version(1);
            offerEnv.set_conn_session_id(connId.constData(), 16);
            offerEnv.set_transfer_id(tid.constData(), 16);
            auto *o = offerEnv.mutable_transfer_offer();
            o->set_transfer_id(tid.constData(), 16);
            o->set_conn_session_id(connId.constData(), 16);
            o->set_direction(tb::TRANSFER_DIRECTION_ANDROID_TO_DESKTOP);
            o->set_file_name("report.txt");
            o->set_total_bytes(static_cast<quint64>(payload.size()));
            o->set_chunk_size(65536);
            o->set_expected_sha256(expectedSha.constData(), 32);
            QVERIFY(sendFrame(offerEnv));

            tb::TransferEnvelope chunkEnv;
            chunkEnv.set_protocol_version(1);
            chunkEnv.set_conn_session_id(connId.constData(), 16);
            chunkEnv.set_transfer_id(tid.constData(), 16);
            auto *c = chunkEnv.mutable_transfer_chunk();
            c->set_transfer_id(tid.constData(), 16);
            c->set_chunk_index(0);
            c->set_offset(0);
            c->set_data(payload.constData(), static_cast<size_t>(payload.size()));
            QVERIFY(sendFrame(chunkEnv));

            tb::TransferEnvelope compEnv;
            compEnv.set_protocol_version(1);
            compEnv.set_conn_session_id(connId.constData(), 16);
            compEnv.set_transfer_id(tid.constData(), 16);
            auto *comp = compEnv.mutable_transfer_complete();
            comp->set_transfer_id(tid.constData(), 16);
            comp->set_total_bytes_sent(static_cast<quint64>(payload.size()));
            comp->set_final_sha256(expectedSha.constData(), 32);
            QVERIFY(sendFrame(compEnv));

            const QString expectedFinalPath = QDir(recvDir).filePath(QStringLiteral("report.txt"));
            QCOMPARE(completedPath, expectedFinalPath);
            QVERIFY(QFileInfo::exists(expectedFinalPath));
            QCOMPARE(QFileInfo(expectedFinalPath).size(), payload.size());
            QVERIFY(sent.last().has_transfer_verify_ack());
            QVERIFY(sent.last().transfer_verify_ack().verified());

            const auto info = session.lastCompletedIncomingInfo();
            QVERIFY(info.valid);
            QCOMPARE(info.finalPath, expectedFinalPath);
            QCOMPARE(info.totalBytes, static_cast<quint64>(payload.size()));
            QCOMPARE(info.sha256Hex, QString::fromLatin1(expectedSha.toHex()));

            // Record into ActivityHistoryBridge and verify exact finalPath + deduplication
            ActivityHistoryService histSvc(dir.path() + QStringLiteral("/hist"));
            histSvc.load();
            ActivityHistoryBridge bridge(&histSvc, nullptr, nullptr, nullptr, nullptr, nullptr);
            QVERIFY(bridge.recordIncomingAgentTransferCompleted(
                QString::fromLatin1(tid.toHex()), QStringLiteral("reg_dev_1"),
                info.fileName, info.totalBytes, info.finalPath, true));
            // Duplicate call with same transferId MUST be ignored
            QCOMPARE(bridge.recordIncomingAgentTransferCompleted(
                QString::fromLatin1(tid.toHex()), QStringLiteral("reg_dev_1"),
                info.fileName, info.totalBytes, info.finalPath, true), false);
            QCOMPARE(histSvc.allRecords().size(), 1);
            QVERIFY(histSvc.allRecords().first().summary.contains(expectedFinalPath));
            QVERIFY(histSvc.allRecords().first().summary.contains(QStringLiteral("SHA-256 doğrulandı")));
        }

        // 8, 9, 10, 11, 12. Bidirectional fileTransfer permission enforcement, reload persistence, live toggle, and trust preservation
        {
            const QString regDir = dir.path() + QStringLiteral("/reg_perm");
            DeviceRegistry reg(regDir);
            DeviceRecord rec;
            rec.displayName = QStringLiteral("Galaxy A04s");
            rec.type = DeviceType::Phone;
            rec.platform = DevicePlatform::Android;
            rec.trustState = TrustState::Trusted;
            rec.verifiedFingerprint = QStringLiteral("fp_orig_1234");
            rec.permissions.fileTransfer = false; // Safe default OFF
            IdentityEvidence spkiEv;
            spkiEv.tier = IdentityEvidenceTier::TrustedUnique;
            spkiEv.kind = QStringLiteral("agent_p256_spki");
            spkiEv.value = QString::fromLatin1(cliStore.publicKeySpkiDer().toHex());
            IdentityEvidence idEv;
            idEv.tier = IdentityEvidenceTier::TrustedUnique;
            idEv.kind = QStringLiteral("agent_client_device_id");
            idEv.value = cliId;
            rec.identityEvidences.append(spkiEv);
            rec.identityEvidences.append(idEv);
            QString regDeviceId;
            QVERIFY(reg.addDevice(rec, &regDeviceId).isOk());

            // Restore into AgentProtocolSession via AgentWireDispatcher -> MUST NOT auto-enable fileTransfer (0x3f)
            AgentTlsServer tlsServer;
            QVERIFY(tlsServer.startListening(QHostAddress::LocalHost, 0, QStringLiteral("test"), dir.path() + QStringLiteral("/tls")));
            AgentProtocolSession proto(srvId, &srvStore, tlsServer.certSha256Pin());
            AgentWireDispatcher dispatcher(&tlsServer, &proto, &reg, nullptr);
            QCOMPARE(dispatcher.restorePeersFromRegistry(), 1);
            const auto *peer = proto.peer(cliId);
            QVERIFY(peer != nullptr);
            QCOMPARE(peer->allowedCapabilitiesAndroidToDesktop, 0ULL);
            QCOMPARE(peer->allowedCapabilitiesDesktopToAndroid, 0ULL);

            // Authenticate session
            const QByteArray sNonce(32, '\x51'), cNonce(32, '\x52');
            const QByteArray connHash = AgentCrypto::sha256(
                AgentCanonicalCodec::buildConnContext(1, tlsServer.certSha256Pin(), srvId, cliId, sNonce, cNonce));
            QByteArray cliSig, connId, srvSig;
            QVERIFY(cliStore.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash), &cliSig).isOk());
            QVERIFY(proto.verifyClientSessionAuth(cliId, sNonce, cNonce, cliSig, &connId, &srvSig).isOk());

            // 8. Android -> Linux incoming transfer MUST be rejected when fileTransfer == false
            QList<tb::TransferEnvelope> sent;
            AgentTransferSession session(&proto, dir.path() + QStringLiteral("/perm_recv"), [&](const QString &, const QByteArray &b) {
                tb::TransferEnvelope e;
                if (e.ParseFromArray(b.constData(), b.size())) sent.append(e);
                return true;
            });
            const QByteArray tid = QByteArray::fromHex("33333333333333333333333333333333");
            tb::TransferEnvelope offerEnv;
            offerEnv.set_protocol_version(1);
            offerEnv.set_conn_session_id(connId.constData(), 16);
            offerEnv.set_transfer_id(tid.constData(), 16);
            auto *o = offerEnv.mutable_transfer_offer();
            o->set_transfer_id(tid.constData(), 16);
            o->set_conn_session_id(connId.constData(), 16);
            o->set_direction(tb::TRANSFER_DIRECTION_ANDROID_TO_DESKTOP);
            o->set_file_name("denied.bin");
            o->set_total_bytes(16);
            o->set_chunk_size(65536);
            o->set_expected_sha256(std::string(32, '\x01'));
            std::string raw;
            QVERIFY(offerEnv.SerializeToString(&raw));
            QCOMPARE(session.handleIncomingFrame(cliId, QByteArray(raw.data(), static_cast<int>(raw.size()))), false);
            QVERIFY(!sent.isEmpty());
            QCOMPARE(sent.last().transfer_reject().reason(), tb::TRANSFER_REJECT_PERMISSION_DENIED);

            // 9. Receiver-decides protocol (Stage 2.5.10.4): Linux receiver fileTransfer=false does NOT pre-block
            // Linux -> Android outbound TransferOffer (Android receiver decides); offer is sent cleanly.
            const QString srcFile = dir.path() + QStringLiteral("/out_perm.bin");
            {
                QFile f(srcFile);
                QVERIFY(f.open(QIODevice::WriteOnly));
                f.write("0123456789abcdef");
                f.close();
            }
            QVERIFY(session.startOutboundTransfer(cliId, tid, connId, srcFile, QStringLiteral("out_perm.bin"), false));
            QVERIFY(session.cancelTransfer());

            // 11 & 12. Live permission toggle via DeviceCenterController updates active protocol policy & preserves trust metadata
            ConnectionManager cm(&reg);
            DeviceCenterController ctrl(&reg, &cm);
            ctrl.attachAgentServer(&srvStore, &tlsServer);
            QVERIFY(ctrl.grantPermission(regDeviceId, QStringLiteral("file_transfer")));
            const auto afterGrant = reg.findByDeviceId(regDeviceId);
            QVERIFY(afterGrant.has_value());
            QCOMPARE(afterGrant->trustState, TrustState::Trusted);
            QCOMPARE(afterGrant->verifiedFingerprint, QStringLiteral("fp_orig_1234"));
            QVERIFY(afterGrant->permissions.fileTransfer);

            // Reloading registry into a fresh AgentProtocolSession preserves fileTransfer == true
            AgentProtocolSession protoReloaded(srvId, &srvStore, tlsServer.certSha256Pin());
            AgentWireDispatcher dispReloaded(&tlsServer, &protoReloaded, &reg, nullptr);
            QCOMPARE(dispReloaded.restorePeersFromRegistry(), 1);
            const auto *reloadedPeer = protoReloaded.peer(cliId);
            QVERIFY(reloadedPeer != nullptr);
            QCOMPARE(reloadedPeer->allowedCapabilitiesAndroidToDesktop, AgentTransferSession::kCapFileTransferBit);
            QCOMPARE(reloadedPeer->allowedCapabilitiesDesktopToAndroid, AgentTransferSession::kCapFileTransferBit);

            // Revoking permission restores 0ULL and preserves trust metadata
            QVERIFY(ctrl.revokePermission(regDeviceId, QStringLiteral("file_transfer")));
            const auto afterRevoke = reg.findByDeviceId(regDeviceId);
            QVERIFY(afterRevoke.has_value());
            QCOMPARE(afterRevoke->trustState, TrustState::Trusted);
            QCOMPARE(afterRevoke->verifiedFingerprint, QStringLiteral("fp_orig_1234"));
            QVERIFY(!afterRevoke->permissions.fileTransfer);

            tlsServer.stop();
        }
    }

    void stage2510ResilienceLargeFilesAndFaults()
    {
        namespace tb = zethropol::agent::transfer::v1;
        using namespace zethropol::devicecenter::agent;

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AgentIdentityStore srvStore(dir.path() + QStringLiteral("/srv"));
        AgentIdentityStore cliStore(dir.path() + QStringLiteral("/cli"));
        QVERIFY(srvStore.ensureOrLoad().isOk());
        QVERIFY(cliStore.ensureOrLoad().isOk());

        const QString srvId = QStringLiteral("11111111-1111-4111-8111-111111111111");
        const QString cliId = QStringLiteral("22222222-2222-4222-8222-222222222222");
        const QByteArray pin(32, '\x44');

        AgentProtocolSession proto(srvId, &srvStore, pin);
        QVERIFY(proto.restoreTrustedPeer(cliId, cliStore.publicKeySpkiDer(),
                                         AgentTransferSession::kCapFileTransferBit,
                                         AgentTransferSession::kCapFileTransferBit).isOk());

        auto authenticateFreshSession = [&](char nonceSeed) -> QByteArray {
            const QByteArray sNonce(32, nonceSeed);
            const QByteArray cNonce(32, static_cast<char>(nonceSeed + 1));
            const QByteArray connHash = AgentCrypto::sha256(
                AgentCanonicalCodec::buildConnContext(1, pin, srvId, cliId, sNonce, cNonce));
            QByteArray cliSig, connId, srvSig;
            if (!cliStore.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash), &cliSig).isOk()) {
                return {};
            }
            if (!proto.verifyClientSessionAuth(cliId, sNonce, cNonce, cliSig, &connId, &srvSig).isOk()) {
                return {};
            }
            return connId;
        };

        const QByteArray connId1 = authenticateFreshSession('\x10');
        QCOMPARE(connId1.size(), 16);

        const QString recvDir = dir.path() + QStringLiteral("/large_recv");
        QList<tb::TransferEnvelope> sent;
        AgentTransferSession session(&proto, recvDir, [&](const QString &, const QByteArray &b) {
            tb::TransferEnvelope e;
            if (e.ParseFromArray(b.constData(), b.size())) sent.append(e);
            return true;
        });

        auto sendFrame = [&](const tb::TransferEnvelope &env) {
            std::string raw;
            if (!env.SerializeToString(&raw)) return false;
            return session.handleIncomingFrame(cliId, QByteArray(raw.data(), static_cast<int>(raw.size())));
        };

        // 1. Streaming large file transfers: 512 KiB, 4 MiB, and 100 MiB (64 KiB chunks, never holding 100 MiB in RAM)
        const QList<QPair<QString, quint64>> sizes = {
            {QStringLiteral("f_512k.bin"), 512ULL * 1024ULL},
            {QStringLiteral("f_4m.bin"), 4ULL * 1024ULL * 1024ULL},
            {QStringLiteral("f_100m.bin"), 100ULL * 1024ULL * 1024ULL}
        };
        const QByteArray pattern64k(65536, '\x5C');
        for (int idx = 0; idx < sizes.size(); ++idx) {
            const QString fileName = sizes[idx].first;
            const quint64 totalBytes = sizes[idx].second;
            const quint64 numChunks = totalBytes / 65536ULL;

            QCryptographicHash expectedHash(QCryptographicHash::Sha256);
            for (quint64 i = 0; i < numChunks; ++i) {
                expectedHash.addData(pattern64k);
            }
            const QByteArray expectedSha = expectedHash.result();
            QByteArray tid(16, static_cast<char>(0x60 + idx));

            tb::TransferEnvelope offerEnv;
            offerEnv.set_protocol_version(1);
            offerEnv.set_conn_session_id(connId1.constData(), 16);
            offerEnv.set_transfer_id(tid.constData(), 16);
            auto *o = offerEnv.mutable_transfer_offer();
            o->set_transfer_id(tid.constData(), 16);
            o->set_conn_session_id(connId1.constData(), 16);
            o->set_direction(tb::TRANSFER_DIRECTION_ANDROID_TO_DESKTOP);
            o->set_file_name(fileName.toStdString());
            o->set_total_bytes(totalBytes);
            o->set_chunk_size(65536);
            o->set_expected_sha256(expectedSha.constData(), 32);
            QVERIFY(sendFrame(offerEnv));

            for (quint64 i = 0; i < numChunks; ++i) {
                tb::TransferEnvelope chEnv;
                chEnv.set_protocol_version(1);
                chEnv.set_conn_session_id(connId1.constData(), 16);
                chEnv.set_transfer_id(tid.constData(), 16);
                auto *c = chEnv.mutable_transfer_chunk();
                c->set_transfer_id(tid.constData(), 16);
                c->set_chunk_index(i);
                c->set_offset(i * 65536ULL);
                c->set_data(pattern64k.constData(), 65536);
                QVERIFY(sendFrame(chEnv));
            }

            tb::TransferEnvelope compEnv;
            compEnv.set_protocol_version(1);
            compEnv.set_conn_session_id(connId1.constData(), 16);
            compEnv.set_transfer_id(tid.constData(), 16);
            auto *comp = compEnv.mutable_transfer_complete();
            comp->set_transfer_id(tid.constData(), 16);
            comp->set_total_bytes_sent(totalBytes);
            comp->set_final_sha256(expectedSha.constData(), 32);
            QVERIFY(sendFrame(compEnv));

            const QString finalPath = QDir(recvDir).filePath(fileName);
            QVERIFY(QFileInfo::exists(finalPath));
            QCOMPARE(static_cast<quint64>(QFileInfo(finalPath).size()), totalBytes);
            QVERIFY(sent.last().has_transfer_verify_ack());
            QVERIFY(sent.last().transfer_verify_ack().verified());
            // Remove 100 MiB test artifact immediately to keep /tmp lean
            QFile::remove(finalPath);
        }

        // 2. Pause stops incoming writes; resume continues; disconnect + fresh conn_session_id resumes cleanly
        {
            const QByteArray fullData(131072, '\x3E'); // 128 KiB = 2 chunks
            const QByteArray expectedSha = QCryptographicHash::hash(fullData, QCryptographicHash::Sha256);
            const QByteArray tid = QByteArray::fromHex("99999999999999999999999999999999");

            tb::TransferEnvelope offer1;
            offer1.set_protocol_version(1);
            offer1.set_conn_session_id(connId1.constData(), 16);
            offer1.set_transfer_id(tid.constData(), 16);
            auto *o1 = offer1.mutable_transfer_offer();
            o1->set_transfer_id(tid.constData(), 16);
            o1->set_conn_session_id(connId1.constData(), 16);
            o1->set_direction(tb::TRANSFER_DIRECTION_ANDROID_TO_DESKTOP);
            o1->set_file_name("resumed.bin");
            o1->set_total_bytes(131072);
            o1->set_chunk_size(65536);
            o1->set_expected_sha256(expectedSha.constData(), 32);
            QVERIFY(sendFrame(offer1));

            // Send chunk 0 (64 KiB)
            tb::TransferEnvelope ch0;
            ch0.set_protocol_version(1);
            ch0.set_conn_session_id(connId1.constData(), 16);
            ch0.set_transfer_id(tid.constData(), 16);
            auto *c0 = ch0.mutable_transfer_chunk();
            c0->set_transfer_id(tid.constData(), 16);
            c0->set_chunk_index(0);
            c0->set_offset(0);
            c0->set_data(fullData.constData(), 65536);
            QVERIFY(sendFrame(ch0));

            // Duplicate chunk 0 with identical bytes -> idempotent ACK, transferredBytes stays 65536
            QVERIFY(sendFrame(ch0));
            QCOMPARE(session.transferredBytes(), 65536ULL);

            // Pause transfer -> chunk 1 MUST be rejected while paused
            QVERIFY(session.pauseTransfer());
            tb::TransferEnvelope ch1;
            ch1.set_protocol_version(1);
            ch1.set_conn_session_id(connId1.constData(), 16);
            ch1.set_transfer_id(tid.constData(), 16);
            auto *c1 = ch1.mutable_transfer_chunk();
            c1->set_transfer_id(tid.constData(), 16);
            c1->set_chunk_index(1);
            c1->set_offset(65536);
            c1->set_data(fullData.constData() + 65536, 65536);
            QCOMPARE(sendFrame(ch1), false);
            QCOMPARE(session.transferredBytes(), 65536ULL);

            // Simulate Wi-Fi drop -> preserves .part and .part.meta on disk
            session.onConnectionLost(cliId);
            QVERIFY(!session.hasActiveTransfer());

            // Reconnect with a brand-new conn_session_id -> re-offer resumes at offset 65536
            const QByteArray connId2 = authenticateFreshSession('\x30');
            QCOMPARE(connId2.size(), 16);
            QVERIFY(connId2 != connId1);

            tb::TransferEnvelope offer2 = offer1;
            offer2.set_conn_session_id(connId2.constData(), 16);
            offer2.mutable_transfer_offer()->set_conn_session_id(connId2.constData(), 16);
            QVERIFY(sendFrame(offer2));
            QVERIFY(sent.last().has_transfer_accept());
            QCOMPARE(sent.last().transfer_accept().resume_offset(), 65536ULL);

            // Send chunk 1 + complete on new conn_session_id
            ch1.set_conn_session_id(connId2.constData(), 16);
            QVERIFY(sendFrame(ch1));

            tb::TransferEnvelope comp;
            comp.set_protocol_version(1);
            comp.set_conn_session_id(connId2.constData(), 16);
            comp.set_transfer_id(tid.constData(), 16);
            auto *cp = comp.mutable_transfer_complete();
            cp->set_transfer_id(tid.constData(), 16);
            cp->set_total_bytes_sent(131072);
            cp->set_final_sha256(expectedSha.constData(), 32);
            QVERIFY(sendFrame(comp));

            const QString resumedPath = QDir(recvDir).filePath(QStringLiteral("resumed.bin"));
            QVERIFY(QFileInfo::exists(resumedPath));
            QCOMPARE(QFileInfo(resumedPath).size(), 131072);

            // Overwrite without approval MUST be rejected; with overwrite_requested=true MUST succeed
            const QByteArray tidOver = QByteArray::fromHex("88888888888888888888888888888888");
            tb::TransferEnvelope overDeny = offer2;
            overDeny.set_transfer_id(tidOver.constData(), 16);
            overDeny.mutable_transfer_offer()->set_transfer_id(tidOver.constData(), 16);
            overDeny.mutable_transfer_offer()->set_overwrite_requested(false);
            QCOMPARE(sendFrame(overDeny), false);
            QCOMPARE(sent.last().transfer_reject().reason(), tb::TRANSFER_REJECT_OVERWRITE_REQUIRED);

            overDeny.mutable_transfer_offer()->set_overwrite_requested(true);
            QVERIFY(sendFrame(overDeny));
            QVERIFY(session.cancelTransfer());
            QVERIFY(!session.hasActiveTransfer());
        }
    }

    void stage25102EarlyRejectPeerRoutingAndOverwrite()
    {
        namespace tb = zethropol::agent::transfer::v1;
        using namespace zethropol::devicecenter::agent;

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AgentIdentityStore srvStore(dir.path() + QStringLiteral("/srv"));
        AgentIdentityStore cliStoreA(dir.path() + QStringLiteral("/cliA"));
        AgentIdentityStore cliStoreB(dir.path() + QStringLiteral("/cliB"));
        QVERIFY(srvStore.ensureOrLoad().isOk());
        QVERIFY(cliStoreA.ensureOrLoad().isOk());
        QVERIFY(cliStoreB.ensureOrLoad().isOk());

        const QString srvId = QStringLiteral("11111111-1111-4111-8111-111111111111");
        const QString devA = QStringLiteral("aaaaaaaa-aaaa-4aaa-8aaa-aaaaaaaaaaaa");
        const QString devB = QStringLiteral("bbbbbbbb-bbbb-4bbb-8bbb-bbbbbbbbbbbb");
        const QByteArray pin(32, '\x44');

        AgentProtocolSession proto(srvId, &srvStore, pin);
        QVERIFY(proto.restoreTrustedPeer(devA, cliStoreA.publicKeySpkiDer(), 0ULL, 0ULL).isOk());
        QVERIFY(proto.restoreTrustedPeer(devB, cliStoreB.publicKeySpkiDer(),
                                         AgentTransferSession::kCapFileTransferBit,
                                         AgentTransferSession::kCapFileTransferBit).isOk());

        const QByteArray sNonce(32, '\x11'), cNonce(32, '\x22');
        const QByteArray connHash = AgentCrypto::sha256(
            AgentCanonicalCodec::buildConnContext(1, pin, srvId, devA, sNonce, cNonce));
        QByteArray cliSig, connId, srvSig;
        QVERIFY(cliStoreA.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash), &cliSig).isOk());
        QVERIFY(proto.verifyClientSessionAuth(devA, sNonce, cNonce, cliSig, &connId, &srvSig).isOk());

        const QByteArray sNonceB(32, '\x33'), cNonceB(32, '\x44');
        const QByteArray connHashB = AgentCrypto::sha256(
            AgentCanonicalCodec::buildConnContext(1, pin, srvId, devB, sNonceB, cNonceB));
        QByteArray cliSigB, connIdB, srvSigB;
        QVERIFY(cliStoreB.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHashB), &cliSigB).isOk());
        QVERIFY(proto.verifyClientSessionAuth(devB, sNonceB, cNonceB, cliSigB, &connIdB, &srvSigB).isOk());

        const QString recvDir = dir.path() + QStringLiteral("/recv_25102");
        QDir().mkpath(recvDir);
        const QString existingFile = QDir(recvDir).filePath(QStringLiteral("dup.bin"));
        {
            QFile f(existingFile);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("old-content");
            f.close();
        }

        QList<QPair<QString, tb::TransferEnvelope>> sent;
        AgentTransferSession session(&proto, recvDir, [&](const QString &peerId, const QByteArray &bytes) {
            if (peerId.isEmpty()) return false;
            tb::TransferEnvelope e;
            if (e.ParseFromArray(bytes.constData(), bytes.size())) {
                sent.append({peerId, e});
            }
            return true;
        });

        const QByteArray newPayload("new-overwritten-content");
        const QByteArray newSha = QCryptographicHash::hash(newPayload, QCryptographicHash::Sha256);
        const QByteArray tid1 = QByteArray::fromHex("a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1");

        auto buildOfferFor = [&](const QByteArray &cid, const QByteArray &tid, bool overwrite) {
            tb::TransferEnvelope env;
            env.set_protocol_version(1);
            env.set_conn_session_id(cid.constData(), 16);
            env.set_transfer_id(tid.constData(), 16);
            auto *o = env.mutable_transfer_offer();
            o->set_transfer_id(tid.constData(), 16);
            o->set_conn_session_id(cid.constData(), 16);
            o->set_direction(tb::TRANSFER_DIRECTION_ANDROID_TO_DESKTOP);
            o->set_file_name("dup.bin");
            o->set_total_bytes(static_cast<quint64>(newPayload.size()));
            o->set_chunk_size(65536);
            o->set_expected_sha256(newSha.constData(), 32);
            o->set_overwrite_requested(overwrite);
            std::string raw;
            Q_UNUSED(env.SerializeToString(&raw));
            return QByteArray(raw.data(), static_cast<int>(raw.size()));
        };
        auto buildOffer = [&](const QByteArray &tid, bool overwrite) {
            return buildOfferFor(connId, tid, overwrite);
        };

        // 1. Early PERMISSION_DENIED when m_peerDeviceId is STILL empty MUST be routed to devA
        QVERIFY(session.activePeerDeviceId().isEmpty());
        QCOMPARE(session.handleIncomingFrame(devA, buildOffer(tid1, false)), false);
        QCOMPARE(sent.size(), 1);
        QCOMPARE(sent.last().first, devA);
        QCOMPARE(sent.last().second.transfer_reject().reason(), tb::TRANSFER_REJECT_PERMISSION_DENIED);

        // 2. Grant permission, send overwrite=false -> Early OVERWRITE_REQUIRED MUST be routed to devA
        proto.setPeerCapabilityPolicy(devA, AgentTransferSession::kCapFileTransferBit, AgentTransferSession::kCapFileTransferBit);
        QVERIFY(session.activePeerDeviceId().isEmpty());
        QCOMPARE(session.handleIncomingFrame(devA, buildOffer(tid1, false)), false);
        QCOMPARE(sent.size(), 2);
        QCOMPARE(sent.last().first, devA);
        QCOMPARE(sent.last().second.transfer_reject().reason(), tb::TRANSFER_REJECT_OVERWRITE_REQUIRED);

        // 3. Retry with overwrite=true and new transferId -> accepted + devB isolated concurrent reject routed to devB
        const QByteArray tid2 = QByteArray::fromHex("a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2");
        QVERIFY(session.handleIncomingFrame(devA, buildOffer(tid2, true)));
        QCOMPARE(session.activePeerDeviceId(), devA);

        const QByteArray tidB = QByteArray::fromHex("b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1");
        QCOMPARE(session.handleIncomingFrame(devB, buildOfferFor(connIdB, tidB, true)), false);
        QCOMPARE(sent.last().first, devB);
        QCOMPARE(sent.last().second.transfer_reject().reason(), tb::TRANSFER_REJECT_CONCURRENT_LIMIT_REACHED);
        QCOMPARE(session.activePeerDeviceId(), devA); // devA transfer untouched

        // 4. Complete overwrite transfer and verify final file content replaced
        tb::TransferEnvelope chEnv;
        chEnv.set_protocol_version(1);
        chEnv.set_conn_session_id(connId.constData(), 16);
        chEnv.set_transfer_id(tid2.constData(), 16);
        auto *ch = chEnv.mutable_transfer_chunk();
        ch->set_transfer_id(tid2.constData(), 16);
        ch->set_chunk_index(0);
        ch->set_offset(0);
        ch->set_data(newPayload.constData(), static_cast<size_t>(newPayload.size()));
        std::string rawCh;
        QVERIFY(chEnv.SerializeToString(&rawCh));
        QVERIFY(session.handleIncomingFrame(devA, QByteArray(rawCh.data(), static_cast<int>(rawCh.size()))));

        tb::TransferEnvelope compEnv;
        compEnv.set_protocol_version(1);
        compEnv.set_conn_session_id(connId.constData(), 16);
        compEnv.set_transfer_id(tid2.constData(), 16);
        auto *comp = compEnv.mutable_transfer_complete();
        comp->set_transfer_id(tid2.constData(), 16);
        comp->set_total_bytes_sent(static_cast<quint64>(newPayload.size()));
        comp->set_final_sha256(newSha.constData(), 32);
        std::string rawComp;
        QVERIFY(compEnv.SerializeToString(&rawComp));
        QVERIFY(session.handleIncomingFrame(devA, QByteArray(rawComp.data(), static_cast<int>(rawComp.size()))));

        QVERIFY(sent.last().second.has_transfer_verify_ack());
        QVERIFY(sent.last().second.transfer_verify_ack().verified());
        QFile verifyF(existingFile);
        QVERIFY(verifyF.open(QIODevice::ReadOnly));
        QCOMPARE(verifyF.readAll(), newPayload);
    }

    void stage25104ReceiverDecidesPermissionProtocol()
    {
        namespace tb = zethropol::agent::transfer::v1;
        using namespace zethropol::devicecenter::agent;

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AgentIdentityStore srvStore(dir.path() + QStringLiteral("/srv"));
        AgentIdentityStore cliStoreA(dir.path() + QStringLiteral("/cliA"));
        AgentIdentityStore cliStoreB(dir.path() + QStringLiteral("/cliB"));
        QVERIFY(srvStore.ensureOrLoad().isOk());
        QVERIFY(cliStoreA.ensureOrLoad().isOk());
        QVERIFY(cliStoreB.ensureOrLoad().isOk());

        const QString srvId = QStringLiteral("11111111-1111-4111-8111-111111111111");
        const QString devA = QStringLiteral("aaaaaaaa-aaaa-4aaa-8aaa-aaaaaaaaaaaa");
        const QString devB = QStringLiteral("bbbbbbbb-bbbb-4bbb-8bbb-bbbbbbbbbbbb");
        const QByteArray pin(32, '\x44');

        AgentProtocolSession proto(srvId, &srvStore, pin);
        // Linux receiver permission is OFF (0ULL) for devA!
        QVERIFY(proto.restoreTrustedPeer(devA, cliStoreA.publicKeySpkiDer(), 0ULL, 0ULL).isOk());
        QVERIFY(proto.restoreTrustedPeer(devB, cliStoreB.publicKeySpkiDer(),
                                         AgentTransferSession::kCapFileTransferBit,
                                         AgentTransferSession::kCapFileTransferBit).isOk());

        const QByteArray sNonce(32, '\x11'), cNonce(32, '\x22');
        const QByteArray connHash = AgentCrypto::sha256(
            AgentCanonicalCodec::buildConnContext(1, pin, srvId, devA, sNonce, cNonce));
        QByteArray cliSig, connId, srvSig;
        QVERIFY(cliStoreA.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash), &cliSig).isOk());
        QVERIFY(proto.verifyClientSessionAuth(devA, sNonce, cNonce, cliSig, &connId, &srvSig).isOk());

        const QByteArray sNonceB(32, '\x33'), cNonceB(32, '\x44');
        const QByteArray connHashB = AgentCrypto::sha256(
            AgentCanonicalCodec::buildConnContext(1, pin, srvId, devB, sNonceB, cNonceB));
        QByteArray cliSigB, connIdB, srvSigB;
        QVERIFY(cliStoreB.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHashB), &cliSigB).isOk());
        QVERIFY(proto.verifyClientSessionAuth(devB, sNonceB, cNonceB, cliSigB, &connIdB, &srvSigB).isOk());

        const QString srcFile = dir.path() + QStringLiteral("/linux_to_android.bin");
        const QByteArray srcPayload("receiver-decides-outbound-data");
        {
            QFile f(srcFile);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(srcPayload);
            f.close();
        }

        QList<QPair<QString, tb::TransferEnvelope>> sent;
        QString lastFailReason;
        AgentTransferSession session(&proto, dir.path() + QStringLiteral("/recv_25104"), [&](const QString &peerId, const QByteArray &bytes) {
            tb::TransferEnvelope e;
            if (e.ParseFromArray(bytes.constData(), bytes.size())) {
                sent.append({peerId, e});
            }
            return true;
        });
        QObject::connect(&session, &AgentTransferSession::transferFailed,
                         [&](const QByteArray &, const QString &reason) { lastFailReason = reason; });

        // 1. Linux receiver permission is OFF, yet Linux -> Android outbound TransferOffer is sent
        //    and Android's TransferReject(PERMISSION_DENIED) is accepted by Linux (NOT dropped by ANDROID_TO_DESKTOP gate!)
        const QByteArray tid1 = QByteArray::fromHex("10101010101010101010101010101010");
        QVERIFY(session.startOutboundTransfer(devA, tid1, connId, srcFile, QStringLiteral("linux_to_android.bin"), false));
        QVERIFY(session.hasActiveTransfer());

        tb::TransferEnvelope rejEnv;
        rejEnv.set_protocol_version(1);
        rejEnv.set_conn_session_id(connId.constData(), 16);
        rejEnv.set_transfer_id(tid1.constData(), 16);
        auto *rej = rejEnv.mutable_transfer_reject();
        rej->set_transfer_id(tid1.constData(), 16);
        rej->set_reason(tb::TRANSFER_REJECT_PERMISSION_DENIED);
        rej->set_detail_code("capability_denied");
        std::string rawRej;
        QVERIFY(rejEnv.SerializeToString(&rawRej));
        QVERIFY(session.handleIncomingFrame(devA, QByteArray(rawRej.data(), static_cast<int>(rawRej.size()))));
        QVERIFY(!session.hasActiveTransfer());
        QCOMPARE(lastFailReason, QStringLiteral("Android cihazında dosya aktarımı izni kapalı olduğu için aktarım reddedildi."));

        // 2. Late TransferAccept after reject MUST NOT reactivate terminal transfer
        tb::TransferEnvelope lateAcc;
        lateAcc.set_protocol_version(1);
        lateAcc.set_conn_session_id(connId.constData(), 16);
        lateAcc.set_transfer_id(tid1.constData(), 16);
        auto *la = lateAcc.mutable_transfer_accept();
        la->set_transfer_id(tid1.constData(), 16);
        la->set_accepted(true);
        la->set_resume_offset(0);
        la->set_initial_window_credits(4);
        std::string rawLate;
        QVERIFY(lateAcc.SerializeToString(&rawLate));
        QCOMPARE(session.handleIncomingFrame(devA, QByteArray(rawLate.data(), static_cast<int>(rawLate.size()))), false);
        QVERIFY(!session.hasActiveTransfer());

        // 3. Linux OFFERING timeout (when no Accept/Reject arrives) MUST terminate with OFFER_TIMEOUT (no infinite hang)
        session.setAckTimeoutMs(40);
        lastFailReason.clear();
        const QByteArray tidTimeout = QByteArray::fromHex("20202020202020202020202020202020");
        QVERIFY(session.startOutboundTransfer(devA, tidTimeout, connId, srcFile, QStringLiteral("linux_to_android.bin"), false));
        QTRY_VERIFY_WITH_TIMEOUT(!session.hasActiveTransfer(), 1000);
        QCOMPARE(lastFailReason, QStringLiteral("OFFER_TIMEOUT"));

        // 4. Duplicate TransferAccept MUST be rejected after first Accept transitions out of OFFERING
        session.setAckTimeoutMs(5000);
        const QByteArray tidDup = QByteArray::fromHex("30303030303030303030303030303030");
        QVERIFY(session.startOutboundTransfer(devA, tidDup, connId, srcFile, QStringLiteral("linux_to_android.bin"), false));
        tb::TransferEnvelope acc1;
        acc1.set_protocol_version(1);
        acc1.set_conn_session_id(connId.constData(), 16);
        acc1.set_transfer_id(tidDup.constData(), 16);
        auto *a1 = acc1.mutable_transfer_accept();
        a1->set_transfer_id(tidDup.constData(), 16);
        a1->set_accepted(true);
        a1->set_resume_offset(0);
        a1->set_initial_window_credits(4);
        std::string rawAcc1;
        QVERIFY(acc1.SerializeToString(&rawAcc1));
        QVERIFY(session.handleIncomingFrame(devA, QByteArray(rawAcc1.data(), static_cast<int>(rawAcc1.size()))));
        // Second duplicate Accept MUST be rejected
        QCOMPARE(session.handleIncomingFrame(devA, QByteArray(rawAcc1.data(), static_cast<int>(rawAcc1.size()))), false);
        // Revoking Linux receiver permission MUST NOT cancel an active OUTBOUND (Linux -> Android) transfer!
        QCOMPARE(session.rejectActiveIncomingPermissionDenied(devA), false);
        QVERIFY(session.hasActiveTransfer());
        QVERIFY(session.cancelTransfer());

        // 5. Active INBOUND (Android -> Linux) transfer: revoking Linux permission sends TRANSFER_REJECT_PERMISSION_DENIED,
        //    deletes .part/.part.meta, and stops accepting chunks (without affecting devB)
        proto.setPeerCapabilityPolicy(devA, AgentTransferSession::kCapFileTransferBit, AgentTransferSession::kCapFileTransferBit);
        const QByteArray tidIn = QByteArray::fromHex("40404040404040404040404040404040");
        tb::TransferEnvelope inOffer;
        inOffer.set_protocol_version(1);
        inOffer.set_conn_session_id(connId.constData(), 16);
        inOffer.set_transfer_id(tidIn.constData(), 16);
        auto *io = inOffer.mutable_transfer_offer();
        io->set_transfer_id(tidIn.constData(), 16);
        io->set_conn_session_id(connId.constData(), 16);
        io->set_direction(tb::TRANSFER_DIRECTION_ANDROID_TO_DESKTOP);
        io->set_file_name("revoked_mid.bin");
        io->set_total_bytes(64);
        io->set_chunk_size(65536);
        io->set_expected_sha256(std::string(32, '\x55'));
        std::string rawInOffer;
        QVERIFY(inOffer.SerializeToString(&rawInOffer));
        QVERIFY(session.handleIncomingFrame(devA, QByteArray(rawInOffer.data(), static_cast<int>(rawInOffer.size()))));
        QVERIFY(session.hasActiveTransfer());

        // Revoking for devB MUST NOT affect devA
        QCOMPARE(session.rejectActiveIncomingPermissionDenied(devB), false);
        QVERIFY(session.hasActiveTransfer());

        // Revoking for devA MUST stop inbound transfer, emit PERMISSION_DENIED to devA, and clean .part
        proto.setPeerCapabilityPolicy(devA, 0ULL, 0ULL);
        QVERIFY(session.rejectActiveIncomingPermissionDenied(devA));
        QVERIFY(!session.hasActiveTransfer());
        QCOMPARE(sent.last().first, devA);
        QCOMPARE(sent.last().second.transfer_reject().reason(), tb::TRANSFER_REJECT_PERMISSION_DENIED);
        QVERIFY(!QFileInfo::exists(QDir(dir.path() + QStringLiteral("/recv_25104")).filePath(QStringLiteral("revoked_mid.bin"))));
    }

    void stage25105LiveSecurityCenterPermissionSync()
    {
        namespace tb = zethropol::agent::transfer::v1;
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

        DeviceRegistry reg(dir.path() + QStringLiteral("/reg_25105"));
        auto addTrustedAgent = [&](const QString &name, const QString &clientId, const QByteArray &spki, bool fileTransferOn) -> QString {
            DeviceRecord rec;
            rec.displayName = name;
            rec.type = DeviceType::Phone;
            rec.platform = DevicePlatform::Android;
            rec.preferredTransport = TransportType::Tailscale;
            rec.trustState = TrustState::Trusted;
            rec.verifiedFingerprint = QStringLiteral("fp_") + clientId.left(8);
            rec.permissions.fileTransfer = fileTransferOn;
            IdentityEvidence spkiEv;
            spkiEv.tier = IdentityEvidenceTier::TrustedUnique;
            spkiEv.kind = QStringLiteral("agent_p256_spki");
            spkiEv.value = QString::fromLatin1(spki.toHex());
            IdentityEvidence idEv;
            idEv.tier = IdentityEvidenceTier::TrustedUnique;
            idEv.kind = QStringLiteral("agent_client_device_id");
            idEv.value = clientId;
            rec.identityEvidences.append(spkiEv);
            rec.identityEvidences.append(idEv);
            QString regId;
            if (!reg.addDevice(rec, &regId).isOk()) {
                return {};
            }
            return regId;
        };

        const QString regIdA = addTrustedAgent(QStringLiteral("Galaxy A04s"), devA, cliStoreA.publicKeySpkiDer(), false);
        const QString regIdB = addTrustedAgent(QStringLiteral("Second Phone"), devB, cliStoreB.publicKeySpkiDer(), true);
        QVERIFY(!regIdA.isEmpty());
        QVERIFY(!regIdB.isEmpty());

        AgentTlsServer tlsServer;
        QVERIFY(tlsServer.startListening(QHostAddress::LocalHost, 0, QStringLiteral("zethropol"), dir.path() + QStringLiteral("/tls")));

        ConnectionManager cm(&reg);
        DeviceCenterController ctrl(&reg, &cm);
        ctrl.attachAgentServer(&srvStore, &tlsServer);

        auto *proto = ctrl.agentProtocolSession();
        auto *transferSession = ctrl.agentTransferSession();
        QVERIFY(proto != nullptr);
        QVERIFY(transferSession != nullptr);

        const QString customRecvDir = dir.path() + QStringLiteral("/live_recv");
        transferSession->setReceiveBaseDir(customRecvDir);

        // Authenticate devA session
        const QByteArray sNonce(32, '\x21'), cNonce(32, '\x22');
        const QByteArray connHash = AgentCrypto::sha256(
            AgentCanonicalCodec::buildConnContext(1, tlsServer.certSha256Pin(), proto->serverDeviceId(), devA, sNonce, cNonce));
        QByteArray cliSig, connId, srvSig;
        QVERIFY(cliStoreA.signSha256Ecdsa(AgentCanonicalCodec::buildSessionAuthClientSigInput(connHash), &cliSig).isOk());
        QVERIFY(proto->verifyClientSessionAuth(devA, sNonce, cNonce, cliSig, &connId, &srvSig).isOk());

        auto buildOffer = [&](const QByteArray &tid, const QString &fileName) {
            tb::TransferEnvelope env;
            env.set_protocol_version(1);
            env.set_conn_session_id(connId.constData(), 16);
            env.set_transfer_id(tid.constData(), 16);
            auto *o = env.mutable_transfer_offer();
            o->set_transfer_id(tid.constData(), 16);
            o->set_conn_session_id(connId.constData(), 16);
            o->set_direction(tb::TRANSFER_DIRECTION_ANDROID_TO_DESKTOP);
            o->set_file_name(fileName.toStdString());
            o->set_total_bytes(32);
            o->set_chunk_size(65536);
            o->set_expected_sha256(std::string(32, '\x77'));
            std::string raw;
            Q_UNUSED(env.SerializeToString(&raw));
            return QByteArray(raw.data(), static_cast<int>(raw.size()));
        };

        // 1. Initial state: devA fileTransfer=false, devB fileTransfer=true -> Offer from devA MUST be rejected
        QCOMPARE(proto->peer(devA)->allowedCapabilitiesAndroidToDesktop, 0ULL);
        QCOMPARE(proto->peer(devB)->allowedCapabilitiesAndroidToDesktop, AgentTransferSession::kCapFileTransferBit);
        const QByteArray tid1 = QByteArray::fromHex("51515151515151515151515151515151");
        QCOMPARE(transferSession->handleIncomingFrame(devA, buildOffer(tid1, QStringLiteral("blocked.bin"))), false);
        QVERIFY(!transferSession->hasActiveTransfer());

        // 2. Enable via REAL UI path setDevicePermissionConfirmed() WITHOUT restarting Device Center!
        const QVariantMap grantRes = ctrl.setDevicePermissionConfirmed(regIdA, QStringLiteral("file_transfer"), true, true);
        QCOMPARE(grantRes.value(QStringLiteral("ok")).toBool(), true);
        QCOMPARE(proto->peer(devA)->allowedCapabilitiesAndroidToDesktop, AgentTransferSession::kCapFileTransferBit);
        // devB remains untouched
        QCOMPARE(proto->peer(devB)->allowedCapabilitiesAndroidToDesktop, AgentTransferSession::kCapFileTransferBit);

        // New Offer from devA MUST now be accepted immediately without restart!
        const QByteArray tid2 = QByteArray::fromHex("52525252525252525252525252525252");
        QVERIFY(transferSession->handleIncomingFrame(devA, buildOffer(tid2, QStringLiteral("accepted_live.bin"))));
        QVERIFY(transferSession->hasActiveTransfer());
        const QString partPath = QDir(customRecvDir).filePath(
            QStringLiteral(".zethropol_part_%1.part").arg(QString::fromLatin1(tid2.toHex())));
        QVERIFY(QFileInfo::exists(partPath));

        // 3. No-op call (grant=true again) MUST NOT disturb active transfer
        const QVariantMap noopRes = ctrl.setDevicePermissionConfirmed(regIdA, QStringLiteral("file_transfer"), true, true);
        QCOMPARE(noopRes.value(QStringLiteral("ok")).toBool(), true);
        QCOMPARE(noopRes.value(QStringLiteral("noOp")).toBool(), true);
        QVERIFY(transferSession->hasActiveTransfer());

        // 4. Disable via REAL UI path setDevicePermissionConfirmed() mid-transfer -> MUST stop active inbound transfer & delete .part
        const QVariantMap revokeRes = ctrl.setDevicePermissionConfirmed(regIdA, QStringLiteral("file_transfer"), false, true);
        QCOMPARE(revokeRes.value(QStringLiteral("ok")).toBool(), true);
        QCOMPARE(proto->peer(devA)->allowedCapabilitiesAndroidToDesktop, 0ULL);
        QVERIFY(!transferSession->hasActiveTransfer());
        QVERIFY(!QFileInfo::exists(partPath));
        // devB permission MUST remain untouched
        QCOMPARE(proto->peer(devB)->allowedCapabilitiesAndroidToDesktop, AgentTransferSession::kCapFileTransferBit);

        // 5. Revoke trust via REAL UI path revokeDeviceTrustConfirmed() -> completely removes trust & capabilities for devA only
        const QVariantMap trustRevokeRes = ctrl.revokeDeviceTrustConfirmed(regIdA, true);
        QCOMPARE(trustRevokeRes.value(QStringLiteral("ok")).toBool(), true);
        QCOMPARE(proto->peer(devA)->trustState, AgentPeerTrustState::Revoked);
        QCOMPARE(proto->peer(devA)->permissionsActive, false);
        QCOMPARE(proto->peer(devA)->allowedCapabilitiesAndroidToDesktop, 0ULL);
        QCOMPARE(proto->peer(devA)->allowedCapabilitiesDesktopToAndroid, 0ULL);
        // devB trust & capabilities MUST remain completely intact
        QCOMPARE(proto->peer(devB)->trustState, AgentPeerTrustState::Trusted);
        QCOMPARE(proto->peer(devB)->permissionsActive, true);
        QCOMPARE(proto->peer(devB)->allowedCapabilitiesAndroidToDesktop, AgentTransferSession::kCapFileTransferBit);

        tlsServer.stop();
    }
};

QTEST_MAIN(DeviceCenterTransferTest)
#include "DeviceCenterTransferTest.moc"
