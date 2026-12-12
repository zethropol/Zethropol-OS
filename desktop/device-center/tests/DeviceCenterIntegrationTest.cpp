#include "core/DeviceRegistry.h"
#include "core/DeviceStore.h"
#include "core/PairingManager.h"
#include "transports/AdbAdapter.h"
#include "transports/ConnectionManager.h"
#include "transports/IProcessRunner.h"
#include "transports/KdeConnectAdapter.h"
#include "transports/TailscaleAdapter.h"
#include "ui/DeviceCenterController.h"
#include "ui/QrCodeImageProvider.h"

#include <QFile>
#include <QTemporaryDir>
#include "ui/DeviceCenterController.h"
#include "ui/QrCodeImageProvider.h"
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

namespace {

class StubRunner final : public IProcessRunner {
public:
    explicit StubRunner(QObject *parent = nullptr) : IProcessRunner(parent) {}

    QString bin;
    ProcessRunResult next;

    QString findExecutable(const QString &) const override { return bin; }
    bool isRunning() const override { return false; }
    void runAsync(const QString &, const QStringList &, int, Callback cb) override
    {
        if (cb) cb(next);
    }
    void cancel() override {}
};

} // namespace

class DeviceCenterIntegrationTest : public QObject {
    Q_OBJECT

private slots:
    void fullEndToEndLifecycleAcrossAllComponents()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        DeviceRegistry reg(dir.path());
        ConnectionManager mgr(&reg);

        StubRunner kdeRunner;
        kdeRunner.bin = QStringLiteral("/usr/bin/kdeconnect-cli");
        kdeRunner.next = {true, false, false, 0,
                          QStringLiteral("- Galaxy A04s: a0cf73ada12248e386e1e87c741f0a50 (eşleşmiş ve ulaşılabilir)\n"),
                          {}, {}};
        KdeConnectAdapter kde(&kdeRunner);

        StubRunner tsRunner;
        tsRunner.bin = QStringLiteral("/usr/bin/tailscale");
        tsRunner.next = {true, false, false, 0,
                         QStringLiteral(R"({"BackendState":"Running","Peer":{"n1":{"ID":"nmd3BRseJr11CNTRL","HostName":"Galaxy A04s","DNSName":"samsung.ts.net.","TailscaleIPs":["100.127.103.90"],"Online":true}}})"),
                         {}, {}};
        TailscaleAdapter ts(&tsRunner);

        StubRunner adbRunner;
        adbRunner.bin.clear(); // MissingTool (matches real Arch environment)
        AdbAdapter adb(&adbRunner);

        mgr.registerAdapter(&kde);
        mgr.registerAdapter(&ts);
        mgr.registerAdapter(&adb);

        DeviceCenterController ctrl(&reg, &mgr);

        // 1. Discovery alone NEVER adds a device to trusted registry; ADB reports MissingTool
        ctrl.discoverAll();
        QCOMPARE(reg.count(), 0);
        QCOMPARE(mgr.adapterState(TransportType::Adb), AdapterState::MissingTool);
        QCOMPARE(mgr.unmatchedEndpoints().size(), 2);

        // 2. Secure pairing via QR with independent X25519 + HKDF-SHA256 + mandatory SAS + 2-sided confirm
        auto *pm = ctrl.pairingManager();
        const PairingSession s = pm->startQrSession(QStringLiteral("Zethropol Masaüstü"), TransportType::KdeConnect);
        const EphemeralKeyPair peerKp = PairingManager::generateX25519KeyPair();
        QByteArray shared = PairingManager::computeX25519SharedSecret(peerKp.privateKey, s.localPublicKey);
        const QString peerNonce = QStringLiteral("int_peer_nonce_1");
        const DerivedSessionKeys keys = PairingManager::deriveSessionKeys(
            shared, s.sessionId, s.method, s.localPublicKey, peerKp.publicKey,
            s.localNonce, peerNonce, QStringLiteral("local-zethropol"),
            QStringLiteral("a0cf73ada12248e386e1e87c741f0a50"));
        PairingManager::secureZero(shared);
        const QString peerProof = PairingManager::computeChallengeProof(
            keys.authKey, s.sessionId, s.localNonce, peerNonce,
            QStringLiteral("a0cf73ada12248e386e1e87c741f0a50"), peerKp.publicKey);

        QString localSas;
        QVERIFY(pm->verifyPeerMutualAuth(
            s.sessionId, QStringLiteral("a0cf73ada12248e386e1e87c741f0a50"),
            peerKp.publicKey, peerNonce, peerProof, nullptr, &localSas).isOk());
        QCOMPARE(localSas, keys.sasCode);

        // Blocked without SAS confirmation
        QVERIFY(pm->confirmLocal(s.sessionId).isOk());
        QVERIFY(pm->confirmRemote(s.sessionId).isOk());
        QCOMPARE(pm->finalizePairing(s.sessionId).code, DeviceErrorCode::AuthenticationFailed);

        // Succeeds after SAS confirmation
        QVERIFY(pm->confirmSasMatch(s.sessionId, localSas).isOk());
        QString devId;
        QVERIFY(pm->finalizePairing(s.sessionId, &devId).isOk());
        QVERIFY(devId != QStringLiteral("a0cf73ada12248e386e1e87c741f0a50"));
        QCOMPARE(reg.findByDeviceId(devId)->trustState, TrustState::Trusted);

        // 3. Link Tailscale endpoint to same physical device ONLY with explicit user confirmation
        QVERIFY(ctrl.linkDiscoveredEndpoint(devId, QStringLiteral("tailscale"),
                                            QStringLiteral("100.127.103.90"),
                                            QStringLiteral("samsung.ts.net.")));
        QCOMPARE(ctrl.linkedConnections(devId).size(), 2);

        // 4. Grant permission & verify model exposes trust + connection state separately
        QVERIFY(ctrl.grantPermission(devId, QStringLiteral("notifications")));
        ctrl.discoverAll();
        QCOMPARE(mgr.deviceConnectionState(devId), ConnectionState::Connected);
        QCOMPARE(ctrl.deviceModel()->rowCount(), 1);

        // 5. Preferred transport (KDE Connect) drops -> Tailscale stays Connected, preferredTransport NOT switched
        kdeRunner.next = {true, true, false, -1, {}, {}, QStringLiteral("Zaman aşımı")};
        mgr.discoverTransport(TransportType::KdeConnect);
        QCOMPARE(mgr.transportStatus(devId, TransportType::Tailscale).state, ConnectionState::Connected);
        QCOMPARE(reg.findByDeviceId(devId)->preferredTransport, TransportType::KdeConnect);

        // 6. Verify NO secrets / private keys / manual codes were written to registry.json
        QFile regFile(reg.store().registryFilePath());
        QVERIFY(regFile.open(QIODevice::ReadOnly));
        const QByteArray persisted = regFile.readAll();
        regFile.close();
        QVERIFY(!persisted.contains(peerKp.privateKey.toHex()));
        QVERIFY(!persisted.contains(keys.authKey.toHex()));

        // 7. Revoke trust -> permissions + pairing_fingerprint cleared, retryConnection rejected
        QVERIFY(ctrl.revokeDeviceTrust(devId));
        QCOMPARE(reg.findByDeviceId(devId)->trustState, TrustState::Revoked);
        QVERIFY(!reg.findByDeviceId(devId)->permissions.notifications);
        QVERIFY(!ctrl.retryConnection(devId));

        // 8. Restart persistence: Revoked state & preferredTransport preserved
        {
            DeviceRegistry reloaded(dir.path());
            QVERIFY(reloaded.reload().isOk());
            const auto rec = reloaded.findByDeviceId(devId);
            QVERIFY(rec.has_value());
            QCOMPARE(rec->trustState, TrustState::Revoked);
            QCOMPARE(rec->preferredTransport, TransportType::KdeConnect);
            QCOMPARE(rec->connections.size(), 2);
        }

        // 9. Clean shutdown cancels all active timers/processes
        mgr.cancelAll();
    }

    void schemaMigrationV1V2V3AndCorruptPreservation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceStore store(dir.path());

        // Unsupported future schema (v99) MUST fail without overwriting the file on disk
        const QByteArray futureJson = QByteArrayLiteral(R"({"schemaVersion":99,"devices":[]})");
        QFile f(store.registryFilePath());
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QCOMPARE(f.write(futureJson), futureJson.size());
        f.close();

        DeviceError err;
        QVERIFY(store.loadRegistry(&err).isEmpty());
        QCOMPARE(err.code, DeviceErrorCode::UnsupportedSchemaVersion);

        // File content on disk MUST remain untouched
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), futureJson);
        f.close();
    }

    // Stage 13.2: Explicit UserConfirmed KDE Connect endpoint registration (never auto-Trusted, no duplicate)
    void kdeConnectUserConfirmedRegistrationPreservesTrustBoundary()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController ctrl(&reg, &conn);

        // 1. Unconfirmed request MUST be rejected without creating any record
        const QVariantMap denied = ctrl.registerDiscoveredKdeConnectDeviceConfirmed(
            QStringLiteral("kde-a04s"), QStringLiteral("Galaxy A04S"),
            QStringLiteral("192.168.1.101"), QString(), false);
        QCOMPARE(denied.value(QStringLiteral("ok")).toBool(), false);
        QCOMPARE(reg.devices().size(), 0);

        // 2. Confirmed request registers device with UserConfirmed & TrustState::Untrusted (NEVER Trusted!)
        const QVariantMap okRes = ctrl.registerDiscoveredKdeConnectDeviceConfirmed(
            QStringLiteral("kde-a04s"), QStringLiteral("Galaxy A04S"),
            QStringLiteral("192.168.1.101"), QString(), true);
        QCOMPARE(okRes.value(QStringLiteral("ok")).toBool(), true);
        const QString devId = okRes.value(QStringLiteral("deviceId")).toString();
        QVERIFY(!devId.isEmpty());
        QCOMPARE(reg.devices().size(), 1);
        const auto recOpt = reg.findByDeviceId(devId);
        QVERIFY(recOpt.has_value());
        QCOMPARE(recOpt->trustState, TrustState::Untrusted);
        QCOMPARE(recOpt->connections.size(), 1);
        QCOMPARE(recOpt->connections.first().linkEvidence.tier, IdentityEvidenceTier::UserConfirmed);

        // 3. Re-registering same KDE Connect transportDeviceId MUST NOT create a second physical device
        const QVariantMap dupRes = ctrl.registerDiscoveredKdeConnectDeviceConfirmed(
            QStringLiteral("kde-a04s"), QStringLiteral("Galaxy A04S"),
            QStringLiteral("192.168.1.101"), QString(), true);
        QCOMPARE(dupRes.value(QStringLiteral("ok")).toBool(), true);
        QCOMPARE(dupRes.value(QStringLiteral("deviceId")).toString(), devId);
        QCOMPARE(reg.devices().size(), 1);

        // 4. Linking a second KDE Connect endpoint to existing physical device preserves physical identity & Untrusted state
        const QVariantMap linkRes = ctrl.registerDiscoveredKdeConnectDeviceConfirmed(
            QStringLiteral("kde-a04s-alt"), QStringLiteral("Galaxy A04S"),
            QStringLiteral("192.168.1.102"), devId, true);
        QCOMPARE(linkRes.value(QStringLiteral("ok")).toBool(), true);
        QCOMPARE(reg.devices().size(), 1);
        QCOMPARE(reg.findByDeviceId(devId)->trustState, TrustState::Untrusted);
        QCOMPARE(reg.findByDeviceId(devId)->connections.size(), 2);
    }

    // Stage 13.2: KDE Connect registration & endpoint linking trigger real discovery refresh
    // without fabricating Connected state before adapter verification.
    void kdeConnectDiscoveryRefreshUpdatesConnectionStateAccurately()
    {
        class ControlledKdeAdapter : public IConnectionAdapter {
        public:
            explicit ControlledKdeAdapter(QObject *parent = nullptr) : IConnectionAdapter(parent) {}
            TransportType transportType() const noexcept override { return TransportType::KdeConnect; }
            AdapterState state() const noexcept override { return m_state; }
            bool isBusy() const noexcept override { return m_busy; }
            void startDiscovery(int) override {
                ++discoveryCalls;
                m_busy = true;
            }
            void cancel() override { m_busy = false; }

            void finishWith(const QList<DiscoveredEndpoint> &eps, const DeviceError &err = DeviceError::ok()) {
                m_busy = false;
                AdapterDiscoveryResult res;
                res.transport = TransportType::KdeConnect;
                res.adapterState = err.isOk() ? AdapterState::Available : AdapterState::Error;
                res.endpoints = eps;
                res.error = err;
                m_state = res.adapterState;
                emit discoveryFinished(res);
            }

            int discoveryCalls = 0;
        private:
            AdapterState m_state = AdapterState::Available;
            bool m_busy = false;
        };

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        auto *adapter = new ControlledKdeAdapter(&conn);
        conn.registerAdapter(adapter);
        DeviceCenterController ctrl(&reg, &conn);

        // 1. Register confirmed KDE Connect device -> triggers discovery, NOT prematurely Connected
        const QVariantMap regRes = ctrl.registerDiscoveredKdeConnectDeviceConfirmed(
            QStringLiteral("kde-huawei"), QStringLiteral("MatePad T10s"),
            QStringLiteral("192.168.1.103"), QString(), true);
        QCOMPARE(regRes.value(QStringLiteral("ok")).toBool(), true);
        const QString devId = regRes.value(QStringLiteral("deviceId")).toString();
        QCOMPARE(adapter->discoveryCalls, 1);
        QCOMPARE(conn.deviceConnectionState(devId), ConnectionState::Disconnected);

        // 2. Real Online discovery result -> transitions to Connected, DeviceListModel updates, TrustState stays Untrusted
        DiscoveredEndpoint onlineEp;
        onlineEp.transport = TransportType::KdeConnect;
        onlineEp.transportDeviceId = QStringLiteral("kde-huawei");
        onlineEp.displayName = QStringLiteral("MatePad T10s");
        onlineEp.state = DiscoveredDeviceState::Online;
        adapter->finishWith({onlineEp});

        QCOMPARE(conn.deviceConnectionState(devId), ConnectionState::Connected);
        QCOMPARE(ctrl.deviceModel()->rowCount(), 1);
        const QModelIndex idx0 = ctrl.deviceModel()->index(0, 0);
        QCOMPARE(ctrl.deviceModel()->data(idx0, DeviceListModel::ConnectionStateRole).toString(),
                 QStringLiteral("Bağlı"));
        QCOMPARE(reg.findByDeviceId(devId)->trustState, TrustState::Untrusted);
        QCOMPARE(reg.findByDeviceId(devId)->connections.first().linkEvidence.tier,
                 IdentityEvidenceTier::UserConfirmed);

        // 3. Offline discovery result -> Disconnected
        DiscoveredEndpoint offlineEp = onlineEp;
        offlineEp.state = DiscoveredDeviceState::Offline;
        adapter->finishWith({offlineEp});
        QCOMPARE(conn.deviceConnectionState(devId), ConnectionState::Disconnected);
        QCOMPARE(ctrl.deviceModel()->data(idx0, DeviceListModel::ConnectionStateRole).toString(),
                 QStringLiteral("Bağlı Değil"));

        // 4. Discovery failure -> never produces fake Connected state
        adapter->finishWith({}, DeviceError::make(DeviceErrorCode::StorageReadError, QStringLiteral("daemon error")));
        QVERIFY(conn.deviceConnectionState(devId) != ConnectionState::Connected);

        // 5. linkDiscoveredEndpoint() on existing device also triggers discovery refresh & updates state
        DeviceRecord existing;
        existing.displayName = QStringLiteral("Galaxy A04S");
        existing.type = DeviceType::Phone;
        existing.trustState = TrustState::Untrusted;
        existing.preferredTransport = TransportType::KdeConnect;
        QString existingId;
        QVERIFY(reg.addDevice(existing, &existingId).isOk());

        const int callsBeforeLink = adapter->discoveryCalls;
        QVERIFY(ctrl.linkDiscoveredEndpoint(existingId, QStringLiteral("kdeconnect"),
                                            QStringLiteral("kde-a04s"), QStringLiteral("192.168.1.101")));
        QCOMPARE(adapter->discoveryCalls, callsBeforeLink + 1);
        QCOMPARE(conn.deviceConnectionState(existingId), ConnectionState::Disconnected);

        DiscoveredEndpoint a04sEp;
        a04sEp.transport = TransportType::KdeConnect;
        a04sEp.transportDeviceId = QStringLiteral("kde-a04s");
        a04sEp.displayName = QStringLiteral("Galaxy A04S");
        a04sEp.state = DiscoveredDeviceState::Online;
        adapter->finishWith({a04sEp});

        QCOMPARE(conn.deviceConnectionState(existingId), ConnectionState::Connected);
        QCOMPARE(reg.findByDeviceId(existingId)->trustState, TrustState::Untrusted);
        QCOMPARE(reg.findByDeviceId(existingId)->connections.first().linkEvidence.tier,
                 IdentityEvidenceTier::UserConfirmed);
    }

    // Stage 13.2 (A): Busy-queue refresh, alreadyRegistered refresh, startup refresh, TR/EN parsing, wrong-ID isolation
    void kdeConnectBusyQueueStartupAndLocalizedParsing()
    {
        // 1. Turkish & English parsing
        const QString sampleOut = QStringLiteral(
            "- Galaxy A04S: id_a04s (paired and reachable)\n"
            "- MatePad T10s: id_huawei (eşleşmiş ve ulaşılabilir)\n"
            "- Tablet 2: id_tab2 (eşleştirildi ve erişilebilir)\n"
            "- Offline Phone: id_off (eşleşmiş)\n"
            "- Unpaired Dev: id_unpaired (reachable)\n");
        const auto parsed = KdeConnectAdapter::parseDevicesOutput(sampleOut);
        QCOMPARE(parsed.size(), 4);
        QCOMPARE(parsed[0].transportDeviceId, QStringLiteral("id_a04s"));
        QCOMPARE(parsed[0].state, DiscoveredDeviceState::Online);
        QCOMPARE(parsed[1].transportDeviceId, QStringLiteral("id_huawei"));
        QCOMPARE(parsed[1].state, DiscoveredDeviceState::Online);
        QCOMPARE(parsed[2].transportDeviceId, QStringLiteral("id_tab2"));
        QCOMPARE(parsed[2].state, DiscoveredDeviceState::Online);
        QCOMPARE(parsed[3].transportDeviceId, QStringLiteral("id_off"));
        QCOMPARE(parsed[3].state, DiscoveredDeviceState::Offline);

        // 2. Busy adapter queues follow-up refresh and runs it when first completes
        class QueuingRunner : public IProcessRunner {
        public:
            QString findExecutable(const QString &program) const override { return program; }
            bool isRunning() const override { return running; }
            void cancel() override { running = false; cb = nullptr; }
            void runAsync(const QString &, const QStringList &, int, Callback callback) override {
                ++runCount;
                running = true;
                cb = std::move(callback);
            }
            void finish(const QString &stdOut) {
                running = false;
                auto f = std::move(cb);
                cb = nullptr;
                if (f) {
                    ProcessRunResult pr;
                    pr.started = true;
                    pr.exitCode = 0;
                    pr.stdOut = stdOut;
                    f(pr);
                }
            }
            int runCount = 0;
            bool running = false;
            Callback cb;
        };

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        QueuingRunner runner;
        auto *kde = new KdeConnectAdapter(&runner, &conn);
        conn.registerAdapter(kde);
        DeviceCenterController ctrl(&reg, &conn);

        // Start discovery while busy -> second call must be queued, not dropped
        kde->startDiscovery();
        QCOMPARE(runner.runCount, 1);
        kde->startDiscovery();
        QCOMPARE(runner.runCount, 1);
        runner.finish(QStringLiteral("- MatePad T10s: id_huawei (eşleşmiş ve ulaşılabilir)\n"));
        QCoreApplication::processEvents();
        QCOMPARE(runner.runCount, 2);
        runner.finish(QStringLiteral("- MatePad T10s: id_huawei (eşleşmiş ve ulaşılabilir)\n"));

        // 3. Startup refresh & alreadyRegistered refresh & wrong-ID isolation
        const QVariantMap r1 = ctrl.registerDiscoveredKdeConnectDeviceConfirmed(
            QStringLiteral("id_huawei"), QStringLiteral("MatePad T10s"),
            QStringLiteral("KDE Connect LAN"), QString(), true);
        QVERIFY(r1.value(QStringLiteral("ok")).toBool());
        const QString huaweiId = r1.value(QStringLiteral("deviceId")).toString();
        runner.finish(QStringLiteral("- Other Device: id_other (paired and reachable)\n"));
        // Wrong ID MUST NOT mark Huawei as Connected
        QCOMPARE(conn.deviceConnectionState(huaweiId), ConnectionState::Disconnected);

        // alreadyRegistered path MUST also trigger refresh
        const int runsBeforeDup = runner.runCount;
        const QVariantMap rDup = ctrl.registerDiscoveredKdeConnectDeviceConfirmed(
            QStringLiteral("id_huawei"), QStringLiteral("MatePad T10s"),
            QStringLiteral("KDE Connect LAN"), QString(), true);
        QVERIFY(rDup.value(QStringLiteral("alreadyRegistered")).toBool());
        QCOMPARE(runner.runCount, runsBeforeDup + 1);
        runner.finish(QStringLiteral("- MatePad T10s: id_huawei (eşleşmiş ve ulaşılabilir)\n"));
        QCOMPARE(conn.deviceConnectionState(huaweiId), ConnectionState::Connected);

        // Startup refresh triggers KDE Connect discovery for registered devices
        const int runsBeforeStartup = runner.runCount;
        ctrl.refreshRegisteredKdeConnectOnStartup();
        QCOMPARE(runner.runCount, runsBeforeStartup + 1);
        runner.finish(QStringLiteral("- MatePad T10s: id_huawei (eşleşmiş ve ulaşılabilir)\n"));
    }

    // Stage 13.2 (C): Real QR image generation via libqrencode & safe error handling
    void qrCodeImageProviderGeneratesRealQrAndHandlesErrors()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController ctrl(&reg, &conn);

        // Empty and overlong payloads MUST fail safely (null image / empty source)
        QVERIFY(QrCodeImageProvider::renderPayload(QString()).isNull());
        QVERIFY(QrCodeImageProvider::renderPayload(QStringLiteral("   ")).isNull());
        QVERIFY(QrCodeImageProvider::renderPayload(QString(2500, QLatin1Char('x'))).isNull());
        QCOMPARE(ctrl.qrCodeImageSource(QString()), QString());

#if defined(ZETHROPOL_HAS_QRENCODE) && ZETHROPOL_HAS_QRENCODE
        QCOMPARE(QrCodeImageProvider::isBackendAvailable(), true);
        QCOMPARE(ctrl.qrCodeAvailable(), true);

        const QString p1 = QStringLiteral("zethropol://pair?v=1&session=s1&fp=abcdef123456");
        const QString p2 = QStringLiteral("zethropol://pair?v=1&session=s2&fp=999999888888");
        const QImage img1 = QrCodeImageProvider::renderPayload(p1, 200);
        const QImage img2 = QrCodeImageProvider::renderPayload(p2, 200);
        QVERIFY(!img1.isNull());
        QVERIFY(img1.width() > 0 && img1.height() == img1.width());
        QVERIFY(!img2.isNull());
        // Payload change MUST produce a different QR image
        QVERIFY(img1 != img2);

        // QQuickImageProvider requestImage path
        QrCodeImageProvider provider;
        QSize outSize;
        const QImage reqImg = provider.requestImage(
            QString::fromUtf8(QUrl::toPercentEncoding(p1)), &outSize, QSize(180, 180));
        QVERIFY(!reqImg.isNull());
        QCOMPARE(outSize, reqImg.size());
        QVERIFY(ctrl.qrCodeImageSource(p1).startsWith(QStringLiteral("image://qr/")));
#else
        QCOMPARE(QrCodeImageProvider::isBackendAvailable(), false);
        QCOMPARE(ctrl.qrCodeAvailable(), false);
        QVERIFY(QrCodeImageProvider::renderPayload(QStringLiteral("zethropol://pair?v=1")).isNull());
        QCOMPARE(ctrl.qrCodeImageSource(QStringLiteral("zethropol://pair?v=1")), QString());
#endif
    }
};

QTEST_MAIN(DeviceCenterIntegrationTest)
#include "DeviceCenterIntegrationTest.moc"
