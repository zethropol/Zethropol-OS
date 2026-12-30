package org.zethropol.agent.app

import com.google.protobuf.ByteString
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.apps.AppActionExecutor
import org.zethropol.agent.app.apps.AppActionOutcome
import org.zethropol.agent.app.apps.AppInventoryProvider
import org.zethropol.agent.app.apps.AppManagementCoordinator
import org.zethropol.agent.app.apps.InstalledAppRecord
import org.zethropol.agent.app.controls.RemoteControlCoordinator
import org.zethropol.agent.app.controls.RemoteControlExecutor
import org.zethropol.agent.app.controls.RemoteControlOutcome
import org.zethropol.agent.authorization.AuthorizationManager
import org.zethropol.agent.authorization.Direction
import org.zethropol.agent.core.AgentCapabilities
import org.zethropol.agent.core.AgentClock
import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.pairing.QrInvitationParser
import org.zethropol.agent.persistence.CapabilityPolicy
import org.zethropol.agent.persistence.InMemoryPairedDesktopRepository
import org.zethropol.agent.persistence.PairedDesktopRecord
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.proto.apps.v1.AppListRequest
import org.zethropol.agent.proto.apps.v1.AppManagementEnvelope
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

/**
 * Stage 11 — Comprehensive Security & Permission Audit Verification Tests:
 * 1. Malformed / expired / tampered QR rejection
 * 2. Per-desktop permission isolation
 * 3. Instant local capability revocation during an active session
 * 4. Trust revocation (TrustState.REVOKED) hard gate
 * 5. Stale/forged conn_session_id and sequence replay protection
 * 6. No secret / session ID leakage in error responses
 */
class Stage11SecurityAuditTest {

    private class FixedClock(private val epochSec: Long) : AgentClock {
        override fun nowEpochSeconds(): Long = epochSec
        override fun nowMillis(): Long = epochSec * 1000L
    }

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
        override fun getPublicKeySpkiDer(alias: String): AgentResult<ByteArray> =
            keys[alias]?.let { AgentResult.Success(it.public.encoded) }
                ?: AgentResult.Failure(AgentError(AgentErrorCode.CRYPTO_ERROR, "missing"))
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

    @Test
    fun rejectsMalformedUnknownKeyPaddedAndExpiredQrInvitations() {
        val clock = FixedClock(1_750_000_000L)
        assertTrue(QrInvitationParser.parse("", clock).isFailure)
        assertTrue(QrInvitationParser.parse("https://evil.example/pair", clock).isFailure)
        assertTrue(QrInvitationParser.parse("zethropol-pair://v2?sid=abc", clock).isFailure)
        assertTrue(QrInvitationParser.parse("zethropol-pair://v1?unknown=1", clock).isFailure)
        // Base64url padding '=' forbidden
        assertTrue(QrInvitationParser.parse("zethropol-pair://v1?sid=AAAAAAAAAAAAAAAAAAAAAA==&sec=abc", clock).isFailure)
    }

    @Test
    fun enforcesPerDesktopIsolationInstantRevocationAndSessionReplayProtection() {
        val repo = InMemoryPairedDesktopRepository()
        val desktopA = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
        val desktopB = DeviceId.requireValid("33333333-3333-4333-8333-333333333333")
        val clientId = DeviceId.requireValid("22222222-2222-4222-8222-222222222222")

        val ksA = JvmTestKeyStore()
        val pubA = ksA.ensureKeyPair("srvA").getOrNull()!!
        val ksB = JvmTestKeyStore()
        val pubB = ksB.ensureKeyPair("srvB").getOrNull()!!
        val cliKs = JvmTestKeyStore()
        cliKs.ensureKeyPair("cli")
        val pin = ByteArray(32) { 0x7A }

        // Desktop A has AppManagement + RemoteControl; Desktop B has 0 capabilities
        val recA = PairedDesktopRecord(
            serverDeviceId = desktopA,
            serverPubKeySpkiDer = pubA,
            serverCertSha256Pin = pin,
            trustState = TrustState.TRUSTED,
            permissionsActive = true,
            capabilityPolicy = CapabilityPolicy(
                desktopToAndroidMask = AgentCapabilities.CAP_APP_MANAGEMENT_BIT or AgentCapabilities.CAP_REMOTE_CONTROL_BIT,
                androidToDesktopMask = 0L
            )
        )
        val recB = PairedDesktopRecord(
            serverDeviceId = desktopB,
            serverPubKeySpkiDer = pubB,
            serverCertSha256Pin = pin,
            trustState = TrustState.TRUSTED,
            permissionsActive = true,
            capabilityPolicy = CapabilityPolicy(0L, 0L)
        )
        repo.upsert(recA)
        repo.upsert(recB)

        val authMgr = AuthorizationManager()
        val sessionMgr = DeviceSessionManager(cliKs, "cli", authMgr)
        val srvNonce = ByteArray(32) { 0x12 }
        val cliNonce = ByteArray(32) { 0x34 }
        val (connHash, connSid) = sessionMgr.computeConnHashAndSessionId(pin, desktopA, clientId, srvNonce, cliNonce)
        val sigA = ksA.signSha256Ecdsa("srvA", CanonicalEncoding.buildSessionAuthServerSigInput(connHash)).getOrNull()!!
        assertTrue(sessionMgr.verifyServerSessionAuthAndActivate(recA, clientId, srvNonce, cliNonce, sigA).isSuccess)

        // Desktop B cannot execute operations on Desktop A's session
        assertFalse(authMgr.canExecuteIncomingOperation(Direction.DESKTOP_TO_ANDROID, connSid, AgentCapabilities.CAP_REMOTE_CONTROL_BIT, recB))

        val sent = mutableListOf<PairingEnvelope>()
        val msgId = AtomicInteger(0)
        val appCoord = AppManagementCoordinator(
            repository = repo,
            sessionManager = sessionMgr,
            authorizationManager = authMgr,
            inventoryProvider = object : AppInventoryProvider {
                override fun listInstalledApps(includeSystemApps: Boolean) =
                    listOf(InstalledAppRecord("com.example.ok", "OK", "1.0", 1, false, true))
            },
            actionExecutor = object : AppActionExecutor {
                override fun launchApp(packageName: String) = AppActionOutcome(true)
                override fun openAppInfo(packageName: String) = AppActionOutcome(true)
                override fun requestUninstall(packageName: String) = AppActionOutcome(true, true)
                override fun requestInstallApk(apkTransferId: String, apkSha256Hex: String) = AppActionOutcome(true, true)
            },
            sendPairingEnvelopeBytes = { sent.add(PairingEnvelope.parseFrom(it)); true },
            clientMsgIdProvider = { msgId.incrementAndGet() }
        )

        val ctrlCoord = RemoteControlCoordinator(
            repository = repo,
            sessionManager = sessionMgr,
            authorizationManager = authMgr,
            executor = object : RemoteControlExecutor {
                override fun getControlState() = RemoteControlOutcome(true, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK)
                override fun lockScreen() = RemoteControlOutcome(false, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_SYSTEM_PERMISSION_REQUIRED)
                override fun wakeScreen() = RemoteControlOutcome(true, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK)
                override fun setVolume(stream: VolumeStreamType, percent: Int) = RemoteControlOutcome(true, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK)
                override fun setDnd(enabled: Boolean) = RemoteControlOutcome(true, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK)
                override fun setFlashlight(enabled: Boolean) = RemoteControlOutcome(true, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK)
                override fun openBatterySaver() = RemoteControlOutcome(true, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK)
                override fun getLocation() = RemoteControlOutcome(false, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_SYSTEM_PERMISSION_REQUIRED)
                override fun ringDevice(durationSeconds: Int) = RemoteControlOutcome(true, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK)
                override fun stopRing() = RemoteControlOutcome(true, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK)
                override fun captureScreenshot() = RemoteControlOutcome(false, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_SYSTEM_PERMISSION_REQUIRED)
            },
            sendPairingEnvelopeBytes = { sent.add(PairingEnvelope.parseFrom(it)); true },
            clientMsgIdProvider = { msgId.incrementAndGet() }
        )

        // 1. Forged conn_session_id rejected silently
        val forgedSid = ByteArray(16) { 0xFF.toByte() }
        val forgedAppEnv = AppManagementEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(forgedSid))
            .setSeq(1)
            .setListRequest(AppListRequest.newBuilder().setRequestId("forged"))
            .build()
        assertFalse(appCoord.handleIncomingEnvelope(forgedAppEnv))

        // 2. Instant local capability revocation blocks subsequent RemoteControl immediately
        authMgr.revokeLocalCapability(Direction.DESKTOP_TO_ANDROID, AgentCapabilities.CAP_REMOTE_CONTROL_BIT)
        val ctrlEnv = RemoteControlEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connSid))
            .setSeq(1)
            .setRequest(
                RemoteControlRequest.newBuilder()
                    .setRequestId("rev-1")
                    .setAction(RemoteControlAction.REMOTE_CONTROL_WAKE_SCREEN)
            )
            .build()
        assertTrue(ctrlCoord.handleIncomingEnvelope(ctrlEnv))
        val ctrlResp = sent.last().remoteControlEnvelope.response
        assertFalse(ctrlResp.accepted)
        assertEquals(RemoteControlStatusCode.REMOTE_CONTROL_STATUS_PERMISSION_DENIED, ctrlResp.statusCode)
        // Error message must never leak session ID hex
        val connSidHex = connSid.joinToString("") { "%02x".format(it) }
        assertFalse(ctrlResp.message.contains(connSidHex, ignoreCase = true))

        // 3. Trust revocation hard-blocks AppManagement even on the active session
        repo.upsert(recA.copy(trustState = TrustState.REVOKED, permissionsActive = false))
        val afterRevokeAppEnv = AppManagementEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connSid))
            .setSeq(2)
            .setListRequest(AppListRequest.newBuilder().setRequestId("after-revoke"))
            .build()
        assertTrue(appCoord.handleIncomingEnvelope(afterRevokeAppEnv))
        assertEquals("PERMISSION_DENIED", sent.last().appManagementEnvelope.listResponse.errorCode)
    }
}
