package org.zethropol.agent.persistence

import org.zethropol.agent.core.DeviceId

/**
 * Trust lifecycle states persisted per paired desktop.
 * Private keys are NEVER stored in persistence/Room; only public SPKI DER and cert pins.
 */
enum class TrustState {
    UNTRUSTED,
    PENDING_TRUST,
    TRUSTED,
    REVOKED,
    EXPIRED
}

data class CapabilityPolicy(
    val desktopToAndroidMask: Long = 0L,
    val androidToDesktopMask: Long = 0L
)

/**
 * Platform-independent domain record matching the Android Room `paired_desktops` table contract.
 * Android Room `@Entity` / `@Dao` bindings will wrap this repository in the Android app module (Stage 2.4).
 */
data class PairedDesktopRecord(
    val serverDeviceId: DeviceId,
    val serverPubKeySpkiDer: ByteArray,
    val serverCertSha256Pin: ByteArray,
    val lastRotationSeq: Long = 0L,
    val trustState: TrustState = TrustState.UNTRUSTED,
    val permissionsActive: Boolean = false,
    val pendingSessionId: ByteArray? = null,
    val pendingT2Hash: ByteArray? = null,
    val pendingTrustExpiresAtEpoch: Long = 0L,
    val capabilityPolicy: CapabilityPolicy = CapabilityPolicy()
) {
    fun isPendingTrustExpired(nowEpochSeconds: Long): Boolean =
        trustState == TrustState.PENDING_TRUST && nowEpochSeconds > pendingTrustExpiresAtEpoch
}

interface PairedDesktopRepository {
    fun findByDeviceId(deviceId: DeviceId): PairedDesktopRecord?
    fun findAll(): List<PairedDesktopRecord>
    fun upsert(record: PairedDesktopRecord)
    fun updateCertPin(deviceId: DeviceId, newCertPin: ByteArray, newRotationSeq: Long): Boolean
    fun updateCapabilityPolicy(deviceId: DeviceId, capabilityPolicy: CapabilityPolicy): Boolean
    fun revokeTrust(deviceId: DeviceId): Boolean
    fun delete(deviceId: DeviceId): Boolean
}

class InMemoryPairedDesktopRepository : PairedDesktopRepository {
    private val store = LinkedHashMap<String, PairedDesktopRecord>()

    override fun findByDeviceId(deviceId: DeviceId): PairedDesktopRecord? = store[deviceId.value]

    override fun findAll(): List<PairedDesktopRecord> = store.values.toList()

    override fun upsert(record: PairedDesktopRecord) {
        store[record.serverDeviceId.value] = record
    }

    override fun updateCertPin(deviceId: DeviceId, newCertPin: ByteArray, newRotationSeq: Long): Boolean {
        val cur = store[deviceId.value] ?: return false
        if (newRotationSeq <= cur.lastRotationSeq || newCertPin.size != 32) return false
        store[deviceId.value] = cur.copy(
            serverCertSha256Pin = newCertPin.copyOf(),
            lastRotationSeq = newRotationSeq
        )
        return true
    }

    override fun updateCapabilityPolicy(deviceId: DeviceId, capabilityPolicy: CapabilityPolicy): Boolean {
        val cur = store[deviceId.value] ?: return false
        if (cur.trustState != TrustState.TRUSTED) return false
        store[deviceId.value] = cur.copy(capabilityPolicy = capabilityPolicy)
        return true
    }

    override fun revokeTrust(deviceId: DeviceId): Boolean {
        val cur = store[deviceId.value] ?: return false
        store[deviceId.value] = cur.copy(
            trustState = TrustState.REVOKED,
            permissionsActive = false,
            capabilityPolicy = CapabilityPolicy(0L, 0L)
        )
        return true
    }

    override fun delete(deviceId: DeviceId): Boolean = store.remove(deviceId.value) != null
}
