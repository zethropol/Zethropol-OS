package org.zethropol.agent.pairing

import org.junit.jupiter.api.Assertions.assertEquals
import org.junit.jupiter.api.Assertions.assertFalse
import org.junit.jupiter.api.Assertions.assertTrue
import org.junit.jupiter.api.Test
import org.zethropol.agent.core.AgentClock
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.InMemoryPairedDesktopRepository
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.protocol.CanonicalEncoding
import org.zethropol.agent.security.AgentCrypto
import org.zethropol.agent.security.IdentityKeyStore
import java.security.KeyPairGenerator
import java.security.Signature
import java.security.spec.ECGenParameterSpec
import java.util.Base64

private class FixedClock(var nowSec: Long) : AgentClock {
    override fun nowEpochSeconds(): Long = nowSec
    override fun nowMillis(): Long = nowSec * 1000L
}

private class EphemeralTestKeyStore : IdentityKeyStore {
    private val pairs = HashMap<String, java.security.KeyPair>()
    override fun ensureKeyPair(alias: String): AgentResult<ByteArray> {
        val kp = pairs.getOrPut(alias) {
            KeyPairGenerator.getInstance("EC").apply { initialize(ECGenParameterSpec("secp256r1")) }.generateKeyPair()
        }
        return AgentResult.Success(kp.public.encoded)
    }
    override fun getPublicKeySpkiDer(alias: String): AgentResult<ByteArray> = ensureKeyPair(alias)
    override fun signSha256Ecdsa(alias: String, rawMessage: ByteArray): AgentResult<ByteArray> {
        val kp = pairs[alias]!!
        val sig = Signature.getInstance("SHA256withECDSA").apply {
            initSign(kp.private)
            update(rawMessage)
        }.sign()
        return AgentResult.Success(sig)
    }
    override fun deleteKeyPair(alias: String): AgentResult<Unit> {
        pairs.remove(alias)
        return AgentResult.Success(Unit)
    }
}

class PairingStateMachineTest {
    private fun b64(b: ByteArray) = Base64.getUrlEncoder().withoutPadding().encodeToString(b)

    @Test
    fun `qr parser validates IPv4, IPv6, DNS and rejects duplicates, unknown params, and expired TTL`() {
        val clock = FixedClock(1_700_000_000L)
        val sid = ByteArray(16) { 1 }
        val sec = ByteArray(32) { 2 }
        val fp = ByteArray(32) { 3 }
        val n = ByteArray(16) { 4 }
        val did = "11111111-1111-4111-8111-111111111111"
        val validUri = "zethropol-pair://v1?sid=${b64(sid)}&sec=${b64(sec)}&exp=${clock.nowSec + 120}&did=$did&ep=192.168.1.10:54321,%5Bfd7a::1%5D:54321,host.ts.net:54321&fp=${b64(fp)}&n=${b64(n)}&cap=3f"

        val parsed = QrInvitationParser.parse(validUri, clock)
        assertTrue(parsed.isSuccess)
        assertEquals(3, parsed.getOrNull()!!.endpoints.size)

        assertTrue(QrInvitationParser.parse("$validUri&unknown=1", clock).isFailure)
        assertTrue(QrInvitationParser.parse("$validUri&cap=1", clock).isFailure)
        clock.nowSec += 121
        assertTrue(QrInvitationParser.parse(validUri, clock).isFailure)
    }

    @Test
    fun `full pairing succeeds and PendingTrust blocks permissions until PairFinalized`() {
        val clock = FixedClock(1_700_000_000L)
        val repo = InMemoryPairedDesktopRepository()
        val cliKs = EphemeralTestKeyStore()
        val srvKs = EphemeralTestKeyStore()
        val cliSpki = cliKs.ensureKeyPair("cli").getOrNull()!!
        val srvSpki = srvKs.ensureKeyPair("srv").getOrNull()!!
        val srvId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
        val cliId = DeviceId.requireValid("22222222-2222-4222-8222-222222222222")
        val inv = QrInvitation(
            protocolVersion = 1,
            sessionId = ByteArray(16) { 1 },
            qrSecret = ByteArray(32) { 2 },
            expiresAtEpoch = clock.nowSec + 120,
            serverDeviceId = srvId,
            endpoints = listOf(EndpointAddress("127.0.0.1", 54321)),
            serverCertSha256Pin = ByteArray(32) { 3 },
            invitationNonce = ByteArray(16) { 4 },
            supportedCapabilities = 0x3f
        )
        val cliNonce = ByteArray(32) { 5 }
        val srvNonce = ByteArray(32) { 6 }
        val sm = PairingStateMachine(inv, cliId, cliSpki, cliNonce, cliKs, "cli", repo, clock)

        assertTrue(sm.beginHello().isSuccess)
        val cliHmac = sm.onPairHelloAck(1, srvId, srvNonce, srvSpki).getOrNull()!!
        val t1 = CanonicalEncoding.buildT1(1, inv.sessionId, inv.invitationNonce, inv.serverCertSha256Pin, srvId, cliId, srvSpki, cliSpki, srvNonce, cliNonce)
        val t1Hash = AgentCrypto.sha256(t1)
        val srvHmac = AgentCrypto.computeServerQrHmac(inv.qrSecret, t1Hash, cliHmac)
        assertTrue(sm.onPairProofAck(2, srvHmac).isSuccess)

        val t2Hash = AgentCrypto.sha256(CanonicalEncoding.buildT2(t1Hash, cliHmac, srvHmac))
        val srvSig = srvKs.signSha256Ecdsa("srv", CanonicalEncoding.buildServerAuthSigInput(t2Hash)).getOrNull()!!
        val sas = AgentCrypto.deriveSasAndTag(inv.qrSecret, srvNonce, cliNonce, t2Hash).getOrNull()!!
        val shownSas = sm.onPairAuthAckAndSas(3, srvSig, 4, sas.sasConfirmationTag).getOrNull()!!
        assertEquals(sas.sasCode, shownSas)

        assertTrue(sm.submitLocalUserConfirmation(true).isSuccess)
        assertTrue(sm.onRemoteUserConfirmation(5, srvId, cliId, t2Hash, sas.sasConfirmationTag, true).isSuccess)
        assertTrue(sm.onPairComplete(6, t2Hash).isSuccess)

        val pendingRec = repo.findByDeviceId(srvId)!!
        assertEquals(TrustState.PENDING_TRUST, pendingRec.trustState)
        assertFalse(pendingRec.permissionsActive)
        assertTrue(sm.createFinalizeSyncSignature(pendingRec).isSuccess)

        assertTrue(sm.onPairFinalized(7, t2Hash, true).isSuccess)
        val trustedRec = repo.findByDeviceId(srvId)!!
        assertEquals(TrustState.TRUSTED, trustedRec.trustState)
        assertTrue(trustedRec.permissionsActive)
        assertTrue(inv.qrSecret.all { it == 0.toByte() }) // secret wiped
    }

    @Test
    fun `SAS tag mismatch aborts pairing and wipes qr_secret`() {
        val clock = FixedClock(1_700_000_000L)
        val repo = InMemoryPairedDesktopRepository()
        val cliKs = EphemeralTestKeyStore()
        val srvKs = EphemeralTestKeyStore()
        val cliSpki = cliKs.ensureKeyPair("cli").getOrNull()!!
        val srvSpki = srvKs.ensureKeyPair("srv").getOrNull()!!
        val srvId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
        val cliId = DeviceId.requireValid("22222222-2222-4222-8222-222222222222")
        val inv = QrInvitation(1, ByteArray(16) { 1 }, ByteArray(32) { 2 }, clock.nowSec + 120, srvId, listOf(EndpointAddress("127.0.0.1", 54321)), ByteArray(32) { 3 }, ByteArray(16) { 4 }, 0x3f)
        val cliNonce = ByteArray(32) { 5 }
        val srvNonce = ByteArray(32) { 6 }
        val sm = PairingStateMachine(inv, cliId, cliSpki, cliNonce, cliKs, "cli", repo, clock)

        sm.beginHello()
        val cliHmac = sm.onPairHelloAck(1, srvId, srvNonce, srvSpki).getOrNull()!!
        val t1Hash = AgentCrypto.sha256(CanonicalEncoding.buildT1(1, inv.sessionId, inv.invitationNonce, inv.serverCertSha256Pin, srvId, cliId, srvSpki, cliSpki, srvNonce, cliNonce))
        val srvHmac = AgentCrypto.computeServerQrHmac(inv.qrSecret, t1Hash, cliHmac)
        sm.onPairProofAck(2, srvHmac)
        val t2Hash = AgentCrypto.sha256(CanonicalEncoding.buildT2(t1Hash, cliHmac, srvHmac))
        val srvSig = srvKs.signSha256Ecdsa("srv", CanonicalEncoding.buildServerAuthSigInput(t2Hash)).getOrNull()!!

        val res = sm.onPairAuthAckAndSas(3, srvSig, 4, ByteArray(32) { 0x7f })
        assertTrue(res.isFailure)
        assertEquals(PairingStage.ABORTED, sm.stage)
        assertTrue(inv.qrSecret.all { it == 0.toByte() })
    }
}
