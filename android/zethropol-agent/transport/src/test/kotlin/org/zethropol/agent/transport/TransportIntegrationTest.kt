package org.zethropol.agent.transport

import okhttp3.Request
import okhttp3.Response
import okhttp3.WebSocket
import okhttp3.WebSocketListener
import okhttp3.mockwebserver.MockResponse
import okhttp3.mockwebserver.MockWebServer
import okhttp3.tls.HandshakeCertificates
import okhttp3.tls.HeldCertificate
import org.junit.jupiter.api.Assertions.assertEquals
import org.junit.jupiter.api.Assertions.assertFalse
import org.junit.jupiter.api.Assertions.assertTrue
import org.junit.jupiter.api.Test
import org.zethropol.agent.authorization.AuthorizationManager
import org.zethropol.agent.core.AgentClock
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.InMemoryPairedDesktopRepository
import org.zethropol.agent.persistence.PairedDesktopRecord
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.protocol.CanonicalEncoding
import org.zethropol.agent.security.AgentCrypto
import org.zethropol.agent.security.IdentityKeyStore
import org.zethropol.agent.session.DeviceSessionManager
import java.security.KeyPairGenerator
import java.security.Signature
import java.security.spec.ECGenParameterSpec
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicBoolean

private class StaticClock(val nowSec: Long) : AgentClock {
    override fun nowEpochSeconds(): Long = nowSec
    override fun nowMillis(): Long = nowSec * 1000L
}

private class TestP256KeyStore : IdentityKeyStore {
    private val map = HashMap<String, java.security.KeyPair>()
    override fun ensureKeyPair(alias: String): AgentResult<ByteArray> {
        val kp = map.getOrPut(alias) {
            KeyPairGenerator.getInstance("EC").apply { initialize(ECGenParameterSpec("secp256r1")) }.generateKeyPair()
        }
        return AgentResult.Success(kp.public.encoded)
    }
    override fun getPublicKeySpkiDer(alias: String): AgentResult<ByteArray> = ensureKeyPair(alias)
    override fun signSha256Ecdsa(alias: String, rawMessage: ByteArray): AgentResult<ByteArray> {
        val s = Signature.getInstance("SHA256withECDSA").apply {
            initSign(map[alias]!!.private)
            update(rawMessage)
        }.sign()
        return AgentResult.Success(s)
    }
    override fun deleteKeyPair(alias: String): AgentResult<Unit> = AgentResult.Success(Unit)
}

class TransportIntegrationTest {
    @Test
    fun `MockWebServer TLS 1_3 WebSocket succeeds with matching pin and rejects mismatched pin`() {
        val cert = HeldCertificate.Builder()
            .ecdsa256()
            .commonName("zethropol-desktop")
            .addSubjectAlternativeName("127.0.0.1")
            .build()
        val serverCerts = HandshakeCertificates.Builder().heldCertificate(cert).build()
        val expectedPin = AgentCrypto.computeCertSha256Pin(cert.certificate.encoded)

        val server = MockWebServer()
        server.useHttps(serverCerts.sslSocketFactory(), false)
        server.start()
        try {
            // 1. Matching pin connects over TLS 1.3 WebSocket
            server.enqueue(MockResponse().withWebSocketUpgrade(object : WebSocketListener() {
                override fun onMessage(webSocket: WebSocket, text: String) {
                    webSocket.send("ack:$text")
                    webSocket.close(1000, "done")
                }
            }))
            val client = OkHttpTransportFactory.buildPinnedTls13Client(expectedPin, requireStrictExtensions = false)
            val latch = CountDownLatch(1)
            val received = AtomicBoolean(false)
            val ws = client.newWebSocket(
                Request.Builder().url(server.url("/ws")).build(),
                object : WebSocketListener() {
                    override fun onOpen(webSocket: WebSocket, response: Response) {
                        webSocket.send("hello")
                    }
                    override fun onMessage(webSocket: WebSocket, text: String) {
                        if (text == "ack:hello") received.set(true)
                        latch.countDown()
                        webSocket.close(1000, "done")
                    }
                }
            )
            assertTrue(latch.await(5, TimeUnit.SECONDS))
            assertTrue(received.get())
            ws.cancel()
            client.dispatcher.executorService.shutdown()

            // 2. Wrong pin is strictly rejected
            server.enqueue(MockResponse().withWebSocketUpgrade(object : WebSocketListener() {}))
            val wrongPin = expectedPin.copyOf().also { it[0] = (it[0].toInt() xor 0xFF).toByte() }
            val badClient = OkHttpTransportFactory.buildPinnedTls13Client(wrongPin, requireStrictExtensions = false)
            val failLatch = CountDownLatch(1)
            val failed = AtomicBoolean(false)
            badClient.newWebSocket(
                Request.Builder().url(server.url("/ws")).build(),
                object : WebSocketListener() {
                    override fun onFailure(webSocket: WebSocket, t: Throwable, response: Response?) {
                        failed.set(true)
                        failLatch.countDown()
                    }
                }
            )
            assertTrue(failLatch.await(5, TimeUnit.SECONDS))
            assertTrue(failed.get())
            badClient.dispatcher.executorService.shutdown()
        } finally {
            server.shutdown()
        }
    }

    @Test
    fun `CertRotationValidator and DeviceSessionManager enforce signatures and pin updates`() {
        val clock = StaticClock(1_770_000_000L)
        val repo = InMemoryPairedDesktopRepository()
        val srvKs = TestP256KeyStore()
        val cliKs = TestP256KeyStore()
        val srvSpki = srvKs.ensureKeyPair("srv").getOrNull()!!
        cliKs.ensureKeyPair("cli")
        val srvId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
        val cliId = DeviceId.requireValid("22222222-2222-4222-8222-222222222222")
        val oldPin = ByteArray(32) { 0x41 }
        val newPin = ByteArray(32) { 0x61 }

        val rec = PairedDesktopRecord(srvId, srvSpki, oldPin, lastRotationSeq = 1L, trustState = TrustState.TRUSTED, permissionsActive = true)
        repo.upsert(rec)

        val rotIn = CanonicalEncoding.buildCertRotationInput(srvId, 2L, oldPin, newPin, 1_765_000_000L, 1_796_536_000L)
        val rotSig = srvKs.signSha256Ecdsa("srv", rotIn).getOrNull()!!
        val notice = CertRotationNoticeModel(srvId, 2L, oldPin, newPin, 1_765_000_000L, 1_796_536_000L, rotSig)

        assertTrue(CertRotationValidator.validateAndApplyChain(rec, newPin, listOf(notice), repo, clock).isSuccess)
        val updated = repo.findByDeviceId(srvId)!!
        assertEquals(2L, updated.lastRotationSeq)
        assertTrue(AgentCrypto.constantTimeEquals(newPin, updated.serverCertSha256Pin))

        // Replay of seq=2 rejected
        assertTrue(CertRotationValidator.validateAndApplyChain(updated, newPin, listOf(notice), repo, clock).isFailure)

        // SessionAuth verification with rotated pin
        val authMgr = AuthorizationManager()
        val sessMgr = DeviceSessionManager(cliKs, "cli", authMgr)
        val srvNonce = ByteArray(32) { 0x10 }
        val cliNonce = ByteArray(32) { 0x20 }
        val (connHash, _) = sessMgr.computeConnHashAndSessionId(updated.serverCertSha256Pin, srvId, cliId, srvNonce, cliNonce)
        val srvSessSig = srvKs.signSha256Ecdsa("srv", CanonicalEncoding.buildSessionAuthServerSigInput(connHash)).getOrNull()!!

        val sessRes = sessMgr.verifyServerSessionAuthAndActivate(updated, cliId, srvNonce, cliNonce, srvSessSig)
        assertTrue(sessRes.isSuccess)
        assertFalse(sessMgr.verifyServerSessionAuthAndActivate(updated, cliId, srvNonce, cliNonce, srvSessSig.copyOf().also { it[it.lastIndex] = (it[it.lastIndex].toInt() xor 1).toByte() }).isSuccess)
    }
}
