#include "performance/PerformanceAnalyzer.h"

namespace zethropol::devicecenter {

PerformanceAnalysisResult PerformanceAnalyzer::analyze(const QString &deviceId,
                                                       const QList<PerformanceSnapshot> &samples,
                                                       const StorageSummary &storageSummary,
                                                       const PerformanceThresholds &thresholds)
{
    PerformanceAnalysisResult res;
    if (samples.isEmpty()) {
        return res;
    }

    // If the latest sample is stale, NEVER generate new critical alerts from stale data.
    const PerformanceSnapshot &latest = samples.constLast();
    if (latest.isStale) {
        return res;
    }

    const int reqCount = qMax(1, thresholds.consecutiveSamplesRequired);

    // Helper: check if the last `reqCount` non-stale samples all satisfy a predicate
    auto sustained = [&](auto pred) -> bool {
        if (samples.size() < reqCount) {
            return false;
        }
        for (int i = samples.size() - reqCount; i < samples.size(); ++i) {
            const PerformanceSnapshot &s = samples.at(i);
            if (s.isStale || !pred(s)) {
                return false;
            }
        }
        return true;
    };

    // 1. Sustained High CPU (filters out single spikes!)
    if (sustained([&](const PerformanceSnapshot &s) {
            return s.cpuPercent >= 0.0 && s.cpuPercent >= thresholds.cpuHighPercent;
        })) {
        res.alerts.append({
            QStringLiteral("HIGH_CPU"),
            QStringLiteral("Sürekli Yüksek CPU Kullanımı"),
            QStringLiteral("Son %1 örnekte CPU kullanımı %%%2 üzerinde.")
                .arg(reqCount).arg(QString::number(thresholds.cpuHighPercent, 'f', 0)),
            QStringLiteral("warning"),
            deviceId
        });
        res.recommendations.append({
            QStringLiteral("rec_cpu_review"),
            QStringLiteral("Yüksek CPU tüketen uygulamaları inceleyin"),
            QStringLiteral("Cihazda sürekli yüksek işlemci yükü gözlemleniyor."),
            QStringLiteral("Cihaz üzerindeki etkin uygulamaları manuel olarak gözden geçirin."),
            QStringLiteral("Daha düşük ısınma ve daha uzun pil ömrü."),
            QStringLiteral("Otomatik işlem yapılmaz; kullanıcı kararı gerektirir."),
            {QStringLiteral("ADB okuma izni")},
            true,
            {QStringLiteral("Android")},
            false
        });
    }

    // 2. Sustained High RAM
    if (sustained([&](const PerformanceSnapshot &s) {
            if (s.ramTotalMb <= 0 || s.ramUsedMb < 0) return false;
            const double pct = (static_cast<double>(s.ramUsedMb) * 100.0) / static_cast<double>(s.ramTotalMb);
            return pct >= thresholds.ramHighPercent;
        })) {
        res.alerts.append({
            QStringLiteral("HIGH_RAM"),
            QStringLiteral("Sürekli Yüksek Bellek Kullanımı"),
            QStringLiteral("Bellek kullanımı uzun süredir yüksek seyrediyor."),
            QStringLiteral("warning"),
            deviceId
        });
        res.recommendations.append({
            QStringLiteral("rec_ram_review"),
            QStringLiteral("Bellek kullanımını gözden geçirin"),
            QStringLiteral("Kullanılabilir RAM düşük seviyede."),
            QStringLiteral("Kullanılmayan uygulamaları cihazdan manuel olarak kapatabilirsiniz."),
            QStringLiteral("Daha akıcı çoklu görev performansı."),
            QStringLiteral("Agresif otomatik RAM temizliği uygulanmaz."),
            {},
            true,
            {QStringLiteral("Android")},
            false
        });
    }

    // 3. Low Battery (when not charging)
    if (latest.batteryPercent >= 0 && latest.batteryPercent <= thresholds.batteryLowPercent
        && (!latest.batteryChargingKnown || !latest.batteryCharging)) {
        res.alerts.append({
            QStringLiteral("LOW_BATTERY"),
            QStringLiteral("Kritik Pil Seviyesi"),
            QStringLiteral("Pil seviyesi %%%1.").arg(latest.batteryPercent),
            QStringLiteral("critical"),
            deviceId
        });
    }

    // 4. Sustained High Battery Temperature (kept separate from SoC temp)
    if (sustained([&](const PerformanceSnapshot &s) {
            return s.batteryTempC >= 0.0 && s.batteryTempC >= thresholds.batteryTempHighC;
        })) {
        res.alerts.append({
            QStringLiteral("HIGH_BATTERY_TEMP"),
            QStringLiteral("Yüksek Pil Sıcaklığı"),
            QStringLiteral("Pil sıcaklığı %1 °C eşiğini aştı.").arg(QString::number(thresholds.batteryTempHighC, 'f', 1)),
            QStringLiteral("critical"),
            deviceId
        });
    }

    // 5. Critical Storage (reused from StorageManager without re-querying)
    if (!storageSummary.isStale && storageSummary.totalBytes > 0
        && storageSummary.usagePercent >= thresholds.storageHighPercent) {
        res.alerts.append({
            QStringLiteral("HIGH_STORAGE"),
            QStringLiteral("Kritik Depolama Doluluğu"),
            QStringLiteral("Depolama kullanımı %%%1 seviyesinde.").arg(QString::number(storageSummary.usagePercent, 'f', 0)),
            QStringLiteral("warning"),
            deviceId
        });
        res.recommendations.append({
            QStringLiteral("rec_storage_cleanup"),
            QStringLiteral("Depolama Yönetimi ile büyük dosyaları inceleyin"),
            QStringLiteral("Cihaz depolama alanı kritik dolulukta."),
            QStringLiteral("Depolama Yönetimi ekranından büyük/geçici dosyaları manuel olarak inceleyip onaylayarak temizleyin."),
            QStringLiteral("Boş depolama alanı ve sistem kararlılığı artışı."),
            QStringLiteral("Silinen dosyalar geri alınamayabilir."),
            {QStringLiteral("Kullanıcı silme onayı")},
            false,
            {QStringLiteral("Android")},
            false
        });
    }

    return res;
}

} // namespace zethropol::devicecenter
