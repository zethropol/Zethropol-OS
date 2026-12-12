package org.zethropol.agent.app.notifications

import com.google.protobuf.ByteString
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import org.zethropol.agent.core.AgentCapabilities
import org.zethropol.agent.persistence.PairedDesktopRepository
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.proto.events.v1.AndroidNotificationEvent
import org.zethropol.agent.proto.events.v1.NotificationEnvelope
import org.zethropol.agent.proto.events.v1.NotificationEventType
import org.zethropol.agent.proto.events.v1.NotificationVisibilityLevel
import org.zethropol.agent.proto.pairing.v1.PairingEnvelope
import org.zethropol.agent.session.DeviceSessionManager
import java.security.MessageDigest
import java.util.Locale
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicLong

/**
 * Pure data representation of an Android status-bar notification, decoupled from
 * Android framework classes so privacy filtering and forwarding can be unit-tested.
 */
data class RawAndroidNotification(
    val notificationKey: String,
    val packageName: String,
    val appName: String,
    val title: String,
    val text: String,
    val visibility: Int, // Notification.VISIBILITY_PUBLIC=1, PRIVATE=0, SECRET=-1
    val category: String = "",
    val isOngoing: Boolean = false,
    val isClearable: Boolean = true,
    val postedAtEpochMs: Long = 0L
) {
    companion object {
        const val VISIBILITY_SECRET = -1
        const val VISIBILITY_PRIVATE = 0
        const val VISIBILITY_PUBLIC = 1
    }
}

data class SanitizedNotificationPayload(
    val notificationKey: String,
    val packageName: String,
    val appName: String,
    val title: String,
    val textPreview: String,
    val visibility: NotificationVisibilityLevel,
    val isOngoing: Boolean,
    val isClearable: Boolean,
    val postedAtEpochMs: Long
)

data class NotificationForwardingState(
    val systemListenerEnabled: Boolean = false,
    val localPreferenceEnabled: Boolean = false,
    val remotePermissionDenied: Boolean = false,
    val statusMessage: String = "Bildirim aktarımı kapalı.",
    val forwardedCount: Long = 0L
)

object NotificationForwardingStateHolder {
    private val _state = MutableStateFlow(NotificationForwardingState())
    val state: StateFlow<NotificationForwardingState> = _state.asStateFlow()

    fun update(newState: NotificationForwardingState) {
        _state.value = newState
    }
}

/**
 * Mandatory security and privacy filter for Android -> Linux notifications.
 *
 * Security invariants:
 * - Fail-closed: any unexpected exception drops the notification.
 * - NEVER logs title, text, or sensitive content.
 * - SECRET notifications: dropped completely (never transmitted).
 * - OTP / 2FA / banking / payment / security-code notifications: dropped completely.
 * - PRIVATE notifications: title and text_preview stripped (masked); only safe metadata sent.
 * - Own agent package notifications: ignored to avoid loops.
 * - Strict field length limits & control/bidi character stripping.
 */
object NotificationPrivacyFilter {
    const val MAX_KEY_LEN = 128
    const val MAX_PACKAGE_LEN = 128
    const val MAX_APP_NAME_LEN = 64
    const val MAX_TITLE_LEN = 128
    const val MAX_TEXT_LEN = 256

    private val SELF_PACKAGES = setOf(
        "org.zethropol.agent",
        "org.zethropol.agent.app"
    )

    private val SENSITIVE_PACKAGE_TOKENS = listOf(
        "authenticator", "authy", "duo.mobile", "totp", "otp",
        "bank", "garanti", "isbank", "akbank", "yapikredi", "ziraat",
        "vakifbank", "halkbank", "qnbfinans", "denizbank", "enpara",
        "papara", "tosla", "paypal", "wallet", "bitwarden", "1password",
        "keepass", "lastpass", "dashlane", "proton.pass"
    )

    private val OTP_KEYWORDS = listOf(
        "otp", "2fa", "two-factor", "two factor", "iki adımlı", "iki adimli",
        "doğrulama kodu", "dogrulama kodu", "onay kodu", "güvenlik kodu", "guvenlik kodu",
        "tek kullanımlık", "tek kullanimlik", "tek seferlik", "verification code",
        "security code", "one-time", "one time", "passcode", "login code",
        "sign-in code", "signin code", "giriş kodu", "giris kodu", "3d secure",
        "3ds", "pin code", "pin kodu", "sms kodu", "şifreniz", "sifreniz",
        "parola sıfırlama", "parola sifirlama", "password reset"
    )

    // Standalone 4..8 digit code accompanied by code/pin/şifre/kod cues
    private val DIGIT_CODE_REGEX = Regex("""\b\d{4,8}\b""")
    private val CODE_CUE_REGEX = Regex(
        """(?i)\b(code|kod|kodu|kodunuz|pin|şifre|sifre|parola|token|onay|doğrula|dogrula|verify|auth|giriş|giris|ödeme|odeme|kart|bank)\b"""
    )

    fun sanitizeText(raw: String?, maxLen: Int): String {
        if (raw.isNullOrEmpty()) return ""
        val sb = StringBuilder(minOf(raw.length, maxLen))
        for (ch in raw) {
            val code = ch.code
            // Strip ASCII control chars (0x00..0x1F, 0x7F), C1 controls (0x80..0x9F),
            // and Unicode bidi override / invisible format characters.
            if (code < 0x20 || code == 0x7F || (code in 0x80..0x9F)) {
                if (ch == '\n' || ch == '\r' || ch == '\t') {
                    sb.append(' ')
                }
                continue
            }
            if (Character.getType(ch) == Character.FORMAT.toInt()) {
                continue
            }
            sb.append(ch)
            if (sb.length >= maxLen) break
        }
        return sb.toString().replace(Regex("\\s+"), " ").trim().take(maxLen)
    }

    fun sanitizeKey(rawKey: String?): String {
        return sanitizeText(rawKey, MAX_KEY_LEN)
    }

    fun isSelfPackage(packageName: String): Boolean {
        val norm = packageName.trim().lowercase(Locale.ROOT)
        return norm in SELF_PACKAGES || norm.startsWith("org.zethropol.agent.")
    }

    fun isSensitiveOtpOrSecurityNotification(raw: RawAndroidNotification): Boolean {
        val pkgLower = raw.packageName.trim().lowercase(Locale.ROOT)
        if (SENSITIVE_PACKAGE_TOKENS.any { pkgLower.contains(it) }) {
            return true
        }
        val combined = "${raw.title} ${raw.text}".lowercase(Locale.ROOT)
        if (OTP_KEYWORDS.any { combined.contains(it) }) {
            return true
        }
        if (DIGIT_CODE_REGEX.containsMatchIn(combined) && CODE_CUE_REGEX.containsMatchIn(combined)) {
            return true
        }
        return false
    }

    /**
     * Filters and sanitizes a notification for transmission.
     * Returns null if the notification MUST NOT be transmitted (SECRET, OTP/2FA, self, invalid, or filter error).
     */
    fun filterForTransmission(raw: RawAndroidNotification): SanitizedNotificationPayload? {
        return try {
            val key = sanitizeKey(raw.notificationKey)
            val pkg = sanitizeText(raw.packageName, MAX_PACKAGE_LEN)
            if (key.isEmpty() || pkg.isEmpty() || isSelfPackage(pkg)) {
                return null
            }

            // SECRET notifications are NEVER transmitted.
            if (raw.visibility == RawAndroidNotification.VISIBILITY_SECRET) {
                return null
            }

            // OTP / 2FA / banking / security code notifications are NEVER transmitted.
            if (isSensitiveOtpOrSecurityNotification(raw)) {
                return null
            }

            val appName = sanitizeText(raw.appName, MAX_APP_NAME_LEN).ifEmpty {
                pkg.substringAfterLast('.').take(MAX_APP_NAME_LEN)
            }
            val postedAt = if (raw.postedAtEpochMs > 0L) raw.postedAtEpochMs else System.currentTimeMillis()

            // PRIVATE notifications: mask title and text_preview completely.
            if (raw.visibility == RawAndroidNotification.VISIBILITY_PRIVATE) {
                return SanitizedNotificationPayload(
                    notificationKey = key,
                    packageName = pkg,
                    appName = appName,
                    title = "",
                    textPreview = "",
                    visibility = NotificationVisibilityLevel.NOTIFICATION_VISIBILITY_PRIVATE,
                    isOngoing = raw.isOngoing,
                    isClearable = raw.isClearable,
                    postedAtEpochMs = postedAt
                )
            }

            // PUBLIC (or unspecified treated conservatively as PRIVATE if unknown negative value)
            if (raw.visibility != RawAndroidNotification.VISIBILITY_PUBLIC) {
                return SanitizedNotificationPayload(
                    notificationKey = key,
                    packageName = pkg,
                    appName = appName,
                    title = "",
                    textPreview = "",
                    visibility = NotificationVisibilityLevel.NOTIFICATION_VISIBILITY_PRIVATE,
                    isOngoing = raw.isOngoing,
                    isClearable = raw.isClearable,
                    postedAtEpochMs = postedAt
                )
            }

            SanitizedNotificationPayload(
                notificationKey = key,
                packageName = pkg,
                appName = appName,
                title = sanitizeText(raw.title, MAX_TITLE_LEN),
                textPreview = sanitizeText(raw.text, MAX_TEXT_LEN),
                visibility = NotificationVisibilityLevel.NOTIFICATION_VISIBILITY_PUBLIC,
                isOngoing = raw.isOngoing,
                isClearable = raw.isClearable,
                postedAtEpochMs = postedAt
            )
        } catch (_: Throwable) {
            // Fail-closed: never leak content if filtering fails.
            null
        }
    }
}

/**
 * Coordinates Android -> Linux notification forwarding over PairingEnvelope field 37
 * (NotificationEnvelope).
 *
 * Security & protocol rules:
 * - Requires BOTH Android system NotificationListener access AND local Room CAP_NOTIFICATIONS_BIT.
 * - Does NOT block sending based on Linux's cached remote granted mask (Linux enforces its own
 *   receiver permission and notifies Android via CapabilityRevokedNotice).
 * - Binds every NotificationEnvelope to the active authenticated 16-byte conn_session_id and
 *   Trusted peer.
 * - Deduplicates repeated POSTED events per session and distinguishes POSTED vs UPDATED vs REMOVED.
 * - Clears all in-memory state immediately on disconnect, session change, or capability revocation.
 */
class NotificationForwardingManager(
    private val repository: PairedDesktopRepository,
    private val sessionManager: DeviceSessionManager,
    private val isSystemListenerEnabled: () -> Boolean,
    private val activeNotificationsProvider: () -> List<RawAndroidNotification> = { emptyList() },
    private val sendPairingEnvelopeBytes: (ByteArray) -> Boolean,
    private val clientMsgIdProvider: () -> Int,
    private val onStateChanged: (NotificationForwardingState) -> Unit = { NotificationForwardingStateHolder.update(it) },
    private val clockMs: () -> Long = { System.currentTimeMillis() }
) {
    private val seq = AtomicLong(0L)
    private val forwardedCount = AtomicLong(0L)
    private val sentHashesByKey = ConcurrentHashMap<String, String>()
    private val remoteDenied = AtomicBoolean(false)

    @Volatile
    private var lastConnSessionIdHex: String? = null

    fun refreshState() {
        publishState()
    }

    fun onSessionConnected() {
        remoteDenied.set(false)
        resetSessionTrackingIfNeeded()
        publishState()
        syncActiveNotifications()
    }

    fun onSessionDisconnected() {
        sentHashesByKey.clear()
        lastConnSessionIdHex = null
        remoteDenied.set(false)
        publishState()
    }

    fun onCapabilityUpdated() {
        remoteDenied.set(false)
        if (!isLocalForwardingAllowed()) {
            // Immediately drop any tracked state so no queued/stale content can be forwarded.
            sentHashesByKey.clear()
            publishState()
            return
        }
        publishState()
        syncActiveNotifications()
    }

    fun onSystemAccessChanged() {
        if (!isLocalForwardingAllowed()) {
            sentHashesByKey.clear()
            publishState()
            return
        }
        publishState()
        syncActiveNotifications()
    }

    fun onRemotePermissionDenied() {
        remoteDenied.set(true)
        sentHashesByKey.clear()
        publishState()
    }

    fun onRemotePermissionGranted() {
        if (remoteDenied.compareAndSet(true, false)) {
            publishState()
        }
    }

    fun syncActiveNotifications(): Int {
        if (!isLocalForwardingAllowed()) {
            sentHashesByKey.clear()
            publishState()
            return 0
        }
        resetSessionTrackingIfNeeded()
        val activeList = runCatching { activeNotificationsProvider() }.getOrElse { emptyList() }
        var sent = 0
        for (raw in activeList) {
            if (onNotificationPosted(raw)) {
                sent++
            }
        }
        return sent
    }

    fun onNotificationPosted(raw: RawAndroidNotification): Boolean {
        if (!isLocalForwardingAllowed()) {
            return false
        }
        val active = sessionManager.activeSession() ?: return false
        val record = repository.findByDeviceId(active.serverDeviceId) ?: return false
        if (record.trustState != TrustState.TRUSTED) {
            return false
        }

        resetSessionTrackingIfNeeded()

        val sanitized = NotificationPrivacyFilter.filterForTransmission(raw) ?: return false
        val fingerprint = computePayloadFingerprint(sanitized)
        val previous = sentHashesByKey[sanitized.notificationKey]
        if (previous == fingerprint) {
            // Identical notification already sent in this session -> deduplicate.
            return false
        }

        val eventType = if (previous == null) {
            NotificationEventType.NOTIFICATION_EVENT_POSTED
        } else {
            NotificationEventType.NOTIFICATION_EVENT_UPDATED
        }

        val protoEvent = AndroidNotificationEvent.newBuilder()
            .setNotificationKey(sanitized.notificationKey)
            .setEventType(eventType)
            .setPackageName(sanitized.packageName)
            .setAppName(sanitized.appName)
            .setTitle(sanitized.title)
            .setTextPreview(sanitized.textPreview)
            .setVisibility(sanitized.visibility)
            .setIsOngoing(sanitized.isOngoing)
            .setIsClearable(sanitized.isClearable)
            .setPostedAtEpochMs(sanitized.postedAtEpochMs)
            .build()

        val sentOk = sendNotificationEvent(active.connSessionId, protoEvent)
        if (sentOk) {
            sentHashesByKey[sanitized.notificationKey] = fingerprint
            forwardedCount.incrementAndGet()
            publishState()
        }
        return sentOk
    }

    fun onNotificationRemoved(rawNotificationKey: String, packageName: String = ""): Boolean {
        val key = NotificationPrivacyFilter.sanitizeKey(rawNotificationKey)
        if (key.isEmpty()) return false
        if (packageName.isNotEmpty() && NotificationPrivacyFilter.isSelfPackage(packageName)) {
            return false
        }

        val hadSent = sentHashesByKey.remove(key) != null
        if (!isLocalForwardingAllowed()) {
            return false
        }
        val active = sessionManager.activeSession() ?: return false
        val record = repository.findByDeviceId(active.serverDeviceId) ?: return false
        if (record.trustState != TrustState.TRUSTED) {
            return false
        }

        // Only send REMOVED if we know it could exist on Linux or key was tracked.
        // Even if not tracked (e.g., after reconnect), sending a minimal REMOVED with key-only is safe
        // and ensures Linux cleans up any stale notification matching the key.
        if (!hadSent && lastConnSessionIdHex == null) {
            return false
        }

        val pkgSanitized = NotificationPrivacyFilter.sanitizeText(packageName, NotificationPrivacyFilter.MAX_PACKAGE_LEN)
        val protoEvent = AndroidNotificationEvent.newBuilder()
            .setNotificationKey(key)
            .setEventType(NotificationEventType.NOTIFICATION_EVENT_REMOVED)
            .setPackageName(pkgSanitized)
            .setAppName("")
            .setTitle("")
            .setTextPreview("")
            .setVisibility(NotificationVisibilityLevel.NOTIFICATION_VISIBILITY_UNSPECIFIED)
            .setIsOngoing(false)
            .setIsClearable(true)
            .setPostedAtEpochMs(clockMs())
            .build()

        return sendNotificationEvent(active.connSessionId, protoEvent)
    }

    fun shutdown() {
        sentHashesByKey.clear()
        lastConnSessionIdHex = null
    }

    private fun isLocalForwardingAllowed(): Boolean {
        if (!isSystemListenerEnabled()) return false
        val active = sessionManager.activeSession()
        val record = if (active != null) {
            repository.findByDeviceId(active.serverDeviceId)
        } else {
            repository.findAll().firstOrNull { it.trustState == TrustState.TRUSTED }
        } ?: return false
        if (record.trustState != TrustState.TRUSTED) return false
        return (record.capabilityPolicy.androidToDesktopMask and AgentCapabilities.CAP_NOTIFICATIONS_BIT) != 0L
    }

    private fun isLocalPreferenceEnabled(): Boolean {
        val active = sessionManager.activeSession()
        val record = if (active != null) {
            repository.findByDeviceId(active.serverDeviceId)
        } else {
            repository.findAll().firstOrNull { it.trustState == TrustState.TRUSTED }
        } ?: return false
        if (record.trustState != TrustState.TRUSTED) return false
        return (record.capabilityPolicy.androidToDesktopMask and AgentCapabilities.CAP_NOTIFICATIONS_BIT) != 0L
    }

    private fun resetSessionTrackingIfNeeded() {
        val active = sessionManager.activeSession()
        val currentHex = active?.connSessionId?.joinToString("") { "%02x".format(it) }
        if (currentHex != lastConnSessionIdHex) {
            sentHashesByKey.clear()
            lastConnSessionIdHex = currentHex
            seq.set(0L)
        }
    }

    private fun sendNotificationEvent(connSessionId: ByteArray, event: AndroidNotificationEvent): Boolean {
        if (connSessionId.size != 16) return false
        val nextSeq = seq.incrementAndGet()
        val notifEnv = NotificationEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connSessionId))
            .setSeq(nextSeq)
            .setTimestampEpochMs(clockMs())
            .setEvent(event)
            .build()

        val pairingEnv = PairingEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setClientMsgId(clientMsgIdProvider())
            .setNotificationEnvelope(notifEnv)
            .build()

        return sendPairingEnvelopeBytes(pairingEnv.toByteArray())
    }

    private fun computePayloadFingerprint(p: SanitizedNotificationPayload): String {
        val md = MessageDigest.getInstance("SHA-256")
        md.update(p.notificationKey.toByteArray(Charsets.UTF_8))
        md.update(0)
        md.update(p.packageName.toByteArray(Charsets.UTF_8))
        md.update(0)
        md.update(p.appName.toByteArray(Charsets.UTF_8))
        md.update(0)
        md.update(p.title.toByteArray(Charsets.UTF_8))
        md.update(0)
        md.update(p.textPreview.toByteArray(Charsets.UTF_8))
        md.update(0)
        md.update(p.visibility.number.toByte())
        return md.digest().joinToString("") { "%02x".format(it) }
    }

    private fun publishState() {
        val sysEnabled = runCatching { isSystemListenerEnabled() }.getOrDefault(false)
        val prefEnabled = runCatching { isLocalPreferenceEnabled() }.getOrDefault(false)
        val denied = remoteDenied.get()
        val msg = when {
            !sysEnabled && !prefEnabled ->
                "Bildirim aktarımı kapalı. Önce Android bildirim erişimini ve Agent bildirim iznini açın."
            !sysEnabled ->
                "Android sistem bildirim erişimi kapalı. Sistem ayarlarından Zethropol Agent için izin verin."
            !prefEnabled ->
                "Agent bildirim aktarım tercihi kapalı."
            denied ->
                "Bilgisayarda (Device Center) bildirim alma izni kapalı olduğu için bildirim aktarımı reddedildi."
            sessionManager.activeSession() == null ->
                "Bildirim aktarımı hazır; bilgisayar bağlantısı bekleniyor."
            else ->
                "Bildirim aktarımı aktif (hassas/SECRET/OTP bildirimler filtrelenir)."
        }
        onStateChanged(
            NotificationForwardingState(
                systemListenerEnabled = sysEnabled,
                localPreferenceEnabled = prefEnabled,
                remotePermissionDenied = denied,
                statusMessage = msg,
                forwardedCount = forwardedCount.get()
            )
        )
    }
}
