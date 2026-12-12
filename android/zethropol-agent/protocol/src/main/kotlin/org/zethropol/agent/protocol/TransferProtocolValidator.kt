package org.zethropol.agent.protocol

import org.zethropol.agent.proto.transfer.v1.TransferChunk
import org.zethropol.agent.proto.transfer.v1.TransferDirection
import org.zethropol.agent.proto.transfer.v1.TransferOffer

/**
 * Pure protocol-level validation and boundary constants for Stage 2.5.1 file transfer v1.
 * Mirrors Linux TransferProtocolValidator.h exactly.
 */
object TransferProtocolValidator {
    const val PROTOCOL_VERSION_V1 = 1
    const val DEFAULT_CHUNK_SIZE = 65_536          // 64 KiB
    const val MAX_CHUNK_SIZE = 65_536              // 64 KiB
    const val MAX_WIRE_FRAME_BYTES = 131_072       // 128 KiB
    const val MAX_CONCURRENT_TRANSFERS_PER_DEVICE = 1
    const val MAX_FILE_NAME_BYTES = 255
    const val DEFAULT_WINDOW_CREDITS = 4
    const val MAX_WINDOW_CREDITS = 16
    const val ACK_TIMEOUT_MS = 15_000L

    fun isSafeBaseFileName(name: String): Boolean {
        if (name.isEmpty() || name == "." || name == "..") return false
        if (name.toByteArray(Charsets.UTF_8).size > MAX_FILE_NAME_BYTES) return false
        if (name.contains("..")) return false
        for (ch in name) {
            if (ch == '/' || ch == '\\' || ch.code < 0x20 || ch.code == 0x7F) return false
        }
        return true
    }

    fun validateWireFrameSize(byteCount: Int): Boolean =
        byteCount in 1..MAX_WIRE_FRAME_BYTES

    fun validateOffer(offer: TransferOffer): Boolean {
        if (offer.transferId.size() != 16 || offer.connSessionId.size() != 16) return false
        if (offer.direction == TransferDirection.TRANSFER_DIRECTION_UNSPECIFIED) return false
        if (!isSafeBaseFileName(offer.fileName)) return false
        if (offer.chunkSize <= 0 || offer.chunkSize > MAX_CHUNK_SIZE) return false
        if (offer.expectedSha256.size() != 32) return false
        return true
    }

    fun validateResumeOffset(resumeOffset: Long, totalBytes: Long): Boolean =
        resumeOffset in 0L..totalBytes

    fun validateChunk(
        chunk: TransferChunk,
        expectedOffset: Long,
        totalBytes: Long,
        chunkSize: Int
    ): Boolean {
        if (chunk.transferId.size() != 16) return false
        val dataLen = chunk.data.size().toLong()
        if (dataLen <= 0L || dataLen > chunkSize || dataLen > MAX_CHUNK_SIZE) return false
        if (chunk.offset != expectedOffset) return false
        if (chunk.offset + dataLen > totalBytes) return false
        val isFinalChunk = (chunk.offset + dataLen == totalBytes)
        if (!isFinalChunk && dataLen != chunkSize.toLong()) return false
        return true
    }
}
