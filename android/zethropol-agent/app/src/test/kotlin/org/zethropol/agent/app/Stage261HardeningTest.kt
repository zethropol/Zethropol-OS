package org.zethropol.agent.app

import com.google.protobuf.ByteString
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.notifications.NotificationForwardingManager
import org.zethropol.agent.app.notifications.NotificationForwardingState
import org.zethropol.agent.app.service.AgentConnectionState
import org.zethropol.agent.app.service.PersistentConnectionManager
import org.zethropol.agent.app.service.TrustRevocationController
import org.zethropol.agent.authorization.Direction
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
import org.zethropol.agent.proto.pairing.v1.CapabilityRevokedNotice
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
import java.util.concurrent.Executors
import java.util.concurrent.atomic.AtomicInteger
import java.util.concurrent.atomic.AtomicReference

/**
 * Stage 2.6.1 hardening regression tests:
 * - B-3: Per-device trust revocation consistency (repository + teardown + isolation)
 * - B-4: Post-auth server_msg_id monotonicity & reconnect counter reset
 * - B-5: AuthReadyAck responder/peer identity validation & applyCapabilityRevoked callback gating
 * - B-6: Notification remotePermissionDenied cleared on AuthReady re-grant
 */
class Stage261HardeningTest {

    private class TestKeyStore : IdentityKeyStore {
        private val keys = mutableMapOf<String, KeyPair>()
        override fun ensureKeyPair(alias: String): AgentResult<ByteArray> {
            val kp = keys.getOrPut(alias) {
                KeyPairGenerator.getInstance("EC").apply {
                    initialize(ECGenParameterSpec("secp256r1"))
                }.generateKeyPair()
            }
            return AgentResult.Success(kp.public.encoded)
        }

        override fun getPublicKeySpkiDer(alias: String): AgentResult<ByteArray> {
            val kp = keys[alias] ?: return AgentResult.Failure(AgentError(AgentErrorCode.CRYPTO_ERROR, "missing"))
            return AgentResult.Success(kp.public.encoded)
        }

        override fun signSha256Ecdsa(alias: String, data: ByteArray): AgentResult<ByteArray> {
            val kp = keys[alias] ?: return AgentResult.Failure(AgentError(AgentErrorCode.CRYPTO_ERROR, "missing"))
            val sig = Signature.getInstance("SHA256withECDSA").apply {
                initSign(kp.private)
                update(data)
            }.sign()
            return AgentResult.Success(sig)
        }

        override fun deleteKeyPair(alias: String): AgentResult<Unit> {
            keys.remove(alias)
            return AgentResult.Success(Unit)
        }
    }

    private val serverIdA = DeviceId.requireValid("aaaaaaaa-aaaa-4aaa-8aaa-aaaaaaaaaaaa")
    private val serverIdB = DeviceId.requireValid("bbbbbbbb-bbbb-4bbb-8bbb-bbbbbbbbbbbb")
    private val clientId = DeviceId.requireValid("cccccccc-cccc-4ccc-8ccc-cccccccccccc")
    private val serverPin = ByteArray(32) { 0x42 }

    @Test
    fun b3_trustRevocationRevokesOnlyTargetDesktopAndKeepsOtherTrustedDesktops() {
        val repo = InMemoryPairedDesktopRepository()
        val keyStore = TestKeyStore()
        keyStore.ensureKeyPair("srv_a")
        keyStore.ensureKeyPair("srv_b")

        repo.upsert(
            PairedDesktopRecord(
                serverDeviceId = serverIdA,
                serverPubKeySpkiDer = keyStore.getPublicKeySpkiDer("srv_a").getOrNull()!!,
                serverCertSha256Pin = serverPin,
                trustState = TrustState.TRUSTED,
                permissionsActive = true,
                capabilityPolicy = CapabilityPolicy(
                    desktopToAndroidMask = AgentCapabilities.CAP_FILE_TRANSFER_BIT,
                    androidToDesktopMask = AgentCapabilities.CAP_FILE_TRANSFER_BIT or AgentCapabilities.CAP_NOTIFICATIONS_BIT
                )
            )
        )
        repo.upsert(
            PairedDesktopRecord(
                serverDeviceId = serverIdB,
                serverPubKeySpkiDer = keyStore.getPublicKeySpkiDer("srv_b").getOrNull()!!,
                serverCertSha256Pin = serverPin,
                trustState = TrustState.TRUSTED,
                permissionsActive = true,
                capabilityPolicy = CapabilityPolicy(
                    desktopToAndroidMask = AgentCapabilities.CAP_FILE_TRANSFER_BIT,
                    androidToDesktopMask = AgentCapabilities.CAP_NOTIFICATIONS_BIT
                )
            )
        )

        val tornDown = mutableListOf<DeviceId>()
        val clearedEndpoints = mutableListOf<DeviceId>()
        val controller = TrustRevocationController(
            repository = repo,
            teardownSessionForDevice = { tornDown.add(it) },
            clearEndpointForDevice = { clearedEndpoints.add(it) }
        )

        // Invalid ID fails cleanly without touching repository
        assertTrue(controller.revokeDesktopTrust("not-a-uuid").isFailure)
        assertEquals(TrustState.TRUSTED, repo.findByDeviceId(serverIdA)?.trustState)
        assertTrue(tornDown.isEmpty())

        // Revoke desktop A
        val res = controller.revokeDesktopTrust(serverIdA.value)
        assertTrue(res.isSuccess)
        assertEquals(listOf(serverIdA), tornDown)
        assertEquals(listOf(serverIdA), clearedEndpoints)

        val recA = repo.findByDeviceId(serverIdA)!!
        assertEquals(TrustState.REVOKED, recA.trustState)
        assertFalse(recA.permissionsActive)
        assertEquals(0L, recA.capabilityPolicy.androidToDesktopMask)
        assertEquals(0L, recA.capabilityPolicy.desktopToAndroidMask)

        // Desktop B remains completely untouched
        val recB = repo.findByDeviceId(serverIdB)!!
        assertEquals(TrustState.TRUSTED, recB.trustState)
        assertTrue(recB.permissionsActive)
        assertEquals(AgentCapabilities.CAP_NOTIFICATIONS_BIT, recB.capabilityPolicy.androidToDesktopMask)
    }

    @Test
    fun b5_authReadyAckRejectsMismatchedResponderOrPeerIdentity() {
        val repo = InMemoryPairedDesktopRepository()
        val clientKs = TestKeyStore()
        val serverKs = TestKeyStore()
        clientKs.ensureKeyPair("cli_id")
        serverKs.ensureKeyPair("srv_id")

        val record = PairedDesktopRecord(
            serverDeviceId = serverIdA,
            serverPubKeySpkiDer = serverKs.getPublicKeySpkiDer("srv_id").getOrNull()!!,
            serverCertSha256Pin = serverPin,
            trustState = TrustState.TRUSTED,
            permissionsActive = true,
            capabilityPolicy = CapabilityPolicy(0L, AgentCapabilities.CAP_NOTIFICATIONS_BIT)
        )
        repo.upsert(record)

        val sent = mutableListOf<PairingEnvelope>()
        val mgr = PersistentConnectionManager(
            repository = repo,
            keyStore = clientKs,
            localKeyAlias = "cli_id",
            clientDeviceIdProvider = { clientId },
            endpointProvider = { "wss://127.0.0.1:42891" },
            onStateChanged = {},
            scheduler = Executors.newSingleThreadScheduledExecutor(),
            webSocketStarter = { _, _, _ ->
                object : PersistentConnectionManager.WebSocketHandle {
                    override fun send(bytes: ByteArray): Boolean {
                        sent.add(PairingEnvelope.parseFrom(bytes))
                        return true
                    }
                    override fun close(code: Int, reason: String) {}
                }
            }
        )

        val msgId = AtomicInteger(0)
        val srvNonceRef = AtomicReference<ByteArray?>(null)
        val cliNonceRef = AtomicReference<ByteArray?>(null)
        val connIdRef = AtomicReference<ByteArray?>(null)
        val ep = "wss://127.0.0.1:42891"

        mgr.startOrReconnectIfTrusted()
        mgr.onTransportOpened(record, ep, msgId)

        val srvNonce = ByteArray(32) { 0x12 }
        mgr.handleIncomingFrame(
            PairingEnvelope.newBuilder().setProtocolVersion(1).setServerMsgId(1)
                .setSessionHello(
                    SessionHello.newBuilder()
                        .setServerDeviceId(serverIdA.value)
                        .setServerConnNonce(ByteString.copyFrom(srvNonce))
                        .build()
                ).build().toByteArray(),
            record, ep, clientId, msgId, srvNonceRef, cliNonceRef, connIdRef
        )

        val cliNonce = cliNonceRef.get()!!
        val (connHash, connId) = mgr.sessionManager.computeConnHashAndSessionId(
            serverPin, serverIdA, clientId, srvNonce, cliNonce
        )
        val srvSig = serverKs.signSha256Ecdsa("srv_id", CanonicalEncoding.buildSessionAuthServerSigInput(connHash)).getOrNull()!!
        mgr.handleIncomingFrame(
            PairingEnvelope.newBuilder().setProtocolVersion(1).setServerMsgId(2)
                .setSessionAuthAck(
                    SessionAuthAck.newBuilder()
                        .setConnSessionId(ByteString.copyFrom(connId))
                        .setServerSignatureDer(ByteString.copyFrom(srvSig))
                        .build()
                ).build().toByteArray(),
            record, ep, clientId, msgId, srvNonceRef, cliNonceRef, connIdRef
        )

        val authReq = sent.last().authReadyRequest
        val digest = AgentCrypto.sha256(
            CanonicalEncoding.buildAuthReadyRequestBytes(
                connId, authReq.direction.number, authReq.requestId,
                DeviceId.requireValid(authReq.senderDeviceId), DeviceId.requireValid(authReq.receiverDeviceId), authReq.requestedCapabilities
            )
        )

        // Send AuthReadyAck with WRONG responder_device_id (serverIdB instead of serverIdA)
        val badAck = PairingEnvelope.newBuilder().setProtocolVersion(1).setServerMsgId(3)
            .setAuthReadyAck(
                AuthReadyAck.newBuilder()
                    .setDirection(AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP)
                    .setConnSessionId(ByteString.copyFrom(connId))
                    .setRequestId(authReq.requestId)
                    .setRequestDigest(ByteString.copyFrom(digest))
                    .setResponderDeviceId(serverIdB.value)
                    .setPeerDeviceId(clientId.value)
                    .setGrantedCapabilities(authReq.requestedCapabilities)
                    .setReady(true)
                    .build()
            ).build()
        mgr.handleIncomingFrame(badAck.toByteArray(), record, ep, clientId, msgId, srvNonceRef, cliNonceRef, connIdRef)

        // Must NOT transition to CONNECTED; session must be invalidated
        assertFalse(mgr.currentSnapshot.state == AgentConnectionState.CONNECTED)
        assertNull(mgr.sessionManager.activeSession())
        mgr.shutdown()
    }

    @Test
    fun b4_b5_b6_staleRevokeDoesNotTriggerCallbackAndAuthReadyClearsRemoteDenied() {
        val repo = InMemoryPairedDesktopRepository()
        val clientKs = TestKeyStore()
        val serverKs = TestKeyStore()
        clientKs.ensureKeyPair("cli_id")
        serverKs.ensureKeyPair("srv_id")

        val record = PairedDesktopRecord(
            serverDeviceId = serverIdA,
            serverPubKeySpkiDer = serverKs.getPublicKeySpkiDer("srv_id").getOrNull()!!,
            serverCertSha256Pin = serverPin,
            trustState = TrustState.TRUSTED,
            permissionsActive = true,
            capabilityPolicy = CapabilityPolicy(0L, AgentCapabilities.CAP_NOTIFICATIONS_BIT)
        )
        repo.upsert(record)

        val sent = mutableListOf<PairingEnvelope>()
        val revokeCallbackCount = AtomicInteger(0)
        val grantedCallbackCount = AtomicInteger(0)
        val mgr = PersistentConnectionManager(
            repository = repo,
            keyStore = clientKs,
            localKeyAlias = "cli_id",
            clientDeviceIdProvider = { clientId },
            endpointProvider = { "wss://127.0.0.1:42891" },
            onStateChanged = {},
            scheduler = Executors.newSingleThreadScheduledExecutor(),
            webSocketStarter = { _, _, _ ->
                object : PersistentConnectionManager.WebSocketHandle {
                    override fun send(bytes: ByteArray): Boolean {
                        sent.add(PairingEnvelope.parseFrom(bytes))
                        return true
                    }
                    override fun close(code: Int, reason: String) {}
                }
            }
        )

        var latestNotifState = NotificationForwardingState()
        val notifMgr = NotificationForwardingManager(
            repository = repo,
            sessionManager = mgr.sessionManager,
            isSystemListenerEnabled = { true },
            activeNotificationsProvider = { emptyList() },
            sendPairingEnvelopeBytes = { true },
            clientMsgIdProvider = { mgr.nextClientMsgId() },
            onStateChanged = { latestNotifState = it }
        )

        mgr.onCapabilityRevokedByPeer = { dir, bits ->
            revokeCallbackCount.incrementAndGet()
            if (dir == Direction.ANDROID_TO_DESKTOP && (bits and AgentCapabilities.CAP_NOTIFICATIONS_BIT) != 0L) {
                notifMgr.onRemotePermissionDenied()
            }
        }
        mgr.onAuthReadyGranted = { dir, bits ->
            grantedCallbackCount.incrementAndGet()
            if (dir == Direction.ANDROID_TO_DESKTOP && (bits and AgentCapabilities.CAP_NOTIFICATIONS_BIT) != 0L) {
                notifMgr.onRemotePermissionGranted()
            }
        }

        val msgId = AtomicInteger(0)
        val srvNonceRef = AtomicReference<ByteArray?>(null)
        val cliNonceRef = AtomicReference<ByteArray?>(null)
        val connIdRef = AtomicReference<ByteArray?>(null)
        val ep = "wss://127.0.0.1:42891"

        mgr.startOrReconnectIfTrusted()
        mgr.onTransportOpened(record, ep, msgId)

        val srvNonce = ByteArray(32) { 0x33 }
        mgr.handleIncomingFrame(
            PairingEnvelope.newBuilder().setProtocolVersion(1).setServerMsgId(1)
                .setSessionHello(
                    SessionHello.newBuilder()
                        .setServerDeviceId(serverIdA.value)
                        .setServerConnNonce(ByteString.copyFrom(srvNonce))
                        .build()
                ).build().toByteArray(),
            record, ep, clientId, msgId, srvNonceRef, cliNonceRef, connIdRef
        )
        val cliNonce = cliNonceRef.get()!!
        val (connHash, connId) = mgr.sessionManager.computeConnHashAndSessionId(
            serverPin, serverIdA, clientId, srvNonce, cliNonce
        )
        val srvSig = serverKs.signSha256Ecdsa("srv_id", CanonicalEncoding.buildSessionAuthServerSigInput(connHash)).getOrNull()!!
        mgr.handleIncomingFrame(
            PairingEnvelope.newBuilder().setProtocolVersion(1).setServerMsgId(2)
                .setSessionAuthAck(
                    SessionAuthAck.newBuilder()
                        .setConnSessionId(ByteString.copyFrom(connId))
                        .setServerSignatureDer(ByteString.copyFrom(srvSig))
                        .build()
                ).build().toByteArray(),
            record, ep, clientId, msgId, srvNonceRef, cliNonceRef, connIdRef
        )

        val authReq = sent.last().authReadyRequest
        val digest = AgentCrypto.sha256(
            CanonicalEncoding.buildAuthReadyRequestBytes(
                connId, authReq.direction.number, authReq.requestId,
                DeviceId.requireValid(authReq.senderDeviceId), DeviceId.requireValid(authReq.receiverDeviceId), authReq.requestedCapabilities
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
                        .setResponderDeviceId(serverIdA.value)
                        .setPeerDeviceId(clientId.value)
                        .setGrantedCapabilities(AgentCapabilities.CAP_NOTIFICATIONS_BIT)
                        .setReady(true)
                        .build()
                ).build().toByteArray(),
            record, ep, clientId, msgId, srvNonceRef, cliNonceRef, connIdRef
        )
        assertEquals(AgentConnectionState.CONNECTED, mgr.currentSnapshot.state)
        assertNotNull(mgr.sessionManager.activeSession())

        // 1. Valid revoke (server_msg_id=4, revocation_seq=1) -> callback fires & remotePermissionDenied=true
        val revoke1 = PairingEnvelope.newBuilder().setProtocolVersion(1).setServerMsgId(4)
            .setCapabilityRevokedNotice(
                CapabilityRevokedNotice.newBuilder()
                    .setAffectedDirection(AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP)
                    .setConnSessionId(ByteString.copyFrom(connId))
                    .setRevokerDeviceId(serverIdA.value)
                    .setRevocationSeq(1L)
                    .setRevokedCapabilities(AgentCapabilities.CAP_NOTIFICATIONS_BIT)
                    .build()
            ).build()
        mgr.handleIncomingFrame(revoke1.toByteArray(), record, ep, clientId, msgId, srvNonceRef, cliNonceRef, connIdRef)
        assertEquals(1, revokeCallbackCount.get())
        assertTrue(latestNotifState.remotePermissionDenied)

        // 1b. R-1: Post-auth frame with server_msg_id == 0 MUST be rejected (callback does NOT fire)
        val zeroSrvIdRevoke = PairingEnvelope.newBuilder().setProtocolVersion(1).setServerMsgId(0)
            .setCapabilityRevokedNotice(
                CapabilityRevokedNotice.newBuilder()
                    .setAffectedDirection(AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP)
                    .setConnSessionId(ByteString.copyFrom(connId))
                    .setRevokerDeviceId(serverIdA.value)
                    .setRevocationSeq(99L)
                    .setRevokedCapabilities(AgentCapabilities.CAP_NOTIFICATIONS_BIT)
                    .build()
            ).build()
        mgr.handleIncomingFrame(zeroSrvIdRevoke.toByteArray(), record, ep, clientId, msgId, srvNonceRef, cliNonceRef, connIdRef)
        assertEquals(1, revokeCallbackCount.get())

        // 2. Duplicate server_msg_id=4 (B-4) -> ignored, callback does NOT fire again
        mgr.handleIncomingFrame(revoke1.toByteArray(), record, ep, clientId, msgId, srvNonceRef, cliNonceRef, connIdRef)
        assertEquals(1, revokeCallbackCount.get())

        // 3. Stale revocation_seq=1 with new server_msg_id=5 (B-5) -> applyCapabilityRevoked fails, callback does NOT fire
        val staleRevoke = PairingEnvelope.newBuilder().setProtocolVersion(1).setServerMsgId(5)
            .setCapabilityRevokedNotice(
                CapabilityRevokedNotice.newBuilder()
                    .setAffectedDirection(AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP)
                    .setConnSessionId(ByteString.copyFrom(connId))
                    .setRevokerDeviceId(serverIdA.value)
                    .setRevocationSeq(1L)
                    .setRevokedCapabilities(AgentCapabilities.CAP_NOTIFICATIONS_BIT)
                    .build()
            ).build()
        mgr.handleIncomingFrame(staleRevoke.toByteArray(), record, ep, clientId, msgId, srvNonceRef, cliNonceRef, connIdRef)
        assertEquals(1, revokeCallbackCount.get())

        // 4. Refresh capabilities -> AuthReadyAck re-grants 0x02 (B-6) -> remotePermissionDenied cleared!
        mgr.refreshCapabilitiesForActiveSession()
        val authReq2 = sent.last().authReadyRequest
        val digest2 = AgentCrypto.sha256(
            CanonicalEncoding.buildAuthReadyRequestBytes(
                connId, authReq2.direction.number, authReq2.requestId,
                DeviceId.requireValid(authReq2.senderDeviceId), DeviceId.requireValid(authReq2.receiverDeviceId), authReq2.requestedCapabilities
            )
        )
        mgr.handleIncomingFrame(
            PairingEnvelope.newBuilder().setProtocolVersion(1).setServerMsgId(6)
                .setAuthReadyAck(
                    AuthReadyAck.newBuilder()
                        .setDirection(AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP)
                        .setConnSessionId(ByteString.copyFrom(connId))
                        .setRequestId(authReq2.requestId)
                        .setRequestDigest(ByteString.copyFrom(digest2))
                        .setResponderDeviceId(serverIdA.value)
                        .setPeerDeviceId(clientId.value)
                        .setGrantedCapabilities(AgentCapabilities.CAP_NOTIFICATIONS_BIT)
                        .setReady(true)
                        .build()
                ).build().toByteArray(),
            record, ep, clientId, msgId, srvNonceRef, cliNonceRef, connIdRef
        )
        assertFalse(latestNotifState.remotePermissionDenied)
        assertTrue(grantedCallbackCount.get() >= 2)
        mgr.shutdown()
    }
}
