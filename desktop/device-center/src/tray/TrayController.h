#pragma once

#include "tray/ITrayAdapter.h"
#include "tray/TraySettingsStore.h"
#include "tray/TrayTypes.h"

#include <QObject>

namespace zethropol::devicecenter {

class DeviceCenterController;
class DeviceRegistry;
class ConnectionManager;

class TrayController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool minimizeToTrayOnClose READ minimizeToTrayOnClose WRITE setMinimizeToTrayOnClose NOTIFY settingsChanged)
    Q_PROPERTY(bool startMinimizedToTray READ startMinimizedToTray WRITE setStartMinimizedToTray NOTIFY settingsChanged)
    Q_PROPERTY(bool showStatusIndicators READ showStatusIndicators WRITE setShowStatusIndicators NOTIFY settingsChanged)
    Q_PROPERTY(bool showUnreadBadge READ showUnreadBadge WRITE setShowUnreadBadge NOTIFY settingsChanged)
    Q_PROPERTY(bool mainWindowVisible READ mainWindowVisible WRITE setMainWindowVisible NOTIFY mainWindowVisibleChanged)
    Q_PROPERTY(bool trayRegistered READ isTrayRegistered NOTIFY trayRegistrationChanged)

public:
    explicit TrayController(DeviceCenterController *controller,
                            DeviceRegistry *registry,
                            ConnectionManager *connectionManager,
                            ITrayAdapter *adapter,
                            const QString &storageDir = QString(),
                            QObject *parent = nullptr);

    bool initialize();
    void shutdown();

    [[nodiscard]] bool isTrayRegistered() const;
    [[nodiscard]] const TraySettings &settings() const noexcept { return m_settings; }
    [[nodiscard]] const TrayStateSnapshot &currentState() const noexcept { return m_lastState; }
    [[nodiscard]] const QList<TrayMenuItem> &currentMenu() const noexcept { return m_lastMenu; }

    [[nodiscard]] bool minimizeToTrayOnClose() const noexcept { return m_settings.minimizeToTrayOnClose; }
    void setMinimizeToTrayOnClose(bool enabled);

    [[nodiscard]] bool startMinimizedToTray() const noexcept { return m_settings.startMinimizedToTray; }
    void setStartMinimizedToTray(bool enabled);

    [[nodiscard]] bool showStatusIndicators() const noexcept { return m_settings.showStatusIndicators; }
    void setShowStatusIndicators(bool enabled);

    [[nodiscard]] bool showUnreadBadge() const noexcept { return m_settings.showUnreadBadge; }
    void setShowUnreadBadge(bool enabled);

    [[nodiscard]] bool mainWindowVisible() const noexcept { return m_mainWindowVisible; }
    void setMainWindowVisible(bool visible);

    // Window & lifecycle actions
    Q_INVOKABLE bool handleMainWindowCloseRequest();
    Q_INVOKABLE void requestShowMainWindow();
    Q_INVOKABLE void requestHideMainWindow();
    Q_INVOKABLE bool requestFullQuit();
    Q_INVOKABLE bool cancelTransfersAndQuit();

    void handleMenuAction(const QString &actionId);
    void syncNow();

signals:
    void settingsChanged();
    void mainWindowVisibleChanged();
    void trayRegistrationChanged();
    void showMainWindowRequested();
    void hideMainWindowRequested();
    void openNotificationsRequested();
    void openTransfersRequested();
    void openSettingsRequested();
    void openDeviceDetailRequested(const QString &deviceId);
    void quitBlockedByActiveTransfer();
    void fullQuitReady();

private:
    TrayStateSnapshot buildStateSnapshot() const;
    QList<TrayMenuItem> buildMenuItems() const;
    void performCleanShutdown();

    DeviceCenterController *m_controller = nullptr;
    DeviceRegistry *m_registry = nullptr;
    ConnectionManager *m_connectionManager = nullptr;
    ITrayAdapter *m_adapter = nullptr;
    TraySettingsStore m_settingsStore;
    TraySettings m_settings;
    TrayStateSnapshot m_lastState;
    QList<TrayMenuItem> m_lastMenu;
    bool m_mainWindowVisible = true;
    bool m_hasSyncedOnce = false;
    bool m_shutdownDone = false;
};

} // namespace zethropol::devicecenter
