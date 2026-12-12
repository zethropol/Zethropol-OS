package org.zethropol.agent.app.security

import android.content.Context
import org.zethropol.agent.core.DeviceId
import java.util.UUID

/**
 * Single thread-safe persistent source of truth for the Android Agent's client_device_id.
 * Shared by AndroidPairingController (QR pairing) and AgentForegroundService (SessionHelloAck)
 * so both always present the exact same lowercase UUIDv4.
 *
 * Never touches Android Keystore P-256 identity keys or deletes existing identity records.
 */
object ClientDeviceIdentityStore {
    private const val PREFS_NAME = "zethropol_agent_identity"
    private const val KEY_CLIENT_DEVICE_ID = "client_device_id"

    @Volatile
    private var cachedId: DeviceId? = null

    fun getOrCreate(context: Context): DeviceId {
        cachedId?.let { return it }
        return synchronized(this) {
            cachedId?.let { return@synchronized it }
            val prefs = context.applicationContext.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)
            val existing = prefs.getString(KEY_CLIENT_DEVICE_ID, null)
            val parsed = existing?.let { DeviceId.parse(it).getOrNull() }
            val resolved = parsed ?: DeviceId.parse(UUID.randomUUID().toString().lowercase()).getOrNull()!!.also {
                prefs.edit().putString(KEY_CLIENT_DEVICE_ID, it.value).apply()
            }
            cachedId = resolved
            resolved
        }
    }

    /**
     * Pure-JVM helper for unit testing concurrent/idempotent ID resolution without Android Context.
     */
    internal fun resolveIdempotent(
        readExisting: () -> String?,
        writeNew: (String) -> Unit
    ): DeviceId = synchronized(this) {
        val existing = readExisting()?.let { DeviceId.parse(it).getOrNull() }
        if (existing != null) return@synchronized existing
        val created = DeviceId.parse(UUID.randomUUID().toString().lowercase()).getOrNull()!!
        writeNew(created.value)
        created
    }
}
