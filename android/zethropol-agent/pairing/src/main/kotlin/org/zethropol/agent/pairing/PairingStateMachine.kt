package org.zethropol.agent.pairing

import org.zethropol.agent.core.AgentClock
import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.PairedDesktopRecord
import org.zethropol.agent.persistence.PairedDesktopRepository
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.protocol.CanonicalEncoding
import org.zethropol.agent.protocol.MessageSequenceTracker
import org.zethropol.agent.security.AgentCrypto
import org.zethropol.agent.security.IdentityKeyStore

enum class PairingStage {
    IDLE,
    HELLO_SENT,
    PROOF_SENT,
    AUTH_SENT,
    SAS_PENDING,
    USER_CONFIRMING,
    PENDING_TRUST,
    TRUSTED,
    ABORTED
}

/**
 * Client-side (Android) pairing state machine implementing Stages 1.3.1-1.4.3:
 * PairHello -> PairHelloAck -> PairProof -> PairProofAck -> PairAuth -> PairAuthAck
 * -> PairSas -> PairUserConfirmation -> PairComplete -> PairCompleteAck -> PairFinalized -> PairFinalizedAck.
 */
class PairingStateMachine(
    private val invitation: QrInvitation,
    private val clientDeviceId: DeviceId,
    private val clientPubKeySpki: ByteArray,
    private val clientNonce: ByteArray,
    private val keyStore: IdentityKeyStore,
    private val localKeyAlias: String,
    private val repository: PairedDesktopRepository,
    private val clock: AgentClock
) {
    val sequenceTracker = MessageSequenceTracker()
    var stage: PairingStage = PairingStage.IDLE
        private set

    var sasCode: String? = null
        private set
    private var t1Hash: ByteArray? = null
    private var t2Hash: ByteArray? = null
    private var sasTag: ByteArray? = null
    private var serverPubKeySpki: ByteArray? = null
    private var serverNonce: ByteArray? = null
    private var localUserApproved: Boolean = false
    private var remoteUserApproved: Boolean = false

    fun beginHello(): AgentResult<Int> {
        if (stage != PairingStage.IDLE) return fail(AgentErrorCode.INVALID_STATE, "Already started.")
        if (clock.nowEpochSeconds() > invitation.expiresAtEpoch) return abort(AgentErrorCode.INVALID_STATE, "Expired.")
        stage = PairingStage.HELLO_SENT
        return sequenceTracker.nextClientMsgId()
    }

    fun onPairHelloAck(
        serverMsgId: Int,
        serverDeviceId: DeviceId,
        srvNonce: ByteArray,
        srvPubKeySpki: ByteArray
    ): AgentResult<ByteArray> {
        if (stage != PairingStage.HELLO_SENT) return abort(AgentErrorCode.INVALID_STATE, "Unexpected PairHelloAck.")
        val seqRes = sequenceTracker.acceptServerMsgId(0, serverMsgId)
        if (seqRes.isFailure) return abort(AgentErrorCode.COUNTER_REPLAY_OR_GAP, seqRes.errorOrNull()!!.message)
        if (serverDeviceId != invitation.serverDeviceId) return abort(AgentErrorCode.INVALID_STATE, "Server ID mismatch.")
        if (AgentCrypto.loadP256PublicKeyFromSpki(srvPubKeySpki).isFailure) {
            return abort(AgentErrorCode.INVALID_FORMAT, "Invalid server SPKI.")
        }

        serverNonce = srvNonce.copyOf()
        serverPubKeySpki = srvPubKeySpki.copyOf()
        val t1 = CanonicalEncoding.buildT1(
            protocolVersion = invitation.protocolVersion,
            sessionId = invitation.sessionId,
            invitationNonce = invitation.invitationNonce,
            serverCertSha256Pin = invitation.serverCertSha256Pin,
            serverDeviceId = serverDeviceId,
            clientDeviceId = clientDeviceId,
            serverPubKeySpki = srvPubKeySpki,
            clientPubKeySpki = clientPubKeySpki,
            serverNonce = srvNonce,
            clientNonce = clientNonce
        )
        val h1 = AgentCrypto.sha256(t1)
        t1Hash = h1
        val cliHmac = AgentCrypto.computeClientQrHmac(invitation.qrSecret, h1)
        stage = PairingStage.PROOF_SENT
        sequenceTracker.nextClientMsgId()
        return AgentResult.Success(cliHmac)
    }

    fun onPairProofAck(serverMsgId: Int, serverQrHmac: ByteArray): AgentResult<ByteArray> {
        if (stage != PairingStage.PROOF_SENT) return abort(AgentErrorCode.INVALID_STATE, "Unexpected PairProofAck.")
        val seqRes = sequenceTracker.acceptServerMsgId(0, serverMsgId)
        if (seqRes.isFailure) return abort(AgentErrorCode.COUNTER_REPLAY_OR_GAP, seqRes.errorOrNull()!!.message)

        val h1 = t1Hash!!
        val cliHmac = AgentCrypto.computeClientQrHmac(invitation.qrSecret, h1)
        val expectedSrvHmac = AgentCrypto.computeServerQrHmac(invitation.qrSecret, h1, cliHmac)
        if (!AgentCrypto.constantTimeEquals(expectedSrvHmac, serverQrHmac)) {
            return abort(AgentErrorCode.INVALID_HMAC, "Invalid server_qr_hmac.")
        }

        val t2 = CanonicalEncoding.buildT2(h1, cliHmac, serverQrHmac)
        val h2 = AgentCrypto.sha256(t2)
        t2Hash = h2
        val sigRes = keyStore.signSha256Ecdsa(localKeyAlias, CanonicalEncoding.buildClientAuthSigInput(h2))
        if (sigRes.isFailure) return abort(AgentErrorCode.CRYPTO_ERROR, sigRes.errorOrNull()!!.message)
        stage = PairingStage.AUTH_SENT
        sequenceTracker.nextClientMsgId()
        return sigRes
    }

    fun onPairAuthAckAndSas(
        authAckMsgId: Int,
        serverSignatureDer: ByteArray,
        sasMsgId: Int,
        receivedSasTag: ByteArray
    ): AgentResult<String> {
        if (stage != PairingStage.AUTH_SENT) return abort(AgentErrorCode.INVALID_STATE, "Unexpected PairAuthAck.")
        if (sequenceTracker.acceptServerMsgId(0, authAckMsgId).isFailure) {
            return abort(AgentErrorCode.COUNTER_REPLAY_OR_GAP, "Bad authAck msg_id.")
        }
        val h2 = t2Hash!!
        val srvPk = AgentCrypto.loadP256PublicKeyFromSpki(serverPubKeySpki!!).getOrNull()!!
        if (!AgentCrypto.verifyP256EcdsaDer(srvPk, CanonicalEncoding.buildServerAuthSigInput(h2), serverSignatureDer)) {
            return abort(AgentErrorCode.INVALID_SIGNATURE, "Invalid server PairAuthAck signature.")
        }
        if (sequenceTracker.acceptServerMsgId(0, sasMsgId).isFailure) {
            return abort(AgentErrorCode.COUNTER_REPLAY_OR_GAP, "Bad sas msg_id.")
        }

        val sasRes = AgentCrypto.deriveSasAndTag(invitation.qrSecret, serverNonce!!, clientNonce, h2)
        val sas = sasRes.getOrNull() ?: return abort(AgentErrorCode.CRYPTO_ERROR, sasRes.errorOrNull()!!.message)
        if (!AgentCrypto.constantTimeEquals(sas.sasConfirmationTag, receivedSasTag)) {
            return abort(AgentErrorCode.INVALID_HMAC, "SAS confirmation tag mismatch.")
        }
        sasCode = sas.sasCode
        sasTag = sas.sasConfirmationTag
        stage = PairingStage.SAS_PENDING
        return AgentResult.Success(sas.sasCode)
    }

    fun currentTranscriptHash(): ByteArray? = t2Hash?.copyOf()

    fun submitLocalUserConfirmation(approved: Boolean): AgentResult<Unit> {
        if (stage != PairingStage.SAS_PENDING && stage != PairingStage.USER_CONFIRMING) {
            return abort(AgentErrorCode.INVALID_STATE, "Not in SAS confirmation stage.")
        }
        if (!approved) return abort(AgentErrorCode.INVALID_STATE, "User rejected SAS.")
        localUserApproved = true
        stage = PairingStage.USER_CONFIRMING
        sequenceTracker.nextClientMsgId()
        return AgentResult.Success(Unit)
    }

    fun onRemoteUserConfirmation(
        serverMsgId: Int,
        approverDeviceId: DeviceId,
        peerDeviceId: DeviceId,
        transcriptHash: ByteArray,
        receivedSasTag: ByteArray,
        approved: Boolean
    ): AgentResult<Unit> {
        if (stage != PairingStage.SAS_PENDING && stage != PairingStage.USER_CONFIRMING) {
            return abort(AgentErrorCode.INVALID_STATE, "Unexpected remote confirmation.")
        }
        if (sequenceTracker.acceptServerMsgId(0, serverMsgId).isFailure) {
            return abort(AgentErrorCode.COUNTER_REPLAY_OR_GAP, "Bad confirmation msg_id.")
        }
        if (!approved || approverDeviceId != invitation.serverDeviceId || peerDeviceId != clientDeviceId ||
            !AgentCrypto.constantTimeEquals(t2Hash!!, transcriptHash) ||
            !AgentCrypto.constantTimeEquals(sasTag!!, receivedSasTag)
        ) {
            return abort(AgentErrorCode.INVALID_STATE, "Invalid remote user confirmation.")
        }
        remoteUserApproved = true
        stage = PairingStage.USER_CONFIRMING
        return AgentResult.Success(Unit)
    }

    fun onPairComplete(serverMsgId: Int, transcriptHash: ByteArray): AgentResult<ByteArray> {
        if (stage != PairingStage.USER_CONFIRMING || !localUserApproved || !remoteUserApproved) {
            return abort(AgentErrorCode.INVALID_STATE, "Both user confirmations required before PairComplete.")
        }
        if (sequenceTracker.acceptServerMsgId(0, serverMsgId).isFailure) {
            return abort(AgentErrorCode.COUNTER_REPLAY_OR_GAP, "Bad PairComplete msg_id.")
        }
        if (!AgentCrypto.constantTimeEquals(t2Hash!!, transcriptHash)) {
            return abort(AgentErrorCode.INVALID_STATE, "PairComplete transcript_hash mismatch.")
        }
        // Persist PendingTrust (24h TTL, permissionsActive = false)
        val record = PairedDesktopRecord(
            serverDeviceId = invitation.serverDeviceId,
            serverPubKeySpkiDer = serverPubKeySpki!!.copyOf(),
            serverCertSha256Pin = invitation.serverCertSha256Pin.copyOf(),
            trustState = TrustState.PENDING_TRUST,
            permissionsActive = false,
            pendingSessionId = invitation.sessionId.copyOf(),
            pendingT2Hash = t2Hash!!.copyOf(),
            pendingTrustExpiresAtEpoch = clock.nowEpochSeconds() + PENDING_TRUST_TTL_SECONDS
        )
        repository.upsert(record)
        stage = PairingStage.PENDING_TRUST
        sequenceTracker.nextClientMsgId()
        return AgentResult.Success(t2Hash!!.copyOf())
    }

    fun onPairFinalized(serverMsgId: Int, transcriptHash: ByteArray, trustEstablished: Boolean): AgentResult<ByteArray> {
        if (stage != PairingStage.PENDING_TRUST || !trustEstablished) {
            return abort(AgentErrorCode.INVALID_STATE, "Invalid PairFinalized.")
        }
        if (sequenceTracker.acceptServerMsgId(0, serverMsgId).isFailure) {
            return abort(AgentErrorCode.COUNTER_REPLAY_OR_GAP, "Bad PairFinalized msg_id.")
        }
        if (!AgentCrypto.constantTimeEquals(t2Hash!!, transcriptHash)) {
            return abort(AgentErrorCode.INVALID_STATE, "PairFinalized transcript_hash mismatch.")
        }
        val cur = repository.findByDeviceId(invitation.serverDeviceId)!!
        if (cur.isPendingTrustExpired(clock.nowEpochSeconds())) {
            repository.upsert(cur.copy(trustState = TrustState.EXPIRED, permissionsActive = false))
            return abort(AgentErrorCode.INVALID_STATE, "PendingTrust 24h expired.")
        }
        repository.upsert(
            cur.copy(
                trustState = TrustState.TRUSTED,
                permissionsActive = true,
                pendingSessionId = null,
                pendingT2Hash = null
            )
        )
        invitation.wipeSecret()
        stage = PairingStage.TRUSTED
        sequenceTracker.nextClientMsgId()
        return AgentResult.Success(t2Hash!!.copyOf())
    }

    fun createFinalizeSyncSignature(record: PairedDesktopRecord): AgentResult<ByteArray> {
        if (record.trustState != TrustState.PENDING_TRUST || record.isPendingTrustExpired(clock.nowEpochSeconds())) {
            return fail(AgentErrorCode.INVALID_STATE, "No valid PendingTrust record to finalize.")
        }
        val input = CanonicalEncoding.buildFinalizeInput(
            protocolVersion = CanonicalEncoding.PROTOCOL_VERSION_V1,
            sessionId = record.pendingSessionId!!,
            clientDeviceId = clientDeviceId,
            serverDeviceId = record.serverDeviceId,
            t2Hash = record.pendingT2Hash!!
        )
        return keyStore.signSha256Ecdsa(localKeyAlias, input)
    }

    fun abort(code: AgentErrorCode, message: String): AgentResult.Failure {
        invitation.wipeSecret()
        stage = PairingStage.ABORTED
        return AgentResult.Failure(AgentError(code, message))
    }

    private fun fail(code: AgentErrorCode, message: String) =
        AgentResult.Failure(AgentError(code, message))

    companion object {
        const val PENDING_TRUST_TTL_SECONDS: Long = 24L * 3600L // 24 hours
    }
}
