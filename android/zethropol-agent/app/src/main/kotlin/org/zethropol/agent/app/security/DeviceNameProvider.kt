package org.zethropol.agent.app.security

import android.content.Context
import android.os.Build
import android.provider.Settings

/**
 * Resolves a user-friendly Android device display name with strict fallback order:
 * 1. User-configured system device name (Settings.Global.DEVICE_NAME / Settings.Secure bluetooth_name)
 * 2. Build.MANUFACTURER + Build.MODEL (deduplicated)
 * 3. Safe fallback ("Android Agent")
 *
 * Purely informational; NEVER used as a security identity.
 */
object DeviceNameProvider {
    private const val MAX_NAME_LEN = 64
    const val DEFAULT_FALLBACK_NAME = "Android Agent"

    fun resolve(context: Context): String {
        val resolver = context.applicationContext.contentResolver
        val systemName = try {
            Settings.Global.getString(resolver, Settings.Global.DEVICE_NAME)
        } catch (_: Exception) {
            null
        } ?: try {
            Settings.Secure.getString(resolver, "bluetooth_name")
        } catch (_: Exception) {
            null
        }
        return resolveFromValues(systemName, Build.MANUFACTURER, Build.MODEL)
    }

    internal fun resolveFromValues(
        systemDeviceName: String?,
        manufacturer: String?,
        model: String?
    ): String {
        sanitize(systemDeviceName)?.let { return it }

        val cleanMfg = sanitize(manufacturer)
        val cleanModel = sanitize(model)
        if (cleanMfg != null && cleanModel != null) {
            val combined = if (cleanModel.startsWith(cleanMfg, ignoreCase = true)) {
                cleanModel
            } else {
                val capMfg = cleanMfg.replaceFirstChar { it.uppercaseChar() }
                "$capMfg $cleanModel"
            }
            sanitize(combined)?.let { return it }
        }
        if (cleanModel != null) return cleanModel
        if (cleanMfg != null) return cleanMfg
        return DEFAULT_FALLBACK_NAME
    }

    internal fun sanitize(raw: String?): String? {
        if (raw == null) return null
        val cleaned = raw
            .replace(Regex("[\\p{Cntrl}]"), " ")
            .replace(Regex("\\s+"), " ")
            .trim()
        if (cleaned.isEmpty()) return null
        return if (cleaned.length > MAX_NAME_LEN) cleaned.substring(0, MAX_NAME_LEN).trim() else cleaned
    }
}
