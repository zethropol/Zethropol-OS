package org.zethropol.agent.app.transfer

import com.google.protobuf.ByteString
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test
import org.zethropol.agent.authorization.AuthReadyAckModel
import org.zethropol.agent.authorization.AuthReadyRequestModel
import org.zethropol.agent.authorization.AuthorizationManager
import org.zethropol.agent.authorization.Direction
import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.CapabilityPolicy
import org.zethropol.agent.persistence.InMemoryPairedDesktopRepository
import org.zethropol.agent.persistence.PairedDesktopRecord
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.proto.pairing.v1.PairingEnvelope
import org.zethropol.agent.proto.transfer.v1.TransferDirection
import org.zethropol.agent.proto.transfer.v1.TransferEnvelope
import org.zethropol.agent.proto.transfer.v1.TransferOffer
import org.zethropol.agent.proto.transfer.v1.TransferRejectReason
import org.zethropol.agent.protocol.CanonicalEncoding
import org.zethropol.agent.security.IdentityKeyStore
import org.zethropol.agent.session.DeviceSessionManager
import java.io.File
import java.nio.file.Files
import java.security.KeyPairGenerator
import java.security.MessageDigest
import java.security.spec.ECGenParameterSpec
import java.util.concurrent.CopyOnWriteArrayList
import java.util.concurrent.Executors

class FileTransferUiTest {

    private lateinit var tempDir: File
    private lateinit var repository: InMemoryPairedDesktopRepository
    private lateinit var authManager: AuthorizationManager
    private lateinit var sessionManager: DeviceSessionManager
    private lateinit var connSessionId: ByteArray
    private val serverId = DeviceId.parse("33333333-3333-4333-8333-333333333333").getOrNull()!!
    private val clientId = DeviceId.parse("44444444-4444-4444-8444-444444444444").getOrNull()!!
    private val sentFrames = CopyOnWriteArrayList<ByteArray>()

    @Before
    fun setUp() {
        tempDir = Files.createTempDirectory("zethropol_transfer_ui_test").toFile()
        repository = InMemoryPairedDesktopRepository()
        authManager = AuthorizationManager()
        val ks = SimpleTestKeyStore()
        sessionManager = DeviceSessionManager(ks, "ui_test_key", authManager)
        sentFrames.clear()
        TransferStateHolder.update(TransferSnapshot())
        TransferStateHolder.updatePendingOffer(null)

        val kpg = KeyPairGenerator.getInstance("EC").apply { initialize(ECGenParameterSpec("secp256r1")) }
        val srvKp = kpg.generateKeyPair()
        val pin = ByteArray(32) { 0x1A }
        val rec = PairedDesktopRecord(
            serverDeviceId = serverId,
            serverPubKeySpkiDer = srvKp.public.encoded,
            serverCertSha256Pin = pin,
            trustState = TrustState.TRUSTED,
            permissionsActive = true,
            capabilityPolicy = CapabilityPolicy(
                desktopToAndroidMask = AndroidTransferEngine.CAP_FILE_TRANSFER_BIT,
                androidToDesktopMask = AndroidTransferEngine.CAP_FILE_TRANSFER_BIT
            )
        )
        repository.upsert(rec)
        val srvNonce = ByteArray(32) { 0x2B }
        val cliNonce = ByteArray(32) { 0x3C }
        val (connHash, sid) = sessionManager.computeConnHashAndSessionId(pin, serverId, clientId, srvNonce, cliNonce)
        val sig = java.security.Signature.getInstance("SHA256withECDSA").apply {
            initSign(srvKp.private)
            update(CanonicalEncoding.buildSessionAuthServerSigInput(connHash))
        }.sign()
        assertTrue(sessionManager.verifyServerSessionAuthAndActivate(rec, clientId, srvNonce, cliNonce, sig).isSuccess)
        val req = AuthReadyRequestModel(
            Direction.ANDROID_TO_DESKTOP, sid, 1L, clientId, serverId, AndroidTransferEngine.CAP_FILE_TRANSFER_BIT
        )
        val digest = authManager.registerOutgoingRequest(req).getOrNull()!!
        assertTrue(
            authManager.applyIncomingAck(
                AuthReadyAckModel(
                    Direction.ANDROID_TO_DESKTOP, sid, 1L, digest, serverId, clientId,
                    AndroidTransferEngine.CAP_FILE_TRANSFER_BIT, true
                )
            ).isSuccess
        )
        connSessionId = sid
    }

    @After
    fun tearDown() {
        TransferStateHolder.update(TransferSnapshot())
        TransferStateHolder.updatePendingOffer(null)
        tempDir.deleteRecursively()
    }

    @Test
    fun incomingOffer_requiresExplicitUserAccept_rejectAndOverwriteApproval() {
        val storage = MinimalFakeStorage(tempDir)
        val engine = AndroidTransferEngine(
            repository = repository,
            sessionManager = sessionManager,
            authorizationManager = authManager,
            storageProvider = storage,
            sendPairingEnvelopeBytes = { sentFrames.add(it); true },
            onSnapshotChanged = { TransferStateHolder.update(it) },
            onPendingOfferChanged = { TransferStateHolder.updatePendingOffer(it) },
            requireUserAcceptForIncoming = true,
            scheduler = Executors.newSingleThreadScheduledExecutor()
        )

        val tid = ByteArray(16) { (0x60 + it).toByte() }
        val tidHex = tid.joinToString("") { "%02x".format(it) }
        val offerEnv = TransferEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connSessionId))
            .setTransferId(ByteString.copyFrom(tid))
            .setMsgSeq(1)
            .setTransferOffer(
                TransferOffer.newBuilder()
                    .setTransferId(ByteString.copyFrom(tid))
                    .setConnSessionId(ByteString.copyFrom(connSessionId))
                    .setDirection(TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID)
                    .setFileName("notes.pdf")
                    .setTotalBytes(2048)
                    .setMimeType("application/pdf")
                    .setChunkSize(65_536)
                    .setExpectedSha256(ByteString.copyFrom(ByteArray(32) { 0x05 }))
                    .build()
            ).build()

        // Offer is staged, NOT auto-accepted
        engine.handleIncomingTransferEnvelope(offerEnv)
        assertTrue(sentFrames.isEmpty())
        val pending = TransferStateHolder.pendingOffer.value
        assertNotNull(pending)
        assertEquals("notes.pdf", pending!!.fileName)
        assertEquals(serverId.value, pending.senderDeviceId)

        // User rejects offer -> sends TRANSFER_REJECT_USER_REJECTED and clears pendingOffer
        assertTrue(engine.rejectPendingIncomingOffer(tidHex))
        assertNull(TransferStateHolder.pendingOffer.value)
        val reject = PairingEnvelope.parseFrom(sentFrames.last()).transferEnvelope.transferReject
        assertEquals(TransferRejectReason.TRANSFER_REJECT_USER_REJECTED, reject.reason)

        // Offer again, destination exists, user accepts WITH overwriteApproved = false -> rejected
        storage.existingDest = true
        engine.handleIncomingTransferEnvelope(offerEnv)
        assertFalse(engine.acceptPendingIncomingOffer(tidHex, "content://fake/dest/notes.pdf", overwriteApproved = false))
        val owReject = PairingEnvelope.parseFrom(sentFrames.last()).transferEnvelope.transferReject
        assertEquals(TransferRejectReason.TRANSFER_REJECT_OVERWRITE_REQUIRED, owReject.reason)

        // Offer again, user explicitly approves overwrite -> accepted and StateFlow reflects IN_PROGRESS
        engine.handleIncomingTransferEnvelope(offerEnv)
        assertTrue(engine.acceptPendingIncomingOffer(tidHex, "content://fake/dest/notes.pdf", overwriteApproved = true))
        val accept = PairingEnvelope.parseFrom(sentFrames.last()).transferEnvelope.transferAccept
        assertTrue(accept.accepted)
        assertEquals(AndroidTransferState.IN_PROGRESS, TransferStateHolder.snapshot.value.state)

        // Pause / Resume / Cancel controls update StateFlow
        assertTrue(engine.pauseActiveTransfer())
        assertEquals(AndroidTransferState.PAUSED, TransferStateHolder.snapshot.value.state)
        assertTrue(engine.resumeActiveTransfer())
        assertEquals(AndroidTransferState.IN_PROGRESS, TransferStateHolder.snapshot.value.state)
        assertTrue(engine.cancelActiveTransfer())
        assertEquals(AndroidTransferState.CANCELLED, TransferStateHolder.snapshot.value.state)
        engine.shutdown()
    }

    @Test
    fun errorFormatter_coversAllSecurityAndErrorCases() {
        val cases = listOf(
            "untrusted_peer" to "Trusted",
            "capability_denied" to "izni",
            "connection_lost" to "Bağlantı",
            "insufficient_storage" to "depolama",
            "overwrite_required" to "üzerine yazma",
            "resume_metadata_mismatch" to "devam ettirilemedi",
            "sha256_mismatch" to "SHA-256",
            "source_file_modified_during_transfer" to "değiştiği",
            "saf_commit_io_error:IOException" to "SAF"
        )
        for ((code, expectedSubstr) in cases) {
            val formatted = TransferErrorFormatter.format(code)
            assertNotNull("Expected formatted error for $code", formatted)
            assertTrue(
                "Expected '$expectedSubstr' in '${formatted!!.userMessage}'",
                formatted.userMessage.contains(expectedSubstr, ignoreCase = true)
            )
            assertEquals(code, formatted.technicalDetail)
        }
        assertNull(TransferErrorFormatter.format(null))
        assertEquals("512 B", formatByteSize(512))
        assertEquals("2.0 KB", formatByteSize(2048))
        assertEquals("1.00 MB", formatByteSize(1024L * 1024L))
    }

    private class SimpleTestKeyStore : IdentityKeyStore {
        private val kp = KeyPairGenerator.getInstance("EC").apply {
            initialize(ECGenParameterSpec("secp256r1"))
        }.generateKeyPair()

        override fun ensureKeyPair(alias: String): AgentResult<ByteArray> = AgentResult.Success(kp.public.encoded)
        override fun getPublicKeySpkiDer(alias: String): AgentResult<ByteArray> = AgentResult.Success(kp.public.encoded)
        override fun deleteKeyPair(alias: String): AgentResult<Unit> = AgentResult.Success(Unit)
        override fun signSha256Ecdsa(alias: String, data: ByteArray): AgentResult<ByteArray> =
            AgentResult.Failure(AgentError(AgentErrorCode.CRYPTO_ERROR, "unused"))
    }

    private class MinimalFakeStorage(private val root: File) : TransferStorageProvider {
        var existingDest = false
        private val metas = HashMap<String, TransferResumeMetadata>()

        override fun openSource(sourceUri: String): SourceFileHandle? = null
        override fun checkAvailableStorageBytes(): Long = 10_000_000L
        override fun getStagingFile(transferIdHex: String): File = File(root, "$transferIdHex.part")
        override fun loadResumeMetadata(transferIdHex: String): TransferResumeMetadata? = metas[transferIdHex]
        override fun saveResumeMetadata(metadata: TransferResumeMetadata): Boolean {
            metas[metadata.transferIdHex] = metadata
            return true
        }
        override fun deleteStagingAndMetadata(transferIdHex: String) {
            getStagingFile(transferIdHex).delete()
            metas.remove(transferIdHex)
        }
        override fun destinationExists(targetUri: String): Boolean = existingDest
        override fun commitStagingToDestination(stagingFile: File, targetUri: String, expectedSha256: ByteArray): CommitResult =
            CommitResult.Success(CommitStrategy.VERIFIED_SAF_COPY, MessageDigest.getInstance("SHA-256").digest())
    }
}
