package org.zethropol.agent.protocol

import com.google.protobuf.ByteString
import org.junit.jupiter.api.Assertions.assertEquals
import org.junit.jupiter.api.Assertions.assertFalse
import org.junit.jupiter.api.Assertions.assertTrue
import org.junit.jupiter.api.Test
import org.zethropol.agent.proto.transfer.v1.TransferAccept
import org.zethropol.agent.proto.transfer.v1.TransferChunk
import org.zethropol.agent.proto.transfer.v1.TransferChunkAck
import org.zethropol.agent.proto.transfer.v1.TransferComplete
import org.zethropol.agent.proto.transfer.v1.TransferControl
import org.zethropol.agent.proto.transfer.v1.TransferControlAction
import org.zethropol.agent.proto.transfer.v1.TransferDirection
import org.zethropol.agent.proto.transfer.v1.TransferEnvelope
import org.zethropol.agent.proto.transfer.v1.TransferOffer
import org.zethropol.agent.proto.transfer.v1.TransferReject
import org.zethropol.agent.proto.transfer.v1.TransferRejectReason
import org.zethropol.agent.proto.transfer.v1.TransferVerifyAck
import org.zethropol.agent.proto.transfer.v1.TransferVerifyError

class TransferProtocolTest {

    @Test
    fun `round-trip serialization and boundary validation for all transfer v1 messages`() {
        val tid = ByteString.copyFrom(ByteArray(16) { 0x11 })
        val cid = ByteString.copyFrom(ByteArray(16) { 0x22 })
        val sha = ByteString.copyFrom(ByteArray(32) { 0x33 })

        val offerEnv = TransferEnvelope.newBuilder()
            .setProtocolVersion(TransferProtocolValidator.PROTOCOL_VERSION_V1)
            .setConnSessionId(cid)
            .setTransferId(tid)
            .setMsgSeq(1L)
            .setTransferOffer(
                TransferOffer.newBuilder()
                    .setTransferId(tid)
                    .setConnSessionId(cid)
                    .setDirection(TransferDirection.TRANSFER_DIRECTION_ANDROID_TO_DESKTOP)
                    .setFileName("photo.jpg")
                    .setTotalBytes(70_000L)
                    .setMimeType("image/jpeg")
                    .setChunkSize(TransferProtocolValidator.DEFAULT_CHUNK_SIZE)
                    .setExpectedSha256(sha)
                    .setOverwriteRequested(false)
                    .build()
            )
            .build()

        val bytes = offerEnv.toByteArray()
        assertTrue(TransferProtocolValidator.validateWireFrameSize(bytes.size))
        val parsed = TransferEnvelope.parseFrom(bytes)
        assertEquals(TransferEnvelope.PayloadCase.TRANSFER_OFFER, parsed.payloadCase)
        assertTrue(TransferProtocolValidator.validateOffer(parsed.transferOffer))

        // Accept / Reject / ChunkAck / Control / Complete / VerifyAck round-trip
        val accept = TransferAccept.newBuilder().setTransferId(tid).setAccepted(true).setResumeOffset(65_536L).setInitialWindowCredits(4).build()
        assertEquals(65_536L, TransferAccept.parseFrom(accept.toByteArray()).resumeOffset)

        val reject = TransferReject.newBuilder().setTransferId(tid).setReason(TransferRejectReason.TRANSFER_REJECT_OVERWRITE_REQUIRED).setDetailCode("EXISTS").build()
        assertEquals(TransferRejectReason.TRANSFER_REJECT_OVERWRITE_REQUIRED, TransferReject.parseFrom(reject.toByteArray()).reason)

        val ack = TransferChunkAck.newBuilder().setTransferId(tid).setAckedOffset(65_536L).setWindowCredits(4).build()
        assertEquals(4, TransferChunkAck.parseFrom(ack.toByteArray()).windowCredits)

        val ctrl = TransferControl.newBuilder().setTransferId(tid).setAction(TransferControlAction.TRANSFER_CONTROL_PAUSE).build()
        assertEquals(TransferControlAction.TRANSFER_CONTROL_PAUSE, TransferControl.parseFrom(ctrl.toByteArray()).action)

        val comp = TransferComplete.newBuilder().setTransferId(tid).setFinalSha256(sha).setTotalBytesSent(70_000L).build()
        assertEquals(70_000L, TransferComplete.parseFrom(comp.toByteArray()).totalBytesSent)

        val ver = TransferVerifyAck.newBuilder().setTransferId(tid).setVerified(true).setErrorCode(TransferVerifyError.TRANSFER_VERIFY_NONE).setComputedSha256(sha).build()
        assertTrue(TransferVerifyAck.parseFrom(ver.toByteArray()).verified)
    }

    @Test
    fun `rejects path traversal, oversized frames, bad offsets, and supports smaller final chunk`() {
        val tid = ByteString.copyFrom(ByteArray(16) { 0x11 })
        assertFalse(TransferProtocolValidator.isSafeBaseFileName("../secret.txt"))
        assertFalse(TransferProtocolValidator.isSafeBaseFileName("dir/file.txt"))
        assertFalse(TransferProtocolValidator.isSafeBaseFileName("dir\\file.txt"))
        assertFalse(TransferProtocolValidator.validateWireFrameSize(0))
        assertFalse(TransferProtocolValidator.validateWireFrameSize(TransferProtocolValidator.MAX_WIRE_FRAME_BYTES + 1))

        val ch0 = TransferChunk.newBuilder()
            .setTransferId(tid)
            .setChunkIndex(0L)
            .setOffset(0L)
            .setData(ByteString.copyFrom(ByteArray(65_536)))
            .build()
        assertTrue(TransferProtocolValidator.validateChunk(ch0, 0L, 70_000L, 65_536))

        val chFinal = TransferChunk.newBuilder()
            .setTransferId(tid)
            .setChunkIndex(1L)
            .setOffset(65_536L)
            .setData(ByteString.copyFrom(ByteArray(4_464)))
            .build()
        assertTrue(TransferProtocolValidator.validateChunk(chFinal, 65_536L, 70_000L, 65_536))
        assertFalse(TransferProtocolValidator.validateChunk(chFinal, 0L, 70_000L, 65_536))
        assertTrue(TransferProtocolValidator.validateResumeOffset(65_536L, 70_000L))
        assertFalse(TransferProtocolValidator.validateResumeOffset(70_001L, 70_000L))
    }
}
