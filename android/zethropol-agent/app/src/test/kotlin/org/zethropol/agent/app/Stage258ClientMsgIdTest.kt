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

class Stage258ClientMsgIdTest {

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

    private class MemoryStorageProvider(
        private val rootDir: File,
        private val payload: ByteArray
    ) : TransferStorageProvider {
        override fun openSource(uri: String): SourceFileHandle = object : SourceFileHandle {
            override val info = SourceFileInfo(uri, "payload.bin", payload.size.toLong(), "application/octet-stream")
            override fun openInputStream(): InputStream = ByteArrayInputStream(payload)
            override fun close() {}
        }
        override fun checkAvailableStorageBytes(): Long = 1024L * 1024L * 100L
        override fun getStagingFile(transferIdHex: String): File = File(rootDir, "$transferIdHex.part")
        override fun saveResumeMetadata(metadata: TransferResumeMetadata): Boolean = true
        override fun loadResumeMetadata(transferIdHex: String): TransferResumeMetadata? = null
        override fun deleteStagingAndMetadata(transferIdHex: String) {
            File(rootDir, "$transferIdHex.part").delete()
        }
        override fun destinationExists(targetUri: String): Boolean = false
        override fun commitStagingToDestination(stagingFile: File, targetUri: String, expectedSha256: ByteArray): CommitResult =
            CommitResult.Success(CommitStrategy.VERIFIED_SAF_COPY, expectedSha256)
    }

    private fun setupAuthenticatedManager(
        policy: CapabilityPolicy
    ): Triple<PersistentConnectionManager, InMemoryPairedDesktopRepository, MutableList<PairingEnvelope>> {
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
                capabilityPolicy = policy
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
        return Triple(mgr, repo, sent)
    }

    @Test
    fun `outbound and inbound transfer frames carry strictly increasing positive client_msg_id without colliding with session frames`() {
        val policy = CapabilityPolicy(
            desktopToAndroidMask = AndroidTransferEngine.CAP_FILE_TRANSFER_BIT,
            androidToDesktopMask = AndroidTransferEngine.CAP_FILE_TRANSFER_BIT
        )
        val (mgr, repo, sentAll) = setupAuthenticatedManager(policy)
        val lastSessionMsgId = sentAll.maxOf { it.clientMsgId }
        assertTrue(lastSessionMsgId >= 4)

        val payload = ByteArray(1024) { (it and 0xFF).toByte() }
        val expectedSha = MessageDigest.getInstance("SHA-256").digest(payload)
        val tmpDir = Files.createTempDirectory("zeth_t258").toFile()

        val engine = AndroidTransferEngine(
            repository = repo,
            sessionManager = mgr.sessionManager,
            authorizationManager = mgr.authorizationManager,
            storageProvider = MemoryStorageProvider(tmpDir, payload),
            sendPairingEnvelopeBytes = { bytes -> mgr.sendPairingEnvelopeBytes(bytes) },
            clientMsgIdProvider = { mgr.nextClientMsgId() }
        )

        // 1. Android -> Linux: TransferOffer -> TransferChunk + TransferComplete
        val outTid = ByteArray(16) { 0x1A }
        assertTrue(engine.startSendTransfer("content://test/payload.bin", explicitTransferId = outTid))
        val connId = mgr.sessionManager.activeSession()!!.connSessionId

        val acceptEnv = TransferEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connId))
            .setTransferId(ByteString.copyFrom(outTid))
            .setMsgSeq(1L)
            .setTransferAccept(
                TransferAccept.newBuilder()
                    .setTransferId(ByteString.copyFrom(outTid))
                    .setAccepted(true)
                    .setResumeOffset(0L)
                    .setInitialWindowCredits(4)
                    .build()
            ).build()
        engine.handleIncomingTransferEnvelope(acceptEnv)

        // Cancel so we can test inbound direction too
        assertTrue(engine.cancelActiveTransfer())

        // 2. Linux -> Android: TransferOffer -> TransferAccept, TransferChunk -> TransferChunkAck, TransferComplete -> TransferVerifyAck
        val inTid = ByteArray(16) { 0x2B }
        val inOffer = TransferEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connId))
            .setTransferId(ByteString.copyFrom(inTid))
            .setMsgSeq(1L)
            .setTransferOffer(
                TransferOffer.newBuilder()
                    .setTransferId(ByteString.copyFrom(inTid))
                    .setConnSessionId(ByteString.copyFrom(connId))
                    .setDirection(TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID)
                    .setFileName("in.bin")
                    .setTotalBytes(payload.size.toLong())
                    .setChunkSize(65536)
                    .setExpectedSha256(ByteString.copyFrom(expectedSha))
                    .build()
            ).build()
        engine.handleIncomingTransferEnvelope(inOffer)

        val inChunk = TransferEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connId))
            .setTransferId(ByteString.copyFrom(inTid))
            .setMsgSeq(2L)
            .setTransferChunk(
                TransferChunk.newBuilder()
                    .setTransferId(ByteString.copyFrom(inTid))
                    .setChunkIndex(0L)
                    .setOffset(0L)
                    .setData(ByteString.copyFrom(payload))
                    .build()
            ).build()
        engine.handleIncomingTransferEnvelope(inChunk)

        val inComplete = TransferEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connId))
            .setTransferId(ByteString.copyFrom(inTid))
            .setMsgSeq(3L)
            .setTransferComplete(
                TransferComplete.newBuilder()
                    .setTransferId(ByteString.copyFrom(inTid))
                    .setTotalBytesSent(payload.size.toLong())
                    .setFinalSha256(ByteString.copyFrom(expectedSha))
                    .build()
            ).build()
        engine.handleIncomingTransferEnvelope(inComplete)

        // Verify ALL sent envelopes (session + transfer) have strictly increasing positive client_msg_id and server_msg_id == 0
        val transferFrames = sentAll.filter { it.hasTransferEnvelope() }
        assertTrue(transferFrames.any { it.transferEnvelope.hasTransferOffer() })
        assertTrue(transferFrames.any { it.transferEnvelope.hasTransferChunk() })
        assertTrue(transferFrames.any { it.transferEnvelope.hasTransferAccept() })
        assertTrue(transferFrames.any { it.transferEnvelope.hasTransferChunkAck() })
        assertTrue(transferFrames.any { it.transferEnvelope.hasTransferVerifyAck() })

        var prevId = 0
        for (env in sentAll) {
            assertTrue("client_msg_id must be positive", env.clientMsgId > 0)
            assertTrue("client_msg_id must be strictly increasing", env.clientMsgId > prevId)
            assertEquals("server_msg_id must remain 0 on client frames", 0, env.serverMsgId)
            prevId = env.clientMsgId
        }
        assertTrue(transferFrames.first().clientMsgId > lastSessionMsgId)

        engine.shutdown()
        mgr.shutdown()
    }

    @Test
    fun `invalid non-positive client_msg_id provider is rejected safely`() {
        val policy = CapabilityPolicy(
            desktopToAndroidMask = AndroidTransferEngine.CAP_FILE_TRANSFER_BIT,
            androidToDesktopMask = AndroidTransferEngine.CAP_FILE_TRANSFER_BIT
        )
        val (mgr, repo, _) = setupAuthenticatedManager(policy)
        val tmpDir = Files.createTempDirectory("zeth_t258_bad").toFile()
        var sentCount = 0
        val engine = AndroidTransferEngine(
            repository = repo,
            sessionManager = mgr.sessionManager,
            authorizationManager = mgr.authorizationManager,
            storageProvider = MemoryStorageProvider(tmpDir, ByteArray(16) { 1 }),
            sendPairingEnvelopeBytes = {
                sentCount++
                true
            },
            clientMsgIdProvider = { 0 }
        )

        assertFalse(engine.startSendTransfer("content://test/payload.bin"))
        assertEquals(0, sentCount)

        engine.shutdown()
        mgr.shutdown()
    }
}
