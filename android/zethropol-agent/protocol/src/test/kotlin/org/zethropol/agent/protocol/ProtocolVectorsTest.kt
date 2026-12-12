package org.zethropol.agent.protocol

import org.junit.jupiter.api.Assertions.assertEquals
import org.junit.jupiter.api.Assertions.assertTrue
import org.junit.jupiter.api.Test
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.core.HexCodec
import java.io.File
import java.security.MessageDigest

class ProtocolVectorsTest {
    private fun loadVectorText(): String {
        val candidates = listOf(
            File("../../tests/vectors/pairing_test_vectors_v1.json"),
            File("../../../tests/vectors/pairing_test_vectors_v1.json")
        )
        val file = candidates.firstOrNull { it.exists() }
            ?: error("pairing_test_vectors_v1.json not found")
        return file.readText()
    }

    private fun jsonString(json: String, key: String): String {
        val m = Regex("\"$key\"\\s*:\\s*\"([^\"]+)\"").find(json)
            ?: error("Missing JSON string key: $key")
        return m.groupValues[1]
    }

    private fun sha256Hex(bytes: ByteArray): String =
        HexCodec.encodeLower(MessageDigest.getInstance("SHA-256").digest(bytes))

    @Test
    fun `canonical encodings match Stage 1_4_14 JSON vectors`() {
        val json = loadVectorText()
        val sid = HexCodec.decodeStrictLower(jsonString(json, "session_id_hex"), 16).getOrNull()!!
        val invN = HexCodec.decodeStrictLower(jsonString(json, "invitation_nonce_hex"), 16).getOrNull()!!
        val pin = HexCodec.decodeStrictLower(jsonString(json, "server_cert_sha256_pin_hex"), 32).getOrNull()!!
        val newPin = HexCodec.decodeStrictLower(jsonString(json, "new_cert_sha256_pin_hex"), 32).getOrNull()!!
        val srvId = DeviceId.requireValid(jsonString(json, "server_device_id"))
        val cliId = DeviceId.requireValid(jsonString(json, "client_device_id"))
        val srvN = HexCodec.decodeStrictLower(jsonString(json, "server_nonce_hex"), 32).getOrNull()!!
        val cliN = HexCodec.decodeStrictLower(jsonString(json, "client_nonce_hex"), 32).getOrNull()!!
        val srvSpki = HexCodec.decodeStrictLower(jsonString(json, "server_pub_key_spki_hex"), 91).getOrNull()!!
        val cliSpki = HexCodec.decodeStrictLower(jsonString(json, "client_pub_key_spki_hex"), 91).getOrNull()!!

        val t1 = CanonicalEncoding.buildT1(1, sid, invN, pin, srvId, cliId, srvSpki, cliSpki, srvN, cliN)
        assertEquals(426, t1.size)
        assertEquals(jsonString(json, "t1_hex"), HexCodec.encodeLower(t1))
        assertEquals(jsonString(json, "t1_hash_hex"), sha256Hex(t1))

        val t1Hash = HexCodec.decodeStrictLower(jsonString(json, "t1_hash_hex"), 32).getOrNull()!!
        val cliHmac = HexCodec.decodeStrictLower(jsonString(json, "client_qr_hmac_hex"), 32).getOrNull()!!
        val srvHmac = HexCodec.decodeStrictLower(jsonString(json, "server_qr_hmac_hex"), 32).getOrNull()!!
        val t2 = CanonicalEncoding.buildT2(t1Hash, cliHmac, srvHmac)
        assertEquals(120, t2.size)
        assertEquals(jsonString(json, "t2_hex"), HexCodec.encodeLower(t2))
        assertEquals(jsonString(json, "t2_hash_hex"), sha256Hex(t2))

        val t2Hash = HexCodec.decodeStrictLower(jsonString(json, "t2_hash_hex"), 32).getOrNull()!!
        val fin = CanonicalEncoding.buildFinalizeInput(1, sid, cliId, srvId, t2Hash)
        assertEquals(157, fin.size)
        assertEquals(jsonString(json, "finalize_input_hex"), HexCodec.encodeLower(fin))

        val rot = CanonicalEncoding.buildCertRotationInput(srvId, 2L, pin, newPin, 1765000000L, 1796536000L)
        assertEquals(153, rot.size)
        assertEquals(jsonString(json, "cert_rot_input_hex"), HexCodec.encodeLower(rot))

        val conn = CanonicalEncoding.buildConnContext(1, pin, srvId, cliId, srvN, cliN)
        assertEquals(205, conn.size)
        assertEquals(jsonString(json, "conn_context_hex"), HexCodec.encodeLower(conn))
        assertEquals(jsonString(json, "conn_hash_hex"), sha256Hex(conn))

        val connSid = HexCodec.decodeStrictLower(jsonString(json, "conn_session_id_hex"), 16).getOrNull()!!
        val authReq = CanonicalEncoding.buildAuthReadyRequestBytes(connSid, 1, 1L, srvId, cliId, 63L)
        assertEquals(141, authReq.size)
        assertEquals(jsonString(json, "auth_req_hex"), HexCodec.encodeLower(authReq))
        assertEquals(jsonString(json, "auth_req_digest_hex"), sha256Hex(authReq))
    }

    @Test
    fun `sequence tracker rejects duplicates, gaps, and wrong direction`() {
        val tracker = MessageSequenceTracker()
        assertTrue(tracker.acceptClientMsgId(1, 0).isSuccess)
        assertTrue(tracker.acceptClientMsgId(1, 0).isFailure) // replay
        assertTrue(tracker.acceptClientMsgId(3, 0).isFailure) // gap
        assertTrue(tracker.acceptClientMsgId(2, 1).isFailure) // both directions set
        assertTrue(tracker.acceptClientMsgId(2, 0).isSuccess)

        assertTrue(tracker.acceptServerMsgId(0, 1).isSuccess)
        assertTrue(tracker.acceptServerMsgId(0, 1).isFailure)
        assertTrue(tracker.acceptServerMsgId(1, 2).isFailure)
    }
}
