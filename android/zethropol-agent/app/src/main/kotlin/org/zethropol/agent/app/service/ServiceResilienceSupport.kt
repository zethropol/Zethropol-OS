package org.zethropol.agent.app.service

/**
 * Pure (Android-framework free) helpers used by AgentForegroundService so the lifecycle
 * decisions can be unit-tested without Robolectric.
 */

/**
 * Tracks the system default network so that losing a *non-default* network (e.g. cellular while
 * Wi-Fi stays default) never tears down a healthy session, while a real default-network switch
 * (Wi-Fi <-> cellular/Tailscale) is detected exactly once.
 */
class NetworkTransitionTracker {
    enum class Transition { FIRST_AVAILABLE, SAME_NETWORK, SWITCHED }

    private val lock = Any()
    private var current: Any? = null

    fun onAvailable(networkId: Any): Transition = synchronized(lock) {
        val prev = current
        current = networkId
        when {
            prev == null -> Transition.FIRST_AVAILABLE
            prev == networkId -> Transition.SAME_NETWORK
            else -> Transition.SWITCHED
        }
    }

    /** @return true only when the lost network is the current default network. */
    fun onLost(networkId: Any): Boolean = synchronized(lock) {
        if (current == networkId) {
            current = null
            true
        } else {
            false
        }
    }

    fun clear() = synchronized(lock) { current = null }
}

/**
 * Adds battery/Doze context to a *disconnected* status text so power-management induced
 * disconnects are not presented as plain connection failures.
 */
object PowerStateHint {
    fun annotate(
        detail: String,
        state: AgentConnectionState,
        powerSaveMode: Boolean,
        deviceIdleMode: Boolean
    ): String {
        if (state != AgentConnectionState.DISCONNECTED && state != AgentConnectionState.RECONNECTING) {
            return detail
        }
        val hint = when {
            deviceIdleMode -> " (Doze etkin: sistem arka plan ağını kısıtlıyor olabilir)"
            powerSaveMode -> " (Pil tasarrufu etkin: arka plan ağı kısıtlanıyor olabilir)"
            else -> return detail
        }
        return if (detail.contains(hint)) detail else detail + hint
    }
}
