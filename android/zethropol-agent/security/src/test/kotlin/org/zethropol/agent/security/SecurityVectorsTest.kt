package org.zethropol.agent.security

import org.junit.jupiter.api.Assertions.assertEquals
import org.junit.jupiter.api.Assertions.assertFalse
import org.junit.jupiter.api.Assertions.assertTrue
import org.junit.jupiter.api.Test
import org.zethropol.agent.core.HexCodec
import org.zethropol.agent.protocol.CanonicalEncoding
import java.io.File

class SecurityVectorsTest {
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

    private fun sigHexForId(json: String, id: String): String {
        val m = Regex("\"id\"\\s*:\\s*\"$id\"[\\s\\S]*?\"signature_der_hex\"\\s*:\\s*\"([^\"]+)\"").find(json)
            ?: error("Missing signature_der_hex for $id")
        return m.groupValues[1]
    }

    @Test
    fun `hkdf, hmac, sas, and 6 positive + 3 negative P-256 DER signatures match JSON vectors`() {
        val json = loadVectorText()
        val qrSecret = HexCodec.decodeStrictLower(jsonString(json, "qr_secret_hex"), 32).getOrNull()!!
        val srvNonce = HexCodec.decodeStrictLower(jsonString(json, "server_nonce_hex"), 32).getOrNull()!!
        val cliNonce = HexCodec.decodeStrictLower(jsonString(json, "client_nonce_hex"), 32).getOrNull()!!
        val t1Hash = HexCodec.decodeStrictLower(jsonString(json, "t1_hash_hex"), 32).getOrNull()!!
        val t2Hash = HexCodec.decodeStrictLower(jsonString(json, "t2_hash_hex"), 32).getOrNull()!!
        val connHash = HexCodec.decodeStrictLower(jsonString(json, "conn_hash_hex"), 32).getOrNull()!!

        val cliHmac = AgentCrypto.computeClientQrHmac(qrSecret, t1Hash)
        val srvHmac = AgentCrypto.computeServerQrHmac(qrSecret, t1Hash, cliHmac)
        assertEquals(jsonString(json, "client_qr_hmac_hex"), HexCodec.encodeLower(cliHmac))
        assertEquals(jsonString(json, "server_qr_hmac_hex"), HexCodec.encodeLower(srvHmac))

        val sasRes = AgentCrypto.deriveSasAndTag(qrSecret, srvNonce, cliNonce, t2Hash).getOrNull()!!
        assertEquals(jsonString(json, "hkdf_prk_hex"), HexCodec.encodeLower(sasRes.prk))
        assertEquals(jsonString(json, "sas_confirm_key_hex"), HexCodec.encodeLower(sasRes.sasConfirmKey))
        assertEquals(jsonString(json, "sas_code"), sasRes.sasCode)
        assertEquals(jsonString(json, "sas_confirmation_tag_hex"), HexCodec.encodeLower(sasRes.sasConfirmationTag))

        val srvPk = AgentCrypto.loadP256PublicKeyFromSpki(
            HexCodec.decodeStrictLower(jsonString(json, "server_pub_key_spki_hex"), 91).getOrNull()!!
        ).getOrNull()!!
        val cliPk = AgentCrypto.loadP256PublicKeyFromSpki(
            HexCodec.decodeStrictLower(jsonString(json, "client_pub_key_spki_hex"), 91).getOrNull()!!
        ).getOrNull()!!

        val m1 = CanonicalEncoding.buildClientAuthSigInput(t2Hash)
        val m2 = CanonicalEncoding.buildServerAuthSigInput(t2Hash)
        val m3 = HexCodec.decodeStrictLower(jsonString(json, "finalize_input_hex"), 157).getOrNull()!!
        val m4 = HexCodec.decodeStrictLower(jsonString(json, "cert_rot_input_hex"), 153).getOrNull()!!
        val m5 = CanonicalEncoding.buildSessionAuthClientSigInput(connHash)
        val m6 = CanonicalEncoding.buildSessionAuthServerSigInput(connHash)

        val s1 = HexCodec.decodeStrictLower(sigHexForId(json, "s1_cli")).getOrNull()!!
        val s2 = HexCodec.decodeStrictLower(sigHexForId(json, "s2_srv")).getOrNull()!!
        val s3 = HexCodec.decodeStrictLower(sigHexForId(json, "s3_fin")).getOrNull()!!
        val s4 = HexCodec.decodeStrictLower(sigHexForId(json, "s4_rot")).getOrNull()!!
        val s5 = HexCodec.decodeStrictLower(sigHexForId(json, "s5_conn_cli")).getOrNull()!!
        val s6 = HexCodec.decodeStrictLower(sigHexForId(json, "s6_conn_srv")).getOrNull()!!

        // 6/6 positive
        assertTrue(AgentCrypto.verifyP256EcdsaDer(cliPk, m1, s1))
        assertTrue(AgentCrypto.verifyP256EcdsaDer(srvPk, m2, s2))
        assertTrue(AgentCrypto.verifyP256EcdsaDer(cliPk, m3, s3))
        assertTrue(AgentCrypto.verifyP256EcdsaDer(srvPk, m4, s4))
        assertTrue(AgentCrypto.verifyP256EcdsaDer(cliPk, m5, s5))
        assertTrue(AgentCrypto.verifyP256EcdsaDer(srvPk, m6, s6))

        // 3/3 negative + trailing byte rejection
        val badSig = s1.copyOf().also { it[it.lastIndex] = (it[it.lastIndex].toInt() xor 0x01).toByte() }
        assertFalse(AgentCrypto.verifyP256EcdsaDer(cliPk, m1, badSig))
        assertFalse(AgentCrypto.verifyP256EcdsaDer(srvPk, m1, s1))
        val badMsg = m1.copyOf().also { it[it.lastIndex] = (it[it.lastIndex].toInt() xor 0x01).toByte() }
        assertFalse(AgentCrypto.verifyP256EcdsaDer(cliPk, badMsg, s1))
        assertFalse(AgentCrypto.verifyP256EcdsaDer(cliPk, m1, s1 + byteArrayOf(0x00)))
    }
}
