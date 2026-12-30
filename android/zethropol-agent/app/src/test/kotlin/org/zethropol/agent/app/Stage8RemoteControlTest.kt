package org.zethropol.agent.app

import com.google.protobuf.ByteString
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.controls.DeviceControlState
import org.zethropol.agent.app.controls.RemoteControlCoordinator
import org.zethropol.agent.app.controls.RemoteControlExecutor
import org.zethropol.agent.app.controls.RemoteControlOutcome
import org.zethropol.agent.authorization.AuthorizationManager
import org.zethropol.agent.core.AgentCapabilities
import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.CapabilityPolicy
import org.zethropol.agent.persistence.InMemoryPairedDesktopRepository
import org.zethropol.agent.persistence.PairedDesktopRecord
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.proto.controls.v1.RemoteControlAction
import org.zethropol.agent.proto.controls.v1.RemoteControlEnvelope
import org.zethropol.agent.proto.controls.v1.RemoteControlRequest
import org.zethropol.agent.proto.controls.v1.RemoteControlStatusCode
import org.zethropol.agent.proto.controls.v1.VolumeStreamType
import org.zethropol.agent.proto.pairing.v1.PairingEnvelope
import org.zethropol.agent.protocol.CanonicalEncoding
import org.zethropol.agent.security.IdentityKeyStore
import org.zethropol.agent.session.DeviceSessionManager
import java.security.KeyPair
import java.security.KeyPairGenerator
import java.security.Signature
import java.security.spec.ECGenParameterSpec
import java.util.concurrent.atomic.AtomicInteger

class Stage8RemoteControlTest {

    private class JvmTestKeyStore : IdentityKeyStore {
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
            val kp = keys[alias] ?: return AgentResult.Failure(AgentError(AgentErrorCode.CRYPTO_ERROR, "missing"))
            return AgentResult.Success(kp.public.encoded)
        }
        override fun signSha256Ecdsa(alias: String, rawMessage: ByteArray): AgentResult<ByteArray> {
            val kp = keys[alias] ?: return AgentResult.Failure(AgentError(AgentErrorCode.CRYPTO_ERROR, "missing"))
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

    private data class SessionFixture(
        val repo: InMemoryPairedDesktopRepository,
        val sessionMgr: DeviceSessionManager,
        val authMgr: AuthorizationManager,
        val connSid: ByteArray
    )

    private fun establishSession(desktopToAndroidMask: Long): SessionFixture {
        val repo = InMemoryPairedDesktopRepository()
        val serverId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
        val clientId = DeviceId.requireValid("22222222-2222-4222-8222-222222222222")
        val serverKs = JvmTestKeyStore()
        val serverPub = serverKs.ensureKeyPair("srv").getOrNull()!!
        val clientKs = JvmTestKeyStore()
        clientKs.ensureKeyPair("cli")
        val certPin = ByteArray(32) { 0x55 }
        val record = PairedDesktopRecord(
            serverDeviceId = serverId,
            serverPubKeySpkiDer = serverPub,
            serverCertSha256Pin = certPin,
            trustState = TrustState.TRUSTED,
            permissionsActive = true,
            capabilityPolicy = CapabilityPolicy(
                desktopToAndroidMask = desktopToAndroidMask,
                androidToDesktopMask = 0L
            )
        )
        repo.upsert(record)
        val authMgr = AuthorizationManager()
        val sessionMgr = DeviceSessionManager(clientKs, "cli", authMgr)
        val srvNonce = ByteArray(32) { 0x33 }
        val cliNonce = ByteArray(32) { 0x44 }
        val (connHash, connSid) = sessionMgr.computeConnHashAndSessionId(
            certPin, serverId, clientId, srvNonce, cliNonce
        )
        val srvSig = serverKs.signSha256Ecdsa(
            "srv",
            CanonicalEncoding.buildSessionAuthServerSigInput(connHash)
        ).getOrNull()!!
        assertTrue(
            sessionMgr.verifyServerSessionAuthAndActivate(record, clientId, srvNonce, cliNonce, srvSig).isSuccess
        )
        return SessionFixture(repo, sessionMgr, authMgr, connSid)
    }

    private class FakeRemoteControlExecutor : RemoteControlExecutor {
        var lastVolumeStream: VolumeStreamType? = null
        var lastVolumePercent: Int = -1
        var lastRingDuration: Int = -1
        var flashlightOn = false
        var ringing = false

        override fun getControlState() = RemoteControlOutcome(
            accepted = true,
            statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK,
            state = DeviceControlState(mediaVolumePercent = 50, flashlightSupported = true, flashlightEnabled = flashlightOn, ringingActive = ringing)
        )
        override fun lockScreen() = RemoteControlOutcome(
            accepted = false,
            statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_SYSTEM_PERMISSION_REQUIRED,
            requiresUserConfirmationOnDevice = true,
            message = "Device Admin required"
        )
        override fun wakeScreen() = RemoteControlOutcome(true, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK)
        override fun setVolume(stream: VolumeStreamType, percent: Int): RemoteControlOutcome {
            lastVolumeStream = stream
            lastVolumePercent = percent
            return RemoteControlOutcome(true, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK, state = DeviceControlState(mediaVolumePercent = percent))
        }
        override fun setDnd(enabled: Boolean) = RemoteControlOutcome(
            accepted = false,
            statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_SYSTEM_PERMISSION_REQUIRED,
            requiresUserConfirmationOnDevice = true
        )
        override fun setFlashlight(enabled: Boolean): RemoteControlOutcome {
            flashlightOn = enabled
            return RemoteControlOutcome(true, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK, state = DeviceControlState(flashlightSupported = true, flashlightEnabled = enabled))
        }
        override fun openBatterySaver() = RemoteControlOutcome(
            accepted = true,
            statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK,
            requiresUserConfirmationOnDevice = true
        )
        override fun getLocation() = RemoteControlOutcome(
            accepted = false,
            statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_SYSTEM_PERMISSION_REQUIRED,
            requiresUserConfirmationOnDevice = true
        )
        override fun ringDevice(durationSeconds: Int): RemoteControlOutcome {
            lastRingDuration = durationSeconds
            ringing = true
            return RemoteControlOutcome(true, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK, state = DeviceControlState(ringingActive = true))
        }
        override fun stopRing(): RemoteControlOutcome {
            ringing = false
            return RemoteControlOutcome(true, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK, state = DeviceControlState(ringingActive = false))
        }
        override fun captureScreenshot() = RemoteControlOutcome(
            accepted = false,
            statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_SYSTEM_PERMISSION_REQUIRED,
            requiresUserConfirmationOnDevice = true
        )
    }

    @Test
    fun deniesAllControlsWhenCapabilityIsDisabled() {
        val (repo, sessionMgr, authMgr, connSid) = establishSession(desktopToAndroidMask = 0L)
        val sent = mutableListOf<PairingEnvelope>()
        val msgId = AtomicInteger(0)
        val exec = FakeRemoteControlExecutor()
        val coord = RemoteControlCoordinator(repo, sessionMgr, authMgr, exec, { sent.add(PairingEnvelope.parseFrom(it)); true }, { msgId.incrementAndGet() })

        val reqEnv = RemoteControlEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connSid))
            .setSeq(1)
            .setRequest(
                RemoteControlRequest.newBuilder()
                    .setRequestId("c1")
                    .setAction(RemoteControlAction.REMOTE_CONTROL_SET_FLASHLIGHT)
                    .setBoolValue(true)
            )
            .build()

        assertTrue(coord.handleIncomingEnvelope(reqEnv))
        assertFalse(exec.flashlightOn)
        val resp = sent.last().remoteControlEnvelope.response
        assertFalse(resp.accepted)
        assertEquals(RemoteControlStatusCode.REMOTE_CONTROL_STATUS_PERMISSION_DENIED, resp.statusCode)
    }

    @Test
    fun executesAuthorizedControlsClampsInputsAndEnforcesReplayProtection() {
        val (repo, sessionMgr, authMgr, connSid) = establishSession(
            desktopToAndroidMask = AgentCapabilities.CAP_REMOTE_CONTROL_BIT
        )
        val sent = mutableListOf<PairingEnvelope>()
        val msgId = AtomicInteger(0)
        val exec = FakeRemoteControlExecutor()
        val coord = RemoteControlCoordinator(repo, sessionMgr, authMgr, exec, { sent.add(PairingEnvelope.parseFrom(it)); true }, { msgId.incrementAndGet() })

        // 1. Volume clamped to 100 when out-of-range 180 is sent
        val volEnv = RemoteControlEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connSid))
            .setSeq(1)
            .setRequest(
                RemoteControlRequest.newBuilder()
                    .setRequestId("vol-1")
                    .setAction(RemoteControlAction.REMOTE_CONTROL_SET_VOLUME)
                    .setVolumeStream(VolumeStreamType.VOLUME_STREAM_MEDIA)
                    .setIntValue(180)
            )
            .build()
        assertTrue(coord.handleIncomingEnvelope(volEnv))
        assertEquals(100, exec.lastVolumePercent)
        assertTrue(sent.last().remoteControlEnvelope.response.accepted)

        // 2. Replay with same seq=1 must be rejected
        assertFalse(coord.handleIncomingEnvelope(volEnv))

        // 3. Ring device clamps duration to 60s, then stopRing clears ringing
        val ringEnv = RemoteControlEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connSid))
            .setSeq(2)
            .setRequest(
                RemoteControlRequest.newBuilder()
                    .setRequestId("ring-1")
                    .setAction(RemoteControlAction.REMOTE_CONTROL_RING_DEVICE)
                    .setIntValue(300)
            )
            .build()
        assertTrue(coord.handleIncomingEnvelope(ringEnv))
        assertEquals(60, exec.lastRingDuration)
        assertTrue(exec.ringing)

        val stopEnv = RemoteControlEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connSid))
            .setSeq(3)
            .setRequest(
                RemoteControlRequest.newBuilder()
                    .setRequestId("ring-stop")
                    .setAction(RemoteControlAction.REMOTE_CONTROL_STOP_RING)
            )
            .build()
        assertTrue(coord.handleIncomingEnvelope(stopEnv))
        assertFalse(exec.ringing)

        // 4. Restricted OS action (screenshot) reports SYSTEM_PERMISSION_REQUIRED honestly
        val shotEnv = RemoteControlEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connSid))
            .setSeq(4)
            .setRequest(
                RemoteControlRequest.newBuilder()
                    .setRequestId("shot-1")
                    .setAction(RemoteControlAction.REMOTE_CONTROL_CAPTURE_SCREENSHOT)
            )
            .build()
        assertTrue(coord.handleIncomingEnvelope(shotEnv))
        val shotResp = sent.last().remoteControlEnvelope.response
        assertFalse(shotResp.accepted)
        assertTrue(shotResp.requiresUserConfirmationOnDevice)
        assertEquals(RemoteControlStatusCode.REMOTE_CONTROL_STATUS_SYSTEM_PERMISSION_REQUIRED, shotResp.statusCode)
    }
}
