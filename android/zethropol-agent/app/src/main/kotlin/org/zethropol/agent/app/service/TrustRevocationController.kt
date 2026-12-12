package org.zethropol.agent.app.service

import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.PairedDesktopRepository

/**
 * Coordinates per-device trust revocation so Room persistence and foreground
 * session teardown stay strictly consistent without affecting other Trusted
 * desktops or the local P-256 identity key.
 */
class TrustRevocationController(
    private val repository: PairedDesktopRepository,
    private val teardownSessionForDevice: (DeviceId) -> Unit,
    private val clearEndpointForDevice: (DeviceId) -> Unit = {}
) {
    fun revokeDesktopTrust(serverDeviceIdRaw: String?): Result<DeviceId> {
        val raw = serverDeviceIdRaw?.trim().orEmpty()
        if (raw.isEmpty()) {
            return Result.failure(IllegalArgumentException("İptal edilecek bilgisayar kimliği bulunamadı."))
        }
        val deviceId = runCatching { DeviceId.requireValid(raw) }.getOrElse {
            return Result.failure(IllegalArgumentException("Geçersiz bilgisayar kimliği."))
        }
        return runCatching {
            val revoked = repository.revokeTrust(deviceId)
            if (!revoked) {
                throw IllegalStateException("Trusted cihaz kaydı bulunamadı veya güncellenemedi.")
            }
            clearEndpointForDevice(deviceId)
            teardownSessionForDevice(deviceId)
            deviceId
        }
    }
}
