package org.zethropol.agent.transport

import okhttp3.ConnectionSpec
import okhttp3.EventListener
import okhttp3.OkHttpClient
import okhttp3.TlsVersion
import org.zethropol.agent.security.AgentCrypto
import java.security.SecureRandom
import java.security.cert.CertificateException
import java.security.cert.X509Certificate
import java.security.interfaces.ECPublicKey
import java.util.concurrent.TimeUnit
import javax.net.ssl.HostnameVerifier
import javax.net.ssl.SSLContext
import javax.net.ssl.SSLSession
import javax.net.ssl.X509TrustManager

private const val OID_EKU_SERVER_AUTH = "1.3.6.1.5.5.7.3.1"

internal fun verifyLeafCertificateRequirements(chain: Array<out X509Certificate>?, requireExtensions: Boolean): X509Certificate {
    if (chain == null || chain.size != 1) {
        throw CertificateException("Expected single self-signed leaf certificate.")
    }
    val leaf = chain[0]
    leaf.checkValidity()
    val pub = leaf.publicKey as? ECPublicKey
        ?: throw CertificateException("Server TLS certificate must use EC public key.")
    if (pub.params.order.bitLength() != 256) {
        throw CertificateException("Server TLS certificate must use P-256 curve.")
    }
    if (requireExtensions) {
        val ku = leaf.keyUsage
        if (ku == null || ku.isEmpty() || !ku[0]) {
            throw CertificateException("Server TLS certificate missing digitalSignature KeyUsage.")
        }
        val eku = leaf.extendedKeyUsage
        if (eku == null || OID_EKU_SERVER_AUTH !in eku) {
            throw CertificateException("Server TLS certificate missing id-kp-serverAuth EKU.")
        }
    }
    return leaf
}

/**
 * Strictly pins the expected SHA-256 server certificate fingerprint.
 * NEVER implements trust-all; rejects any pin mismatch immediately.
 */
class PinnedSelfSignedTrustManager(
    private val expectedCertSha256Pin: ByteArray,
    private val requireStrictExtensions: Boolean = true
) : X509TrustManager {
    init {
        require(expectedCertSha256Pin.size == 32) { "expectedCertSha256Pin must be 32 bytes" }
    }

    override fun checkClientTrusted(chain: Array<out X509Certificate>?, authType: String?) {
        throw CertificateException("Client trust not supported in client TrustManager.")
    }

    override fun checkServerTrusted(chain: Array<out X509Certificate>?, authType: String?) {
        val leaf = verifyLeafCertificateRequirements(chain, requireStrictExtensions)
        val actualPin = AgentCrypto.computeCertSha256Pin(leaf.encoded)
        if (!AgentCrypto.constantTimeEquals(actualPin, expectedCertSha256Pin)) {
            throw CertificateException("TLS server certificate SHA-256 pin mismatch.")
        }
    }

    override fun getAcceptedIssuers(): Array<X509Certificate> = emptyArray()
}

/**
 * Verifies the leaf certificate SHA-256 pin instead of static IP/DNS SAN,
 * enabling seamless LAN <-> Tailscale address transitions without weakening pin verification.
 */
class PinnedHostnameVerifier(
    private val expectedCertSha256Pin: ByteArray
) : HostnameVerifier {
    override fun verify(hostname: String?, session: SSLSession?): Boolean {
        val certs = try {
            session?.peerCertificates
        } catch (_: Exception) {
            return false
        } ?: return false
        val leaf = certs.firstOrNull() as? X509Certificate ?: return false
        val actualPin = AgentCrypto.computeCertSha256Pin(leaf.encoded)
        return AgentCrypto.constantTimeEquals(actualPin, expectedCertSha256Pin)
    }
}

/**
 * Restricted TrustManager used ONLY for the Cert-Recovery channel.
 * Captures the presented leaf certificate pin for P-256 CertRotationNotice verification.
 * Normal application messages are strictly forbidden on connections using this TrustManager.
 */
class CertRecoveryTrustManager(
    private val requireStrictExtensions: Boolean = true
) : X509TrustManager {
    @Volatile
    var capturedLeafPin: ByteArray? = null
        private set

    override fun checkClientTrusted(chain: Array<out X509Certificate>?, authType: String?) {
        throw CertificateException("Client trust not supported.")
    }

    override fun checkServerTrusted(chain: Array<out X509Certificate>?, authType: String?) {
        val leaf = verifyLeafCertificateRequirements(chain, requireStrictExtensions)
        capturedLeafPin = AgentCrypto.computeCertSha256Pin(leaf.encoded)
    }

    override fun getAcceptedIssuers(): Array<X509Certificate> = emptyArray()
}

object OkHttpTransportFactory {
    fun buildPinnedTls13Client(
        expectedCertSha256Pin: ByteArray,
        requireStrictExtensions: Boolean = true,
        pingIntervalSeconds: Long = 20L,
        connectTimeoutSeconds: Long = 10L,
        eventListener: EventListener? = null
    ): OkHttpClient {
        val tm = PinnedSelfSignedTrustManager(expectedCertSha256Pin, requireStrictExtensions)
        val sslContext = SSLContext.getInstance("TLSv1.3").apply {
            init(null, arrayOf(tm), SecureRandom())
        }
        val tls13Spec = ConnectionSpec.Builder(ConnectionSpec.MODERN_TLS)
            .tlsVersions(TlsVersion.TLS_1_3)
            .build()
        val builder = OkHttpClient.Builder()
            .connectionSpecs(listOf(tls13Spec))
            .sslSocketFactory(sslContext.socketFactory, tm)
            .hostnameVerifier(PinnedHostnameVerifier(expectedCertSha256Pin))
            .pingInterval(pingIntervalSeconds, TimeUnit.SECONDS)
            .connectTimeout(connectTimeoutSeconds, TimeUnit.SECONDS)
        if (eventListener != null) {
            builder.eventListener(eventListener)
        }
        return builder.build()
    }

    fun computeReconnectBackoffMs(attempt: Int, baseMs: Long = 1000L, maxMs: Long = 30_000L): Long {
        val clamped = attempt.coerceIn(1, 10)
        val exp = baseMs shl (clamped - 1)
        return exp.coerceAtMost(maxMs)
    }
}
