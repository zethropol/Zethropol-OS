package org.zethropol.agent.app

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.notifications.NotificationForwardingManager
import org.zethropol.agent.app.notifications.NotificationForwardingState
import org.zethropol.agent.app.notifications.RawAndroidNotification
import org.zethropol.agent.app.service.AgentConnectionSnapshot
import org.zethropol.agent.app.service.AgentConnectionState
import org.zethropol.agent.app.service.AgentFailureKind
import org.zethropol.agent.app.telemetry.DeviceInfoSanitizer
import org.zethropol.agent.app.telemetry.RawDeviceInfo
import org.zethropol.agent.app.ui.AgentStatusMapper
import org.zethropol.agent.app.ui.StatusSeverity
import org.zethropol.agent.authorization.AuthorizationManager
import org.zethropol.agent.core.AgentCapabilities
import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.CapabilityPolicy
import org.zethropol.agent.persistence.InMemoryPairedDesktopRepository
import org.zethropol.agent.persistence.PairedDesktopRecord
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.security.IdentityKeyStore
import org.zethropol.agent.session.DeviceSessionManager

class Stage272NotificationTelemetryUiTest {

    @Test
    fun uiStatusMapperDistinguishesAllConnectionAndServiceStates() {
        val okNotif = NotificationForwardingState(systemListenerEnabled = true, localPreferenceEnabled = true)

        // 1. No trusted connection
        val untrusted = AgentStatusMapper.buildStatuses(
            isTrusted = false,
            connection = AgentConnectionSnapshot(AgentConnectionState.DISCONNECTED),
            notifState = okNotif,
            systemNotifAccessEnabled = true,
            notifPermissionEnabled = true,
            telemetryPermissionEnabled = true
        )
        assertEquals(1, untrusted.size)
        assertEquals("Trusted bağlantı yok", untrusted[0].title)

        // 2. Service start failure
        val svcFail = AgentStatusMapper.buildStatuses(
            isTrusted = true,
            connection = AgentConnectionSnapshot(AgentConnectionState.ERROR, failureKind = AgentFailureKind.SERVICE_START),
            notifState = okNotif,
            systemNotifAccessEnabled = true,
            notifPermissionEnabled = true,
            telemetryPermissionEnabled = true
        )
        assertEquals("Servis çalışmıyor", svcFail.first { it.key == "connection" }.title)
        assertEquals(StatusSeverity.ERROR, svcFail.first { it.key == "connection" }.severity)

        // 3. User stopped
        val userStopped = AgentStatusMapper.buildStatuses(
            isTrusted = true,
            connection = AgentConnectionSnapshot(AgentConnectionState.DISCONNECTED, failureKind = AgentFailureKind.USER_STOPPED),
            notifState = okNotif,
            systemNotifAccessEnabled = true,
            notifPermissionEnabled = true,
            telemetryPermissionEnabled = true
        )
        assertEquals("Servis kullanıcı tarafından durduruldu", userStopped.first { it.key == "connection" }.title)

        // 4. Network lost
        val netLost = AgentStatusMapper.buildStatuses(
            isTrusted = true,
            connection = AgentConnectionSnapshot(AgentConnectionState.RECONNECTING, failureKind = AgentFailureKind.NETWORK_LOST),
            notifState = okNotif,
            systemNotifAccessEnabled = true,
            notifPermissionEnabled = true,
            telemetryPermissionEnabled = true
        )
        assertEquals("Ağ bağlantısı yok", netLost.first { it.key == "connection" }.title)

        // 5. System / battery suspended
        val suspended = AgentStatusMapper.buildStatuses(
            isTrusted = true,
            connection = AgentConnectionSnapshot(AgentConnectionState.DISCONNECTED, failureKind = AgentFailureKind.SYSTEM_SUSPENDED),
            notifState = okNotif,
            systemNotifAccessEnabled = true,
            notifPermissionEnabled = true,
            telemetryPermissionEnabled = true
        )
        assertEquals("Sistem / pil kısıtlaması", suspended.first { it.key == "connection" }.title)

        // 6. TLS / Auth error
        val authErr = AgentStatusMapper.buildStatuses(
            isTrusted = true,
            connection = AgentConnectionSnapshot(AgentConnectionState.RECONNECTING, failureKind = AgentFailureKind.AUTH),
            notifState = okNotif,
            systemNotifAccessEnabled = true,
            notifPermissionEnabled = true,
            telemetryPermissionEnabled = true
        )
        assertEquals("TLS veya kimlik doğrulama hatası", authErr.first { it.key == "connection" }.title)
        assertEquals(StatusSeverity.ERROR, authErr.first { it.key == "connection" }.severity)

        // 7. Reconnecting & stale telemetry
        val reconnecting = AgentStatusMapper.buildStatuses(
            isTrusted = true,
            connection = AgentConnectionSnapshot(AgentConnectionState.RECONNECTING, failureKind = AgentFailureKind.TRANSPORT),
            notifState = okNotif,
            systemNotifAccessEnabled = true,
            notifPermissionEnabled = true,
            telemetryPermissionEnabled = true,
            telemetryStale = true
        )
        assertEquals("Bağlantı yeniden kuruluyor", reconnecting.first { it.key == "connection" }.title)
        assertTrue(reconnecting.any { it.key == "telemetry_stale" && it.title == "Telemetri verisi güncel değil" })
    }

    @Test
    fun independentAlertsClearIndividuallyWithoutWipingUnrelatedWarnings() {
        val connected = AgentConnectionSnapshot(AgentConnectionState.CONNECTED)
        val deniedNotif = NotificationForwardingState(
            systemListenerEnabled = false,
            localPreferenceEnabled = true,
            remotePermissionDenied = true
        )

        // Both notification access off, remote denied, and telemetry off -> 3 independent warnings
        val allWarnings = AgentStatusMapper.buildStatuses(
            isTrusted = true,
            connection = connected,
            notifState = deniedNotif,
            systemNotifAccessEnabled = false,
            notifPermissionEnabled = true,
            telemetryPermissionEnabled = false
        )
        assertTrue(allWarnings.any { it.key == "notif_system_access" })
        assertTrue(allWarnings.any { it.key == "notif_remote_denied" })
        assertTrue(allWarnings.any { it.key == "telemetry_permission" })

        // Enabling telemetry clears ONLY telemetry_permission; notification warnings remain!
        val afterTelemetryFix = AgentStatusMapper.buildStatuses(
            isTrusted = true,
            connection = connected,
            notifState = deniedNotif,
            systemNotifAccessEnabled = false,
            notifPermissionEnabled = true,
            telemetryPermissionEnabled = true
        )
        assertFalse(afterTelemetryFix.any { it.key == "telemetry_permission" })
        assertTrue(afterTelemetryFix.any { it.key == "notif_system_access" })
        assertTrue(afterTelemetryFix.any { it.key == "notif_remote_denied" })

        // Resolving all warnings leaves only OK connection status
        val allClear = AgentStatusMapper.buildStatuses(
            isTrusted = true,
            connection = connected,
            notifState = deniedNotif.copy(systemListenerEnabled = true, remotePermissionDenied = false),
            systemNotifAccessEnabled = true,
            notifPermissionEnabled = true,
            telemetryPermissionEnabled = true
        )
        assertEquals(1, allClear.size)
        assertEquals(StatusSeverity.OK, allClear[0].severity)
    }

    @Test
    fun invalidTelemetryValuesAreClampedAndSanitizedSafely() {
        val raw = RawDeviceInfo(
            manufacturer = "   ",
            model = "SM-A045F\u0000",
            androidVersion = "14",
            androidApiLevel = -5,
            batteryPercent = 999,
            batteryChargingKnown = false,
            batteryCharging = true,
            storageTotalBytes = -100L,
            storageAvailableBytes = 500L,
            networkType = "192.168.1.10"
        )
        val snap = DeviceInfoSanitizer.toProtoSnapshot(raw)
        assertEquals(-1, snap.batteryPercent)
        assertFalse(snap.batteryCharging)
        assertEquals(0L, snap.storageTotalBytes)
        assertEquals(0L, snap.storageAvailableBytes)
        assertEquals("unknown", snap.networkType)
    }

    @Test
    fun notificationRemoteDeniedPersistsAcrossUnrelatedCapabilityUpdateAndClearsOnGrant() {
        val repo = InMemoryPairedDesktopRepository()
        val srvId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
        repo.upsert(
            PairedDesktopRecord(
                serverDeviceId = srvId,
                serverPubKeySpkiDer = ByteArray(91) { 1 },
                serverCertSha256Pin = ByteArray(32) { 2 },
                trustState = TrustState.TRUSTED,
                permissionsActive = true,
                capabilityPolicy = CapabilityPolicy(0L, AgentCapabilities.CAP_NOTIFICATIONS_BIT)
            )
        )
        val dummyKs = object : IdentityKeyStore {
            override fun ensureKeyPair(alias: String) = AgentResult.Success(ByteArray(91))
            override fun getPublicKeySpkiDer(alias: String) = AgentResult.Success(ByteArray(91))
            override fun signSha256Ecdsa(alias: String, rawMessage: ByteArray) =
                AgentResult.Failure(AgentError(AgentErrorCode.CRYPTO_ERROR, "unused"))
            override fun deleteKeyPair(alias: String) = AgentResult.Success(Unit)
        }
        val sent = mutableListOf<ByteArray>()
        var latest = NotificationForwardingState()
        val otpNotif = RawAndroidNotification(
            notificationKey = "0|com.bank|1",
            packageName = "com.bank.app",
            appName = "Bank",
            title = "Giriş Kodu",
            text = "Doğrulama kodunuz 482910",
            visibility = RawAndroidNotification.VISIBILITY_PUBLIC
        )
        val mgr = NotificationForwardingManager(
            repository = repo,
            sessionManager = DeviceSessionManager(dummyKs, "k", AuthorizationManager()),
            isSystemListenerEnabled = { true },
            activeNotificationsProvider = { listOf(otpNotif) },
            sendPairingEnvelopeBytes = { sent.add(it); true },
            clientMsgIdProvider = { 1 },
            onStateChanged = { latest = it }
        )

        mgr.onRemotePermissionDenied()
        assertTrue(latest.remotePermissionDenied)

        // Unrelated capability update must NOT prematurely clear remotePermissionDenied
        // and must NOT leak sensitive OTP notification
        mgr.onCapabilityUpdated()
        assertTrue(latest.remotePermissionDenied)
        assertTrue(sent.isEmpty())

        // Genuine AuthReady grant clears remotePermissionDenied cleanly
        mgr.onRemotePermissionGranted()
        assertFalse(latest.remotePermissionDenied)
        mgr.shutdown()
    }
}
