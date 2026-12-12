package org.zethropol.agent.core

import java.time.Instant

interface AgentClock {
    fun nowEpochSeconds(): Long
    fun nowMillis(): Long
}

class SystemAgentClock : AgentClock {
    override fun nowEpochSeconds(): Long = Instant.now().epochSecond
    override fun nowMillis(): Long = System.currentTimeMillis()
}

object HexCodec {
    private const val HEX_CHARS = "0123456789abcdef"

    fun encodeLower(bytes: ByteArray): String {
        val out = CharArray(bytes.size * 2)
        for (i in bytes.indices) {
            val v = bytes[i].toInt() and 0xFF
            out[i * 2] = HEX_CHARS[v ushr 4]
            out[i * 2 + 1] = HEX_CHARS[v and 0x0F]
        }
        return String(out)
    }

    fun decodeStrictLower(hex: String, expectedBytes: Int? = null): AgentResult<ByteArray> {
        if (hex.length % 2 != 0) {
            return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_FORMAT, "Hex string length must be even."))
        }
        if (expectedBytes != null && hex.length / 2 != expectedBytes) {
            return AgentResult.Failure(
                AgentError(AgentErrorCode.INVALID_LENGTH, "Expected $expectedBytes bytes, got ${hex.length / 2}.")
            )
        }
        val out = ByteArray(hex.length / 2)
        for (i in out.indices) {
            val hi = nibble(hex[i * 2])
            val lo = nibble(hex[i * 2 + 1])
            if (hi < 0 || lo < 0) {
                return AgentResult.Failure(
                    AgentError(AgentErrorCode.INVALID_FORMAT, "Invalid lowercase hex character at index ${i * 2}.")
                )
            }
            out[i] = ((hi shl 4) or lo).toByte()
        }
        return AgentResult.Success(out)
    }

    private fun nibble(c: Char): Int = when (c) {
        in '0'..'9' -> c - '0'
        in 'a'..'f' -> c - 'a' + 10
        else -> -1
    }
}
