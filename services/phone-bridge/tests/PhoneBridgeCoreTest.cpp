#include "PhoneRelayEngine.h"

#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::phonebridge;

namespace {

class MockRelayTransport final : public IRelayTransport {
public:
    bool online = true;
    TransportKind activeTransport = TransportKind::TailscaleRelay;
    mutable int deliverCalls = 0;

    TransportProbeResult probe(const DeviceProfile &profile) const override
    {
        TransportProbeResult r;
        r.reachable = online;
        r.activeTransport = activeTransport;
        r.endpoint = profile.tailscaleEndpoint;
        r.detail = online
            ? QStringLiteral("Mock Tailscale rölesi çevrimiçi.")
            : QStringLiteral("Mock Tailscale rölesi çevrimdışı.");
        return r;
    }

    TransportSendResult deliver(const DeviceProfile &, const RelayNotification &) const override
    {
        ++deliverCalls;
        TransportSendResult r;
        r.delivered = online;
        r.usedTransport = activeTransport;
        r.detail = online
            ? QStringLiteral("Mock Tailscale üzerinden iletildi.")
            : QStringLiteral("Telefon mobil veride geçici olarak çevrimdışı.");
        return r;
    }
};

} // namespace

class PhoneBridgeCoreTest : public QObject {
    Q_OBJECT

private slots:
    void tailscaleAndLanEndpointValidation()
    {
        const auto tsIpv4 = validateRelayEndpoint(QStringLiteral("100.64.0.47:17160"));
        QVERIFY(tsIpv4.valid);
        QVERIFY(tsIpv4.isTailscale);
        QVERIFY(!tsIpv4.isLocalLan);
        QCOMPARE(tsIpv4.normalizedEndpoint, QStringLiteral("100.64.0.47:17160"));

        const auto tsIpv6 = validateRelayEndpoint(QStringLiteral("[fd7a:115c:a1e0::47]:17160"));
        QVERIFY(tsIpv6.valid);
        QVERIFY(tsIpv6.isTailscale);

        const auto tsDns = validateRelayEndpoint(QStringLiteral("samsung-a04s.tail9f12.ts.net:17160"));
        QVERIFY(tsDns.valid);
        QVERIFY(tsDns.isTailscale);
        QCOMPARE(tsDns.normalizedEndpoint, QStringLiteral("samsung-a04s.tail9f12.ts.net:17160"));

        const auto lan = validateRelayEndpoint(QStringLiteral("192.168.1.47:1716"));
        QVERIFY(lan.valid);
        QVERIFY(!lan.isTailscale);
        QVERIFY(lan.isLocalLan);

        const auto publicIp = validateRelayEndpoint(QStringLiteral("8.8.8.8:17160"));
        QVERIFY(!publicIp.valid);

        const auto loopback = validateRelayEndpoint(QStringLiteral("127.0.0.1:17160"));
        QVERIFY(!loopback.valid);

        const auto publicDomain = validateRelayEndpoint(QStringLiteral("example.com:17160"));
        QVERIFY(!publicDomain.valid);

        const auto privPort = validateRelayEndpoint(QStringLiteral("100.64.0.47:80"));
        QVERIFY(!privPort.valid);
    }

    void passiveNotificationFiltering()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto transport = std::make_shared<MockRelayTransport>();
        PhoneRelayEngine engine(dir.path(), transport);

        QString code;
        QVERIFY(engine.pairDevice(QStringLiteral("100.100.47.10:17160"), QString(), &code));
        QCOMPARE(code.size(), 6);

        // Allowed categories
        const auto sysOk = engine.sendNotification(
            QStringLiteral("Sistem Güncellemesi"),
            QStringLiteral("Yerel repo güncellendi"),
            EventCategory::SystemEvent,
            EventSeverity::Normal);
        QCOMPARE(sysOk.status, DeliveryStatus::Delivered);

        const auto alertOk = engine.sendNotification(
            QStringLiteral("Servis Uyarısı"),
            QStringLiteral("zethropol-monitoring yüksek CPU bildirdi"),
            EventCategory::ServiceAlert,
            EventSeverity::High);
        QCOMPARE(alertOk.status, DeliveryStatus::Delivered);

        const auto taskOk = engine.sendNotification(
            QStringLiteral("Derleme Tamamlandı"),
            QStringLiteral("makepkg paketi hazır"),
            EventCategory::TaskComplete,
            EventSeverity::Normal);
        QCOMPARE(taskOk.status, DeliveryStatus::Delivered);

        // Blocked: desktop_control (passive bridge only)
        const auto ctrlBlocked = engine.sendNotification(
            QStringLiteral("Fare Hareketi"),
            QStringLiteral("Masaüstü tıklama komutu"),
            EventCategory::DesktopControl,
            EventSeverity::Critical);
        QCOMPARE(ctrlBlocked.status, DeliveryStatus::Filtered);
        QVERIFY(ctrlBlocked.statusDetail.contains(QStringLiteral("Lenovo G50-80")));
        QVERIFY(ctrlBlocked.statusDetail.contains(QStringLiteral("ASUS D515DA")));

        // Blocked: noise
        const auto noiseBlocked = engine.sendNotification(
            QStringLiteral("Debug Ping"),
            QStringLiteral("Gürültü"),
            EventCategory::Noise,
            EventSeverity::Normal);
        QCOMPARE(noiseBlocked.status, DeliveryStatus::Filtered);

        // Blocked: below minimum severity (Normal)
        const auto lowBlocked = engine.sendNotification(
            QStringLiteral("Bilgi"),
            QStringLiteral("Düşük önem"),
            EventCategory::SystemEvent,
            EventSeverity::Low);
        QCOMPARE(lowBlocked.status, DeliveryStatus::Filtered);

        QCOMPARE(engine.deliveredCount(), 3);
        QCOMPARE(engine.filteredCount(), 3);
        QCOMPARE(engine.queuedCount(), 0);
    }

    void offlineQueueAndAtomicPersistence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto transport = std::make_shared<MockRelayTransport>();
        transport->online = false;

        QString pairingCode;
        {
            PhoneRelayEngine engine(dir.path(), transport);
            QVERIFY(engine.pairDevice(QStringLiteral("a04s.tailnet.ts.net:17160"),
                                      QStringLiteral("kde_a04s_01"),
                                      &pairingCode));

            const auto q1 = engine.sendNotification(
                QStringLiteral("Görev 1"),
                QStringLiteral("Mobil veri kesintisinde kuyruklanmalı"),
                EventCategory::TaskComplete,
                EventSeverity::Normal);
            QCOMPARE(q1.status, DeliveryStatus::Queued);

            const auto q2 = engine.sendNotification(
                QStringLiteral("Servis Uyarısı 2"),
                QStringLiteral("Çevrimdışı kuyruk testi"),
                EventCategory::ServiceAlert,
                EventSeverity::Critical);
            QCOMPARE(q2.status, DeliveryStatus::Queued);

            QCOMPARE(engine.queuedCount(), 2);
            QCOMPARE(engine.deliveredCount(), 0);

            // Verify atomic QSaveFile output exists cleanly
            QVERIFY(QFileInfo::exists(engine.stateFilePath()));
            const QStringList files = QDir(dir.path()).entryList(QDir::Files);
            QCOMPARE(files, QStringList{QStringLiteral("state.json")});
        }

        // Reload from disk with a new engine instance and bring transport online
        transport->online = true;
        PhoneRelayEngine reloaded(dir.path(), transport);
        QVERIFY(reloaded.device().paired);
        QCOMPARE(reloaded.device().pairingCode, pairingCode);
        QCOMPARE(reloaded.device().tailscaleEndpoint, QStringLiteral("a04s.tailnet.ts.net:17160"));
        QCOMPARE(reloaded.device().kdeConnectDeviceId, QStringLiteral("kde_a04s_01"));
        QCOMPARE(reloaded.queuedCount(), 2);

        const RelayTestReport report = reloaded.testRelay();
        QVERIFY(report.ok);
        QVERIFY(report.tailscaleEndpointValid);
        QVERIFY(report.reachable);

        const int flushed = reloaded.flushQueue();
        QCOMPARE(flushed, 2);
        QCOMPARE(reloaded.queuedCount(), 0);
        QCOMPARE(reloaded.deliveredCount(), 2);
    }
};

QTEST_MAIN(PhoneBridgeCoreTest)
#include "PhoneBridgeCoreTest.moc"
