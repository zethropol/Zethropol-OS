package org.zethropol.agent.core

import java.nio.charset.StandardCharsets

/**
 * Strictly validated lowercase ASCII UUID v4 (exact 36 bytes).
 * Rejects uppercase characters, whitespace, and non-ASCII Unicode to prevent normalization ambiguity.
 */
@JvmInline
value class DeviceId private constructor(val value: String) {
    fun toAsciiBytes(): ByteArray = value.toByteArray(StandardCharsets.US_ASCII)

    companion object {
        const val EXACT_LENGTH_BYTES: Int = 36
        private val UUID_V4_LOWER_REGEX =
            Regex("^[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$")

        fun parse(raw: String): AgentResult<DeviceId> {
            if (raw.length != EXACT_LENGTH_BYTES || !UUID_V4_LOWER_REGEX.matches(raw)) {
                return AgentResult.Failure(
                    AgentError(
                        AgentErrorCode.INVALID_FORMAT,
                        "DeviceId must be a 36-byte lowercase ASCII UUID v4."
                    )
                )
            }
            return AgentResult.Success(DeviceId(raw))
        }

        fun requireValid(raw: String): DeviceId = when (val res = parse(raw)) {
            is AgentResult.Success -> res.value
            is AgentResult.Failure -> throw IllegalArgumentException(res.error.message)
        }
    }
}
