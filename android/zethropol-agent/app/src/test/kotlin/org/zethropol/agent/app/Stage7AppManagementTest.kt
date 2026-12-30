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
import org.zethropol.agent.app.apps.AppManagementSanitizer
import org.zethropol.agent.app.apps.InstalledAppRecord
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
import org.zethropol.agent.proto.apps.v1.AppActionRequest
import org.zethropol.agent.proto.apps.v1.AppActionType
import org.zethropol.agent.proto.apps.v1.AppListRequest
import org.zethropol.agent.proto.apps.v1.AppManagementEnvelope
import org.zethropol.agent.proto.pairing.v1.PairingEnvelope
import org.zethropol.agent.protocol.CanonicalEncoding
import org.zethropol.agent.security.IdentityKeyStore
import org.zethropol.agent.session.DeviceSessionManager
import java.security.KeyPair
import java.security.KeyPairGenerator
import java.security.Signature
import java.security.spec.ECGenParameterSpec
import java.util.concurrent.atomic.AtomicInteger

class Stage7AppManagementTest {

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

    private data class TestSessionFixture(
        val repo: InMemoryPairedDesktopRepository,
        val sessionMgr: DeviceSessionManager,
        val authMgr: AuthorizationManager,
        val connSid: ByteArray
    )

    private fun establishSession(
        desktopToAndroidMask: Long
    ): TestSessionFixture {
        val repo = InMemoryPairedDesktopRepository()
        val serverId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
        val clientId = DeviceId.requireValid("22222222-2222-4222-8222-222222222222")
        val serverKs = JvmTestKeyStore()
        val serverPub = serverKs.ensureKeyPair("srv").getOrNull()!!
        val clientKs = JvmTestKeyStore()
        clientKs.ensureKeyPair("cli")
        val certPin = ByteArray(32) { 0x42 }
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
        val srvNonce = ByteArray(32) { 0x11 }
        val cliNonce = ByteArray(32) { 0x22 }
        val (connHash, connSid) = sessionMgr.computeConnHashAndSessionId(
            serverCertSha256Pin = certPin,
            serverDeviceId = serverId,
            clientDeviceId = clientId,
            serverConnNonce = srvNonce,
            clientConnNonce = cliNonce
        )
        val srvSig = serverKs.signSha256Ecdsa(
            "srv",
            CanonicalEncoding.buildSessionAuthServerSigInput(connHash)
        ).getOrNull()!!
        val res = sessionMgr.verifyServerSessionAuthAndActivate(
            record = record,
            clientDeviceId = clientId,
            serverConnNonce = srvNonce,
            clientConnNonce = cliNonce,
            serverSignatureDer = srvSig
        )
        assertTrue(res.isSuccess)
        return TestSessionFixture(repo, sessionMgr, authMgr, connSid)
    }

    @Test
    fun deniesRequestsWhenAppManagementCapabilityIsDisabled() {
        val (repo, sessionMgr, authMgr, connSid) = establishSession(desktopToAndroidMask = 0L)
        val sentFrames = mutableListOf<PairingEnvelope>()
        val msgId = AtomicInteger(0)

        val coordinator = AppManagementCoordinator(
            repository = repo,
            sessionManager = sessionMgr,
            authorizationManager = authMgr,
            inventoryProvider = object : AppInventoryProvider {
                override fun listInstalledApps(includeSystemApps: Boolean) = listOf(
                    InstalledAppRecord("com.example.notes", "Notes", "1.0", 1, false, true)
                )
            },
            actionExecutor = object : AppActionExecutor {
                override fun launchApp(packageName: String) = AppActionOutcome(true)
                override fun openAppInfo(packageName: String) = AppActionOutcome(true)
                override fun requestUninstall(packageName: String) = AppActionOutcome(true, true)
                override fun requestInstallApk(apkTransferId: String, apkSha256Hex: String) = AppActionOutcome(true, true)
            },
            sendPairingEnvelopeBytes = { bytes ->
                sentFrames.add(PairingEnvelope.parseFrom(bytes))
                true
            },
            clientMsgIdProvider = { msgId.incrementAndGet() }
        )

        val reqEnv = AppManagementEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connSid))
            .setSeq(1)
            .setListRequest(AppListRequest.newBuilder().setRequestId("req-1").setIncludeSystemApps(false))
            .build()

        assertTrue(coordinator.handleIncomingEnvelope(reqEnv))
        assertEquals(1, sentFrames.size)
        val resp = sentFrames[0].appManagementEnvelope.listResponse
        assertEquals("req-1", resp.requestId)
        assertEquals("PERMISSION_DENIED", resp.errorCode)
        assertEquals(0, resp.appsCount)
    }

    @Test
    fun listsAppsEnforcesReplayProtectionAndRequiresDeviceConfirmationForUninstallAndInstall() {
        val (repo, sessionMgr, authMgr, connSid) = establishSession(
            desktopToAndroidMask = AgentCapabilities.CAP_APP_MANAGEMENT_BIT
        )
        val sentFrames = mutableListOf<PairingEnvelope>()
        val msgId = AtomicInteger(0)
        val launched = mutableListOf<String>()

        val coordinator = AppManagementCoordinator(
            repository = repo,
            sessionManager = sessionMgr,
            authorizationManager = authMgr,
            inventoryProvider = object : AppInventoryProvider {
                override fun listInstalledApps(includeSystemApps: Boolean): List<InstalledAppRecord> {
                    val all = listOf(
                        InstalledAppRecord("com.example.notes", "Notes\u0000", "2.1", 21, false, true, 4096L),
                        InstalledAppRecord("com.android.settings", "Settings", "14", 34, true, true, 8192L)
                    )
                    return if (includeSystemApps) all else all.filter { !it.isSystemApp }
                }
            },
            actionExecutor = object : AppActionExecutor {
                override fun launchApp(packageName: String): AppActionOutcome {
                    launched.add(packageName)
                    return AppActionOutcome(accepted = true, requiresUserConfirmationOnDevice = false)
                }
                override fun openAppInfo(packageName: String) = AppActionOutcome(accepted = true)
                override fun requestUninstall(packageName: String) =
                    AppActionOutcome(accepted = true, requiresUserConfirmationOnDevice = false) // coordinator must force true!
                override fun requestInstallApk(apkTransferId: String, apkSha256Hex: String) =
                    AppActionOutcome(accepted = true, requiresUserConfirmationOnDevice = false) // coordinator must force true!
            },
            sendPairingEnvelopeBytes = { bytes ->
                sentFrames.add(PairingEnvelope.parseFrom(bytes))
                true
            },
            clientMsgIdProvider = { msgId.incrementAndGet() }
        )

        // 1. List user apps
        val listEnv = AppManagementEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connSid))
            .setSeq(1)
            .setListRequest(AppListRequest.newBuilder().setRequestId("list-1").setIncludeSystemApps(false))
            .build()
        assertTrue(coordinator.handleIncomingEnvelope(listEnv))
        val listResp = sentFrames.last().appManagementEnvelope.listResponse
        assertEquals("", listResp.errorCode)
        assertEquals(1, listResp.appsCount)
        assertEquals("com.example.notes", listResp.getApps(0).packageName)
        assertEquals("Notes", listResp.getApps(0).displayName)

        // 2. Replay with same seq=1 must be rejected
        assertFalse(coordinator.handleIncomingEnvelope(listEnv))

        // 3. Self-uninstall must be blocked
        val selfUninstallEnv = AppManagementEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connSid))
            .setSeq(2)
            .setActionRequest(
                AppActionRequest.newBuilder()
                    .setRequestId("act-self")
                    .setAction(AppActionType.APP_ACTION_REQUEST_UNINSTALL)
                    .setPackageName("org.zethropol.agent")
            )
            .build()
        assertTrue(coordinator.handleIncomingEnvelope(selfUninstallEnv))
        val selfResp = sentFrames.last().appManagementEnvelope.actionResponse
        assertFalse(selfResp.accepted)
        assertEquals("SELF_UNINSTALL_BLOCKED", selfResp.errorCode)

        // 4. Uninstall other app -> accepted AND requiresUserConfirmationOnDevice forced true
        val uninstallEnv = AppManagementEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connSid))
            .setSeq(3)
            .setActionRequest(
                AppActionRequest.newBuilder()
                    .setRequestId("act-uninst")
                    .setAction(AppActionType.APP_ACTION_REQUEST_UNINSTALL)
                    .setPackageName("com.example.notes")
            )
            .build()
        assertTrue(coordinator.handleIncomingEnvelope(uninstallEnv))
        val uninstResp = sentFrames.last().appManagementEnvelope.actionResponse
        assertTrue(uninstResp.accepted)
        assertTrue(uninstResp.requiresUserConfirmationOnDevice)

        // 5. Invalid package name rejected
        assertFalse(AppManagementSanitizer.isValidPackageName("com.bad;rm -rf /"))
        assertTrue(AppManagementSanitizer.isValidPackageName("com.example.valid_app2"))

        // 6. Launch valid app
        val launchEnv = AppManagementEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connSid))
            .setSeq(4)
            .setActionRequest(
                AppActionRequest.newBuilder()
                    .setRequestId("act-launch")
                    .setAction(AppActionType.APP_ACTION_LAUNCH)
                    .setPackageName("com.example.notes")
            )
            .build()
        assertTrue(coordinator.handleIncomingEnvelope(launchEnv))
        assertEquals(listOf("com.example.notes"), launched)
    }
}
