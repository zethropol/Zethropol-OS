package org.zethropol.agent.protocol

import org.zethropol.agent.core.DeviceId
import java.io.ByteArrayOutputStream
import java.nio.charset.StandardCharsets

/**
 * Deterministic canonical byte encoding per Stage 1.4.1-1.4.14.
 * Protobuf serialization bytes are NEVER used as cryptographic transcript inputs.
 */
object CanonicalEncoding {
    const val PROTOCOL_VERSION_V1: Int = 1
    const val SESSION_ID_BYTES: Int = 16
    const val INVITATION_NONCE_BYTES: Int = 16
    const val NONCE_BYTES: Int = 32
    const val HASH_BYTES: Int = 32
    const val P256_SPKI_DER_BYTES: Int = 91

    private val DOMAIN_T1 = "ZETHROPOL-PAIR-T1-V1".toByteArray(StandardCharsets.US_ASCII)
    private val DOMAIN_T2 = "ZETHROPOL-PAIR-T2-V1".toByteArray(StandardCharsets.US_ASCII)
    private val DOMAIN_FINALIZE = "ZETHROPOL-FINALIZE-V1".toByteArray(StandardCharsets.US_ASCII)
    private val DOMAIN_CERT_ROT = "ZETHROPOL-CERT-ROT-V1".toByteArray(StandardCharsets.US_ASCII)
    private val DOMAIN_CONN_SID = "ZETHROPOL-CONN-SID-V1".toByteArray(StandardCharsets.US_ASCII)
    private val DOMAIN_AUTH_REQ = "ZETHROPOL-AUTH-REQ-V1".toByteArray(StandardCharsets.US_ASCII)
    private val DOMAIN_SIG_CLIENT = "ZETHROPOL-SIG-CLIENT-V1".toByteArray(StandardCharsets.US_ASCII)
    private val DOMAIN_SIG_SERVER = "ZETHROPOL-SIG-SERVER-V1".toByteArray(StandardCharsets.US_ASCII)
    private val DOMAIN_CONN_AUTH_CLIENT = "ZETHROPOL-CONN-AUTH-CLIENT-V1".toByteArray(StandardCharsets.US_ASCII)
    private val DOMAIN_CONN_AUTH_SERVER = "ZETHROPOL-CONN-AUTH-SERVER-V1".toByteArray(StandardCharsets.US_ASCII)

    fun u32Be(value: Int): ByteArray = byteArrayOf(
        ((value ushr 24) and 0xFF).toByte(),
        ((value ushr 16) and 0xFF).toByte(),
        ((value ushr 8) and 0xFF).toByte(),
        (value and 0xFF).toByte()
    )

    fun u64Be(value: Long): ByteArray = byteArrayOf(
        ((value ushr 56) and 0xFF).toByte(),
        ((value ushr 48) and 0xFF).toByte(),
        ((value ushr 40) and 0xFF).toByte(),
        ((value ushr 32) and 0xFF).toByte(),
        ((value ushr 24) and 0xFF).toByte(),
        ((value ushr 16) and 0xFF).toByte(),
        ((value ushr 8) and 0xFF).toByte(),
        (value and 0xFF).toByte()
    )

    fun lv(bytes: ByteArray): ByteArray {
        val out = ByteArrayOutputStream(4 + bytes.size)
        out.write(u32Be(bytes.size))
        out.write(bytes)
        return out.toByteArray()
    }

    fun buildT1(
        protocolVersion: Int,
        sessionId: ByteArray,
        invitationNonce: ByteArray,
        serverCertSha256Pin: ByteArray,
        serverDeviceId: DeviceId,
        clientDeviceId: DeviceId,
        serverPubKeySpki: ByteArray,
        clientPubKeySpki: ByteArray,
        serverNonce: ByteArray,
        clientNonce: ByteArray
    ): ByteArray {
        require(sessionId.size == SESSION_ID_BYTES) { "sessionId must be $SESSION_ID_BYTES bytes" }
        require(invitationNonce.size == INVITATION_NONCE_BYTES) { "invitationNonce must be $INVITATION_NONCE_BYTES bytes" }
        require(serverCertSha256Pin.size == HASH_BYTES) { "serverCertSha256Pin must be $HASH_BYTES bytes" }
        require(serverPubKeySpki.size == P256_SPKI_DER_BYTES) { "serverPubKeySpki must be $P256_SPKI_DER_BYTES bytes" }
        require(clientPubKeySpki.size == P256_SPKI_DER_BYTES) { "clientPubKeySpki must be $P256_SPKI_DER_BYTES bytes" }
        require(serverNonce.size == NONCE_BYTES) { "serverNonce must be $NONCE_BYTES bytes" }
        require(clientNonce.size == NONCE_BYTES) { "clientNonce must be $NONCE_BYTES bytes" }

        val out = ByteArrayOutputStream(426)
        out.write(lv(DOMAIN_T1))
        out.write(u32Be(protocolVersion))
        out.write(sessionId)
        out.write(invitationNonce)
        out.write(serverCertSha256Pin)
        out.write(lv(serverDeviceId.toAsciiBytes()))
        out.write(lv(clientDeviceId.toAsciiBytes()))
        out.write(lv(serverPubKeySpki))
        out.write(lv(clientPubKeySpki))
        out.write(serverNonce)
        out.write(clientNonce)
        return out.toByteArray()
    }

    fun buildT2(
        t1Hash: ByteArray,
        clientQrHmac: ByteArray,
        serverQrHmac: ByteArray
    ): ByteArray {
        require(t1Hash.size == HASH_BYTES) { "t1Hash must be $HASH_BYTES bytes" }
        require(clientQrHmac.size == HASH_BYTES) { "clientQrHmac must be $HASH_BYTES bytes" }
        require(serverQrHmac.size == HASH_BYTES) { "serverQrHmac must be $HASH_BYTES bytes" }

        val out = ByteArrayOutputStream(120)
        out.write(lv(DOMAIN_T2))
        out.write(t1Hash)
        out.write(clientQrHmac)
        out.write(serverQrHmac)
        return out.toByteArray()
    }

    fun buildFinalizeInput(
        protocolVersion: Int,
        sessionId: ByteArray,
        clientDeviceId: DeviceId,
        serverDeviceId: DeviceId,
        t2Hash: ByteArray
    ): ByteArray {
        require(sessionId.size == SESSION_ID_BYTES) { "sessionId must be $SESSION_ID_BYTES bytes" }
        require(t2Hash.size == HASH_BYTES) { "t2Hash must be $HASH_BYTES bytes" }

        val out = ByteArrayOutputStream(157)
        out.write(lv(DOMAIN_FINALIZE))
        out.write(u32Be(protocolVersion))
        out.write(sessionId)
        out.write(lv(clientDeviceId.toAsciiBytes()))
        out.write(lv(serverDeviceId.toAsciiBytes()))
        out.write(t2Hash)
        return out.toByteArray()
    }

    fun buildCertRotationInput(
        serverDeviceId: DeviceId,
        rotationSeq: Long,
        oldCertSha256Pin: ByteArray,
        newCertSha256Pin: ByteArray,
        validFromEpoch: Long,
        validUntilEpoch: Long
    ): ByteArray {
        require(oldCertSha256Pin.size == HASH_BYTES) { "oldCertSha256Pin must be $HASH_BYTES bytes" }
        require(newCertSha256Pin.size == HASH_BYTES) { "newCertSha256Pin must be $HASH_BYTES bytes" }

        val out = ByteArrayOutputStream(153)
        out.write(lv(DOMAIN_CERT_ROT))
        out.write(lv(serverDeviceId.toAsciiBytes()))
        out.write(u64Be(rotationSeq))
        out.write(oldCertSha256Pin)
        out.write(newCertSha256Pin)
        out.write(u64Be(validFromEpoch))
        out.write(u64Be(validUntilEpoch))
        return out.toByteArray()
    }

    fun buildConnContext(
        protocolVersion: Int,
        serverCertSha256Pin: ByteArray,
        serverDeviceId: DeviceId,
        clientDeviceId: DeviceId,
        serverConnNonce: ByteArray,
        clientConnNonce: ByteArray
    ): ByteArray {
        require(serverCertSha256Pin.size == HASH_BYTES) { "serverCertSha256Pin must be $HASH_BYTES bytes" }
        require(serverConnNonce.size == NONCE_BYTES) { "serverConnNonce must be $NONCE_BYTES bytes" }
        require(clientConnNonce.size == NONCE_BYTES) { "clientConnNonce must be $NONCE_BYTES bytes" }

        val out = ByteArrayOutputStream(205)
        out.write(lv(DOMAIN_CONN_SID))
        out.write(u32Be(protocolVersion))
        out.write(serverCertSha256Pin)
        out.write(lv(serverDeviceId.toAsciiBytes()))
        out.write(lv(clientDeviceId.toAsciiBytes()))
        out.write(serverConnNonce)
        out.write(clientConnNonce)
        return out.toByteArray()
    }

    fun buildAuthReadyRequestBytes(
        connSessionId: ByteArray,
        direction: Int,
        requestId: Long,
        senderDeviceId: DeviceId,
        receiverDeviceId: DeviceId,
        requestedCapabilities: Long
    ): ByteArray {
        require(connSessionId.size == SESSION_ID_BYTES) { "connSessionId must be $SESSION_ID_BYTES bytes" }

        val out = ByteArrayOutputStream(141)
        out.write(lv(DOMAIN_AUTH_REQ))
        out.write(connSessionId)
        out.write(u32Be(direction))
        out.write(u64Be(requestId))
        out.write(lv(senderDeviceId.toAsciiBytes()))
        out.write(lv(receiverDeviceId.toAsciiBytes()))
        out.write(u64Be(requestedCapabilities))
        return out.toByteArray()
    }

    fun buildClientAuthSigInput(t2Hash: ByteArray): ByteArray {
        require(t2Hash.size == HASH_BYTES)
        return DOMAIN_SIG_CLIENT + t2Hash
    }

    fun buildServerAuthSigInput(t2Hash: ByteArray): ByteArray {
        require(t2Hash.size == HASH_BYTES)
        return DOMAIN_SIG_SERVER + t2Hash
    }

    fun buildSessionAuthClientSigInput(connHash: ByteArray): ByteArray {
        require(connHash.size == HASH_BYTES)
        return DOMAIN_CONN_AUTH_CLIENT + connHash
    }

    fun buildSessionAuthServerSigInput(connHash: ByteArray): ByteArray {
        require(connHash.size == HASH_BYTES)
        return DOMAIN_CONN_AUTH_SERVER + connHash
    }
}
