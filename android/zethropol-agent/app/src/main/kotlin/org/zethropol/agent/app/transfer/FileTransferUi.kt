package org.zethropol.agent.app.transfer

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import org.zethropol.agent.app.ui.theme.OrbitChromeColors
import org.zethropol.agent.proto.transfer.v1.TransferDirection
import java.util.Locale

data class SelectedOutboundFile(
    val uri: String,
    val fileName: String,
    val totalBytes: Long,
    val mimeType: String
)

data class FormattedTransferError(
    val userMessage: String,
    val technicalDetail: String? = null
)

/**
 * Translates machine-readable transfer error codes into clear Turkish user messages
 * with optional secondary technical detail.
 */
object TransferErrorFormatter {
    fun format(errorDetail: String?): FormattedTransferError? {
        if (errorDetail.isNullOrBlank()) return null
        val lower = errorDetail.lowercase(Locale.ROOT)
        return when {
            lower.contains("untrusted") -> FormattedTransferError(
                "Bu bilgisayar güvenilir (Trusted) değil; dosya aktarımı reddedildi.",
                errorDetail
            )
            lower.contains("android_incoming_permission_revoked") -> FormattedTransferError(
                "Android cihazında dosya aktarımı alma izni kapatıldığı için aktarım durduruldu.",
                errorDetail
            )
            lower.contains("local_capability_denied") -> FormattedTransferError(
                "Android tarafında Gönderme (Android → Linux) dosya aktarımı izni kapalı. İzinler sekmesinden açabilirsiniz.",
                errorDetail
            )
            lower.contains("remote_capability_denied") || lower.contains("permission_denied") || lower.contains("capability_denied") -> FormattedTransferError(
                "Bilgisayarda (Device Center) dosya aktarımı izni kapalı olduğu için aktarım reddedildi.",
                errorDetail
            )
            lower.contains("connection_lost") || lower.contains("session_mismatch") || lower.contains("invalid_session") -> FormattedTransferError(
                "Bağlantı kesildi veya oturum yenilendi. Bağlantı geri geldiğinde devam edebilirsiniz.",
                errorDetail
            )
            lower.contains("storage") -> FormattedTransferError(
                "Cihazda bu dosya için yeterli depolama alanı bulunmuyor.",
                errorDetail
            )
            lower.contains("overwrite") -> FormattedTransferError(
                "Hedef dosya zaten mevcut; üzerine yazma onayı verilmedi.",
                errorDetail
            )
            lower.contains("resume_metadata_mismatch") -> FormattedTransferError(
                "Önceki yarım kalan aktarım bilgileri uyuşmadığı için devam ettirilemedi.",
                errorDetail
            )
            lower.contains("sha256") -> FormattedTransferError(
                "Dosya bütünlüğü (SHA-256) doğrulaması başarısız oldu.",
                errorDetail
            )
            lower.contains("source_file_modified") -> FormattedTransferError(
                "Kaynak dosya aktarım sırasında değiştiği için işlem iptal edildi.",
                errorDetail
            )
            lower.contains("saf_") || lower.contains("source_stream") || lower.contains("destination") -> FormattedTransferError(
                "Seçilen dosyaya erişilemedi veya hedef konuma yazılamadı (SAF hatası).",
                errorDetail
            )
            lower.contains("user_rejected") -> FormattedTransferError(
                "Aktarım teklifi reddedildi.",
                errorDetail
            )
            lower.contains("offer_timeout") -> FormattedTransferError(
                "Karşı cihaz dosya teklifine zamanında yanıt vermedi (zaman aşımı).",
                errorDetail
            )
            lower.contains("ack_timeout") -> FormattedTransferError(
                "Karşı cihazdan yanıt alınamadı (zaman aşımı).",
                errorDetail
            )
            else -> FormattedTransferError(
                "Dosya aktarımı sırasında bir hata oluştu.",
                errorDetail
            )
        }
    }
}

fun formatByteSize(bytes: Long): String {
    if (bytes < 1024L) return "$bytes B"
    val kb = bytes / 1024.0
    if (kb < 1024.0) return String.format(Locale.ROOT, "%.1f KB", kb)
    val mb = kb / 1024.0
    if (mb < 1024.0) return String.format(Locale.ROOT, "%.2f MB", mb)
    val gb = mb / 1024.0
    return String.format(Locale.ROOT, "%.2f GB", gb)
}

@Composable
fun FileTransferSection(
    isConnected: Boolean,
    transferSnapshot: TransferSnapshot,
    pendingOffer: PendingIncomingOffer?,
    selectedOutboundFile: SelectedOutboundFile?,
    uiNotice: String?,
    pendingOverwriteTargetUri: String?,
    pendingOutboundOverwrite: PendingOutboundOverwrite? = null,
    onPickFileToSend: () -> Unit,
    onConfirmSendSelectedFile: () -> Unit,
    onCancelSendSelection: () -> Unit,
    onAcceptIncomingPickDestination: (PendingIncomingOffer) -> Unit,
    onRejectIncomingOffer: (PendingIncomingOffer) -> Unit,
    onConfirmOverwrite: () -> Unit,
    onDismissOverwrite: () -> Unit,
    onConfirmOutboundOverwrite: (PendingOutboundOverwrite) -> Unit = {},
    onDismissOutboundOverwrite: () -> Unit = {},
    onPauseTransfer: () -> Unit,
    onResumeTransfer: () -> Unit,
    onCancelTransfer: () -> Unit
) {
    val isBusy = transferSnapshot.state == AndroidTransferState.OFFERING ||
        transferSnapshot.state == AndroidTransferState.IN_PROGRESS ||
        transferSnapshot.state == AndroidTransferState.VERIFYING

    Card(
        modifier = Modifier.fillMaxWidth(),
        colors = CardDefaults.cardColors(containerColor = OrbitChromeColors.NavySurface),
        border = BorderStroke(1.dp, OrbitChromeColors.ChromeBorder)
    ) {
        Column(
            modifier = Modifier.padding(14.dp),
            verticalArrangement = Arrangement.spacedBy(10.dp)
        ) {
            Text(
                "Dosya Aktarımı",
                style = MaterialTheme.typography.titleMedium,
                color = OrbitChromeColors.ElectricCyan,
                fontWeight = FontWeight.Bold
            )

            if (!isConnected) {
                Text(
                    "Dosya göndermek veya almak için güvenilir (Trusted) bilgisayara bağlı olmanız gerekir.",
                    color = OrbitChromeColors.MutedText,
                    style = MaterialTheme.typography.bodySmall
                )
            }

            Button(
                modifier = Modifier.fillMaxWidth(),
                enabled = isConnected && !isBusy,
                colors = ButtonDefaults.buttonColors(
                    containerColor = OrbitChromeColors.ElectricCyan,
                    contentColor = OrbitChromeColors.DeepNavyBg
                ),
                onClick = onPickFileToSend
            ) {
                Text("Dosya Seç ve Gönder", fontWeight = FontWeight.Bold)
            }

            if (!uiNotice.isNullOrBlank()) {
                Text(
                    uiNotice,
                    color = OrbitChromeColors.MutedText,
                    style = MaterialTheme.typography.bodySmall
                )
            }

            // Explicit user confirmation before sending selected SAF file
            if (selectedOutboundFile != null) {
                Card(
                    modifier = Modifier.fillMaxWidth(),
                    colors = CardDefaults.cardColors(containerColor = OrbitChromeColors.DeepNavyBg),
                    border = BorderStroke(1.dp, OrbitChromeColors.ElectricCyan)
                ) {
                    Column(
                        modifier = Modifier.padding(12.dp),
                        verticalArrangement = Arrangement.spacedBy(6.dp)
                    ) {
                        Text(
                            "Gönderim Onayı",
                            color = OrbitChromeColors.ElectricCyan,
                            fontWeight = FontWeight.Bold
                        )
                        Text("Dosya: ${selectedOutboundFile.fileName}", color = OrbitChromeColors.OnNavyText)
                        Text(
                            "Boyut: ${formatByteSize(selectedOutboundFile.totalBytes)} • Tür: ${selectedOutboundFile.mimeType}",
                            color = OrbitChromeColors.MutedText,
                            style = MaterialTheme.typography.bodySmall
                        )
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            Button(
                                modifier = Modifier.weight(1f),
                                enabled = isConnected && !isBusy,
                                onClick = onConfirmSendSelectedFile
                            ) {
                                Text("Gönderimi Başlat")
                            }
                            OutlinedButton(
                                modifier = Modifier.weight(1f),
                                onClick = onCancelSendSelection
                            ) {
                                Text("Vazgeç", color = OrbitChromeColors.ChromeHighlight)
                            }
                        }
                    }
                }
            }

            // Incoming transfer offer awaiting explicit user acceptance + SAF destination selection
            if (pendingOffer != null) {
                Card(
                    modifier = Modifier.fillMaxWidth(),
                    colors = CardDefaults.cardColors(containerColor = OrbitChromeColors.DeepNavyBg),
                    border = BorderStroke(1.dp, OrbitChromeColors.ElectricCyan)
                ) {
                    Column(
                        modifier = Modifier.padding(12.dp),
                        verticalArrangement = Arrangement.spacedBy(6.dp)
                    ) {
                        Text(
                            "Gelen Dosya Teklifi",
                            color = OrbitChromeColors.ElectricCyan,
                            fontWeight = FontWeight.Bold
                        )
                        Text("Dosya: ${pendingOffer.fileName}", color = OrbitChromeColors.OnNavyText)
                        Text(
                            "Boyut: ${formatByteSize(pendingOffer.totalBytes)} • Gönderen: ${pendingOffer.senderDeviceId}",
                            color = OrbitChromeColors.MutedText,
                            style = MaterialTheme.typography.bodySmall
                        )
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            Button(
                                modifier = Modifier.weight(1f),
                                onClick = { onAcceptIncomingPickDestination(pendingOffer) }
                            ) {
                                Text("Kabul Et (Konum Seç)")
                            }
                            OutlinedButton(
                                modifier = Modifier.weight(1f),
                                onClick = { onRejectIncomingOffer(pendingOffer) }
                            ) {
                                Text("Reddet", color = OrbitChromeColors.DangerRed)
                            }
                        }
                    }
                }
            }

            // Active or most recent transfer status card
            if (transferSnapshot.state != AndroidTransferState.IDLE) {
                TransferStatusCard(
                    snapshot = transferSnapshot,
                    onPause = onPauseTransfer,
                    onResume = onResumeTransfer,
                    onCancel = onCancelTransfer
                )
            }
        }
    }

    if (pendingOverwriteTargetUri != null && pendingOffer != null) {
        AlertDialog(
            onDismissRequest = onDismissOverwrite,
            title = { Text("Dosya Üzerine Yazma Onayı") },
            text = {
                Text(
                    "Seçilen konumda '${pendingOffer.fileName}' zaten mevcut. Mevcut dosyanın üzerine yazmak istiyor musunuz?"
                )
            },
            confirmButton = {
                Button(onClick = onConfirmOverwrite) {
                    Text("Üzerine Yaz")
                }
            },
            dismissButton = {
                TextButton(onClick = onDismissOverwrite) {
                    Text("İptal")
                }
            }
        )
    } else if (pendingOutboundOverwrite != null) {
        AlertDialog(
            onDismissRequest = onDismissOutboundOverwrite,
            title = { Text("Hedefte Aynı İsimli Dosya Mevcut") },
            text = {
                Text(
                    "Bilgisayarda '${pendingOutboundOverwrite.fileName}' (${formatByteSize(pendingOutboundOverwrite.totalBytes)}) zaten mevcut. Üzerine yazmak istiyor musunuz?"
                )
            },
            confirmButton = {
                Button(onClick = { onConfirmOutboundOverwrite(pendingOutboundOverwrite) }) {
                    Text("Üzerine Yaz")
                }
            },
            dismissButton = {
                TextButton(onClick = onDismissOutboundOverwrite) {
                    Text("Vazgeç")
                }
            }
        )
    }
}

@Composable
private fun TransferStatusCard(
    snapshot: TransferSnapshot,
    onPause: () -> Unit,
    onResume: () -> Unit,
    onCancel: () -> Unit
) {
    val directionLabel = when (snapshot.direction) {
        TransferDirection.TRANSFER_DIRECTION_ANDROID_TO_DESKTOP -> "Gönderiliyor (Android → Linux)"
        TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID -> "Alınıyor (Linux → Android)"
        else -> "Dosya Aktarımı"
    }
    val stateLabel = when (snapshot.state) {
        AndroidTransferState.OFFERING -> "Teklif gönderiliyor..."
        AndroidTransferState.IN_PROGRESS -> "Aktarılıyor"
        AndroidTransferState.PAUSED -> "Duraklatıldı"
        AndroidTransferState.PAUSED_DISCONNECTED -> "Bağlantı kesildi — duraklatıldı"
        AndroidTransferState.VERIFYING -> "SHA-256 doğrulanıyor..."
        AndroidTransferState.COMPLETED -> "Tamamlandı (SHA-256 doğrulandı)"
        AndroidTransferState.FAILED -> "Başarısız"
        AndroidTransferState.CANCELLED -> "İptal edildi"
        AndroidTransferState.IDLE -> ""
    }
    val formattedError = TransferErrorFormatter.format(snapshot.errorDetail)

    Card(
        modifier = Modifier.fillMaxWidth(),
        colors = CardDefaults.cardColors(containerColor = OrbitChromeColors.DeepNavyBg),
        border = BorderStroke(
            1.dp,
            when (snapshot.state) {
                AndroidTransferState.FAILED -> OrbitChromeColors.DangerRed
                AndroidTransferState.COMPLETED -> OrbitChromeColors.ElectricCyan
                else -> OrbitChromeColors.ChromeBorder
            }
        )
    ) {
        Column(
            modifier = Modifier.padding(12.dp),
            verticalArrangement = Arrangement.spacedBy(6.dp)
        ) {
            Text(
                snapshot.fileName.ifBlank { "Dosya" },
                color = OrbitChromeColors.OnNavyText,
                fontWeight = FontWeight.Bold
            )
            Text(
                "$directionLabel • $stateLabel",
                color = OrbitChromeColors.MutedText,
                style = MaterialTheme.typography.bodySmall
            )
            LinearProgressIndicator(
                progress = { snapshot.progressPercent / 100f },
                modifier = Modifier.fillMaxWidth(),
                color = OrbitChromeColors.ElectricCyan
            )
            Text(
                "${formatByteSize(snapshot.transferredBytes)} / ${formatByteSize(snapshot.totalBytes)} (%${snapshot.progressPercent})",
                color = OrbitChromeColors.ChromeHighlight,
                style = MaterialTheme.typography.bodySmall
            )

            if (formattedError != null) {
                Text(
                    formattedError.userMessage,
                    color = OrbitChromeColors.DangerRed,
                    style = MaterialTheme.typography.bodySmall,
                    fontWeight = FontWeight.Medium
                )
                if (!formattedError.technicalDetail.isNullOrBlank()) {
                    Text(
                        "Teknik bilgi: ${formattedError.technicalDetail}",
                        color = OrbitChromeColors.MutedText,
                        style = MaterialTheme.typography.labelSmall
                    )
                }
            }

            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                if (snapshot.state == AndroidTransferState.IN_PROGRESS) {
                    OutlinedButton(modifier = Modifier.weight(1f), onClick = onPause) {
                        Text("Duraklat", color = OrbitChromeColors.ChromeHighlight)
                    }
                }
                if (snapshot.state == AndroidTransferState.PAUSED ||
                    snapshot.state == AndroidTransferState.PAUSED_DISCONNECTED
                ) {
                    Button(modifier = Modifier.weight(1f), onClick = onResume) {
                        Text("Devam Et")
                    }
                }
                if (snapshot.state == AndroidTransferState.OFFERING ||
                    snapshot.state == AndroidTransferState.IN_PROGRESS ||
                    snapshot.state == AndroidTransferState.PAUSED ||
                    snapshot.state == AndroidTransferState.PAUSED_DISCONNECTED ||
                    snapshot.state == AndroidTransferState.VERIFYING
                ) {
                    OutlinedButton(modifier = Modifier.weight(1f), onClick = onCancel) {
                        Text("İptal", color = OrbitChromeColors.DangerRed)
                    }
                }
            }
        }
    }
}
