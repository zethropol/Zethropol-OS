package org.zethropol.agent.app

import com.google.protobuf.ByteString
import okhttp3.WebSocketListener
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.service.AgentConnectionState
import org.zethropol.agent.app.service.PersistentConnectionManager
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
import org.zethropol.agent.proto.events.v1.AndroidNotificationEvent
import org.zethropol.agent.proto.events.v1.DeviceInfoEnvelope
import org.zethropol.agent.proto.events.v1.DeviceInfoSnapshot
import org.zethropol.agent.proto.events.v1.NotificationEnvelope
import org.zethropol.agent.proto.events.v1.NotificationEventType
import org.zethropol.agent.proto.events.v1.NotificationVisibilityLevel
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

class Stage25111CapabilityContractTest {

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

    @Test
    fun `capability bits 0x01, 0x02, 0x04 persist independently and legacy defaults remain closed`() {
        val repo = InMemoryPairedDesktopRepository()
        val devA = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
        val devB = DeviceId.requireValid("22222222-2222-4222-8222-222222222222")
        val spki = ByteArray(91) { 0x11 }
        val pin = ByteArray(32) { 0x22 }

        repo.upsert(PairedDesktopRecord(devA, spki, pin, trustState = TrustState.TRUSTED, permissionsActive = true))
        repo.upsert(PairedDesktopRecord(devB, spki, pin, trustState = TrustState.TRUSTED, permissionsActive = true))

        // Legacy default is 0 (all closed)
        val initialA = repo.findByDeviceId(devA)!!
        assertEquals(0L, initialA.capabilityPolicy.androidToDesktopMask)
        assertEquals(0L, initialA.capabilityPolicy.desktopToAndroidMask)

        // Toggle 0x02 (Notifications) on devA -> 0x01 and 0x04 remain 0, devB untouched
        val m1 = AgentCapabilities.withCapability(initialA.capabilityPolicy.androidToDesktopMask, AgentCapabilities.CAP_NOTIFICATIONS_BIT, true)
        assertTrue(repo.updateCapabilityPolicy(devA, CapabilityPolicy(0L, m1)))
        val after1 = repo.findByDeviceId(devA)!!
        assertTrue(AgentCapabilities.hasCapability(after1.capabilityPolicy.androidToDesktopMask, AgentCapabilities.CAP_NOTIFICATIONS_BIT))
        assertFalse(AgentCapabilities.hasCapability(after1.capabilityPolicy.androidToDesktopMask, AgentCapabilities.CAP_FILE_TRANSFER_BIT))
        assertFalse(AgentCapabilities.hasCapability(after1.capabilityPolicy.androidToDesktopMask, AgentCapabilities.CAP_DEVICE_INFO_BIT))
        assertEquals(0L, repo.findByDeviceId(devB)!!.capabilityPolicy.androidToDesktopMask)

        // Toggle 0x04 (DeviceInfo) + 0x01 (FileTransfer) independently, then revoke ONLY 0x02
        val m2 = AgentCapabilities.withCapability(
            AgentCapabilities.withCapability(m1, AgentCapabilities.CAP_DEVICE_INFO_BIT, true),
            AgentCapabilities.CAP_FILE_TRANSFER_BIT,
            true
        )
        assertTrue(repo.updateCapabilityPolicy(devA, CapabilityPolicy(0L, m2)))
        val m3 = AgentCapabilities.withCapability(m2, AgentCapabilities.CAP_NOTIFICATIONS_BIT, false)
        assertTrue(repo.updateCapabilityPolicy(devA, CapabilityPolicy(0L, m3)))

        val finalA = repo.findByDeviceId(devA)!!
        assertTrue(AgentCapabilities.hasCapability(finalA.capabilityPolicy.androidToDesktopMask, AgentCapabilities.CAP_FILE_TRANSFER_BIT))
        assertFalse(AgentCapabilities.hasCapability(finalA.capabilityPolicy.androidToDesktopMask, AgentCapabilities.CAP_NOTIFICATIONS_BIT))
        assertTrue(AgentCapabilities.hasCapability(finalA.capabilityPolicy.androidToDesktopMask, AgentCapabilities.CAP_DEVICE_INFO_BIT))
    }

    @Test
    fun `fields 36 and 37 enforce active conn_session_id and CapabilityRevokedNotice sends over active session`() {
        val repo = InMemoryPairedDesktopRepository()
        val ks = TestKeyStore()
        val srvSpki = ks.ensureKeyPair("srv").getOrNull()!!
        ks.ensureKeyPair("cli")
        val srvId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
        val cliId = DeviceId.requireValid("22222222-2222-4222-8222-222222222222")
        val pin = ByteArray(32) { 0x33 }
        val fullMask = AgentCapabilities.CAP_FILE_TRANSFER_BIT or
            AgentCapabilities.CAP_NOTIFICATIONS_BIT or
            AgentCapabilities.CAP_DEVICE_INFO_BIT
        repo.upsert(
            PairedDesktopRecord(
                serverDeviceId = srvId,
                serverPubKeySpkiDer = srvSpki,
                serverCertSha256Pin = pin,
                trustState = TrustState.TRUSTED,
                permissionsActive = true,
                capabilityPolicy = CapabilityPolicy(0L, fullMask)
            )
        )
        val sent = mutableListOf<PairingEnvelope>()
        lateinit var listener: WebSocketListener
        val mgr = PersistentConnectionManager(
            repository = repo,
            keyStore = ks,
            localKeyAlias = "cli",
            clientDeviceIdProvider = { cliId },
            endpointProvider = { "127.0.0.1:4433" },
            onStateChanged = {},
            webSocketStarter = { _, _, l ->
                listener = l
                object : PersistentConnectionManager.WebSocketHandle {
                    override fun send(bytes: ByteArray): Boolean {
                        sent.add(PairingEnvelope.parseFrom(bytes))
                        return true
                    }
                    override fun close(code: Int, reason: String) {}
                }
            }
        )
        var receivedDeviceInfos = 0
        var receivedNotifs = 0
        mgr.onDeviceInfoEnvelopeReceived = { receivedDeviceInfos++ }
        mgr.onNotificationEnvelopeReceived = { receivedNotifs++ }

        mgr.startOrReconnectIfTrusted()
        val fakeWs = okhttp3.OkHttpClient().newWebSocket(
            okhttp3.Request.Builder().url("ws://127.0.0.1:1/").build(),
            object : WebSocketListener() {}
        )
        fakeWs.cancel()
        listener.onOpen(
            fakeWs,
            okhttp3.Response.Builder()
                .request(okhttp3.Request.Builder().url("http://127.0.0.1/").build())
                .protocol(okhttp3.Protocol.HTTP_1_1)
                .code(101)
                .message("Switching Protocols")
                .build()
        )
        val srvNonce = ByteArray(32) { 0x44 }
        listener.onMessage(
            fakeWs,
            okio.ByteString.of(
                *PairingEnvelope.newBuilder()
                    .setProtocolVersion(1)
                    .setServerMsgId(1)
                    .setSessionHello(
                        SessionHello.newBuilder()
                            .setServerDeviceId(srvId.value)
                            .setServerConnNonce(ByteString.copyFrom(srvNonce))
                            .build()
                    ).build().toByteArray()
            )
        )
        val cliNonce = sent.last { it.hasSessionHelloAck() }.sessionHelloAck.clientConnNonce.toByteArray()
        val (connHash, connId) = mgr.sessionManager.computeConnHashAndSessionId(pin, srvId, cliId, srvNonce, cliNonce)
        val srvSig = ks.signSha256Ecdsa("srv", CanonicalEncoding.buildSessionAuthServerSigInput(connHash)).getOrNull()!!
        listener.onMessage(
            fakeWs,
            okio.ByteString.of(
                *PairingEnvelope.newBuilder()
                    .setProtocolVersion(1)
                    .setServerMsgId(2)
                    .setSessionAuthAck(
                        SessionAuthAck.newBuilder()
                            .setConnSessionId(ByteString.copyFrom(connId))
                            .setServerSignatureDer(ByteString.copyFrom(srvSig))
                            .build()
                    ).build().toByteArray()
            )
        )
        val authReq = sent.last { it.hasAuthReadyRequest() }.authReadyRequest
        assertEquals(fullMask, authReq.requestedCapabilities)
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
        listener.onMessage(
            fakeWs,
            okio.ByteString.of(
                *PairingEnvelope.newBuilder()
                    .setProtocolVersion(1)
                    .setServerMsgId(3)
                    .setAuthReadyAck(
                        AuthReadyAck.newBuilder()
                            .setDirection(AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP)
                            .setConnSessionId(ByteString.copyFrom(connId))
                            .setRequestId(authReq.requestId)
                            .setRequestDigest(ByteString.copyFrom(digest))
                            .setResponderDeviceId(srvId.value)
                            .setPeerDeviceId(cliId.value)
                            .setGrantedCapabilities(fullMask)
                            .setReady(true)
                            .build()
                    ).build().toByteArray()
            )
        )
        assertEquals(AgentConnectionState.CONNECTED, mgr.currentSnapshot.state)

        // Stale conn_session_id on fields 36 and 37 MUST be dropped
        val staleId = ByteArray(16) { 0xFF.toByte() }
        listener.onMessage(
            fakeWs,
            okio.ByteString.of(
                *PairingEnvelope.newBuilder()
                    .setProtocolVersion(1)
                    .setServerMsgId(4)
                    .setDeviceInfoEnvelope(
                        DeviceInfoEnvelope.newBuilder()
                            .setProtocolVersion(1)
                            .setConnSessionId(ByteString.copyFrom(staleId))
                            .setSnapshot(DeviceInfoSnapshot.newBuilder().setBatteryPercent(90).build())
                            .build()
                    ).build().toByteArray()
            )
        )
        assertEquals(0, receivedDeviceInfos)

        // Active conn_session_id on fields 36 and 37 MUST be routed
        listener.onMessage(
            fakeWs,
            okio.ByteString.of(
                *PairingEnvelope.newBuilder()
                    .setProtocolVersion(1)
                    .setServerMsgId(5)
                    .setDeviceInfoEnvelope(
                        DeviceInfoEnvelope.newBuilder()
                            .setProtocolVersion(1)
                            .setConnSessionId(ByteString.copyFrom(connId))
                            .setSnapshot(DeviceInfoSnapshot.newBuilder().setBatteryPercent(90).build())
                            .build()
                    ).build().toByteArray()
            )
        )
        listener.onMessage(
            fakeWs,
            okio.ByteString.of(
                *PairingEnvelope.newBuilder()
                    .setProtocolVersion(1)
                    .setServerMsgId(6)
                    .setNotificationEnvelope(
                        NotificationEnvelope.newBuilder()
                            .setProtocolVersion(1)
                            .setConnSessionId(ByteString.copyFrom(connId))
                            .setEvent(
                                AndroidNotificationEvent.newBuilder()
                                    .setNotificationKey("k1")
                                    .setEventType(NotificationEventType.NOTIFICATION_EVENT_POSTED)
                                    .setVisibility(NotificationVisibilityLevel.NOTIFICATION_VISIBILITY_PUBLIC)
                                    .build()
                            ).build()
                    ).build().toByteArray()
            )
        )
        assertEquals(1, receivedDeviceInfos)
        assertEquals(1, receivedNotifs)

        // CapabilityRevokedNotice sends with positive client_msg_id and active conn_session_id
        assertTrue(mgr.sendCapabilityRevokedNotice(Direction.ANDROID_TO_DESKTOP, AgentCapabilities.CAP_NOTIFICATIONS_BIT))
        val revEnv = sent.last { it.hasCapabilityRevokedNotice() }
        assertTrue(revEnv.clientMsgId > 0)
        assertEquals(AgentCapabilities.CAP_NOTIFICATIONS_BIT, revEnv.capabilityRevokedNotice.revokedCapabilities)
        assertTrue(revEnv.capabilityRevokedNotice.connSessionId.toByteArray().contentEquals(connId))

        mgr.shutdown()
    }
}
