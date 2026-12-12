package org.zethropol.agent.pairing

import org.zethropol.agent.core.AgentClock
import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.core.DeviceId
import java.net.URI
import java.net.URLDecoder
import java.nio.charset.StandardCharsets
import java.util.Base64

data class EndpointAddress(val host: String, val port: Int)

data class QrInvitation(
    val protocolVersion: Int,
    val sessionId: ByteArray,
    val qrSecret: ByteArray,
    val expiresAtEpoch: Long,
    val serverDeviceId: DeviceId,
    val endpoints: List<EndpointAddress>,
    val serverCertSha256Pin: ByteArray,
    val invitationNonce: ByteArray,
    val supportedCapabilities: Long
) {
    fun wipeSecret() {
        qrSecret.fill(0)
    }
}

/**
 * Strict parser for zethropol-pair://v1?... URIs (Stage 1.3.1).
 * Rejects duplicate keys, unknown keys, base64url padding '=', invalid ports, and expired invitations.
 */
object QrInvitationParser {
    private val ALLOWED_KEYS = setOf("sid", "sec", "exp", "did", "ep", "fp", "n", "cap")
    const val MAX_TTL_SECONDS = 300L
    const val DEFAULT_TTL_SECONDS = 120L

    fun parse(uriString: String, clock: AgentClock): AgentResult<QrInvitation> {
        if (uriString.isBlank()) {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_FORMAT, "Empty QR URI."))
        }
        val uri = try {
            URI(uriString)
        } catch (_: Exception) {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_FORMAT, "Malformed QR URI."))
        }
        if (uri.scheme != "zethropol-pair" || uri.host != "v1") {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_FORMAT, "Unsupported scheme or protocol version."))
        }
        val rawQuery = uri.rawQuery
            ?: return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_FORMAT, "Missing query parameters."))

        val params = LinkedHashMap<String, String>()
        for (pair in rawQuery.split('&')) {
            val eq = pair.indexOf('=')
            if (eq <= 0) {
                return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_FORMAT, "Invalid query parameter."))
            }
            val k = pair.substring(0, eq)
            val v = try {
                URLDecoder.decode(pair.substring(eq + 1), StandardCharsets.UTF_8)
            } catch (_: Exception) {
                return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_FORMAT, "Malformed percent-encoding for $k"))
            }
            if (k !in ALLOWED_KEYS) {
                return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_FORMAT, "Unknown parameter: $k"))
            }
            if (params.containsKey(k)) {
                return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_FORMAT, "Duplicate parameter: $k"))
            }
            params[k] = v
        }

        val sid = decodeBase64UrlNoPad(params["sid"] ?: return missing("sid"), 16) ?: return invalid("sid")
        val sec = decodeBase64UrlNoPad(params["sec"] ?: return missing("sec"), 32) ?: return invalid("sec")
        val fp = decodeBase64UrlNoPad(params["fp"] ?: run { sec.fill(0); return missing("fp") }, 32)
            ?: run { sec.fill(0); return invalid("fp") }
        val nonce = decodeBase64UrlNoPad(params["n"] ?: run { sec.fill(0); return missing("n") }, 16)
            ?: run { sec.fill(0); return invalid("n") }
        val exp = (params["exp"] ?: run { sec.fill(0); return missing("exp") }).toLongOrNull()
            ?: run { sec.fill(0); return invalid("exp") }
        val now = clock.nowEpochSeconds()
        if (exp <= now) {
            sec.fill(0)
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Invitation expired."))
        }
        if (exp - now > MAX_TTL_SECONDS) {
            sec.fill(0)
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Invitation TTL out of bounds (possible clock skew)."))
        }
        val didRes = DeviceId.parse(params["did"] ?: run { sec.fill(0); return missing("did") })
        val did = didRes.getOrNull() ?: run {
            sec.fill(0)
            return AgentResult.Failure(didRes.errorOrNull()!!)
        }
        val endpoints = parseEndpoints(params["ep"] ?: run { sec.fill(0); return missing("ep") })
        if (endpoints.isEmpty() || endpoints.size > 3) {
            sec.fill(0)
            return invalid("ep")
        }
        val cap = if (params.containsKey("cap")) {
            params["cap"]!!.toLongOrNull(16) ?: run {
                sec.fill(0)
                return invalid("cap")
            }
        } else {
            0L
        }

        return AgentResult.Success(
            QrInvitation(
                protocolVersion = 1,
                sessionId = sid,
                qrSecret = sec,
                expiresAtEpoch = exp,
                serverDeviceId = did,
                endpoints = endpoints,
                serverCertSha256Pin = fp,
                invitationNonce = nonce,
                supportedCapabilities = cap
            )
        )
    }

    private fun decodeBase64UrlNoPad(value: String, expectedBytes: Int): ByteArray? {
        if (value.contains('=')) return null
        return try {
            val decoded = Base64.getUrlDecoder().decode(value)
            if (decoded.size == expectedBytes) decoded else null
        } catch (_: Exception) {
            null
        }
    }

    private fun parseEndpoints(raw: String): List<EndpointAddress> {
        val out = ArrayList<EndpointAddress>()
        for (item in raw.split(',')) {
            val trimmed = item.trim()
            if (trimmed.isEmpty()) return emptyList()
            val (host, portStr) = if (trimmed.startsWith('[')) {
                val close = trimmed.indexOf("]:")
                if (close <= 1) return emptyList()
                trimmed.substring(1, close) to trimmed.substring(close + 2)
            } else {
                val colon = trimmed.lastIndexOf(':')
                if (colon <= 0) return emptyList()
                trimmed.substring(0, colon) to trimmed.substring(colon + 1)
            }
            val port = portStr.toIntOrNull() ?: return emptyList()
            if (port !in 1..65535 || host.isBlank()) return emptyList()
            out.add(EndpointAddress(host, port))
        }
        return out
    }

    private fun missing(k: String) = AgentResult.Failure(AgentError(AgentErrorCode.INVALID_FORMAT, "Missing $k"))
    private fun invalid(k: String) = AgentResult.Failure(AgentError(AgentErrorCode.INVALID_FORMAT, "Invalid $k"))
}
