package org.zethropol.agent.security

import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.protocol.CanonicalEncoding
import java.nio.charset.StandardCharsets
import java.security.KeyFactory
import java.security.MessageDigest
import java.security.PublicKey
import java.security.Signature
import java.security.interfaces.ECPublicKey
import java.security.spec.X509EncodedKeySpec
import javax.crypto.Mac
import javax.crypto.spec.SecretKeySpec

data class SasDerivationResult(
    val prk: ByteArray,
    val sasConfirmKey: ByteArray,
    val sasCode: String,
    val sasConfirmationTag: ByteArray
)

object AgentCrypto {
    private const val MAX_ECDSA_P256_DER_BYTES = 72
    private const val SAS_REJECTION_LIMIT = 2_147_000_000L
    private const val MAX_SAS_ROUNDS = 16

    private val QR_CLIENT_PREFIX = "ZETHROPOL-QR-CLIENT-V1".toByteArray(StandardCharsets.US_ASCII)
    private val QR_SERVER_PREFIX = "ZETHROPOL-QR-SERVER-V1".toByteArray(StandardCharsets.US_ASCII)
    private val SAS_KEY_PREFIX = "ZETHROPOL-SAS-KEY-V1".toByteArray(StandardCharsets.US_ASCII)
    private val SAS_CODE_PREFIX = "ZETHROPOL-SAS-CODE-V1".toByteArray(StandardCharsets.US_ASCII)
    private val SAS_TAG_PREFIX = "ZETHROPOL-SAS-TAG-V1".toByteArray(StandardCharsets.US_ASCII)

    fun sha256(data: ByteArray): ByteArray =
        MessageDigest.getInstance("SHA-256").digest(data)

    fun computeCertSha256Pin(certDer: ByteArray): ByteArray = sha256(certDer)

    fun hmacSha256(key: ByteArray, data: ByteArray): ByteArray {
        val mac = Mac.getInstance("HmacSHA256")
        mac.init(SecretKeySpec(key, "HmacSHA256"))
        return mac.doFinal(data)
    }

    fun constantTimeEquals(a: ByteArray, b: ByteArray): Boolean =
        MessageDigest.isEqual(a, b)

    fun computeClientQrHmac(qrSecret: ByteArray, t1Hash: ByteArray): ByteArray {
        require(qrSecret.size == 32) { "qrSecret must be 32 bytes" }
        require(t1Hash.size == 32) { "t1Hash must be 32 bytes" }
        return hmacSha256(qrSecret, QR_CLIENT_PREFIX + t1Hash)
    }

    fun computeServerQrHmac(qrSecret: ByteArray, t1Hash: ByteArray, clientQrHmac: ByteArray): ByteArray {
        require(qrSecret.size == 32) { "qrSecret must be 32 bytes" }
        require(t1Hash.size == 32) { "t1Hash must be 32 bytes" }
        require(clientQrHmac.size == 32) { "clientQrHmac must be 32 bytes" }
        return hmacSha256(qrSecret, QR_SERVER_PREFIX + t1Hash + clientQrHmac)
    }

    fun hkdfExtract(salt: ByteArray, ikm: ByteArray): ByteArray =
        hmacSha256(salt, ikm)

    fun hkdfExpand(prk: ByteArray, info: ByteArray, length: Int): ByteArray {
        require(length in 1..(255 * 32)) { "Invalid HKDF length: $length" }
        val out = ByteArray(length)
        var t = ByteArray(0)
        var offset = 0
        var counter = 1
        while (offset < length) {
            t = hmacSha256(prk, t + info + byteArrayOf(counter.toByte()))
            val toCopy = minOf(t.size, length - offset)
            System.arraycopy(t, 0, out, offset, toCopy)
            offset += toCopy
            counter++
        }
        return out
    }

    fun deriveSasAndTag(
        qrSecret: ByteArray,
        serverNonce: ByteArray,
        clientNonce: ByteArray,
        t2Hash: ByteArray
    ): AgentResult<SasDerivationResult> {
        if (qrSecret.size != 32 || serverNonce.size != 32 || clientNonce.size != 32 || t2Hash.size != 32) {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_LENGTH, "All SAS inputs must be 32 bytes."))
        }
        val prk = hkdfExtract(serverNonce + clientNonce, qrSecret)
        val sasConfirmKey = hkdfExpand(prk, SAS_KEY_PREFIX + t2Hash, 32)
        var sasCode: String? = null
        for (round in 0 until MAX_SAS_ROUNDS) {
            val block = hkdfExpand(prk, SAS_CODE_PREFIX + t2Hash + byteArrayOf(round.toByte()), 32)
            for (i in 0 until 8) {
                val raw = ((block[4 * i].toInt() and 0xFF) shl 24) or
                    ((block[4 * i + 1].toInt() and 0xFF) shl 16) or
                    ((block[4 * i + 2].toInt() and 0xFF) shl 8) or
                    (block[4 * i + 3].toInt() and 0xFF)
                val u = (raw and 0x7FFFFFFF).toLong()
                if (u < SAS_REJECTION_LIMIT) {
                    sasCode = String.format("%06d", (u % 1_000_000L).toInt())
                    break
                }
            }
            if (sasCode != null) break
        }
        val code = sasCode ?: return AgentResult.Failure(
            AgentError(AgentErrorCode.CRYPTO_ERROR, "SAS rejection sampling exhausted.")
        )
        val sasTag = hmacSha256(sasConfirmKey, SAS_TAG_PREFIX + t2Hash + code.toByteArray(StandardCharsets.US_ASCII))
        return AgentResult.Success(SasDerivationResult(prk, sasConfirmKey, code, sasTag))
    }

    fun loadP256PublicKeyFromSpki(spkiDer: ByteArray): AgentResult<ECPublicKey> {
        if (spkiDer.size != CanonicalEncoding.P256_SPKI_DER_BYTES) {
            return AgentResult.Failure(
                AgentError(AgentErrorCode.INVALID_LENGTH, "P-256 uncompressed SPKI DER must be 91 bytes.")
            )
        }
        return try {
            val kf = KeyFactory.getInstance("EC")
            val pub = kf.generatePublic(X509EncodedKeySpec(spkiDer)) as? ECPublicKey
                ?: return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_FORMAT, "Not an EC public key."))
            if (pub.params.order.bitLength() != 256) {
                return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_FORMAT, "EC key is not P-256."))
            }
            AgentResult.Success(pub)
        } catch (e: Exception) {
            AgentResult.Failure(AgentError(AgentErrorCode.INVALID_FORMAT, "Invalid SPKI DER: ${e.message}"))
        }
    }

    /**
     * Single-hash P-256 ECDSA verification using SHA256withECDSA.
     * Rejects empty, oversized (>72B), or trailing-byte DER signatures.
     */
    fun verifyP256EcdsaDer(publicKey: PublicKey, rawMessage: ByteArray, signatureDer: ByteArray): Boolean {
        if (signatureDer.size < 8 || signatureDer.size > MAX_ECDSA_P256_DER_BYTES) {
            return false
        }
        // Strict ASN.1 SEQUENCE length check to reject trailing bytes
        if (signatureDer[0] != 0x30.toByte()) return false
        val seqLen = signatureDer[1].toInt() and 0xFF
        if (seqLen >= 0x80 || 2 + seqLen != signatureDer.size) return false

        return try {
            val sig = Signature.getInstance("SHA256withECDSA")
            sig.initVerify(publicKey)
            sig.update(rawMessage)
            sig.verify(signatureDer)
        } catch (_: Exception) {
            false
        }
    }
}
