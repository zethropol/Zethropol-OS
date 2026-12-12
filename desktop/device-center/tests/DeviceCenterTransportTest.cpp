#include "core/DeviceRegistry.h"
#include "transports/AdbAdapter.h"
#include "transports/ConnectionManager.h"
#include "transports/IOSDiscoveryAdapter.h"
#include "transports/IProcessRunner.h"
#include "transports/KdeConnectAdapter.h"
#include "transports/TailscaleAdapter.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

namespace {

class MockProcessRunner final : public IProcessRunner {
public:
    explicit MockProcessRunner(QObject *parent = nullptr) : IProcessRunner(parent) {}

    QString executablePath;
    ProcessRunResult nextResult;
    QList<ProcessRunResult> resultQueue;
    bool holdOpenForCancel = false;
    bool running = false;
    Callback pendingCallback;
    int runCount = 0;

    QString findExecutable(const QString &) const override { return executablePath; }
    bool isRunning() const override { return running; }

    void runAsync(const QString &, const QStringList &, int, Callback callback) override
    {
        ++runCount;
        if (holdOpenForCancel) {
            running = true;
            pendingCallback = std::move(callback);
            return;
        }
        if (callback) {
            if (!resultQueue.isEmpty()) {
                const ProcessRunResult r = resultQueue.takeFirst();
                callback(r);
            } else {
                callback(nextResult);
            }
        }
    }

    void cancel() override
    {
        if (running) {
            running = false;
            if (pendingCallback) {
                Callback cb = std::move(pendingCallback);
                ProcessRunResult res;
                res.started = true;
                res.cancelled = true;
                res.errorString = QStringLiteral("İptal edildi.");
                cb(res);
            }
        }
    }
};

} // namespace

class DeviceCenterTransportTest : public QObject {
    Q_OBJECT

private slots:
    void missingToolAndDaemonStoppedHandling()
    {
        // 1. Missing CLI
        MockProcessRunner missingRunner;
        missingRunner.executablePath.clear();
        KdeConnectAdapter kde(&missingRunner);
        QSignalSpy spy(&kde, &IConnectionAdapter::discoveryFinished);
        kde.startDiscovery();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(kde.state(), AdapterState::MissingTool);

        // 2. Daemon stopped (Tailscale)
        MockProcessRunner stoppedRunner;
        stoppedRunner.executablePath = QStringLiteral("/usr/bin/tailscale");
        stoppedRunner.nextResult = {true, false, false, 0, QStringLiteral(R"({"BackendState":"Stopped"})"), {}, {}};
        TailscaleAdapter ts(&stoppedRunner);
        QSignalSpy tsSpy(&ts, &IConnectionAdapter::discoveryFinished);
        ts.startDiscovery();
        QCOMPARE(tsSpy.count(), 1);
        QCOMPARE(ts.state(), AdapterState::DaemonStopped);
    }

    void discoveryParsingAcrossAllThreeAdapters()
    {
        // KDE Connect
        const auto kdeEps = KdeConnectAdapter::parseDevicesOutput(QStringLiteral(
            "- Samsung A04S: a04s_kde_1 (paired and reachable)\n"
            "- Tablet: tab_kde_2 (paired)\n"
            "- Unknown: u1 (reachable)\n"));
        QCOMPARE(kdeEps.size(), 2);
        QCOMPARE(kdeEps[0].transportDeviceId, QStringLiteral("a04s_kde_1"));
        QCOMPARE(kdeEps[0].state, DiscoveredDeviceState::Online);
        QCOMPARE(kdeEps[1].state, DiscoveredDeviceState::Offline);

        // Tailscale
        bool running = false;
        const auto tsEps = TailscaleAdapter::parseStatusJson(QByteArrayLiteral(R"({
            "BackendState": "Running",
            "Peer": {
                "p1": {"HostName": "samsung-a04s", "DNSName": "samsung-a04s.ts.net.", "TailscaleIPs": ["100.64.0.47"], "Online": true},
                "p2": {"HostName": "bad-ip", "TailscaleIPs": ["8.8.8.8"], "Online": true}
            }
        })"), &running);
        QVERIFY(running);
        QCOMPARE(tsEps.size(), 1);
        QCOMPARE(tsEps[0].transportDeviceId, QStringLiteral("100.64.0.47"));
        QCOMPARE(tsEps[0].state, DiscoveredDeviceState::Online);

        // ADB (USB + Wi-Fi + unauthorized + offline)
        const auto adbEps = AdbAdapter::parseDevicesOutput(QStringLiteral(
            "List of devices attached\n"
            "R58T123456             device usb:1-2 model:SM_A047F\n"
            "192.168.1.47:5555      device model:SM_A047F\n"
            "R58T999999             unauthorized usb:1-3\n"
            "192.168.1.50:5555      offline\n"));
        QCOMPARE(adbEps.size(), 4);
        QCOMPARE(adbEps[0].isWireless, false);
        QCOMPARE(adbEps[0].state, DiscoveredDeviceState::Online);
        QCOMPARE(adbEps[1].isWireless, true);
        QCOMPARE(adbEps[1].state, DiscoveredDeviceState::Online);
        QCOMPARE(adbEps[2].state, DiscoveredDeviceState::Unauthorized);
        QCOMPARE(adbEps[3].state, DiscoveredDeviceState::Offline);
    }

    void independentAdaptersPinnedTransportNoAutoSwitchAndTransferLock()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());

        DeviceRecord phone;
        phone.displayName = QStringLiteral("Samsung A04S");
        phone.type = DeviceType::Phone;
        phone.preferredTransport = TransportType::Tailscale;
        phone.connections.append({TransportType::Tailscale, QStringLiteral("100.64.0.47"), QStringLiteral("TS"), true, {}, {}});
        phone.connections.append({TransportType::Adb, QStringLiteral("R58T123456"), QStringLiteral("USB"), true, {}, {}});
        QString phoneId;
        QVERIFY(reg.addDevice(phone, &phoneId).isOk());

        // Tailscale fails (daemon stopped), ADB succeeds -> independent operation
        MockProcessRunner tsRunner;
        tsRunner.executablePath = QStringLiteral("/usr/bin/tailscale");
        tsRunner.nextResult = {true, false, false, 1, {}, QStringLiteral("daemon stopped"), {}};
        TailscaleAdapter tsAdapter(&tsRunner);

        MockProcessRunner adbRunner;
        adbRunner.executablePath = QStringLiteral("/usr/bin/adb");
        adbRunner.nextResult = {true, false, false, 0,
                                QStringLiteral("List of devices attached\nR58T123456 device model:SM_A047F\n"), {}, {}};
        AdbAdapter adbAdapter(&adbRunner);

        ConnectionManager mgr(&reg);
        mgr.registerAdapter(&tsAdapter);
        mgr.registerAdapter(&adbAdapter);

        QSignalSpy unavailSpy(&mgr, &ConnectionManager::selectedTransportUnavailable);
        mgr.discoverAll();

        // ADB succeeded independently even though Tailscale failed
        QCOMPARE(mgr.adapterState(TransportType::Adb), AdapterState::Available);
        QCOMPARE(mgr.adapterState(TransportType::Tailscale), AdapterState::DaemonStopped);

        // User-selected Tailscale MUST NOT be auto-switched to ADB!
        QCOMPARE(reg.findByDeviceId(phoneId)->preferredTransport, TransportType::Tailscale);
        QVERIFY(!mgr.checkSelectedTransport(phoneId).isOk());
        QVERIFY(unavailSpy.count() >= 1);

        // Active transfer blocks explicit transport change
        mgr.setActiveTransfer(phoneId, true);
        QCOMPARE(mgr.setPreferredTransport(phoneId, TransportType::Adb).code, DeviceErrorCode::InvalidArgument);
        QCOMPARE(reg.findByDeviceId(phoneId)->preferredTransport, TransportType::Tailscale);

        // Once transfer ends, explicit user change succeeds
        mgr.setActiveTransfer(phoneId, false);
        QVERIFY(mgr.setPreferredTransport(phoneId, TransportType::Adb).isOk());
        QCOMPARE(reg.findByDeviceId(phoneId)->preferredTransport, TransportType::Adb);
        QVERIFY(mgr.checkSelectedTransport(phoneId).isOk());
    }

    void timeoutCancelAndNoAutoMergeAcrossTransports()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());

        // Register phone with only KDE Connect bound
        DeviceRecord phone;
        phone.displayName = QStringLiteral("Samsung A04S");
        phone.type = DeviceType::Phone;
        phone.connections.append({TransportType::KdeConnect, QStringLiteral("a04s_kde"), QStringLiteral("LAN"), true, {}, {}});
        QString phoneId;
        QVERIFY(reg.addDevice(phone, &phoneId).isOk());

        // ADB discovers a device with same display name -> MUST NOT auto-merge!
        MockProcessRunner adbRunner;
        adbRunner.executablePath = QStringLiteral("/usr/bin/adb");
        adbRunner.nextResult = {true, false, false, 0,
                                QStringLiteral("List of devices attached\nR58T_NEW device model:Samsung_A04S\n"), {}, {}};
        AdbAdapter adbAdapter(&adbRunner);

        // KDE Connect held open -> cancel works cleanly
        MockProcessRunner kdeRunner;
        kdeRunner.executablePath = QStringLiteral("/usr/bin/kdeconnect-cli");
        kdeRunner.holdOpenForCancel = true;
        KdeConnectAdapter kdeAdapter(&kdeRunner);

        // Tailscale times out
        MockProcessRunner tsRunner;
        tsRunner.executablePath = QStringLiteral("/usr/bin/tailscale");
        tsRunner.nextResult = {true, true, false, -1, {}, {}, QStringLiteral("Zaman aşımı")};
        TailscaleAdapter tsAdapter(&tsRunner);

        ConnectionManager mgr(&reg);
        mgr.registerAdapter(&adbAdapter);
        mgr.registerAdapter(&kdeAdapter);
        mgr.registerAdapter(&tsAdapter);

        QSignalSpy finishedSpy(&mgr, &ConnectionManager::transportDiscoveryCompleted);
        mgr.discoverAll();
        QVERIFY(kdeAdapter.isBusy());
        mgr.cancelAll();
        QVERIFY(!kdeAdapter.isBusy());

        QCOMPARE(finishedSpy.count(), 3);
        // No auto-merge: phone still has only 1 connection, ADB device stays in unmatchedEndpoints()
        QCOMPARE(reg.findByDeviceId(phoneId)->connections.size(), 1);
        QCOMPARE(mgr.unmatchedEndpoints().size(), 1);
        QCOMPARE(mgr.unmatchedEndpoints().first().transportDeviceId, QStringLiteral("R58T_NEW"));
    }

    void realCliOutputParsingAndLocalizedKdeConnect()
    {
        // Real Turkish kdeconnect-cli --list-devices output observed on Arch Linux (tr_TR.UTF-8)
        const auto kdeTr = KdeConnectAdapter::parseDevicesOutput(QStringLiteral(
            "- AGS3K-W09: 721c750d64434328b56458a159f838fc (eşleşmiş)\n"
            "- Galaxy A04s: a0cf73ada12248e386e1e87c741f0a50 (eşleşmiş ve ulaşılabilir)\n"
            "- Misafir Telefon: deadbeef01 (ulaşılabilir)\n"
            "3 aygıt bulundu\n"));
        QCOMPARE(kdeTr.size(), 2);
        QCOMPARE(kdeTr[0].displayName, QStringLiteral("AGS3K-W09"));
        QCOMPARE(kdeTr[0].transportDeviceId, QStringLiteral("721c750d64434328b56458a159f838fc"));
        QCOMPARE(kdeTr[0].state, DiscoveredDeviceState::Offline);
        QCOMPARE(kdeTr[1].displayName, QStringLiteral("Galaxy A04s"));
        QCOMPARE(kdeTr[1].transportDeviceId, QStringLiteral("a0cf73ada12248e386e1e87c741f0a50"));
        QCOMPARE(kdeTr[1].state, DiscoveredDeviceState::Online);

        // Real tailscale status --json structure (IPv4 + IPv6, online + offline peers)
        bool running = false;
        bool jsonValid = false;
        const auto tsReal = TailscaleAdapter::parseStatusJson(QByteArrayLiteral(R"({
            "Version": "1.104.7",
            "BackendState": "Running",
            "Peer": {
                "nodekey:aaa": {
                    "HostName": "LAPTOP-RDH51AL1",
                    "DNSName": "asus-win11.tail40f8c1.ts.net.",
                    "TailscaleIPs": ["100.68.3.98", "fd7a:115c:a1e0::352a:363"],
                    "Online": true
                },
                "nodekey:bbb": {
                    "HostName": "Lotus Medius",
                    "DNSName": "samsung.tail40f8c1.ts.net.",
                    "TailscaleIPs": ["100.127.103.90", "fd7a:115c:a1e0::be2a:675b"],
                    "Online": false
                },
                "nodekey:ccc": {
                    "HostName": "ipv6-only-node",
                    "DNSName": "ipv6-only.tail40f8c1.ts.net.",
                    "TailscaleIPs": ["fd7a:115c:a1e0::a52a:515c"],
                    "Online": true
                }
            }
        })"), &running, &jsonValid);
        QVERIFY(jsonValid);
        QVERIFY(running);
        QCOMPARE(tsReal.size(), 3);
        int onlineCount = 0;
        int offlineCount = 0;
        bool foundIpv6Only = false;
        for (const DiscoveredEndpoint &ep : tsReal) {
            if (ep.state == DiscoveredDeviceState::Online) ++onlineCount;
            if (ep.state == DiscoveredDeviceState::Offline) ++offlineCount;
            if (ep.transportDeviceId == QStringLiteral("fd7a:115c:a1e0::a52a:515c")) {
                foundIpv6Only = true;
            }
        }
        QCOMPARE(onlineCount, 2);
        QCOMPARE(offlineCount, 1);
        QVERIFY(foundIpv6Only);

        // IPv4 & IPv6 Tailscale address validation
        QVERIFY(TailscaleAdapter::isValidTailscaleIp(QStringLiteral("100.64.227.26")));
        QVERIFY(TailscaleAdapter::isValidTailscaleIp(QStringLiteral("100.127.255.254")));
        QVERIFY(!TailscaleAdapter::isValidTailscaleIp(QStringLiteral("100.128.0.1")));
        QVERIFY(!TailscaleAdapter::isValidTailscaleIp(QStringLiteral("192.168.1.105")));
        QVERIFY(TailscaleAdapter::isValidTailscaleIp(QStringLiteral("fd7a:115c:a1e0::802a:e31b")));
        QVERIFY(!TailscaleAdapter::isValidTailscaleIp(QStringLiteral("fe80::1")));

        // ADB mDNS wireless + daemon startup banner
        const auto adbMdns = AdbAdapter::parseDevicesOutput(QStringLiteral(
            "* daemon not running; starting now at tcp:5037\n"
            "* daemon started successfully\n"
            "List of devices attached\n"
            "adb-R58T123456-abc._adb-tls-connect._tcp device product:a04s model:SM_A047F\n"));
        QCOMPARE(adbMdns.size(), 1);
        QVERIFY(adbMdns[0].isWireless);
        QCOMPARE(adbMdns[0].endpointLabel, QStringLiteral("ADB Wi-Fi"));
        QCOMPARE(adbMdns[0].displayName, QStringLiteral("SM A047F"));
        QCOMPARE(adbMdns[0].state, DiscoveredDeviceState::Online);
    }

    void emptyCorruptAndMissingFieldOutputs()
    {
        // Empty outputs
        QVERIFY(KdeConnectAdapter::parseDevicesOutput(QString()).isEmpty());
        QVERIFY(AdbAdapter::parseDevicesOutput(QString()).isEmpty());

        bool running = true;
        bool jsonValid = true;
        QVERIFY(TailscaleAdapter::parseStatusJson(QByteArray(), &running, &jsonValid).isEmpty());
        QVERIFY(!jsonValid);
        QVERIFY(!running);

        // Corrupt JSON in TailscaleAdapter -> AdapterState::Error with CorruptedData
        MockProcessRunner corruptRunner;
        corruptRunner.executablePath = QStringLiteral("/usr/bin/tailscale");
        corruptRunner.nextResult = {true, false, false, 0, QStringLiteral("{not-valid-json"), {}, {}};
        TailscaleAdapter tsCorrupt(&corruptRunner);
        QSignalSpy corruptSpy(&tsCorrupt, &IConnectionAdapter::discoveryFinished);
        tsCorrupt.startDiscovery();
        QCOMPARE(corruptSpy.count(), 1);
        QCOMPARE(tsCorrupt.state(), AdapterState::Error);
        const auto corruptRes = corruptSpy.first().first().value<AdapterDiscoveryResult>();
        QCOMPARE(corruptRes.error.code, DeviceErrorCode::CorruptedData);

        // Missing BackendState field -> AdapterState::Error with CorruptedData
        MockProcessRunner missingFieldRunner;
        missingFieldRunner.executablePath = QStringLiteral("/usr/bin/tailscale");
        missingFieldRunner.nextResult = {true, false, false, 0, QStringLiteral(R"({"Peer":{}})"), {}, {}};
        TailscaleAdapter tsMissing(&missingFieldRunner);
        QSignalSpy missingSpy(&tsMissing, &IConnectionAdapter::discoveryFinished);
        tsMissing.startDiscovery();
        QCOMPARE(missingSpy.count(), 1);
        QCOMPARE(tsMissing.state(), AdapterState::Error);

        // Malformed lines in KDE Connect & ADB
        QVERIFY(KdeConnectAdapter::parseDevicesOutput(QStringLiteral("garbage line without format\n- broken:\n")).isEmpty());
        QVERIFY(AdbAdapter::parseDevicesOutput(QStringLiteral("List of devices attached\nsingle_token_only\n")).isEmpty());

        // Missing tool for ADB and Tailscale
        MockProcessRunner noTool;
        AdbAdapter adbMissing(&noTool);
        adbMissing.startDiscovery();
        QCOMPARE(adbMissing.state(), AdapterState::MissingTool);

        TailscaleAdapter tsMissingTool(&noTool);
        tsMissingTool.startDiscovery();
        QCOMPARE(tsMissingTool.state(), AdapterState::MissingTool);
    }

    void overlappingDiscoveryStaleGuardAndNoAutoTrust()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());

        // Overlapping startDiscovery while busy is ignored safely
        MockProcessRunner busyRunner;
        busyRunner.executablePath = QStringLiteral("/usr/bin/kdeconnect-cli");
        busyRunner.holdOpenForCancel = true;
        KdeConnectAdapter kde(&busyRunner);
        kde.startDiscovery();
        kde.startDiscovery(); // second call while busy must not spawn duplicate process
        QCOMPARE(busyRunner.runCount, 1);
        kde.cancel();
        QVERIFY(!kde.isBusy());

        // Discovery alone NEVER adds devices to DeviceRegistry (trusted list stays empty)
        MockProcessRunner adbRunner;
        adbRunner.executablePath = QStringLiteral("/usr/bin/adb");
        adbRunner.nextResult = {true, false, false, 0,
                                QStringLiteral("List of devices attached\nR58T111 device model:SM_A047F\n"), {}, {}};
        AdbAdapter adb(&adbRunner);
        ConnectionManager mgr(&reg);
        mgr.registerAdapter(&adb);
        mgr.discoverAll();
        QCOMPARE(reg.devices().size(), 0);
        QCOMPARE(mgr.unmatchedEndpoints().size(), 1);
    }

    void systemProcessRunnerRealAsyncTimeoutAndCancel()
    {
        SystemProcessRunner runner;
        const QString sleepBin = runner.findExecutable(QStringLiteral("sleep"));
        if (sleepBin.isEmpty()) {
            QSKIP("sleep binary not available");
        }

        // 1. Timeout test with real async QProcess
        bool finished = false;
        ProcessRunResult timeoutRes;
        runner.runAsync(sleepBin, {QStringLiteral("5")}, 120, [&](const ProcessRunResult &r) {
            finished = true;
            timeoutRes = r;
        });
        QVERIFY(runner.isRunning());
        QTRY_VERIFY_WITH_TIMEOUT(finished, 2000);
        QVERIFY(timeoutRes.timedOut);
        QVERIFY(!runner.isRunning());

        // 2. Cancel test with real async QProcess
        bool cancelFinished = false;
        ProcessRunResult cancelRes;
        runner.runAsync(sleepBin, {QStringLiteral("5")}, 5000, [&](const ProcessRunResult &r) {
            cancelFinished = true;
            cancelRes = r;
        });
        QVERIFY(runner.isRunning());
        runner.cancel();
        QVERIFY(cancelFinished);
        QVERIFY(cancelRes.cancelled);
        QVERIFY(!runner.isRunning());
    }

    void stage22PhysicalIdentityTwoAndThreeAdaptersAndPersistence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());

        // 1. Physical deviceId MUST NOT equal any transportDeviceId
        DeviceRecord badRec;
        badRec.deviceId = QStringLiteral("a0cf73ada12248e386e1e87c741f0a50");
        badRec.displayName = QStringLiteral("Galaxy A04s");
        badRec.connections.append({TransportType::KdeConnect, QStringLiteral("a0cf73ada12248e386e1e87c741f0a50"), QStringLiteral("LAN"), true, {}, {}});
        QCOMPARE(reg.addDevice(badRec).code, DeviceErrorCode::InvalidArgument);

        // 2. Register physical device with independent UUID + TrustedUnique evidence
        DeviceRecord phone;
        phone.displayName = QStringLiteral("Galaxy A04s");
        phone.type = DeviceType::Phone;
        phone.preferredTransport = TransportType::KdeConnect;
        phone.connections.append({TransportType::KdeConnect, QStringLiteral("kde_a04s_1"), QStringLiteral("LAN"), true, {}, {}});
        IdentityEvidence hwSerial;
        hwSerial.tier = IdentityEvidenceTier::TrustedUnique;
        hwSerial.kind = QStringLiteral("hardware_serial");
        hwSerial.value = QStringLiteral("R58T123456");
        hwSerial.source = QStringLiteral("adb");
        phone.identityEvidences.append(hwSerial);

        QString phoneId;
        QVERIFY(reg.addDevice(phone, &phoneId).isOk());
        QVERIFY(phoneId != QStringLiteral("kde_a04s_1"));

        ConnectionManager mgr(&reg);

        // 3. Same physical device discovered on 2nd adapter (ADB) with matching TrustedUnique -> auto-link allowed
        DiscoveredEndpoint adbEp;
        adbEp.transport = TransportType::Adb;
        adbEp.transportDeviceId = QStringLiteral("R58T123456");
        adbEp.displayName = QStringLiteral("SM A047F");
        adbEp.endpointLabel = QStringLiteral("ADB USB");
        adbEp.identityEvidences.append(hwSerial);
        QVERIFY(mgr.linkDiscoveredEndpoint(phoneId, adbEp, /*userConfirmed=*/false).isOk());

        // 4. Same physical device discovered on 3rd adapter (Tailscale) with user confirmation
        DiscoveredEndpoint tsEp;
        tsEp.transport = TransportType::Tailscale;
        tsEp.transportDeviceId = QStringLiteral("100.127.103.90");
        tsEp.displayName = QStringLiteral("Lotus Medius");
        tsEp.endpointLabel = QStringLiteral("samsung.tail40f8c1.ts.net.");
        // Without user confirmation & without TrustedUnique -> REJECTED
        QCOMPARE(mgr.linkDiscoveredEndpoint(phoneId, tsEp, /*userConfirmed=*/false).code, DeviceErrorCode::InvalidArgument);
        // With explicit user confirmation -> SUCCEEDS and records UserConfirmed evidence
        QVERIFY(mgr.linkDiscoveredEndpoint(phoneId, tsEp, /*userConfirmed=*/true).isOk());

        const auto conns = mgr.linkedConnections(phoneId);
        QCOMPARE(conns.size(), 3);

        // 5. IP address changes on Tailscale -> physical deviceId stays identical
        DiscoveredEndpoint tsEpNewIp = tsEp;
        tsEpNewIp.transportDeviceId = QStringLiteral("100.127.103.99");
        QVERIFY(mgr.unlinkEndpoint(phoneId, TransportType::Tailscale, QStringLiteral("100.127.103.90")).isOk());
        QVERIFY(mgr.linkDiscoveredEndpoint(phoneId, tsEpNewIp, /*userConfirmed=*/true).isOk());
        QCOMPARE(reg.findByDeviceId(phoneId)->deviceId, phoneId);

        // 6. Restart persistence: reload into fresh DeviceRegistry
        DeviceRegistry reloaded(dir.path());
        QVERIFY(reloaded.reload().isOk());
        const auto loadedPhone = reloaded.findByDeviceId(phoneId);
        QVERIFY(loadedPhone.has_value());
        QCOMPARE(loadedPhone->connections.size(), 3);
        QCOMPARE(loadedPhone->identityEvidences.size(), 1);
        QCOMPARE(loadedPhone->identityEvidences.first().value, QStringLiteral("R58T123456"));
    }

    void stage22SameNameModelConflictDuplicateAndUnlinkSafety()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());

        // Two different physical devices with identical name & model
        DeviceRecord phone1;
        phone1.displayName = QStringLiteral("Samsung Galaxy A04s");
        phone1.type = DeviceType::Phone;
        phone1.connections.append({TransportType::KdeConnect, QStringLiteral("kde_dev_1"), QStringLiteral("LAN"), true, {}, {}});
        IdentityEvidence hw1{IdentityEvidenceTier::TrustedUnique, QStringLiteral("hardware_serial"), QStringLiteral("SER_AAA"), QStringLiteral("adb"), {}};
        phone1.identityEvidences.append(hw1);
        QString id1;
        QVERIFY(reg.addDevice(phone1, &id1).isOk());
        QVERIFY(reg.grantPermission(id1, Capability::Notifications).isOk());

        DeviceRecord phone2;
        phone2.displayName = QStringLiteral("Samsung Galaxy A04s");
        phone2.type = DeviceType::Phone;
        phone2.connections.append({TransportType::KdeConnect, QStringLiteral("kde_dev_2"), QStringLiteral("LAN"), true, {}, {}});
        IdentityEvidence hw2{IdentityEvidenceTier::TrustedUnique, QStringLiteral("hardware_serial"), QStringLiteral("SER_BBB"), QStringLiteral("adb"), {}};
        phone2.identityEvidences.append(hw2);
        QString id2;
        QVERIFY(reg.addDevice(phone2, &id2).isOk());

        ConnectionManager mgr(&reg);

        // Auxiliary hint only (same name & model) -> suggestion only, NEVER auto-linked
        DiscoveredEndpoint hintEp;
        hintEp.transport = TransportType::Adb;
        hintEp.transportDeviceId = QStringLiteral("192.168.1.77:5555");
        hintEp.displayName = QStringLiteral("Samsung Galaxy A04s");
        hintEp.identityEvidences.append({IdentityEvidenceTier::AuxiliaryHint, QStringLiteral("model"), QStringLiteral("SM-A047F"), QStringLiteral("adb"), {}});
        QCOMPARE(mgr.linkDiscoveredEndpoint(id1, hintEp, /*userConfirmed=*/false).code, DeviceErrorCode::InvalidArgument);
        QCOMPARE(mgr.suggestMatchesForEndpoint(hintEp).size(), 2);

        // Conflicting TrustedUnique evidence -> REJECTED even with userConfirmed=true!
        DiscoveredEndpoint conflictEp;
        conflictEp.transport = TransportType::Adb;
        conflictEp.transportDeviceId = QStringLiteral("SER_BBB");
        conflictEp.displayName = QStringLiteral("Samsung Galaxy A04s");
        conflictEp.identityEvidences.append(hw2);
        QCOMPARE(mgr.linkDiscoveredEndpoint(id1, conflictEp, /*userConfirmed=*/true).code, DeviceErrorCode::IdentityConflict);

        // Same endpoint cannot be bound to two different physical devices
        QVERIFY(mgr.linkDiscoveredEndpoint(id2, conflictEp, /*userConfirmed=*/true).isOk());
        DiscoveredEndpoint dupEp;
        dupEp.transport = TransportType::Adb;
        dupEp.transportDeviceId = QStringLiteral("SER_BBB");
        QCOMPARE(mgr.linkDiscoveredEndpoint(id1, dupEp, /*userConfirmed=*/true).code, DeviceErrorCode::DuplicateDevice);

        // Unlinking removes ONLY that connection; device record & permissions remain intact
        QVERIFY(mgr.unlinkEndpoint(id1, TransportType::KdeConnect, QStringLiteral("kde_dev_1")).isOk());
        const auto afterUnlink = reg.findByDeviceId(id1);
        QVERIFY(afterUnlink.has_value());
        QCOMPARE(afterUnlink->connections.size(), 0);
        QVERIFY(afterUnlink->permissions.notifications);
    }

    void stage22SchemaV1BackwardCompatibilityAndCorruptHandling()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceStore store(dir.path());

        // Write a legacy v1 registry.json (without identityEvidences or linkEvidence)
        const QByteArray v1Json = QByteArrayLiteral(R"({
            "schemaVersion": 1,
            "devices": [
                {
                    "deviceId": "legacy-uuid-001",
                    "displayName": "Legacy Phone",
                    "type": "phone",
                    "preferredTransport": "kdeconnect",
                    "autoSwitchTransport": false,
                    "connections": [
                        {
                            "transport": "kdeconnect",
                            "transportDeviceId": "legacy_kde_1",
                            "endpointLabel": "LAN",
                            "enabled": true
                        }
                    ],
                    "permissions": {
                        "notifications": true,
                        "fileTransfer": false,
                        "clipboardSync": false
                    }
                }
            ]
        })");
        QFile f(store.registryFilePath());
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QCOMPARE(f.write(v1Json), v1Json.size());
        f.close();

        DeviceError err;
        const QList<DeviceRecord> migrated = store.loadRegistry(&err);
        QVERIFY(err.isOk());
        QCOMPARE(migrated.size(), 1);
        QCOMPARE(migrated.first().deviceId, QStringLiteral("legacy-uuid-001"));
        QCOMPARE(migrated.first().connections.size(), 1);
        QCOMPARE(migrated.first().connections.first().linkEvidence.kind, QStringLiteral("migrated_v1_link"));
        QCOMPARE(migrated.first().connections.first().linkEvidence.source, QStringLiteral("migration"));
        QVERIFY(migrated.first().permissions.notifications);
    }

    void stage24ConnectionStatesMultiTransportBackoffTransferLossAndRevokedGate()
    {
        // 1. Exponential backoff + jitter bounds
        QCOMPARE(ConnectionManager::computeBackoffMs(1, 1000, 30000, 0), 1000);
        QCOMPARE(ConnectionManager::computeBackoffMs(2, 1000, 30000, 0), 2000);
        QCOMPARE(ConnectionManager::computeBackoffMs(3, 1000, 30000, 10), 4400);
        QCOMPARE(ConnectionManager::computeBackoffMs(10, 1000, 30000, 25), 30000);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());

        DeviceRecord phone;
        phone.displayName = QStringLiteral("Galaxy A04s");
        phone.type = DeviceType::Phone;
        phone.preferredTransport = TransportType::Tailscale;
        phone.trustState = TrustState::Trusted;
        phone.connections.append({TransportType::Tailscale, QStringLiteral("100.64.0.47"), QStringLiteral("TS"), true, {}, {}});
        phone.connections.append({TransportType::Adb, QStringLiteral("R58T123456"), QStringLiteral("USB"), true, {}, {}});
        QString phoneId;
        QVERIFY(reg.addDevice(phone, &phoneId).isOk());

        MockProcessRunner tsRunner;
        tsRunner.executablePath = QStringLiteral("/usr/bin/tailscale");
        tsRunner.nextResult = {true, false, false, 0,
                               QStringLiteral(R"({"BackendState":"Running","Peer":{"p1":{"HostName":"a04s","TailscaleIPs":["100.64.0.47"],"Online":true}}})"),
                               {}, {}};
        TailscaleAdapter tsAdapter(&tsRunner);

        MockProcessRunner adbRunner;
        adbRunner.executablePath = QStringLiteral("/usr/bin/adb");
        adbRunner.nextResult = {true, false, false, 0,
                                QStringLiteral("List of devices attached\nR58T123456 device usb:1-2 model:SM_A047F\n"), {}, {}};
        AdbAdapter adbAdapter(&adbRunner);

        ConnectionManager mgr(&reg);
        mgr.registerAdapter(&tsAdapter);
        mgr.registerAdapter(&adbAdapter);

        // Both transports connect; quality stays Unknown (never faked)
        mgr.discoverAll();
        QCOMPARE(mgr.deviceConnectionState(phoneId), ConnectionState::Connected);
        QCOMPARE(mgr.transportStatus(phoneId, TransportType::Tailscale).state, ConnectionState::Connected);
        QCOMPARE(mgr.transportStatus(phoneId, TransportType::Adb).state, ConnectionState::Connected);
        QCOMPARE(mgr.transportStatus(phoneId, TransportType::Tailscale).quality, ConnectionQuality::Unknown);

        // Active transfer + Tailscale timeout -> activeTransferConnectionLost emitted, ADB stays Connected,
        // preferredTransport stays Tailscale, physical device & trust remain intact!
        mgr.setActiveTransfer(phoneId, true);
        QSignalSpy transferLostSpy(&mgr, &ConnectionManager::activeTransferConnectionLost);
        tsRunner.nextResult = {true, true, false, -1, {}, {}, QStringLiteral("Zaman aşımı")};
        mgr.discoverTransport(TransportType::Tailscale);

        QCOMPARE(transferLostSpy.count(), 1);
        QCOMPARE(mgr.transportStatus(phoneId, TransportType::Adb).state, ConnectionState::Connected);
        QCOMPARE(reg.findByDeviceId(phoneId)->preferredTransport, TransportType::Tailscale);
        QCOMPARE(reg.findByDeviceId(phoneId)->trustState, TrustState::Trusted);
        QCOMPARE(mgr.transportStatus(phoneId, TransportType::Tailscale).lastError.category, ConnectionErrorCategory::Timeout);

        // Manual disconnect pauses reconnect cleanly
        QVERIFY(mgr.disconnectDevice(phoneId).isOk());
        QCOMPARE(mgr.deviceConnectionState(phoneId), ConnectionState::Disconnected);
        QVERIFY(mgr.transportStatus(phoneId, TransportType::Tailscale).reconnectPaused);

        // Manual retry succeeds when device is Trusted
        tsRunner.nextResult = {true, false, false, 0,
                               QStringLiteral(R"({"BackendState":"Running","Peer":{"p1":{"HostName":"a04s","TailscaleIPs":["100.64.0.47"],"Online":true}}})"),
                               {}, {}};
        QVERIFY(mgr.retryConnection(phoneId).isOk());
        QCOMPARE(mgr.deviceConnectionState(phoneId), ConnectionState::Connected);

        // Offline device does NOT trigger continuous reconnect attempts
        tsRunner.nextResult = {true, false, false, 0,
                               QStringLiteral(R"({"BackendState":"Running","Peer":{"p1":{"HostName":"a04s","TailscaleIPs":["100.64.0.47"],"Online":false}}})"),
                               {}, {}};
        mgr.discoverTransport(TransportType::Tailscale);
        QCOMPARE(mgr.deviceConnectionState(phoneId), ConnectionState::Disconnected);
        QCOMPARE(mgr.transportStatus(phoneId, TransportType::Tailscale).reconnectAttempt, 0);

        // Revoked device CANNOT retryConnection and NEVER auto-restores Trusted
        QVERIFY(reg.revokeTrust(phoneId).isOk());
        QCOMPARE(mgr.retryConnection(phoneId).code, DeviceErrorCode::AuthenticationFailed);
        QCOMPARE(mgr.deviceConnectionState(phoneId), ConnectionState::Unauthorized);

        mgr.cancelAll();
    }

    void stage63IosDiscoveryMissingToolUntrustedCorruptAndIsolation()
    {
        // 1. Missing libimobiledevice tool -> MissingTool, no fake devices
        MockProcessRunner missingRunner;
        missingRunner.executablePath.clear();
        IOSDiscoveryAdapter iosMissing(&missingRunner);
        QSignalSpy missSpy(&iosMissing, &IConnectionAdapter::discoveryFinished);
        iosMissing.startDiscovery();
        QCOMPARE(missSpy.count(), 1);
        QCOMPARE(iosMissing.state(), AdapterState::MissingTool);

        // 2. Multiple iOS USB devices parsed cleanly with PlatformStable (never TrustedUnique)
        const auto udids = IOSDiscoveryAdapter::parseUdidListOutput(QStringLiteral(
            "00008110-001234567890001E\n"
            "00008120-009876543210002F\n"
            "not-a-valid-udid\n"));
        QCOMPARE(udids.size(), 2);

        const auto epOk = IOSDiscoveryAdapter::parseIdeviceInfoOutput(
            udids[0],
            QStringLiteral("DeviceName: Erkan iPhone\nProductType: iPhone15,2\nProductVersion: 18.1\n"));
        QCOMPARE(epOk.platform, DevicePlatform::IOS);
        QCOMPARE(epOk.displayName, QStringLiteral("Erkan iPhone"));
        QCOMPARE(epOk.state, DiscoveredDeviceState::Online);
        QCOMPARE(epOk.identityEvidences.first().tier, IdentityEvidenceTier::PlatformStable);

        // 3. Apple trust not granted -> Unauthorized
        const auto epUntrusted = IOSDiscoveryAdapter::parseIdeviceInfoOutput(
            udids[1], QString(), QStringLiteral("ERROR: Could not connect to lockdownd, error code -19"));
        QCOMPARE(epUntrusted.state, DiscoveredDeviceState::Unauthorized);

        // 4. Corrupt ideviceinfo output -> Unknown state (not Online)
        const auto epCorrupt = IOSDiscoveryAdapter::parseIdeviceInfoOutput(udids[1], QStringLiteral("corrupt_garbage_no_colon"));
        QCOMPARE(epCorrupt.state, DiscoveredDeviceState::Unknown);

        // 5. ConnectionManager integration: async idevice_id -> per-UDID ideviceinfo chain
        //    Device 1 succeeds with full info; Device 2 fails Apple trust (Unauthorized) without stopping Device 1!
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        MockProcessRunner iosRunner;
        iosRunner.executablePath = QStringLiteral("/usr/bin/idevice_id");
        iosRunner.resultQueue = {
            // 1) idevice_id -l
            {true, false, false, 0,
             QStringLiteral("00008110-001234567890001E\n00008120-009876543210002F\n"), {}, {}},
            // 2) ideviceinfo -u 00008110-... (success)
            {true, false, false, 0,
             QStringLiteral("DeviceName: Erkan iPhone\nProductType: iPhone15,2\nProductVersion: 18.1\n"), {}, {}},
            // 3) ideviceinfo -u 00008120-... (Apple trust error)
            {true, false, false, 1, {}, QStringLiteral("ERROR: Could not connect to lockdownd"), {}}
        };
        IOSDiscoveryAdapter iosAdapter(&iosRunner);
        ConnectionManager mgr(&reg);
        mgr.registerAdapter(&iosAdapter);
        mgr.discoverAll();

        QCOMPARE(iosRunner.runCount, 3);
        QCOMPARE(mgr.adapterState(TransportType::IosUsb), AdapterState::Available);
        const auto eps = mgr.discoveredEndpoints(TransportType::IosUsb);
        QCOMPARE(eps.size(), 2);
        QCOMPARE(eps[0].displayName, QStringLiteral("Erkan iPhone"));
        QCOMPARE(eps[0].state, DiscoveredDeviceState::Online);
        QCOMPARE(eps[1].state, DiscoveredDeviceState::Unauthorized);
        QCOMPARE(reg.count(), 0); // Discovery alone NEVER creates trusted DeviceRecord!
    }

    void kdeConnectRealTransportDetailsAndConnectionManager()
    {
        // 1. Turkish real output with transport details + offline + unpaired reachable
        const auto trEps = KdeConnectAdapter::parseDevicesOutput(QStringLiteral(
            "- AGS3K-W09: 721c750d64434328b56458a159f838fc LAN ile 192.168.1.102 üzerinde (eşleşmiş ve ulaşılabilir)\n"
            "- Galaxy A04s: a0cf73ada12248e386e1e87c741f0a50 (eşleşmiş)\n"
            "- Misafir: deadbeef01 LAN ile 192.168.1.150 üzerinde (ulaşılabilir)\n"
            "3 aygıt bulundu\n"));
        QCOMPARE(trEps.size(), 2);
        QCOMPARE(trEps[0].displayName, QStringLiteral("AGS3K-W09"));
        QCOMPARE(trEps[0].transportDeviceId, QStringLiteral("721c750d64434328b56458a159f838fc"));
        QCOMPARE(trEps[0].state, DiscoveredDeviceState::Online);
        QCOMPARE(trEps[1].displayName, QStringLiteral("Galaxy A04s"));
        QCOMPARE(trEps[1].transportDeviceId, QStringLiteral("a0cf73ada12248e386e1e87c741f0a50"));
        QCOMPARE(trEps[1].state, DiscoveredDeviceState::Offline);

        // 2. English real output with transport details + offline + unpaired reachable
        const auto enEps = KdeConnectAdapter::parseDevicesOutput(QStringLiteral(
            "- AGS3K-W09: 721c750d64434328b56458a159f838fc on 192.168.1.102 via LAN (paired and reachable)\n"
            "- Galaxy A04s: a0cf73ada12248e386e1e87c741f0a50 (paired)\n"
            "- Guest: deadbeef02 on 192.168.1.151 via LAN (reachable)\n"
            "3 devices found\n"));
        QCOMPARE(enEps.size(), 2);
        QCOMPARE(enEps[0].displayName, QStringLiteral("AGS3K-W09"));
        QCOMPARE(enEps[0].transportDeviceId, QStringLiteral("721c750d64434328b56458a159f838fc"));
        QCOMPARE(enEps[0].state, DiscoveredDeviceState::Online);
        QCOMPARE(enEps[1].displayName, QStringLiteral("Galaxy A04s"));
        QCOMPARE(enEps[1].transportDeviceId, QStringLiteral("a0cf73ada12248e386e1e87c741f0a50"));
        QCOMPARE(enEps[1].state, DiscoveredDeviceState::Offline);

        // 3. Backward compatibility: legacy format without transport details
        const auto legacyEps = KdeConnectAdapter::parseDevicesOutput(QStringLiteral(
            "- Legacy EN: 1111aaaa (paired and reachable)\n"
            "- Legacy TR: 2222bbbb (eşleşmiş ve ulaşılabilir)\n"));
        QCOMPARE(legacyEps.size(), 2);
        QCOMPARE(legacyEps[0].transportDeviceId, QStringLiteral("1111aaaa"));
        QCOMPARE(legacyEps[0].state, DiscoveredDeviceState::Online);
        QCOMPARE(legacyEps[1].transportDeviceId, QStringLiteral("2222bbbb"));
        QCOMPARE(legacyEps[1].state, DiscoveredDeviceState::Online);

        // 4. ConnectionManager integration with real reachable CLI output
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        DeviceRecord phone;
        phone.displayName = QStringLiteral("Galaxy A04s");
        phone.type = DeviceType::Phone;
        phone.trustState = TrustState::Trusted;
        phone.preferredTransport = TransportType::KdeConnect;
        phone.connections.append({
            TransportType::KdeConnect,
            QStringLiteral("a0cf73ada12248e386e1e87c741f0a50"),
            QStringLiteral("KDE Connect LAN"),
            true,
            {},
            {}
        });
        QString devId;
        QVERIFY(reg.addDevice(phone, &devId).isOk());

        MockProcessRunner kdeRunner;
        kdeRunner.executablePath = QStringLiteral("/usr/bin/kdeconnect-cli");
        kdeRunner.nextResult = {
            true, false, false, 0,
            QStringLiteral(
                "- AGS3K-W09: 721c750d64434328b56458a159f838fc LAN ile 192.168.1.102 üzerinde (eşleşmiş ve ulaşılabilir)\n"
                "- Galaxy A04s: a0cf73ada12248e386e1e87c741f0a50 LAN ile 100.127.103.90 üzerinde (eşleşmiş ve ulaşılabilir)\n"
                "2 aygıt bulundu\n"),
            {}, {}
        };
        KdeConnectAdapter kdeAdapter(&kdeRunner);
        ConnectionManager mgr(&reg);
        mgr.registerAdapter(&kdeAdapter);
        mgr.discoverTransport(TransportType::KdeConnect);

        QCOMPARE(mgr.adapterState(TransportType::KdeConnect), AdapterState::Available);
        QCOMPARE(mgr.discoveredEndpoints(TransportType::KdeConnect).size(), 2);
        QCOMPARE(mgr.deviceConnectionState(devId), ConnectionState::Connected);
        QVERIFY(mgr.checkSelectedTransport(devId).isOk());
    }
};

QTEST_MAIN(DeviceCenterTransportTest)
#include "DeviceCenterTransportTest.moc"
