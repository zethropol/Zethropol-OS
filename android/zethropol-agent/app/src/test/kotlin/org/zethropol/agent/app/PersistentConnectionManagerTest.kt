package org.zethropol.agent.app

import com.google.protobuf.ByteString
import okhttp3.WebSocketListener
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.security.ClientDeviceIdentityStore
import org.zethropol.agent.app.security.DeviceNameProvider
import org.zethropol.agent.app.service.AgentConnectionState
import org.zethropol.agent.app.service.AgentConnectionStateHolder
import org.zethropol.agent.app.service.PersistentConnectionManager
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

class PersistentConnectionManagerTest {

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

    private fun buildRecord(
        trustState: TrustState,
        serverPubSpki: ByteArray,
        serverId: DeviceId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
    ): PairedDesktopRecord = PairedDesktopRecord(
        serverDeviceId = serverId,
        serverPubKeySpkiDer = serverPubSpki,
        serverCertSha256Pin = ByteArray(32) { 0x5A },
        trustState = trustState,
        permissionsActive = trustState == TrustState.TRUSTED,
        capabilityPolicy = CapabilityPolicy(desktopToAndroidMask = 0x3fL, androidToDesktopMask = 0x3fL)
    )

    @Test
    fun untrustedAndPendingDevicesAreNeverAutoConnected() {
        val srvKs = TestKeyStore()
        val cliKs = TestKeyStore()
        val srvPub = srvKs.ensureKeyPair("srv").getOrNull()!!
        val repo = InMemoryPairedDesktopRepository()
        repo.upsert(buildRecord(TrustState.PENDING_TRUST, srvPub))

        val startCount = AtomicInteger(0)
        val mgr = PersistentConnectionManager(
            repository = repo,
            keyStore = cliKs,
            clientDeviceIdProvider = { DeviceId.requireValid("22222222-2222-4222-8222-222222222222") },
            endpointProvider = { "192.168.1.105:48921" },
            webSocketStarter = { _, _, _ ->
                startCount.incrementAndGet()
                object : PersistentConnectionManager.WebSocketHandle {
                    override fun send(bytes: ByteArray) = true
                    override fun close(code: Int, reason: String) {}
                }
            }
        )

        mgr.startOrReconnectIfTrusted()
        assertEquals(0, startCount.get())
        assertEquals(AgentConnectionState.DISCONNECTED, mgr.currentSnapshot.state)
        mgr.shutdown()
    }

    @Test
    fun trustedSessionHelloAuthAndAuthReadyFlowWithFreshConnSessionIdOnReconnect() {
        val srvKs = TestKeyStore()
        val cliKs = TestKeyStore()
        val srvPub = srvKs.ensureKeyPair("srv").getOrNull()!!
        cliKs.ensureKeyPair("zethropol_agent_identity_p256")
        val srvId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
        val cliId = DeviceId.requireValid("22222222-2222-4222-8222-222222222222")
        val record = buildRecord(TrustState.TRUSTED, srvPub, srvId)
        val repo = InMemoryPairedDesktopRepository().apply { upsert(record) }

        val startCount = AtomicInteger(0)
        val sentFrames = ArrayList<PairingEnvelope>()
        var activeListener: WebSocketListener? = null

        val mgr = PersistentConnectionManager(
            repository = repo,
            keyStore = cliKs,
            clientDeviceIdProvider = { cliId },
            endpointProvider = { "192.168.1.105:48921" },
            webSocketStarter = { _, _, listener ->
                startCount.incrementAndGet()
                activeListener = listener
                object : PersistentConnectionManager.WebSocketHandle {
                    override fun send(bytes: ByteArray): Boolean {
                        sentFrames.add(PairingEnvelope.parseFrom(bytes))
                        return true
                    }
                    override fun close(code: Int, reason: String) {}
                }
            }
        )

        // 1. Start connection & prevent parallel attempts
        mgr.startOrReconnectIfTrusted()
        mgr.startOrReconnectIfTrusted() // duplicate call must be ignored
        assertEquals(1, startCount.get())
        assertEquals(AgentConnectionState.CONNECTING, mgr.currentSnapshot.state)

        // Helper to drive a full server handshake on the current activeListener
        fun completeServerHandshake(srvNonceByte: Byte): ByteArray {
            sentFrames.clear()
            val msgIdCounter = AtomicInteger(0)
            val srvNonceRef = java.util.concurrent.atomic.AtomicReference<ByteArray?>(null)
            val cliNonceRef = java.util.concurrent.atomic.AtomicReference<ByteArray?>(null)
            val connIdRef = java.util.concurrent.atomic.AtomicReference<ByteArray?>(null)
            val ep = "192.168.1.105:48921"

            mgr.onTransportOpened(record, ep, msgIdCounter)
            assertEquals(AgentConnectionState.AUTHENTICATING, mgr.currentSnapshot.state)
            assertEquals(PairingEnvelope.PayloadCase.SESSION_HELLO, sentFrames.last().payloadCase)

            // Server sends SessionHello
            val srvNonce = ByteArray(32) { srvNonceByte }
            val srvHello = PairingEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setServerMsgId(1)
                .setSessionHello(
                    SessionHello.newBuilder()
                        .setServerDeviceId(srvId.value)
                        .setServerConnNonce(ByteString.copyFrom(srvNonce))
                        .build()
                ).build()
            mgr.handleIncomingFrame(srvHello.toByteArray(), record, ep, cliId, msgIdCounter, srvNonceRef, cliNonceRef, connIdRef)

            // Client must have sent SessionHelloAck + SessionAuth
            assertTrue(sentFrames.any { it.payloadCase == PairingEnvelope.PayloadCase.SESSION_HELLO_ACK })
            val authMsg = sentFrames.last { it.payloadCase == PairingEnvelope.PayloadCase.SESSION_AUTH }
            val connSessionId = authMsg.sessionAuth.connSessionId.toByteArray()
            assertEquals(16, connSessionId.size)

            // Must NOT be CONNECTED before AuthReadyAck
            assertEquals(AgentConnectionState.AUTHENTICATING, mgr.currentSnapshot.state)

            // Server verifies & sends SessionAuthAck
            val connHash = AgentCrypto.sha256(
                CanonicalEncoding.buildConnContext(1, record.serverCertSha256Pin, srvId, cliId, srvNonce, cliNonceRef.get()!!)
            )
            val srvSig = srvKs.signSha256Ecdsa("srv", CanonicalEncoding.buildSessionAuthServerSigInput(connHash)).getOrNull()!!
            val saAck = PairingEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setServerMsgId(2)
                .setSessionAuthAck(
                    SessionAuthAck.newBuilder()
                        .setConnSessionId(ByteString.copyFrom(connSessionId))
                        .setServerSignatureDer(ByteString.copyFrom(srvSig))
                        .build()
                ).build()
            mgr.handleIncomingFrame(saAck.toByteArray(), record, ep, cliId, msgIdCounter, srvNonceRef, cliNonceRef, connIdRef)

            // Still AUTHENTICATING until AuthReadyAck!
            assertEquals(AgentConnectionState.AUTHENTICATING, mgr.currentSnapshot.state)
            assertEquals(PairingEnvelope.PayloadCase.AUTH_READY_REQUEST, sentFrames.last().payloadCase)

            // Server sends AuthReadyAck(ready=true)
            val authReq = sentFrames.last().authReadyRequest
            val canonicalReq = org.zethropol.agent.protocol.CanonicalEncoding.buildAuthReadyRequestBytes(
                connSessionId = connSessionId,
                direction = authReq.direction.number,
                requestId = authReq.requestId,
                senderDeviceId = DeviceId.requireValid(authReq.senderDeviceId),
                receiverDeviceId = DeviceId.requireValid(authReq.receiverDeviceId),
                requestedCapabilities = authReq.requestedCapabilities
            )
            val digest = org.zethropol.agent.security.AgentCrypto.sha256(canonicalReq)
            val arAck = PairingEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setServerMsgId(3)
                .setAuthReadyAck(
                    AuthReadyAck.newBuilder()
                        .setDirection(AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP)
                        .setConnSessionId(ByteString.copyFrom(connSessionId))
                        .setRequestId(authReq.requestId)
                        .setRequestDigest(ByteString.copyFrom(digest))
                        .setResponderDeviceId(srvId.value)
                        .setPeerDeviceId(cliId.value)
                        .setGrantedCapabilities(authReq.requestedCapabilities)
                        .setReady(true)
                        .build()
                ).build()
            mgr.handleIncomingFrame(arAck.toByteArray(), record, ep, cliId, msgIdCounter, srvNonceRef, cliNonceRef, connIdRef)
            assertEquals(AgentConnectionState.CONNECTED, mgr.currentSnapshot.state)
            assertEquals(AgentConnectionState.CONNECTED, AgentConnectionStateHolder.snapshot.value.state)
            assertNotNull(mgr.sessionManager.activeSession())
            return connSessionId
        }

        val firstConnSessionId = completeServerHandshake(0x11)

        // 2. Network loss invalidates session immediately
        mgr.onNetworkLost()
        assertNull(mgr.sessionManager.activeSession())
        assertEquals(AgentConnectionState.RECONNECTING, mgr.currentSnapshot.state)

        // 3. Network available triggers automatic reconnect with a brand new conn_session_id
        mgr.onNetworkAvailable()
        assertEquals(2, startCount.get())
        val secondConnSessionId = completeServerHandshake(0x22)
        assertFalse(firstConnSessionId.contentEquals(secondConnSessionId))

        // 4. Explicit user disconnect stops auto-reconnect
        mgr.disconnectByUser()
        assertEquals(AgentConnectionState.DISCONNECTED, mgr.currentSnapshot.state)
        assertNull(mgr.sessionManager.activeSession())
        mgr.onNetworkAvailable() // must NOT reconnect after explicit user disconnect
        assertEquals(2, startCount.get())

        // 5. Shutdown cleans up cleanly
        mgr.shutdown()
        assertEquals(AgentConnectionState.DISCONNECTED, mgr.currentSnapshot.state)
        assertNotEquals(0L, mgr.computeBackoffWithJitterMs(1))
        assertNotNull(activeListener)
    }

    @Test
    fun clientDeviceIdentityStoreIsStableAcrossRestartsAndConcurrentCalls() {
        var persisted: String? = null
        val first = ClientDeviceIdentityStore.resolveIdempotent({ persisted }, { persisted = it })
        val second = ClientDeviceIdentityStore.resolveIdempotent({ persisted }, { persisted = it })
        assertEquals(first, second)
        assertEquals(first.value, persisted)

        // Concurrent threads must all observe the exact same UUID
        val results = java.util.Collections.synchronizedSet(HashSet<String>())
        var concurrentStorage: String? = null
        val threads = (1..8).map {
            Thread {
                val id = ClientDeviceIdentityStore.resolveIdempotent(
                    readExisting = { concurrentStorage },
                    writeNew = { concurrentStorage = it }
                )
                results.add(id.value)
            }
        }
        threads.forEach { it.start() }
        threads.forEach { it.join() }
        assertEquals(1, results.size)
    }

    @Test
    fun deviceNameProviderFollowsFallbackOrderAndSanitizes() {
        // 1. User-configured system name wins
        assertEquals(
            "Samsung Galaxy A04s",
            DeviceNameProvider.resolveFromValues("  Samsung Galaxy A04s \n", "samsung", "SM-A047F")
        )
        // 2. Fallback to manufacturer + model when system name is blank
        assertEquals(
            "Samsung SM-A047F",
            DeviceNameProvider.resolveFromValues("   ", "samsung", "SM-A047F")
        )
        // 3. Deduplicates manufacturer prefix in model
        assertEquals(
            "Samsung Galaxy A04",
            DeviceNameProvider.resolveFromValues(null, "Samsung", "Samsung Galaxy A04")
        )
        // 4. Final fallback when all are null/blank
        assertEquals(
            DeviceNameProvider.DEFAULT_FALLBACK_NAME,
            DeviceNameProvider.resolveFromValues(null, "", "  ")
        )
    }
}
