package org.zethropol.agent.app

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.qr.CameraPermissionState
import org.zethropol.agent.app.qr.QrPairingUiPhase
import org.zethropol.agent.app.qr.QrScanCoordinator
import org.zethropol.agent.core.AgentClock
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.pairing.PairingStage
import org.zethropol.agent.pairing.PairingStateMachine
import org.zethropol.agent.persistence.InMemoryPairedDesktopRepository
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.protocol.CanonicalEncoding
import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.security.AgentCrypto
import org.zethropol.agent.security.IdentityKeyStore
import java.security.KeyPair
import java.security.KeyPairGenerator
import java.security.Signature
import java.security.spec.ECGenParameterSpec
import java.util.Base64

class QrPairingCoordinatorTest {

    private class FixedClock(private var now: Long) : AgentClock {
        override fun nowEpochSeconds(): Long = now
        override fun nowMillis(): Long = now * 1000L
    }

    private class TestIdentityKeyStore : IdentityKeyStore {
        private val keys = HashMap<String, KeyPair>()
        override fun ensureKeyPair(alias: String): AgentResult<ByteArray> {
            val kp = keys.getOrPut(alias) {
                KeyPairGenerator.getInstance("EC").apply {
                    initialize(ECGenParameterSpec("secp256r1"))
                }.generateKeyPair()
            }
            return AgentResult.Success(kp.public.encoded)
        }
        override fun getPublicKeySpkiDer(alias: String): AgentResult<ByteArray> {
            val kp = keys[alias] ?: return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Missing key"))
            return AgentResult.Success(kp.public.encoded)
        }
        override fun signSha256Ecdsa(alias: String, rawMessage: ByteArray): AgentResult<ByteArray> {
            val kp = keys[alias] ?: return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Missing key"))
            val sig = Signature.getInstance("SHA256withECDSA").apply {
                initSign(kp.private)
                update(rawMessage)
            }.sign()
            return AgentResult.Success(sig)
        }
        override fun deleteKeyPair(alias: String): AgentResult<Unit> {
            keys.remove(alias)
            return AgentResult.Success(Unit)
        }
    }

    private fun b64u(bytes: ByteArray): String =
        Base64.getUrlEncoder().withoutPadding().encodeToString(bytes)

    private fun buildValidQrUri(
        nowEpoch: Long = 1_750_000_000L,
        ttlSeconds: Long = 120L,
        sidByte: Byte = 0x11,
        serverDeviceId: String = "11111111-1111-4111-8111-111111111111"
    ): String {
        val sid = ByteArray(16) { sidByte }
        val sec = ByteArray(32) { 0x22 }
        val fp = ByteArray(32) { 0x33 }
        val nonce = ByteArray(16) { 0x44 }
        val exp = nowEpoch + ttlSeconds
        return "zethropol-pair://v1?sid=${b64u(sid)}&sec=${b64u(sec)}&exp=$exp&did=$serverDeviceId&ep=192.168.1.50:48921&fp=${b64u(fp)}&n=${b64u(nonce)}&cap=f"
    }

    @Test
    fun validQrIsAcceptedAndTransitionsToConnecting() {
        val clock = FixedClock(1_750_000_000L)
        val coordinator = QrScanCoordinator(clock)
        val uri = buildValidQrUri(nowEpoch = 1_750_000_000L, ttlSeconds = 120L)

        val res = coordinator.onQrPayloadScanned(uri)
        assertTrue(res.isSuccess)
        assertEquals(QrPairingUiPhase.CONNECTING, coordinator.state.phase)
        assertEquals("192.168.1.50:48921", coordinator.state.endpointSummary)
        assertEquals("11111111-1111-4111-8111-111111111111", coordinator.state.serverDeviceId)
    }

    @Test
    fun invalidQrIsRejected() {
        val clock = FixedClock(1_750_000_000L)
        val coordinator = QrScanCoordinator(clock)

        val res = coordinator.onQrPayloadScanned("https://example.com/not-zethropol")
        assertTrue(res.isFailure)
        assertEquals(QrPairingUiPhase.ERROR, coordinator.state.phase)
        assertNotNull(coordinator.state.errorMessage)
    }

    @Test
    fun expiredQrIsRejected() {
        val clock = FixedClock(1_750_000_200L)
        val coordinator = QrScanCoordinator(clock)
        val expiredUri = buildValidQrUri(nowEpoch = 1_750_000_000L, ttlSeconds = 120L)

        val res = coordinator.onQrPayloadScanned(expiredUri)
        assertTrue(res.isFailure)
        assertEquals(QrPairingUiPhase.ERROR, coordinator.state.phase)
    }

    @Test
    fun reusedQrSessionIdIsRejected() {
        val clock = FixedClock(1_750_000_000L)
        val coordinator = QrScanCoordinator(clock)
        val uri = buildValidQrUri(nowEpoch = 1_750_000_000L, ttlSeconds = 120L, sidByte = 0x55)

        assertTrue(coordinator.onQrPayloadScanned(uri).isSuccess)
        val replay = coordinator.onQrPayloadScanned(uri)
        assertTrue(replay.isFailure)
        assertEquals(QrPairingUiPhase.ERROR, coordinator.state.phase)
    }

    @Test
    fun cameraPermissionDeniedShowsExplanationAndAllowsRetry() {
        val clock = FixedClock(1_750_000_000L)
        val coordinator = QrScanCoordinator(clock)

        val denied = coordinator.onCameraPermissionResult(granted = false)
        assertEquals(QrPairingUiPhase.PERMISSION_DENIED, denied.phase)
        assertEquals(CameraPermissionState.DENIED, denied.permissionState)
        assertNotNull(denied.errorMessage)

        val granted = coordinator.onCameraPermissionResult(granted = true)
        assertEquals(QrPairingUiPhase.SCANNING, granted.phase)
        assertEquals(CameraPermissionState.GRANTED, granted.permissionState)
    }

    @Test
    fun scannedQrDrivesFullPairingStateMachineToTrusted() {
        val clock = FixedClock(1_750_000_000L)
        val coordinator = QrScanCoordinator(clock)
        val serverId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
        val clientId = DeviceId.requireValid("22222222-2222-4222-8222-222222222222")
        val uri = buildValidQrUri(nowEpoch = 1_750_000_000L, ttlSeconds = 120L, sidByte = 0x77, serverDeviceId = serverId.value)

        val inv = coordinator.onQrPayloadScanned(uri).getOrNull()!!
        val qrSecretCopy = inv.qrSecret.copyOf()

        val clientStore = TestIdentityKeyStore()
        val serverStore = TestIdentityKeyStore()
        val clientPub = clientStore.ensureKeyPair("client").getOrNull()!!
        val serverPub = serverStore.ensureKeyPair("server").getOrNull()!!
        val clientNonce = ByteArray(32) { 0x0A }
        val serverNonce = ByteArray(32) { 0x0B }
        val repo = InMemoryPairedDesktopRepository()

        val sm = PairingStateMachine(
            invitation = inv,
            clientDeviceId = clientId,
            clientPubKeySpki = clientPub,
            clientNonce = clientNonce,
            keyStore = clientStore,
            localKeyAlias = "client",
            repository = repo,
            clock = clock
        )

        assertTrue(sm.beginHello().isSuccess)
        val cliHmac = sm.onPairHelloAck(1, serverId, serverNonce, serverPub).getOrNull()!!

        val t1 = CanonicalEncoding.buildT1(
            protocolVersion = 1,
            sessionId = inv.sessionId,
            invitationNonce = inv.invitationNonce,
            serverCertSha256Pin = inv.serverCertSha256Pin,
            serverDeviceId = serverId,
            clientDeviceId = clientId,
            serverPubKeySpki = serverPub,
            clientPubKeySpki = clientPub,
            serverNonce = serverNonce,
            clientNonce = clientNonce
        )
        val h1 = AgentCrypto.sha256(t1)
        val srvHmac = AgentCrypto.computeServerQrHmac(qrSecretCopy, h1, cliHmac)
        assertTrue(sm.onPairProofAck(2, srvHmac).isSuccess)

        val h2 = AgentCrypto.sha256(CanonicalEncoding.buildT2(h1, cliHmac, srvHmac))
        val srvSig = serverStore.signSha256Ecdsa("server", CanonicalEncoding.buildServerAuthSigInput(h2)).getOrNull()!!
        val sas = AgentCrypto.deriveSasAndTag(qrSecretCopy, serverNonce, clientNonce, h2).getOrNull()!!

        val sasCode = sm.onPairAuthAckAndSas(3, srvSig, 4, sas.sasConfirmationTag).getOrNull()!!
        coordinator.onSasReady(sasCode)
        assertEquals(QrPairingUiPhase.SAS_VERIFICATION, coordinator.state.phase)
        assertEquals(6, sasCode.length)

        assertTrue(sm.submitLocalUserConfirmation(true).isSuccess)
        coordinator.onLocalSasApproved()
        assertTrue(sm.onRemoteUserConfirmation(5, serverId, clientId, h2, sas.sasConfirmationTag, true).isSuccess)

        assertTrue(sm.onPairComplete(6, h2).isSuccess)
        coordinator.onPendingTrust()
        assertEquals(TrustState.PENDING_TRUST, repo.findByDeviceId(serverId)?.trustState)

        assertTrue(sm.onPairFinalized(7, h2, trustEstablished = true).isSuccess)
        coordinator.onTrusted()
        assertEquals(PairingStage.TRUSTED, sm.stage)
        assertEquals(TrustState.TRUSTED, repo.findByDeviceId(serverId)?.trustState)
        assertEquals(QrPairingUiPhase.TRUSTED, coordinator.state.phase)
    }
}
