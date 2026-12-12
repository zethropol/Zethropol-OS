package org.zethropol.agent.app.notifications

import android.app.Notification
import android.content.ComponentName
import android.content.Context
import android.provider.Settings
import android.service.notification.NotificationListenerService
import android.service.notification.StatusBarNotification
import java.util.concurrent.atomic.AtomicReference

/**
 * Real Android NotificationListenerService for Stage 2.5.11.3.
 *
 * Security invariants:
 * - Never logs notification title, text, or sensitive content.
 * - Never extracts icons, bitmaps, media, or attachments.
 * - Extracts only metadata + text fields and hands them to NotificationForwardingManager
 *   for mandatory privacy filtering (SECRET/PRIVATE/OTP) and capability enforcement.
 */
class AgentNotificationListenerService : NotificationListenerService() {

    override fun onListenerConnected() {
        super.onListenerConnected()
        activeInstance.set(this)
        bridge.get()?.onListenerStateChanged(true)
    }

    override fun onListenerDisconnected() {
        activeInstance.compareAndSet(this, null)
        bridge.get()?.onListenerStateChanged(false)
        super.onListenerDisconnected()
    }

    override fun onDestroy() {
        activeInstance.compareAndSet(this, null)
        super.onDestroy()
    }

    override fun onNotificationPosted(sbn: StatusBarNotification?) {
        if (sbn == null) return
        val raw = runCatching { extractRaw(sbn) }.getOrNull() ?: return
        bridge.get()?.onPosted(raw)
    }

    override fun onNotificationRemoved(sbn: StatusBarNotification?) {
        if (sbn == null) return
        val key = sbn.key ?: return
        val pkg = sbn.packageName ?: ""
        bridge.get()?.onRemoved(key, pkg)
    }

    fun snapshotActiveNotifications(): List<RawAndroidNotification> {
        return runCatching {
            activeNotifications?.mapNotNull { sbn ->
                runCatching { extractRaw(sbn) }.getOrNull()
            } ?: emptyList()
        }.getOrElse { emptyList() }
    }

    private fun extractRaw(sbn: StatusBarNotification): RawAndroidNotification {
        val notif = sbn.notification
        val extras = notif?.extras
        val pkg = sbn.packageName.orEmpty()
        val appName = resolveAppLabel(pkg)

        val title = extras?.getCharSequence(Notification.EXTRA_TITLE)?.toString().orEmpty()
        val bigText = extras?.getCharSequence(Notification.EXTRA_BIG_TEXT)?.toString().orEmpty()
        val plainText = extras?.getCharSequence(Notification.EXTRA_TEXT)?.toString().orEmpty()
        val text = if (bigText.isNotBlank()) bigText else plainText

        return RawAndroidNotification(
            notificationKey = sbn.key.orEmpty(),
            packageName = pkg,
            appName = appName,
            title = title,
            text = text,
            visibility = notif?.visibility ?: RawAndroidNotification.VISIBILITY_PRIVATE,
            category = notif?.category.orEmpty(),
            isOngoing = sbn.isOngoing,
            isClearable = sbn.isClearable,
            postedAtEpochMs = sbn.postTime
        )
    }

    private fun resolveAppLabel(packageName: String): String {
        if (packageName.isBlank()) return ""
        return runCatching {
            val pm = applicationContext.packageManager
            val appInfo = pm.getApplicationInfo(packageName, 0)
            pm.getApplicationLabel(appInfo)?.toString().orEmpty()
        }.getOrDefault("")
    }

    interface ListenerBridge {
        fun onListenerStateChanged(connected: Boolean)
        fun onPosted(raw: RawAndroidNotification)
        fun onRemoved(notificationKey: String, packageName: String)
    }

    companion object {
        private val activeInstance = AtomicReference<AgentNotificationListenerService?>(null)
        private val bridge = AtomicReference<ListenerBridge?>(null)

        fun setBridge(listenerBridge: ListenerBridge?) {
            bridge.set(listenerBridge)
        }

        fun getActiveNotificationsSnapshot(): List<RawAndroidNotification> {
            return activeInstance.get()?.snapshotActiveNotifications() ?: emptyList()
        }

        /**
         * Checks Android system Settings.Secure for real NotificationListener access.
         * Never spoofs or assumes permission is granted.
         */
        fun isNotificationListenerEnabled(context: Context): Boolean {
            return runCatching {
                val flat = Settings.Secure.getString(
                    context.contentResolver,
                    "enabled_notification_listeners"
                ) ?: return false
                val target = ComponentName(context, AgentNotificationListenerService::class.java)
                val targetFull = target.flattenToString()
                val targetShort = target.flattenToShortString()
                flat.split(':').any { entry ->
                    val trimmed = entry.trim()
                    trimmed == targetFull || trimmed == targetShort
                }
            }.getOrDefault(false)
        }
    }
}
