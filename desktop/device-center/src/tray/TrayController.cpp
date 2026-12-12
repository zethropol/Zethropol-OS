#include "tray/TrayController.h"

#include "core/DeviceRegistry.h"
#include "transports/ConnectionManager.h"
#include "ui/DeviceCenterController.h"

namespace zethropol::devicecenter {

TrayController::TrayController(DeviceCenterController *controller,
                               DeviceRegistry *registry,
                               ConnectionManager *connectionManager,
                               ITrayAdapter *adapter,
                               const QString &storageDir,
                               QObject *parent)
    : QObject(parent)
    , m_controller(controller)
    , m_registry(registry)
    , m_connectionManager(connectionManager)
    , m_adapter(adapter)
    , m_settingsStore(storageDir.isEmpty() && registry ? registry->store().baseDir() : storageDir)
{
    m_settingsStore.load(m_settings);

    if (m_controller) {
        connect(m_controller, &DeviceCenterController::notificationsChanged, this, &TrayController::syncNow);
        connect(m_controller, &DeviceCenterController::notificationPolicyChanged, this, &TrayController::syncNow);
        connect(m_controller, &DeviceCenterController::transfersChanged, this, &TrayController::syncNow);
        connect(m_controller, &DeviceCenterController::stateChanged, this, &TrayController::syncNow);
        connect(m_controller, &DeviceCenterController::lastErrorChanged, this, &TrayController::syncNow);
    }
    if (m_connectionManager) {
        connect(m_connectionManager, &ConnectionManager::connectionStatusChanged,
                this, [this](const QString &, TransportType, ConnectionState) { syncNow(); });
    }
    if (m_adapter) {
        connect(m_adapter, &ITrayAdapter::activateRequested, this, [this]() {
            if (m_mainWindowVisible) {
                requestHideMainWindow();
            } else {
                requestShowMainWindow();
            }
        });
        connect(m_adapter, &ITrayAdapter::menuActionTriggered, this, &TrayController::handleMenuAction);
        connect(m_adapter, &ITrayAdapter::registrationChanged, this, [this](bool) {
            emit trayRegistrationChanged();
        });
        connect(m_adapter, &ITrayAdapter::watcherReconnected, this, [this]() {
            m_hasSyncedOnce = false;
            syncNow();
        });
    }
}

bool TrayController::initialize()
{
    bool ok = false;
    if (m_adapter) {
        ok = m_adapter->initialize();
    }
    syncNow();
    return ok;
}

void TrayController::shutdown()
{
    if (m_adapter) {
        m_adapter->shutdown();
    }
}

bool TrayController::isTrayRegistered() const
{
    return m_adapter && m_adapter->isRegistered();
}

void TrayController::setMinimizeToTrayOnClose(bool enabled)
{
    if (m_settings.minimizeToTrayOnClose == enabled) return;
    m_settings.minimizeToTrayOnClose = enabled;
    m_settingsStore.save(m_settings);
    emit settingsChanged();
}

void TrayController::setStartMinimizedToTray(bool enabled)
{
    if (m_settings.startMinimizedToTray == enabled) return;
    m_settings.startMinimizedToTray = enabled;
    m_settingsStore.save(m_settings);
    emit settingsChanged();
}

void TrayController::setShowStatusIndicators(bool enabled)
{
    if (m_settings.showStatusIndicators == enabled) return;
    m_settings.showStatusIndicators = enabled;
    m_settingsStore.save(m_settings);
    emit settingsChanged();
    syncNow();
}

void TrayController::setShowUnreadBadge(bool enabled)
{
    if (m_settings.showUnreadBadge == enabled) return;
    m_settings.showUnreadBadge = enabled;
    m_settingsStore.save(m_settings);
    emit settingsChanged();
    syncNow();
}

void TrayController::setMainWindowVisible(bool visible)
{
    if (m_mainWindowVisible == visible) return;
    m_mainWindowVisible = visible;
    emit mainWindowVisibleChanged();
    syncNow();
}

bool TrayController::handleMainWindowCloseRequest()
{
    if (m_settings.minimizeToTrayOnClose) {
        // Minimize main window to tray; background services, connections, and TransferWindow stay alive.
        requestHideMainWindow();
        return false;
    }
    return requestFullQuit();
}

void TrayController::requestShowMainWindow()
{
    setMainWindowVisible(true);
    emit showMainWindowRequested();
}

void TrayController::requestHideMainWindow()
{
    setMainWindowVisible(false);
    emit hideMainWindowRequested();
}

bool TrayController::requestFullQuit()
{
    if (m_controller && m_controller->hasActiveTransfers()) {
        emit quitBlockedByActiveTransfer();
        return false;
    }
    performCleanShutdown();
    return true;
}

bool TrayController::cancelTransfersAndQuit()
{
    if (m_controller) {
        m_controller->cancelAllTransfers();
        if (m_controller->hasActiveTransfers()) {
            // Safe cancel has not completed yet; do NOT force quit.
            return false;
        }
    }
    performCleanShutdown();
    return true;
}

void TrayController::performCleanShutdown()
{
    if (m_shutdownDone) return;
    m_shutdownDone = true;
    if (m_connectionManager) {
        m_connectionManager->cancelAll();
    }
    if (m_controller && m_controller->performanceManager()) {
        m_controller->performanceManager()->cancelAll();
    }
    if (m_controller && m_controller->clipboardSyncManager()) {
        m_controller->clipboardSyncManager()->cancelAll();
    }
    if (m_controller) {
        m_controller->stopAgentServer();
    }
    shutdown();
    emit fullQuitReady();
}

void TrayController::handleMenuAction(const QString &actionId)
{
    if (actionId == QLatin1String("show_main")) {
        requestShowMainWindow();
    } else if (actionId == QLatin1String("hide_main")) {
        requestHideMainWindow();
    } else if (actionId == QLatin1String("open_notifications")) {
        requestShowMainWindow();
        emit openNotificationsRequested();
    } else if (actionId == QLatin1String("open_transfers")) {
        emit openTransfersRequested();
    } else if (actionId == QLatin1String("open_settings")) {
        requestShowMainWindow();
        emit openSettingsRequested();
    } else if (actionId == QLatin1String("profile_normal")) {
        if (m_controller) m_controller->setNotificationProfile(QStringLiteral("normal"));
    } else if (actionId == QLatin1String("profile_silent")) {
        if (m_controller) m_controller->setNotificationProfile(QStringLiteral("silent"));
    } else if (actionId == QLatin1String("profile_dnd")) {
        if (m_controller) m_controller->setNotificationProfile(QStringLiteral("do_not_disturb"));
    } else if (actionId == QLatin1String("quit_app")) {
        requestFullQuit();
    } else if (actionId.startsWith(QLatin1String("device:"))) {
        const QString devId = actionId.mid(7);
        if (!devId.isEmpty()) {
            if (m_controller) m_controller->setFocusedDeviceId(devId);
            requestShowMainWindow();
            emit openDeviceDetailRequested(devId);
        }
    }
}

TrayStateSnapshot TrayController::buildStateSnapshot() const
{
    TrayStateSnapshot s;
    s.mainWindowVisible = m_mainWindowVisible;
    if (m_controller) {
        s.unreadCount = m_controller->unreadNotificationCount();
        s.criticalCount = m_controller->criticalNotificationCount();
        s.hasCritical = m_controller->hasCriticalNotifications();
        s.hasActiveTransfer = m_controller->hasActiveTransfers();
        s.hasConnectionError = !m_controller->lastError().isEmpty();
        s.activeProfile = m_controller->activeNotificationProfile();
    }

    if (m_settings.showUnreadBadge) {
        s.badgeText = formatTrayBadge(s.unreadCount, s.hasCritical);
    }

    if (m_settings.showStatusIndicators) {
        if (s.hasCritical) {
            s.visualStatus = TrayVisualStatus::Critical;
        } else if (s.hasActiveTransfer) {
            s.visualStatus = TrayVisualStatus::ActiveTransfer;
        } else if (s.hasConnectionError) {
            s.visualStatus = TrayVisualStatus::Error;
        } else if (s.unreadCount > 0) {
            s.visualStatus = TrayVisualStatus::Unread;
        } else {
            s.visualStatus = TrayVisualStatus::Normal;
        }
    }

    if (s.hasCritical) {
        s.tooltipSubtitle = QStringLiteral("%1 kritik bildirim").arg(s.criticalCount);
    } else if (s.hasActiveTransfer) {
        s.tooltipSubtitle = QStringLiteral("Aktif dosya aktarımı sürüyor");
    } else if (s.unreadCount > 0) {
        s.tooltipSubtitle = QStringLiteral("%1 okunmamış bildirim").arg(s.unreadCount);
    } else {
        s.tooltipSubtitle = QStringLiteral("Hazır");
    }

    return s;
}

QList<TrayMenuItem> TrayController::buildMenuItems() const
{
    QList<TrayMenuItem> items;

    // 1. Cihazlar
    if (m_registry) {
        const auto devices = m_registry->devices();
        for (const auto &d : devices) {
            const bool connected = m_connectionManager
                && m_connectionManager->deviceConnectionState(d.deviceId) == ConnectionState::Connected;
            TrayMenuItem devItem;
            devItem.id = QStringLiteral("device:%1").arg(d.deviceId);
            devItem.label = QStringLiteral("%1 (%2)")
                .arg(d.displayName, connected ? QStringLiteral("Bağlı") : QStringLiteral("Çevrimdışı"));
            devItem.section = QStringLiteral("devices");
            items.append(devItem);
        }
    }

    // 2. Bildirimler
    const int unread = m_controller ? m_controller->unreadNotificationCount() : 0;
    const int crit = m_controller ? m_controller->criticalNotificationCount() : 0;
    TrayMenuItem notifItem;
    notifItem.id = QStringLiteral("open_notifications");
    notifItem.label = crit > 0
        ? QStringLiteral("Bildirim Merkezi (%1 okunmamış, %2 kritik)").arg(unread).arg(crit)
        : QStringLiteral("Bildirim Merkezi (%1 okunmamış)").arg(unread);
    notifItem.section = QStringLiteral("notifications");
    items.append(notifItem);

    // 3. Aktarım
    const bool hasTransfer = m_controller && m_controller->hasActiveTransfers();
    TrayMenuItem transferItem;
    transferItem.id = QStringLiteral("open_transfers");
    transferItem.label = hasTransfer
        ? QStringLiteral("Aktarım Merkezi (Aktif aktarım sürüyor)")
        : QStringLiteral("Aktarım Merkezi");
    transferItem.section = QStringLiteral("transfer");
    items.append(transferItem);

    // 4. Profil
    const QString prof = m_controller ? m_controller->activeNotificationProfile() : QStringLiteral("normal");
    auto makeProfItem = [&](const QString &id, const QString &label, const QString &key) {
        TrayMenuItem p;
        p.id = id;
        p.label = label;
        p.checkable = true;
        p.checked = (prof == key);
        p.section = QStringLiteral("profile");
        return p;
    };
    items.append(makeProfItem(QStringLiteral("profile_normal"), QStringLiteral("Profil: Normal"), QStringLiteral("normal")));
    items.append(makeProfItem(QStringLiteral("profile_silent"), QStringLiteral("Profil: Silent"), QStringLiteral("silent")));
    items.append(makeProfItem(QStringLiteral("profile_dnd"), QStringLiteral("Profil: Do Not Disturb"), QStringLiteral("do_not_disturb")));

    // 5. Kısayollar
    TrayMenuItem showItem;
    showItem.id = QStringLiteral("show_main");
    showItem.label = QStringLiteral("Ana Pencereyi Göster");
    showItem.enabled = !m_mainWindowVisible;
    showItem.section = QStringLiteral("shortcuts");
    items.append(showItem);

    TrayMenuItem hideItem;
    hideItem.id = QStringLiteral("hide_main");
    hideItem.label = QStringLiteral("Ana Pencereyi Gizle");
    hideItem.enabled = m_mainWindowVisible;
    hideItem.section = QStringLiteral("shortcuts");
    items.append(hideItem);

    TrayMenuItem settingsItem;
    settingsItem.id = QStringLiteral("open_settings");
    settingsItem.label = QStringLiteral("Ayarlar");
    settingsItem.section = QStringLiteral("shortcuts");
    items.append(settingsItem);

    // 6. Tam Çıkış
    TrayMenuItem quitItem;
    quitItem.id = QStringLiteral("quit_app");
    quitItem.label = QStringLiteral("Uygulamadan Çık");
    quitItem.section = QStringLiteral("quit");
    items.append(quitItem);

    return items;
}

void TrayController::syncNow()
{
    if (!m_adapter) return;
    const TrayStateSnapshot nextState = buildStateSnapshot();
    if (!m_hasSyncedOnce || !(nextState == m_lastState)) {
        m_lastState = nextState;
        m_adapter->updateState(m_lastState);
    }

    const QList<TrayMenuItem> nextMenu = buildMenuItems();
    if (!m_hasSyncedOnce || !(nextMenu == m_lastMenu)) {
        m_lastMenu = nextMenu;
        m_adapter->updateMenu(m_lastMenu);
    }
    m_hasSyncedOnce = true;
}

} // namespace zethropol::devicecenter
