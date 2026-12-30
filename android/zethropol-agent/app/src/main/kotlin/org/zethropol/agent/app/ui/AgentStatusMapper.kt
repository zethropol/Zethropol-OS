package org.zethropol.agent.app.ui

import org.zethropol.agent.app.notifications.NotificationForwardingState
import org.zethropol.agent.app.service.AgentConnectionSnapshot
import org.zethropol.agent.app.service.AgentConnectionState
import org.zethropol.agent.app.service.AgentFailureKind

enum class StatusSeverity {
    OK,
    INFO,
    WARNING,
    ERROR
}

data class UiStatusItem(
    val key: String,
    val title: String,
    val message: String,
    val actionHint: String? = null,
    val severity: StatusSeverity
)

/**
 * Pure UI status mapper producing clear, non-technical, independent status items
 * for connection/service state, notification access/permission, and telemetry permission.
 * Resolving one condition clears only its own item without wiping unrelated alerts.
 */
object AgentStatusMapper {

    fun buildStatuses(
        isTrusted: Boolean,
        connection: AgentConnectionSnapshot,
        notifState: NotificationForwardingState,
        systemNotifAccessEnabled: Boolean,
        notifPermissionEnabled: Boolean,
        telemetryPermissionEnabled: Boolean,
        telemetryStale: Boolean = false
    ): List<UiStatusItem> {
        val items = mutableListOf<UiStatusItem>()

        // 1. Primary connection / service status (mutually exclusive)
        if (!isTrusted) {
            items.add(
                UiStatusItem(
                    key = "trust",
                    title = "Trusted bağlantı yok",
                    message = "Bilgisayar ile güvenilir eşleştirme henüz tamamlanmadı.",
                    actionHint = "QR Eşleştirme sekmesinden bilgisayarınızı eşleştirin.",
                    severity = StatusSeverity.INFO
                )
            )
        } else {
            val connItem = when {
                connection.state == AgentConnectionState.CONNECTED -> UiStatusItem(
                    key = "connection",
                    title = "Bağlı",
                    message = "Güvenli oturum aktif (TLS 1.3 + P-256).",
                    severity = StatusSeverity.OK
                )
                connection.failureKind == AgentFailureKind.SERVICE_START -> UiStatusItem(
                    key = "connection",
                    title = "Servis çalışmıyor",
                    message = "Arka plan servisi başlatılamadı.",
                    actionHint = "Yeniden Bağlan düğmesine dokunun veya uygulamayı yeniden açın.",
                    severity = StatusSeverity.ERROR
                )
                connection.failureKind == AgentFailureKind.USER_STOPPED -> UiStatusItem(
                    key = "connection",
                    title = "Servis kullanıcı tarafından durduruldu",
                    message = "Otomatik bağlantı kapalı.",
                    actionHint = "Devam etmek için Yeniden Bağlan düğmesine dokunun.",
                    severity = StatusSeverity.INFO
                )
                connection.failureKind == AgentFailureKind.NETWORK_LOST -> UiStatusItem(
                    key = "connection",
                    title = "Ağ bağlantısı yok",
                    message = "Ağ geri geldiğinde bağlantı otomatik olarak yeniden kurulur.",
                    actionHint = "Wi-Fi veya Tailscale bağlantınızı kontrol edin.",
                    severity = StatusSeverity.WARNING
                )
                connection.failureKind == AgentFailureKind.SYSTEM_SUSPENDED -> UiStatusItem(
                    key = "connection",
                    title = "Sistem / pil kısıtlaması",
                    message = "Android arka plan çalışmasını geçici olarak duraklattı.",
                    actionHint = "Yeniden Bağlan ile oturumu sürdürebilirsiniz.",
                    severity = StatusSeverity.WARNING
                )
                connection.failureKind == AgentFailureKind.AUTH -> UiStatusItem(
                    key = "connection",
                    title = "TLS veya kimlik doğrulama hatası",
                    message = "Bilgisayar ile güvenli oturum doğrulanamadı.",
                    actionHint = "Device Center üzerinde cihazın hâlâ Trusted olduğunu kontrol edin.",
                    severity = StatusSeverity.ERROR
                )
                connection.state == AgentConnectionState.RECONNECTING ||
                    connection.state == AgentConnectionState.CONNECTING ||
                    connection.state == AgentConnectionState.AUTHENTICATING -> UiStatusItem(
                    key = "connection",
                    title = "Bağlantı yeniden kuruluyor",
                    message = "Bilgisayar ile güvenli oturum kuruluyor...",
                    severity = StatusSeverity.INFO
                )
                else -> UiStatusItem(
                    key = "connection",
                    title = "Bağlı değil",
                    message = "Bilgisayar bağlantısı bekleniyor.",
                    actionHint = "Yeniden Bağlan düğmesi ile tekrar deneyebilirsiniz.",
                    severity = StatusSeverity.WARNING
                )
            }
            items.add(connItem)
        }

        // 2. Independent notification access & permission alerts (only relevant when Trusted)
        if (isTrusted) {
            if (!systemNotifAccessEnabled) {
                items.add(
                    UiStatusItem(
                        key = "notif_system_access",
                        title = "Bildirim erişimi kapalı",
                        message = "Android sistem bildirim erişimi verilmediği için bildirimler aktarılamıyor.",
                        actionHint = "İzinler sekmesinden Sistem Bildirim Erişimi ayarlarını açın.",
                        severity = StatusSeverity.WARNING
                    )
                )
            }
            if (!notifPermissionEnabled) {
                items.add(
                    UiStatusItem(
                        key = "notif_permission",
                        title = "Bildirim aktarım izni kapalı",
                        message = "Agent bildirim aktarım tercihi kapalı.",
                        actionHint = "İzinler sekmesinden Bildirim Aktarımı anahtarını açın.",
                        severity = StatusSeverity.INFO
                    )
                )
            } else if (notifState.remotePermissionDenied) {
                items.add(
                    UiStatusItem(
                        key = "notif_remote_denied",
                        title = "Bilgisayarda bildirim izni kapalı",
                        message = "Device Center bildirim alımını reddetti.",
                        actionHint = "Linux Device Center üzerinden bu cihaz için bildirim iznini açın.",
                        severity = StatusSeverity.WARNING
                    )
                )
            }

            // 3. Independent telemetry permission & freshness alerts
            if (!telemetryPermissionEnabled) {
                items.add(
                    UiStatusItem(
                        key = "telemetry_permission",
                        title = "Telemetri izni kapalı",
                        message = "Pil, depolama ve ağ bilgisi bilgisayara gönderilmiyor.",
                        actionHint = "İzinler sekmesinden Cihaz Bilgisi ve Telemetri anahtarını açın.",
                        severity = StatusSeverity.INFO
                    )
                )
            } else if (telemetryStale) {
                items.add(
                    UiStatusItem(
                        key = "telemetry_stale",
                        title = "Telemetri verisi güncel değil",
                        message = "Son bilinen cihaz bilgisi gösteriliyor; yeni güncelleme bekleniyor.",
                        severity = StatusSeverity.INFO
                    )
                )
            }
        }

        return items
    }
}
