#include "tray/NullTrayAdapter.h"

namespace zethropol::devicecenter {

NullTrayAdapter::NullTrayAdapter(QObject *parent)
    : ITrayAdapter(parent)
{
}

bool NullTrayAdapter::initialize()
{
    m_initialized = true;
    emit registrationChanged(true);
    return true;
}

void NullTrayAdapter::shutdown()
{
    if (!m_initialized) return;
    m_initialized = false;
    emit registrationChanged(false);
}

void NullTrayAdapter::updateState(const TrayStateSnapshot &state)
{
    m_lastState = state;
    ++m_stateUpdateCount;
}

void NullTrayAdapter::updateMenu(const QList<TrayMenuItem> &items)
{
    m_lastMenu = items;
    ++m_menuUpdateCount;
}

void NullTrayAdapter::simulateActivate()
{
    if (m_initialized) {
        emit activateRequested();
    }
}

void NullTrayAdapter::simulateMenuAction(const QString &actionId)
{
    if (m_initialized) {
        emit menuActionTriggered(actionId);
    }
}

void NullTrayAdapter::simulateWatcherLostAndRestored()
{
    if (!m_initialized) return;
    emit registrationChanged(false);
    emit registrationChanged(true);
    emit watcherReconnected();
}

} // namespace zethropol::devicecenter
