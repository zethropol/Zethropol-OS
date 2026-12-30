package org.zethropol.agent.app.service

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.ServiceInfo
import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import android.net.NetworkRequest
import android.os.Build
import android.os.IBinder
import android.os.PowerManager
import androidx.core.app.NotificationCompat
import androidx.core.content.ContextCompat
import androidx.room.Room
import org.zethropol.agent.app.apps.AndroidAppActionExecutor
import org.zethropol.agent.app.apps.AndroidPackageInventoryProvider
import org.zethropol.agent.app.apps.AppManagementCoordinator
import org.zethropol.agent.app.controls.AndroidRemoteControlExecutor
import org.zethropol.agent.app.controls.RemoteControlCoordinator
import org.zethropol.agent.app.notifications.AgentNotificationListenerService
import org.zethropol.agent.app.notifications.NotificationForwardingManager
import org.zethropol.agent.app.notifications.RawAndroidNotification
import org.zethropol.agent.app.persistence.AgentRoomDatabase
import org.zethropol.agent.app.persistence.RoomPairedDesktopRepository
import org.zethropol.agent.core.AgentCapabilities
import org.zethropol.agent.app.security.AndroidKeystoreIdentityStore
import org.zethropol.agent.app.security.ClientDeviceIdentityStore
import org.zethropol.agent.app.security.DeviceNameProvider
import org.zethropol.agent.app.telemetry.AndroidDeviceInfoProvider
import org.zethropol.agent.app.telemetry.DeviceInfoSyncManager
import org.zethropol.agent.app.transfer.AndroidSafTransferStorageProvider
import org.zethropol.agent.app.transfer.AndroidTransferEngine
import org.zethropol.agent.app.transfer.AndroidTransferState
import org.zethropol.agent.app.transfer.TransferSnapshot
import org.zethropol.agent.app.transfer.TransferStateHolder
import org.zethropol.agent.authorization.Direction
import java.util.concurrent.Executors
import java.util.concurrent.RejectedExecutionException
import java.util.concurrent.atomic.AtomicBoolean

/**
 * Foreground service owning the persistent TLS 1.3 + P-256 WebSocket connection to
 * Zethropol Device Center. Decoupled from MainActivity/Compose lifecycle.
 */
class AgentForegroundService : Service() {
    private var db: AgentRoomDatabase? = null
    private var connectionManager: PersistentConnectionManager? = null
    private var transferEngine: AndroidTransferEngine? = null
    private var deviceInfoSyncManager: DeviceInfoSyncManager? = null
    private var notificationForwardingManager: NotificationForwardingManager? = null
    private var appManagementCoordinator: AppManagementCoordinator? = null
    private var remoteControlCoordinator: RemoteControlCoordinator? = null
    private var remoteControlExecutor: AndroidRemoteControlExecutor? = null
    private var batteryReceiver: BroadcastReceiver? = null
    private var connectivityManager: ConnectivityManager? = null
    private var networkCallback: ConnectivityManager.NetworkCallback? = null
    private val networkTracker = NetworkTransitionTracker()
    private var lastNotificationText: String? = null
    private val serviceExecutor = Executors.newSingleThreadExecutor()
    private val initialized = AtomicBoolean(false)

    /** Runs work on the service executor; silently ignores callbacks racing with onDestroy. */
    private fun runOnService(block: () -> Unit) {
        try {
            serviceExecutor.execute {
                try {
                    block()
                } catch (_: Exception) {
                    // Never let a single callback crash the foreground service.
                }
            }
        } catch (_: RejectedExecutionException) {
        }
    }

    private fun userStoppedPrefs() =
        getSharedPreferences(PREFS_SERVICE_STATE, Context.MODE_PRIVATE)

    private fun isPowerSaveMode(): Boolean =
        runCatching { getSystemService(PowerManager::class.java)?.isPowerSaveMode == true }.getOrDefault(false)

    private fun isDeviceIdleMode(): Boolean =
        runCatching { getSystemService(PowerManager::class.java)?.isDeviceIdleMode == true }.getOrDefault(false)

    override fun onCreate() {
        super.onCreate()
        ensureNotificationChannel()
        initializeOnce()
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        initializeOnce()
        val notif = buildNotification(AgentConnectionStateHolder.snapshot.value.detail)
        try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
                startForeground(NOTIFICATION_ID, notif, ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC)
            } else {
                startForeground(NOTIFICATION_ID, notif)
            }
        } catch (e: Exception) {
            // Android 12+ may refuse a background FGS start (or Android 15 dataSync quota exhausted).
            AgentConnectionStateHolder.update(
                AgentConnectionSnapshot(
                    AgentConnectionState.DISCONNECTED,
                    detail = "Servis başlatılamadı (${e.javaClass.simpleName}); uygulamayı açınca yeniden denenecek.",
                    failureKind = AgentFailureKind.SERVICE_START
                )
            )
            stopSelf(startId)
            return START_NOT_STICKY
        }

        val action = intent?.action ?: ACTION_START_OR_SYNC
        runOnService {
            when (action) {
                ACTION_DISCONNECT_USER -> connectionManager?.disconnectByUser()
                ACTION_REVOKE_TRUST -> {
                    val targetDeviceId = intent?.getStringExtra(EXTRA_DEVICE_ID)
                    val activeServerId = connectionManager?.sessionManager?.activeSession()?.serverDeviceId?.value
                    if (targetDeviceId.isNullOrBlank() || activeServerId == null || activeServerId == targetDeviceId) {
                        connectionManager?.disconnectForTrustRevocation()
                        transferEngine?.syncIncomingPermissionFromRepository()
                        deviceInfoSyncManager?.onSessionDisconnected()
                        notificationForwardingManager?.onSessionDisconnected()
                        notificationForwardingManager?.shutdown()
                    }
                }
                ACTION_RESUME_CONNECT -> connectionManager?.resumeAutoReconnect()
                ACTION_REFRESH_CAPABILITIES -> {
                    transferEngine?.syncIncomingPermissionFromRepository()
                    connectionManager?.refreshCapabilitiesForActiveSession()
                    deviceInfoSyncManager?.onCapabilityUpdated()
                    notificationForwardingManager?.onCapabilityUpdated()
                }
                ACTION_REVOKE_CAPABILITY -> {
                    val dirValue = intent?.getIntExtra(EXTRA_DIRECTION, Direction.ANDROID_TO_DESKTOP.protoValue)
                        ?: Direction.ANDROID_TO_DESKTOP.protoValue
                    val revokedMask = intent?.getLongExtra(EXTRA_REVOKED_MASK, 0L) ?: 0L
                    val dir = if (dirValue == Direction.DESKTOP_TO_ANDROID.protoValue) {
                        Direction.DESKTOP_TO_ANDROID
                    } else {
                        Direction.ANDROID_TO_DESKTOP
                    }
                    if (revokedMask != 0L) {
                        connectionManager?.sendCapabilityRevokedNotice(dir, revokedMask)
                    }
                    transferEngine?.syncIncomingPermissionFromRepository()
                    connectionManager?.refreshCapabilitiesForActiveSession()
                    deviceInfoSyncManager?.onCapabilityUpdated()
                    notificationForwardingManager?.onCapabilityUpdated()
                }
                ACTION_SEND_FILE -> {
                    val uri = intent?.getStringExtra(EXTRA_SOURCE_URI)
                    val overwrite = intent?.getBooleanExtra(EXTRA_OVERWRITE, false) ?: false
                    if (!uri.isNullOrBlank()) {
                        transferEngine?.startSendTransfer(uri, overwriteRequested = overwrite)
                    }
                }
                ACTION_CONFIRM_OUTBOUND_OVERWRITE -> {
                    val uri = intent?.getStringExtra(EXTRA_SOURCE_URI)
                    if (!uri.isNullOrBlank()) {
                        transferEngine?.confirmPendingOutboundOverwrite(uri)
                    }
                }
                ACTION_DISMISS_OUTBOUND_OVERWRITE -> {
                    transferEngine?.dismissPendingOutboundOverwrite()
                }
                ACTION_ACCEPT_INCOMING_TRANSFER -> {
                    val tidHex = intent?.getStringExtra(EXTRA_TRANSFER_ID_HEX)
                    val targetUri = intent?.getStringExtra(EXTRA_TARGET_URI)
                    val overwrite = intent?.getBooleanExtra(EXTRA_OVERWRITE, false) ?: false
                    if (!tidHex.isNullOrBlank() && !targetUri.isNullOrBlank()) {
                        transferEngine?.acceptPendingIncomingOffer(tidHex, targetUri, overwrite)
                    }
                }
                ACTION_REJECT_INCOMING_TRANSFER -> {
                    val tidHex = intent?.getStringExtra(EXTRA_TRANSFER_ID_HEX)
                    if (!tidHex.isNullOrBlank()) {
                        transferEngine?.rejectPendingIncomingOffer(tidHex)
                    }
                }
                ACTION_PAUSE_TRANSFER -> transferEngine?.pauseActiveTransfer()
                ACTION_RESUME_TRANSFER -> transferEngine?.resumeActiveTransfer()
                ACTION_CANCEL_TRANSFER -> transferEngine?.cancelActiveTransfer()
                else -> connectionManager?.startOrReconnectIfTrusted()
            }
        }
        return START_STICKY
    }

    override fun onBind(intent: Intent?): IBinder? = null

    /**
     * Android 15 (target SDK 35): dataSync foreground services have a ~6h budget. The system calls
     * this and requires the service to stop promptly. This is a system suspension, not a failure
     * and not a user stop; the connection is resumed when the user next opens the app.
     */
    override fun onTimeout(startId: Int, fgsType: Int) {
        connectionManager?.suspendBySystem(
            "Android veri senkronizasyonu süre sınırına ulaştı; uygulamayı açınca bağlantı yeniden kurulur."
        )
        stopSelf(startId)
    }

    override fun onDestroy() {
        AgentNotificationListenerService.setBridge(null)
        unregisterBatteryReceiverSafely()
        unregisterNetworkCallbackSafely()
        notificationForwardingManager?.shutdown()
        notificationForwardingManager = null
        deviceInfoSyncManager?.shutdown()
        deviceInfoSyncManager = null
        transferEngine?.shutdown()
        transferEngine = null
        connectionManager?.shutdown()
        connectionManager = null
        serviceExecutor.shutdownNow()
        try {
            db?.close()
        } catch (_: Exception) {
        }
        db = null
        initialized.set(false)
        super.onDestroy()
    }

    private fun initializeOnce() {
        if (!initialized.compareAndSet(false, true)) return
        try {
            buildComponents()
        } catch (e: Exception) {
            initialized.set(false)
            AgentConnectionStateHolder.update(
                AgentConnectionSnapshot(
                    AgentConnectionState.ERROR,
                    detail = "Servis bileşenleri başlatılamadı (${e.javaClass.simpleName}).",
                    failureKind = AgentFailureKind.SERVICE_START
                )
            )
        }
    }

    private fun buildComponents() {
        val database = Room.databaseBuilder(
            applicationContext,
            AgentRoomDatabase::class.java,
            "zethropol_agent.db"
        ).build()
        db = database

        val repository = RoomPairedDesktopRepository(database.pairedDesktopDao())
        val keyStore = AndroidKeystoreIdentityStore()
        val clientId = ClientDeviceIdentityStore.getOrCreate(applicationContext)

        val manager = PersistentConnectionManager(
            repository = repository,
            keyStore = keyStore,
            clientDeviceIdProvider = { clientId },
            endpointProvider = { serverId ->
                getSharedPreferences("zethropol_agent_endpoints", Context.MODE_PRIVATE)
                    .getString(serverId.value, null)
            },
            deviceNameProvider = { DeviceNameProvider.resolve(applicationContext) },
            onStateChanged = { rawSnap ->
                val snap = rawSnap.copy(
                    detail = PowerStateHint.annotate(
                        rawSnap.detail, rawSnap.state, isPowerSaveMode(), isDeviceIdleMode()
                    )
                )
                AgentConnectionStateHolder.update(snap)
                updateNotification(snap.detail, TransferStateHolder.snapshot.value)
                if (snap.state == AgentConnectionState.CONNECTED) {
                    runOnService {
                        deviceInfoSyncManager?.onSessionConnected()
                        notificationForwardingManager?.onSessionConnected()
                    }
                } else if (snap.state == AgentConnectionState.DISCONNECTED || snap.state == AgentConnectionState.RECONNECTING) {
                    runOnService {
                        deviceInfoSyncManager?.onSessionDisconnected()
                        notificationForwardingManager?.onSessionDisconnected()
                        appManagementCoordinator?.resetSessionState()
                        remoteControlCoordinator?.resetSessionState()
                        remoteControlExecutor?.stopRingInternal()
                    }
                }
            },
            userDisconnectedInitial = userStoppedPrefs().getBoolean(KEY_USER_DISCONNECTED, false),
            onUserDisconnectedChanged = { stopped ->
                userStoppedPrefs().edit().putBoolean(KEY_USER_DISCONNECTED, stopped).apply()
            }
        )
        val infoSync = DeviceInfoSyncManager(
            repository = repository,
            sessionManager = manager.sessionManager,
            provider = AndroidDeviceInfoProvider(applicationContext),
            sendPairingEnvelopeBytes = { bytes -> manager.sendPairingEnvelopeBytes(bytes) },
            clientMsgIdProvider = { manager.nextClientMsgId() },
            minNonForcedIntervalMs = DEVICE_INFO_MIN_NON_FORCED_INTERVAL_MS
        )
        deviceInfoSyncManager = infoSync
        manager.onDeviceInfoEnvelopeReceived = { env ->
            if (env.hasRequest()) {
                runOnService { infoSync.sendSnapshotIfAllowed(force = true) }
            }
        }
        val appsCoordinator = AppManagementCoordinator(
            repository = repository,
            sessionManager = manager.sessionManager,
            authorizationManager = manager.authorizationManager,
            inventoryProvider = AndroidPackageInventoryProvider(applicationContext),
            actionExecutor = AndroidAppActionExecutor(applicationContext),
            sendPairingEnvelopeBytes = { bytes -> manager.sendPairingEnvelopeBytes(bytes) },
            clientMsgIdProvider = { manager.nextClientMsgId() },
            selfPackageName = applicationContext.packageName
        )
        appManagementCoordinator = appsCoordinator
        manager.onAppManagementEnvelopeReceived = { env ->
            runOnService { appsCoordinator.handleIncomingEnvelope(env) }
        }
        val ctrlExecutor = AndroidRemoteControlExecutor(applicationContext)
        remoteControlExecutor = ctrlExecutor
        val ctrlCoordinator = RemoteControlCoordinator(
            repository = repository,
            sessionManager = manager.sessionManager,
            authorizationManager = manager.authorizationManager,
            executor = ctrlExecutor,
            sendPairingEnvelopeBytes = { bytes -> manager.sendPairingEnvelopeBytes(bytes) },
            clientMsgIdProvider = { manager.nextClientMsgId() }
        )
        remoteControlCoordinator = ctrlCoordinator
        manager.onRemoteControlEnvelopeReceived = { env ->
            runOnService { ctrlCoordinator.handleIncomingEnvelope(env) }
        }
        val notifForwarder = NotificationForwardingManager(
            repository = repository,
            sessionManager = manager.sessionManager,
            isSystemListenerEnabled = {
                AgentNotificationListenerService.isNotificationListenerEnabled(applicationContext)
            },
            activeNotificationsProvider = {
                AgentNotificationListenerService.getActiveNotificationsSnapshot()
            },
            sendPairingEnvelopeBytes = { bytes -> manager.sendPairingEnvelopeBytes(bytes) },
            clientMsgIdProvider = { manager.nextClientMsgId() }
        )
        notificationForwardingManager = notifForwarder
        notifForwarder.refreshState()
        manager.onAuthReadyGranted = { dir, grantedMask ->
            if (dir == Direction.ANDROID_TO_DESKTOP
                && (grantedMask and AgentCapabilities.CAP_NOTIFICATIONS_BIT) != 0L
            ) {
                runOnService { notifForwarder.onRemotePermissionGranted() }
            }
        }
        manager.onCapabilityRevokedByPeer = { dir, revokedMask ->
            if (dir == Direction.ANDROID_TO_DESKTOP
                && AgentCapabilities.hasCapability(revokedMask, AgentCapabilities.CAP_NOTIFICATIONS_BIT)
            ) {
                runOnService { notifForwarder.onRemotePermissionDenied() }
            }
        }
        AgentNotificationListenerService.setBridge(object : AgentNotificationListenerService.ListenerBridge {
            override fun onListenerStateChanged(connected: Boolean) {
                runOnService { notifForwarder.onSystemAccessChanged() }
            }

            override fun onPosted(raw: RawAndroidNotification) {
                runOnService { notifForwarder.onNotificationPosted(raw) }
            }

            override fun onRemoved(notificationKey: String, packageName: String) {
                runOnService { notifForwarder.onNotificationRemoved(notificationKey, packageName) }
            }
        })
        val engine = AndroidTransferEngine(
            repository = repository,
            sessionManager = manager.sessionManager,
            authorizationManager = manager.authorizationManager,
            storageProvider = AndroidSafTransferStorageProvider(applicationContext),
            sendPairingEnvelopeBytes = { bytes -> manager.sendPairingEnvelopeBytes(bytes) },
            onSnapshotChanged = { tSnap ->
                TransferStateHolder.update(tSnap)
                updateNotification(AgentConnectionStateHolder.snapshot.value.detail, tSnap)
            },
            onPendingOfferChanged = { offer ->
                TransferStateHolder.updatePendingOffer(offer)
            },
            onPendingOutboundOverwriteChanged = { prompt ->
                TransferStateHolder.updatePendingOutboundOverwrite(prompt)
            },
            onCapabilityRefreshRequested = {
                manager.refreshCapabilitiesForActiveSession()
            },
            requireUserAcceptForIncoming = true,
            clientMsgIdProvider = { manager.nextClientMsgId() }
        )
        manager.onTransferEnvelopeReceived = { env -> engine.handleIncomingTransferEnvelope(env) }
        manager.onConnectionLostCallback = { engine.onConnectionLost() }
        transferEngine = engine
        connectionManager = manager
        registerNetworkCallback(manager)
        registerBatteryReceiver()
    }

    private fun registerBatteryReceiver() {
        if (batteryReceiver != null) return // never register twice
        val filter = IntentFilter().apply {
            addAction(Intent.ACTION_BATTERY_CHANGED)
            addAction(Intent.ACTION_POWER_CONNECTED)
            addAction(Intent.ACTION_POWER_DISCONNECTED)
            addAction(PowerManager.ACTION_POWER_SAVE_MODE_CHANGED)
            addAction(PowerManager.ACTION_DEVICE_IDLE_MODE_CHANGED)
        }
        val receiver = object : BroadcastReceiver() {
            override fun onReceive(context: Context?, intent: Intent?) {
                when (intent?.action) {
                    PowerManager.ACTION_POWER_SAVE_MODE_CHANGED,
                    PowerManager.ACTION_DEVICE_IDLE_MODE_CHANGED -> runOnService {
                        // Refresh the power-aware status text and recover after Doze/power-save exit.
                        val snap = AgentConnectionStateHolder.snapshot.value
                        updateNotification(
                            PowerStateHint.annotate(snap.detail, snap.state, isPowerSaveMode(), isDeviceIdleMode()),
                            TransferStateHolder.snapshot.value
                        )
                        if (!isDeviceIdleMode()) {
                            connectionManager?.reconnectIfDisconnected()
                        }
                    }
                    else -> runOnService { deviceInfoSyncManager?.sendSnapshotIfAllowed(force = false) }
                }
            }
        }
        batteryReceiver = receiver
        try {
            ContextCompat.registerReceiver(this, receiver, filter, ContextCompat.RECEIVER_NOT_EXPORTED)
        } catch (_: Exception) {
            batteryReceiver = null
        }
    }

    private fun unregisterBatteryReceiverSafely() {
        val r = batteryReceiver ?: return
        batteryReceiver = null
        try {
            unregisterReceiver(r)
        } catch (_: Exception) {
        }
    }

    private fun registerNetworkCallback(manager: PersistentConnectionManager) {
        if (networkCallback != null) return // never register twice
        val cm = getSystemService(ConnectivityManager::class.java) ?: return
        connectivityManager = cm
        // Default-network callback: losing a secondary network must not drop a healthy session.
        val callback = object : ConnectivityManager.NetworkCallback() {
            override fun onAvailable(network: Network) {
                val transition = networkTracker.onAvailable(network)
                runOnService {
                    when (transition) {
                        NetworkTransitionTracker.Transition.SAME_NETWORK -> Unit
                        NetworkTransitionTracker.Transition.SWITCHED -> manager.onDefaultNetworkChanged()
                        NetworkTransitionTracker.Transition.FIRST_AVAILABLE -> manager.onNetworkAvailable()
                    }
                    deviceInfoSyncManager?.sendSnapshotIfAllowed(force = false)
                }
            }

            override fun onLost(network: Network) {
                if (networkTracker.onLost(network)) {
                    runOnService { manager.onNetworkLost() }
                }
            }
        }
        networkCallback = callback
        try {
            cm.registerDefaultNetworkCallback(callback)
        } catch (_: Exception) {
            networkCallback = null
        }
    }

    private fun unregisterNetworkCallbackSafely() {
        val cb = networkCallback ?: return
        networkCallback = null
        try {
            connectivityManager?.unregisterNetworkCallback(cb)
        } catch (_: Exception) {
        }
    }

    private fun ensureNotificationChannel() {
        val mgr = getSystemService(NotificationManager::class.java) ?: return
        val channel = NotificationChannel(
            CHANNEL_ID,
            "Zethropol Agent Bağlantısı",
            NotificationManager.IMPORTANCE_LOW
        )
        mgr.createNotificationChannel(channel)
    }

    private fun updateNotification(
        statusText: String,
        transfer: TransferSnapshot = TransferStateHolder.snapshot.value
    ) {
        // Skip identical repeated updates (reconnect loops) to avoid notification churn.
        val key = statusText + "|" + transfer.state + "|" + transfer.progressPercent + "|" + transfer.fileName
        if (key == lastNotificationText) return
        lastNotificationText = key
        try {
            val mgr = getSystemService(NotificationManager::class.java) ?: return
            mgr.notify(NOTIFICATION_ID, buildNotification(statusText, transfer))
        } catch (_: Exception) {
        }
    }

    private fun buildNotification(
        statusText: String,
        transfer: TransferSnapshot = TransferStateHolder.snapshot.value
    ): Notification {
        val builder = NotificationCompat.Builder(this, CHANNEL_ID)
            .setSmallIcon(android.R.drawable.stat_sys_data_bluetooth)
            .setOngoing(true)

        when (transfer.state) {
            AndroidTransferState.OFFERING,
            AndroidTransferState.IN_PROGRESS,
            AndroidTransferState.VERIFYING -> {
                builder.setContentTitle("Dosya aktarımı: ${transfer.fileName}")
                builder.setContentText("%${transfer.progressPercent} tamamlandı")
                builder.setProgress(100, transfer.progressPercent, transfer.state == AndroidTransferState.VERIFYING)
                builder.addAction(0, "İptal", buildCancelTransferPendingIntent())
            }
            AndroidTransferState.PAUSED,
            AndroidTransferState.PAUSED_DISCONNECTED -> {
                builder.setContentTitle("Aktarım duraklatıldı: ${transfer.fileName}")
                builder.setContentText("%${transfer.progressPercent} — bekleniyor")
                builder.setProgress(100, transfer.progressPercent, false)
                builder.addAction(0, "İptal", buildCancelTransferPendingIntent())
            }
            AndroidTransferState.COMPLETED -> {
                builder.setContentTitle("Zethropol Agent")
                builder.setContentText("Aktarım tamamlandı: ${transfer.fileName}")
            }
            AndroidTransferState.FAILED -> {
                builder.setContentTitle("Zethropol Agent")
                builder.setContentText("Aktarım başarısız: ${transfer.fileName}")
            }
            else -> {
                builder.setContentTitle("Zethropol Agent")
                builder.setContentText(statusText)
            }
        }
        return builder.build()
    }

    private fun buildCancelTransferPendingIntent(): PendingIntent {
        val cancelIntent = Intent(this, AgentForegroundService::class.java).apply {
            action = ACTION_CANCEL_TRANSFER
        }
        val flags = PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
        return PendingIntent.getService(this, 1002, cancelIntent, flags)
    }

    companion object {
        const val CHANNEL_ID = "zethropol_agent_connection"
        const val PREFS_SERVICE_STATE = "zethropol_agent_service_state"
        const val KEY_USER_DISCONNECTED = "user_disconnected"
        const val DEVICE_INFO_MIN_NON_FORCED_INTERVAL_MS = 60_000L
        const val NOTIFICATION_ID = 1001
        const val ACTION_START_OR_SYNC = "org.zethropol.agent.action.START_OR_SYNC"
        const val ACTION_DISCONNECT_USER = "org.zethropol.agent.action.DISCONNECT_USER"
        const val ACTION_REVOKE_TRUST = "org.zethropol.agent.action.REVOKE_TRUST"
        const val ACTION_RESUME_CONNECT = "org.zethropol.agent.action.RESUME_CONNECT"
        const val ACTION_REFRESH_CAPABILITIES = "org.zethropol.agent.action.REFRESH_CAPABILITIES"
        const val ACTION_REVOKE_CAPABILITY = "org.zethropol.agent.action.REVOKE_CAPABILITY"
        const val ACTION_SEND_FILE = "org.zethropol.agent.action.SEND_FILE"
        const val ACTION_CONFIRM_OUTBOUND_OVERWRITE = "org.zethropol.agent.action.CONFIRM_OUTBOUND_OVERWRITE"
        const val ACTION_DISMISS_OUTBOUND_OVERWRITE = "org.zethropol.agent.action.DISMISS_OUTBOUND_OVERWRITE"
        const val ACTION_ACCEPT_INCOMING_TRANSFER = "org.zethropol.agent.action.ACCEPT_INCOMING_TRANSFER"
        const val ACTION_REJECT_INCOMING_TRANSFER = "org.zethropol.agent.action.REJECT_INCOMING_TRANSFER"
        const val ACTION_PAUSE_TRANSFER = "org.zethropol.agent.action.PAUSE_TRANSFER"
        const val ACTION_RESUME_TRANSFER = "org.zethropol.agent.action.RESUME_TRANSFER"
        const val ACTION_CANCEL_TRANSFER = "org.zethropol.agent.action.CANCEL_TRANSFER"

        const val EXTRA_SOURCE_URI = "extra_source_uri"
        const val EXTRA_TARGET_URI = "extra_target_uri"
        const val EXTRA_TRANSFER_ID_HEX = "extra_transfer_id_hex"
        const val EXTRA_OVERWRITE = "extra_overwrite"
        const val EXTRA_DIRECTION = "extra_direction"
        const val EXTRA_REVOKED_MASK = "extra_revoked_mask"
        const val EXTRA_DEVICE_ID = "extra_device_id"

        fun sendFile(context: Context, sourceUri: String, overwrite: Boolean = false) {
            val intent = Intent(context, AgentForegroundService::class.java).apply {
                action = ACTION_SEND_FILE
                putExtra(EXTRA_SOURCE_URI, sourceUri)
                putExtra(EXTRA_OVERWRITE, overwrite)
            }
            ContextCompat.startForegroundService(context, intent)
        }

        fun confirmOutboundOverwrite(context: Context, sourceUri: String) {
            val intent = Intent(context, AgentForegroundService::class.java).apply {
                action = ACTION_CONFIRM_OUTBOUND_OVERWRITE
                putExtra(EXTRA_SOURCE_URI, sourceUri)
            }
            ContextCompat.startForegroundService(context, intent)
        }

        fun dismissOutboundOverwrite(context: Context) {
            val intent = Intent(context, AgentForegroundService::class.java).apply {
                action = ACTION_DISMISS_OUTBOUND_OVERWRITE
            }
            ContextCompat.startForegroundService(context, intent)
        }

        fun acceptIncomingTransfer(
            context: Context,
            transferIdHex: String,
            targetUri: String,
            overwriteApproved: Boolean
        ) {
            val intent = Intent(context, AgentForegroundService::class.java).apply {
                action = ACTION_ACCEPT_INCOMING_TRANSFER
                putExtra(EXTRA_TRANSFER_ID_HEX, transferIdHex)
                putExtra(EXTRA_TARGET_URI, targetUri)
                putExtra(EXTRA_OVERWRITE, overwriteApproved)
            }
            ContextCompat.startForegroundService(context, intent)
        }

        fun rejectIncomingTransfer(context: Context, transferIdHex: String) {
            val intent = Intent(context, AgentForegroundService::class.java).apply {
                action = ACTION_REJECT_INCOMING_TRANSFER
                putExtra(EXTRA_TRANSFER_ID_HEX, transferIdHex)
            }
            ContextCompat.startForegroundService(context, intent)
        }

        fun pauseTransfer(context: Context) {
            val intent = Intent(context, AgentForegroundService::class.java).apply {
                action = ACTION_PAUSE_TRANSFER
            }
            ContextCompat.startForegroundService(context, intent)
        }

        fun resumeTransfer(context: Context) {
            val intent = Intent(context, AgentForegroundService::class.java).apply {
                action = ACTION_RESUME_TRANSFER
            }
            ContextCompat.startForegroundService(context, intent)
        }

        fun cancelTransfer(context: Context) {
            val intent = Intent(context, AgentForegroundService::class.java).apply {
                action = ACTION_CANCEL_TRANSFER
            }
            ContextCompat.startForegroundService(context, intent)
        }

        fun saveEndpointForDesktop(context: Context, serverDeviceId: String, endpoint: String) {
            context.getSharedPreferences("zethropol_agent_endpoints", Context.MODE_PRIVATE)
                .edit()
                .putString(serverDeviceId, endpoint)
                .apply()
        }

        fun startOrSync(context: Context) {
            val intent = Intent(context, AgentForegroundService::class.java).apply {
                action = ACTION_START_OR_SYNC
            }
            ContextCompat.startForegroundService(context, intent)
        }

        fun disconnectByUser(context: Context) {
            val intent = Intent(context, AgentForegroundService::class.java).apply {
                action = ACTION_DISCONNECT_USER
            }
            ContextCompat.startForegroundService(context, intent)
        }

        fun revokeTrustForDesktop(context: Context, serverDeviceId: String) {
            context.getSharedPreferences("zethropol_agent_endpoints", Context.MODE_PRIVATE)
                .edit()
                .remove(serverDeviceId)
                .apply()
            val intent = Intent(context, AgentForegroundService::class.java).apply {
                action = ACTION_REVOKE_TRUST
                putExtra(EXTRA_DEVICE_ID, serverDeviceId)
            }
            ContextCompat.startForegroundService(context, intent)
        }

        fun resumeConnect(context: Context) {
            val intent = Intent(context, AgentForegroundService::class.java).apply {
                action = ACTION_RESUME_CONNECT
            }
            ContextCompat.startForegroundService(context, intent)
        }

        fun refreshCapabilities(context: Context) {
            val intent = Intent(context, AgentForegroundService::class.java).apply {
                action = ACTION_REFRESH_CAPABILITIES
            }
            ContextCompat.startForegroundService(context, intent)
        }

        fun revokeCapability(context: Context, direction: Direction, revokedMask: Long) {
            val intent = Intent(context, AgentForegroundService::class.java).apply {
                action = ACTION_REVOKE_CAPABILITY
                putExtra(EXTRA_DIRECTION, direction.protoValue)
                putExtra(EXTRA_REVOKED_MASK, revokedMask)
            }
            ContextCompat.startForegroundService(context, intent)
        }

        private const val KEY_AUTO_START_ON_BOOT = "auto_start_on_boot"
        private const val KEY_KEEP_ALIVE_MODE = "keep_alive_mode"

        fun isAutoStartOnBootEnabled(context: Context): Boolean =
            context.getSharedPreferences(PREFS_SERVICE_STATE, Context.MODE_PRIVATE)
                .getBoolean(KEY_AUTO_START_ON_BOOT, true)

        fun setAutoStartOnBootEnabled(context: Context, enabled: Boolean) {
            context.getSharedPreferences(PREFS_SERVICE_STATE, Context.MODE_PRIVATE)
                .edit()
                .putBoolean(KEY_AUTO_START_ON_BOOT, enabled)
                .apply()
        }

        fun isUserStopped(context: Context): Boolean =
            context.getSharedPreferences(PREFS_SERVICE_STATE, Context.MODE_PRIVATE)
                .getBoolean(KEY_USER_DISCONNECTED, false)

        fun getKeepAliveMode(context: Context): ConnectionKeepAliveMode {
            val raw = context.getSharedPreferences(PREFS_SERVICE_STATE, Context.MODE_PRIVATE)
                .getString(KEY_KEEP_ALIVE_MODE, ConnectionKeepAliveMode.NORMAL.prefValue)
            return ConnectionKeepAliveMode.fromPref(raw)
        }

        fun setKeepAliveMode(context: Context, mode: ConnectionKeepAliveMode) {
            context.getSharedPreferences(PREFS_SERVICE_STATE, Context.MODE_PRIVATE)
                .edit()
                .putString(KEY_KEEP_ALIVE_MODE, mode.prefValue)
                .apply()
        }
    }
}
