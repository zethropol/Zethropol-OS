#pragma once

#include "tray/ITrayAdapter.h"

namespace zethropol::devicecenter {

class NullTrayAdapter : public ITrayAdapter {
    Q_OBJECT
public:
    explicit NullTrayAdapter(QObject *parent = nullptr);

    bool initialize() override;
    void shutdown() override;

    [[nodiscard]] bool isAvailable() const override { return m_initialized; }
    [[nodiscard]] bool isRegistered() const override { return m_initialized; }
    [[nodiscard]] QString backendName() const override { return QStringLiteral("null"); }

    void updateState(const TrayStateSnapshot &state) override;
    void updateMenu(const QList<TrayMenuItem> &items) override;

    // Inspection helpers for headless tests
    [[nodiscard]] const TrayStateSnapshot &lastState() const noexcept { return m_lastState; }
    [[nodiscard]] const QList<TrayMenuItem> &lastMenu() const noexcept { return m_lastMenu; }
    [[nodiscard]] int stateUpdateCount() const noexcept { return m_stateUpdateCount; }
    [[nodiscard]] int menuUpdateCount() const noexcept { return m_menuUpdateCount; }

    void simulateActivate();
    void simulateMenuAction(const QString &actionId);
    void simulateWatcherLostAndRestored();

private:
    bool m_initialized = false;
    TrayStateSnapshot m_lastState;
    QList<TrayMenuItem> m_lastMenu;
    int m_stateUpdateCount = 0;
    int m_menuUpdateCount = 0;
};

} // namespace zethropol::devicecenter
