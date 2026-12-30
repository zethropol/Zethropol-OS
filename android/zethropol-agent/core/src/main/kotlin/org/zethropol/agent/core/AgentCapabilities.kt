package org.zethropol.agent.core

/**
 * Centralized capability bitmask constants shared across Room persistence,
 * AuthorizationManager, AuthReady / CapabilityRevokedNotice, and UI toggles.
 *
 * All capabilities default to 0 (disabled) on new pairings and legacy records.
 */
object AgentCapabilities {
    const val CAP_FILE_TRANSFER_BIT: Long = 0x01L
    const val CAP_NOTIFICATIONS_BIT: Long = 0x02L
    const val CAP_DEVICE_INFO_BIT: Long = 0x04L
    const val CAP_APP_MANAGEMENT_BIT: Long = 0x08L
    const val CAP_REMOTE_CONTROL_BIT: Long = 0x10L

    fun hasCapability(mask: Long, bit: Long): Boolean = (mask and bit) == bit

    fun withCapability(mask: Long, bit: Long, enabled: Boolean): Long =
        if (enabled) (mask or bit) else (mask and bit.inv())
}
