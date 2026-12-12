package org.zethropol.agent.app

import com.google.protobuf.ByteString
import okhttp3.WebSocketListener
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.service.AgentConnectionState
import org.zethropol.agent.app.service.PersistentConnectionManager
import org.zethropol.agent.app.transfer.AndroidTransferEngine
import org.zethropol.agent.app.transfer.AndroidTransferState
import org.zethropol.agent.app.transfer.CommitResult
import org.zethropol.agent.app.transfer.CommitStrategy
import org.zethropol.agent.app.transfer.PendingOutboundOverwrite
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
import org.zethropol.agent.proto.transfer.v1.TransferEnvelope
import org.zethropol.agent.proto.transfer.v1.TransferReject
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

class Stage25102OverwriteAndPermissionSyncTest {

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

    private class SimpleStorage(private val rootDir: File) : TransferStorageProvider {
        private val payload = "stage-2-5-10-2-test".toByteArray()
        override fun openSource(uri: String): SourceFileHandle = object : SourceFileHandle {
            override val info = SourceFileInfo(uri, "demo.bin", payload.size.toLong(), "application/octet-stream")
            override fun openInputStream(): InputStream = ByteArrayInputStream(payload)
            override fun close() {}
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

    private data class TestRig(
        val mgr: PersistentConnectionManager,
        val repo: InMemoryPairedDesktopRepository,
        val sent: MutableList<PairingEnvelope>,
        val listener: WebSocketListener,
        val fakeWs: okhttp3.WebSocket,
        val srvId: DeviceId,
        val cliId: DeviceId,
        val connId: ByteArray
    )

    private fun createRig(
        initialPolicy: CapabilityPolicy,
        initialServerGrant: Long
    ): TestRig {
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
                capabilityPolicy = initialPolicy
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
                            .setGrantedCapabilities(initialServerGrant and authReq.requestedCapabilities)
                            .setReady(true)
                            .build()
                    ).build().toByteArray()
            )
        )
        assertEquals(AgentConnectionState.CONNECTED, mgr.currentSnapshot.state)
        return TestRig(mgr, repo, sent, listener, fakeWs, srvId, cliId, connId)
    }

    @Test
    fun `receiver-decides protocol sends TransferOffer to Linux and handles PERMISSION_DENIED and live AuthReady refresh`() {
        val rig = createRig(
            initialPolicy = CapabilityPolicy(0L, 0L),
            initialServerGrant = 0L
        )
        val tmpDir = Files.createTempDirectory("zeth_t25102_perm").toFile()
        val engine = AndroidTransferEngine(
            repository = rig.repo,
            sessionManager = rig.mgr.sessionManager,
            authorizationManager = rig.mgr.authorizationManager,
            storageProvider = SimpleStorage(tmpDir),
            sendPairingEnvelopeBytes = { rig.mgr.sendPairingEnvelopeBytes(it) },
            clientMsgIdProvider = { rig.mgr.nextClientMsgId() }
        )

        // 1. Even with Android local mask = 0 and initial granted = 0, Android sends TransferOffer so Linux decides
        val tid = ByteArray(16) { 0x42 }
        assertTrue(engine.startSendTransfer("content://test/demo.bin", explicitTransferId = tid))
        assertEquals(AndroidTransferState.OFFERING, engine.currentSnapshot.state)

        // 2. Linux rejects with PERMISSION_DENIED -> Android terminates in FAILED state
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(rig.connId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(1L)
                .setTransferReject(
                    TransferReject.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setReason(TransferRejectReason.TRANSFER_REJECT_PERMISSION_DENIED)
                        .setDetailCode("LINUX_PERMISSION_DENIED")
                        .build()
                ).build()
        )
        assertEquals(AndroidTransferState.FAILED, engine.currentSnapshot.state)
        assertEquals(TransferRejectReason.TRANSFER_REJECT_PERMISSION_DENIED.name, engine.currentSnapshot.errorDetail)

        // 3. AuthReady refresh still transitions granted 0 -> 1 cleanly
        assertTrue(rig.repo.updateCapabilityPolicy(rig.srvId, CapabilityPolicy(0L, AndroidTransferEngine.CAP_FILE_TRANSFER_BIT)))
        assertTrue(rig.mgr.refreshCapabilitiesForActiveSession())
        val refreshReq = rig.sent.last { it.hasAuthReadyRequest() }.authReadyRequest
        assertEquals(AndroidTransferEngine.CAP_FILE_TRANSFER_BIT, refreshReq.requestedCapabilities)

        engine.shutdown()
        rig.mgr.shutdown()
    }

    @Test
    fun `outbound overwrite prompt, confirm with new transferId, dismiss, and offering timeout guard late frames`() {
        val rig = createRig(
            initialPolicy = CapabilityPolicy(0L, AndroidTransferEngine.CAP_FILE_TRANSFER_BIT),
            initialServerGrant = AndroidTransferEngine.CAP_FILE_TRANSFER_BIT
        )
        val tmpDir = Files.createTempDirectory("zeth_t25102_ow").toFile()
        var pendingPrompt: PendingOutboundOverwrite? = null
        val engine = AndroidTransferEngine(
            repository = rig.repo,
            sessionManager = rig.mgr.sessionManager,
            authorizationManager = rig.mgr.authorizationManager,
            storageProvider = SimpleStorage(tmpDir),
            sendPairingEnvelopeBytes = { rig.mgr.sendPairingEnvelopeBytes(it) },
            onPendingOutboundOverwriteChanged = { pendingPrompt = it },
            ackTimeoutMs = 80L,
            clientMsgIdProvider = { rig.mgr.nextClientMsgId() }
        )

        // 1. Send with overwrite=false -> receive OVERWRITE_REQUIRED -> prompt appears with sourceUri
        val tid1 = ByteArray(16) { 0x11 }
        assertTrue(engine.startSendTransfer("content://test/demo.bin", overwriteRequested = false, explicitTransferId = tid1))
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(rig.connId))
                .setTransferId(ByteString.copyFrom(tid1))
                .setMsgSeq(1L)
                .setTransferReject(
                    TransferReject.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid1))
                        .setReason(TransferRejectReason.TRANSFER_REJECT_OVERWRITE_REQUIRED)
                        .setDetailCode("OVERWRITE_REQUIRED")
                        .build()
                ).build()
        )
        assertNotNull(pendingPrompt)
        assertEquals("content://test/demo.bin", pendingPrompt!!.sourceUri)
        assertEquals("demo.bin", pendingPrompt!!.fileName)

        // 2. Dismiss prompt -> transitions to CANCELLED and clears prompt
        engine.dismissPendingOutboundOverwrite()
        assertNull(pendingPrompt)
        assertEquals(AndroidTransferState.CANCELLED, engine.currentSnapshot.state)

        // 3. Confirm overwrite -> sends new TransferOffer with overwriteRequested=true and a NEW transferId
        assertTrue(engine.confirmPendingOutboundOverwrite("content://test/demo.bin"))
        val offer2 = rig.sent.last { it.hasTransferEnvelope() && it.transferEnvelope.hasTransferOffer() }.transferEnvelope.transferOffer
        assertTrue(offer2.overwriteRequested)
        assertFalse(offer2.transferId.toByteArray().contentEquals(tid1))

        // 4. Wait for OFFERING timeout (80ms) -> FAILED(offer_timeout), and late TransferAccept MUST NOT corrupt terminal state
        Thread.sleep(220L)
        assertEquals(AndroidTransferState.FAILED, engine.currentSnapshot.state)
        assertEquals("offer_timeout", engine.currentSnapshot.errorDetail)

        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(rig.connId))
                .setTransferId(offer2.transferId)
                .setMsgSeq(2L)
                .setTransferAccept(
                    TransferAccept.newBuilder()
                        .setTransferId(offer2.transferId)
                        .setAccepted(true)
                        .setResumeOffset(0L)
                        .setInitialWindowCredits(4)
                        .build()
                ).build()
        )
        assertEquals(AndroidTransferState.FAILED, engine.currentSnapshot.state)
        assertEquals("offer_timeout", engine.currentSnapshot.errorDetail)

        engine.shutdown()
        rig.mgr.shutdown()
    }
}
