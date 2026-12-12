package org.zethropol.agent.app.transfer

import com.google.protobuf.ByteString
import org.junit.After
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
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
import org.zethropol.agent.proto.transfer.v1.TransferAccept
import org.zethropol.agent.proto.transfer.v1.TransferChunk
import org.zethropol.agent.proto.transfer.v1.TransferChunkAck
import org.zethropol.agent.proto.transfer.v1.TransferComplete
import org.zethropol.agent.proto.transfer.v1.TransferControl
import org.zethropol.agent.proto.transfer.v1.TransferControlAction
import org.zethropol.agent.proto.transfer.v1.TransferDirection
import org.zethropol.agent.proto.transfer.v1.TransferEnvelope
import org.zethropol.agent.proto.transfer.v1.TransferOffer
import org.zethropol.agent.proto.transfer.v1.TransferReject
import org.zethropol.agent.proto.transfer.v1.TransferRejectReason
import org.zethropol.agent.proto.transfer.v1.TransferVerifyAck
import org.zethropol.agent.proto.transfer.v1.TransferVerifyError
import org.zethropol.agent.protocol.CanonicalEncoding
import org.zethropol.agent.protocol.TransferProtocolValidator
import org.zethropol.agent.security.IdentityKeyStore
import org.zethropol.agent.session.DeviceSessionManager
import java.io.ByteArrayInputStream
import java.io.File
import java.io.FileInputStream
import java.io.InputStream
import java.nio.file.Files
import java.security.KeyPairGenerator
import java.security.MessageDigest
import java.security.spec.ECGenParameterSpec
import java.util.concurrent.CopyOnWriteArrayList
import java.util.concurrent.Executors

class AndroidTransferEngineTest {

    private lateinit var tempDir: File
    private lateinit var storage: FakeTransferStorageProvider
    private lateinit var repository: InMemoryPairedDesktopRepository
    private lateinit var keyStore: TestKeyStore
    private lateinit var authManager: AuthorizationManager
    private lateinit var sessionManager: DeviceSessionManager
    private val serverId: DeviceId = DeviceId.parse("11111111-1111-4111-8111-111111111111").getOrNull()!!
    private val clientId: DeviceId = DeviceId.parse("22222222-2222-4222-8222-222222222222").getOrNull()!!
    private lateinit var connSessionId: ByteArray
    private val sentFrames = CopyOnWriteArrayList<ByteArray>()

    @Before
    fun setUp() {
        tempDir = Files.createTempDirectory("zethropol_transfer_test").toFile()
        storage = FakeTransferStorageProvider(tempDir)
        repository = InMemoryPairedDesktopRepository()
        keyStore = TestKeyStore()
        authManager = AuthorizationManager()
        sessionManager = DeviceSessionManager(keyStore, "test_client_key", authManager)
        sentFrames.clear()
        connSessionId = establishTrustedSession(
            trustState = TrustState.TRUSTED,
            permissionsActive = true,
            desktopToAndroidMask = AndroidTransferEngine.CAP_FILE_TRANSFER_BIT,
            androidToDesktopMask = AndroidTransferEngine.CAP_FILE_TRANSFER_BIT
        )
    }

    @After
    fun tearDown() {
        tempDir.deleteRecursively()
    }

    private fun establishTrustedSession(
        trustState: TrustState,
        permissionsActive: Boolean,
        desktopToAndroidMask: Long,
        androidToDesktopMask: Long
    ): ByteArray {
        val kpg = KeyPairGenerator.getInstance("EC")
        kpg.initialize(ECGenParameterSpec("secp256r1"))
        val serverKp = kpg.generateKeyPair()
        val pin = ByteArray(32) { 0x11 }
        val record = PairedDesktopRecord(
            serverDeviceId = serverId,
            serverPubKeySpkiDer = serverKp.public.encoded,
            serverCertSha256Pin = pin,
            trustState = trustState,
            permissionsActive = permissionsActive,
            capabilityPolicy = CapabilityPolicy(
                desktopToAndroidMask = desktopToAndroidMask,
                androidToDesktopMask = androidToDesktopMask
            )
        )
        repository.upsert(record)

        val srvNonce = ByteArray(32) { 0x22 }
        val cliNonce = ByteArray(32) { 0x33 }
        val (connHash, sid) = sessionManager.computeConnHashAndSessionId(pin, serverId, clientId, srvNonce, cliNonce)
        if (trustState == TrustState.TRUSTED) {
            val sig = java.security.Signature.getInstance("SHA256withECDSA").apply {
                initSign(serverKp.private)
                update(CanonicalEncoding.buildSessionAuthServerSigInput(connHash))
            }.sign()
            val res = sessionManager.verifyServerSessionAuthAndActivate(record, clientId, srvNonce, cliNonce, sig)
            assertTrue(res.isSuccess)
            val req = AuthReadyRequestModel(
                direction = Direction.ANDROID_TO_DESKTOP,
                connSessionId = sid,
                requestId = 1L,
                senderDeviceId = clientId,
                receiverDeviceId = serverId,
                requestedCapabilities = androidToDesktopMask
            )
            val digest = authManager.registerOutgoingRequest(req).getOrNull()!!
            val ackRes = authManager.applyIncomingAck(
                AuthReadyAckModel(
                    direction = Direction.ANDROID_TO_DESKTOP,
                    connSessionId = sid,
                    requestId = 1L,
                    requestDigest = digest,
                    responderDeviceId = serverId,
                    peerDeviceId = clientId,
                    grantedCapabilities = androidToDesktopMask,
                    ready = permissionsActive
                )
            )
            assertTrue(ackRes.isSuccess)
        }
        return sid
    }

    private fun createEngine(
        targetUriProvider: (TransferOffer) -> String? = { "content://fake/dest/${it.fileName}" },
        overwriteApprovalProvider: (TransferOffer) -> Boolean = { it.overwriteRequested },
        ackTimeoutMs: Long = TransferProtocolValidator.ACK_TIMEOUT_MS
    ): AndroidTransferEngine = AndroidTransferEngine(
        repository = repository,
        sessionManager = sessionManager,
        authorizationManager = authManager,
        storageProvider = storage,
        sendPairingEnvelopeBytes = { bytes ->
            sentFrames.add(bytes)
            true
        },
        targetUriProvider = targetUriProvider,
        overwriteApprovalProvider = overwriteApprovalProvider,
        onSnapshotChanged = {},
        scheduler = Executors.newSingleThreadScheduledExecutor(),
        ackTimeoutMs = ackTimeoutMs
    )

    private fun parseLastSentTransferEnvelope(): TransferEnvelope {
        val pe = PairingEnvelope.parseFrom(sentFrames.last())
        assertEquals(PairingEnvelope.PayloadCase.TRANSFER_ENVELOPE, pe.payloadCase)
        return pe.transferEnvelope
    }

    private fun makeTransferId(seed: Byte = 0x5A): ByteArray = ByteArray(16) { (seed + it).toByte() }
    private fun sha256(data: ByteArray): ByteArray = MessageDigest.getInstance("SHA-256").digest(data)

    @Test
    fun receiveTransfer_fullChunkedWithFinalShortChunk_andVerifiedSafCopy() {
        val engine = createEngine()
        val payload = ByteArray(65_536 + 1234) { (it % 251).toByte() }
        val expectedSha = sha256(payload)
        val tid = makeTransferId(0x10)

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
                    .setFileName("report.bin")
                    .setTotalBytes(payload.size.toLong())
                    .setMimeType("application/octet-stream")
                    .setChunkSize(65_536)
                    .setExpectedSha256(ByteString.copyFrom(expectedSha))
                    .build()
            ).build()

        engine.handleIncomingTransferEnvelope(offerEnv)
        val accept = parseLastSentTransferEnvelope()
        assertEquals(TransferEnvelope.PayloadCase.TRANSFER_ACCEPT, accept.payloadCase)
        assertTrue(accept.transferAccept.accepted)
        assertEquals(0L, accept.transferAccept.resumeOffset)
        assertEquals(4, accept.transferAccept.initialWindowCredits)

        // Chunk 0 (full 64 KiB)
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(2)
                .setTransferChunk(
                    TransferChunk.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setChunkIndex(0)
                        .setOffset(0)
                        .setData(ByteString.copyFrom(payload, 0, 65_536))
                        .build()
                ).build()
        )
        assertEquals(65_536L, parseLastSentTransferEnvelope().transferChunkAck.ackedOffset)

        // Chunk 1 (final short chunk: 1234 bytes)
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(3)
                .setTransferChunk(
                    TransferChunk.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setChunkIndex(1)
                        .setOffset(65_536)
                        .setData(ByteString.copyFrom(payload, 65_536, 1234))
                        .build()
                ).build()
        )
        assertEquals(payload.size.toLong(), parseLastSentTransferEnvelope().transferChunkAck.ackedOffset)

        // TransferComplete
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(4)
                .setTransferComplete(
                    TransferComplete.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setFinalSha256(ByteString.copyFrom(expectedSha))
                        .setTotalBytesSent(payload.size.toLong())
                        .build()
                ).build()
        )
        val verifyAck = parseLastSentTransferEnvelope().transferVerifyAck
        assertTrue(verifyAck.verified)
        assertEquals(TransferVerifyError.TRANSFER_VERIFY_NONE, verifyAck.errorCode)
        assertEquals(AndroidTransferState.COMPLETED, engine.currentSnapshot.state)
        assertEquals(CommitStrategy.VERIFIED_SAF_COPY, engine.currentSnapshot.commitStrategy)
        assertArrayEquals(payload, storage.committedDestinations["content://fake/dest/report.bin"])
        engine.shutdown()
    }

    @Test
    fun receiveTransfer_sha256Mismatch_failsAndRejectsVerifyAck() {
        val engine = createEngine()
        val payload = ByteArray(1024) { 0x42 }
        val wrongSha = ByteArray(32) { 0x7F }
        val tid = makeTransferId(0x11)

        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(1)
                .setTransferOffer(
                    TransferOffer.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setConnSessionId(ByteString.copyFrom(connSessionId))
                        .setDirection(TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID)
                        .setFileName("bad.bin")
                        .setTotalBytes(1024)
                        .setChunkSize(65_536)
                        .setExpectedSha256(ByteString.copyFrom(wrongSha))
                        .build()
                ).build()
        )
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(2)
                .setTransferChunk(
                    TransferChunk.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setChunkIndex(0)
                        .setOffset(0)
                        .setData(ByteString.copyFrom(payload))
                        .build()
                ).build()
        )
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(3)
                .setTransferComplete(
                    TransferComplete.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setFinalSha256(ByteString.copyFrom(wrongSha))
                        .setTotalBytesSent(1024)
                        .build()
                ).build()
        )
        val verifyAck = parseLastSentTransferEnvelope().transferVerifyAck
        assertFalse(verifyAck.verified)
        assertEquals(TransferVerifyError.TRANSFER_VERIFY_SHA256_MISMATCH, verifyAck.errorCode)
        assertEquals(AndroidTransferState.FAILED, engine.currentSnapshot.state)
        engine.shutdown()
    }

    @Test
    fun sendTransfer_chunking_windowCredits_andVerifyAckSuccess() {
        val engine = createEngine()
        val data = ByteArray(65_536 * 2 + 500) { (it % 199).toByte() }
        storage.sources["content://fake/src/video.bin"] = FakeSource("video.bin", data, "application/octet-stream")

        val tid = makeTransferId(0x20)
        assertTrue(engine.startSendTransfer("content://fake/src/video.bin", explicitTransferId = tid))
        val offer = parseLastSentTransferEnvelope().transferOffer
        assertEquals("video.bin", offer.fileName)
        assertEquals(data.size.toLong(), offer.totalBytes)
        assertArrayEquals(sha256(data), offer.expectedSha256.toByteArray())

        // Grant only 1 credit at a time to verify backpressure/window credits
        sentFrames.clear()
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(1)
                .setTransferAccept(
                    TransferAccept.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setAccepted(true)
                        .setResumeOffset(0)
                        .setInitialWindowCredits(1)
                        .build()
                ).build()
        )
        assertEquals(1, sentFrames.size)
        val chunk0 = parseLastSentTransferEnvelope().transferChunk
        assertEquals(0L, chunk0.offset)
        assertEquals(65_536, chunk0.data.size())

        // ACK chunk 0 -> sends chunk 1
        sentFrames.clear()
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(2)
                .setTransferChunkAck(
                    TransferChunkAck.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setAckedOffset(65_536)
                        .setWindowCredits(2)
                        .build()
                ).build()
        )
        assertEquals(2, sentFrames.size) // chunk 1 (65536) + chunk 2 (500)

        // ACK all bytes -> sends TransferComplete
        sentFrames.clear()
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(3)
                .setTransferChunkAck(
                    TransferChunkAck.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setAckedOffset(data.size.toLong())
                        .setWindowCredits(1)
                        .build()
                ).build()
        )
        assertEquals(TransferEnvelope.PayloadCase.TRANSFER_COMPLETE, parseLastSentTransferEnvelope().payloadCase)

        // Receive TransferVerifyAck(verified=true)
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(4)
                .setTransferVerifyAck(
                    TransferVerifyAck.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setVerified(true)
                        .setErrorCode(TransferVerifyError.TRANSFER_VERIFY_NONE)
                        .build()
                ).build()
        )
        assertEquals(AndroidTransferState.COMPLETED, engine.currentSnapshot.state)
        engine.shutdown()
    }

    @Test
    fun sendTransfer_sourceFileModifiedMidTransfer_cancelsAndFails() {
        val engine = createEngine()
        val original = ByteArray(65_536 + 100) { 0x0A }
        val fakeSrc = FakeSource("mutable.bin", original.copyOf(), "application/octet-stream")
        storage.sources["content://fake/src/mutable.bin"] = fakeSrc

        val tid = makeTransferId(0x21)
        assertTrue(engine.startSendTransfer("content://fake/src/mutable.bin", explicitTransferId = tid))

        // Mutate underlying source bytes before accept
        fakeSrc.bytes[10] = 0x7F

        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(1)
                .setTransferAccept(
                    TransferAccept.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setAccepted(true)
                        .setResumeOffset(0)
                        .setInitialWindowCredits(4)
                        .build()
                ).build()
        )
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(2)
                .setTransferChunkAck(
                    TransferChunkAck.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setAckedOffset(original.size.toLong())
                        .setWindowCredits(1)
                        .build()
                ).build()
        )
        assertEquals(AndroidTransferState.FAILED, engine.currentSnapshot.state)
        assertEquals("source_file_modified_during_transfer", engine.currentSnapshot.errorDetail)
        assertEquals(TransferControlAction.TRANSFER_CONTROL_CANCEL, parseLastSentTransferEnvelope().transferControl.action)
        engine.shutdown()
    }

    @Test
    fun sendTransfer_ackTimeout_retriesAndFailsAfterMaxRetries() {
        val engine = createEngine(ackTimeoutMs = 40L)
        val data = ByteArray(1024) { 0x33 }
        storage.sources["content://fake/src/timeout.bin"] = FakeSource("timeout.bin", data, "application/octet-stream")
        val tid = makeTransferId(0x22)
        assertTrue(engine.startSendTransfer("content://fake/src/timeout.bin", explicitTransferId = tid))
        sentFrames.clear()

        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(1)
                .setTransferAccept(
                    TransferAccept.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setAccepted(true)
                        .setResumeOffset(0)
                        .setInitialWindowCredits(1)
                        .build()
                ).build()
        )
        Thread.sleep(350L)
        assertEquals(AndroidTransferState.FAILED, engine.currentSnapshot.state)
        assertEquals("ack_timeout", engine.currentSnapshot.errorDetail)
        engine.shutdown()
    }

    @Test
    fun pauseResumeCancel_andConnectionLoss_andAppRestartResume() {
        val engine = createEngine()
        val payload = ByteArray(65_536 * 2) { (it % 127).toByte() }
        val expectedSha = sha256(payload)
        val tid = makeTransferId(0x30)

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
                    .setFileName("resume.bin")
                    .setTotalBytes(payload.size.toLong())
                    .setChunkSize(65_536)
                    .setExpectedSha256(ByteString.copyFrom(expectedSha))
                    .build()
            ).build()

        engine.handleIncomingTransferEnvelope(offerEnv)
        assertTrue(engine.pauseActiveTransfer())
        assertEquals(AndroidTransferState.PAUSED, engine.currentSnapshot.state)
        assertTrue(engine.resumeActiveTransfer())
        assertEquals(AndroidTransferState.IN_PROGRESS, engine.currentSnapshot.state)

        // Receive first 64 KiB chunk
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(2)
                .setTransferChunk(
                    TransferChunk.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setChunkIndex(0)
                        .setOffset(0)
                        .setData(ByteString.copyFrom(payload, 0, 65_536))
                        .build()
                ).build()
        )

        // Simulate connection loss
        engine.onConnectionLost()
        assertEquals(AndroidTransferState.PAUSED_DISCONNECTED, engine.currentSnapshot.state)
        engine.shutdown()

        // Simulate app restart with a brand new engine instance sharing the same persisted storage
        val restartedEngine = createEngine()
        restartedEngine.handleIncomingTransferEnvelope(offerEnv)
        val accept = parseLastSentTransferEnvelope().transferAccept
        assertTrue(accept.accepted)
        assertEquals(65_536L, accept.resumeOffset)

        // Cancel on restarted engine cleans up staging
        assertTrue(restartedEngine.cancelActiveTransfer())
        assertEquals(AndroidTransferState.CANCELLED, restartedEngine.currentSnapshot.state)
        assertFalse(storage.getStagingFile(tid.joinToString("") { "%02x".format(it) }).exists())
        restartedEngine.shutdown()
    }

    @Test
    fun resumeMetadataMismatch_isRejected() {
        val engine = createEngine()
        val tid = makeTransferId(0x31)
        val tidHex = tid.joinToString("") { "%02x".format(it) }
        val staging = storage.getStagingFile(tidHex)
        staging.writeBytes(ByteArray(1024) { 0x01 })
        storage.saveResumeMetadata(
            TransferResumeMetadata(
                transferIdHex = tidHex,
                sourceDeviceId = serverId.value,
                direction = TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID.name,
                fileName = "mismatch.bin",
                totalBytes = 2048L,
                chunkSize = 65_536,
                expectedSha256Hex = ByteArray(32) { 0x11 }.joinToString("") { "%02x".format(it) },
                targetUri = null,
                receivedBytes = 1024L
            )
        )

        // Offer has DIFFERENT expectedSha256 (even though size is 2048) -> MUST reject
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(1)
                .setTransferOffer(
                    TransferOffer.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setConnSessionId(ByteString.copyFrom(connSessionId))
                        .setDirection(TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID)
                        .setFileName("mismatch.bin")
                        .setTotalBytes(2048L)
                        .setChunkSize(65_536)
                        .setExpectedSha256(ByteString.copyFrom(ByteArray(32) { 0x22 }))
                        .build()
                ).build()
        )
        assertEquals(
            TransferRejectReason.TRANSFER_REJECT_RESUME_METADATA_MISMATCH,
            parseLastSentTransferEnvelope().transferReject.reason
        )
        engine.shutdown()
    }

    @Test
    fun securityAndBoundaryRejections_overwrite_storage_untrusted_unauthorized_session_invalidId_oversized() {
        // 1. Overwrite required when destination exists and not approved
        storage.existingDestinations.add("content://fake/dest/exists.bin")
        val engine = createEngine(overwriteApprovalProvider = { false })
        val tid = makeTransferId(0x40)
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(1)
                .setTransferOffer(
                    TransferOffer.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setConnSessionId(ByteString.copyFrom(connSessionId))
                        .setDirection(TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID)
                        .setFileName("exists.bin")
                        .setTotalBytes(100)
                        .setChunkSize(65_536)
                        .setExpectedSha256(ByteString.copyFrom(ByteArray(32) { 1 }))
                        .setOverwriteRequested(false)
                        .build()
                ).build()
        )
        assertEquals(
            TransferRejectReason.TRANSFER_REJECT_OVERWRITE_REQUIRED,
            parseLastSentTransferEnvelope().transferReject.reason
        )

        // 2. Insufficient storage
        storage.availableBytes = 50L
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(makeTransferId(0x41)))
                .setMsgSeq(1)
                .setTransferOffer(
                    TransferOffer.newBuilder()
                        .setTransferId(ByteString.copyFrom(makeTransferId(0x41)))
                        .setConnSessionId(ByteString.copyFrom(connSessionId))
                        .setDirection(TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID)
                        .setFileName("big.bin")
                        .setTotalBytes(500)
                        .setChunkSize(65_536)
                        .setExpectedSha256(ByteString.copyFrom(ByteArray(32) { 2 }))
                        .build()
                ).build()
        )
        assertEquals(
            TransferRejectReason.TRANSFER_REJECT_STORAGE_FULL,
            parseLastSentTransferEnvelope().transferReject.reason
        )
        storage.availableBytes = 100_000_000L

        // 3. Wrong conn_session_id
        val wrongSid = ByteArray(16) { 0x7E }
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(wrongSid))
                .setTransferId(ByteString.copyFrom(makeTransferId(0x42)))
                .setMsgSeq(1)
                .setTransferOffer(
                    TransferOffer.newBuilder()
                        .setTransferId(ByteString.copyFrom(makeTransferId(0x42)))
                        .setConnSessionId(ByteString.copyFrom(wrongSid))
                        .setDirection(TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID)
                        .setFileName("stale.bin")
                        .setTotalBytes(10)
                        .setChunkSize(65_536)
                        .setExpectedSha256(ByteString.copyFrom(ByteArray(32) { 3 }))
                        .build()
                ).build()
        )
        assertEquals(
            TransferRejectReason.TRANSFER_REJECT_INVALID_SESSION,
            parseLastSentTransferEnvelope().transferReject.reason
        )

        // 4. Invalid transfer ID (not 16 bytes) & oversized message (>128 KiB) safely ignored
        val beforeCount = sentFrames.size
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(byteArrayOf(1, 2, 3)))
                .setMsgSeq(1)
                .build()
        )
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(makeTransferId(0x43)))
                .setMsgSeq(1)
                .setTransferChunk(
                    TransferChunk.newBuilder()
                        .setTransferId(ByteString.copyFrom(makeTransferId(0x43)))
                        .setData(ByteString.copyFrom(ByteArray(140_000)))
                        .build()
                ).build()
        )
        assertEquals(beforeCount, sentFrames.size)

        // 5. Unauthorized capability (desktopToAndroidMask = 0)
        val rec = repository.findByDeviceId(serverId)!!
        repository.upsert(rec.copy(capabilityPolicy = CapabilityPolicy(0L, 0L)))
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(makeTransferId(0x44)))
                .setMsgSeq(1)
                .setTransferOffer(
                    TransferOffer.newBuilder()
                        .setTransferId(ByteString.copyFrom(makeTransferId(0x44)))
                        .setConnSessionId(ByteString.copyFrom(connSessionId))
                        .setDirection(TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID)
                        .setFileName("nocap.bin")
                        .setTotalBytes(10)
                        .setChunkSize(65_536)
                        .setExpectedSha256(ByteString.copyFrom(ByteArray(32) { 4 }))
                        .build()
                ).build()
        )
        assertEquals(
            TransferRejectReason.TRANSFER_REJECT_PERMISSION_DENIED,
            parseLastSentTransferEnvelope().transferReject.reason
        )

        // 6. Untrusted peer
        repository.upsert(rec.copy(trustState = TrustState.REVOKED))
        assertFalse(engine.startSendTransfer("content://fake/src/any.bin"))
        engine.shutdown()
    }

    @Test
    fun safReadAndWriteErrors_handledSafely() {
        val engine = createEngine()
        // Unreadable SAF source
        assertFalse(engine.startSendTransfer("content://fake/src/missing.bin"))

        // SAF destination write failure
        storage.failCommit = true
        val data = ByteArray(128) { 0x55 }
        val sha = sha256(data)
        val tid = makeTransferId(0x50)
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(1)
                .setTransferOffer(
                    TransferOffer.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setConnSessionId(ByteString.copyFrom(connSessionId))
                        .setDirection(TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID)
                        .setFileName("writefail.bin")
                        .setTotalBytes(128)
                        .setChunkSize(65_536)
                        .setExpectedSha256(ByteString.copyFrom(sha))
                        .build()
                ).build()
        )
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(2)
                .setTransferChunk(
                    TransferChunk.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setChunkIndex(0)
                        .setOffset(0)
                        .setData(ByteString.copyFrom(data))
                        .build()
                ).build()
        )
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connSessionId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(3)
                .setTransferComplete(
                    TransferComplete.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setFinalSha256(ByteString.copyFrom(sha))
                        .setTotalBytesSent(128)
                        .build()
                ).build()
        )
        val ack = parseLastSentTransferEnvelope().transferVerifyAck
        assertFalse(ack.verified)
        assertEquals(TransferVerifyError.TRANSFER_VERIFY_IO_ERROR, ack.errorCode)
        assertEquals(AndroidTransferState.FAILED, engine.currentSnapshot.state)
        engine.shutdown()
    }

    // --- Isolated fake SAF storage provider & keystore ---

    private class TestKeyStore : IdentityKeyStore {
        private val kp = KeyPairGenerator.getInstance("EC").apply {
            initialize(ECGenParameterSpec("secp256r1"))
        }.generateKeyPair()

        override fun ensureKeyPair(alias: String): AgentResult<ByteArray> =
            AgentResult.Success(kp.public.encoded)

        override fun getPublicKeySpkiDer(alias: String): AgentResult<ByteArray> =
            AgentResult.Success(kp.public.encoded)

        override fun deleteKeyPair(alias: String): AgentResult<Unit> =
            AgentResult.Success(Unit)

        override fun signSha256Ecdsa(alias: String, data: ByteArray): AgentResult<ByteArray> {
            return try {
                val sig = java.security.Signature.getInstance("SHA256withECDSA").apply {
                    initSign(kp.private)
                    update(data)
                }.sign()
                AgentResult.Success(sig)
            } catch (e: Exception) {
                AgentResult.Failure(AgentError(AgentErrorCode.CRYPTO_ERROR, e.message ?: "sign_error"))
            }
        }
    }

    private class FakeSource(val name: String, val bytes: ByteArray, val mime: String)

    private class FakeTransferStorageProvider(private val root: File) : TransferStorageProvider {
        val sources = HashMap<String, FakeSource>()
        val existingDestinations = HashSet<String>()
        val committedDestinations = HashMap<String, ByteArray>()
        val metadataStore = HashMap<String, TransferResumeMetadata>()
        var availableBytes: Long = 100_000_000L
        var failCommit: Boolean = false

        override fun openSource(sourceUri: String): SourceFileHandle? {
            val src = sources[sourceUri] ?: return null
            val info = SourceFileInfo(sourceUri, src.name, src.bytes.size.toLong(), src.mime)
            return object : SourceFileHandle {
                override val info: SourceFileInfo = info
                override fun openInputStream(): InputStream = ByteArrayInputStream(src.bytes)
                override fun close() {}
            }
        }

        override fun checkAvailableStorageBytes(): Long = availableBytes

        override fun getStagingFile(transferIdHex: String): File = File(root, "$transferIdHex.part")

        override fun loadResumeMetadata(transferIdHex: String): TransferResumeMetadata? = metadataStore[transferIdHex]

        override fun saveResumeMetadata(metadata: TransferResumeMetadata): Boolean {
            metadataStore[metadata.transferIdHex] = metadata
            return true
        }

        override fun deleteStagingAndMetadata(transferIdHex: String) {
            getStagingFile(transferIdHex).delete()
            metadataStore.remove(transferIdHex)
        }

        override fun destinationExists(targetUri: String): Boolean = existingDestinations.contains(targetUri)

        override fun commitStagingToDestination(
            stagingFile: File,
            targetUri: String,
            expectedSha256: ByteArray
        ): CommitResult {
            if (failCommit) return CommitResult.Failure("simulated_saf_write_error")
            val bytes = FileInputStream(stagingFile).use { it.readBytes() }
            val computed = MessageDigest.getInstance("SHA-256").digest(bytes)
            if (!MessageDigest.isEqual(computed, expectedSha256)) {
                return CommitResult.Failure("destination_sha256_mismatch")
            }
            committedDestinations[targetUri] = bytes
            return CommitResult.Success(CommitStrategy.VERIFIED_SAF_COPY, computed)
        }
    }
}
