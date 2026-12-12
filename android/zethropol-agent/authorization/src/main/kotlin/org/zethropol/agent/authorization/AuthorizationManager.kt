package org.zethropol.agent.authorization

import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.PairedDesktopRecord
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.protocol.CanonicalEncoding
import org.zethropol.agent.security.AgentCrypto

enum class Direction(val protoValue: Int) {
    DESKTOP_TO_ANDROID(1),
    ANDROID_TO_DESKTOP(2)
}

data class AuthReadyRequestModel(
    val direction: Direction,
    val connSessionId: ByteArray,
    val requestId: Long,
    val senderDeviceId: DeviceId,
    val receiverDeviceId: DeviceId,
    val requestedCapabilities: Long
)

data class AuthReadyAckModel(
    val direction: Direction,
    val connSessionId: ByteArray,
    val requestId: Long,
    val requestDigest: ByteArray,
    val responderDeviceId: DeviceId,
    val peerDeviceId: DeviceId,
    val grantedCapabilities: Long,
    val ready: Boolean
)

data class CapabilityRevokedModel(
    val affectedDirection: Direction,
    val connSessionId: ByteArray,
    val revokerDeviceId: DeviceId,
    val revocationSeq: Long,
    val revokedCapabilities: Long
)

/**
 * Enforces Stage 1.4.4-1.4.5 directional session authorization.
 * - Ties all AuthReady states strictly to active conn_session_id.
 * - Validates request_id, request_digest, subset rule, and ready==false => granted==0.
 * - Independently verifies Trusted && permissions_active && active session && capability on every incoming operation.
 */
class AuthorizationManager {
    private var activeConnSessionId: ByteArray? = null
    private val pendingRequestDigests = HashMap<Pair<Direction, Long>, ByteArray>()
    private val pendingRequestedMasks = HashMap<Pair<Direction, Long>, Long>()
    private val remoteGrantedMasks = HashMap<Direction, Long>()
    private val lastRevocationSeq = HashMap<Direction, Long>()
    private val locallyRevokedMasks = HashMap<Direction, Long>()

    fun onNewSession(connSessionId: ByteArray) {
        require(connSessionId.size == 16) { "connSessionId must be 16 bytes" }
        activeConnSessionId = connSessionId.copyOf()
        pendingRequestDigests.clear()
        pendingRequestedMasks.clear()
        remoteGrantedMasks.clear()
        lastRevocationSeq.clear()
        locallyRevokedMasks.clear()
    }

    fun clearSession() {
        activeConnSessionId = null
        pendingRequestDigests.clear()
        pendingRequestedMasks.clear()
        remoteGrantedMasks.clear()
        lastRevocationSeq.clear()
        locallyRevokedMasks.clear()
    }

    fun computeRequestDigest(req: AuthReadyRequestModel): ByteArray =
        AgentCrypto.sha256(
            CanonicalEncoding.buildAuthReadyRequestBytes(
                connSessionId = req.connSessionId,
                direction = req.direction.protoValue,
                requestId = req.requestId,
                senderDeviceId = req.senderDeviceId,
                receiverDeviceId = req.receiverDeviceId,
                requestedCapabilities = req.requestedCapabilities
            )
        )

    fun registerOutgoingRequest(req: AuthReadyRequestModel): AgentResult<ByteArray> {
        val activeSid = activeConnSessionId
            ?: return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "No active session."))
        if (!AgentCrypto.constantTimeEquals(activeSid, req.connSessionId)) {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Stale conn_session_id."))
        }
        val key = req.direction to req.requestId
        val digest = computeRequestDigest(req)
        val existing = pendingRequestDigests[key]
        if (existing != null) {
            return if (AgentCrypto.constantTimeEquals(existing, digest)) {
                AgentResult.Success(digest) // idempotent retry
            } else {
                AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Conflicting payload for same request_id."))
            }
        }
        pendingRequestDigests[key] = digest
        pendingRequestedMasks[key] = req.requestedCapabilities
        return AgentResult.Success(digest)
    }

    fun handleIncomingRequest(
        req: AuthReadyRequestModel,
        record: PairedDesktopRecord
    ): AgentResult<AuthReadyAckModel> {
        val activeSid = activeConnSessionId
            ?: return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "No active session."))
        if (!AgentCrypto.constantTimeEquals(activeSid, req.connSessionId)) {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Stale conn_session_id."))
        }
        val digest = computeRequestDigest(req)
        val isReady = record.trustState == TrustState.TRUSTED && record.permissionsActive
        val localPolicyMask = when (req.direction) {
            Direction.DESKTOP_TO_ANDROID -> record.capabilityPolicy.desktopToAndroidMask
            Direction.ANDROID_TO_DESKTOP -> record.capabilityPolicy.androidToDesktopMask
        }
        val revoked = locallyRevokedMasks[req.direction] ?: 0L
        val granted = if (isReady) (req.requestedCapabilities and localPolicyMask and revoked.inv()) else 0L
        return AgentResult.Success(
            AuthReadyAckModel(
                direction = req.direction,
                connSessionId = activeSid.copyOf(),
                requestId = req.requestId,
                requestDigest = digest,
                responderDeviceId = req.receiverDeviceId,
                peerDeviceId = req.senderDeviceId,
                grantedCapabilities = granted,
                ready = isReady
            )
        )
    }

    fun applyIncomingAck(ack: AuthReadyAckModel): AgentResult<Unit> {
        val activeSid = activeConnSessionId
            ?: return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "No active session."))
        if (!AgentCrypto.constantTimeEquals(activeSid, ack.connSessionId)) {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Stale conn_session_id in ACK."))
        }
        if (!ack.ready && ack.grantedCapabilities != 0L) {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_FORMAT, "ready=false requires granted=0."))
        }
        val key = ack.direction to ack.requestId
        val expectedDigest = pendingRequestDigests[key]
            ?: return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Unknown request_id in ACK."))
        if (!AgentCrypto.constantTimeEquals(expectedDigest, ack.requestDigest)) {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "request_digest mismatch in ACK."))
        }
        val requestedMask = pendingRequestedMasks[key] ?: 0L
        if ((ack.grantedCapabilities and requestedMask.inv()) != 0L) {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_FORMAT, "granted_capabilities exceeds requested."))
        }
        remoteGrantedMasks[ack.direction] = if (ack.ready) ack.grantedCapabilities else 0L
        return AgentResult.Success(Unit)
    }

    fun applyCapabilityRevoked(notice: CapabilityRevokedModel): AgentResult<Unit> {
        val activeSid = activeConnSessionId
            ?: return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "No active session."))
        if (!AgentCrypto.constantTimeEquals(activeSid, notice.connSessionId)) {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Stale conn_session_id in revoke."))
        }
        val prevSeq = lastRevocationSeq[notice.affectedDirection] ?: 0L
        if (notice.revocationSeq <= prevSeq) {
            return AgentResult.Failure(AgentError(AgentErrorCode.COUNTER_REPLAY_OR_GAP, "Non-monotonic revocation_seq."))
        }
        lastRevocationSeq[notice.affectedDirection] = notice.revocationSeq
        val cur = remoteGrantedMasks[notice.affectedDirection] ?: 0L
        remoteGrantedMasks[notice.affectedDirection] = cur and notice.revokedCapabilities.inv()
        return AgentResult.Success(Unit)
    }

    fun revokeLocalCapability(direction: Direction, capabilityBit: Long) {
        val cur = locallyRevokedMasks[direction] ?: 0L
        locallyRevokedMasks[direction] = cur or capabilityBit
    }

    fun canSendOperation(direction: Direction, capabilityBit: Long): Boolean {
        if (activeConnSessionId == null) return false
        val granted = remoteGrantedMasks[direction] ?: 0L
        return (granted and capabilityBit) == capabilityBit
    }

    /**
     * Independent receiver-side gate for every incoming normal operation.
     */
    fun canExecuteIncomingOperation(
        direction: Direction,
        connSessionId: ByteArray,
        capabilityBit: Long,
        record: PairedDesktopRecord
    ): Boolean {
        val activeSid = activeConnSessionId ?: return false
        if (!AgentCrypto.constantTimeEquals(activeSid, connSessionId)) return false
        if (record.trustState != TrustState.TRUSTED || !record.permissionsActive) return false
        val policyMask = when (direction) {
            Direction.DESKTOP_TO_ANDROID -> record.capabilityPolicy.desktopToAndroidMask
            Direction.ANDROID_TO_DESKTOP -> record.capabilityPolicy.androidToDesktopMask
        }
        val revoked = locallyRevokedMasks[direction] ?: 0L
        return ((policyMask and revoked.inv()) and capabilityBit) == capabilityBit
    }
}
