#include "core/DeviceRegistry.h"
#include "notifications/NotificationService.h"
#include "transfer/ITransferAdapter.h"
#include "transports/ConnectionManager.h"
#include "tray/NullTrayAdapter.h"
#include "tray/StatusNotifierItemAdapter.h"
#include "tray/TrayController.h"
#include "tray/TraySettingsStore.h"
#include "ui/DeviceCenterController.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

namespace {

class StubTransferAdapter : public ITransferAdapter {
    Q_OBJECT
public:
    explicit StubTransferAdapter(TransportType t, QObject *parent = nullptr)
        : ITransferAdapter(parent), m_transport(t) {}

    TransportType transportType() const noexcept override { return m_transport; }
    bool supportsResume() const noexcept override { return false; }
    bool isBusy() const noexcept override { return m_busy; }

    void startSend(const TransferItem & /*item*/, int /*timeoutMs*/, CompletionCallback onDone) override
    {
        m_busy = true;
        m_onDone = std::move(onDone);
    }

    void cancel() override
    {
        if (m_busy) {
            m_busy = false;
            if (m_onDone) {
                auto cb = std::move(m_onDone);
                TransferExecutionResult res;
                res.cancelled = true;
                cb(res);
            }
        }
    }

private:
    TransportType m_transport;
    bool m_busy = false;
    CompletionCallback m_onDone;
};

} // namespace

class DeviceCenterTrayTest : public QObject {
    Q_OBJECT

private slots:
    // 1. NullTrayAdapter headless çalışma
    void testNullTrayAdapterHeadless()
    {
        NullTrayAdapter adapter;
        QVERIFY(!adapter.isAvailable());
        QVERIFY(adapter.initialize());
        QVERIFY(adapter.isAvailable());
        QVERIFY(adapter.isRegistered());
        QCOMPARE(adapter.backendName(), QStringLiteral("null"));
        adapter.shutdown();
        QVERIFY(!adapter.isRegistered());
    }

    // 2 & 3. StatusNotifierItem D-Bus servis kaydı & StatusNotifierWatcher bulunamadığında güvenli fallback
    void testStatusNotifierItemFallbackWithoutCrash()
    {
        StatusNotifierItemAdapter adapter;
        QCOMPARE(adapter.backendName(), QStringLiteral("status_notifier_item"));
        QVERIFY(!adapter.serviceName().isEmpty());
        // In sandbox/headless environments without session bus or watcher, initialize() must NOT crash
        const bool registered = adapter.initialize();
        if (!adapter.isAvailable()) {
            QVERIFY(!registered);
            QVERIFY(!adapter.isRegistered());
        }
        adapter.updateState(TrayStateSnapshot{});

        // Verify com.canonical.dbusmenu layout tree is built properly with standard items & separators
        TrayMenuItem m1;
        m1.id = QStringLiteral("open_notifications");
        m1.label = QStringLiteral("Bildirim Merkezi");
        m1.section = QStringLiteral("notifications");
        TrayMenuItem m2;
        m2.id = QStringLiteral("profile_normal");
        m2.label = QStringLiteral("Profil: Normal");
        m2.checkable = true;
        m2.checked = true;
        m2.section = QStringLiteral("profile");
        TrayMenuItem m3;
        m3.id = QStringLiteral("quit_app");
        m3.label = QStringLiteral("Uygulamadan Çık");
        m3.section = QStringLiteral("quit");
        adapter.updateMenu({m1, m2, m3});

        const DBusMenuLayoutItem rootLayout = adapter.buildDBusMenuLayout();
        QCOMPARE(rootLayout.id, 0);
        QCOMPARE(rootLayout.properties.value(QStringLiteral("children-display")).toString(),
                 QStringLiteral("submenu"));
        // 3 items + 2 section separators = 5 children
        QCOMPARE(rootLayout.children.size(), 5);

        // Verify QDBusAbstractAdaptor D-Bus Introspection XML exports standard signatures
        const QString xml = StatusNotifierItemAdapter::dbusMenuIntrospectionXml();
        QVERIFY(xml.contains(QStringLiteral("com.canonical.dbusmenu")));
        QVERIFY(xml.contains(QStringLiteral("name=\"GetLayout\"")));
        QVERIFY(xml.contains(QStringLiteral("type=\"(ia{sv}av)\" direction=\"out\"")));
        QVERIFY(xml.contains(QStringLiteral("name=\"GetGroupProperties\"")));
        QVERIFY(xml.contains(QStringLiteral("type=\"a(ia{sv})\" direction=\"out\"")));
        QVERIFY(xml.contains(QStringLiteral("name=\"GetProperty\"")));
        QVERIFY(xml.contains(QStringLiteral("name=\"Event\"")));
        QVERIFY(xml.contains(QStringLiteral("name=\"AboutToShow\"")));
        QVERIFY(xml.contains(QStringLiteral("name=\"LayoutUpdated\"")));

        adapter.shutdown();
        QVERIFY(!adapter.isRegistered());
    }

    // 4, 5, 6, 19. Tepsi ikon durumu, okunmamış sayaç, kritik gösterge & senkronizasyon
    void testTrayIconStateUnreadAndCriticalSync()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController controller(&reg, &conn);
        NullTrayAdapter adapter;
        TrayController tray(&controller, &reg, &conn, &adapter, dir.path());
        tray.initialize();

        QCOMPARE(adapter.lastState().visualStatus, TrayVisualStatus::Normal);
        QCOMPARE(adapter.lastState().unreadCount, 0);
        QVERIFY(adapter.lastState().badgeText.isEmpty());

        // Publish unread info notification
        NotificationEvent info;
        info.title = QStringLiteral("Bilgi");
        controller.notificationService()->publish(info);
        QCOMPARE(adapter.lastState().unreadCount, 1);
        QCOMPARE(adapter.lastState().badgeText, QStringLiteral("1"));
        QCOMPARE(adapter.lastState().visualStatus, TrayVisualStatus::Unread);

        // Publish critical security notification
        NotificationEvent crit;
        crit.category = NotificationCategory::Security;
        crit.severity = NotificationSeverity::Critical;
        crit.title = QStringLiteral("Kritik Güvenlik");
        controller.notificationService()->publish(crit);
        QCOMPARE(adapter.lastState().unreadCount, 2);
        QCOMPARE(adapter.lastState().criticalCount, 1);
        QVERIFY(adapter.lastState().hasCritical);
        QCOMPARE(adapter.lastState().visualStatus, TrayVisualStatus::Critical);

        // Badge cap test (>99 -> "99+")
        QCOMPARE(formatTrayBadge(150, false), QStringLiteral("99+"));
    }

    // 7, 14, 15, 16. Aktif aktarım göstergesi, çıkış koruması, aktarım penceresinin gizlenmemesi ve güvenli iptal
    void testActiveTransferIndicatorAndQuitGuard()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController controller(&reg, &conn);

        auto *stubTransfer = new StubTransferAdapter(TransportType::KdeConnect, controller.transferManager());
        controller.transferManager()->registerTransferAdapter(stubTransfer);

        DeviceRecord dev;
        dev.displayName = QStringLiteral("Samsung A04S");
        dev.trustState = TrustState::Trusted;
        dev.preferredTransport = TransportType::KdeConnect;
        dev.permissions.fileTransfer = true;
        DeviceConnectionInfo ci;
        ci.transport = TransportType::KdeConnect;
        ci.transportDeviceId = QStringLiteral("kde-1");
        dev.connections.append(ci);
        QString devId;
        QVERIFY(reg.addDevice(dev, &devId).isOk());

        const QString filePath = dir.filePath(QStringLiteral("sample.bin"));
        {
            QFile f(filePath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("data");
        }

        NullTrayAdapter adapter;
        TrayController tray(&controller, &reg, &conn, &adapter, dir.path());
        tray.initialize();

        QVERIFY(controller.enqueueFileTransfer(devId, filePath));
        QVERIFY(controller.hasActiveTransfers());
        QVERIFY(adapter.lastState().hasActiveTransfer);
        QCOMPARE(adapter.lastState().visualStatus, TrayVisualStatus::ActiveTransfer);

        // When user explicitly enables minimizeToTrayOnClose, minimizing must NOT cancel active transfer
        tray.setMinimizeToTrayOnClose(true);
        QSignalSpy hideSpy(&tray, &TrayController::hideMainWindowRequested);
        QCOMPARE(tray.handleMainWindowCloseRequest(), false);
        QCOMPARE(hideSpy.count(), 1);
        QVERIFY(controller.hasActiveTransfers());

        // Requesting full quit while transfer is active MUST be blocked
        QSignalSpy blockedSpy(&tray, &TrayController::quitBlockedByActiveTransfer);
        QSignalSpy quitSpy(&tray, &TrayController::fullQuitReady);
        QCOMPARE(tray.requestFullQuit(), false);
        QCOMPARE(blockedSpy.count(), 1);
        QCOMPARE(quitSpy.count(), 0);

        // Explicit cancelTransfersAndQuit cancels safely and then emits fullQuitReady
        QCOMPARE(tray.cancelTransfersAndQuit(), true);
        QVERIFY(!controller.hasActiveTransfers());
        QCOMPARE(quitSpy.count(), 1);
    }

    // 8, 9, 10, 18. Profil değiştirme, Bildirim Merkezi açma, Ana pencere göster/gizle (tek örnek)
    void testMenuActionsProfileAndWindowReuse()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController controller(&reg, &conn);
        NullTrayAdapter adapter;
        TrayController tray(&controller, &reg, &conn, &adapter, dir.path());
        tray.initialize();

        // Profile switch via tray menu goes through NotificationService
        adapter.simulateMenuAction(QStringLiteral("profile_dnd"));
        QCOMPARE(controller.activeNotificationProfile(), QStringLiteral("do_not_disturb"));
        adapter.simulateMenuAction(QStringLiteral("profile_silent"));
        QCOMPARE(controller.activeNotificationProfile(), QStringLiteral("silent"));
        adapter.simulateMenuAction(QStringLiteral("profile_normal"));
        QCOMPARE(controller.activeNotificationProfile(), QStringLiteral("normal"));

        // Open Notification Center
        QSignalSpy notifSpy(&tray, &TrayController::openNotificationsRequested);
        adapter.simulateMenuAction(QStringLiteral("open_notifications"));
        QCOMPARE(notifSpy.count(), 1);

        // Hide and show main window reuses single window signal
        QSignalSpy hideSpy(&tray, &TrayController::hideMainWindowRequested);
        QSignalSpy showSpy(&tray, &TrayController::showMainWindowRequested);
        adapter.simulateMenuAction(QStringLiteral("hide_main"));
        QVERIFY(!tray.mainWindowVisible());
        QCOMPARE(hideSpy.count(), 1);

        adapter.simulateMenuAction(QStringLiteral("show_main"));
        QVERIFY(tray.mainWindowVisible());
        QCOMPARE(showSpy.count(), 1);
    }

    // 11, 12, 13. Pencere kapatma -> tepsi, bağlantılar devam, tam çıkışta temiz kapanış
    void testCloseToTrayVsFullQuit()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController controller(&reg, &conn);
        NullTrayAdapter adapter;
        TrayController tray(&controller, &reg, &conn, &adapter, dir.path());
        tray.initialize();

        // Default is minimizeToTrayOnClose == false (normal window close performs full quit)
        QVERIFY(!tray.minimizeToTrayOnClose());

        // When user explicitly enables minimizeToTrayOnClose, close hides to tray
        tray.setMinimizeToTrayOnClose(true);
        QSignalSpy quitSpy(&tray, &TrayController::fullQuitReady);
        QCOMPARE(tray.handleMainWindowCloseRequest(), false);
        QVERIFY(!tray.mainWindowVisible());
        QCOMPARE(quitSpy.count(), 0);
        // Tray remains registered and active in background
        QVERIFY(tray.isTrayRegistered());

        // Full quit shuts down cleanly and unregisters tray
        QCOMPARE(tray.requestFullQuit(), true);
        QCOMPARE(quitSpy.count(), 1);
        QVERIFY(!tray.isTrayRegistered());
    }

    // 17. D-Bus servis kaybı ve yeniden kayıt
    void testWatcherLossAndReconnectResyncsState()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController controller(&reg, &conn);
        NullTrayAdapter adapter;
        TrayController tray(&controller, &reg, &conn, &adapter, dir.path());
        tray.initialize();

        const int updatesBefore = adapter.stateUpdateCount();
        adapter.simulateWatcherLostAndRestored();
        QVERIFY(adapter.stateUpdateCount() > updatesBefore);
    }

    // 20. Profil ve ayarların yeniden başlatmada korunması (ayrı tray_settings.json)
    void testTraySettingsPersistenceSeparateFromNotificationPolicy()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        {
            TraySettingsStore store(dir.path());
            TraySettings s;
            s.startMinimizedToTray = true;
            s.minimizeToTrayOnClose = false;
            s.showStatusIndicators = false;
            s.showUnreadBadge = false;
            QVERIFY(store.save(s));
            QVERIFY(QFile::exists(store.settingsFilePath()));
            QVERIFY(store.settingsFilePath().endsWith(QStringLiteral("tray_settings.json")));
        }

        {
            TraySettingsStore store(dir.path());
            TraySettings loaded;
            QVERIFY(store.load(loaded));
            QCOMPARE(loaded.startMinimizedToTray, true);
            QCOMPARE(loaded.minimizeToTrayOnClose, false);
            QCOMPARE(loaded.showStatusIndicators, false);
            QCOMPARE(loaded.showUnreadBadge, false);
        }
    }
};

QTEST_MAIN(DeviceCenterTrayTest)
#include "DeviceCenterTrayTest.moc"
