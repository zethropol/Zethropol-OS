package org.zethropol.agent.app

import com.google.protobuf.ByteString
import okhttp3.WebSocketListener
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.service.AgentConnectionState
import org.zethropol.agent.app.service.PersistentConnectionManager
import org.zethropol.agent.app.telemetry.DeviceInfoProvider
import org.zethropol.agent.app.telemetry.DeviceInfoSanitizer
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

class Stage25112DeviceInfoTest {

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
    fun `sanitizer clamps invalid values and blocks sensitive network strings`() {
        val raw = RawDeviceInfo(
            manufacturer = "  Samsung\u0007\n ",
            model = "SM-A045F",
            androidVersion = "14",
            androidApiLevel = 34,
            batteryPercent = 150, // out of range -> -1
            batteryChargingKnown = false,
            batteryCharging = true, // forced false when unknown
            storageTotalBytes = 64L * 1024 * 1024 * 1024,
            storageAvailableBytes = 99L * 1024 * 1024 * 1024, // clamped to total
            networkType = "MyHomeSSID_192.168.1.5" // sensitive -> "unknown"
        )
        val proto = DeviceInfoSanitizer.toProtoSnapshot(raw)
        assertEquals("Samsung", proto.manufacturer)
        assertEquals("SM-A045F", proto.model)
        assertEquals("14", proto.androidVersion)
        assertEquals(34, proto.androidApiLevel)
        assertEquals(-1, proto.batteryPercent)
        assertFalse(proto.batteryChargingKnown)
        assertFalse(proto.batteryCharging)
        assertEquals(proto.storageTotalBytes, proto.storageAvailableBytes)
        assertEquals("unknown", proto.networkType)
    }

    @Test
    fun `DeviceInfoSyncManager enforces capability gating, deduplication, live updates, and reconnect reset`() {
        val repo = InMemoryPairedDesktopRepository()
        val ks = TestKeyStore()
        val srvSpki = ks.ensureKeyPair("srv").getOrNull()!!
        ks.ensureKeyPair("cli")
        val srvId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
        val cliId = DeviceId.requireValid("22222222-2222-4222-8222-222222222222")
        val pin = ByteArray(32) { 0x33 }
        repo.upsert(
            PairedDesktopRecord(
                serverDeviceId = srvId,
                serverPubKeySpkiDer = srvSpki,
                serverCertSha256Pin = pin,
                trustState = TrustState.TRUSTED,
                permissionsActive = true,
                capabilityPolicy = CapabilityPolicy(0L, 0L)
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

        fun authenticate(nonceSeed: Byte): ByteArray {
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
            val srvNonce = ByteArray(32) { nonceSeed }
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
                                .setGrantedCapabilities(authReq.requestedCapabilities)
                                .setReady(true)
                                .build()
                        ).build().toByteArray()
                )
            )
            assertEquals(AgentConnectionState.CONNECTED, mgr.currentSnapshot.state)
            return connId
        }

        var currentInfo = RawDeviceInfo(
            manufacturer = "Samsung",
            model = "SM-A045F",
            androidVersion = "14",
            androidApiLevel = 34,
            batteryPercent = 75,
            batteryChargingKnown = true,
            batteryCharging = false,
            storageTotalBytes = 64_000_000_000L,
            storageAvailableBytes = 20_000_000_000L,
            networkType = "wifi"
        )
        val sync = DeviceInfoSyncManager(
            repository = repo,
            sessionManager = mgr.sessionManager,
            provider = object : DeviceInfoProvider { override fun collect() = currentInfo },
            sendPairingEnvelopeBytes = { mgr.sendPairingEnvelopeBytes(it) },
            clientMsgIdProvider = { mgr.nextClientMsgId() },
            periodicIntervalMs = 0L // disable timer in unit test
        )

        mgr.startOrReconnectIfTrusted()
        val connId1 = authenticate(0x11)

        // 1. Capability OFF -> nothing sent
        assertFalse(sync.sendSnapshotIfAllowed(force = true))
        assertEquals(0, sent.count { it.hasDeviceInfoEnvelope() })

        // 2. Enable CAP_DEVICE_INFO_BIT -> snapshot sent immediately
        assertTrue(repo.updateCapabilityPolicy(srvId, CapabilityPolicy(0L, AgentCapabilities.CAP_DEVICE_INFO_BIT)))
        sync.onCapabilityUpdated()
        val devEnvs1 = sent.filter { it.hasDeviceInfoEnvelope() }
        assertEquals(1, devEnvs1.size)
        assertEquals(75, devEnvs1.last().deviceInfoEnvelope.snapshot.batteryPercent)
        assertEquals(1L, devEnvs1.last().deviceInfoEnvelope.seq)
        assertTrue(devEnvs1.last().deviceInfoEnvelope.connSessionId.toByteArray().contentEquals(connId1))

        // 3. Identical snapshot deduplicated
        assertFalse(sync.sendSnapshotIfAllowed(force = false))
        assertEquals(1, sent.count { it.hasDeviceInfoEnvelope() })

        // 4. Charging state changes -> new snapshot sent with seq = 2
        currentInfo = currentInfo.copy(batteryCharging = true, batteryPercent = 76)
        assertTrue(sync.sendSnapshotIfAllowed(force = false))
        assertEquals(2, sent.count { it.hasDeviceInfoEnvelope() })
        assertEquals(2L, sent.last { it.hasDeviceInfoEnvelope() }.deviceInfoEnvelope.seq)
        assertTrue(sent.last { it.hasDeviceInfoEnvelope() }.deviceInfoEnvelope.snapshot.batteryCharging)

        // 5. Disconnect -> cannot send; reconnect with new conn_session_id -> sends with new connId & reset seq=1
        mgr.onNetworkLost()
        sync.onSessionDisconnected()
        assertFalse(sync.sendSnapshotIfAllowed(force = true))

        mgr.onNetworkAvailable()
        val connId2 = authenticate(0x22)
        assertFalse(connId1.contentEquals(connId2))
        sync.onSessionConnected()
        val lastEnv = sent.last { it.hasDeviceInfoEnvelope() }.deviceInfoEnvelope
        assertTrue(lastEnv.connSessionId.toByteArray().contentEquals(connId2))
        assertEquals(1L, lastEnv.seq)

        sync.shutdown()
        mgr.shutdown()
    }
}
