package org.zethropol.agent.app.service

import kotlin.math.min

/**
 * Pure (Android-framework free) Stage 9 background continuity, keep-alive mode,
 * boot auto-start gating, and OEM power-management profile logic.
 */
enum class ConnectionKeepAliveMode(val prefValue: String, val labelTr: String) {
    NORMAL("normal", "Normal (Dengeli Pil)"),
    PERSISTENT("persistent", "Sürekli Bağlantı");

    companion object {
        fun fromPref(value: String?): ConnectionKeepAliveMode =
            entries.firstOrNull { it.prefValue.equals(value?.trim(), ignoreCase = true) } ?: NORMAL
    }
}

data class KeepAliveTimingConfig(
    val initialReconnectDelayMs: Long,
    val maxReconnectDelayMs: Long,
    val heartbeatIntervalMs: Long,
    val powerSaveMultiplier: Int
)

object ReconnectTimingPolicy {
    fun configFor(mode: ConnectionKeepAliveMode): KeepAliveTimingConfig = when (mode) {
        ConnectionKeepAliveMode.NORMAL -> KeepAliveTimingConfig(
            initialReconnectDelayMs = 3_000L,
            maxReconnectDelayMs = 60_000L,
            heartbeatIntervalMs = 45_000L,
            powerSaveMultiplier = 2
        )
        ConnectionKeepAliveMode.PERSISTENT -> KeepAliveTimingConfig(
            initialReconnectDelayMs = 1_500L,
            maxReconnectDelayMs = 20_000L,
            heartbeatIntervalMs = 20_000L,
            powerSaveMultiplier = 1
        )
    }

    fun nextDelayMs(
        mode: ConnectionKeepAliveMode,
        attempt: Int,
        powerSaveMode: Boolean,
        deviceIdleMode: Boolean
    ): Long {
        val cfg = configFor(mode)
        val clampedAttempt = attempt.coerceIn(0, 10)
        val expFactor = 1L shl clampedAttempt
        var delay = cfg.initialReconnectDelayMs * expFactor
        if (powerSaveMode || deviceIdleMode) {
            delay *= cfg.powerSaveMultiplier.toLong()
        }
        return min(delay, cfg.maxReconnectDelayMs)
    }
}

object BootStartDecision {
    /**
     * Never overrides an explicit user stop (`USER_STOPPED`).
     * Only auto-starts on boot when user opted in AND at least one Trusted desktop exists.
     */
    fun shouldAutoStartOnBoot(
        autoStartEnabled: Boolean,
        userStopped: Boolean,
        hasTrustedDesktop: Boolean
    ): Boolean = autoStartEnabled && !userStopped && hasTrustedDesktop
}

enum class DeviceVendorFamily(val displayName: String) {
    SAMSUNG_ONE_UI("Samsung One UI"),
    HUAWEI_EMUI("Huawei EMUI / HarmonyOS"),
    XIAOMI_MIUI("Xiaomi MIUI / HyperOS"),
    GENERIC("Standart Android")
}

data class VendorPowerProfile(
    val family: DeviceVendorFamily,
    val summaryTr: String,
    val checklistStepsTr: List<String>
) {
    companion object {
        fun detect(manufacturer: String?, brand: String? = null): VendorPowerProfile {
            val combined = "${manufacturer.orEmpty()} ${brand.orEmpty()}".lowercase()
            return when {
                combined.contains("samsung") -> VendorPowerProfile(
                    family = DeviceVendorFamily.SAMSUNG_ONE_UI,
                    summaryTr = "Samsung One UI arka plan uygulamalarını derin uykuya alabilir.",
                    checklistStepsTr = listOf(
                        "Uygulama Bilgileri → Pil → 'Kısıtlanmamış' seçeneğini seçin.",
                        "Cihaz Bakımı → Pil → Arka plan kullanım sınırları → 'Asla uyutulmayan uygulamalar' listesine Zethropol Agent'ı ekleyin."
                    )
                )
                combined.contains("huawei") || combined.contains("honor") -> VendorPowerProfile(
                    family = DeviceVendorFamily.HUAWEI_EMUI,
                    summaryTr = "Huawei EMUI ekran kapandığında arka plan servislerini agresif şekilde sonlandırabilir.",
                    checklistStepsTr = listOf(
                        "Ayarlar → Pil → Uygulama Başlatma → Zethropol Agent için 'Otomatik yönet' seçeneğini kapatın.",
                        "Elle yönet penceresinde 'Otomatik başlatma', 'İkincil başlatma' ve 'Arka planda çalıştır' seçeneklerinin üçünü de açın."
                    )
                )
                combined.contains("xiaomi") || combined.contains("redmi") || combined.contains("poco") -> VendorPowerProfile(
                    family = DeviceVendorFamily.XIAOMI_MIUI,
                    summaryTr = "MIUI/HyperOS varsayılan olarak arka plan ağ erişimini kısıtlar.",
                    checklistStepsTr = listOf(
                        "Uygulama Bilgileri → Pil tasarrufu → 'Kısıtlama yok' seçin.",
                        "Otomatik başlatma iznini etkinleştirin."
                    )
                )
                else -> VendorPowerProfile(
                    family = DeviceVendorFamily.GENERIC,
                    summaryTr = "Ekran kapalıyken kesintisiz bağlantı için pil optimizasyonu istisnası önerilir.",
                    checklistStepsTr = listOf(
                        "Uygulama Bilgileri → Pil → 'Kısıtlanmamış' (Pil optimizasyonundan muaf) olarak ayarlayın."
                    )
                )
            }
        }
    }
}
