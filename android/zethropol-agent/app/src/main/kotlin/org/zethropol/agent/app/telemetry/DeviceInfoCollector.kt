package org.zethropol.agent.app.telemetry

import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.net.ConnectivityManager
import android.net.NetworkCapabilities
import android.os.BatteryManager
import android.os.Build
import android.os.Environment
import android.os.StatFs
import com.google.protobuf.ByteString
import org.zethropol.agent.core.AgentCapabilities
import org.zethropol.agent.persistence.PairedDesktopRepository
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.proto.events.v1.DeviceInfoEnvelope
import org.zethropol.agent.proto.events.v1.DeviceInfoSnapshot
import org.zethropol.agent.proto.pairing.v1.PairingEnvelope
import org.zethropol.agent.protocol.TransferProtocolValidator
import org.zethropol.agent.session.DeviceSessionManager
import java.util.concurrent.Executors
import java.util.concurrent.ScheduledExecutorService
import java.util.concurrent.ScheduledFuture
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicInteger
import java.util.concurrent.atomic.AtomicLong

data class RawDeviceInfo(
    val manufacturer: String? = null,
    val model: String? = null,
    val androidVersion: String? = null,
    val androidApiLevel: Int = 0,
    val batteryPercent: Int = -1,
    val batteryChargingKnown: Boolean = false,
    val batteryCharging: Boolean = false,
    val storageTotalBytes: Long = 0L,
    val storageAvailableBytes: Long = 0L,
    val networkType: String = "unknown"
)

interface DeviceInfoProvider {
    fun collect(): RawDeviceInfo
}

object DeviceInfoSanitizer {
    private const val MAX_TEXT_LEN = 64
    private val ALLOWED_NETWORK_TYPES = setOf("wifi", "cellular", "ethernet", "unknown")

    fun sanitizeText(raw: String?, maxLen: Int = MAX_TEXT_LEN): String {
        if (raw == null) return ""
        val cleaned = raw
            .replace(Regex("[\\p{Cntrl}]"), " ")
            .replace(Regex("\\s+"), " ")
            .trim()
        return if (cleaned.length > maxLen) cleaned.substring(0, maxLen).trim() else cleaned
    }

    fun normalizeNetworkType(raw: String?): String {
        val candidate = raw?.trim()?.lowercase() ?: "unknown"
        return if (candidate in ALLOWED_NETWORK_TYPES) candidate else "unknown"
    }

    fun toProtoSnapshot(raw: RawDeviceInfo): DeviceInfoSnapshot {
        val battery = if (raw.batteryPercent in 0..100) raw.batteryPercent else -1
        val totalStorage = raw.storageTotalBytes.coerceAtLeast(0L)
        val availStorage = raw.storageAvailableBytes.coerceIn(0L, totalStorage)
        val apiLevel = raw.androidApiLevel.coerceAtLeast(0)
        return DeviceInfoSnapshot.newBuilder()
            .setManufacturer(sanitizeText(raw.manufacturer, MAX_TEXT_LEN))
            .setModel(sanitizeText(raw.model, MAX_TEXT_LEN))
            .setAndroidVersion(sanitizeText(raw.androidVersion, 32))
            .setAndroidApiLevel(apiLevel)
            .setBatteryPercent(battery)
            .setBatteryChargingKnown(raw.batteryChargingKnown)
            .setBatteryCharging(if (raw.batteryChargingKnown) raw.batteryCharging else false)
            .setStorageTotalBytes(totalStorage)
            .setStorageAvailableBytes(availStorage)
            .setNetworkType(normalizeNetworkType(raw.networkType))
            .build()
    }
}

/**
 * Collects non-sensitive Android device information strictly from standard Android APIs.
 * Never collects SSID, BSSID, IP, MAC, GPS location, or carrier name.
 */
class AndroidDeviceInfoProvider(private val context: Context) : DeviceInfoProvider {
    override fun collect(): RawDeviceInfo {
        val appCtx = context.applicationContext
        val (batteryPercent, chargingKnown, charging) = readBattery(appCtx)
        val (totalStorage, availStorage) = readStorage()
        val networkType = readNetworkType(appCtx)
        return RawDeviceInfo(
            manufacturer = Build.MANUFACTURER,
            model = Build.MODEL,
            androidVersion = Build.VERSION.RELEASE,
            androidApiLevel = Build.VERSION.SDK_INT,
            batteryPercent = batteryPercent,
            batteryChargingKnown = chargingKnown,
            batteryCharging = charging,
            storageTotalBytes = totalStorage,
            storageAvailableBytes = availStorage,
            networkType = networkType
        )
    }

    private fun readBattery(ctx: Context): Triple<Int, Boolean, Boolean> {
        return try {
            val intent: Intent? = ctx.registerReceiver(null, IntentFilter(Intent.ACTION_BATTERY_CHANGED))
            if (intent == null) {
                Triple(-1, false, false)
            } else {
                val level = intent.getIntExtra(BatteryManager.EXTRA_LEVEL, -1)
                val scale = intent.getIntExtra(BatteryManager.EXTRA_SCALE, -1)
                val pct = if (level >= 0 && scale > 0) ((level * 100) / scale).coerceIn(0, 100) else -1
                val status = intent.getIntExtra(BatteryManager.EXTRA_STATUS, -1)
                val known = status != -1 && status != BatteryManager.BATTERY_STATUS_UNKNOWN
                val isCharging = status == BatteryManager.BATTERY_STATUS_CHARGING ||
                    status == BatteryManager.BATTERY_STATUS_FULL
                Triple(pct, known, if (known) isCharging else false)
            }
        } catch (_: Exception) {
            Triple(-1, false, false)
        }
    }

    private fun readStorage(): Pair<Long, Long> {
        return try {
            val stat = StatFs(Environment.getDataDirectory().absolutePath)
            stat.totalBytes.coerceAtLeast(0L) to stat.availableBytes.coerceAtLeast(0L)
        } catch (_: Exception) {
            0L to 0L
        }
    }

    private fun readNetworkType(ctx: Context): String {
        return try {
            val cm = ctx.getSystemService(ConnectivityManager::class.java) ?: return "unknown"
            val caps = cm.getNetworkCapabilities(cm.activeNetwork) ?: return "unknown"
            when {
                caps.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) -> "wifi"
                caps.hasTransport(NetworkCapabilities.TRANSPORT_CELLULAR) -> "cellular"
                caps.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET) -> "ethernet"
                else -> "unknown"
            }
        } catch (_: Exception) {
            "unknown"
        }
    }
}

/**
 * Manages event-driven and periodic (5 min) DeviceInfoEnvelope (field 36) publishing
 * with deduplication, monotonic sequencing, and Trusted + CAP_DEVICE_INFO_BIT gating.
 */
class DeviceInfoSyncManager(
    private val repository: PairedDesktopRepository,
    private val sessionManager: DeviceSessionManager,
    private val provider: DeviceInfoProvider,
    private val sendPairingEnvelopeBytes: (ByteArray) -> Boolean,
    private val clientMsgIdProvider: () -> Int = newDefaultMsgIdProvider(),
    private val clockMsProvider: () -> Long = { System.currentTimeMillis() },
    private val scheduler: ScheduledExecutorService = Executors.newSingleThreadScheduledExecutor(),
    private val periodicIntervalMs: Long = DEFAULT_PERIODIC_INTERVAL_MS,
    private val minNonForcedIntervalMs: Long = 0L
) {
    companion object {
        const val DEFAULT_PERIODIC_INTERVAL_MS: Long = 5L * 60L * 1000L // 5 minutes

        private fun newDefaultMsgIdProvider(): () -> Int {
            val c = AtomicInteger(0)
            return { c.updateAndGet { cur -> if (cur <= 0 || cur == Int.MAX_VALUE) 1 else cur + 1 } }
        }
    }

    private val lock = Any()
    private val seq = AtomicLong(0L)
    private var periodicFuture: ScheduledFuture<*>? = null
    private var lastSentSnapshot: DeviceInfoSnapshot? = null
    private var lastSentConnSessionId: ByteArray? = null
    private var lastSentAtMs: Long = 0L

    fun onSessionConnected() = synchronized(lock) {
        val active = sessionManager.activeSession() ?: return
        val sameSession = lastSentConnSessionId != null &&
            lastSentConnSessionId!!.contentEquals(active.connSessionId)
        if (!sameSession) {
            seq.set(0L)
            lastSentSnapshot = null
            lastSentConnSessionId = active.connSessionId.copyOf()
            sendSnapshotIfAllowedLocked(force = true)
        } else {
            // Repeated CONNECTED publish on the same session (e.g. AuthReady refresh): no duplicate.
            sendSnapshotIfAllowedLocked(force = false)
        }
        schedulePeriodicLocked()
    }

    fun onSessionDisconnected() = synchronized(lock) {
        cancelPeriodicLocked()
        lastSentSnapshot = null
        lastSentConnSessionId = null
        lastSentAtMs = 0L
        seq.set(0L)
    }

    fun onCapabilityUpdated() = synchronized(lock) {
        val active = sessionManager.activeSession()
        val record = active?.let { repository.findByDeviceId(it.serverDeviceId) }
        val enabled = record != null &&
            record.trustState == TrustState.TRUSTED &&
            record.permissionsActive &&
            AgentCapabilities.hasCapability(
                record.capabilityPolicy.androidToDesktopMask,
                AgentCapabilities.CAP_DEVICE_INFO_BIT
            )
        if (!enabled) {
            cancelPeriodicLocked()
            lastSentSnapshot = null
            return
        }
        sendSnapshotIfAllowedLocked(force = true)
        schedulePeriodicLocked()
    }

    fun sendSnapshotIfAllowed(force: Boolean = false): Boolean = synchronized(lock) {
        sendSnapshotIfAllowedLocked(force)
    }

    fun shutdown() = synchronized(lock) {
        cancelPeriodicLocked()
        lastSentSnapshot = null
        lastSentConnSessionId = null
        scheduler.shutdownNow()
    }

    private fun sendSnapshotIfAllowedLocked(force: Boolean): Boolean {
        val active = sessionManager.activeSession() ?: return false
        val record = repository.findByDeviceId(active.serverDeviceId) ?: return false
        if (record.trustState != TrustState.TRUSTED || !record.permissionsActive) {
            return false
        }
        if (!AgentCapabilities.hasCapability(
                record.capabilityPolicy.androidToDesktopMask,
                AgentCapabilities.CAP_DEVICE_INFO_BIT
            )
        ) {
            return false
        }

        val snap = DeviceInfoSanitizer.toProtoSnapshot(provider.collect())
        val nowMs = clockMsProvider()
        if (!force && minNonForcedIntervalMs > 0L && lastSentAtMs != 0L &&
            nowMs - lastSentAtMs < minNonForcedIntervalMs
        ) {
            return false // Battery/network callbacks fire often; throttle non-forced sends.
        }
        val sameSession = lastSentConnSessionId != null && lastSentConnSessionId!!.contentEquals(active.connSessionId)
        if (!force && sameSession && lastSentSnapshot == snap) {
            return false // Deduplicate identical snapshot on same session
        }

        val msgId = clientMsgIdProvider()
        if (msgId <= 0) return false

        val devEnv = DeviceInfoEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(active.connSessionId))
            .setSeq(seq.incrementAndGet())
            .setTimestampEpochMs(clockMsProvider())
            .setSnapshot(snap)
            .build()

        val pairingEnv = PairingEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setClientMsgId(msgId)
            .setDeviceInfoEnvelope(devEnv)
            .build()

        val wireBytes = pairingEnv.toByteArray()
        if (!TransferProtocolValidator.validateWireFrameSize(wireBytes.size)) {
            return false
        }
        val sent = sendPairingEnvelopeBytes(wireBytes)
        if (sent) {
            lastSentSnapshot = snap
            lastSentAtMs = nowMs
            lastSentConnSessionId = active.connSessionId.copyOf()
        }
        return sent
    }

    private fun schedulePeriodicLocked() {
        cancelPeriodicLocked()
        if (scheduler.isShutdown || periodicIntervalMs <= 0L) return
        periodicFuture = scheduler.scheduleAtFixedRate(
            { sendSnapshotIfAllowed(force = false) },
            periodicIntervalMs,
            periodicIntervalMs,
            TimeUnit.MILLISECONDS
        )
    }

    private fun cancelPeriodicLocked() {
        periodicFuture?.cancel(false)
        periodicFuture = null
    }
}
