package org.zethropol.agent.transport

import org.zethropol.agent.core.AgentClock
import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.PairedDesktopRecord
import org.zethropol.agent.persistence.PairedDesktopRepository
import org.zethropol.agent.protocol.CanonicalEncoding
import org.zethropol.agent.security.AgentCrypto

data class CertRotationNoticeModel(
    val serverDeviceId: DeviceId,
    val rotationSeq: Long,
    val oldCertSha256Pin: ByteArray,
    val newCertSha256Pin: ByteArray,
    val validFromEpoch: Long,
    val validUntilEpoch: Long,
    val serverSignatureDer: ByteArray
)

/**
 * Validates CertRotationNotice / CertRotationChain (max 5 notices) using the previously pinned
 * persistent P-256 server public key, and atomically updates the stored TLS certificate pin.
 */
object CertRotationValidator {
    const val MAX_CHAIN_LENGTH = 5

    fun validateAndApplyChain(
        record: PairedDesktopRecord,
        presentedLeafPin: ByteArray,
        notices: List<CertRotationNoticeModel>,
        repository: PairedDesktopRepository,
        clock: AgentClock
    ): AgentResult<ByteArray> {
        if (notices.isEmpty() || notices.size > MAX_CHAIN_LENGTH) {
            return AgentResult.Failure(
                AgentError(AgentErrorCode.INVALID_FORMAT, "CertRotationChain must contain 1..$MAX_CHAIN_LENGTH notices.")
            )
        }
        val srvPkRes = AgentCrypto.loadP256PublicKeyFromSpki(record.serverPubKeySpkiDer)
        val srvPk = srvPkRes.getOrNull() ?: return AgentResult.Failure(srvPkRes.errorOrNull()!!)

        val now = clock.nowEpochSeconds()
        var expectedOldPin = record.serverCertSha256Pin
        var prevSeq = record.lastRotationSeq

        for (notice in notices) {
            if (notice.serverDeviceId != record.serverDeviceId) {
                return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "server_device_id mismatch."))
            }
            if (notice.rotationSeq <= prevSeq) {
                return AgentResult.Failure(AgentError(AgentErrorCode.COUNTER_REPLAY_OR_GAP, "Non-monotonic rotation_seq."))
            }
            if (!AgentCrypto.constantTimeEquals(notice.oldCertSha256Pin, expectedOldPin)) {
                return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Broken cert rotation pin chain."))
            }
            if (now < notice.validFromEpoch || now > notice.validUntilEpoch) {
                return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "CertRotationNotice outside validity window."))
            }
            val sigInput = CanonicalEncoding.buildCertRotationInput(
                serverDeviceId = notice.serverDeviceId,
                rotationSeq = notice.rotationSeq,
                oldCertSha256Pin = notice.oldCertSha256Pin,
                newCertSha256Pin = notice.newCertSha256Pin,
                validFromEpoch = notice.validFromEpoch,
                validUntilEpoch = notice.validUntilEpoch
            )
            if (!AgentCrypto.verifyP256EcdsaDer(srvPk, sigInput, notice.serverSignatureDer)) {
                return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_SIGNATURE, "Invalid CertRotationNotice signature."))
            }
            expectedOldPin = notice.newCertSha256Pin
            prevSeq = notice.rotationSeq
        }

        if (!AgentCrypto.constantTimeEquals(expectedOldPin, presentedLeafPin)) {
            return AgentResult.Failure(
                AgentError(AgentErrorCode.INVALID_STATE, "Final rotated pin does not match presented TLS leaf certificate.")
            )
        }

        if (!repository.updateCertPin(record.serverDeviceId, presentedLeafPin, prevSeq)) {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Failed to persist rotated cert pin."))
        }
        return AgentResult.Success(presentedLeafPin.copyOf())
    }
}
