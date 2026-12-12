package org.zethropol.agent.app

import com.google.protobuf.ByteString
import okhttp3.WebSocketListener
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.service.AgentConnectionState
import org.zethropol.agent.app.service.PersistentConnectionManager
import org.zethropol.agent.app.transfer.AndroidTransferEngine
import org.zethropol.agent.app.transfer.CommitResult
import org.zethropol.agent.app.transfer.CommitStrategy
import org.zethropol.agent.app.transfer.SourceFileHandle
import org.zethropol.agent.app.transfer.SourceFileInfo
import org.zethropol.agent.app.transfer.TransferResumeMetadata
import org.zethropol.agent.app.transfer.TransferStorageProvider
import org.zethropol.agent.authorization.Direction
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
import org.zethropol.agent.proto.transfer.v1.TransferDirection
import org.zethropol.agent.proto.transfer.v1.TransferEnvelope
import org.zethropol.agent.proto.transfer.v1.TransferOffer
import org.zethropol.agent.proto.transfer.v1.TransferRejectReason
import org.zethropol.agent.protocol.CanonicalEncoding
import org.zethropol.agent.security.AgentCrypto
import org.zethropol.agent.security.IdentityKeyStore
import java.io.ByteArrayInputStream
import java.io.File
import java.io.InputStream
import java.nio.file.Files
import java.security.KeyPair
import java.security.KeyPairGenerator
import java.security.Signature
import java.security.spec.ECGenParameterSpec

class Stage256FixesTest {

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

    private class DummyStorageProvider(private val rootDir: File) : TransferStorageProvider {
        override fun openSource(uri: String): SourceFileHandle {
            val data = "hello-zethropol".toByteArray()
            return object : SourceFileHandle {
                override val info = SourceFileInfo(uri, "sample.txt", data.size.toLong(), "text/plain")
                override fun openInputStream(): InputStream = ByteArrayInputStream(data)
                override fun close() {}
            }
        }
        override fun checkAvailableStorageBytes(): Long = 1024L * 1024L * 100L
        override fun getStagingFile(transferIdHex: String): File = File(rootDir, "$transferIdHex.part")
        override fun saveResumeMetadata(metadata: TransferResumeMetadata): Boolean = true
        override fun loadResumeMetadata(transferIdHex: String): TransferResumeMetadata? = null
        override fun deleteStagingAndMetadata(transferIdHex: String) {}
        override fun destinationExists(targetUri: String): Boolean = false
        override fun commitStagingToDestination(stagingFile: File, targetUri: String, expectedSha256: ByteArray): CommitResult =
            CommitResult.Success(CommitStrategy.VERIFIED_SAF_COPY, expectedSha256)
    }

    private fun setupConnectedSession(
        initialPolicy: CapabilityPolicy
    ): Triple<PersistentConnectionManager, InMemoryPairedDesktopRepository, MutableList<PairingEnvelope>> {
        val repo = InMemoryPairedDesktopRepository()
        val keyStore = TestKeyStore()
        val serverAlias = "srv_key"
        val clientAlias = "cli_key"
        val srvSpki = keyStore.ensureKeyPair(serverAlias).getOrNull()!!
        keyStore.ensureKeyPair(clientAlias)

        val serverId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
        val clientId = DeviceId.requireValid("22222222-2222-4222-8222-222222222222")
        val certPin = ByteArray(32) { 0x33 }
        repo.upsert(
            PairedDesktopRecord(
                serverDeviceId = serverId,
                serverPubKeySpkiDer = srvSpki,
                serverCertSha256Pin = certPin,
                lastRotationSeq = 5L,
                trustState = TrustState.TRUSTED,
                permissionsActive = true,
                capabilityPolicy = initialPolicy
            )
        )

        val sentEnvelopes = mutableListOf<PairingEnvelope>()
        lateinit var capturedListener: WebSocketListener
        val mgr = PersistentConnectionManager(
            repository = repo,
            keyStore = keyStore,
            localKeyAlias = clientAlias,
            clientDeviceIdProvider = { clientId },
            endpointProvider = { "127.0.0.1:4433" },
            onStateChanged = {},
            webSocketStarter = { _, _, listener ->
                capturedListener = listener
                object : PersistentConnectionManager.WebSocketHandle {
                    override fun send(bytes: ByteArray): Boolean {
                        sentEnvelopes.add(PairingEnvelope.parseFrom(bytes))
                        return true
                    }
                    override fun close(code: Int, reason: String) {}
                }
            }
        )

        mgr.startOrReconnectIfTrusted()
        val fakeWs = okhttp3.OkHttpClient().newWebSocket(
            okhttp3.Request.Builder().url("ws://127.0.0.1:1/").build(),
            object : WebSocketListener() {}
        )
        fakeWs.cancel()
        capturedListener.onOpen(fakeWs, okhttp3.Response.Builder()
            .request(okhttp3.Request.Builder().url("http://127.0.0.1/").build())
            .protocol(okhttp3.Protocol.HTTP_1_1)
            .code(101)
            .message("Switching Protocols")
            .build())

        // Server sends SessionHello
        val srvNonce = ByteArray(32) { 0x44 }
        val srvHello = PairingEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setServerMsgId(1)
            .setSessionHello(
                SessionHello.newBuilder()
                    .setServerDeviceId(serverId.value)
                    .setServerConnNonce(ByteString.copyFrom(srvNonce))
                    .build()
            ).build()
        capturedListener.onMessage(fakeWs, okio.ByteString.of(*srvHello.toByteArray()))

        // Extract clientConnNonce from SessionHelloAck
        val helloAck = sentEnvelopes.last { it.hasSessionHelloAck() }.sessionHelloAck
        val cliNonce = helloAck.clientConnNonce.toByteArray()
        val (connHash, connSessionId) = mgr.sessionManager.computeConnHashAndSessionId(
            serverCertSha256Pin = certPin,
            serverDeviceId = serverId,
            clientDeviceId = clientId,
            serverConnNonce = srvNonce,
            clientConnNonce = cliNonce
        )
        val srvSig = keyStore.signSha256Ecdsa(serverAlias, CanonicalEncoding.buildSessionAuthServerSigInput(connHash)).getOrNull()!!
        val srvAuthAck = PairingEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setServerMsgId(2)
            .setSessionAuthAck(
                SessionAuthAck.newBuilder()
                    .setConnSessionId(ByteString.copyFrom(connSessionId))
                    .setServerSignatureDer(ByteString.copyFrom(srvSig))
                    .build()
            ).build()
        capturedListener.onMessage(fakeWs, okio.ByteString.of(*srvAuthAck.toByteArray()))

        // Complete initial AuthReadyAck echoing requestedCapabilities
        val authReq = sentEnvelopes.last { it.hasAuthReadyRequest() }.authReadyRequest
        val digest = AgentCrypto.sha256(
            CanonicalEncoding.buildAuthReadyRequestBytes(
                connSessionId = connSessionId,
                direction = AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP.number,
                requestId = authReq.requestId,
                senderDeviceId = clientId,
                receiverDeviceId = serverId,
                requestedCapabilities = authReq.requestedCapabilities
            )
        )
        val authAck = PairingEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setServerMsgId(3)
            .setAuthReadyAck(
                AuthReadyAck.newBuilder()
                    .setDirection(AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP)
                    .setConnSessionId(ByteString.copyFrom(connSessionId))
                    .setRequestId(authReq.requestId)
                    .setRequestDigest(ByteString.copyFrom(digest))
                    .setResponderDeviceId(serverId.value)
                    .setPeerDeviceId(clientId.value)
                    .setGrantedCapabilities(authReq.requestedCapabilities)
                    .setReady(true)
                    .build()
            ).build()
        capturedListener.onMessage(fakeWs, okio.ByteString.of(*authAck.toByteArray()))
        assertEquals(AgentConnectionState.CONNECTED, mgr.currentSnapshot.state)
        return Triple(mgr, repo, sentEnvelopes)
    }

    @Test
    fun `disabled file transfer rejects both Android-to-Linux and Linux-to-Android`() {
        val (mgr, repo, _) = setupConnectedSession(CapabilityPolicy(0L, 0L))
        val tmpDir = Files.createTempDirectory("zeth_t256_1").toFile()
        val sentFrames = mutableListOf<PairingEnvelope>()
        val engine = AndroidTransferEngine(
            repository = repo,
            sessionManager = mgr.sessionManager,
            authorizationManager = mgr.authorizationManager,
            storageProvider = DummyStorageProvider(tmpDir),
            sendPairingEnvelopeBytes = { bytes ->
                sentFrames.add(PairingEnvelope.parseFrom(bytes))
                true
            }
        )

        // Android -> Linux sends TransferOffer to Linux (receiver decides); Linux rejects with PERMISSION_DENIED
        assertTrue(engine.startSendTransfer("content://test/sample.txt"))
        assertTrue(engine.cancelActiveTransfer())

        // Linux -> Android incoming offer must be rejected with PERMISSION_DENIED
        val connId = mgr.sessionManager.activeSession()!!.connSessionId
        val tid = ByteArray(16) { 0x11 }
        val offer = TransferOffer.newBuilder()
            .setTransferId(ByteString.copyFrom(tid))
            .setConnSessionId(ByteString.copyFrom(connId))
            .setDirection(TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID)
            .setFileName("doc.txt")
            .setTotalBytes(100L)
            .setChunkSize(65536)
            .setExpectedSha256(ByteString.copyFrom(ByteArray(32) { 0x22 }))
            .build()
        val env = TransferEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connId))
            .setTransferId(ByteString.copyFrom(tid))
            .setMsgSeq(1L)
            .setTransferOffer(offer)
            .build()
        engine.handleIncomingTransferEnvelope(env)

        assertTrue(sentFrames.any {
            it.hasTransferEnvelope() &&
                it.transferEnvelope.hasTransferReject() &&
                it.transferEnvelope.transferReject.reason == TransferRejectReason.TRANSFER_REJECT_PERMISSION_DENIED
        })
        mgr.shutdown()
        engine.shutdown()
    }

    @Test
    fun `directional capability updates persist independently and preserve trusted metadata`() {
        val repo = InMemoryPairedDesktopRepository()
        val serverId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
        val spki = ByteArray(91) { 0x55 }
        val pin = ByteArray(32) { 0x66 }
        repo.upsert(
            PairedDesktopRecord(
                serverDeviceId = serverId,
                serverPubKeySpkiDer = spki,
                serverCertSha256Pin = pin,
                lastRotationSeq = 7L,
                trustState = TrustState.TRUSTED,
                permissionsActive = true,
                capabilityPolicy = CapabilityPolicy(0L, 0L)
            )
        )

        // Enable only Android -> Linux
        val newA2d = toggleCapabilityBit(0L, AndroidTransferEngine.CAP_FILE_TRANSFER_BIT, true)
        assertTrue(repo.updateCapabilityPolicy(serverId, CapabilityPolicy(desktopToAndroidMask = 0L, androidToDesktopMask = newA2d)))

        val afterFirst = repo.findByDeviceId(serverId)!!
        assertEquals(AndroidTransferEngine.CAP_FILE_TRANSFER_BIT, afterFirst.capabilityPolicy.androidToDesktopMask)
        assertEquals(0L, afterFirst.capabilityPolicy.desktopToAndroidMask)
        assertEquals(TrustState.TRUSTED, afterFirst.trustState)
        assertEquals(7L, afterFirst.lastRotationSeq)
        assertArrayEquals(pin, afterFirst.serverCertSha256Pin)
        assertArrayEquals(spki, afterFirst.serverPubKeySpkiDer)

        // Enable Linux -> Android independently
        val newD2a = toggleCapabilityBit(afterFirst.capabilityPolicy.desktopToAndroidMask, AndroidTransferEngine.CAP_FILE_TRANSFER_BIT, true)
        assertTrue(repo.updateCapabilityPolicy(serverId, CapabilityPolicy(desktopToAndroidMask = newD2a, androidToDesktopMask = afterFirst.capabilityPolicy.androidToDesktopMask)))

        val afterSecond = repo.findByDeviceId(serverId)!!
        assertEquals(AndroidTransferEngine.CAP_FILE_TRANSFER_BIT, afterSecond.capabilityPolicy.androidToDesktopMask)
        assertEquals(AndroidTransferEngine.CAP_FILE_TRANSFER_BIT, afterSecond.capabilityPolicy.desktopToAndroidMask)
    }

    @Test
    fun `AuthReadyRequest carries persisted capability mask and refreshes on policy change`() {
        val (mgr, repo, sentEnvelopes) = setupConnectedSession(
            CapabilityPolicy(desktopToAndroidMask = 0L, androidToDesktopMask = AndroidTransferEngine.CAP_FILE_TRANSFER_BIT)
        )
        val initialAuthReq = sentEnvelopes.last { it.hasAuthReadyRequest() }.authReadyRequest
        assertEquals(AndroidTransferEngine.CAP_FILE_TRANSFER_BIT, initialAuthReq.requestedCapabilities)
        assertTrue(mgr.authorizationManager.canSendOperation(Direction.ANDROID_TO_DESKTOP, AndroidTransferEngine.CAP_FILE_TRANSFER_BIT))

        // Disable Android -> Linux and refresh active session capabilities
        val serverId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
        assertTrue(repo.updateCapabilityPolicy(serverId, CapabilityPolicy(desktopToAndroidMask = 0L, androidToDesktopMask = 0L)))
        assertTrue(mgr.refreshCapabilitiesForActiveSession())

        val refreshedAuthReq = sentEnvelopes.last { it.hasAuthReadyRequest() }.authReadyRequest
        assertEquals(0L, refreshedAuthReq.requestedCapabilities)
        assertTrue(refreshedAuthReq.requestId > initialAuthReq.requestId)
        mgr.shutdown()
    }

    @Test
    fun `device tab desktop id falls back to persistent service desktopDeviceId`() {
        assertEquals(
            "ui-server-id",
            resolveDisplayedDesktopId("ui-server-id", "svc-desktop-id")
        )
        assertEquals(
            "svc-desktop-id",
            resolveDisplayedDesktopId(null, "svc-desktop-id")
        )
        assertEquals(
            "Eşleştirme bekleniyor",
            resolveDisplayedDesktopId(null, null)
        )
    }
}
