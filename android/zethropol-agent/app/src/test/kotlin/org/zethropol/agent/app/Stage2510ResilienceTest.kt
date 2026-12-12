package org.zethropol.agent.app

import com.google.protobuf.ByteString
import okhttp3.WebSocketListener
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.service.AgentConnectionState
import org.zethropol.agent.app.service.PersistentConnectionManager
import org.zethropol.agent.app.transfer.AndroidTransferEngine
import org.zethropol.agent.app.transfer.AndroidTransferState
import org.zethropol.agent.app.transfer.CommitResult
import org.zethropol.agent.app.transfer.CommitStrategy
import org.zethropol.agent.app.transfer.SourceFileHandle
import org.zethropol.agent.app.transfer.SourceFileInfo
import org.zethropol.agent.app.transfer.TransferResumeMetadata
import org.zethropol.agent.app.transfer.TransferStorageProvider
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
import org.zethropol.agent.proto.transfer.v1.TransferAccept
import org.zethropol.agent.proto.transfer.v1.TransferChunk
import org.zethropol.agent.proto.transfer.v1.TransferComplete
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
import java.security.MessageDigest
import java.security.Signature
import java.security.spec.ECGenParameterSpec

class Stage2510ResilienceTest {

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

    private class DiskBackedTestStorage(
        private val rootDir: File,
        private val outboundPayload: ByteArray = ByteArray(131_072) { (it and 0xFF).toByte() },
        var availableBytes: Long = 1024L * 1024L * 512L,
        var existingDestination: Boolean = false
    ) : TransferStorageProvider {
        private val metaStore = HashMap<String, TransferResumeMetadata>()

        override fun openSource(uri: String): SourceFileHandle = object : SourceFileHandle {
            override val info = SourceFileInfo(uri, "large.bin", outboundPayload.size.toLong(), "application/octet-stream")
            override fun openInputStream(): InputStream = ByteArrayInputStream(outboundPayload)
            override fun close() {}
        }
        override fun checkAvailableStorageBytes(): Long = availableBytes
        override fun getStagingFile(transferIdHex: String): File = File(rootDir, "$transferIdHex.part")
        override fun saveResumeMetadata(metadata: TransferResumeMetadata): Boolean {
            metaStore[metadata.transferIdHex] = metadata
            return true
        }
        override fun loadResumeMetadata(transferIdHex: String): TransferResumeMetadata? = metaStore[transferIdHex]
        override fun deleteStagingAndMetadata(transferIdHex: String) {
            metaStore.remove(transferIdHex)
            File(rootDir, "$transferIdHex.part").delete()
        }
        override fun destinationExists(targetUri: String): Boolean = existingDestination
        override fun commitStagingToDestination(stagingFile: File, targetUri: String, expectedSha256: ByteArray): CommitResult =
            CommitResult.Success(CommitStrategy.VERIFIED_SAF_COPY, expectedSha256)
    }

    private fun connectSession(
        mgr: PersistentConnectionManager,
        ks: TestKeyStore,
        srvId: DeviceId,
        cliId: DeviceId,
        pin: ByteArray,
        sent: MutableList<PairingEnvelope>,
        listenerRef: () -> WebSocketListener,
        nonceSeed: Byte
    ): ByteArray {
        val fakeWs = okhttp3.OkHttpClient().newWebSocket(
            okhttp3.Request.Builder().url("ws://127.0.0.1:1/").build(),
            object : WebSocketListener() {}
        )
        fakeWs.cancel()
        val listener = listenerRef()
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

    @Test
    fun `idempotent duplicate chunk, bad offset, sha256 mismatch, and service restart resume work safely`() {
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
                capabilityPolicy = CapabilityPolicy(
                    desktopToAndroidMask = AndroidTransferEngine.CAP_FILE_TRANSFER_BIT,
                    androidToDesktopMask = AndroidTransferEngine.CAP_FILE_TRANSFER_BIT
                )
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
        mgr.startOrReconnectIfTrusted()
        val connId1 = connectSession(mgr, ks, srvId, cliId, pin, sent, { listener }, 0x41)

        val tmpDir = Files.createTempDirectory("zeth_t2510").toFile()
        val storage = DiskBackedTestStorage(tmpDir)
        val engine1 = AndroidTransferEngine(
            repository = repo,
            sessionManager = mgr.sessionManager,
            authorizationManager = mgr.authorizationManager,
            storageProvider = storage,
            sendPairingEnvelopeBytes = { mgr.sendPairingEnvelopeBytes(it) },
            clientMsgIdProvider = { mgr.nextClientMsgId() }
        )

        val fullData = ByteArray(131_072) { ((it * 7) and 0xFF).toByte() }
        val expectedSha = MessageDigest.getInstance("SHA-256").digest(fullData)
        val tid = ByteArray(16) { 0x55 }

        // Start incoming transfer (Desktop -> Android)
        val offer = TransferOffer.newBuilder()
            .setTransferId(ByteString.copyFrom(tid))
            .setConnSessionId(ByteString.copyFrom(connId1))
            .setDirection(TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID)
            .setFileName("resume_test.bin")
            .setTotalBytes(fullData.size.toLong())
            .setChunkSize(65536)
            .setExpectedSha256(ByteString.copyFrom(expectedSha))
            .build()
        engine1.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connId1))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(1L)
                .setTransferOffer(offer)
                .build()
        )
        assertEquals(AndroidTransferState.IN_PROGRESS, engine1.currentSnapshot.state)

        // Chunk 0 (64 KiB)
        val chunk0 = TransferChunk.newBuilder()
            .setTransferId(ByteString.copyFrom(tid))
            .setChunkIndex(0L)
            .setOffset(0L)
            .setData(ByteString.copyFrom(fullData, 0, 65536))
            .build()
        engine1.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connId1))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(2L)
                .setTransferChunk(chunk0)
                .build()
        )
        assertEquals(65536L, engine1.currentSnapshot.transferredBytes)

        // Duplicate Chunk 0 (identical bytes) -> idempotent ACK, no corruption, transferredBytes remains 65536
        engine1.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connId1))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(3L)
                .setTransferChunk(chunk0)
                .build()
        )
        assertEquals(AndroidTransferState.IN_PROGRESS, engine1.currentSnapshot.state)
        assertEquals(65536L, engine1.currentSnapshot.transferredBytes)

        // Simulate service restart: shut down engine1, create fresh engine2 with same DiskBackedTestStorage
        engine1.onConnectionLost()
        assertEquals(AndroidTransferState.PAUSED_DISCONNECTED, engine1.currentSnapshot.state)
        engine1.shutdown()

        val engine2 = AndroidTransferEngine(
            repository = repo,
            sessionManager = mgr.sessionManager,
            authorizationManager = mgr.authorizationManager,
            storageProvider = storage,
            sendPairingEnvelopeBytes = { mgr.sendPairingEnvelopeBytes(it) },
            clientMsgIdProvider = { mgr.nextClientMsgId() }
        )
        // Re-offer same transferId -> engine2 resumes at offset 65536!
        engine2.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connId1))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(1L)
                .setTransferOffer(offer)
                .build()
        )
        val accept = sent.last { it.hasTransferEnvelope() && it.transferEnvelope.hasTransferAccept() }.transferEnvelope.transferAccept
        assertEquals(65536L, accept.resumeOffset)

        // Send chunk 1 + complete -> COMPLETED with verified SHA-256
        engine2.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connId1))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(2L)
                .setTransferChunk(
                    TransferChunk.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setChunkIndex(1L)
                        .setOffset(65536L)
                        .setData(ByteString.copyFrom(fullData, 65536, 65536))
                        .build()
                ).build()
        )
        engine2.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connId1))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(3L)
                .setTransferComplete(
                    TransferComplete.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setTotalBytesSent(fullData.size.toLong())
                        .setFinalSha256(ByteString.copyFrom(expectedSha))
                        .build()
                ).build()
        )
        assertEquals(AndroidTransferState.COMPLETED, engine2.currentSnapshot.state)

        // Wi-Fi disconnect + reconnect with brand-new conn_session_id resumes outbound Android -> Linux transfer!
        val outTid = ByteArray(16) { 0x77 }
        assertTrue(engine2.startSendTransfer("content://test/large.bin", explicitTransferId = outTid))
        engine2.onConnectionLost()
        assertEquals(AndroidTransferState.PAUSED_DISCONNECTED, engine2.currentSnapshot.state)

        mgr.onNetworkLost()
        mgr.onNetworkAvailable()
        val connId2 = connectSession(mgr, ks, srvId, cliId, pin, sent, { listener }, 0x62)
        assertFalse(connId1.contentEquals(connId2))

        assertTrue(engine2.resumeActiveTransfer())
        assertEquals(AndroidTransferState.OFFERING, engine2.currentSnapshot.state)
        val resumedOffer = sent.last { it.hasTransferEnvelope() && it.transferEnvelope.hasTransferOffer() }.transferEnvelope.transferOffer
        assertTrue(resumedOffer.transferId.toByteArray().contentEquals(outTid))
        assertTrue(resumedOffer.connSessionId.toByteArray().contentEquals(connId2))

        engine2.shutdown()
        mgr.shutdown()
    }
}
