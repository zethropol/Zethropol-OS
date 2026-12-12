package org.zethropol.agent.authorization

import org.junit.jupiter.api.Assertions.assertEquals
import org.junit.jupiter.api.Assertions.assertFalse
import org.junit.jupiter.api.Assertions.assertTrue
import org.junit.jupiter.api.Test
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.CapabilityPolicy
import org.zethropol.agent.persistence.PairedDesktopRecord
import org.zethropol.agent.persistence.TrustState

class AuthorizationManagerTest {
    private val srvId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
    private val cliId = DeviceId.requireValid("22222222-2222-4222-8222-222222222222")
    private val capFile = 1L shl 0
    private val capNotif = 1L shl 1

    @Test
    fun `AuthReady, capability revocation, stale session, and independent receiver gate`() {
        val mgr = AuthorizationManager()
        val sid1 = ByteArray(16) { 0x11 }
        mgr.onNewSession(sid1)

        val trustedRec = PairedDesktopRecord(
            serverDeviceId = srvId,
            serverPubKeySpkiDer = ByteArray(91),
            serverCertSha256Pin = ByteArray(32),
            trustState = TrustState.TRUSTED,
            permissionsActive = true,
            capabilityPolicy = CapabilityPolicy(desktopToAndroidMask = capFile, androidToDesktopMask = capNotif)
        )

        val req = AuthReadyRequestModel(Direction.DESKTOP_TO_ANDROID, sid1, 1L, srvId, cliId, capFile or capNotif)
        val digest = mgr.registerOutgoingRequest(req).getOrNull()!!

        // Conflicting payload for same request_id rejected
        assertTrue(mgr.registerOutgoingRequest(req.copy(requestedCapabilities = capFile)).isFailure)

        // Receiver grants only subset allowed by local policy
        val ack = mgr.handleIncomingRequest(req, trustedRec).getOrNull()!!
        assertTrue(ack.ready)
        assertEquals(capFile, ack.grantedCapabilities)
        assertTrue(mgr.applyIncomingAck(ack).isSuccess)
        assertTrue(mgr.canSendOperation(Direction.DESKTOP_TO_ANDROID, capFile))
        assertFalse(mgr.canSendOperation(Direction.DESKTOP_TO_ANDROID, capNotif))

        // ready=false with non-zero granted rejected
        assertTrue(mgr.applyIncomingAck(ack.copy(ready = false, grantedCapabilities = capFile)).isFailure)

        // Revocation immediately disables capability; old ACK cannot re-enable without new request_id
        assertTrue(mgr.applyCapabilityRevoked(CapabilityRevokedModel(Direction.DESKTOP_TO_ANDROID, sid1, cliId, 1L, capFile)).isSuccess)
        assertFalse(mgr.canSendOperation(Direction.DESKTOP_TO_ANDROID, capFile))
        assertTrue(mgr.applyCapabilityRevoked(CapabilityRevokedModel(Direction.DESKTOP_TO_ANDROID, sid1, cliId, 1L, capFile)).isFailure) // replay seq

        // Independent receiver gate blocks if permissionsActive == false
        assertTrue(mgr.canExecuteIncomingOperation(Direction.DESKTOP_TO_ANDROID, sid1, capFile, trustedRec))
        assertFalse(mgr.canExecuteIncomingOperation(Direction.DESKTOP_TO_ANDROID, sid1, capFile, trustedRec.copy(permissionsActive = false)))

        // New session invalidates prior AuthReady state
        val sid2 = ByteArray(16) { 0x22 }
        mgr.onNewSession(sid2)
        assertFalse(mgr.canSendOperation(Direction.DESKTOP_TO_ANDROID, capFile))
        assertTrue(mgr.applyIncomingAck(ack).isFailure) // stale sid1
    }
}
