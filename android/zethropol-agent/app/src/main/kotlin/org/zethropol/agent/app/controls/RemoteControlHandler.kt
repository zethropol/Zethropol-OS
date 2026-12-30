package org.zethropol.agent.app.controls

import android.Manifest
import android.app.NotificationManager
import android.app.admin.DevicePolicyManager
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.hardware.camera2.CameraCharacteristics
import android.hardware.camera2.CameraManager
import android.location.LocationManager
import android.media.AudioAttributes
import android.media.AudioManager
import android.media.Ringtone
import android.media.RingtoneManager
import android.os.Build
import android.os.PowerManager
import android.provider.Settings
import androidx.core.content.ContextCompat
import com.google.protobuf.ByteString
import org.zethropol.agent.authorization.AuthorizationManager
import org.zethropol.agent.authorization.Direction
import org.zethropol.agent.core.AgentCapabilities
import org.zethropol.agent.persistence.PairedDesktopRepository
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.proto.controls.v1.DeviceControlStateSnapshot
import org.zethropol.agent.proto.controls.v1.RemoteControlAction
import org.zethropol.agent.proto.controls.v1.RemoteControlEnvelope
import org.zethropol.agent.proto.controls.v1.RemoteControlRequest
import org.zethropol.agent.proto.controls.v1.RemoteControlResponse
import org.zethropol.agent.proto.controls.v1.RemoteControlStatusCode
import org.zethropol.agent.proto.controls.v1.VolumeStreamType
import org.zethropol.agent.proto.pairing.v1.PairingEnvelope
import org.zethropol.agent.session.DeviceSessionManager
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicLong

data class DeviceControlState(
    val mediaVolumePercent: Int = -1,
    val ringVolumePercent: Int = -1,
    val dndEnabled: Boolean = false,
    val dndPermissionGranted: Boolean = false,
    val flashlightSupported: Boolean = false,
    val flashlightEnabled: Boolean = false,
    val batterySaverEnabled: Boolean = false,
    val ringingActive: Boolean = false,
    val locationAvailable: Boolean = false,
    val latitude: Double = 0.0,
    val longitude: Double = 0.0,
    val locationAccuracyMeters: Float = 0f,
    val locationTimestampEpochMs: Long = 0L
) {
    fun toProto(): DeviceControlStateSnapshot =
        DeviceControlStateSnapshot.newBuilder()
            .setMediaVolumePercent(mediaVolumePercent)
            .setRingVolumePercent(ringVolumePercent)
            .setDndEnabled(dndEnabled)
            .setDndPermissionGranted(dndPermissionGranted)
            .setFlashlightSupported(flashlightSupported)
            .setFlashlightEnabled(flashlightEnabled)
            .setBatterySaverEnabled(batterySaverEnabled)
            .setRingingActive(ringingActive)
            .setLocationAvailable(locationAvailable)
            .setLatitude(if (locationAvailable) latitude else 0.0)
            .setLongitude(if (locationAvailable) longitude else 0.0)
            .setLocationAccuracyMeters(if (locationAvailable) locationAccuracyMeters else 0f)
            .setLocationTimestampEpochMs(if (locationAvailable) locationTimestampEpochMs else 0L)
            .build()
}

data class RemoteControlOutcome(
    val accepted: Boolean,
    val statusCode: RemoteControlStatusCode,
    val message: String = "",
    val requiresUserConfirmationOnDevice: Boolean = false,
    val state: DeviceControlState? = null
)

interface RemoteControlExecutor {
    fun getControlState(): RemoteControlOutcome
    fun lockScreen(): RemoteControlOutcome
    fun wakeScreen(): RemoteControlOutcome
    fun setVolume(stream: VolumeStreamType, percent: Int): RemoteControlOutcome
    fun setDnd(enabled: Boolean): RemoteControlOutcome
    fun setFlashlight(enabled: Boolean): RemoteControlOutcome
    fun openBatterySaver(): RemoteControlOutcome
    fun getLocation(): RemoteControlOutcome
    fun ringDevice(durationSeconds: Int): RemoteControlOutcome
    fun stopRing(): RemoteControlOutcome
    fun captureScreenshot(): RemoteControlOutcome
}

class AndroidRemoteControlExecutor(
    private val context: Context
) : RemoteControlExecutor {
    private val torchEnabled = AtomicBoolean(false)
    private val ringingActive = AtomicBoolean(false)
    @Volatile
    private var activeRingtone: Ringtone? = null

    private fun findTorchCameraId(): String? {
        val cm = context.getSystemService(CameraManager::class.java) ?: return null
        return runCatching {
            cm.cameraIdList.firstOrNull { id ->
                val chars = cm.getCameraCharacteristics(id)
                chars.get(CameraCharacteristics.FLASH_INFO_AVAILABLE) == true
            }
        }.getOrNull()
    }

    private fun readVolumePercent(streamType: Int): Int {
        val am = context.getSystemService(AudioManager::class.java) ?: return -1
        val max = am.getStreamMaxVolume(streamType)
        if (max <= 0) return -1
        val cur = am.getStreamVolume(streamType)
        return ((cur * 100) / max).coerceIn(0, 100)
    }

    private fun snapshotState(includeLocation: Boolean = false): DeviceControlState {
        val nm = context.getSystemService(NotificationManager::class.java)
        val pm = context.getSystemService(PowerManager::class.java)
        val dndGranted = nm?.isNotificationPolicyAccessGranted == true
        val dndOn = nm != null && nm.currentInterruptionFilter != NotificationManager.INTERRUPTION_FILTER_ALL
        val torchId = findTorchCameraId()

        var locAvailable = false
        var lat = 0.0
        var lon = 0.0
        var acc = 0f
        var locTs = 0L
        if (includeLocation && hasLocationPermission()) {
            val lm = context.getSystemService(LocationManager::class.java)
            val loc = runCatching {
                listOf(LocationManager.GPS_PROVIDER, LocationManager.NETWORK_PROVIDER)
                    .mapNotNull { provider -> runCatching { lm?.getLastKnownLocation(provider) }.getOrNull() }
                    .maxByOrNull { it.time }
            }.getOrNull()
            if (loc != null) {
                locAvailable = true
                lat = loc.latitude
                lon = loc.longitude
                acc = loc.accuracy
                locTs = loc.time
            }
        }

        return DeviceControlState(
            mediaVolumePercent = readVolumePercent(AudioManager.STREAM_MUSIC),
            ringVolumePercent = readVolumePercent(AudioManager.STREAM_RING),
            dndEnabled = dndOn,
            dndPermissionGranted = dndGranted,
            flashlightSupported = torchId != null,
            flashlightEnabled = torchEnabled.get(),
            batterySaverEnabled = pm?.isPowerSaveMode == true,
            ringingActive = ringingActive.get(),
            locationAvailable = locAvailable,
            latitude = lat,
            longitude = lon,
            locationAccuracyMeters = acc,
            locationTimestampEpochMs = locTs
        )
    }

    private fun hasLocationPermission(): Boolean {
        val fine = ContextCompat.checkSelfPermission(context, Manifest.permission.ACCESS_FINE_LOCATION) == PackageManager.PERMISSION_GRANTED
        val coarse = ContextCompat.checkSelfPermission(context, Manifest.permission.ACCESS_COARSE_LOCATION) == PackageManager.PERMISSION_GRANTED
        return fine || coarse
    }

    override fun getControlState(): RemoteControlOutcome =
        RemoteControlOutcome(
            accepted = true,
            statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK,
            state = snapshotState(includeLocation = false)
        )

    override fun lockScreen(): RemoteControlOutcome {
        val dpm = context.getSystemService(DevicePolicyManager::class.java)
        val hasAdmin = dpm != null && runCatching { dpm.activeAdmins?.any { it.packageName == context.packageName } == true }.getOrDefault(false)
        if (!hasAdmin) {
            return RemoteControlOutcome(
                accepted = false,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_SYSTEM_PERMISSION_REQUIRED,
                requiresUserConfirmationOnDevice = true,
                message = "Ekran kilitleme için Android Cihaz Yöneticisi (Device Admin) veya Erişilebilirlik izni gereklidir.",
                state = snapshotState()
            )
        }
        return runCatching {
            dpm!!.lockNow()
            RemoteControlOutcome(
                accepted = true,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK,
                message = "Ekran kilitlendi.",
                state = snapshotState()
            )
        }.getOrElse { ex ->
            RemoteControlOutcome(
                accepted = false,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_EXECUTION_FAILED,
                message = ex.message ?: "Ekran kilitlenemedi.",
                state = snapshotState()
            )
        }
    }

    override fun wakeScreen(): RemoteControlOutcome {
        val pm = context.getSystemService(PowerManager::class.java)
            ?: return RemoteControlOutcome(false, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_HARDWARE_UNSUPPORTED, "PowerManager kullanılamıyor.")
        return runCatching {
            @Suppress("DEPRECATION")
            val wl = pm.newWakeLock(
                PowerManager.SCREEN_BRIGHT_WAKE_LOCK or PowerManager.ACQUIRE_CAUSES_WAKEUP,
                "zethropol:remote_wake"
            )
            wl.acquire(3_000L)
            if (wl.isHeld) wl.release()
            RemoteControlOutcome(
                accepted = true,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK,
                message = "Cihaz ekranı uyandırıldı.",
                state = snapshotState()
            )
        }.getOrElse { ex ->
            RemoteControlOutcome(
                accepted = false,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_EXECUTION_FAILED,
                message = ex.message ?: "Ekran uyandırılamadı.",
                state = snapshotState()
            )
        }
    }

    override fun setVolume(stream: VolumeStreamType, percent: Int): RemoteControlOutcome {
        val am = context.getSystemService(AudioManager::class.java)
            ?: return RemoteControlOutcome(false, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_HARDWARE_UNSUPPORTED, "AudioManager kullanılamıyor.")
        val androidStream = when (stream) {
            VolumeStreamType.VOLUME_STREAM_MEDIA -> AudioManager.STREAM_MUSIC
            VolumeStreamType.VOLUME_STREAM_RING -> AudioManager.STREAM_RING
            VolumeStreamType.VOLUME_STREAM_ALARM -> AudioManager.STREAM_ALARM
            else -> return RemoteControlOutcome(false, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_INVALID_ARGUMENT, "Geçersiz ses kanalı.")
        }
        val clamped = percent.coerceIn(0, 100)
        return runCatching {
            val max = am.getStreamMaxVolume(androidStream)
            val target = Math.round(max * (clamped / 100.0)).toInt().coerceIn(0, max)
            am.setStreamVolume(androidStream, target, 0)
            RemoteControlOutcome(
                accepted = true,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK,
                message = "Ses seviyesi %$clamped olarak ayarlandı.",
                state = snapshotState()
            )
        }.getOrElse { ex ->
            RemoteControlOutcome(
                accepted = false,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_EXECUTION_FAILED,
                message = ex.message ?: "Ses seviyesi ayarlanamadı.",
                state = snapshotState()
            )
        }
    }

    override fun setDnd(enabled: Boolean): RemoteControlOutcome {
        val nm = context.getSystemService(NotificationManager::class.java)
            ?: return RemoteControlOutcome(false, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_HARDWARE_UNSUPPORTED, "NotificationManager kullanılamıyor.")
        if (!nm.isNotificationPolicyAccessGranted) {
            runCatching {
                context.startActivity(
                    Intent(Settings.ACTION_NOTIFICATION_POLICY_ACCESS_SETTINGS).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
                )
            }
            return RemoteControlOutcome(
                accepted = false,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_SYSTEM_PERMISSION_REQUIRED,
                requiresUserConfirmationOnDevice = true,
                message = "Rahatsız Etmeyin (DND) erişim izni gerekli; ayarlar cihazda açıldı.",
                state = snapshotState()
            )
        }
        return runCatching {
            nm.setInterruptionFilter(
                if (enabled) NotificationManager.INTERRUPTION_FILTER_PRIORITY
                else NotificationManager.INTERRUPTION_FILTER_ALL
            )
            RemoteControlOutcome(
                accepted = true,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK,
                message = if (enabled) "Rahatsız Etmeyin açıldı." else "Rahatsız Etmeyin kapatıldı.",
                state = snapshotState()
            )
        }.getOrElse { ex ->
            RemoteControlOutcome(
                accepted = false,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_EXECUTION_FAILED,
                message = ex.message ?: "Rahatsız Etmeyin durumu değiştirilemedi.",
                state = snapshotState()
            )
        }
    }

    override fun setFlashlight(enabled: Boolean): RemoteControlOutcome {
        val cm = context.getSystemService(CameraManager::class.java)
        val torchId = findTorchCameraId()
        if (cm == null || torchId == null) {
            return RemoteControlOutcome(
                accepted = false,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_HARDWARE_UNSUPPORTED,
                message = "Bu cihazda el feneri donanımı bulunmuyor.",
                state = snapshotState()
            )
        }
        return runCatching {
            cm.setTorchMode(torchId, enabled)
            torchEnabled.set(enabled)
            RemoteControlOutcome(
                accepted = true,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK,
                message = if (enabled) "El feneri açıldı." else "El feneri kapatıldı.",
                state = snapshotState()
            )
        }.getOrElse { ex ->
            RemoteControlOutcome(
                accepted = false,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_EXECUTION_FAILED,
                message = ex.message ?: "El feneri kontrol edilemedi.",
                state = snapshotState()
            )
        }
    }

    override fun openBatterySaver(): RemoteControlOutcome {
        // Android restricts silent toggling of system battery saver to system-signed apps.
        // We honestly report the current state and open system Battery Saver settings on device.
        runCatching {
            context.startActivity(
                Intent(Settings.ACTION_BATTERY_SAVER_SETTINGS).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            )
        }
        return RemoteControlOutcome(
            accepted = true,
            statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK,
            requiresUserConfirmationOnDevice = true,
            message = "Pil Tasarrufu ayarları cihazda açıldı (Android sistem sınırı gereği cihaz üzerinden onaylanır).",
            state = snapshotState()
        )
    }

    override fun getLocation(): RemoteControlOutcome {
        if (!hasLocationPermission()) {
            return RemoteControlOutcome(
                accepted = false,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_SYSTEM_PERMISSION_REQUIRED,
                requiresUserConfirmationOnDevice = true,
                message = "Konum paylaşımı için cihazda konum izni (ACCESS_COARSE_LOCATION) verilmelidir.",
                state = snapshotState(includeLocation = false)
            )
        }
        val state = snapshotState(includeLocation = true)
        if (!state.locationAvailable) {
            return RemoteControlOutcome(
                accepted = false,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_EXECUTION_FAILED,
                message = "Cihazda son bilinen konum kaydı bulunamadı.",
                state = state
            )
        }
        return RemoteControlOutcome(
            accepted = true,
            statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK,
            message = "Konum bilgisi alındı.",
            state = state
        )
    }

    override fun ringDevice(durationSeconds: Int): RemoteControlOutcome {
        return runCatching {
            stopRingInternal()
            val uri = RingtoneManager.getDefaultUri(RingtoneManager.TYPE_ALARM)
                ?: RingtoneManager.getDefaultUri(RingtoneManager.TYPE_RINGTONE)
            val ringtone = RingtoneManager.getRingtone(context, uri)
                ?: return RemoteControlOutcome(
                    false,
                    RemoteControlStatusCode.REMOTE_CONTROL_STATUS_HARDWARE_UNSUPPORTED,
                    "Zil sesi çalınamadı."
                )
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
                ringtone.audioAttributes = AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_ALARM)
                    .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                    .build()
            }
            ringtone.play()
            activeRingtone = ringtone
            ringingActive.set(true)
            RemoteControlOutcome(
                accepted = true,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK,
                message = "Cihaz bulma zili başlatıldı (${durationSeconds.coerceIn(1, 60)} sn).",
                state = snapshotState()
            )
        }.getOrElse { ex ->
            RemoteControlOutcome(
                accepted = false,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_EXECUTION_FAILED,
                message = ex.message ?: "Cihaz bulma zili başlatılamadı.",
                state = snapshotState()
            )
        }
    }

    override fun stopRing(): RemoteControlOutcome {
        stopRingInternal()
        return RemoteControlOutcome(
            accepted = true,
            statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_OK,
            message = "Cihaz bulma zili durduruldu.",
            state = snapshotState()
        )
    }

    override fun captureScreenshot(): RemoteControlOutcome {
        // Android requires explicit per-session MediaProjection user consent on device;
        // never bypasses OS screenshot restrictions.
        return RemoteControlOutcome(
            accepted = false,
            statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_SYSTEM_PERMISSION_REQUIRED,
            requiresUserConfirmationOnDevice = true,
            message = "Ekran görüntüsü yakalama için cihaz ekranında kullanıcı MediaProjection onayı gereklidir.",
            state = snapshotState()
        )
    }

    fun stopRingInternal() {
        runCatching { activeRingtone?.stop() }
        activeRingtone = null
        ringingActive.set(false)
    }
}

/**
 * Coordinates Stage 8 Remote Device Controls on the Android Agent side.
 * Enforces:
 * - protocol_version == 1
 * - active authenticated TLS 1.3 + P-256 conn_session_id match
 * - strictly monotonic incoming seq (replay protection)
 * - Trusted + permissionsActive + CAP_REMOTE_CONTROL_BIT (DESKTOP_TO_ANDROID)
 * - volume 0..100 and ring duration 1..60 validation
 */
class RemoteControlCoordinator(
    private val repository: PairedDesktopRepository,
    private val sessionManager: DeviceSessionManager,
    private val authorizationManager: AuthorizationManager,
    private val executor: RemoteControlExecutor,
    private val sendPairingEnvelopeBytes: (ByteArray) -> Boolean,
    private val clientMsgIdProvider: () -> Int,
    private val nowMsProvider: () -> Long = { System.currentTimeMillis() }
) {
    private val outboundSeq = AtomicLong(0L)
    private val lastInboundSeq = AtomicLong(0L)
    @Volatile
    private var lastSessionIdHex: String = ""

    fun resetSessionState() {
        outboundSeq.set(0L)
        lastInboundSeq.set(0L)
        lastSessionIdHex = ""
    }

    fun handleIncomingEnvelope(env: RemoteControlEnvelope): Boolean {
        val active = sessionManager.activeSession() ?: return false
        if (env.protocolVersion != 1) return false
        val incomingSid = env.connSessionId.toByteArray()
        if (incomingSid.size != 16 || !incomingSid.contentEquals(active.connSessionId)) {
            return false
        }

        val sidHex = active.connSessionId.joinToString("") { "%02x".format(it) }
        if (sidHex != lastSessionIdHex) {
            lastSessionIdHex = sidHex
            lastInboundSeq.set(0L)
            outboundSeq.set(0L)
        }

        val seq = env.seq
        if (seq <= 0L || seq <= lastInboundSeq.get()) {
            return false
        }
        lastInboundSeq.set(seq)

        if (env.payloadCase != RemoteControlEnvelope.PayloadCase.REQUEST) {
            return false
        }
        val req = env.request
        val reqId = req.requestId.trim().take(64)

        val record = repository.findByDeviceId(active.serverDeviceId)
        val authorized = record != null
            && record.trustState == TrustState.TRUSTED
            && record.permissionsActive
            && authorizationManager.canExecuteIncomingOperation(
                direction = Direction.DESKTOP_TO_ANDROID,
                connSessionId = active.connSessionId,
                capabilityBit = AgentCapabilities.CAP_REMOTE_CONTROL_BIT,
                record = record
            )

        val outcome = if (!authorized) {
            RemoteControlOutcome(
                accepted = false,
                statusCode = RemoteControlStatusCode.REMOTE_CONTROL_STATUS_PERMISSION_DENIED,
                message = "Cihazda Uzaktan Cihaz Kontrolleri izni kapalı."
            )
        } else {
            dispatchAction(req)
        }

        val respBuilder = RemoteControlResponse.newBuilder()
            .setRequestId(reqId)
            .setAction(req.action)
            .setAccepted(outcome.accepted)
            .setRequiresUserConfirmationOnDevice(outcome.requiresUserConfirmationOnDevice)
            .setStatusCode(outcome.statusCode)
            .setMessage(outcome.message)
        if (outcome.state != null) {
            respBuilder.setState(outcome.state.toProto())
        }

        val outCtrlEnv = RemoteControlEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(active.connSessionId))
            .setSeq(outboundSeq.incrementAndGet())
            .setTimestampEpochMs(nowMsProvider())
            .setResponse(respBuilder.build())
            .build()

        val pairingEnv = PairingEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setSessionId(ByteString.copyFrom(active.connSessionId))
            .setClientMsgId(clientMsgIdProvider())
            .setRemoteControlEnvelope(outCtrlEnv)
            .build()

        return sendPairingEnvelopeBytes(pairingEnv.toByteArray())
    }

    private fun dispatchAction(req: RemoteControlRequest): RemoteControlOutcome {
        return when (req.action) {
            RemoteControlAction.REMOTE_CONTROL_GET_STATE -> executor.getControlState()
            RemoteControlAction.REMOTE_CONTROL_LOCK_SCREEN -> executor.lockScreen()
            RemoteControlAction.REMOTE_CONTROL_WAKE_SCREEN -> executor.wakeScreen()
            RemoteControlAction.REMOTE_CONTROL_SET_VOLUME -> {
                if (req.volumeStream == VolumeStreamType.VOLUME_STREAM_UNSPECIFIED) {
                    RemoteControlOutcome(false, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_INVALID_ARGUMENT, "Ses kanalı belirtilmedi.")
                } else {
                    executor.setVolume(req.volumeStream, req.intValue.coerceIn(0, 100))
                }
            }
            RemoteControlAction.REMOTE_CONTROL_SET_DND -> executor.setDnd(req.boolValue)
            RemoteControlAction.REMOTE_CONTROL_SET_FLASHLIGHT -> executor.setFlashlight(req.boolValue)
            RemoteControlAction.REMOTE_CONTROL_BATTERY_SAVER -> executor.openBatterySaver()
            RemoteControlAction.REMOTE_CONTROL_GET_LOCATION -> executor.getLocation()
            RemoteControlAction.REMOTE_CONTROL_RING_DEVICE -> executor.ringDevice(req.intValue.coerceIn(1, 60))
            RemoteControlAction.REMOTE_CONTROL_STOP_RING -> executor.stopRing()
            RemoteControlAction.REMOTE_CONTROL_CAPTURE_SCREENSHOT -> executor.captureScreenshot()
            else -> RemoteControlOutcome(false, RemoteControlStatusCode.REMOTE_CONTROL_STATUS_INVALID_ARGUMENT, "Desteklenmeyen uzaktan kontrol eylemi.")
        }
    }
}
