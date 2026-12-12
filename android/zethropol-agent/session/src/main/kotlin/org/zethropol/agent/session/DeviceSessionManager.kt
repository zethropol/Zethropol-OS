package org.zethropol.agent.session

import org.zethropol.agent.authorization.AuthorizationManager
import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.PairedDesktopRecord
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.protocol.CanonicalEncoding
import org.zethropol.agent.security.AgentCrypto
import org.zethropol.agent.security.IdentityKeyStore

data class EstablishedSession(
    val connSessionId: ByteArray,
    val connHash: ByteArray,
    val serverDeviceId: DeviceId,
    val clientDeviceId: DeviceId
)

/**
 * Manages per-connection SessionHello/SessionHelloAck -> conn_session_id -> SessionAuth/SessionAuthAck.
 * Invalidates prior AuthReady state whenever a new connection session is established.
 */
class DeviceSessionManager(
    private val keyStore: IdentityKeyStore,
    private val localKeyAlias: String,
    private val authorizationManager: AuthorizationManager
) {
    private var currentSession: EstablishedSession? = null

    fun activeSession(): EstablishedSession? = currentSession

    fun invalidateSession() {
        currentSession = null
        authorizationManager.clearSession()
    }

    fun computeConnHashAndSessionId(
        serverCertSha256Pin: ByteArray,
        serverDeviceId: DeviceId,
        clientDeviceId: DeviceId,
        serverConnNonce: ByteArray,
        clientConnNonce: ByteArray
    ): Pair<ByteArray, ByteArray> {
        val ctx = CanonicalEncoding.buildConnContext(
            protocolVersion = CanonicalEncoding.PROTOCOL_VERSION_V1,
            serverCertSha256Pin = serverCertSha256Pin,
            serverDeviceId = serverDeviceId,
            clientDeviceId = clientDeviceId,
            serverConnNonce = serverConnNonce,
            clientConnNonce = clientConnNonce
        )
        val connHash = AgentCrypto.sha256(ctx)
        val connSessionId = connHash.copyOfRange(0, 16)
        return connHash to connSessionId
    }

    fun createClientSessionAuthSignature(connHash: ByteArray): AgentResult<ByteArray> =
        keyStore.signSha256Ecdsa(localKeyAlias, CanonicalEncoding.buildSessionAuthClientSigInput(connHash))

    fun verifyServerSessionAuthAndActivate(
        record: PairedDesktopRecord,
        clientDeviceId: DeviceId,
        serverConnNonce: ByteArray,
        clientConnNonce: ByteArray,
        serverSignatureDer: ByteArray
    ): AgentResult<EstablishedSession> {
        if (record.trustState != TrustState.TRUSTED) {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Peer is not Trusted."))
        }
        val (connHash, connSessionId) = computeConnHashAndSessionId(
            serverCertSha256Pin = record.serverCertSha256Pin,
            serverDeviceId = record.serverDeviceId,
            clientDeviceId = clientDeviceId,
            serverConnNonce = serverConnNonce,
            clientConnNonce = clientConnNonce
        )
        val serverPkRes = AgentCrypto.loadP256PublicKeyFromSpki(record.serverPubKeySpkiDer)
        val serverPk = serverPkRes.getOrNull()
            ?: return AgentResult.Failure(serverPkRes.errorOrNull()!!)

        val sigInput = CanonicalEncoding.buildSessionAuthServerSigInput(connHash)
        if (!AgentCrypto.verifyP256EcdsaDer(serverPk, sigInput, serverSignatureDer)) {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_SIGNATURE, "Invalid server SessionAuth signature."))
        }

        val established = EstablishedSession(connSessionId, connHash, record.serverDeviceId, clientDeviceId)
        currentSession = established
        authorizationManager.onNewSession(connSessionId)
        return AgentResult.Success(established)
    }
}
