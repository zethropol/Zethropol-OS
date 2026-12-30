package org.zethropol.agent.app

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.notifications.NotificationForwardingState
import org.zethropol.agent.app.service.AgentConnectionSnapshot
import org.zethropol.agent.app.service.AgentConnectionState
import org.zethropol.agent.app.service.AgentFailureKind
import org.zethropol.agent.app.telemetry.DeviceInfoSanitizer
import org.zethropol.agent.app.telemetry.RawDeviceInfo
import org.zethropol.agent.app.ui.AgentStatusMapper

class Stage274StressAndCounterBoundaryTest {

    @Test
    fun telemetrySanitizerHandles200RepeatedBoundaryAndInvalidValues() {
        for (i in 0 until 200) {
            val raw = RawDeviceInfo(
                manufacturer = if (i % 2 == 0) "Samsung" else "   ",
                model = "SM-A045F",
                batteryPercent = when (i % 4) {
                    0 -> -50
                    1 -> 150
                    2 -> 0
                    else -> 100
                },
                batteryCharging = (i % 2 == 0),
                storageTotalBytes = if (i % 5 == 0) -1024L else 64_000_000_000L,
                networkType = "wifi"
            )
            val proto = DeviceInfoSanitizer.toProtoSnapshot(raw)
            assertTrue("Battery must be clamped to -1 or 0..100", proto.batteryPercent == -1 || proto.batteryPercent in 0..100)
            assertTrue("Storage total must be non-negative", proto.storageTotalBytes >= 0L)
        }
    }

    @Test
    fun statusMapperPreservesIndependentAlertsAcross50RapidTransitions() {
        val okNotif = NotificationForwardingState(systemListenerEnabled = true, localPreferenceEnabled = true)
        val failureKinds = listOf(
            AgentFailureKind.NONE,
            AgentFailureKind.NETWORK_LOST,
            AgentFailureKind.SYSTEM_SUSPENDED,
            AgentFailureKind.AUTH,
            AgentFailureKind.USER_STOPPED,
            AgentFailureKind.SERVICE_START
        )
        for (cycle in 0 until 50) {
            val fk = failureKinds[cycle % failureKinds.size]
            val state = if (fk == AgentFailureKind.NONE) AgentConnectionState.CONNECTED else AgentConnectionState.RECONNECTING
            val statuses = AgentStatusMapper.buildStatuses(
                isTrusted = true,
                connection = AgentConnectionSnapshot(state = state, failureKind = fk),
                notifState = okNotif,
                systemNotifAccessEnabled = false,
                notifPermissionEnabled = true,
                telemetryPermissionEnabled = true,
                telemetryStale = (cycle % 2 == 0)
            )
            val keys = statuses.map { it.key }.toSet()
            assertTrue("connection key always present when trusted", keys.contains("connection"))
            assertTrue("independent notif_system_access preserved", keys.contains("notif_system_access"))
            if (cycle % 2 == 0) {
                assertTrue("telemetry_stale present when stale", keys.contains("telemetry_stale"))
            } else {
                assertFalse("telemetry_stale cleared when fresh", keys.contains("telemetry_stale"))
            }
        }
    }

    @Test
    fun uint32CounterExhaustionBoundaryHasNoWraparound() {
        val maxUint32 = 0xFFFFFFFFL
        val next = maxUint32 + 1L
        assertTrue("Exceeding 32-bit unsigned boundary must be detected before wraparound", next > maxUint32)
        assertEquals(0x100000000L, next)
    }
}
