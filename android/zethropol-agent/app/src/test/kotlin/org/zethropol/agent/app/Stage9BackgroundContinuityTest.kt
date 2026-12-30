package org.zethropol.agent.app

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.service.BootStartDecision
import org.zethropol.agent.app.service.ConnectionKeepAliveMode
import org.zethropol.agent.app.service.DeviceVendorFamily
import org.zethropol.agent.app.service.ReconnectTimingPolicy
import org.zethropol.agent.app.service.VendorPowerProfile

class Stage9BackgroundContinuityTest {

    @Test
    fun bootStartDecisionRespectsUserStopAndTrustedRequirement() {
        // Explicit USER_STOPPED must always block boot auto-start
        assertFalse(BootStartDecision.shouldAutoStartOnBoot(autoStartEnabled = true, userStopped = true, hasTrustedDesktop = true))
        // Disabled auto-start blocks boot start
        assertFalse(BootStartDecision.shouldAutoStartOnBoot(autoStartEnabled = false, userStopped = false, hasTrustedDesktop = true))
        // No trusted desktop -> do not start idle foreground service
        assertFalse(BootStartDecision.shouldAutoStartOnBoot(autoStartEnabled = true, userStopped = false, hasTrustedDesktop = false))
        // Only starts when all 3 conditions hold
        assertTrue(BootStartDecision.shouldAutoStartOnBoot(autoStartEnabled = true, userStopped = false, hasTrustedDesktop = true))
    }

    @Test
    fun reconnectTimingPolicyAdaptsToModeAndPowerSaveWithoutExceedingCap() {
        // Persistent mode reconnects faster than Normal mode
        val normal0 = ReconnectTimingPolicy.nextDelayMs(ConnectionKeepAliveMode.NORMAL, 0, powerSaveMode = false, deviceIdleMode = false)
        val persist0 = ReconnectTimingPolicy.nextDelayMs(ConnectionKeepAliveMode.PERSISTENT, 0, powerSaveMode = false, deviceIdleMode = false)
        assertTrue(persist0 < normal0)

        // Power save doubles Normal delay, while Persistent keeps aggressive timing
        val normalPowerSave = ReconnectTimingPolicy.nextDelayMs(ConnectionKeepAliveMode.NORMAL, 0, powerSaveMode = true, deviceIdleMode = false)
        assertEquals(normal0 * 2, normalPowerSave)
        val persistPowerSave = ReconnectTimingPolicy.nextDelayMs(ConnectionKeepAliveMode.PERSISTENT, 0, powerSaveMode = true, deviceIdleMode = false)
        assertEquals(persist0, persistPowerSave)

        // High attempt counts stay bounded by mode max
        val normalMax = ReconnectTimingPolicy.nextDelayMs(ConnectionKeepAliveMode.NORMAL, 99, powerSaveMode = true, deviceIdleMode = true)
        assertEquals(60_000L, normalMax)
        val persistMax = ReconnectTimingPolicy.nextDelayMs(ConnectionKeepAliveMode.PERSISTENT, 99, powerSaveMode = true, deviceIdleMode = true)
        assertEquals(20_000L, persistMax)
    }

    @Test
    fun vendorPowerProfileDetectsSamsungOneUiAndHuaweiEmuiAndGeneric() {
        val samsung = VendorPowerProfile.detect("samsung", "SM-A045F")
        assertEquals(DeviceVendorFamily.SAMSUNG_ONE_UI, samsung.family)
        assertTrue(samsung.checklistStepsTr.isNotEmpty())

        val huawei = VendorPowerProfile.detect("HUAWEI", "AGR-W09")
        assertEquals(DeviceVendorFamily.HUAWEI_EMUI, huawei.family)
        assertTrue(huawei.checklistStepsTr.any { it.contains("Uygulama Başlatma") })

        val generic = VendorPowerProfile.detect("Google", "Pixel")
        assertEquals(DeviceVendorFamily.GENERIC, generic.family)
        assertTrue(generic.checklistStepsTr.isNotEmpty())
    }
}
