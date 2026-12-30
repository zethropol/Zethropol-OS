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

    void listenerParsesSingleMultiLineEscapedAndEmptyNotifications()
    {
        DesktopNotificationListener listener;
        QList<DesktopNotificationEvent> captured;
        QObject::connect(&listener, &DesktopNotificationListener::notificationCaptured, &listener,
                         [&captured](const DesktopNotificationEvent &ev) {
                             captured.append(ev);
                         });

        const QString stream = QStringLiteral(
            // 1. Single-line notification
            "method call time=1.0 sender=:1.1 -> destination=org.freedesktop.Notifications serial=101 path=/org/freedesktop/Notifications; interface=org.freedesktop.Notifications; member=Notify\n"
            "   string \"Antigravity\"\n"
            "   uint32 0\n"
            "   string \"dialog-information\"\n"
            "   string \"Tek Satir Baslik\"\n"
            "   string \"Tek satir govde\"\n"
            "   array [\n"
            "   ]\n"
            "   array [\n"
            "   ]\n"
            "   int32 5000\n"
            // 2. Multi-line notification
            "method call time=2.0 sender=:1.2 -> destination=org.freedesktop.Notifications serial=102 path=/org/freedesktop/Notifications; interface=org.freedesktop.Notifications; member=Notify\n"
            "   string \"Telegram\"\n"
            "   uint32 0\n"
            "   string \"\"\n"
            "   string \"Yeni Mesaj\"\n"
            "   string \"Satir 1\n"
            "Satir 2\n"
            "Satir 3\"\n"
            "   array [\n"
            "   ]\n"
            "   array [\n"
            "   ]\n"
            "   int32 -1\n"
            // 3. Escaped characters
            "method call time=3.0 sender=:1.3 -> destination=org.freedesktop.Notifications serial=103 path=/org/freedesktop/Notifications; interface=org.freedesktop.Notifications; member=Notify\n"
            "   string \"EscApp\"\n"
            "   uint32 0\n"
            "   string \"\"\n"
            "   string \"Baslik \\\"Alinti\\\"\"\n"
            "   string \"Yol: C:\\\\test\\tdeger\\nson\"\n"
            "   array [\n"
            "   ]\n"
            "   array [\n"
            "   ]\n"
            "   int32 0\n"
            // 4. Empty body
            "method call time=4.0 sender=:1.4 -> destination=org.freedesktop.Notifications serial=104 path=/org/freedesktop/Notifications; interface=org.freedesktop.Notifications; member=Notify\n"
            "   string \"Clock\"\n"
            "   uint32 0\n"
            "   string \"\"\n"
            "   string \"Alarm\"\n"
            "   string \"\"\n"
            "   array [\n"
            "   ]\n"
            "   array [\n"
            "   ]\n"
            "   int32 3000\n");

        listener.feedDbusMonitorOutput(stream);
        listener.flushPendingMessage();

        QCOMPARE(captured.size(), 4);

        QCOMPARE(captured[0].appName, QStringLiteral("Antigravity"));
        QCOMPARE(captured[0].summary, QStringLiteral("Tek Satir Baslik"));
        QCOMPARE(captured[0].body, QStringLiteral("Tek satir govde"));

        QCOMPARE(captured[1].appName, QStringLiteral("Telegram"));
        QCOMPARE(captured[1].summary, QStringLiteral("Yeni Mesaj"));
        QCOMPARE(captured[1].body, QStringLiteral("Satir 1\nSatir 2\nSatir 3"));

        QCOMPARE(captured[2].appName, QStringLiteral("EscApp"));
        QCOMPARE(captured[2].summary, QStringLiteral("Baslik \"Alinti\""));
        QCOMPARE(captured[2].body, QStringLiteral("Yol: C:\\test\tdeger\nson"));

        QCOMPARE(captured[3].appName, QStringLiteral("Clock"));
        QCOMPARE(captured[3].summary, QStringLiteral("Alarm"));
        QCOMPARE(captured[3].body, QString());
    }

    void listenerParsesArrayOfBytesImageDataNestedContainersAndMalformedStream()
    {
        DesktopNotificationListener listener;
        QList<DesktopNotificationEvent> captured;
        QObject::connect(&listener, &DesktopNotificationListener::notificationCaptured, &listener,
                         [&captured](const DesktopNotificationEvent &ev) {
                             captured.append(ev);
                         });

        const QString stream = QStringLiteral(
            // 5 & 6. Array of bytes + image-data + nested dict/struct + urgency
            "method call time=5.0 sender=:1.5 -> destination=org.freedesktop.Notifications serial=201 path=/org/freedesktop/Notifications; interface=org.freedesktop.Notifications; member=Notify\n"
            "   string \"Chromium\"\n"
            "   uint32 0\n"
            "   string \"chromium\"\n"
            "   string \"Indirme Tamamlandi\"\n"
            "   string \"paket.tar.zst hazir\"\n"
            "   array [\n"
            "      string \"default\"\n"
            "      string \"Ac\"\n"
            "   ]\n"
            "   array [\n"
            "      dict entry(\n"
            "         string \"image-data\"\n"
            "         variant             struct {\n"
            "               int32 48\n"
            "               int32 48\n"
            "               int32 192\n"
            "               boolean true\n"
            "               int32 8\n"
            "               int32 4\n"
            "               array of bytes [\n"
            "                  00 ff 00 ff\n"
            "               ]\n"
            "            }\n"
            "      )\n"
            "      dict entry(\n"
            "         string \"urgency\"\n"
            "         variant             byte 2\n"
            "      )\n"
            "   ]\n"
            "   int32 5000\n"
            // 8. Malformed / truncated multi-line string interrupted by a valid call
            "method call time=6.0 sender=:1.6 -> destination=org.freedesktop.Notifications serial=202 path=/org/freedesktop/Notifications; interface=org.freedesktop.Notifications; member=Notify\n"
            "   string \"BrokenApp\"\n"
            "   uint32 0\n"
            "   string \"\"\n"
            "   string \"Yarim kalmis satir\n"
            "method call time=7.0 sender=:1.7 -> destination=org.freedesktop.Notifications serial=203 path=/org/freedesktop/Notifications; interface=org.freedesktop.Notifications; member=Notify\n"
            "   string \"RecoveryApp\"\n"
            "   uint32 0\n"
            "   string \"\"\n"
            "   string \"Toparlandi\"\n"
            "   string \"Sonraki bildirim saglam\"\n"
            "   array [\n"
            "   ]\n"
            "   array [\n"
            "   ]\n"
            "   int32 1000\n");

        listener.feedDbusMonitorOutput(stream);
        listener.flushPendingMessage();

        QCOMPARE(captured.size(), 2);

        QCOMPARE(captured[0].appName, QStringLiteral("Chromium"));
        QCOMPARE(captured[0].summary, QStringLiteral("Indirme Tamamlandi"));
        QCOMPARE(captured[0].body, QStringLiteral("paket.tar.zst hazir"));
        QCOMPARE(captured[0].urgency, 2);

        QCOMPARE(captured[1].appName, QStringLiteral("RecoveryApp"));
        QCOMPARE(captured[1].summary, QStringLiteral("Toparlandi"));
        QCOMPARE(captured[1].body, QStringLiteral("Sonraki bildirim saglam"));
    }

    void listenerWatchdogRestartsOnUnexpectedExitAndStopsCleanly()
    {
        DesktopNotificationListener listener;
        listener.setBackoffIntervalsMsForTesting({30, 60, 120});
        listener.setMonitorCommandForTesting(QStringLiteral("/bin/sh"),
                                             {QStringLiteral("-c"), QStringLiteral("exit 1")});

        QList<QPair<int, int>> scheduled;
        QObject::connect(&listener, &DesktopNotificationListener::watchdogRestartScheduled, &listener,
                         [&scheduled](int attempt, int delayMs) {
                             scheduled.append({attempt, delayMs});
                         });

        QString err;
        QVERIFY2(listener.start(&err), qPrintable(err));

        // 9 & 10. Unexpected exit triggers exponential backoff restarts (30ms, then 60ms)
        QTRY_VERIFY_WITH_TIMEOUT(scheduled.size() >= 2, 2000);
        QCOMPARE(scheduled[0].first, 1);
        QCOMPARE(scheduled[0].second, 30);
        QCOMPARE(scheduled[1].first, 2);
        QCOMPARE(scheduled[1].second, 60);

        // 11. Stopping listener cancels pending restarts and spawns no new processes
        listener.stop();
        const int countAfterStop = scheduled.size();
        QVERIFY(!listener.isRunning());
        QVERIFY(!listener.isRestartScheduled());
        QTest::qWait(150);
        QCOMPARE(scheduled.size(), countAfterStop);
        QVERIFY(!listener.isRunning());
    }

    void dedupSuppressesRapidDuplicatesAllowsDifferentAppsAndExpiresAfter30s()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        auto kdeExec = std::make_shared<FakeKdeConnectExecutor>();
        kdeExec->availableDevices = {{QStringLiteral("a04s_dedup"), QStringLiteral("Samsung A04S")}};
        auto transport = std::make_shared<SystemRelayTransport>(true, kdeExec);

        PhoneRelayEngine engine(dir.path(), transport);
        QDateTime fakeNow(QDate(2026, 12, 6), QTime(12, 0, 0), QTimeZone::utc());
        engine.setClockForTesting([&fakeNow]() { return fakeNow; });

        QString code, err;
        QVERIFY(engine.pairDevice(QStringLiteral("100.64.0.47:17160"), QString(), &code, &err));

        DesktopNotificationEvent ev1{QStringLiteral("Antigravity"), QStringLiteral("Tamamlandı"), QStringLiteral("Rapor hazır"), 1};
        const RelayNotification r1 = engine.ingestDesktopNotification(ev1);
        QCOMPARE(r1.status, DeliveryStatus::Delivered);

        // 1. Same notification 5s later -> Filtered (deduplicated)
        fakeNow = fakeNow.addSecs(5);
        const RelayNotification r2 = engine.ingestDesktopNotification(ev1);
        QCOMPARE(r2.status, DeliveryStatus::Filtered);

        // 2. Identical content from a DIFFERENT app -> Delivered
        DesktopNotificationEvent evOtherApp{QStringLiteral("Terminal"), QStringLiteral("Tamamlandı"), QStringLiteral("Rapor hazır"), 1};
        const RelayNotification r3 = engine.ingestDesktopNotification(evOtherApp);
        QCOMPARE(r3.status, DeliveryStatus::Delivered);

        // 3. Same notification after 30s window (at +31s from r1) -> Delivered again
        fakeNow = fakeNow.addSecs(26);
        const RelayNotification r4 = engine.ingestDesktopNotification(ev1);
        QCOMPARE(r4.status, DeliveryStatus::Delivered);
        QCOMPARE(kdeExec->pingCalls, 3);
    }

    void queueTtlBackoffPriorityEvictionAndLegacyCompatibility()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        auto kdeExec = std::make_shared<FakeKdeConnectExecutor>();
        kdeExec->availableDevices.clear(); // offline
        auto transport = std::make_shared<SystemRelayTransport>(true, kdeExec);

        PhoneRelayEngine engine(dir.path(), transport);
        QDateTime fakeNow(QDate(2026, 12, 6), QTime(12, 0, 0), QTimeZone::utc());
        engine.setClockForTesting([&fakeNow]() { return fakeNow; });

        QString code, err;
        QVERIFY(engine.pairDevice(QStringLiteral("100.64.0.47:17160"), QString(), &code, &err));

        // 6. Queue while offline
        const RelayNotification q1 = engine.sendNotification(
            QStringLiteral("Offline Test"), QStringLiteral("Mesaj"),
            EventCategory::TaskComplete, EventSeverity::Normal, QStringLiteral("dev-pc"));
        QCOMPARE(q1.status, DeliveryStatus::Queued);
        QCOMPARE(engine.queuedCount(), 1);

        // 8. First flush while still offline fails (attempts=2) and activates 30s backoff
        QCOMPARE(engine.flushQueue(), 0);
        QCOMPARE(engine.queue().first().attempts, 2);
        fakeNow = fakeNow.addSecs(10);
        QCOMPARE(engine.flushQueue(), 0);
        QCOMPARE(engine.queue().first().attempts, 2); // skipped due to backoff

        // 7. Reconnect after backoff window -> Delivered
        kdeExec->availableDevices = {{QStringLiteral("a04s_back"), QStringLiteral("Samsung A04S")}};
        fakeNow = fakeNow.addSecs(60);
        QCOMPARE(engine.flushQueue(), 1);
        QCOMPARE(engine.queuedCount(), 0);

        // 5. 24h TTL expiry
        kdeExec->availableDevices.clear();
        engine.sendNotification(QStringLiteral("Eski Bildirim"), QStringLiteral("24s eski"),
                                EventCategory::SystemEvent, EventSeverity::Normal, QStringLiteral("dev-pc"));
        QCOMPARE(engine.queuedCount(), 1);
        fakeNow = fakeNow.addSecs(24 * 3600 + 60);
        QCOMPARE(engine.flushQueue(), 0);
        QCOMPARE(engine.queuedCount(), 0);

        // 9. Priority-preserving queue eviction when maxQueueSize reached
        RelayFilterPolicy pol = engine.filterPolicy();
        pol.maxQueueSize = 10;
        QVERIFY(engine.updateFilterPolicy(pol));
        for (int i = 0; i < 10; ++i) {
            engine.sendNotification(QStringLiteral("Crit %1").arg(i), QStringLiteral("Kritik"),
                                    EventCategory::ServiceAlert, EventSeverity::Critical, QStringLiteral("systemd"));
        }
        QCOMPARE(engine.queuedCount(), 10);
        // Normal-priority item must NOT evict Critical items
        const RelayNotification dropped = engine.sendNotification(
            QStringLiteral("Normal"), QStringLiteral("Dusuk"),
            EventCategory::SystemEvent, EventSeverity::Normal, QStringLiteral("app"));
        QCOMPARE(dropped.status, DeliveryStatus::Filtered);
        QCOMPARE(engine.queuedCount(), 10);

        // 10. Legacy queue JSON without nextRetryAtUtc loads cleanly
        RelayNotification legacy = RelayNotification::fromJson(QJsonObject{
            {QStringLiteral("id"), QStringLiteral("legacy-1")},
            {QStringLiteral("title"), QStringLiteral("Legacy")},
            {QStringLiteral("body"), QStringLiteral("Old schema")},
            {QStringLiteral("status"), QStringLiteral("queued")},
            {QStringLiteral("attempts"), 1},
            {QStringLiteral("createdAtUtc"), fakeNow.toString(Qt::ISODateWithMs)}
        });
        QCOMPARE(legacy.id, QStringLiteral("legacy-1"));
        QVERIFY(!legacy.nextRetryAtUtc.isValid());
    }

    void multiDeviceProfilesIsolationPersistenceAndFanout()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        auto kdeExec = std::make_shared<FakeKdeConnectExecutor>();
        kdeExec->availableDevices = {
            {QStringLiteral("kde_a04s"), QStringLiteral("Samsung A04S")},
            {QStringLiteral("kde_matepad"), QStringLiteral("Huawei MatePad T10s")}
        };
        auto transport = std::make_shared<SystemRelayTransport>(true, kdeExec);

        PhoneRelayEngine engine(dir.path(), transport);
        QString code, err;
        QVERIFY(engine.pairDevice(QStringLiteral("100.64.0.47:17160"), QStringLiteral("kde_a04s"), &code, &err));

        // 1. Add second profile: Huawei MatePad T10s
        DeviceProfile matepad;
        matepad.deviceId = QStringLiteral("huawei-matepad-t10s");
        matepad.displayName = QStringLiteral("Huawei MatePad T10s");
        matepad.tailscaleEndpoint = QStringLiteral("100.64.0.88:17160");
        matepad.localLanEndpoint = QStringLiteral("192.168.1.88:1716");
        matepad.kdeConnectDeviceId = QStringLiteral("kde_matepad");
        matepad.paired = true;
        matepad.enabled = true;
        matepad.passiveOnly = false; // engine MUST force passiveOnly=true!
        QVERIFY2(engine.addOrUpdateDeviceProfile(matepad, &err), qPrintable(err));
        QCOMPARE(engine.devices().size(), 2);

        // 2. Fan-out delivers to BOTH enabled paired devices with independent targetDeviceId
        const QList<RelayNotification> fanout = engine.sendNotificationToAllEnabled(
            QStringLiteral("Çoklu Cihaz Testi"),
            QStringLiteral("Her iki cihaza iletildi"),
            EventCategory::TaskComplete,
            EventSeverity::Normal,
            QStringLiteral("Antigravity"),
            &err);
        QCOMPARE(fanout.size(), 2);
        QCOMPARE(fanout.at(0).status, DeliveryStatus::Delivered);
        QCOMPARE(fanout.at(1).status, DeliveryStatus::Delivered);
        QVERIFY(fanout.at(0).targetDeviceId != fanout.at(1).targetDeviceId);
        QCOMPARE(kdeExec->pingCalls, 2);

        // 3. Disable MatePad -> fan-out delivers ONLY to Galaxy A04s
        QVERIFY(engine.setDeviceEnabled(QStringLiteral("huawei-matepad-t10s"), false, &err));
        const QList<RelayNotification> fanoutOne = engine.sendNotificationToAllEnabled(
            QStringLiteral("Tek Cihaz"), QStringLiteral("Sadece A04s"),
            EventCategory::SystemEvent, EventSeverity::Normal, QStringLiteral("dev-pc"), &err);
        QCOMPARE(fanoutOne.size(), 1);
        QCOMPARE(fanoutOne.first().targetDeviceId, QStringLiteral("sm-a047f-ds"));

        // 4. Switch active device & verify v2 persistence across reload
        QVERIFY(engine.setActiveDevice(QStringLiteral("huawei-matepad-t10s"), &err));
        QCOMPARE(engine.activeDeviceId(), QStringLiteral("huawei-matepad-t10s"));
        QVERIFY(engine.device().passiveOnly); // forced true!

        PhoneRelayEngine reloaded(dir.path(), transport);
        QCOMPARE(reloaded.devices().size(), 2);
        QCOMPARE(reloaded.activeDeviceId(), QStringLiteral("huawei-matepad-t10s"));

        // 5. Remove MatePad succeeds; removing last remaining device is blocked
        QVERIFY(reloaded.removeDeviceProfile(QStringLiteral("huawei-matepad-t10s"), &err));
        QCOMPARE(reloaded.devices().size(), 1);
        QVERIFY(!reloaded.removeDeviceProfile(QStringLiteral("sm-a047f-ds"), &err));
    }

    void zethropolAgentTransportQuietHoursSensitiveMaskingAndBlockedApps()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        class FakeAgentRelayExecutor : public IZethropolAgentRelayExecutor {
        public:
            bool online = true;
            mutable int sendCalls = 0;
            mutable QString lastBody;
            AgentRelayExecResult probe(const QString &) const override {
                return {online, online ? QStringLiteral("Agent TLS+P-256 aktif") : QStringLiteral("Agent çevrimdışı")};
            }
            AgentRelayExecResult sendNotification(const QString &, const RelayNotification &n) const override {
                if (!online) return {false, QStringLiteral("Agent çevrimdışı")};
                ++sendCalls;
                lastBody = n.body;
                return {true, QStringLiteral("Agent iletildi")};
            }
        };

        auto kdeExec = std::make_shared<FakeKdeConnectExecutor>();
        kdeExec->availableDevices = {{QStringLiteral("kde_a04s"), QStringLiteral("Samsung A04S")}};
        auto agentExec = std::make_shared<FakeAgentRelayExecutor>();
        auto transport = std::make_shared<SystemRelayTransport>(true, kdeExec, nullptr, agentExec);

        PhoneRelayEngine engine(dir.path(), transport);
        QDateTime fakeNow(QDate(2026, 12, 30), QTime(14, 0, 0), QTimeZone::utc());
        engine.setClockForTesting([&fakeNow]() { return fakeNow; });

        QString code, err;
        QVERIFY(engine.pairDevice(QStringLiteral("100.64.0.47:17160"), QStringLiteral("kde_a04s"), &code, &err));
        DeviceProfile dev = engine.device();
        dev.agentDeviceId = QStringLiteral("22222222-2222-4222-8222-222222222222");
        dev.preferredTransport = TransportKind::Auto;
        QVERIFY(engine.addOrUpdateDeviceProfile(dev, &err));

        // 1. Auto prefers ZethropolAgent over KDE Connect when Agent is online + masks OTP!
        const RelayNotification r1 = engine.sendNotification(
            QStringLiteral("Banka"), QStringLiteral("Doğrulama kodunuz 482910"),
            EventCategory::SystemEvent, EventSeverity::Normal, QStringLiteral("bank-app"));
        QCOMPARE(r1.status, DeliveryStatus::Delivered);
        QCOMPARE(r1.transportUsed, TransportKind::ZethropolAgent);
        QCOMPARE(agentExec->sendCalls, 1);
        QCOMPARE(agentExec->lastBody, QStringLiteral("[Hassas içerik gizlendi]"));
        QCOMPARE(kdeExec->pingCalls, 0);

        // 2. When Agent goes offline, Auto falls back seamlessly to KDE Connect
        agentExec->online = false;
        const RelayNotification r2 = engine.sendNotification(
            QStringLiteral("Derleme"), QStringLiteral("Paket hazır"),
            EventCategory::TaskComplete, EventSeverity::Normal, QStringLiteral("Antigravity"));
        QCOMPARE(r2.status, DeliveryStatus::Delivered);
        QCOMPARE(r2.transportUsed, TransportKind::LocalKdeConnect);
        QCOMPARE(kdeExec->pingCalls, 1);

        // 3. Quiet hours (23:00-07:00): blocks Normal at 01:30, allows Critical!
        agentExec->online = true;
        RelayFilterPolicy pol = engine.filterPolicy();
        pol.quietHoursEnabled = true;
        pol.quietStartHour = 23;
        pol.quietEndHour = 7;
        pol.blockedSourceApps = {QStringLiteral("NoisyChat")};
        QVERIFY(engine.updateFilterPolicy(pol, &err));

        fakeNow = QDateTime(QDate(2026, 12, 31), QTime(1, 30, 0), QTimeZone::utc());
        const RelayNotification quietNormal = engine.sendNotification(
            QStringLiteral("Gece"), QStringLiteral("Normal bildirim"),
            EventCategory::SystemEvent, EventSeverity::Normal, QStringLiteral("dev-pc"));
        QCOMPARE(quietNormal.status, DeliveryStatus::Filtered);

        const RelayNotification quietCrit = engine.sendNotification(
            QStringLiteral("Kritik"), QStringLiteral("Disk dolu"),
            EventCategory::ServiceAlert, EventSeverity::Critical, QStringLiteral("systemd"));
        QCOMPARE(quietCrit.status, DeliveryStatus::Delivered);

        // 4. Blocked source app filtered even outside quiet hours
        fakeNow = QDateTime(QDate(2026, 12, 31), QTime(12, 0, 0), QTimeZone::utc());
        const RelayNotification blocked = engine.sendNotification(
            QStringLiteral("Sohbet"), QStringLiteral("Selam"),
            EventCategory::SystemEvent, EventSeverity::Normal, QStringLiteral("noisychat"));
        QCOMPARE(blocked.status, DeliveryStatus::Filtered);
    }

    void zciDaemonSecurityAlertIngestion()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        auto kdeExec = std::make_shared<FakeKdeConnectExecutor>();
        kdeExec->availableDevices = {{QStringLiteral("kde_a04s"), QStringLiteral("Samsung A04S")}};
        auto transport = std::make_shared<SystemRelayTransport>(true, kdeExec);
        PhoneRelayEngine engine(dir.path(), transport);

        QString code, err;
        QVERIFY(engine.pairDevice(QStringLiteral("100.64.0.47:17160"), QStringLiteral("kde_a04s"), &code, &err));

        const RelayNotification alert = engine.ingestZciSecurityAlert(
            QStringLiteral("critical"),
            QStringLiteral("self-modification-denied"),
            QStringLiteral("zekans-code"),
            QStringLiteral("AGENTS.md kilitli"),
            &err);
        QCOMPARE(alert.status, DeliveryStatus::Delivered);
        QCOMPARE(alert.severity, EventSeverity::Critical);
        QVERIFY(alert.title.contains(QStringLiteral("self-modification-denied")));
        QVERIFY(alert.body.contains(QStringLiteral("zekans-code")));
        QCOMPARE(kdeExec->pingCalls, 1);
    }
};

QTEST_MAIN(PhoneBridgeCoreTest)
#include "PhoneBridgeCoreTest.moc"
