package org.zethropol.agent.app

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Bundle
import android.provider.Settings
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.PickVisualMediaRequest
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.platform.LocalClipboardManager
import androidx.compose.ui.platform.LocalContext
import androidx.lifecycle.compose.LocalLifecycleOwner
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleEventObserver
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.core.content.ContextCompat
import androidx.room.Room
import org.zethropol.agent.app.notifications.AgentNotificationListenerService
import org.zethropol.agent.app.notifications.NotificationForwardingStateHolder
import org.zethropol.agent.app.pairing.AndroidPairingController
import org.zethropol.agent.app.pairing.PairingEventListener
import org.zethropol.agent.app.persistence.AgentRoomDatabase
import org.zethropol.agent.app.persistence.RoomPairedDesktopRepository
import org.zethropol.agent.app.qr.CameraQrScannerView
import org.zethropol.agent.app.qr.GalleryDecodeResult
import org.zethropol.agent.app.qr.GalleryQrDecoder
import org.zethropol.agent.app.qr.QrPairingUiPhase
import org.zethropol.agent.app.qr.QrScanCoordinator
import org.zethropol.agent.app.security.AndroidKeystoreIdentityStore
import org.zethropol.agent.app.security.ClientDeviceIdentityStore
import org.zethropol.agent.app.security.DeviceNameProvider
import org.zethropol.agent.app.service.AgentConnectionState
import org.zethropol.agent.app.service.AgentConnectionStateHolder
import org.zethropol.agent.app.service.AgentForegroundService
import org.zethropol.agent.app.service.TrustRevocationController
import org.zethropol.agent.app.transfer.AndroidSafTransferStorageProvider
import org.zethropol.agent.app.transfer.AndroidTransferEngine
import org.zethropol.agent.app.transfer.FileTransferSection
import org.zethropol.agent.app.transfer.SelectedOutboundFile
import org.zethropol.agent.app.transfer.TransferStateHolder
import org.zethropol.agent.app.ui.AgentStatusMapper
import org.zethropol.agent.app.ui.StatusSeverity
import org.zethropol.agent.app.ui.theme.OrbitChromeColors
import org.zethropol.agent.app.ui.theme.OrbitChromeTheme
import org.zethropol.agent.authorization.Direction
import org.zethropol.agent.core.AgentCapabilities
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.core.SystemAgentClock
import org.zethropol.agent.persistence.CapabilityPolicy
import org.zethropol.agent.persistence.PairedDesktopRepository
import org.zethropol.agent.persistence.TrustState
import java.util.concurrent.Executors

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val db = Room.databaseBuilder(
            applicationContext,
            AgentRoomDatabase::class.java,
            "zethropol_agent.db"
        ).build()
        val repository = RoomPairedDesktopRepository(db.pairedDesktopDao())
        val keyStore = AndroidKeystoreIdentityStore()
        val clock = SystemAgentClock()
        val pairingController = AndroidPairingController(
            keyStore = keyStore,
            repository = repository,
            clock = clock,
            clientDeviceIdProvider = { ClientDeviceIdentityStore.getOrCreate(applicationContext) },
            deviceNameProvider = { DeviceNameProvider.resolve(applicationContext) }
        )

        // Start persistent Foreground Service so Trusted desktops auto-reconnect without QR
        AgentForegroundService.startOrSync(applicationContext)

        setContent {
            OrbitChromeTheme {
                AgentRootScreen(
                    clock = clock,
                    pairingController = pairingController,
                    repository = repository
                )
            }
        }
    }
}

internal fun resolveDisplayedDesktopId(
    uiServerDeviceId: String?,
    serviceDesktopDeviceId: String?
): String = uiServerDeviceId ?: serviceDesktopDeviceId ?: "Eşleştirme bekleniyor"

internal fun toggleCapabilityBit(mask: Long, bit: Long, enabled: Boolean): Long =
    if (enabled) (mask or bit) else (mask and bit.inv())

@Composable
private fun AgentRootScreen(
    clock: SystemAgentClock,
    pairingController: AndroidPairingController,
    repository: PairedDesktopRepository
) {
    val context = LocalContext.current
    val clipboardManager = LocalClipboardManager.current
    var tab by remember { mutableIntStateOf(0) }
    var qrInput by remember { mutableStateOf("") }
    var permFilesAndroidToDesktop by remember { mutableStateOf(false) }
    var permFilesDesktopToAndroid by remember { mutableStateOf(false) }
    var permNotif by remember { mutableStateOf(false) }
    var permTelemetry by remember { mutableStateOf(false) }
    var permApps by remember { mutableStateOf(false) }
    var permRemoteControl by remember { mutableStateOf(false) }

    val coordinator = remember { QrScanCoordinator(clock) }
    var uiState by remember { mutableStateOf(coordinator.state) }
    val serviceConnection by AgentConnectionStateHolder.snapshot.collectAsState()
    val notifForwardingState by NotificationForwardingStateHolder.state.collectAsState()
    var systemNotifAccessEnabled by remember {
        mutableStateOf(AgentNotificationListenerService.isNotificationListenerEnabled(context))
    }
    val lifecycleOwner = LocalLifecycleOwner.current
    DisposableEffect(lifecycleOwner) {
        val observer = LifecycleEventObserver { _, event ->
            if (event == Lifecycle.Event.ON_RESUME) {
                val nowEnabled = AgentNotificationListenerService.isNotificationListenerEnabled(context)
                if (nowEnabled != systemNotifAccessEnabled) {
                    systemNotifAccessEnabled = nowEnabled
                    AgentForegroundService.refreshCapabilities(context.applicationContext)
                } else {
                    systemNotifAccessEnabled = nowEnabled
                }
            }
        }
        lifecycleOwner.lifecycle.addObserver(observer)
        onDispose { lifecycleOwner.lifecycle.removeObserver(observer) }
    }
    val transferSnapshot by TransferStateHolder.snapshot.collectAsState()
    val pendingIncomingOffer by TransferStateHolder.pendingOffer.collectAsState()
    val pendingOutboundOverwrite by TransferStateHolder.pendingOutboundOverwrite.collectAsState()
    var selectedOutboundFile by remember { mutableStateOf<SelectedOutboundFile?>(null) }
    var transferUiNotice by remember { mutableStateOf<String?>(null) }
    var pendingOverwriteTargetUri by remember { mutableStateOf<String?>(null) }
    val galleryDecodeExecutor = remember { Executors.newSingleThreadExecutor() }
    val policyIoExecutor = remember { Executors.newSingleThreadExecutor() }

    DisposableEffect(Unit) {
        onDispose {
            // Do NOT cancel persistent service connection on Activity rotation/recreation
            galleryDecodeExecutor.shutdown()
            policyIoExecutor.shutdown()
        }
    }

    val activeDesktopIdStr = uiState.serverDeviceId ?: serviceConnection.desktopDeviceId
    val isTrusted = uiState.phase == QrPairingUiPhase.TRUSTED || serviceConnection.state == AgentConnectionState.CONNECTED

    LaunchedEffect(activeDesktopIdStr, isTrusted) {
        policyIoExecutor.execute {
            val record = activeDesktopIdStr?.let { idStr ->
                runCatching { DeviceId.requireValid(idStr) }.getOrNull()?.let { repository.findByDeviceId(it) }
            } ?: repository.findAll().firstOrNull { it.trustState == TrustState.TRUSTED }
            val a2dMask = record?.capabilityPolicy?.androidToDesktopMask ?: 0L
            val d2aMask = record?.capabilityPolicy?.desktopToAndroidMask ?: 0L
            val a2d = AgentCapabilities.hasCapability(a2dMask, AgentCapabilities.CAP_FILE_TRANSFER_BIT)
            val d2a = AgentCapabilities.hasCapability(d2aMask, AgentCapabilities.CAP_FILE_TRANSFER_BIT)
            val notif = AgentCapabilities.hasCapability(a2dMask, AgentCapabilities.CAP_NOTIFICATIONS_BIT)
            val telem = AgentCapabilities.hasCapability(a2dMask, AgentCapabilities.CAP_DEVICE_INFO_BIT)
            val apps = AgentCapabilities.hasCapability(d2aMask, AgentCapabilities.CAP_APP_MANAGEMENT_BIT)
            val controls = AgentCapabilities.hasCapability(d2aMask, AgentCapabilities.CAP_REMOTE_CONTROL_BIT)
            ContextCompat.getMainExecutor(context).execute {
                permFilesAndroidToDesktop = a2d
                permFilesDesktopToAndroid = d2a
                permNotif = notif
                permTelemetry = telem
                permApps = apps
                permRemoteControl = controls
            }
        }
    }

    fun updateCapabilityBit(
        direction: Direction,
        capabilityBit: Long,
        enabled: Boolean
    ) {
        policyIoExecutor.execute {
            val record = activeDesktopIdStr?.let { idStr ->
                runCatching { DeviceId.requireValid(idStr) }.getOrNull()?.let { repository.findByDeviceId(it) }
            } ?: repository.findAll().firstOrNull { it.trustState == TrustState.TRUSTED } ?: return@execute
            if (record.trustState != TrustState.TRUSTED) return@execute

            val curPolicy = record.capabilityPolicy
            val newA2dMask = if (direction == Direction.ANDROID_TO_DESKTOP) {
                toggleCapabilityBit(curPolicy.androidToDesktopMask, capabilityBit, enabled)
            } else {
                curPolicy.androidToDesktopMask
            }
            val newD2aMask = if (direction == Direction.DESKTOP_TO_ANDROID) {
                toggleCapabilityBit(curPolicy.desktopToAndroidMask, capabilityBit, enabled)
            } else {
                curPolicy.desktopToAndroidMask
            }

            val updated = repository.updateCapabilityPolicy(
                record.serverDeviceId,
                CapabilityPolicy(
                    desktopToAndroidMask = newD2aMask,
                    androidToDesktopMask = newA2dMask
                )
            )
            if (updated) {
                if (enabled) {
                    AgentForegroundService.refreshCapabilities(context.applicationContext)
                } else {
                    AgentForegroundService.revokeCapability(context.applicationContext, direction, capabilityBit)
                }
                ContextCompat.getMainExecutor(context).execute {
                    permFilesAndroidToDesktop = AgentCapabilities.hasCapability(newA2dMask, AgentCapabilities.CAP_FILE_TRANSFER_BIT)
                    permFilesDesktopToAndroid = AgentCapabilities.hasCapability(newD2aMask, AgentCapabilities.CAP_FILE_TRANSFER_BIT)
                    permNotif = AgentCapabilities.hasCapability(newA2dMask, AgentCapabilities.CAP_NOTIFICATIONS_BIT)
                    permTelemetry = AgentCapabilities.hasCapability(newA2dMask, AgentCapabilities.CAP_DEVICE_INFO_BIT)
                    permApps = AgentCapabilities.hasCapability(newD2aMask, AgentCapabilities.CAP_APP_MANAGEMENT_BIT)
                    permRemoteControl = AgentCapabilities.hasCapability(newD2aMask, AgentCapabilities.CAP_REMOTE_CONTROL_BIT)
                }
            }
        }
    }

    val pairingListener = remember {
        object : PairingEventListener {
            override fun onSasReady(sasCode: String) {
                ContextCompat.getMainExecutor(context).execute {
                    uiState = coordinator.onSasReady(sasCode)
                }
            }

            override fun onPendingTrust() {
                ContextCompat.getMainExecutor(context).execute {
                    uiState = coordinator.onPendingTrust()
                }
            }

            override fun onTrusted() {
                ContextCompat.getMainExecutor(context).execute {
                    uiState = coordinator.onTrusted()
                    val srvId = uiState.serverDeviceId
                    val ep = uiState.endpointSummary
                    if (!srvId.isNullOrBlank() && !ep.isNullOrBlank()) {
                        AgentForegroundService.saveEndpointForDesktop(context.applicationContext, srvId, ep)
                    }
                    // A freshly paired desktop expresses connect intent: clear any earlier user stop.
                    AgentForegroundService.resumeConnect(context.applicationContext)
                }
            }

            override fun onError(message: String) {
                ContextCompat.getMainExecutor(context).execute {
                    uiState = coordinator.onError(message)
                }
            }
        }
    }

    fun handleQrPayload(payload: String) {
        val result = coordinator.onQrPayloadScanned(payload)
        uiState = coordinator.state
        if (result.isSuccess) {
            pairingController.startPairing(result.getOrNull()!!, pairingListener)
        }
    }

    val cameraPermissionLauncher = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.RequestPermission()
    ) { granted ->
        uiState = coordinator.onCameraPermissionResult(granted)
    }

    val galleryPickerLauncher = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.PickVisualMedia()
    ) { uri: Uri? ->
        if (uri == null) return@rememberLauncherForActivityResult
        galleryDecodeExecutor.execute {
            val decodeResult = GalleryQrDecoder.decodeFromUri(context.contentResolver, uri)
            ContextCompat.getMainExecutor(context).execute {
                when (decodeResult) {
                    is GalleryDecodeResult.Success -> handleQrPayload(decodeResult.payload)
                    is GalleryDecodeResult.ImageUnreadable -> uiState = coordinator.onError(decodeResult.reason)
                    is GalleryDecodeResult.QrNotFound -> uiState = coordinator.onError("Görselde QR kod bulunamadı.")
                }
            }
        }
    }

    val openDocumentLauncher = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.OpenDocument()
    ) { uri: Uri? ->
        if (uri == null) {
            transferUiNotice = "Dosya seçimi iptal edildi."
            return@rememberLauncherForActivityResult
        }
        try {
            context.contentResolver.takePersistableUriPermission(
                uri,
                android.content.Intent.FLAG_GRANT_READ_URI_PERMISSION
            )
        } catch (_: Exception) {
            // Some SAF providers only grant temporary read URI permission
        }
        val provider = AndroidSafTransferStorageProvider(context.applicationContext)
        val handle = provider.openSource(uri.toString())
        if (handle == null) {
            transferUiNotice = "Seçilen dosya okunamadı (SAF erişim hatası)."
            return@rememberLauncherForActivityResult
        }
        val info = handle.info
        handle.close()
        selectedOutboundFile = SelectedOutboundFile(
            uri = info.uri,
            fileName = info.fileName,
            totalBytes = info.totalBytes,
            mimeType = info.mimeType
        )
        transferUiNotice = null
    }

    val createDocumentLauncher = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.CreateDocument("*/*")
    ) { uri: Uri? ->
        val offer = pendingIncomingOffer ?: return@rememberLauncherForActivityResult
        if (uri == null) {
            transferUiNotice = "Hedef konum seçimi iptal edildi."
            return@rememberLauncherForActivityResult
        }
        try {
            context.contentResolver.takePersistableUriPermission(
                uri,
                android.content.Intent.FLAG_GRANT_READ_URI_PERMISSION or
                    android.content.Intent.FLAG_GRANT_WRITE_URI_PERMISSION
            )
        } catch (_: Exception) {
        }
        val provider = AndroidSafTransferStorageProvider(context.applicationContext)
        if (provider.destinationExists(uri.toString())) {
            pendingOverwriteTargetUri = uri.toString()
        } else {
            transferUiNotice = null
            AgentForegroundService.acceptIncomingTransfer(
                context = context.applicationContext,
                transferIdHex = offer.transferIdHex,
                targetUri = uri.toString(),
                overwriteApproved = false
            )
        }
    }

    fun launchGalleryPicker() {
        galleryPickerLauncher.launch(
            PickVisualMediaRequest(ActivityResultContracts.PickVisualMedia.ImageOnly)
        )
    }

    fun requestCameraScan() {
        val granted = ContextCompat.checkSelfPermission(
            context,
            Manifest.permission.CAMERA
        ) == PackageManager.PERMISSION_GRANTED
        if (granted) {
            uiState = coordinator.onStartCameraScanRequested(true)
        } else {
            cameraPermissionLauncher.launch(Manifest.permission.CAMERA)
        }
    }

    val tabs = listOf("Ana Ekran", "QR Eşleştir", "Cihaz", "İzinler", "Güvenlik")
    val connectionLabel = when (serviceConnection.state) {
        AgentConnectionState.DISCONNECTED -> "Bağlı Değil (Disconnected)"
        AgentConnectionState.CONNECTING -> "Bağlanıyor (Connecting)"
        AgentConnectionState.AUTHENTICATING -> "Kimlik Doğrulanıyor (Authenticating)"
        AgentConnectionState.CONNECTED -> "Bağlı (Connected)"
        AgentConnectionState.RECONNECTING -> "Yeniden Bağlanıyor (Reconnecting)"
        AgentConnectionState.ERROR -> "Hata (Error)"
    }

    Scaffold(
        containerColor = OrbitChromeColors.DeepNavyBg,
        bottomBar = {
            NavigationBar(containerColor = OrbitChromeColors.NavySurface) {
                tabs.forEachIndexed { index, label ->
                    NavigationBarItem(
                        selected = tab == index,
                        onClick = { tab = index },
                        icon = {},
                        label = { Text(label) }
                    )
                }
            }
        }
    ) { padding ->
        Column(
            modifier = Modifier
                .fillMaxSize()
                .background(OrbitChromeColors.DeepNavyBg)
                .padding(padding)
                .padding(16.dp)
                .verticalScroll(rememberScrollState()),
            verticalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            when (tab) {
                0 -> {
                    Text(
                        "Zethropol Android Agent",
                        style = MaterialTheme.typography.headlineSmall,
                        color = OrbitChromeColors.ElectricCyan,
                        fontWeight = FontWeight.Bold
                    )
                    Text("Bağlantı Durumu: $connectionLabel")
                    Text(serviceConnection.detail, color = OrbitChromeColors.MutedText)
                    val uiStatuses = AgentStatusMapper.buildStatuses(
                        isTrusted = isTrusted,
                        connection = serviceConnection,
                        notifState = notifForwardingState,
                        systemNotifAccessEnabled = systemNotifAccessEnabled,
                        notifPermissionEnabled = permNotif,
                        telemetryPermissionEnabled = permTelemetry
                    )
                    uiStatuses.filter { it.severity != StatusSeverity.OK }.forEach { item ->
                        Card(
                            modifier = Modifier.fillMaxWidth(),
                            colors = CardDefaults.cardColors(containerColor = OrbitChromeColors.NavySurface),
                            border = BorderStroke(
                                1.dp,
                                when (item.severity) {
                                    StatusSeverity.ERROR -> OrbitChromeColors.DangerRed
                                    StatusSeverity.WARNING -> OrbitChromeColors.ElectricCyan
                                    else -> OrbitChromeColors.ChromeBorder
                                }
                            )
                        ) {
                            Column(
                                modifier = Modifier.padding(10.dp),
                                verticalArrangement = Arrangement.spacedBy(2.dp)
                            ) {
                                Text(
                                    item.title,
                                    color = if (item.severity == StatusSeverity.ERROR) OrbitChromeColors.DangerRed else OrbitChromeColors.ElectricCyan,
                                    fontWeight = FontWeight.SemiBold,
                                    style = MaterialTheme.typography.bodyMedium
                                )
                                Text(item.message, color = OrbitChromeColors.OnNavyText, style = MaterialTheme.typography.bodySmall)
                                if (!item.actionHint.isNullOrBlank()) {
                                    Text(item.actionHint, color = OrbitChromeColors.MutedText, style = MaterialTheme.typography.bodySmall)
                                }
                            }
                        }
                    }
                    Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                        OutlinedButton(onClick = { AgentForegroundService.resumeConnect(context.applicationContext) }) {
                            Text("Yeniden Bağlan", color = OrbitChromeColors.ElectricCyan)
                        }
                        OutlinedButton(onClick = { AgentForegroundService.disconnectByUser(context.applicationContext) }) {
                            Text("Bağlantıyı Kes", color = OrbitChromeColors.ChromeHighlight)
                        }
                    }

                    Spacer(modifier = Modifier.height(4.dp))

                    FileTransferSection(
                        isConnected = serviceConnection.state == AgentConnectionState.CONNECTED,
                        transferSnapshot = transferSnapshot,
                        pendingOffer = pendingIncomingOffer,
                        selectedOutboundFile = selectedOutboundFile,
                        uiNotice = transferUiNotice,
                        pendingOverwriteTargetUri = pendingOverwriteTargetUri,
                        pendingOutboundOverwrite = pendingOutboundOverwrite,
                        onPickFileToSend = { openDocumentLauncher.launch(arrayOf("*/*")) },
                        onConfirmSendSelectedFile = {
                            val selected = selectedOutboundFile ?: return@FileTransferSection
                            selectedOutboundFile = null
                            transferUiNotice = null
                            AgentForegroundService.sendFile(context.applicationContext, selected.uri)
                        },
                        onCancelSendSelection = {
                            selectedOutboundFile = null
                            transferUiNotice = "Gönderim iptal edildi."
                        },
                        onAcceptIncomingPickDestination = { offer ->
                            createDocumentLauncher.launch(offer.fileName)
                        },
                        onRejectIncomingOffer = { offer ->
                            pendingOverwriteTargetUri = null
                            AgentForegroundService.rejectIncomingTransfer(
                                context.applicationContext,
                                offer.transferIdHex
                            )
                        },
                        onConfirmOverwrite = {
                            val offer = pendingIncomingOffer
                            val uriStr = pendingOverwriteTargetUri
                            pendingOverwriteTargetUri = null
                            if (offer != null && uriStr != null) {
                                AgentForegroundService.acceptIncomingTransfer(
                                    context = context.applicationContext,
                                    transferIdHex = offer.transferIdHex,
                                    targetUri = uriStr,
                                    overwriteApproved = true
                                )
                            }
                        },
                        onDismissOverwrite = {
                            val offer = pendingIncomingOffer
                            pendingOverwriteTargetUri = null
                            transferUiNotice = "Üzerine yazma onaylanmadı."
                            if (offer != null) {
                                AgentForegroundService.rejectIncomingTransfer(
                                    context.applicationContext,
                                    offer.transferIdHex
                                )
                            }
                        },
                        onConfirmOutboundOverwrite = { prompt ->
                            transferUiNotice = null
                            AgentForegroundService.confirmOutboundOverwrite(
                                context = context.applicationContext,
                                sourceUri = prompt.sourceUri
                            )
                        },
                        onDismissOutboundOverwrite = {
                            transferUiNotice = "Üzerine yazma onaylanmadı."
                            AgentForegroundService.dismissOutboundOverwrite(context.applicationContext)
                        },
                        onPauseTransfer = { AgentForegroundService.pauseTransfer(context.applicationContext) },
                        onResumeTransfer = { AgentForegroundService.resumeTransfer(context.applicationContext) },
                        onCancelTransfer = { AgentForegroundService.cancelTransfer(context.applicationContext) }
                    )
                }

                1 -> {
                    Text(
                        "QR Eşleştirme (TLS 1.3 + SAS)",
                        style = MaterialTheme.typography.titleLarge,
                        color = OrbitChromeColors.ElectricCyan,
                        fontWeight = FontWeight.SemiBold
                    )

                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(10.dp)
                    ) {
                        Button(
                            modifier = Modifier.weight(1f),
                            colors = ButtonDefaults.buttonColors(
                                containerColor = OrbitChromeColors.ElectricCyan,
                                contentColor = OrbitChromeColors.DeepNavyBg
                            ),
                            onClick = { requestCameraScan() }
                        ) {
                            Text("QR Kod Tara", fontWeight = FontWeight.Bold)
                        }
                        OutlinedButton(
                            modifier = Modifier.weight(1f),
                            border = BorderStroke(1.dp, OrbitChromeColors.ChromeBorder),
                            onClick = { launchGalleryPicker() }
                        ) {
                            Text("Galeriden Seç", color = OrbitChromeColors.ChromeHighlight)
                        }
                    }

                    when (uiState.phase) {
                        QrPairingUiPhase.SCANNING -> {
                            Box(
                                modifier = Modifier
                                    .fillMaxWidth()
                                    .height(300.dp)
                                    .clip(RoundedCornerShape(16.dp))
                            ) {
                                CameraQrScannerView(
                                    modifier = Modifier.fillMaxSize(),
                                    onQrCaptured = { raw -> handleQrPayload(raw) },
                                    onScannerError = { msg -> uiState = coordinator.onError(msg) }
                                )
                            }
                            OutlinedButton(
                                modifier = Modifier.fillMaxWidth(),
                                border = BorderStroke(1.dp, OrbitChromeColors.ChromeBorder),
                                onClick = {
                                    pairingController.cancel()
                                    uiState = coordinator.onCancel()
                                }
                            ) {
                                Text("Taramayı İptal Et", color = OrbitChromeColors.ChromeHighlight)
                            }
                        }

                        QrPairingUiPhase.PERMISSION_DENIED -> {
                            Card(
                                colors = CardDefaults.cardColors(containerColor = OrbitChromeColors.NavySurface),
                                border = BorderStroke(1.dp, OrbitChromeColors.DangerRed)
                            ) {
                                Column(
                                    modifier = Modifier.padding(14.dp),
                                    verticalArrangement = Arrangement.spacedBy(8.dp)
                                ) {
                                    Text(
                                        "Kamera İzni Reddedildi",
                                        color = OrbitChromeColors.DangerRed,
                                        fontWeight = FontWeight.Bold
                                    )
                                    Text(
                                        uiState.errorMessage ?: "QR taramak için kamera izni gereklidir.",
                                        color = OrbitChromeColors.OnNavyText
                                    )
                                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                                        Button(onClick = { requestCameraScan() }) {
                                            Text("Tekrar Dene")
                                        }
                                        OutlinedButton(onClick = { launchGalleryPicker() }) {
                                            Text("Galeriden QR Seç")
                                        }
                                    }
                                }
                            }
                        }

                        QrPairingUiPhase.SAS_VERIFICATION -> {
                            Card(
                                modifier = Modifier.fillMaxWidth(),
                                colors = CardDefaults.cardColors(containerColor = OrbitChromeColors.NavySurface),
                                border = BorderStroke(1.5.dp, OrbitChromeColors.ElectricCyan)
                            ) {
                                Column(
                                    modifier = Modifier
                                        .fillMaxWidth()
                                        .padding(16.dp),
                                    horizontalAlignment = Alignment.CenterHorizontally,
                                    verticalArrangement = Arrangement.spacedBy(10.dp)
                                ) {
                                    Text(
                                        "SAS Güvenlik Doğrulaması",
                                        color = OrbitChromeColors.ElectricCyan,
                                        fontWeight = FontWeight.Bold
                                    )
                                    Text(
                                        uiState.sasCode ?: "------",
                                        fontSize = 36.sp,
                                        fontFamily = FontFamily.Monospace,
                                        fontWeight = FontWeight.ExtraBold,
                                        color = OrbitChromeColors.ChromeHighlight,
                                        textAlign = TextAlign.Center
                                    )
                                    Text(
                                        "Bu 6 haneli kod Linux Device Center ekranındaki kodla birebir eşleşiyorsa onaylayın.",
                                        color = OrbitChromeColors.MutedText,
                                        textAlign = TextAlign.Center
                                    )
                                    Row(
                                        modifier = Modifier.fillMaxWidth(),
                                        horizontalArrangement = Arrangement.spacedBy(10.dp)
                                    ) {
                                        Button(
                                            modifier = Modifier.weight(1f),
                                            enabled = !uiState.localUserApproved,
                                            colors = ButtonDefaults.buttonColors(
                                                containerColor = OrbitChromeColors.SuccessMint,
                                                contentColor = OrbitChromeColors.DeepNavyBg
                                            ),
                                            onClick = {
                                                uiState = coordinator.onLocalSasApproved()
                                                pairingController.submitUserSasDecision(true, pairingListener)
                                            }
                                        ) {
                                            Text("Kodu Onayla", fontWeight = FontWeight.Bold)
                                        }
                                        OutlinedButton(
                                            modifier = Modifier.weight(1f),
                                            border = BorderStroke(1.dp, OrbitChromeColors.DangerRed),
                                            onClick = {
                                                pairingController.submitUserSasDecision(false, pairingListener)
                                                pairingController.cancel()
                                                uiState = coordinator.onCancel()
                                            }
                                        ) {
                                            Text("Reddet / İptal", color = OrbitChromeColors.DangerRed)
                                        }
                                    }
                                }
                            }
                        }

                        QrPairingUiPhase.ERROR -> {
                            Card(
                                modifier = Modifier.fillMaxWidth(),
                                colors = CardDefaults.cardColors(containerColor = OrbitChromeColors.NavySurface),
                                border = BorderStroke(1.dp, OrbitChromeColors.DangerRed)
                            ) {
                                Column(
                                    modifier = Modifier.padding(14.dp),
                                    verticalArrangement = Arrangement.spacedBy(8.dp)
                                ) {
                                    Text(
                                        uiState.statusMessage,
                                        color = OrbitChromeColors.DangerRed,
                                        fontWeight = FontWeight.Bold
                                    )
                                    Text(
                                        uiState.errorMessage ?: "Bilinmeyen hata.",
                                        color = OrbitChromeColors.OnNavyText
                                    )
                                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                                        Button(onClick = { requestCameraScan() }) {
                                            Text("Yeniden Tara")
                                        }
                                        OutlinedButton(onClick = {
                                            pairingController.cancel()
                                            uiState = coordinator.onCancel()
                                        }) {
                                            Text("İptal")
                                        }
                                    }
                                }
                            }
                        }

                        else -> {
                            Card(
                                modifier = Modifier.fillMaxWidth(),
                                colors = CardDefaults.cardColors(containerColor = OrbitChromeColors.NavySurface),
                                border = BorderStroke(1.dp, OrbitChromeColors.ChromeBorder)
                            ) {
                                Column(
                                    modifier = Modifier.padding(14.dp),
                                    verticalArrangement = Arrangement.spacedBy(6.dp)
                                ) {
                                    Text(uiState.statusMessage, color = OrbitChromeColors.OnNavyText)
                                    uiState.endpointSummary?.let { ep ->
                                        Text("Hedef: $ep", color = OrbitChromeColors.MutedText)
                                    }
                                }
                            }
                        }
                    }

                    Spacer(modifier = Modifier.height(4.dp))
                    Text(
                        "İsteğe Bağlı: Bağlantıyı Elle Yapıştır",
                        style = MaterialTheme.typography.titleSmall,
                        color = OrbitChromeColors.ChromeHighlight,
                        fontWeight = FontWeight.SemiBold
                    )
                    Text(
                        "Davet bağlantısı yalnızca bellek içinde doğrulanır; loglanmaz ve kalıcı depolamaya yazılmaz.",
                        style = MaterialTheme.typography.bodySmall,
                        color = OrbitChromeColors.MutedText
                    )
                    OutlinedTextField(
                        value = qrInput,
                        onValueChange = { qrInput = it },
                        label = { Text("Davet Bağlantısı (zethropol-pair://v1?...)") },
                        singleLine = true,
                        modifier = Modifier.fillMaxWidth()
                    )
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(10.dp)
                    ) {
                        OutlinedButton(
                            modifier = Modifier.weight(1f),
                            border = BorderStroke(1.dp, OrbitChromeColors.ElectricCyan),
                            onClick = {
                                val clipText = clipboardManager.getText()?.text?.trim().orEmpty()
                                if (clipText.isEmpty()) {
                                    uiState = coordinator.onError("Panoda yapıştırılacak bir davet bağlantısı bulunamadı.")
                                } else {
                                    qrInput = ""
                                    handleQrPayload(clipText)
                                }
                            }
                        ) {
                            Text("Bağlantı Yapıştır", color = OrbitChromeColors.ElectricCyan)
                        }
                        OutlinedButton(
                            modifier = Modifier.weight(1f),
                            border = BorderStroke(1.dp, OrbitChromeColors.ChromeBorder),
                            enabled = qrInput.isNotBlank(),
                            onClick = {
                                val candidate = qrInput.trim()
                                qrInput = ""
                                handleQrPayload(candidate)
                            }
                        ) {
                            Text("Doğrula ve Eşleştir", color = OrbitChromeColors.ChromeHighlight)
                        }
                    }
                }

                2 -> {
                    Text("Cihaz Ayrıntıları", style = MaterialTheme.typography.titleLarge, color = OrbitChromeColors.ElectricCyan)
                    Text("Bilgisayar Kimliği: ${resolveDisplayedDesktopId(uiState.serverDeviceId, serviceConnection.desktopDeviceId)}")
                    Text("Güven Durumu: ${if (isTrusted) "Trusted" else "Untrusted"}")
                    Text("Taşıma: LAN / Tailscale (TLS 1.3 WebSocket)")
                }

                3 -> {
                    Text("İzin Yönetimi", style = MaterialTheme.typography.titleLarge, color = OrbitChromeColors.ElectricCyan)
                    Text("İzinleri etkinleştirmek için önce Trusted eşleştirme tamamlanmalıdır.", color = OrbitChromeColors.MutedText)
                    PermissionRow("Dosya Aktarımı (Android → Linux)", permFilesAndroidToDesktop, enabled = isTrusted) { enabled ->
                        permFilesAndroidToDesktop = enabled
                        updateCapabilityBit(Direction.ANDROID_TO_DESKTOP, AgentCapabilities.CAP_FILE_TRANSFER_BIT, enabled)
                    }
                    PermissionRow("Dosya Aktarımı (Linux → Android)", permFilesDesktopToAndroid, enabled = isTrusted) { enabled ->
                        permFilesDesktopToAndroid = enabled
                        updateCapabilityBit(Direction.DESKTOP_TO_ANDROID, AgentCapabilities.CAP_FILE_TRANSFER_BIT, enabled)
                    }
                    PermissionRow("Bildirim Aktarımı", permNotif, enabled = isTrusted) { enabled ->
                        permNotif = enabled
                        updateCapabilityBit(Direction.ANDROID_TO_DESKTOP, AgentCapabilities.CAP_NOTIFICATIONS_BIT, enabled)
                    }
                    Card(
                        modifier = Modifier.fillMaxWidth(),
                        colors = CardDefaults.cardColors(containerColor = OrbitChromeColors.NavySurface),
                        border = BorderStroke(
                            1.dp,
                            if (notifForwardingState.remotePermissionDenied || !systemNotifAccessEnabled)
                                OrbitChromeColors.DangerRed
                            else
                                OrbitChromeColors.ChromeBorder
                        )
                    ) {
                        Column(
                            modifier = Modifier.padding(12.dp),
                            verticalArrangement = Arrangement.spacedBy(6.dp)
                        ) {
                            Text(
                                "Android Sistem Bildirim Erişimi: ${if (systemNotifAccessEnabled) "Açık" else "Kapalı"}",
                                color = if (systemNotifAccessEnabled) OrbitChromeColors.SuccessMint else OrbitChromeColors.DangerRed,
                                fontWeight = FontWeight.SemiBold,
                                style = MaterialTheme.typography.bodyMedium
                            )
                            Text(
                                "Agent Bildirim Aktarım Tercihi: ${if (permNotif) "Açık" else "Kapalı"}",
                                color = OrbitChromeColors.OnNavyText,
                                style = MaterialTheme.typography.bodySmall
                            )
                            Text(
                                notifForwardingState.statusMessage,
                                color = if (notifForwardingState.remotePermissionDenied) OrbitChromeColors.DangerRed else OrbitChromeColors.MutedText,
                                style = MaterialTheme.typography.bodySmall
                            )
                            OutlinedButton(
                                modifier = Modifier.fillMaxWidth(),
                                border = BorderStroke(1.dp, OrbitChromeColors.ElectricCyan),
                                onClick = {
                                    runCatching {
                                        context.startActivity(
                                            Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS).apply {
                                                addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
                                            }
                                        )
                                    }
                                }
                            ) {
                                Text(
                                    if (systemNotifAccessEnabled) "Sistem Bildirim Erişimini Yönet" else "Sistem Bildirim Erişimi Ayarlarını Aç",
                                    color = OrbitChromeColors.ElectricCyan
                                )
                            }
                        }
                    }
                    PermissionRow("Cihaz Bilgisi ve Telemetri", permTelemetry, enabled = isTrusted) { enabled ->
                        permTelemetry = enabled
                        updateCapabilityBit(Direction.ANDROID_TO_DESKTOP, AgentCapabilities.CAP_DEVICE_INFO_BIT, enabled)
                    }
                    PermissionRow("Uygulama Yönetimi (Liste, Başlatma, Kurulum/Kaldırma Onayı)", permApps, enabled = isTrusted) { enabled ->
                        permApps = enabled
                        updateCapabilityBit(Direction.DESKTOP_TO_ANDROID, AgentCapabilities.CAP_APP_MANAGEMENT_BIT, enabled)
                    }
                    PermissionRow("Uzaktan Cihaz Kontrolleri (Ses, Fener, DND, Cihaz Bul)", permRemoteControl, enabled = isTrusted) { enabled ->
                        permRemoteControl = enabled
                        updateCapabilityBit(Direction.DESKTOP_TO_ANDROID, AgentCapabilities.CAP_REMOTE_CONTROL_BIT, enabled)
                    }
                }

                4 -> {
                    val revokeScope = rememberCoroutineScope()
                    var showRevokeConfirm by remember { mutableStateOf(false) }
                    var revokeInProgress by remember { mutableStateOf(false) }
                    var revokeError by remember { mutableStateOf<String?>(null) }
                    var autoStartOnBoot by remember {
                        mutableStateOf(AgentForegroundService.isAutoStartOnBootEnabled(context))
                    }
                    var keepAliveMode by remember {
                        mutableStateOf(AgentForegroundService.getKeepAliveMode(context))
                    }
                    val vendorProfile = remember {
                        org.zethropol.agent.app.service.VendorPowerProfile.detect(
                            android.os.Build.MANUFACTURER,
                            android.os.Build.BRAND
                        )
                    }
                    val batteryExempt = remember(serviceConnection) {
                        runCatching {
                            context.getSystemService(android.os.PowerManager::class.java)
                                ?.isIgnoringBatteryOptimizations(context.packageName) == true
                        }.getOrDefault(false)
                    }

                    Text("Güvenlik ve Arka Plan Sürekliliği", style = MaterialTheme.typography.titleLarge, color = OrbitChromeColors.ElectricCyan)
                    Text("Kalıcı kimlik: AndroidKeyStore P-256 ECDSA (dışa aktarılamaz).")

                    PermissionRow("Açılışta Otomatik Başlat", autoStartOnBoot, enabled = true) { enabled ->
                        autoStartOnBoot = enabled
                        AgentForegroundService.setAutoStartOnBootEnabled(context.applicationContext, enabled)
                    }
                    PermissionRow(
                        "Sürekli Bağlantı Modu (${keepAliveMode.labelTr})",
                        keepAliveMode == org.zethropol.agent.app.service.ConnectionKeepAliveMode.PERSISTENT,
                        enabled = true
                    ) { persistent ->
                        val next = if (persistent)
                            org.zethropol.agent.app.service.ConnectionKeepAliveMode.PERSISTENT
                        else
                            org.zethropol.agent.app.service.ConnectionKeepAliveMode.NORMAL
                        keepAliveMode = next
                        AgentForegroundService.setKeepAliveMode(context.applicationContext, next)
                    }

                    Card(
                        modifier = Modifier.fillMaxWidth(),
                        colors = CardDefaults.cardColors(containerColor = OrbitChromeColors.NavySurface),
                        border = BorderStroke(
                            1.dp,
                            if (batteryExempt) OrbitChromeColors.SuccessMint else OrbitChromeColors.ChromeBorder
                        )
                    ) {
                        Column(
                            modifier = Modifier.padding(12.dp),
                            verticalArrangement = Arrangement.spacedBy(6.dp)
                        ) {
                            Text(
                                "Üretici Güç Profili: ${vendorProfile.family.displayName}",
                                color = OrbitChromeColors.ElectricCyan,
                                fontWeight = FontWeight.SemiBold,
                                style = MaterialTheme.typography.bodyMedium
                            )
                            Text(
                                "Pil Optimizasyonu İstisnası: ${if (batteryExempt) "Açık (Önerilen)" else "Kapalı"}",
                                color = if (batteryExempt) OrbitChromeColors.SuccessMint else OrbitChromeColors.MutedText,
                                style = MaterialTheme.typography.bodySmall
                            )
                            Text(
                                vendorProfile.summaryTr,
                                color = OrbitChromeColors.MutedText,
                                style = MaterialTheme.typography.bodySmall
                            )
                            vendorProfile.checklistStepsTr.forEach { step ->
                                Text("• $step", color = OrbitChromeColors.OnNavyText, style = MaterialTheme.typography.bodySmall)
                            }
                            OutlinedButton(
                                modifier = Modifier.fillMaxWidth(),
                                border = BorderStroke(1.dp, OrbitChromeColors.ElectricCyan),
                                onClick = {
                                    runCatching {
                                        val intent = Intent(Settings.ACTION_IGNORE_BATTERY_OPTIMIZATION_SETTINGS).apply {
                                            addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
                                        }
                                        context.startActivity(intent)
                                    }
                                }
                            ) {
                                Text("Pil Optimizasyonu Ayarlarını Aç", color = OrbitChromeColors.ElectricCyan)
                            }
                        }
                    }
                    if (!revokeError.isNullOrBlank()) {
                        Text(
                            revokeError!!,
                            color = OrbitChromeColors.DangerRed,
                            style = MaterialTheme.typography.bodySmall
                        )
                    }
                    Button(
                        enabled = isTrusted && !revokeInProgress,
                        onClick = { showRevokeConfirm = true }
                    ) {
                        Text(if (revokeInProgress) "Güven İptal Ediliyor..." else "Güveni İptal Et ve Eşleştirmeyi Kaldır")
                    }

                    if (showRevokeConfirm) {
                        AlertDialog(
                            onDismissRequest = { showRevokeConfirm = false },
                            title = { Text("Güveni İptal Et") },
                            text = {
                                Text("Bu bilgisayar ile olan güven kaydı iptal edilecek ve aktif oturum kapatılacaktır. Kalıcı P-256 cihaz kimliğiniz korunur.")
                            },
                            confirmButton = {
                                TextButton(
                                    onClick = {
                                        showRevokeConfirm = false
                                        revokeInProgress = true
                                        revokeError = null
                                        val targetDesktopId = resolveDisplayedDesktopId(
                                            uiState.serverDeviceId,
                                            serviceConnection.desktopDeviceId
                                        )
                                        val appCtx = context.applicationContext
                                        val revocationController = TrustRevocationController(
                                            repository = repository,
                                            teardownSessionForDevice = { devId ->
                                                AgentForegroundService.revokeTrustForDesktop(appCtx, devId.value)
                                            }
                                        )
                                        revokeScope.launch {
                                            val result = withContext(Dispatchers.IO) {
                                                revocationController.revokeDesktopTrust(
                                                    if (targetDesktopId == "-") null else targetDesktopId
                                                )
                                            }
                                            revokeInProgress = false
                                            result.onSuccess {
                                                pairingController.cancel()
                                                permFilesAndroidToDesktop = false
                                                permFilesDesktopToAndroid = false
                                                permNotif = false
                                                permTelemetry = false
                                                permApps = false
                                                uiState = coordinator.onCancel()
                                            }.onFailure { err ->
                                                revokeError = err.message ?: "Güven iptali başarısız oldu."
                                            }
                                        }
                                    }
                                ) {
                                    Text("Evet, İptal Et", color = OrbitChromeColors.DangerRed)
                                }
                            },
                            dismissButton = {
                                TextButton(onClick = { showRevokeConfirm = false }) {
                                    Text("Vazgeç")
                                }
                            }
                        )
                    }
                }
            }
        }
    }
}

@Composable
private fun PermissionRow(
    label: String,
    checked: Boolean,
    enabled: Boolean,
    onCheckedChange: (Boolean) -> Unit
) {
    Row(
        modifier = Modifier.fillMaxWidth(),
        horizontalArrangement = Arrangement.SpaceBetween,
        verticalAlignment = Alignment.CenterVertically
    ) {
        Text(label)
        Switch(checked = checked, enabled = enabled, onCheckedChange = onCheckedChange)
    }
}
