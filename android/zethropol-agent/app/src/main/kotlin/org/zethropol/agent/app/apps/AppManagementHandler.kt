package org.zethropol.agent.app.apps

import android.content.Context
import android.content.Intent
import android.content.pm.ApplicationInfo
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import android.provider.Settings
import com.google.protobuf.ByteString
import org.zethropol.agent.authorization.AuthorizationManager
import org.zethropol.agent.authorization.Direction
import org.zethropol.agent.core.AgentCapabilities
import org.zethropol.agent.persistence.PairedDesktopRepository
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.proto.apps.v1.AppActionRequest
import org.zethropol.agent.proto.apps.v1.AppActionResponse
import org.zethropol.agent.proto.apps.v1.AppActionType
import org.zethropol.agent.proto.apps.v1.AppListResponse
import org.zethropol.agent.proto.apps.v1.AppManagementEnvelope
import org.zethropol.agent.proto.apps.v1.InstalledAppItem
import org.zethropol.agent.proto.pairing.v1.PairingEnvelope
import org.zethropol.agent.session.DeviceSessionManager
import java.io.File
import java.security.MessageDigest
import java.util.concurrent.atomic.AtomicLong

data class InstalledAppRecord(
    val packageName: String,
    val displayName: String,
    val versionName: String,
    val versionCode: Long,
    val isSystemApp: Boolean,
    val isEnabled: Boolean,
    val sizeBytes: Long = -1L,
    val firstInstallEpochMs: Long = 0L,
    val lastUpdateEpochMs: Long = 0L
)

data class AppActionOutcome(
    val accepted: Boolean,
    val requiresUserConfirmationOnDevice: Boolean = false,
    val errorCode: String = "",
    val errorMessage: String = ""
)

interface AppInventoryProvider {
    fun listInstalledApps(includeSystemApps: Boolean): List<InstalledAppRecord>
}

interface AppActionExecutor {
    fun launchApp(packageName: String): AppActionOutcome
    fun openAppInfo(packageName: String): AppActionOutcome
    fun requestUninstall(packageName: String): AppActionOutcome
    fun requestInstallApk(apkTransferId: String, apkSha256Hex: String): AppActionOutcome
}

object AppManagementSanitizer {
    const val MAX_APPS_PER_RESPONSE = 500
    const val MAX_PACKAGE_NAME_LEN = 128
    const val MAX_DISPLAY_NAME_LEN = 64
    const val MAX_VERSION_NAME_LEN = 32
    const val MAX_REQUEST_ID_LEN = 64

    private val PACKAGE_NAME_REGEX = Regex("^[a-zA-Z][a-zA-Z0-9_]*(\\.[a-zA-Z0-9_]+)+$")
    private val SHA256_HEX_REGEX = Regex("^[0-9a-f]{64}$")

    fun isValidPackageName(pkg: String): Boolean {
        val trimmed = pkg.trim()
        return trimmed.isNotEmpty()
            && trimmed.length <= MAX_PACKAGE_NAME_LEN
            && PACKAGE_NAME_REGEX.matches(trimmed)
    }

    fun isValidSha256Hex(hex: String): Boolean =
        SHA256_HEX_REGEX.matches(hex.trim().lowercase())

    fun sanitizeLabel(raw: String?, maxLen: Int): String {
        if (raw.isNullOrBlank()) return ""
        val sb = StringBuilder(minOf(raw.length, maxLen))
        var prevSpace = false
        for (ch in raw) {
            if (ch.code < 0x20 || ch.code == 0x7F) continue
            if (ch.isWhitespace()) {
                if (sb.isNotEmpty() && !prevSpace && sb.length < maxLen) {
                    sb.append(' ')
                    prevSpace = true
                }
            } else if (sb.length < maxLen) {
                sb.append(ch)
                prevSpace = false
            }
        }
        return sb.toString().trim()
    }
}

class AndroidPackageInventoryProvider(
    private val context: Context
) : AppInventoryProvider {
    override fun listInstalledApps(includeSystemApps: Boolean): List<InstalledAppRecord> {
        val pm = context.packageManager
        val packages = runCatching {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                pm.getInstalledPackages(PackageManager.PackageInfoFlags.of(0))
            } else {
                @Suppress("DEPRECATION")
                pm.getInstalledPackages(0)
            }
        }.getOrDefault(emptyList())

        val result = ArrayList<InstalledAppRecord>(packages.size)
        for (pkgInfo in packages) {
            val pkgName = pkgInfo.packageName ?: continue
            if (!AppManagementSanitizer.isValidPackageName(pkgName)) continue
            val appInfo = pkgInfo.applicationInfo
            val isSystem = appInfo != null && ((appInfo.flags and ApplicationInfo.FLAG_SYSTEM) != 0)
            if (!includeSystemApps && isSystem) continue
            val label = runCatching {
                appInfo?.let { pm.getApplicationLabel(it)?.toString() }
            }.getOrNull() ?: pkgName
            val apkSize = runCatching {
                val src = appInfo?.sourceDir
                if (!src.isNullOrBlank()) File(src).takeIf { it.isFile && it.canRead() }?.length() ?: -1L else -1L
            }.getOrDefault(-1L)
            val versionCode = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
                pkgInfo.longVersionCode
            } else {
                @Suppress("DEPRECATION")
                pkgInfo.versionCode.toLong()
            }
            result.add(
                InstalledAppRecord(
                    packageName = pkgName,
                    displayName = AppManagementSanitizer.sanitizeLabel(label, AppManagementSanitizer.MAX_DISPLAY_NAME_LEN)
                        .ifEmpty { pkgName },
                    versionName = AppManagementSanitizer.sanitizeLabel(pkgInfo.versionName, AppManagementSanitizer.MAX_VERSION_NAME_LEN),
                    versionCode = versionCode,
                    isSystemApp = isSystem,
                    isEnabled = appInfo?.enabled ?: true,
                    sizeBytes = apkSize,
                    firstInstallEpochMs = pkgInfo.firstInstallTime,
                    lastUpdateEpochMs = pkgInfo.lastUpdateTime
                )
            )
        }
        return result.sortedBy { it.displayName.lowercase() }
    }
}

class AndroidAppActionExecutor(
    private val context: Context,
    private val verifiedApkResolver: (transferId: String, expectedSha256Hex: String) -> File? = { _, _ -> null }
) : AppActionExecutor {

    override fun launchApp(packageName: String): AppActionOutcome {
        val intent = context.packageManager.getLaunchIntentForPackage(packageName)
            ?: return AppActionOutcome(
                accepted = false,
                errorCode = "NO_LAUNCH_INTENT",
                errorMessage = "Uygulama başlatılabilir bir aktiviteye sahip değil."
            )
        return runCatching {
            intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            context.startActivity(intent)
            AppActionOutcome(accepted = true, requiresUserConfirmationOnDevice = false)
        }.getOrElse { ex ->
            AppActionOutcome(
                accepted = false,
                errorCode = "LAUNCH_FAILED",
                errorMessage = ex.message ?: "Uygulama başlatılamadı."
            )
        }
    }

    override fun openAppInfo(packageName: String): AppActionOutcome {
        return runCatching {
            val intent = Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS).apply {
                data = Uri.parse("package:$packageName")
                addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            }
            context.startActivity(intent)
            AppActionOutcome(accepted = true, requiresUserConfirmationOnDevice = false)
        }.getOrElse { ex ->
            AppActionOutcome(
                accepted = false,
                errorCode = "OPEN_INFO_FAILED",
                errorMessage = ex.message ?: "Uygulama ayarları açılamadı."
            )
        }
    }

    override fun requestUninstall(packageName: String): AppActionOutcome {
        if (packageName == context.packageName) {
            return AppActionOutcome(
                accepted = false,
                errorCode = "SELF_UNINSTALL_BLOCKED",
                errorMessage = "Zethropol Agent uzaktan kendi kendini kaldıramaz."
            )
        }
        return runCatching {
            // Always invokes Android system confirmation dialog; silent uninstall is never permitted.
            val intent = Intent(Intent.ACTION_DELETE, Uri.parse("package:$packageName")).apply {
                addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            }
            context.startActivity(intent)
            AppActionOutcome(accepted = true, requiresUserConfirmationOnDevice = true)
        }.getOrElse { ex ->
            AppActionOutcome(
                accepted = false,
                errorCode = "UNINSTALL_PROMPT_FAILED",
                errorMessage = ex.message ?: "Kaldırma onay ekranı açılamadı."
            )
        }
    }

    override fun requestInstallApk(apkTransferId: String, apkSha256Hex: String): AppActionOutcome {
        if (apkTransferId.isBlank() || !AppManagementSanitizer.isValidSha256Hex(apkSha256Hex)) {
            return AppActionOutcome(
                accepted = false,
                errorCode = "INVALID_APK_REQUEST",
                errorMessage = "Geçerli bir aktarım kimliği ve SHA-256 özeti gereklidir."
            )
        }
        val apkFile = verifiedApkResolver(apkTransferId.trim(), apkSha256Hex.trim().lowercase())
            ?: return AppActionOutcome(
                accepted = false,
                errorCode = "APK_NOT_VERIFIED",
                errorMessage = "Doğrulanmış APK dosyası cihazda bulunamadı."
            )
        if (!apkFile.isFile || !apkFile.canRead() || !verifyFileSha256(apkFile, apkSha256Hex.trim().lowercase())) {
            return AppActionOutcome(
                accepted = false,
                errorCode = "APK_HASH_MISMATCH",
                errorMessage = "APK bütünlük (SHA-256) doğrulaması başarısız."
            )
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O && !context.packageManager.canRequestPackageInstalls()) {
            runCatching {
                val settingsIntent = Intent(
                    Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                    Uri.parse("package:${context.packageName}")
                ).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
                context.startActivity(settingsIntent)
            }
            return AppActionOutcome(
                accepted = false,
                requiresUserConfirmationOnDevice = true,
                errorCode = "INSTALL_PERMISSION_REQUIRED",
                errorMessage = "Cihazda 'Bilinmeyen uygulamaları yükle' izni gerekiyor; ayarlar açıldı."
            )
        }
        // Always requires user confirmation on device via system package installer.
        return AppActionOutcome(
            accepted = true,
            requiresUserConfirmationOnDevice = true
        )
    }

    companion object {
        fun verifyFileSha256(file: File, expectedHex: String): Boolean {
            return runCatching {
                val md = MessageDigest.getInstance("SHA-256")
                file.inputStream().use { input ->
                    val buf = ByteArray(16384)
                    while (true) {
                        val read = input.read(buf)
                        if (read <= 0) break
                        md.update(buf, 0, read)
                    }
                }
                val actual = md.digest().joinToString("") { "%02x".format(it) }
                actual.equals(expectedHex, ignoreCase = true)
            }.getOrDefault(false)
        }
    }
}

/**
 * Coordinates Stage 7 App Management protocol messages on the Android Agent side.
 * Enforces:
 * - protocol_version == 1
 * - active authenticated TLS 1.3 + P-256 conn_session_id match
 * - strictly monotonic incoming seq (replay protection)
 * - Trusted + permissionsActive + CAP_APP_MANAGEMENT_BIT (DESKTOP_TO_ANDROID)
 * - strict package name validation & self-uninstall protection
 * - no silent install/uninstall (always requires on-device Android confirmation)
 */
class AppManagementCoordinator(
    private val repository: PairedDesktopRepository,
    private val sessionManager: DeviceSessionManager,
    private val authorizationManager: AuthorizationManager,
    private val inventoryProvider: AppInventoryProvider,
    private val actionExecutor: AppActionExecutor,
    private val sendPairingEnvelopeBytes: (ByteArray) -> Boolean,
    private val clientMsgIdProvider: () -> Int,
    private val selfPackageName: String = "org.zethropol.agent",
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

    fun handleIncomingEnvelope(env: AppManagementEnvelope): Boolean {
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
        val prevSeq = lastInboundSeq.get()
        if (seq <= 0L || seq <= prevSeq) {
            return false // Replay or non-monotonic sequence rejected
        }
        lastInboundSeq.set(seq)

        val record = repository.findByDeviceId(active.serverDeviceId)
        val authorized = record != null
            && record.trustState == TrustState.TRUSTED
            && record.permissionsActive
            && authorizationManager.canExecuteIncomingOperation(
                direction = Direction.DESKTOP_TO_ANDROID,
                connSessionId = active.connSessionId,
                capabilityBit = AgentCapabilities.CAP_APP_MANAGEMENT_BIT,
                record = record
            )

        return when (env.payloadCase) {
            AppManagementEnvelope.PayloadCase.LIST_REQUEST -> {
                val req = env.listRequest
                val reqId = AppManagementSanitizer.sanitizeLabel(req.requestId, AppManagementSanitizer.MAX_REQUEST_ID_LEN)
                if (!authorized) {
                    sendListResponse(
                        connSessionId = active.connSessionId,
                        response = AppListResponse.newBuilder()
                            .setRequestId(reqId)
                            .setErrorCode("PERMISSION_DENIED")
                            .setErrorMessage("Cihazda Uygulama Yönetimi izni kapalı.")
                            .build()
                    )
                } else {
                    val allApps = inventoryProvider.listInstalledApps(req.includeSystemApps)
                    val truncated = allApps.size > AppManagementSanitizer.MAX_APPS_PER_RESPONSE
                    val limited = if (truncated) allApps.take(AppManagementSanitizer.MAX_APPS_PER_RESPONSE) else allApps
                    val respBuilder = AppListResponse.newBuilder()
                        .setRequestId(reqId)
                        .setTotalCount(allApps.size)
                        .setTruncated(truncated)
                    for (app in limited) {
                        if (!AppManagementSanitizer.isValidPackageName(app.packageName)) continue
                        respBuilder.addApps(
                            InstalledAppItem.newBuilder()
                                .setPackageName(app.packageName)
                                .setDisplayName(
                                    AppManagementSanitizer.sanitizeLabel(app.displayName, AppManagementSanitizer.MAX_DISPLAY_NAME_LEN)
                                        .ifEmpty { app.packageName }
                                )
                                .setVersionName(
                                    AppManagementSanitizer.sanitizeLabel(app.versionName, AppManagementSanitizer.MAX_VERSION_NAME_LEN)
                                )
                                .setVersionCode(app.versionCode)
                                .setIsSystemApp(app.isSystemApp)
                                .setIsEnabled(app.isEnabled)
                                .setSizeBytes(app.sizeBytes)
                                .setFirstInstallEpochMs(app.firstInstallEpochMs)
                                .setLastUpdateEpochMs(app.lastUpdateEpochMs)
                                .build()
                        )
                    }
                    sendListResponse(active.connSessionId, respBuilder.build())
                }
            }

            AppManagementEnvelope.PayloadCase.ACTION_REQUEST -> {
                val req = env.actionRequest
                val reqId = AppManagementSanitizer.sanitizeLabel(req.requestId, AppManagementSanitizer.MAX_REQUEST_ID_LEN)
                val pkg = req.packageName.trim()
                if (!authorized) {
                    sendActionResponse(
                        connSessionId = active.connSessionId,
                        response = AppActionResponse.newBuilder()
                            .setRequestId(reqId)
                            .setAction(req.action)
                            .setPackageName(pkg)
                            .setAccepted(false)
                            .setErrorCode("PERMISSION_DENIED")
                            .setErrorMessage("Cihazda Uygulama Yönetimi izni kapalı.")
                            .build()
                    )
                } else {
                    val outcome = executeValidatedAction(req)
                    sendActionResponse(
                        connSessionId = active.connSessionId,
                        response = AppActionResponse.newBuilder()
                            .setRequestId(reqId)
                            .setAction(req.action)
                            .setPackageName(pkg)
                            .setAccepted(outcome.accepted)
                            .setRequiresUserConfirmationOnDevice(outcome.requiresUserConfirmationOnDevice)
                            .setErrorCode(outcome.errorCode)
                            .setErrorMessage(outcome.errorMessage)
                            .build()
                    )
                }
            }

            else -> false
        }
    }

    private fun executeValidatedAction(req: AppActionRequest): AppActionOutcome {
        val pkg = req.packageName.trim()
        return when (req.action) {
            AppActionType.APP_ACTION_LAUNCH -> {
                if (!AppManagementSanitizer.isValidPackageName(pkg)) {
                    AppActionOutcome(false, false, "INVALID_PACKAGE", "Geçersiz paket adı.")
                } else {
                    actionExecutor.launchApp(pkg)
                }
            }
            AppActionType.APP_ACTION_OPEN_INFO -> {
                if (!AppManagementSanitizer.isValidPackageName(pkg)) {
                    AppActionOutcome(false, false, "INVALID_PACKAGE", "Geçersiz paket adı.")
                } else {
                    actionExecutor.openAppInfo(pkg)
                }
            }
            AppActionType.APP_ACTION_REQUEST_UNINSTALL -> {
                if (!AppManagementSanitizer.isValidPackageName(pkg)) {
                    AppActionOutcome(false, false, "INVALID_PACKAGE", "Geçersiz paket adı.")
                } else if (pkg == selfPackageName) {
                    AppActionOutcome(false, false, "SELF_UNINSTALL_BLOCKED", "Zethropol Agent uzaktan kendi kendini kaldıramaz.")
                } else {
                    val out = actionExecutor.requestUninstall(pkg)
                    if (out.accepted) out.copy(requiresUserConfirmationOnDevice = true) else out
                }
            }
            AppActionType.APP_ACTION_REQUEST_INSTALL_APK -> {
                val transferId = req.apkTransferId.trim()
                val shaHex = req.apkSha256Hex.trim().lowercase()
                if (transferId.isEmpty() || !AppManagementSanitizer.isValidSha256Hex(shaHex)) {
                    AppActionOutcome(false, false, "INVALID_APK_REQUEST", "Geçerli APK aktarım kimliği ve SHA-256 gereklidir.")
                } else {
                    val out = actionExecutor.requestInstallApk(transferId, shaHex)
                    if (out.accepted) out.copy(requiresUserConfirmationOnDevice = true) else out
                }
            }
            else -> AppActionOutcome(false, false, "UNSUPPORTED_ACTION", "Desteklenmeyen uygulama eylemi.")
        }
    }

    private fun sendListResponse(connSessionId: ByteArray, response: AppListResponse): Boolean {
        val appEnv = AppManagementEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connSessionId))
            .setSeq(outboundSeq.incrementAndGet())
            .setTimestampEpochMs(nowMsProvider())
            .setListResponse(response)
            .build()
        val pairingEnv = PairingEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setSessionId(ByteString.copyFrom(connSessionId))
            .setClientMsgId(clientMsgIdProvider())
            .setAppManagementEnvelope(appEnv)
            .build()
        return sendPairingEnvelopeBytes(pairingEnv.toByteArray())
    }

    private fun sendActionResponse(connSessionId: ByteArray, response: AppActionResponse): Boolean {
        val appEnv = AppManagementEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setConnSessionId(ByteString.copyFrom(connSessionId))
            .setSeq(outboundSeq.incrementAndGet())
            .setTimestampEpochMs(nowMsProvider())
            .setActionResponse(response)
            .build()
        val pairingEnv = PairingEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setSessionId(ByteString.copyFrom(connSessionId))
            .setClientMsgId(clientMsgIdProvider())
            .setAppManagementEnvelope(appEnv)
            .build()
        return sendPairingEnvelopeBytes(pairingEnv.toByteArray())
    }
}
