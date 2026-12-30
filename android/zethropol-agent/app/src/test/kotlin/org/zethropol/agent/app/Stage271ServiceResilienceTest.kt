package org.zethropol.agent.app

import com.google.protobuf.ByteString
import okhttp3.WebSocketListener
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.notifications.NotificationForwardingManager
import org.zethropol.agent.app.notifications.RawAndroidNotification
import org.zethropol.agent.app.service.AgentConnectionSnapshot
import org.zethropol.agent.app.service.AgentConnectionState
import org.zethropol.agent.app.service.AgentFailureKind
import org.zethropol.agent.app.service.NetworkTransitionTracker
import org.zethropol.agent.app.service.PersistentConnectionManager
import org.zethropol.agent.app.service.PowerStateHint
import org.zethropol.agent.app.telemetry.DeviceInfoProvider
import org.zethropol.agent.app.telemetry.DeviceInfoSyncManager
import org.zethropol.agent.app.telemetry.RawDeviceInfo
import org.zethropol.agent.core.AgentCapabilities
import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.CapabilityPolicy
import org.zethropol.agent.persistence.InMemoryPairedDesktopRepository
import org.zethropol.agent.persistence.PairedDesktopRecord
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.proto.pairing.v1.AuthDirection
import org.zethropol.agent.proto.pairing.v1.AuthReadyAck
import org.zethropol.agent.proto.pairing.v1.PairingEnvelope
import org.zethropol.agent.proto.pairing.v1.SessionAuthAck
import org.zethropol.agent.proto.pairing.v1.SessionHello
import org.zethropol.agent.protocol.CanonicalEncoding
import org.zethropol.agent.security.AgentCrypto
import org.zethropol.agent.security.IdentityKeyStore
import java.security.KeyPair
import java.security.KeyPairGenerator
import java.security.Signature
import java.security.spec.ECGenParameterSpec
import java.util.concurrent.atomic.AtomicInteger
import java.util.concurrent.atomic.AtomicLong
import java.util.concurrent.atomic.AtomicReference

/**
 * Stage 2.7.1 service / battery resilience tests (JVM, no Android framework):
 * stale-socket isolation, persisted user stop, network transitions, reconnect de-duplication,
 * system suspension, DeviceInfo throttling/de-duplication, and notification de-duplication.
 */
class Stage271ServiceResilienceTest {

    private class TestKeyStore : IdentityKeyStore {
        private val keys = HashMap<String, KeyPair>()
        override fun ensureKeyPair(alias: String): AgentResult<ByteArray> {
            val kp = keys.getOrPut(alias) {
                KeyPairGenerator.getInstance("EC").apply { initialize(ECGenParameterSpec("secp256r1")) }.generateKeyPair()
            }
            return AgentResult.Success(kp.public.encoded)
        }
        override fun getPublicKeySpkiDer(alias: String): AgentResult<ByteArray> = ensureKeyPair(alias)
        override fun signSha256Ecdsa(alias: String, rawMessage: ByteArray): AgentResult<ByteArray> {
            val kp = keys[alias] ?: return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Missing key"))
            val sig = Signature.getInstance("SHA256withECDSA").apply {
                initSign(kp.private)
                update(rawMessage)
            }.sign()
            return AgentResult.Success(sig)
        }
        override fun deleteKeyPair(alias: String): AgentResult<Unit> {
            keys.remove(alias)
            return AgentResult.Success(Unit)
        }
    }

    private val srvId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
    private val srv2Id = DeviceId.requireValid("33333333-3333-4333-8333-333333333333")
    private val cliId = DeviceId.requireValid("22222222-2222-4222-8222-222222222222")
    private val pin = ByteArray(32) { 0x33 }
    private val ep = "127.0.0.1:4433"

    private inner class Harness(
        userStoppedInitially: Boolean = false,
        capMask: Long = 0L,
        clock: () -> Long = { System.currentTimeMillis() },
        networkMinIntervalMs: Long = 2_000L
    ) {
        val repo = InMemoryPairedDesktopRepository()
        val srvKs = TestKeyStore()
        val cliKs = TestKeyStore()
        val record: PairedDesktopRecord
        val listeners = mutableListOf<WebSocketListener>()
        val handles = mutableListOf<FakeHandle>()
        val sent = mutableListOf<PairingEnvelope>()
        val userFlagWrites = mutableListOf<Boolean>()
        val snapshots = mutableListOf<AgentConnectionSnapshot>()
        val mgr: PersistentConnectionManager
        private val msgId = AtomicInteger(0)
        private val srvNonceRef = AtomicReference<ByteArray?>(null)
        private val cliNonceRef = AtomicReference<ByteArray?>(null)
        private val connIdRef = AtomicReference<ByteArray?>(null)

        inner class FakeHandle : PersistentConnectionManager.WebSocketHandle {
            val closeCount = AtomicInteger(0)
            override fun send(bytes: ByteArray): Boolean {
                sent.add(PairingEnvelope.parseFrom(bytes))
                return true
            }
            override fun close(code: Int, reason: String) {
                closeCount.incrementAndGet()
            }
        }

        init {
            val srvPub = srvKs.ensureKeyPair("srv").getOrNull()!!
            cliKs.ensureKeyPair("cli")
            record = PairedDesktopRecord(
                serverDeviceId = srvId,
                serverPubKeySpkiDer = srvPub,
                serverCertSha256Pin = pin,
                trustState = TrustState.TRUSTED,
                permissionsActive = true,
                capabilityPolicy = CapabilityPolicy(0L, capMask)
            )
            repo.upsert(record)
            mgr = PersistentConnectionManager(
                repository = repo,
                keyStore = cliKs,
                localKeyAlias = "cli",
                clientDeviceIdProvider = { cliId },
                endpointProvider = { ep },
                onStateChanged = { snapshots.add(it) },
                webSocketStarter = { _, _, l ->
                    listeners.add(l)
                    val h = FakeHandle()
                    handles.add(h)
                    h
                },
                userDisconnectedInitial = userStoppedInitially,
                onUserDisconnectedChanged = { userFlagWrites.add(it) },
                nowMs = clock,
                networkReconnectMinIntervalMs = networkMinIntervalMs
            )
        }

        /** Drives a full handshake on the current connection; returns conn_session_id. */
        fun authenticate(nonceSeed: Byte): ByteArray {
            sent.clear()
            msgId.set(0)
            mgr.onTransportOpened(record, ep, msgId)
            val srvNonce = ByteArray(32) { nonceSeed }
            mgr.handleIncomingFrame(
                PairingEnvelope.newBuilder().setProtocolVersion(1).setServerMsgId(1)
                    .setSessionHello(
                        SessionHello.newBuilder()
                            .setServerDeviceId(srvId.value)
                            .setServerConnNonce(ByteString.copyFrom(srvNonce))
                            .build()
                    ).build().toByteArray(),
                record, ep, cliId, msgId, srvNonceRef, cliNonceRef, connIdRef
            )
            val cliNonce = cliNonceRef.get()!!
            val (connHash, connId) = mgr.sessionManager.computeConnHashAndSessionId(pin, srvId, cliId, srvNonce, cliNonce)
            val srvSig = srvKs.signSha256Ecdsa("srv", CanonicalEncoding.buildSessionAuthServerSigInput(connHash)).getOrNull()!!
            mgr.handleIncomingFrame(
                PairingEnvelope.newBuilder().setProtocolVersion(1).setServerMsgId(2)
                    .setSessionAuthAck(
                        SessionAuthAck.newBuilder()
                            .setConnSessionId(ByteString.copyFrom(connId))
                            .setServerSignatureDer(ByteString.copyFrom(srvSig))
                            .build()
                    ).build().toByteArray(),
                record, ep, cliId, msgId, srvNonceRef, cliNonceRef, connIdRef
            )
            val authReq = sent.last { it.hasAuthReadyRequest() }.authReadyRequest
            val digest = AgentCrypto.sha256(
                CanonicalEncoding.buildAuthReadyRequestBytes(
                    connSessionId = connId,
                    direction = AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP.number,
                    requestId = authReq.requestId,
                    senderDeviceId = cliId,
                    receiverDeviceId = srvId,
                    requestedCapabilities = authReq.requestedCapabilities
                )
            )
            mgr.handleIncomingFrame(
                PairingEnvelope.newBuilder().setProtocolVersion(1).setServerMsgId(3)
                    .setAuthReadyAck(
                        AuthReadyAck.newBuilder()
                            .setDirection(AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP)
                            .setConnSessionId(ByteString.copyFrom(connId))
                            .setRequestId(authReq.requestId)
                            .setRequestDigest(ByteString.copyFrom(digest))
                            .setResponderDeviceId(srvId.value)
                            .setPeerDeviceId(cliId.value)
                            .setGrantedCapabilities(authReq.requestedCapabilities)
                            .setReady(true)
                            .build()
                    ).build().toByteArray(),
                record, ep, cliId, msgId, srvNonceRef, cliNonceRef, connIdRef
            )
            assertEquals(AgentConnectionState.CONNECTED, mgr.currentSnapshot.state)
            return connId
        }
    }

    private fun fakeWs(): okhttp3.WebSocket = okhttp3.OkHttpClient().newWebSocket(
        okhttp3.Request.Builder().url("ws://127.0.0.1:1/").build(),
        object : WebSocketListener() {}
    ).also { it.cancel() }

    // ---------------------------------------------------------------- pure helpers

    @Test
    fun networkTrackerIgnoresLossOfNonDefaultNetworkAndDetectsRealSwitch() {
        val t = NetworkTransitionTracker()
        assertEquals(NetworkTransitionTracker.Transition.FIRST_AVAILABLE, t.onAvailable("wifi"))
        assertEquals(NetworkTransitionTracker.Transition.SAME_NETWORK, t.onAvailable("wifi"))
        // A secondary network disappearing must not tear down the session.
        assertFalse(t.onLost("cellular"))
        assertEquals(NetworkTransitionTracker.Transition.SWITCHED, t.onAvailable("cellular"))
        assertFalse(t.onLost("wifi")) // stale loss of the previous default
        assertTrue(t.onLost("cellular")) // loss of the current default
        assertEquals(NetworkTransitionTracker.Transition.FIRST_AVAILABLE, t.onAvailable("wifi"))
    }

    @Test
    fun powerHintAnnotatesOnlyDisconnectedStatesAndNeverDuplicates() {
        val base = "Ağ kesildi; bağlantı bekleniyor..."
        val doze = PowerStateHint.annotate(base, AgentConnectionState.RECONNECTING, powerSaveMode = true, deviceIdleMode = true)
        assertTrue(doze.contains("Doze"))
        assertEquals(doze, PowerStateHint.annotate(doze, AgentConnectionState.RECONNECTING, true, true))
        assertTrue(PowerStateHint.annotate(base, AgentConnectionState.DISCONNECTED, true, false).contains("Pil tasarrufu"))
        assertEquals(base, PowerStateHint.annotate(base, AgentConnectionState.DISCONNECTED, false, false))
        assertEquals("ok", PowerStateHint.annotate("ok", AgentConnectionState.CONNECTED, true, true))
    }

    // ---------------------------------------------------------------- connection manager

    @Test
    fun repeatedStartRequestsCreateOnlyOneWebSocket() {
        val h = Harness()
        repeat(5) { h.mgr.startOrReconnectIfTrusted() }
        h.mgr.reconnectIfDisconnected()
        assertEquals(1, h.handles.size)
        h.mgr.shutdown()
    }

    @Test
    fun staleSocketCallbacksNeverAffectTheNewConnection() {
        val h = Harness()
        h.mgr.startOrReconnectIfTrusted()
        val oldListener = h.listeners.last()
        h.mgr.disconnectByUser()
        assertEquals(1, h.handles[0].closeCount.get())
        h.mgr.resumeAutoReconnect()
        assertEquals(2, h.handles.size)
        assertEquals(AgentConnectionState.CONNECTING, h.mgr.currentSnapshot.state)

        // OkHttp delivers onClosed/onFailure for the socket we closed; they must be ignored.
        val ws = fakeWs()
        oldListener.onClosed(ws, 1000, "user_disconnected")
        oldListener.onFailure(ws, java.io.IOException("closed"), null)

        assertEquals(AgentConnectionState.CONNECTING, h.mgr.currentSnapshot.state)
        assertEquals(2, h.handles.size) // no duplicate socket / reconnect storm
        assertEquals(0, h.handles[1].closeCount.get())
        h.mgr.shutdown()
    }

    @Test
    fun userStopIsPersistedAndSurvivesServiceRestart() {
        val first = Harness()
        first.mgr.startOrReconnectIfTrusted()
        first.mgr.disconnectByUser()
        assertEquals(listOf(true), first.userFlagWrites)
        assertEquals(AgentFailureKind.USER_STOPPED, first.mgr.currentSnapshot.failureKind)
        first.mgr.shutdown()

        // Simulated process/service restart (START_STICKY null intent): flag restored from storage.
        val restarted = Harness(userStoppedInitially = true)
        restarted.mgr.startOrReconnectIfTrusted()
        restarted.mgr.onNetworkAvailable()
        restarted.mgr.reconnectIfDisconnected()
        restarted.mgr.onDefaultNetworkChanged()
        assertEquals(0, restarted.handles.size)

        // Explicit resume clears the persisted flag and connects once.
        restarted.mgr.resumeAutoReconnect()
        assertEquals(listOf(false), restarted.userFlagWrites)
        assertEquals(1, restarted.handles.size)
        restarted.mgr.shutdown()
    }

    @Test
    fun trustAndRoomRecordsSurviveServiceRestartAndStopCycles() {
        val h = Harness(capMask = AgentCapabilities.CAP_NOTIFICATIONS_BIT)
        h.mgr.startOrReconnectIfTrusted()
        h.mgr.disconnectByUser()
        h.mgr.resumeAutoReconnect()
        h.mgr.suspendBySystem("sys")
        h.mgr.shutdown()
        val rec = h.repo.findByDeviceId(srvId)!!
        assertEquals(TrustState.TRUSTED, rec.trustState)
        assertTrue(rec.permissionsActive)
        assertEquals(AgentCapabilities.CAP_NOTIFICATIONS_BIT, rec.capabilityPolicy.androidToDesktopMask)

        // A new manager (restarted service) over the same repository reconnects without re-pairing.
        val restarted = PersistentConnectionManager(
            repository = h.repo,
            keyStore = h.cliKs,
            localKeyAlias = "cli",
            clientDeviceIdProvider = { cliId },
            endpointProvider = { ep },
            onStateChanged = {},
            webSocketStarter = { _, _, _ ->
                object : PersistentConnectionManager.WebSocketHandle {
                    override fun send(bytes: ByteArray) = true
                    override fun close(code: Int, reason: String) {}
                }
            }
        )
        restarted.startOrReconnectIfTrusted()
        assertEquals(AgentConnectionState.CONNECTING, restarted.currentSnapshot.state)
        restarted.shutdown()
    }

    @Test
    fun networkLossThenReturnReconnectsExactlyOnceWithoutDuplicateSockets() {
        val clock = AtomicLong(1_000_000L)
        val h = Harness(clock = { clock.get() })
        h.mgr.onNetworkAvailable() // initial connect
        assertEquals(1, h.handles.size)

        h.mgr.onNetworkLost()
        assertEquals(AgentConnectionState.RECONNECTING, h.mgr.currentSnapshot.state)
        assertEquals(AgentFailureKind.NETWORK_LOST, h.mgr.currentSnapshot.failureKind)
        assertEquals(1, h.handles[0].closeCount.get())

        clock.addAndGet(10_000L)
        h.mgr.onNetworkAvailable()
        h.mgr.onNetworkAvailable() // duplicate callback while connecting
        assertEquals(2, h.handles.size)
        h.mgr.shutdown()
    }

    @Test
    fun flappingNetworkIsRateLimitedInsteadOfStormingReconnects() {
        val clock = AtomicLong(1_000_000L)
        val h = Harness(clock = { clock.get() }, networkMinIntervalMs = 60_000L)
        h.mgr.onNetworkAvailable()
        assertEquals(1, h.handles.size)
        repeat(5) {
            h.mgr.onNetworkLost()
            clock.addAndGet(500L)
            h.mgr.onNetworkAvailable() // too early -> deferred, not immediate
        }
        assertEquals(1, h.handles.size)
        h.mgr.shutdown()
    }

    @Test
    fun defaultNetworkSwitchDropsStaleSocketAndReconnectsOnce() {
        val clock = AtomicLong(1_000_000L)
        val h = Harness(clock = { clock.get() })
        h.mgr.startOrReconnectIfTrusted()
        val oldListener = h.listeners.last()
        assertEquals(1, h.handles.size)

        h.mgr.onDefaultNetworkChanged()
        assertEquals(1, h.handles[0].closeCount.get())
        assertEquals(2, h.handles.size)

        // late callbacks of the dropped socket are ignored
        oldListener.onFailure(fakeWs(), java.io.IOException("reset"), null)
        assertEquals(2, h.handles.size)
        assertEquals(AgentConnectionState.CONNECTING, h.mgr.currentSnapshot.state)
        h.mgr.shutdown()
    }

    @Test
    fun systemSuspensionIsNotAFailureNorAUserStop() {
        val h = Harness()
        h.mgr.startOrReconnectIfTrusted()
        h.mgr.suspendBySystem("Android veri senkronizasyonu süre sınırına ulaştı")
        assertEquals(AgentConnectionState.DISCONNECTED, h.mgr.currentSnapshot.state)
        assertEquals(AgentFailureKind.SYSTEM_SUSPENDED, h.mgr.currentSnapshot.failureKind)
        assertTrue(h.userFlagWrites.isEmpty())
        assertFalse(h.mgr.isUserDisconnected())
        assertEquals(1, h.handles.size) // no reconnect scheduled
        h.mgr.shutdown()
        // shutdown after suspension must keep the distinguishing status
        assertEquals(AgentFailureKind.SYSTEM_SUSPENDED, h.mgr.currentSnapshot.failureKind)
    }

    @Test
    fun trustRevocationTeardownDoesNotMarkUserStopAndHonoursOtherTrustedDesktops() {
        val h = Harness()
        h.mgr.startOrReconnectIfTrusted()
        val srv2Pub = h.srvKs.ensureKeyPair("srv2").getOrNull()!!
        // revoke desktop 1, keep desktop 2 trusted
        h.repo.revokeTrust(srvId)
        h.repo.upsert(
            PairedDesktopRecord(
                serverDeviceId = srv2Id,
                serverPubKeySpkiDer = srv2Pub,
                serverCertSha256Pin = pin,
                trustState = TrustState.TRUSTED,
                permissionsActive = true,
                capabilityPolicy = CapabilityPolicy(0L, 0L)
            )
        )
        h.mgr.disconnectForTrustRevocation()
        assertTrue(h.userFlagWrites.isEmpty())
        assertEquals(1, h.handles[0].closeCount.get())
        assertEquals(TrustState.REVOKED, h.repo.findByDeviceId(srvId)!!.trustState)
        assertEquals(TrustState.TRUSTED, h.repo.findByDeviceId(srv2Id)!!.trustState)
        h.mgr.shutdown()
    }

    @Test
    fun reconnectIfDisconnectedRecoversAfterDozeWithoutDuplicates() {
        val h = Harness()
        h.mgr.startOrReconnectIfTrusted()
        h.mgr.onNetworkLost()
        assertEquals(1, h.handles.size)
        h.mgr.reconnectIfDisconnected()
        h.mgr.reconnectIfDisconnected()
        assertEquals(2, h.handles.size)
        h.mgr.shutdown()
    }

    @Test
    fun activeTransferResumeHookStillFiresOnConnectionLoss() {
        val h = Harness()
        val lost = AtomicInteger(0)
        h.mgr.onConnectionLostCallback = { lost.incrementAndGet() }
        h.mgr.startOrReconnectIfTrusted()
        h.mgr.onNetworkLost()
        h.mgr.onDefaultNetworkChanged() // not connecting -> routed through onNetworkAvailable
        assertTrue(lost.get() >= 1) // AndroidTransferEngine.onConnectionLost() -> PAUSED_DISCONNECTED
        h.mgr.shutdown()
    }

    // ---------------------------------------------------------------- DeviceInfo / notifications

    @Test
    fun deviceInfoIsThrottledAndNotDuplicatedOnRepeatedConnectedPublish() {
        val clock = AtomicLong(1_000_000L)
        val h = Harness(capMask = AgentCapabilities.CAP_DEVICE_INFO_BIT)
        h.mgr.startOrReconnectIfTrusted()
        val connId = h.authenticate(0x11)

        var info = RawDeviceInfo(
            manufacturer = "Samsung", model = "SM-A045F", androidVersion = "14", androidApiLevel = 34,
            batteryPercent = 80, batteryChargingKnown = true, batteryCharging = false,
            storageTotalBytes = 64_000_000_000L, storageAvailableBytes = 20_000_000_000L, networkType = "wifi"
        )
        val sync = DeviceInfoSyncManager(
            repository = h.repo,
            sessionManager = h.mgr.sessionManager,
            provider = object : DeviceInfoProvider { override fun collect() = info },
            sendPairingEnvelopeBytes = { h.mgr.sendPairingEnvelopeBytes(it) },
            clientMsgIdProvider = { h.mgr.nextClientMsgId() },
            clockMsProvider = { clock.get() },
            periodicIntervalMs = 0L,
            minNonForcedIntervalMs = 60_000L
        )
        h.sent.clear()
        sync.onSessionConnected()
        sync.onSessionConnected() // repeated CONNECTED publish on the same session
        sync.onSessionConnected()
        assertEquals(1, h.sent.count { it.hasDeviceInfoEnvelope() })
        assertTrue(h.sent.last { it.hasDeviceInfoEnvelope() }.deviceInfoEnvelope.connSessionId.toByteArray().contentEquals(connId))

        // chatty battery callbacks within the throttle window are suppressed
        info = info.copy(batteryPercent = 79)
        clock.addAndGet(5_000L)
        assertFalse(sync.sendSnapshotIfAllowed(force = false))
        info = info.copy(batteryPercent = 78)
        clock.addAndGet(10_000L)
        assertFalse(sync.sendSnapshotIfAllowed(force = false))
        assertEquals(1, h.sent.count { it.hasDeviceInfoEnvelope() })

        // after the window a changed snapshot is sent; forced requests always bypass the throttle
        clock.addAndGet(60_000L)
        assertTrue(sync.sendSnapshotIfAllowed(force = false))
        assertEquals(2, h.sent.count { it.hasDeviceInfoEnvelope() })
        assertTrue(sync.sendSnapshotIfAllowed(force = true))
        assertEquals(3, h.sent.count { it.hasDeviceInfoEnvelope() })

        sync.shutdown()
        h.mgr.shutdown()
    }

    @Test
    fun notificationsAreNotDuplicatedAndSensitiveOnesStayFiltered() {
        val h = Harness(capMask = AgentCapabilities.CAP_NOTIFICATIONS_BIT)
        h.mgr.startOrReconnectIfTrusted()
        h.authenticate(0x21)
        val fwd = NotificationForwardingManager(
            repository = h.repo,
            sessionManager = h.mgr.sessionManager,
            isSystemListenerEnabled = { true },
            activeNotificationsProvider = { emptyList() },
            sendPairingEnvelopeBytes = { h.mgr.sendPairingEnvelopeBytes(it) },
            clientMsgIdProvider = { h.mgr.nextClientMsgId() }
        )
        h.sent.clear()
        val normal = RawAndroidNotification(
            notificationKey = "0|com.chat|1", packageName = "com.chat", appName = "Chat",
            title = "Ali", text = "Merhaba", visibility = RawAndroidNotification.VISIBILITY_PUBLIC
        )
        assertTrue(fwd.onNotificationPosted(normal))
        assertFalse(fwd.onNotificationPosted(normal)) // identical re-post (e.g. service restart sync) deduplicated
        val otp = normal.copy(notificationKey = "0|com.sms|2", packageName = "com.sms", appName = "SMS",
            title = "Banka", text = "Doğrulama kodu 123456")
        assertFalse(fwd.onNotificationPosted(otp))
        val secret = normal.copy(notificationKey = "0|com.x|3", visibility = RawAndroidNotification.VISIBILITY_SECRET)
        assertFalse(fwd.onNotificationPosted(secret))
        assertEquals(1, h.sent.count { it.hasNotificationEnvelope() })
        fwd.shutdown()
        h.mgr.shutdown()
    }

    @Test
    fun failureKindsAreDistinguishable() {
        val h = Harness()
        h.mgr.startOrReconnectIfTrusted()
        val ws = fakeWs()
        h.listeners.last().onFailure(ws, java.io.IOException("x"), null)
        assertEquals(AgentConnectionState.RECONNECTING, h.mgr.currentSnapshot.state)
        assertEquals(AgentFailureKind.TRANSPORT, h.mgr.currentSnapshot.failureKind)
        h.mgr.disconnectByUser()
        assertEquals(AgentFailureKind.USER_STOPPED, h.mgr.currentSnapshot.failureKind)
        assertNotNull(h.mgr.currentSnapshot.detail)
        assertNull(null)
        h.mgr.shutdown()
    }
}
