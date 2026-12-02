#include "PhoneRelayEngine.h"

#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::phonebridge;

namespace {

class FakeKdeConnectExecutor final : public IKdeConnectExecutor {
public:
    bool cliAvailable = true;
    QList<KdeConnectDeviceInfo> availableDevices;
    bool pingSucceeds = true;
    mutable int listCalls = 0;
    mutable int pingCalls = 0;
    mutable QString lastDeviceId;
    mutable QString lastMessage;

    bool listAvailableDevices(QList<KdeConnectDeviceInfo> *outDevices, QString *errorOut) const override
    {
        ++listCalls;
        if (!cliAvailable) {
            if (errorOut) *errorOut = QStringLiteral("kdeconnect-cli bulunamadı (test).");
            return false;
        }
        if (outDevices) {
            *outDevices = availableDevices;
        }
        return true;
    }

    KdeConnectExecResult sendPingMessage(const QString &deviceId, const QString &message) const override
    {
        ++pingCalls;
        lastDeviceId = deviceId;
        lastMessage = message;
        if (!pingSucceeds) {
            return {false, QStringLiteral("Cihaz ping isteğine yanıt vermedi.")};
        }
        return {true, QStringLiteral("KDE Connect ile iletildi (cihaz=%1).").arg(deviceId)};
    }
};

class FakeWebhookExecutor final : public IWebhookExecutor {
public:
    bool probeOk = false;
    bool postOk = false;
    mutable int postCalls = 0;
    mutable QString lastUrl;
    mutable QString lastTitle;

    WebhookExecResult probe(const QString &url) const override
    {
        lastUrl = url;
        return {probeOk, probeOk ? 200 : 503,
                probeOk ? QStringLiteral("Webhook erişilebilir (HTTP 200).")
                        : QStringLiteral("Webhook erişilemiyor (HTTP 503).")};
    }

    WebhookExecResult postNotification(const QString &url,
                                       const DeviceProfile &,
                                       const RelayNotification &notification) const override
    {
        ++postCalls;
        lastUrl = url;
        lastTitle = notification.title;
        return {postOk, postOk ? 200 : 502,
                postOk ? QStringLiteral("Mobil veri HTTP/webhook ile iletildi (HTTP 200).")
                       : QStringLiteral("Webhook hatası (HTTP 502).")};
    }
};

} // namespace

class PhoneBridgeCoreTest : public QObject {
    Q_OBJECT

private slots:
    void tailscaleLanAndWebhookValidation()
    {
        const auto tsIpv4 = validateRelayEndpoint(QStringLiteral("100.64.0.47:17160"));
        QVERIFY(tsIpv4.valid);
        QVERIFY(tsIpv4.isTailscale);
        QVERIFY(!tsIpv4.isLocalLan);

        const auto tsIpv6 = validateRelayEndpoint(QStringLiteral("[fd7a:115c:a1e0::47]:17160"));
        QVERIFY(tsIpv6.valid);
        QVERIFY(tsIpv6.isTailscale);

        const auto tsDns = validateRelayEndpoint(QStringLiteral("samsung-a04s.tail9f12.ts.net:17160"));
        QVERIFY(tsDns.valid);
        QVERIFY(tsDns.isTailscale);

        const auto lan = validateRelayEndpoint(QStringLiteral("192.168.1.47:1716"));
        QVERIFY(lan.valid);
        QVERIFY(lan.isLocalLan);

        QVERIFY(!validateRelayEndpoint(QStringLiteral("8.8.8.8:17160")).valid);
        QVERIFY(!validateRelayEndpoint(QStringLiteral("127.0.0.1:17160")).valid);
        QVERIFY(!validateRelayEndpoint(QStringLiteral("example.com:17160")).valid);
        QVERIFY(!validateRelayEndpoint(QStringLiteral("100.64.0.47:80")).valid);

        // Webhook URL validation
        QVERIFY(validateWebhookEndpoint(QStringLiteral("https://ntfy.sh/zethropol-a04s")).valid);
        QVERIFY(validateWebhookEndpoint(QStringLiteral("http://100.64.0.47:8080/notify")).valid);
        QVERIFY(validateWebhookEndpoint(QStringLiteral("http://a04s.tail9f12.ts.net:8080/notify")).valid);
        QVERIFY(validateWebhookEndpoint(QStringLiteral("http://192.168.1.47:8080/notify")).valid);
        QVERIFY(!validateWebhookEndpoint(QStringLiteral("http://example.com/notify")).valid);
        QVERIFY(!validateWebhookEndpoint(QStringLiteral("http://127.0.0.1:8080/notify")).valid);
        QVERIFY(!validateWebhookEndpoint(QStringLiteral("ftp://ntfy.sh/test")).valid);
    }

    void kdeConnectOutputParsingAndRealDelivery()
    {
        const QList<KdeConnectDeviceInfo> parsedIdName = ProcessKdeConnectExecutor::parseAvailableOutput(
            QStringLiteral("a04s_id_9988 Samsung A04S\nother_id_1122 Tablet\n"));
        QCOMPARE(parsedIdName.size(), 2);
        QCOMPARE(parsedIdName[0].id, QStringLiteral("a04s_id_9988"));
        QCOMPARE(parsedIdName[0].name, QStringLiteral("Samsung A04S"));

        const QList<KdeConnectDeviceInfo> parsedVerbose = ProcessKdeConnectExecutor::parseAvailableOutput(
            QStringLiteral("- Samsung A04S (SM-A047F): e1f2a3b4c5 (eşlenmiş ve ulaşılabilir)\n"));
        QCOMPARE(parsedVerbose.size(), 1);
        QCOMPARE(parsedVerbose[0].id, QStringLiteral("e1f2a3b4c5"));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto kdeExec = std::make_shared<FakeKdeConnectExecutor>();
        kdeExec->availableDevices = {KdeConnectDeviceInfo{QStringLiteral("e1f2a3b4c5"), QStringLiteral("Samsung A04S")}};
        auto whExec = std::make_shared<FakeWebhookExecutor>();
        auto transport = std::make_shared<SystemRelayTransport>(true, kdeExec, whExec);

        PhoneRelayEngine engine(dir.path(), transport);
        QString code;
        QVERIFY(engine.pairDevice(QStringLiteral("100.64.0.47:17160"), QString(), &code));

        const RelayNotification sent = engine.sendNotification(
            QStringLiteral("Derleme Tamam"),
            QStringLiteral("zethropol-phone-bridge 0.1.0-2 hazır"),
            EventCategory::TaskComplete,
            EventSeverity::Normal);

        QCOMPARE(sent.status, DeliveryStatus::Delivered);
        QCOMPARE(sent.transportUsed, TransportKind::LocalKdeConnect);
        QCOMPARE(kdeExec->pingCalls, 1);
        QCOMPARE(kdeExec->lastDeviceId, QStringLiteral("e1f2a3b4c5"));
        QCOMPARE(kdeExec->lastMessage, QStringLiteral("Derleme Tamam: zethropol-phone-bridge 0.1.0-2 hazır"));
        QCOMPARE(engine.device().kdeConnectDeviceId, QStringLiteral("e1f2a3b4c5"));
    }

    void unreachableKdeConnectNeverFakesDeliveryAndQueuesOffline()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto kdeExec = std::make_shared<FakeKdeConnectExecutor>();
        kdeExec->availableDevices.clear(); // Phone on mobile data, KDE Connect unreachable
        auto whExec = std::make_shared<FakeWebhookExecutor>();
        auto transport = std::make_shared<SystemRelayTransport>(true, kdeExec, whExec);

        PhoneRelayEngine engine(dir.path(), transport);
        QVERIFY(engine.pairDevice(QStringLiteral("100.64.0.47:17160"), QStringLiteral("e1f2a3b4c5")));

        const RelayTestReport offlineReport = engine.testRelay();
        QVERIFY(!offlineReport.ok);
        QVERIFY(!offlineReport.reachable);

        const RelayNotification queued = engine.sendNotification(
            QStringLiteral("Servis Uyarısı"),
            QStringLiteral("Mobil verideyken KDE Connect ulaşılamaz"),
            EventCategory::ServiceAlert,
            EventSeverity::High);

        QCOMPARE(queued.status, DeliveryStatus::Queued);
        QCOMPARE(kdeExec->pingCalls, 0);
        QCOMPARE(engine.queuedCount(), 1);
        QCOMPARE(engine.deliveredCount(), 0);

        // Now configure mobile-data HTTPS webhook and flush queue
        QVERIFY(engine.updateWebhookEndpoint(QStringLiteral("https://ntfy.sh/zethropol-a04s")));
        whExec->probeOk = true;
        whExec->postOk = true;

        const RelayTestReport webhookReport = engine.testRelay();
        QVERIFY(webhookReport.ok);
        QVERIFY(webhookReport.reachable);
        QVERIFY(webhookReport.webhookEndpointValid);
        QCOMPARE(webhookReport.selectedTransport, TransportKind::Webhook);

        const int flushed = engine.flushQueue();
        QCOMPARE(flushed, 1);
        QCOMPARE(whExec->postCalls, 1);
        QCOMPARE(whExec->lastUrl, QStringLiteral("https://ntfy.sh/zethropol-a04s"));
        QCOMPARE(engine.queuedCount(), 0);
        QCOMPARE(engine.deliveredCount(), 1);
    }

    void passiveFilteringAndAtomicPersistence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto kdeExec = std::make_shared<FakeKdeConnectExecutor>();
        kdeExec->availableDevices.clear();
        auto whExec = std::make_shared<FakeWebhookExecutor>();
        auto transport = std::make_shared<SystemRelayTransport>(true, kdeExec, whExec);

        QString pairingCode;
        {
            PhoneRelayEngine engine(dir.path(), transport);
            QVERIFY(engine.pairDevice(QStringLiteral("a04s.tailnet.ts.net:17160"),
                                      QStringLiteral("kde_a04s_01"),
                                      &pairingCode));
            QVERIFY(engine.updateWebhookEndpoint(QStringLiteral("http://100.64.0.47:8080/notify")));

            const auto ctrlBlocked = engine.sendNotification(
                QStringLiteral("Fare Hareketi"),
                QStringLiteral("Masaüstü tıklama"),
                EventCategory::DesktopControl,
                EventSeverity::Critical);
            QCOMPARE(ctrlBlocked.status, DeliveryStatus::Filtered);
            QVERIFY(ctrlBlocked.statusDetail.contains(QStringLiteral("Lenovo G50-80")));

            const auto noiseBlocked = engine.sendNotification(
                QStringLiteral("Debug"),
                QStringLiteral("Gürültü"),
                EventCategory::Noise,
                EventSeverity::Normal);
            QCOMPARE(noiseBlocked.status, DeliveryStatus::Filtered);

            const auto q1 = engine.sendNotification(
                QStringLiteral("Görev 1"),
                QStringLiteral("Çevrimdışı kuyruk"),
                EventCategory::TaskComplete,
                EventSeverity::Normal);
            QCOMPARE(q1.status, DeliveryStatus::Queued);

            QVERIFY(QFileInfo::exists(engine.stateFilePath()));
            QCOMPARE(QDir(dir.path()).entryList(QDir::Files), QStringList{QStringLiteral("state.json")});
        }

        // Reload and deliver via KDE Connect once back on LAN
        kdeExec->availableDevices = {KdeConnectDeviceInfo{QStringLiteral("kde_a04s_01"), QStringLiteral("Samsung A04S")}};
        PhoneRelayEngine reloaded(dir.path(), transport);
        QVERIFY(reloaded.device().paired);
        QCOMPARE(reloaded.device().pairingCode, pairingCode);
        QCOMPARE(reloaded.device().webhookEndpoint, QStringLiteral("http://100.64.0.47:8080/notify"));
        QCOMPARE(reloaded.queuedCount(), 1);
        QCOMPARE(reloaded.filteredCount(), 2);

        QCOMPARE(reloaded.flushQueue(), 1);
        QCOMPARE(reloaded.queuedCount(), 0);
        QCOMPARE(reloaded.deliveredCount(), 1);
    }

    void dbusMonitorCaptureLoopPreventionAndAutoDelivery()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        auto kdeExec = std::make_shared<FakeKdeConnectExecutor>();
        kdeExec->availableDevices = {KdeConnectDeviceInfo{QStringLiteral("a04s_dbus_id"), QStringLiteral("Samsung A04S")}};
        auto whExec = std::make_shared<FakeWebhookExecutor>();
        auto transport = std::make_shared<SystemRelayTransport>(true, kdeExec, whExec);

        PhoneRelayEngine engine(dir.path(), transport);
        QVERIFY(engine.pairDevice(QStringLiteral("100.64.0.47:17160"), QStringLiteral("a04s_dbus_id")));

        DesktopNotificationListener listener;
        QList<RelayNotification> results;
        QObject::connect(&listener, &DesktopNotificationListener::notificationCaptured,
                         [&](const DesktopNotificationEvent &ev) {
                             results.append(engine.ingestDesktopNotification(ev));
                         });

        const QString dbusStream = QStringLiteral(
            "method call time=1764700001.100 sender=:1.42 -> destination=org.freedesktop.Notifications serial=10 path=/org/freedesktop/Notifications; interface=org.freedesktop.Notifications; member=Notify\n"
            "   string \"makepkg\"\n"
            "   uint32 0\n"
            "   string \"package-x-generic\"\n"
            "   string \"Paket Derleme Tamamlandı\"\n"
            "   string \"zethropol-phone-bridge 0.1.0-3 hazır\"\n"
            "   array [\n"
            "   ]\n"
            "   array [\n"
            "      dict entry(\n"
            "         string \"urgency\"\n"
            "         variant             byte 1\n"
            "      )\n"
            "   ]\n"
            "   int32 5000\n"
            "method call time=1764700002.200 sender=:1.55 -> destination=org.freedesktop.Notifications serial=11 path=/org/freedesktop/Notifications; interface=org.freedesktop.Notifications; member=Notify\n"
            "   string \"KDE Connect\"\n"
            "   uint32 0\n"
            "   string \"kdeconnect\"\n"
            "   string \"Ping!\"\n"
            "   string \"Döngüye girmemeli\"\n"
            "   array [\n"
            "   ]\n"
            "   array [\n"
            "   ]\n"
            "   int32 -1\n"
            "method call time=1764700003.300 sender=:1.60 -> destination=org.freedesktop.Notifications serial=12 path=/org/freedesktop/Notifications; interface=org.freedesktop.Notifications; member=Notify\n"
            "   string \"zethropol-phone-bridge\"\n"
            "   uint32 0\n"
            "   string \"zethropol-phone-bridge\"\n"
            "   string \"Kendinden Gelen\"\n"
            "   string \"Döngü koruması testi\"\n"
            "   array [\n"
            "   ]\n"
            "   array [\n"
            "   ]\n"
            "   int32 -1\n"
            "method call time=1764700004.400 sender=:1.61 -> destination=org.freedesktop.Notifications serial=13 path=/org/freedesktop/Notifications; interface=org.freedesktop.Notifications; member=Notify\n"
            "   string \"zethropol-phone-cli\"\n"
            "   uint32 0\n"
            "   string \"\"\n"
            "   string \"CLI İç Bildirimi\"\n"
            "   string \"Engellenmeli\"\n"
            "   array [\n"
            "   ]\n"
            "   array [\n"
            "   ]\n"
            "   int32 3000\n"
            "method call time=1764700005.500 sender=:1.70 -> destination=org.freedesktop.Notifications serial=14 path=/org/freedesktop/Notifications; interface=org.freedesktop.Notifications; member=Notify\n"
            "   string \"systemd\"\n"
            "   uint32 0\n"
            "   string \"dialog-warning\"\n"
            "   string \"Servis Uyarısı\"\n"
            "   string \"zethropol-monitoring yeniden başlatıldı\"\n"
            "   array [\n"
            "   ]\n"
            "   array [\n"
            "      dict entry(\n"
            "         string \"urgency\"\n"
            "         variant             byte 2\n"
            "      )\n"
            "   ]\n"
            "   int32 0\n");

        listener.feedDbusMonitorOutput(dbusStream);
        listener.flushPendingMessage();

        QCOMPARE(results.size(), 5);

        // 0: makepkg -> TaskComplete -> Delivered
        QCOMPARE(results[0].status, DeliveryStatus::Delivered);
        QCOMPARE(results[0].category, EventCategory::TaskComplete);

        // 1, 2, 3: KDE Connect, zethropol-phone-bridge, zethropol-phone-cli -> Filtered (no loop!)
        QCOMPARE(results[1].status, DeliveryStatus::Filtered);
        QCOMPARE(results[2].status, DeliveryStatus::Filtered);
        QCOMPARE(results[3].status, DeliveryStatus::Filtered);

        // 4: systemd urgency=2 -> ServiceAlert / Critical -> Delivered
        QCOMPARE(results[4].status, DeliveryStatus::Delivered);
        QCOMPARE(results[4].category, EventCategory::ServiceAlert);
        QCOMPARE(results[4].severity, EventSeverity::Critical);

        QCOMPARE(kdeExec->pingCalls, 2);
        QCOMPARE(engine.deliveredCount(), 2);
        QCOMPARE(engine.filteredCount(), 3);
        QCOMPARE(engine.queuedCount(), 0);
    }
};

QTEST_MAIN(PhoneBridgeCoreTest)
#include "PhoneBridgeCoreTest.moc"
