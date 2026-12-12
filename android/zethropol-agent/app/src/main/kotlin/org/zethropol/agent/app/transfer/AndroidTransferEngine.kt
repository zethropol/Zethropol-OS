package org.zethropol.agent.app.transfer

import com.google.protobuf.ByteString
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import org.zethropol.agent.authorization.AuthorizationManager
import org.zethropol.agent.authorization.Direction
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.PairedDesktopRepository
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
import org.zethropol.agent.protocol.TransferProtocolValidator
import org.zethropol.agent.security.AgentCrypto
import org.zethropol.agent.session.DeviceSessionManager
import java.io.FileInputStream
import java.io.FileOutputStream
import java.io.InputStream
import java.io.RandomAccessFile
import java.security.MessageDigest
import java.security.SecureRandom
import java.util.concurrent.Executors
import java.util.concurrent.ScheduledExecutorService
import java.util.concurrent.ScheduledFuture
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicInteger
import java.util.concurrent.atomic.AtomicLong

enum class AndroidTransferState {
    IDLE,
    OFFERING,
    IN_PROGRESS,
    PAUSED,
    PAUSED_DISCONNECTED,
    VERIFYING,
    COMPLETED,
    FAILED,
    CANCELLED
}

data class TransferSnapshot(
    val state: AndroidTransferState = AndroidTransferState.IDLE,
    val transferIdHex: String? = null,
    val fileName: String = "",
    val direction: TransferDirection = TransferDirection.TRANSFER_DIRECTION_UNSPECIFIED,
    val transferredBytes: Long = 0L,
    val totalBytes: Long = 0L,
    val commitStrategy: CommitStrategy? = null,
    val errorDetail: String? = null
) {
    val progressPercent: Int
        get() = if (totalBytes <= 0L) 0 else ((transferredBytes * 100L) / totalBytes).toInt().coerceIn(0, 100)
}

data class PendingIncomingOffer(
    val transferIdHex: String,
    val senderDeviceId: String,
    val fileName: String,
    val totalBytes: Long,
    val mimeType: String,
    val overwriteRequested: Boolean
)

data class PendingOutboundOverwrite(
    val sourceUri: String,
    val fileName: String,
    val totalBytes: Long
)

object TransferStateHolder {
    private val _snapshot = MutableStateFlow(TransferSnapshot())
    val snapshot: StateFlow<TransferSnapshot> = _snapshot.asStateFlow()

    private val _pendingOffer = MutableStateFlow<PendingIncomingOffer?>(null)
    val pendingOffer: StateFlow<PendingIncomingOffer?> = _pendingOffer.asStateFlow()

    private val _pendingOutboundOverwrite = MutableStateFlow<PendingOutboundOverwrite?>(null)
    val pendingOutboundOverwrite: StateFlow<PendingOutboundOverwrite?> = _pendingOutboundOverwrite.asStateFlow()

    fun update(snapshot: TransferSnapshot) {
        _snapshot.value = snapshot
    }

    fun updatePendingOffer(offer: PendingIncomingOffer?) {
        _pendingOffer.value = offer
    }

    fun updatePendingOutboundOverwrite(prompt: PendingOutboundOverwrite?) {
        _pendingOutboundOverwrite.value = prompt
    }
}

/**
 * Stage 2.5.3 — Bidirectional, resumable, SHA-256 verified file transfer engine for Android Agent.
 *
 * Security invariants:
 * - All transfer frames are carried inside PairingEnvelope.transfer_envelope (field 35) — zero trial parsing.
 * - Uses existing DeviceSessionManager + AuthorizationManager + PairedDesktopRepository (no parallel auth).
 * - Requires TrustState.TRUSTED, permissionsActive, active conn_session_id, AuthReady, and CAP_FILE_TRANSFER_BIT.
 * - Enforces 64 KiB max chunk size, 128 KiB max wire frame size, 1 active transfer per device, 4..16 window credits.
 * - Streams all file I/O (never loads full file into RAM) and verifies SHA-256 on both staging and SAF destination.
 */
class AndroidTransferEngine(
    private val repository: PairedDesktopRepository,
    private val sessionManager: DeviceSessionManager,
    private val authorizationManager: AuthorizationManager,
    private val storageProvider: TransferStorageProvider,
    private val sendPairingEnvelopeBytes: (ByteArray) -> Boolean,
    private val targetUriProvider: (TransferOffer) -> String? = { null },
    private val overwriteApprovalProvider: (TransferOffer) -> Boolean = { it.overwriteRequested },
    private val onSnapshotChanged: (TransferSnapshot) -> Unit = { TransferStateHolder.update(it) },
    private val onPendingOfferChanged: (PendingIncomingOffer?) -> Unit = { TransferStateHolder.updatePendingOffer(it) },
    private val onPendingOutboundOverwriteChanged: (PendingOutboundOverwrite?) -> Unit = { TransferStateHolder.updatePendingOutboundOverwrite(it) },
    private val onCapabilityRefreshRequested: (() -> Boolean)? = null,
    private val requireUserAcceptForIncoming: Boolean = false,
    private val scheduler: ScheduledExecutorService = Executors.newSingleThreadScheduledExecutor(),
    private val ackTimeoutMs: Long = TransferProtocolValidator.ACK_TIMEOUT_MS,
    private val clientMsgIdProvider: () -> Int = newDefaultClientMsgIdProvider()
) {
    companion object {
        const val CAP_FILE_TRANSFER_BIT: Long = 0x01L
        const val MAX_ACK_RETRIES: Int = 3
        const val DEFAULT_INITIAL_CREDITS: Int = TransferProtocolValidator.DEFAULT_WINDOW_CREDITS

        private fun newDefaultClientMsgIdProvider(): () -> Int {
            val counter = AtomicInteger(0)
            return {
                counter.updateAndGet { cur ->
                    if (cur <= 0 || cur == Int.MAX_VALUE) 1 else cur + 1
                }
            }
        }
    }

    private val random = SecureRandom()
    private val lock = Any()
    private val msgSeq = AtomicLong(0L)
    private var ackTimeoutFuture: ScheduledFuture<*>? = null

    private data class ActiveTransfer(
        val transferId: ByteArray,
        val transferIdHex: String,
        val connSessionId: ByteArray,
        val peerDeviceId: DeviceId,
        val direction: TransferDirection,
        val fileName: String,
        val totalBytes: Long,
        val chunkSize: Int,
        val expectedSha256: ByteArray,
        val sourceUri: String? = null,
        val targetUri: String? = null,
        var state: AndroidTransferState = AndroidTransferState.OFFERING,
        var transferredBytes: Long = 0L,
        var ackedBytes: Long = 0L,
        var windowCredits: Int = 0,
        var ackRetryCount: Int = 0,
        var nextChunkIndex: Long = 0L,
        var sourceStream: InputStream? = null,
        var sourceStreamOffset: Long = 0L,
        var runningSendDigest: MessageDigest? = null,
        var lastSendOffset: Long = 0L,
        var lastSendChunkData: ByteArray? = null,
        var lastSendChunkIndex: Long = 0L
    )

    private data class StagedIncomingOffer(
        val connId: ByteArray,
        val transferId: ByteArray,
        val transferIdHex: String,
        val offer: TransferOffer,
        val record: org.zethropol.agent.persistence.PairedDesktopRecord
    )

    private var active: ActiveTransfer? = null
    private var stagedOffer: StagedIncomingOffer? = null

    @Volatile
    var currentSnapshot: TransferSnapshot = TransferSnapshot()
        private set

    /**
     * Initiates an outbound Android -> Desktop file transfer using SAF URI.
     */
    fun startSendTransfer(
        sourceUri: String,
        overwriteRequested: Boolean = false,
        explicitTransferId: ByteArray? = null
    ): Boolean = synchronized(lock) {
        onPendingOutboundOverwriteChanged(null)
        if (active != null && isTransferBusy(active!!.state)) {
            return false
        }
        val session = sessionManager.activeSession() ?: run {
            publish(
                TransferSnapshot(
                    state = AndroidTransferState.FAILED,
                    direction = TransferDirection.TRANSFER_DIRECTION_ANDROID_TO_DESKTOP,
                    errorDetail = "invalid_session"
                )
            )
            return false
        }
        val record = repository.findByDeviceId(session.serverDeviceId) ?: run {
            publish(
                TransferSnapshot(
                    state = AndroidTransferState.FAILED,
                    direction = TransferDirection.TRANSFER_DIRECTION_ANDROID_TO_DESKTOP,
                    errorDetail = "untrusted_peer"
                )
            )
            return false
        }
        if (record.trustState != TrustState.TRUSTED || !record.permissionsActive) {
            publish(
                TransferSnapshot(
                    state = AndroidTransferState.FAILED,
                    direction = TransferDirection.TRANSFER_DIRECTION_ANDROID_TO_DESKTOP,
                    errorDetail = "untrusted_peer"
                )
            )
            return false
        }
        // Receiver-decides protocol (Stage 2.5.10.4):
        // Android sends TransferOffer to Trusted Linux over active conn_session_id;
        // Linux Device Center is the sole authority to accept or reject (PERMISSION_DENIED).

        val handle = storageProvider.openSource(sourceUri) ?: return false
        val info = handle.info
        if (!TransferProtocolValidator.isSafeBaseFileName(info.fileName)) {
            handle.close()
            return false
        }

        // Stream full file once to compute expected SHA-256 without loading into memory
        val expectedSha = computeStreamSha256(handle) ?: run {
            handle.close()
            return false
        }
        handle.close()

        val tid = explicitTransferId?.copyOf() ?: ByteArray(16).also { random.nextBytes(it) }
        if (tid.size != 16) return false
        val tidHex = tid.toHex()
        msgSeq.set(0L)

        val transfer = ActiveTransfer(
            transferId = tid,
            transferIdHex = tidHex,
            connSessionId = session.connSessionId.copyOf(),
            peerDeviceId = session.serverDeviceId,
            direction = TransferDirection.TRANSFER_DIRECTION_ANDROID_TO_DESKTOP,
            fileName = info.fileName,
            totalBytes = info.totalBytes,
            chunkSize = TransferProtocolValidator.DEFAULT_CHUNK_SIZE,
            expectedSha256 = expectedSha,
            sourceUri = sourceUri,
            state = AndroidTransferState.OFFERING
        )
        active = transfer

        val offer = TransferOffer.newBuilder()
            .setTransferId(ByteString.copyFrom(tid))
            .setConnSessionId(ByteString.copyFrom(session.connSessionId))
            .setDirection(TransferDirection.TRANSFER_DIRECTION_ANDROID_TO_DESKTOP)
            .setFileName(info.fileName)
            .setTotalBytes(info.totalBytes)
            .setMimeType(info.mimeType)
            .setChunkSize(TransferProtocolValidator.DEFAULT_CHUNK_SIZE)
            .setExpectedSha256(ByteString.copyFrom(expectedSha))
            .setOverwriteRequested(overwriteRequested)
            .build()

        val sent = sendTransferEnvelope(
            connSessionId = session.connSessionId,
            transferId = tid
        ) { setTransferOffer(offer) }

        if (!sent) {
            active = null
            publish(TransferSnapshot(AndroidTransferState.FAILED, tidHex, info.fileName, transfer.direction, errorDetail = "send_offer_failed"))
            return false
        }

        publishSnapshot(transfer)
        armOfferTimer(tidHex)
        return true
    }

    fun confirmPendingOutboundOverwrite(sourceUri: String): Boolean {
        return startSendTransfer(sourceUri = sourceUri, overwriteRequested = true)
    }

    fun dismissPendingOutboundOverwrite() = synchronized(lock) {
        onPendingOutboundOverwriteChanged(null)
        if (currentSnapshot.state == AndroidTransferState.FAILED &&
            currentSnapshot.errorDetail == TransferRejectReason.TRANSFER_REJECT_OVERWRITE_REQUIRED.name
        ) {
            publish(
                currentSnapshot.copy(
                    state = AndroidTransferState.CANCELLED,
                    errorDetail = null
                )
            )
        }
    }

    /**
     * Entry point for all incoming TransferEnvelope frames unwrapped from PairingEnvelope.transfer_envelope (field 35).
     */
    fun handleIncomingTransferEnvelope(envelope: TransferEnvelope) = synchronized(lock) {
        val rawSize = envelope.serializedSize
        if (!TransferProtocolValidator.validateWireFrameSize(rawSize)) {
            return
        }
        if (envelope.protocolVersion != TransferProtocolValidator.PROTOCOL_VERSION_V1) {
            return
        }
        val connId = envelope.connSessionId.toByteArray()
        val transferId = envelope.transferId.toByteArray()
        if (connId.size != 16 || transferId.size != 16) {
            return
        }

        val session = sessionManager.activeSession() ?: return
        if (!AgentCrypto.constantTimeEquals(session.connSessionId, connId)) {
            // Stale or wrong connection session — reject
            if (envelope.payloadCase == TransferEnvelope.PayloadCase.TRANSFER_OFFER) {
                sendReject(session.connSessionId, transferId, TransferRejectReason.TRANSFER_REJECT_INVALID_SESSION, "session_mismatch")
            }
            return
        }

        val record = repository.findByDeviceId(session.serverDeviceId) ?: return
        if (record.trustState != TrustState.TRUSTED || !record.permissionsActive) {
            if (envelope.payloadCase == TransferEnvelope.PayloadCase.TRANSFER_OFFER) {
                sendReject(connId, transferId, TransferRejectReason.TRANSFER_REJECT_PERMISSION_DENIED, "untrusted_peer")
            }
            return
        }

        when (envelope.payloadCase) {
            TransferEnvelope.PayloadCase.TRANSFER_OFFER ->
                handleIncomingOffer(connId, transferId, envelope.transferOffer, record)
            TransferEnvelope.PayloadCase.TRANSFER_ACCEPT ->
                handleIncomingAccept(connId, transferId, envelope.transferAccept)
            TransferEnvelope.PayloadCase.TRANSFER_REJECT ->
                handleIncomingReject(connId, transferId, envelope.transferReject)
            TransferEnvelope.PayloadCase.TRANSFER_CHUNK ->
                handleIncomingChunk(connId, transferId, envelope.transferChunk, record)
            TransferEnvelope.PayloadCase.TRANSFER_CHUNK_ACK ->
                handleIncomingChunkAck(connId, transferId, envelope.transferChunkAck)
            TransferEnvelope.PayloadCase.TRANSFER_CONTROL ->
                handleIncomingControl(connId, transferId, envelope.transferControl)
            TransferEnvelope.PayloadCase.TRANSFER_COMPLETE ->
                handleIncomingComplete(connId, transferId, envelope.transferComplete, record)
            TransferEnvelope.PayloadCase.TRANSFER_VERIFY_ACK ->
                handleIncomingVerifyAck(connId, transferId, envelope.transferVerifyAck)
            else -> {
                // Unknown or empty payload: fail safely without crashing
            }
        }
    }

    fun pauseActiveTransfer(): Boolean = synchronized(lock) {
        val t = active ?: return false
        if (t.state != AndroidTransferState.IN_PROGRESS) return false
        t.state = AndroidTransferState.PAUSED
        cancelAckTimer()
        sendControl(t.connSessionId, t.transferId, TransferControlAction.TRANSFER_CONTROL_PAUSE)
        publishSnapshot(t)
        return true
    }

    fun resumeActiveTransfer(): Boolean = synchronized(lock) {
        val t = active ?: return false
        if (t.state != AndroidTransferState.PAUSED && t.state != AndroidTransferState.PAUSED_DISCONNECTED) return false
        val session = sessionManager.activeSession() ?: return false
        if (session.serverDeviceId != t.peerDeviceId) return false
        val record = repository.findByDeviceId(session.serverDeviceId) ?: return false
        if (record.trustState != TrustState.TRUSTED || !record.permissionsActive) return false

        if (t.state == AndroidTransferState.PAUSED_DISCONNECTED) {
            // Reconnected with a new conn_session_id: re-verify Trusted session and re-offer with same transferId
            if (t.direction != TransferDirection.TRANSFER_DIRECTION_ANDROID_TO_DESKTOP) {
                return false
            }
            val resumed = t.copy(
                connSessionId = session.connSessionId.copyOf(),
                state = AndroidTransferState.OFFERING,
                windowCredits = 0,
                ackRetryCount = 0,
                sourceStream = null,
                runningSendDigest = null
            )
            active = resumed
            val offer = TransferOffer.newBuilder()
                .setTransferId(ByteString.copyFrom(resumed.transferId))
                .setConnSessionId(ByteString.copyFrom(session.connSessionId))
                .setDirection(TransferDirection.TRANSFER_DIRECTION_ANDROID_TO_DESKTOP)
                .setFileName(resumed.fileName)
                .setTotalBytes(resumed.totalBytes)
                .setMimeType("application/octet-stream")
                .setChunkSize(resumed.chunkSize)
                .setExpectedSha256(ByteString.copyFrom(resumed.expectedSha256))
                .setOverwriteRequested(false)
                .build()
            val sent = sendTransferEnvelope(session.connSessionId, resumed.transferId) { setTransferOffer(offer) }
            if (!sent) {
                resumed.state = AndroidTransferState.PAUSED_DISCONNECTED
                publishSnapshot(resumed, errorDetail = "resume_offer_failed")
                return false
            }
            publishSnapshot(resumed)
            return true
        }

        if (!AgentCrypto.constantTimeEquals(session.connSessionId, t.connSessionId)) return false
        t.state = AndroidTransferState.IN_PROGRESS
        sendControl(t.connSessionId, t.transferId, TransferControlAction.TRANSFER_CONTROL_RESUME)
        publishSnapshot(t)
        if (t.direction == TransferDirection.TRANSFER_DIRECTION_ANDROID_TO_DESKTOP) {
            pumpOutboundChunks(t)
        }
        return true
    }

    fun cancelActiveTransfer(): Boolean = synchronized(lock) {
        val t = active ?: return false
        if (!isTransferBusy(t.state) && t.state != AndroidTransferState.PAUSED && t.state != AndroidTransferState.PAUSED_DISCONNECTED) {
            return false
        }
        cancelAckTimer()
        closeSourceStream(t)
        sendControl(t.connSessionId, t.transferId, TransferControlAction.TRANSFER_CONTROL_CANCEL)
        if (t.direction == TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID) {
            storageProvider.deleteStagingAndMetadata(t.transferIdHex)
        }
        t.state = AndroidTransferState.CANCELLED
        publishSnapshot(t)
        active = null
        return true
    }

    /**
     * Called by PersistentConnectionManager when the WebSocket or network drops.
     * Preserves staging file and resume metadata for resumable recovery.
     */
    fun onConnectionLost() = synchronized(lock) {
        cancelAckTimer()
        val t = active ?: return
        closeSourceStream(t)
        if (isTransferBusy(t.state) || t.state == AndroidTransferState.PAUSED) {
            if (t.direction == TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID) {
                persistReceiveMetadata(t)
            }
            t.state = AndroidTransferState.PAUSED_DISCONNECTED
            publishSnapshot(t, errorDetail = "connection_lost")
        }
    }

    /**
     * Immediately stops any active or staged INCOMING (Linux -> Android) transfer when Android's
     * local receive permission (desktopToAndroidMask) is revoked, sends TRANSFER_REJECT_PERMISSION_DENIED
     * to Linux, cleans up .part/.meta files, and transitions UI to FAILED.
     */
    fun syncIncomingPermissionFromRepository(): Boolean = synchronized(lock) {
        val session = sessionManager.activeSession() ?: return false
        val record = repository.findByDeviceId(session.serverDeviceId) ?: return false
        val allowed = record.trustState == TrustState.TRUSTED &&
            record.permissionsActive &&
            (record.capabilityPolicy.desktopToAndroidMask and CAP_FILE_TRANSFER_BIT) == CAP_FILE_TRANSFER_BIT
        if (allowed) {
            return false
        }
        var stopped = false
        val pending = stagedOffer
        if (pending != null && pending.record.serverDeviceId == session.serverDeviceId) {
            stagedOffer = null
            onPendingOfferChanged(null)
            sendReject(
                pending.connId,
                pending.transferId,
                TransferRejectReason.TRANSFER_REJECT_PERMISSION_DENIED,
                "android_permission_revoked"
            )
            stopped = true
        }
        val t = active
        if (t != null && t.direction == TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID &&
            t.peerDeviceId == session.serverDeviceId
        ) {
            cancelAckTimer()
            sendReject(
                t.connSessionId,
                t.transferId,
                TransferRejectReason.TRANSFER_REJECT_PERMISSION_DENIED,
                "android_permission_revoked"
            )
            storageProvider.deleteStagingAndMetadata(t.transferIdHex)
            t.state = AndroidTransferState.FAILED
            publishSnapshot(t, errorDetail = "android_incoming_permission_revoked")
            active = null
            stopped = true
        }
        return stopped
    }

    fun shutdown() = synchronized(lock) {
        cancelAckTimer()
        active?.let { closeSourceStream(it) }
        active = null
        stagedOffer = null
        onPendingOfferChanged(null)
        scheduler.shutdownNow()
    }

    fun acceptPendingIncomingOffer(
        transferIdHex: String,
        targetUri: String?,
        overwriteApproved: Boolean
    ): Boolean = synchronized(lock) {
        val pending = stagedOffer ?: return false
        if (pending.transferIdHex != transferIdHex) return false
        stagedOffer = null
        onPendingOfferChanged(null)
        return finalizeIncomingOffer(
            connId = pending.connId,
            transferId = pending.transferId,
            offer = pending.offer,
            record = pending.record,
            explicitTargetUri = targetUri,
            explicitOverwriteApproved = overwriteApproved
        )
    }

    fun rejectPendingIncomingOffer(transferIdHex: String): Boolean = synchronized(lock) {
        val pending = stagedOffer ?: return false
        if (pending.transferIdHex != transferIdHex) return false
        stagedOffer = null
        onPendingOfferChanged(null)
        sendReject(
            pending.connId,
            pending.transferId,
            TransferRejectReason.TRANSFER_REJECT_USER_REJECTED,
            "user_rejected"
        )
        return true
    }

    // --- Incoming handlers ---

    private fun handleIncomingOffer(
        connId: ByteArray,
        transferId: ByteArray,
        offer: TransferOffer,
        record: org.zethropol.agent.persistence.PairedDesktopRecord
    ) {
        if (!authorizationManager.canExecuteIncomingOperation(
                direction = Direction.DESKTOP_TO_ANDROID,
                connSessionId = connId,
                capabilityBit = CAP_FILE_TRANSFER_BIT,
                record = record
            )
        ) {
            sendReject(connId, transferId, TransferRejectReason.TRANSFER_REJECT_PERMISSION_DENIED, "capability_denied")
            return
        }

        if (!TransferProtocolValidator.validateOffer(offer) ||
            !AgentCrypto.constantTimeEquals(offer.transferId.toByteArray(), transferId) ||
            !AgentCrypto.constantTimeEquals(offer.connSessionId.toByteArray(), connId)
        ) {
            sendReject(connId, transferId, TransferRejectReason.TRANSFER_REJECT_INVALID_FILENAME, "invalid_offer")
            return
        }

        if (active != null && isTransferBusy(active!!.state) &&
            !AgentCrypto.constantTimeEquals(active!!.transferId, transferId)
        ) {
            sendReject(connId, transferId, TransferRejectReason.TRANSFER_REJECT_CONCURRENT_LIMIT_REACHED, "concurrent_limit")
            return
        }

        val tidHex = transferId.toHex()
        if (requireUserAcceptForIncoming) {
            stagedOffer = StagedIncomingOffer(connId.copyOf(), transferId.copyOf(), tidHex, offer, record)
            onPendingOfferChanged(
                PendingIncomingOffer(
                    transferIdHex = tidHex,
                    senderDeviceId = record.serverDeviceId.value,
                    fileName = offer.fileName,
                    totalBytes = offer.totalBytes,
                    mimeType = offer.mimeType.ifBlank { "application/octet-stream" },
                    overwriteRequested = offer.overwriteRequested
                )
            )
            return
        }

        finalizeIncomingOffer(
            connId = connId,
            transferId = transferId,
            offer = offer,
            record = record,
            explicitTargetUri = targetUriProvider(offer),
            explicitOverwriteApproved = offer.overwriteRequested || overwriteApprovalProvider(offer)
        )
    }

    private fun finalizeIncomingOffer(
        connId: ByteArray,
        transferId: ByteArray,
        offer: TransferOffer,
        record: org.zethropol.agent.persistence.PairedDesktopRecord,
        explicitTargetUri: String?,
        explicitOverwriteApproved: Boolean
    ): Boolean {
        val tidHex = transferId.toHex()
        val expectedSha = offer.expectedSha256.toByteArray()
        val expectedShaHex = expectedSha.toHex()
        val targetUri = explicitTargetUri

        // Overwrite policy: never overwrite existing destination without explicit user confirmation
        if (targetUri != null && storageProvider.destinationExists(targetUri)) {
            if (!explicitOverwriteApproved) {
                sendReject(connId, transferId, TransferRejectReason.TRANSFER_REJECT_OVERWRITE_REQUIRED, "overwrite_required")
                return false
            }
        }

        // Resume metadata validation (ALL 7 fields required; file size alone is NEVER sufficient)
        var resumeOffset = 0L
        val existingMeta = storageProvider.loadResumeMetadata(tidHex)
        val stagingFile = storageProvider.getStagingFile(tidHex)
        if (existingMeta != null) {
            val actualStagingLen = if (stagingFile.exists()) stagingFile.length() else -1L
            val metaValid = existingMeta.transferIdHex == tidHex &&
                existingMeta.sourceDeviceId == record.serverDeviceId.value &&
                existingMeta.direction == offer.direction.name &&
                existingMeta.totalBytes == offer.totalBytes &&
                existingMeta.expectedSha256Hex == expectedShaHex &&
                existingMeta.receivedBytes == actualStagingLen &&
                TransferProtocolValidator.validateResumeOffset(actualStagingLen, offer.totalBytes)

            if (!metaValid) {
                storageProvider.deleteStagingAndMetadata(tidHex)
                sendReject(connId, transferId, TransferRejectReason.TRANSFER_REJECT_RESUME_METADATA_MISMATCH, "resume_metadata_mismatch")
                return false
            }
            resumeOffset = actualStagingLen
        }

        val remainingBytes = (offer.totalBytes - resumeOffset).coerceAtLeast(0L)
        if (storageProvider.checkAvailableStorageBytes() < remainingBytes) {
            sendReject(connId, transferId, TransferRejectReason.TRANSFER_REJECT_STORAGE_FULL, "insufficient_storage")
            return false
        }

        val transfer = ActiveTransfer(
            transferId = transferId.copyOf(),
            transferIdHex = tidHex,
            connSessionId = connId.copyOf(),
            peerDeviceId = record.serverDeviceId,
            direction = offer.direction,
            fileName = offer.fileName,
            totalBytes = offer.totalBytes,
            chunkSize = offer.chunkSize,
            expectedSha256 = expectedSha,
            targetUri = targetUri,
            state = AndroidTransferState.IN_PROGRESS,
            transferredBytes = resumeOffset,
            ackedBytes = resumeOffset
        )
        active = transfer
        persistReceiveMetadata(transfer)

        val accept = TransferAccept.newBuilder()
            .setTransferId(ByteString.copyFrom(transferId))
            .setAccepted(true)
            .setResumeOffset(resumeOffset)
            .setInitialWindowCredits(DEFAULT_INITIAL_CREDITS)
            .build()

        sendTransferEnvelope(connId, transferId) { setTransferAccept(accept) }
        publishSnapshot(transfer)
        return true
    }

    private fun handleIncomingAccept(connId: ByteArray, transferId: ByteArray, accept: TransferAccept) {
        val t = active ?: return
        if (t.state != AndroidTransferState.OFFERING ||
            t.direction != TransferDirection.TRANSFER_DIRECTION_ANDROID_TO_DESKTOP ||
            !AgentCrypto.constantTimeEquals(t.transferId, transferId) ||
            !AgentCrypto.constantTimeEquals(t.connSessionId, connId)
        ) {
            return
        }
        cancelAckTimer()
        if (!accept.accepted || !TransferProtocolValidator.validateResumeOffset(accept.resumeOffset, t.totalBytes)) {
            t.state = AndroidTransferState.FAILED
            publishSnapshot(t, errorDetail = "invalid_accept")
            active = null
            return
        }

        t.transferredBytes = accept.resumeOffset
        t.ackedBytes = accept.resumeOffset
        t.nextChunkIndex = if (t.chunkSize > 0) accept.resumeOffset / t.chunkSize else 0L
        t.windowCredits = accept.initialWindowCredits.coerceIn(1, TransferProtocolValidator.MAX_WINDOW_CREDITS)
        t.state = AndroidTransferState.IN_PROGRESS
        publishSnapshot(t)
        pumpOutboundChunks(t)
    }

    private fun handleIncomingReject(connId: ByteArray, transferId: ByteArray, reject: TransferReject) {
        val t = active ?: return
        if ((t.state != AndroidTransferState.OFFERING && t.state != AndroidTransferState.IN_PROGRESS) ||
            !AgentCrypto.constantTimeEquals(t.transferId, transferId) ||
            !AgentCrypto.constantTimeEquals(t.connSessionId, connId)
        ) {
            return
        }
        cancelAckTimer()
        closeSourceStream(t)
        if (reject.reason == TransferRejectReason.TRANSFER_REJECT_OVERWRITE_REQUIRED &&
            t.direction == TransferDirection.TRANSFER_DIRECTION_ANDROID_TO_DESKTOP &&
            !t.sourceUri.isNullOrBlank()
        ) {
            onPendingOutboundOverwriteChanged(
                PendingOutboundOverwrite(
                    sourceUri = t.sourceUri,
                    fileName = t.fileName,
                    totalBytes = t.totalBytes
                )
            )
        }
        t.state = AndroidTransferState.FAILED
        publishSnapshot(t, errorDetail = reject.reason.name)
        active = null
    }

    private fun handleIncomingChunk(
        connId: ByteArray,
        transferId: ByteArray,
        chunk: TransferChunk,
        record: org.zethropol.agent.persistence.PairedDesktopRecord
    ) {
        if (!authorizationManager.canExecuteIncomingOperation(
                direction = Direction.DESKTOP_TO_ANDROID,
                connSessionId = connId,
                capabilityBit = CAP_FILE_TRANSFER_BIT,
                record = record
            )
        ) {
            sendReject(connId, transferId, TransferRejectReason.TRANSFER_REJECT_PERMISSION_DENIED, "android_permission_revoked")
            val cur = active
            if (cur != null && cur.direction == TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID &&
                AgentCrypto.constantTimeEquals(cur.transferId, transferId) &&
                AgentCrypto.constantTimeEquals(cur.connSessionId, connId)
            ) {
                cancelAckTimer()
                storageProvider.deleteStagingAndMetadata(cur.transferIdHex)
                cur.state = AndroidTransferState.FAILED
                publishSnapshot(cur, errorDetail = "android_incoming_permission_revoked")
                active = null
            }
            return
        }
        val t = active ?: return
        if (t.direction != TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID ||
            !AgentCrypto.constantTimeEquals(t.transferId, transferId) ||
            !AgentCrypto.constantTimeEquals(t.connSessionId, connId)
        ) {
            return
        }
        if (t.state == AndroidTransferState.PAUSED) {
            return
        }
        val stagingFile = storageProvider.getStagingFile(t.transferIdHex)
        val chunkBytes = chunk.data.toByteArray()
        // Idempotent duplicate chunk handling: verify byte equality without rewriting staging file
        if (chunk.offset < t.transferredBytes) {
            val dataLen = chunkBytes.size.toLong()
            if (dataLen <= 0L || dataLen > t.chunkSize.toLong() || chunk.offset + dataLen > t.transferredBytes || !stagingFile.exists()) {
                sendReject(connId, transferId, TransferRejectReason.TRANSFER_REJECT_RESUME_METADATA_MISMATCH, "duplicate_chunk_invalid")
                t.state = AndroidTransferState.FAILED
                publishSnapshot(t, errorDetail = "duplicate_chunk_invalid")
                active = null
                return
            }
            val existing = ByteArray(chunkBytes.size)
            val readOk = try {
                RandomAccessFile(stagingFile, "r").use { raf ->
                    raf.seek(chunk.offset)
                    raf.readFully(existing)
                }
                true
            } catch (_: Exception) {
                false
            }
            if (!readOk || !MessageDigest.isEqual(existing, chunkBytes)) {
                sendReject(connId, transferId, TransferRejectReason.TRANSFER_REJECT_RESUME_METADATA_MISMATCH, "duplicate_chunk_mismatch")
                t.state = AndroidTransferState.FAILED
                publishSnapshot(t, errorDetail = "duplicate_chunk_mismatch")
                active = null
                return
            }
            val dupAck = TransferChunkAck.newBuilder()
                .setTransferId(ByteString.copyFrom(transferId))
                .setAckedOffset(t.transferredBytes)
                .setWindowCredits(1)
                .build()
            sendTransferEnvelope(connId, transferId) { setTransferChunkAck(dupAck) }
            return
        }
        if (!TransferProtocolValidator.validateChunk(chunk, t.transferredBytes, t.totalBytes, t.chunkSize)) {
            sendVerifyAck(connId, transferId, false, TransferVerifyError.TRANSFER_VERIFY_INVALID_STATE, null)
            t.state = AndroidTransferState.FAILED
            publishSnapshot(t, errorDetail = "invalid_chunk")
            active = null
            return
        }

        try {
            FileOutputStream(stagingFile, t.transferredBytes > 0L).use { out ->
                out.write(chunkBytes)
            }
        } catch (_: Exception) {
            sendVerifyAck(connId, transferId, false, TransferVerifyError.TRANSFER_VERIFY_IO_ERROR, null)
            t.state = AndroidTransferState.FAILED
            publishSnapshot(t, errorDetail = "staging_write_error")
            active = null
            return
        }

        t.transferredBytes += chunk.data.size().toLong()
        t.ackedBytes = t.transferredBytes
        persistReceiveMetadata(t)

        val ack = TransferChunkAck.newBuilder()
            .setTransferId(ByteString.copyFrom(transferId))
            .setAckedOffset(t.transferredBytes)
            .setWindowCredits(1)
            .build()
        sendTransferEnvelope(connId, transferId) { setTransferChunkAck(ack) }
        publishSnapshot(t)
    }

    private fun handleIncomingChunkAck(connId: ByteArray, transferId: ByteArray, ack: TransferChunkAck) {
        val t = active ?: return
        if (t.state != AndroidTransferState.IN_PROGRESS ||
            t.direction != TransferDirection.TRANSFER_DIRECTION_ANDROID_TO_DESKTOP ||
            !AgentCrypto.constantTimeEquals(t.transferId, transferId) ||
            !AgentCrypto.constantTimeEquals(t.connSessionId, connId)
        ) {
            return
        }
        if (ack.ackedOffset < t.ackedBytes || ack.ackedOffset > t.transferredBytes) {
            return
        }
        cancelAckTimer()
        t.ackRetryCount = 0
        t.ackedBytes = ack.ackedOffset
        t.windowCredits = (t.windowCredits + ack.windowCredits).coerceAtMost(TransferProtocolValidator.MAX_WINDOW_CREDITS)
        publishSnapshot(t)

        if (t.state == AndroidTransferState.IN_PROGRESS) {
            pumpOutboundChunks(t)
        }
    }

    private fun handleIncomingControl(connId: ByteArray, transferId: ByteArray, ctrl: TransferControl) {
        val t = active ?: return
        if (!AgentCrypto.constantTimeEquals(t.transferId, transferId) ||
            !AgentCrypto.constantTimeEquals(t.connSessionId, connId)
        ) {
            return
        }
        when (ctrl.action) {
            TransferControlAction.TRANSFER_CONTROL_PAUSE -> {
                t.state = AndroidTransferState.PAUSED
                cancelAckTimer()
                publishSnapshot(t)
            }
            TransferControlAction.TRANSFER_CONTROL_RESUME -> {
                if (t.state == AndroidTransferState.PAUSED) {
                    t.state = AndroidTransferState.IN_PROGRESS
                    publishSnapshot(t)
                    if (t.direction == TransferDirection.TRANSFER_DIRECTION_ANDROID_TO_DESKTOP) {
                        pumpOutboundChunks(t)
                    }
                }
            }
            TransferControlAction.TRANSFER_CONTROL_CANCEL -> {
                cancelAckTimer()
                closeSourceStream(t)
                if (t.direction == TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID) {
                    storageProvider.deleteStagingAndMetadata(t.transferIdHex)
                }
                t.state = AndroidTransferState.CANCELLED
                publishSnapshot(t)
                active = null
            }
            else -> {}
        }
    }

    private fun handleIncomingComplete(
        connId: ByteArray,
        transferId: ByteArray,
        complete: TransferComplete,
        record: org.zethropol.agent.persistence.PairedDesktopRecord
    ) {
        if (!authorizationManager.canExecuteIncomingOperation(
                direction = Direction.DESKTOP_TO_ANDROID,
                connSessionId = connId,
                capabilityBit = CAP_FILE_TRANSFER_BIT,
                record = record
            )
        ) {
            sendReject(connId, transferId, TransferRejectReason.TRANSFER_REJECT_PERMISSION_DENIED, "android_permission_revoked")
            val cur = active
            if (cur != null && cur.direction == TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID &&
                AgentCrypto.constantTimeEquals(cur.transferId, transferId) &&
                AgentCrypto.constantTimeEquals(cur.connSessionId, connId)
            ) {
                cancelAckTimer()
                storageProvider.deleteStagingAndMetadata(cur.transferIdHex)
                cur.state = AndroidTransferState.FAILED
                publishSnapshot(cur, errorDetail = "android_incoming_permission_revoked")
                active = null
            }
            return
        }
        val t = active ?: return
        if (t.direction != TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID ||
            !AgentCrypto.constantTimeEquals(t.transferId, transferId) ||
            !AgentCrypto.constantTimeEquals(t.connSessionId, connId)
        ) {
            return
        }

        t.state = AndroidTransferState.VERIFYING
        publishSnapshot(t)

        val stagingFile = storageProvider.getStagingFile(t.transferIdHex)
        if (!stagingFile.exists() || stagingFile.length() != t.totalBytes || complete.totalBytesSent != t.totalBytes) {
            sendVerifyAck(connId, transferId, false, TransferVerifyError.TRANSFER_VERIFY_SIZE_MISMATCH, null)
            t.state = AndroidTransferState.FAILED
            publishSnapshot(t, errorDetail = "size_mismatch")
            active = null
            return
        }

        val computedSha = computeFileSha256(stagingFile)
        if (computedSha == null) {
            sendVerifyAck(connId, transferId, false, TransferVerifyError.TRANSFER_VERIFY_IO_ERROR, null)
            t.state = AndroidTransferState.FAILED
            publishSnapshot(t, errorDetail = "sha256_io_error")
            active = null
            return
        }

        if (!MessageDigest.isEqual(computedSha, t.expectedSha256) ||
            !MessageDigest.isEqual(computedSha, complete.finalSha256.toByteArray())
        ) {
            sendVerifyAck(connId, transferId, false, TransferVerifyError.TRANSFER_VERIFY_SHA256_MISMATCH, computedSha)
            storageProvider.deleteStagingAndMetadata(t.transferIdHex)
            t.state = AndroidTransferState.FAILED
            publishSnapshot(t, errorDetail = "sha256_mismatch")
            active = null
            return
        }

        var strategy: CommitStrategy? = null
        if (t.targetUri != null) {
            when (val commitRes = storageProvider.commitStagingToDestination(stagingFile, t.targetUri, t.expectedSha256)) {
                is CommitResult.Success -> {
                    strategy = commitRes.strategy
                    storageProvider.deleteStagingAndMetadata(t.transferIdHex)
                }
                is CommitResult.Failure -> {
                    sendVerifyAck(connId, transferId, false, TransferVerifyError.TRANSFER_VERIFY_IO_ERROR, computedSha)
                    t.state = AndroidTransferState.FAILED
                    publishSnapshot(t, errorDetail = commitRes.reason)
                    active = null
                    return
                }
            }
        } else {
            storageProvider.deleteStagingAndMetadata(t.transferIdHex)
        }

        sendVerifyAck(connId, transferId, true, TransferVerifyError.TRANSFER_VERIFY_NONE, computedSha)
        t.state = AndroidTransferState.COMPLETED
        publish(
            TransferSnapshot(
                state = AndroidTransferState.COMPLETED,
                transferIdHex = t.transferIdHex,
                fileName = t.fileName,
                direction = t.direction,
                transferredBytes = t.totalBytes,
                totalBytes = t.totalBytes,
                commitStrategy = strategy
            )
        )
        active = null
    }

    private fun handleIncomingVerifyAck(connId: ByteArray, transferId: ByteArray, ack: TransferVerifyAck) {
        val t = active ?: return
        if (t.direction != TransferDirection.TRANSFER_DIRECTION_ANDROID_TO_DESKTOP ||
            !AgentCrypto.constantTimeEquals(t.transferId, transferId) ||
            !AgentCrypto.constantTimeEquals(t.connSessionId, connId)
        ) {
            return
        }
        cancelAckTimer()
        closeSourceStream(t)
        if (ack.verified) {
            t.state = AndroidTransferState.COMPLETED
            publishSnapshot(t)
        } else {
            t.state = AndroidTransferState.FAILED
            publishSnapshot(t, errorDetail = ack.errorCode.name)
        }
        active = null
    }

    // --- Outbound chunk pumping & ACK timeout ---

    private fun pumpOutboundChunks(t: ActiveTransfer) {
        if (t.state != AndroidTransferState.IN_PROGRESS) return
        if (t.transferredBytes >= t.totalBytes) {
            if (t.ackedBytes >= t.totalBytes) {
                // Verify source file did not mutate during transfer
                val running = t.runningSendDigest?.digest()
                if (running != null && !MessageDigest.isEqual(running, t.expectedSha256)) {
                    closeSourceStream(t)
                    sendControl(t.connSessionId, t.transferId, TransferControlAction.TRANSFER_CONTROL_CANCEL)
                    t.state = AndroidTransferState.FAILED
                    publishSnapshot(t, errorDetail = "source_file_modified_during_transfer")
                    active = null
                    return
                }
                closeSourceStream(t)
                val complete = TransferComplete.newBuilder()
                    .setTransferId(ByteString.copyFrom(t.transferId))
                    .setFinalSha256(ByteString.copyFrom(t.expectedSha256))
                    .setTotalBytesSent(t.totalBytes)
                    .build()
                t.state = AndroidTransferState.VERIFYING
                sendTransferEnvelope(t.connSessionId, t.transferId) { setTransferComplete(complete) }
                publishSnapshot(t)
            }
            return
        }

        val stream = ensureSourceStreamAt(t, t.transferredBytes) ?: run {
            t.state = AndroidTransferState.FAILED
            publishSnapshot(t, errorDetail = "source_stream_open_failed")
            active = null
            return
        }

        while (t.state == AndroidTransferState.IN_PROGRESS &&
            t.windowCredits > 0 &&
            t.transferredBytes < t.totalBytes
        ) {
            val remaining = (t.totalBytes - t.transferredBytes).coerceAtMost(t.chunkSize.toLong()).toInt()
            val buf = ByteArray(remaining)
            val bytesRead = readFully(stream, buf)
            if (bytesRead != remaining) {
                // Source file shrank or became unreadable mid-transfer
                closeSourceStream(t)
                sendControl(t.connSessionId, t.transferId, TransferControlAction.TRANSFER_CONTROL_CANCEL)
                t.state = AndroidTransferState.FAILED
                publishSnapshot(t, errorDetail = "source_file_modified_during_transfer")
                active = null
                return
            }

            t.runningSendDigest?.update(buf, 0, bytesRead)
            val chunkOffset = t.transferredBytes
            val chunkIndex = t.nextChunkIndex

            val chunkMsg = TransferChunk.newBuilder()
                .setTransferId(ByteString.copyFrom(t.transferId))
                .setChunkIndex(chunkIndex)
                .setOffset(chunkOffset)
                .setData(ByteString.copyFrom(buf, 0, bytesRead))
                .build()

            val sent = sendTransferEnvelope(t.connSessionId, t.transferId) { setTransferChunk(chunkMsg) }
            if (!sent) {
                onConnectionLost()
                return
            }

            t.lastSendOffset = chunkOffset
            t.lastSendChunkIndex = chunkIndex
            t.lastSendChunkData = buf
            t.transferredBytes += bytesRead.toLong()
            t.sourceStreamOffset += bytesRead.toLong()
            t.nextChunkIndex += 1L
            t.windowCredits -= 1
            publishSnapshot(t)
            armAckTimer(t.transferIdHex)
        }
    }

    private fun armOfferTimer(transferIdHex: String) {
        cancelAckTimer()
        if (scheduler.isShutdown) return
        ackTimeoutFuture = scheduler.schedule({
            onOfferTimeout(transferIdHex)
        }, ackTimeoutMs, TimeUnit.MILLISECONDS)
    }

    private fun onOfferTimeout(transferIdHex: String) = synchronized(lock) {
        val t = active ?: return
        if (t.transferIdHex != transferIdHex || t.state != AndroidTransferState.OFFERING) return
        closeSourceStream(t)
        t.state = AndroidTransferState.FAILED
        publishSnapshot(t, errorDetail = "offer_timeout")
        active = null
    }

    private fun armAckTimer(transferIdHex: String) {
        cancelAckTimer()
        if (scheduler.isShutdown) return
        ackTimeoutFuture = scheduler.schedule({
            onAckTimeout(transferIdHex)
        }, ackTimeoutMs, TimeUnit.MILLISECONDS)
    }

    private fun cancelAckTimer() {
        ackTimeoutFuture?.cancel(false)
        ackTimeoutFuture = null
    }

    private fun onAckTimeout(transferIdHex: String) = synchronized(lock) {
        val t = active ?: return
        if (t.transferIdHex != transferIdHex || t.state != AndroidTransferState.IN_PROGRESS) return
        if (t.ackRetryCount < MAX_ACK_RETRIES && t.lastSendChunkData != null) {
            t.ackRetryCount += 1
            val retryChunk = TransferChunk.newBuilder()
                .setTransferId(ByteString.copyFrom(t.transferId))
                .setChunkIndex(t.lastSendChunkIndex)
                .setOffset(t.lastSendOffset)
                .setData(ByteString.copyFrom(t.lastSendChunkData!!))
                .build()
            sendTransferEnvelope(t.connSessionId, t.transferId) { setTransferChunk(retryChunk) }
            armAckTimer(t.transferIdHex)
        } else {
            closeSourceStream(t)
            sendControl(t.connSessionId, t.transferId, TransferControlAction.TRANSFER_CONTROL_CANCEL)
            t.state = AndroidTransferState.FAILED
            publishSnapshot(t, errorDetail = "ack_timeout")
            active = null
        }
    }

    // --- Helpers ---

    private fun ensureSourceStreamAt(t: ActiveTransfer, offset: Long): InputStream? {
        if (t.sourceStream != null && t.sourceStreamOffset == offset) {
            return t.sourceStream
        }
        closeSourceStream(t)
        val uri = t.sourceUri ?: return null
        val handle = storageProvider.openSource(uri) ?: return null
        val stream = handle.openInputStream() ?: return null
        val digest = MessageDigest.getInstance("SHA-256")
        if (offset > 0L) {
            var remaining = offset
            val skipBuf = ByteArray(65_536)
            while (remaining > 0L) {
                val toRead = remaining.coerceAtMost(skipBuf.size.toLong()).toInt()
                val n = stream.read(skipBuf, 0, toRead)
                if (n <= 0) {
                    stream.close()
                    return null
                }
                digest.update(skipBuf, 0, n)
                remaining -= n.toLong()
            }
        }
        t.sourceStream = stream
        t.sourceStreamOffset = offset
        t.runningSendDigest = digest
        return stream
    }

    private fun closeSourceStream(t: ActiveTransfer) {
        try {
            t.sourceStream?.close()
        } catch (_: Exception) {
        }
        t.sourceStream = null
    }

    private fun persistReceiveMetadata(t: ActiveTransfer) {
        storageProvider.saveResumeMetadata(
            TransferResumeMetadata(
                transferIdHex = t.transferIdHex,
                sourceDeviceId = t.peerDeviceId.value,
                direction = t.direction.name,
                fileName = t.fileName,
                totalBytes = t.totalBytes,
                chunkSize = t.chunkSize,
                expectedSha256Hex = t.expectedSha256.toHex(),
                targetUri = t.targetUri,
                receivedBytes = t.transferredBytes
            )
        )
    }

    private fun sendReject(connId: ByteArray, transferId: ByteArray, reason: TransferRejectReason, detail: String) {
        val reject = TransferReject.newBuilder()
            .setTransferId(ByteString.copyFrom(transferId))
            .setReason(reason)
            .setDetailCode(detail)
            .build()
        sendTransferEnvelope(connId, transferId) { setTransferReject(reject) }
    }

    private fun sendControl(connId: ByteArray, transferId: ByteArray, action: TransferControlAction) {
        val ctrl = TransferControl.newBuilder()
            .setTransferId(ByteString.copyFrom(transferId))
            .setAction(action)
            .build()
        sendTransferEnvelope(connId, transferId) { setTransferControl(ctrl) }
    }

    private fun sendVerifyAck(
        connId: ByteArray,
        transferId: ByteArray,
        verified: Boolean,
        error: TransferVerifyError,
        computedSha256: ByteArray?
    ) {
        val builder = TransferVerifyAck.newBuilder()
            .setTransferId(ByteString.copyFrom(transferId))
            .setVerified(verified)
            .setErrorCode(error)
        if (computedSha256 != null && computedSha256.size == 32) {
            builder.setComputedSha256(ByteString.copyFrom(computedSha256))
        }
        sendTransferEnvelope(connId, transferId) { setTransferVerifyAck(builder.build()) }
    }

    private fun sendTransferEnvelope(
        connSessionId: ByteArray,
        transferId: ByteArray,
        configurePayload: TransferEnvelope.Builder.() -> TransferEnvelope.Builder
    ): Boolean {
        val transferEnv = TransferEnvelope.newBuilder()
            .setProtocolVersion(TransferProtocolValidator.PROTOCOL_VERSION_V1)
            .setConnSessionId(ByteString.copyFrom(connSessionId))
            .setTransferId(ByteString.copyFrom(transferId))
            .setMsgSeq(msgSeq.incrementAndGet())
            .configurePayload()
            .build()

        val clientMsgId = clientMsgIdProvider()
        if (clientMsgId <= 0) {
            return false
        }

        val pairingEnv = PairingEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setClientMsgId(clientMsgId)
            .setTransferEnvelope(transferEnv)
            .build()

        val wireBytes = pairingEnv.toByteArray()
        if (!TransferProtocolValidator.validateWireFrameSize(wireBytes.size)) {
            return false
        }
        return sendPairingEnvelopeBytes(wireBytes)
    }

    private fun publishSnapshot(t: ActiveTransfer, errorDetail: String? = null) {
        publish(
            TransferSnapshot(
                state = t.state,
                transferIdHex = t.transferIdHex,
                fileName = t.fileName,
                direction = t.direction,
                transferredBytes = t.transferredBytes,
                totalBytes = t.totalBytes,
                errorDetail = errorDetail
            )
        )
    }

    private fun publish(snapshot: TransferSnapshot) {
        currentSnapshot = snapshot
        onSnapshotChanged(snapshot)
    }

    private fun isTransferBusy(state: AndroidTransferState): Boolean =
        state == AndroidTransferState.OFFERING ||
            state == AndroidTransferState.IN_PROGRESS ||
            state == AndroidTransferState.VERIFYING

    private fun computeStreamSha256(handle: SourceFileHandle): ByteArray? {
        return try {
            val stream = handle.openInputStream() ?: return null
            val digest = MessageDigest.getInstance("SHA-256")
            stream.use { input ->
                val buf = ByteArray(65_536)
                while (true) {
                    val n = input.read(buf)
                    if (n <= 0) break
                    digest.update(buf, 0, n)
                }
            }
            digest.digest()
        } catch (_: Exception) {
            null
        }
    }

    private fun computeFileSha256(file: java.io.File): ByteArray? {
        return try {
            val digest = MessageDigest.getInstance("SHA-256")
            FileInputStream(file).use { input ->
                val buf = ByteArray(65_536)
                while (true) {
                    val n = input.read(buf)
                    if (n <= 0) break
                    digest.update(buf, 0, n)
                }
            }
            digest.digest()
        } catch (_: Exception) {
            null
        }
    }

    private fun readFully(stream: InputStream, buf: ByteArray): Int {
        var total = 0
        while (total < buf.size) {
            val n = stream.read(buf, total, buf.size - total)
            if (n <= 0) break
            total += n
        }
        return total
    }

    private fun ByteArray.toHex(): String = joinToString("") { "%02x".format(it) }
}
