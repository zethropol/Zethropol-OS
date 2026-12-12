package org.zethropol.agent.app.qr

import org.zethropol.agent.core.AgentClock
import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.pairing.QrInvitation
import org.zethropol.agent.pairing.QrInvitationParser
import java.util.Base64
import java.util.Collections

enum class CameraPermissionState {
    UNKNOWN,
    GRANTED,
    DENIED
}

enum class QrPairingUiPhase {
    IDLE,
    PERMISSION_DENIED,
    SCANNING,
    CONNECTING,
    SAS_VERIFICATION,
    PENDING_TRUST,
    TRUSTED,
    ERROR
}

data class QrPairingUiState(
    val phase: QrPairingUiPhase = QrPairingUiPhase.IDLE,
    val permissionState: CameraPermissionState = CameraPermissionState.UNKNOWN,
    val statusMessage: String = "Henüz eşleştirilmiş bilgisayar yok.",
    val errorMessage: String? = null,
    val sasCode: String? = null,
    val serverDeviceId: String? = null,
    val endpointSummary: String? = null,
    val localUserApproved: Boolean = false
)

/**
 * Pure-Kotlin coordinator for QR scan permission state, single-use replay rejection,
 * strict QrInvitationParser validation, and pairing UI phase transitions.
 *
 * Security invariants:
 * - Never logs or persists raw QR URI or qrSecret.
 * - Rejects expired, malformed, or already-consumed QR session IDs.
 */
class QrScanCoordinator(
    private val clock: AgentClock
) {
    private val consumedSessionIds: MutableSet<String> = Collections.synchronizedSet(HashSet())

    var state: QrPairingUiState = QrPairingUiState()
        private set

    fun onStartCameraScanRequested(hasCameraPermission: Boolean): QrPairingUiState {
        state = if (hasCameraPermission) {
            state.copy(
                phase = QrPairingUiPhase.SCANNING,
                permissionState = CameraPermissionState.GRANTED,
                statusMessage = "QR kodu elektrik camgöbeği çerçeve içine hizalayın.",
                errorMessage = null,
                sasCode = null,
                localUserApproved = false
            )
        } else {
            state.copy(
                phase = QrPairingUiPhase.PERMISSION_DENIED,
                permissionState = CameraPermissionState.DENIED,
                statusMessage = "Kamera izni gerekli.",
                errorMessage = "QR kod taramak için kamera izni verilmelidir. Tekrar deneyebilir veya galeriden QR görseli seçebilirsiniz."
            )
        }
        return state
    }

    fun onCameraPermissionResult(granted: Boolean): QrPairingUiState {
        return onStartCameraScanRequested(granted)
    }

    fun onCancel(): QrPairingUiState {
        state = state.copy(
            phase = QrPairingUiPhase.IDLE,
            statusMessage = "Eşleştirme iptal edildi.",
            errorMessage = null,
            sasCode = null,
            localUserApproved = false
        )
        return state
    }

    fun onQrPayloadScanned(rawPayload: String): AgentResult<QrInvitation> {
        val parsed = QrInvitationParser.parse(rawPayload.trim(), clock)
        if (parsed.isFailure) {
            val err = parsed.errorOrNull()!!
            val statusTitle = when {
                err.message.contains("expired", ignoreCase = true) ->
                    "Süresi dolmuş QR daveti reddedildi."
                err.message.contains("TTL", ignoreCase = true) || err.message.contains("clock skew", ignoreCase = true) ->
                    "Geçersiz zaman damgalı QR daveti reddedildi."
                err.message.contains("Unsupported scheme", ignoreCase = true) ->
                    "Desteklenmeyen QR kod biçimi."
                else ->
                    "Geçersiz veya bozuk QR daveti reddedildi."
            }
            state = state.copy(
                phase = QrPairingUiPhase.ERROR,
                statusMessage = statusTitle,
                errorMessage = err.message
            )
            return AgentResult.Failure(err)
        }

        val invitation = parsed.getOrNull()!!
        val sessionKey = Base64.getUrlEncoder().withoutPadding().encodeToString(invitation.sessionId)
        if (!consumedSessionIds.add(sessionKey)) {
            invitation.wipeSecret()
            val err = AgentError(AgentErrorCode.INVALID_STATE, "Bu QR daveti daha önce kullanıldı (tekrar kullanım reddedildi).")
            state = state.copy(
                phase = QrPairingUiPhase.ERROR,
                statusMessage = "Tekrar kullanılan QR kodu reddedildi.",
                errorMessage = err.message
            )
            return AgentResult.Failure(err)
        }

        val firstEp = invitation.endpoints.first()
        state = state.copy(
            phase = QrPairingUiPhase.CONNECTING,
            statusMessage = "TLS 1.3 sertifika pin doğrulaması ile bağlanılıyor...",
            errorMessage = null,
            sasCode = null,
            serverDeviceId = invitation.serverDeviceId.value,
            endpointSummary = "${firstEp.host}:${firstEp.port}",
            localUserApproved = false
        )
        return AgentResult.Success(invitation)
    }

    fun onSasReady(sasCode: String): QrPairingUiState {
        state = state.copy(
            phase = QrPairingUiPhase.SAS_VERIFICATION,
            sasCode = sasCode,
            statusMessage = "6 haneli SAS kodunu her iki cihazda karşılaştırıp onaylayın.",
            errorMessage = null
        )
        return state
    }

    fun onLocalSasApproved(): QrPairingUiState {
        state = state.copy(
            localUserApproved = true,
            statusMessage = "Yerel onay gönderildi; bilgisayar onayı bekleniyor..."
        )
        return state
    }

    fun onPendingTrust(): QrPairingUiState {
        state = state.copy(
            phase = QrPairingUiPhase.PENDING_TRUST,
            statusMessage = "PendingTrust kaydedildi; sonlandırma bekleniyor..."
        )
        return state
    }

    fun onTrusted(): QrPairingUiState {
        state = state.copy(
            phase = QrPairingUiPhase.TRUSTED,
            statusMessage = "Eşleştirme tamamlandı (Trusted).",
            errorMessage = null
        )
        return state
    }

    fun onError(message: String): QrPairingUiState {
        state = state.copy(
            phase = QrPairingUiPhase.ERROR,
            statusMessage = "Eşleştirme başarısız.",
            errorMessage = message
        )
        return state
    }
}
