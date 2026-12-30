# Zethropol Air Radar — Zethropol OS Entegrasyon Tasarımı ve Değerlendirme Planı

**Tarih:** 2026-12-15  
**Durum:** Yalnızca Teknik Tasarım ve Öneri (Uygulanmadı — Kullanıcı Onayı Bekler)

---

## 1. Bağımsız Masaüstü Uygulaması Olarak Konumlandırma
- **Öneri:** Air Radar, Zethropol OS içinde tamamen bağımsız bir Qt6/QML masaüstü uygulaması (`zethropol-air-radar`) olarak sunulmalıdır.
- **İzolasyon:** ZCI, ZEKANS, ZEPICA, ZETONE veya ANCHA servislerine **hiçbir çalışma zamanı bağımlılığı olmamalıdır**. Böylece Seviye 1 (Ücretsiz) dâhil tüm Zethropol OS sürümlerinde hafif ve sorunsuz çalışır.
- **Paket Konumu:** Mevcut depo standardına uygun olarak `packages/zethropol-air-radar/PKGBUILD` + `.SRCINFO` eklenip `packages/repo/manifest.txt` üzerinden yerel pacman deposuna alınmalıdır.

## 2. Uygulama Menüsü, Simge ve Masaüstü Entegrasyonu
- **Desktop Entry:** `/usr/share/applications/org.zethropol.airradar.desktop` (`Name=Zethropol Air Radar`, `Icon=zethropol-air-radar`, `Categories=Utility;Network;Qt;`).
- **Simgeler:** `hicolor/256x256/apps/zethropol-air-radar.png` ve `hicolor/512x512/apps/zethropol-air-radar.png` (mevcut entegre logo korunur).
- **Hızlı Başlat / Hızlı Erişim:** Mevcut `zethropol-quick-launch-widget` standart `.desktop` dosyalarını taradığı için ek entegrasyon kodu gerekmeden uygulama başlatıcıda görünür.

## 3. Hava Durumu ve Diğer Bilgi Widget'larıyla Ortak Bilgi Paneli Olasılığı
- **Mimari Öneri (Gelecek v2):** Air Radar çekirdeği (`zethropol_air_radar_core`) bağımsız tutulmalı; ileride ortak bir Zethropol Bilgi Paneli / Dashboard istenirse yalnızca salt-okunur özet verisi (ör. "İstanbul çevresi 24 uçak") hafif bir yerel JSON durum dosyası veya isteğe bağlı D-Bus read-only arayüzü üzerinden paylaşılmalıdır.
- Hava durumu (`desktop/weather/`) veya diğer widget'lar Air Radar'a zorunlu bağımlı yapılmamalıdır.

## 4. Zethropol Community ve Hesap Sistemleri İlişkisi
- **v1 / v2 Değerlendirmesi:** Air Radar için kullanıcı hesabı veya Zethropol Community girişi **zorunlu olmamalıdır**. Anonim ve yerel çalışabilme özelliği korunmalıdır.
- İleride isteğe bağlı olarak favori havaalanı/bölge profillerinin senkronizasyonu gerekirse bu özellik tamamen opsiyonel (opt-in) olmalıdır.

## 5. Güncelleme, Lisans ve Sağlayıcı Atıfları
- **Lisans:** Uygulama `MIT` lisansı ile `/usr/share/licenses/zethropol-air-radar/LICENSE` altında dağıtılır.
- **Veri ve Harita Atıfları:**
  - Uçuş verisi: `ADSB.lol` (kullanım politikasına uygun 30 sn varsayılan yenileme + HTTP 429 `Retry-After` uyumu).
  - Harita döşemeleri: `© OpenStreetMap contributors` (`MapView.qml` üzerinde görünür atıf korunmalı; uzun vadede ticari/yüksek ölçekli dağıtım için kendi barındırılan vektör/PMTiles tile sunucusu veya ticari lisanslı koyu tema tile sağlayıcısı planlanmalıdır).

## 6. Kaynak Tüketimi ve Arka Plan Politikası
- **Arka Plan Servisi Yok:** Air Radar yalnızca kullanıcı pencereyi açtığında çalışır; sistem açılışında arka planda daemon başlatmaz (sıfır boşta RAM/CPU/ağ tüketimi).
- **Pencere Küçültme / Duraklatma:** Kullanıcı `Duraklat` düğmesiyle canlı sorguları anında kesebilir; iz geçmişi uçak başına 32 nokta ile sınırlıdır.

## 7. Riskler ve Aşamalı Uygulama Planı
| Faz | Kapsam | Risk / Önlem |
|---|---|---|
| **Faz 1** | `packages/zethropol-air-radar/{PKGBUILD,.SRCINFO}` oluşturma ve `packages/repo/` ekleme | Diğer paketlere dokunulmaz; sıfır regresyon riski. |
| **Faz 2** | `zethropol-air-radar` paketinin canlı sistem kurulumu ve Plasma uygulama menüsü doğrulaması | `sudo pacman -U` tek durma noktasında kullanıcı onayıyla yapılır. |
| **Faz 3 (v2)** | Koyu tema vektör harita sağlayıcısı (PMTiles / self-hosted) ve isteğe bağlı özet widget köprüsü | OSM standart tile sunucusu yoğunluk sınırından bağımsızlaşma. |
