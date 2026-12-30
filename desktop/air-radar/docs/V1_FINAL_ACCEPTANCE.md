# Zethropol Air Radar v1 (`0.1.0-1`) — Son Kabul Kontrolü ve Sürüm Dondurma Raporu

**Tarih:** 2026-12-15  
**Proje Dizini:** `/home/Zevor/Zethropol-OS/desktop/air-radar/`  
**Sürüm:** `0.1.0` (`0.1.0-1`)  
**Durum:** `v1 Frozen` (**KABUL EDİLDİ — Özellik Donduruldu**)

---

## 1. Kaynak Kod Denetimi Özeti
- **`TODO` / `FIXME` / `HACK` / eski CARTO kalıntıları:** `desktop/air-radar/src` ve `desktop/air-radar/qml` altında **0 eşleşme** (`CLEAN_ZERO_MATCHES`).
- **Varsayılan Harita Sağlayıcısı:** `FlightTypes.h:49` → `osm-standard` (`https://tile.openstreetmap.org/`). API anahtarı gerektiren CARTO/Thunderforest varsayılanı tamamen kaldırılmıştır.
- **Disk Önbellek Koruması:** `MapView.qml:101` → `osm.mapping.cache.disk.size = 0` (eski sağlayıcı tile önbelleği çakışması engellendi).
- **QML Singleton & Modül Yapısı:** `qt_standard_project_setup(REQUIRES 6.5)` + `QT_RESOURCE_ALIAS` ile CMake ve çalışma zamanı uyarı sayısı **0**.
- **Ağ & Zamanlayıcı Yaşam Döngüsü:** `AirRadarModel` yıkıcısında `m_pollTimer`, `m_staleTimer` durdurulur ve `m_provider->cancel()` çağrılır; `QNetworkReply` `deleteLater()` ile temizlenir; bellek sızıntısı veya UI bloklaması yoktur.

---

## 2. Özellik Kabul Matrisi

| Özellik | Durum | Kanıt |
|---|---|---|
| ADSB.lol canlı uçuş verisi (`41.0082, 28.9784, 108 NM`) | **DOĞRULANDI** | Canlı test: `msg: No error`, `24` uçak; gerçek KDE ekran görüntüsü (`/tmp/air-radar-dist/kde_verify_clean.png`) |
| Gerçek coğrafi harita (`osm-standard` + `offline-vector`) | **DOĞRULANDI** | Gerçek KDE Plasma Wayland ekran görüntüsü: İstanbul, Marmara, Karadeniz, `100/200 km` halkalar, `IST`/`SAW`/`ISL` |
| Harita ↔ Retro Radar senkronizasyonu (0 ek API çağrısı) | **DOĞRULANDI** | `air_radar_core_test` + `air_radar_qml_smoke_test` |
| Uçak arama & filtreleme (Çağrı kodu, ICAO24, model, irtifa) | **DOĞRULANDI** | `air_radar_qml_smoke_test` |
| Uçuş detayları & eksik veri yönetimi (`"Bilinmiyor"`) | **DOĞRULANDI** | `air_radar_core_test` (`parseDeduplicatesIcao24AndMarksUnknownFields`) |
| Uçuş izleri (`kMaxTrailPointsPerAircraft = 32`) & hareket interpolasyonu | **DOĞRULANDI** | `air_radar_core_test` (`radarScalingInterpolationTrailCapAndFollowMode`) |
| Seçili uçağı takip modu (`followSelected`) | **DOĞRULANDI** | `air_radar_core_test` + `air_radar_qml_smoke_test` |
| Canlı veriyi duraklatma / devam ettirme (`paused`) | **DOĞRULANDI** | `air_radar_core_test` + `Main.qml` (`pauseResumeButton`) |
| 3 kademeli veri güncelliği (`live` / `delayed` / `stale`) | **DOĞRULANDI** | `air_radar_core_test` + `Main.qml` (`liveStatusPill`) |
| HTTP 429 / `Retry-After` & üstel geri çekilme | **DOĞRULANDI** | `air_radar_core_test` (`retryAfterHeaderParsing`, `pauseResumeOutOfOrderGuardFreshnessTiersAndRateLimitRecovery`) |
| Sırası bozuk yanıt reddi & son başarılı verinin korunması | **DOĞRULANDI** | `air_radar_core_test` |
| Orbit Chrome – Neon Navy tema & Zethropol Air Radar logosu | **DOĞRULANDI** | `air_radar_qml_smoke_test` (`#050A18`, `airRadarHeaderLogo`) + KDE ekran görüntüsü |

---

## 3. Test ve Paket Doğrulaması

### CTest (`QT_QPA_PLATFORM=offscreen ctest`)
- `1/2 air_radar_core_test`: **PASSED** (`0.02s`)
- `2/2 air_radar_qml_smoke_test`: **PASSED** (`0.13s`, 0 QML uyarısı)
- **Toplam:** `2/2` (%100) başarılı (`0.15s`).

### Dondurulan Paketler (`0.1.0-1`)
- **Pacman (Arch / Zethropol OS):**
  - Dosya: `/tmp/air-radar-dist/arch/zethropol-air-radar-0.1.0-1-x86_64.pkg.tar.zst` (`640K`)
  - SHA256: `3e64a7e68a7a2135cb6d75b577ae62d38af5008a3f55cd0ec24859c1604e95b3`
- **DEB (Debian / Ubuntu):**
  - Dosya: `/tmp/air-radar-dist/zethropol-air-radar_0.1.0_amd64.deb` (`624K`)
  - SHA256: `5b60e6e4ba30beb8d68cd653e1bcdf5d1697c7991f13d8267087005f62107eaf`

---

## 4. Eksiklerin Sınıflandırılması
- **Kritik (Yayın Engeli):** **0**
- **Önemli (Yayın Engeli Değil):**
  1. `desktop/air-radar/packaging/arch/PKGBUILD` ile Zethropol OS depo standardı (`packages/zethropol-air-radar/PKGBUILD` + `.SRCINFO` + `packages/repo/manifest.txt`) arasında konum farkı vardır; OS entegrasyonu aşamasında tek kaynakta birleştirilmelidir.
  2. `tile.openstreetmap.org` yüksek hacimli dağıtım için OSM Tile Usage Policy sınırlarına tabidir; v1 masaüstü kullanımı için uygundur ancak v2'de kendi barındırılan tile/PMTiles sunucusu planlanmalıdır.
- **Küçük (Sonraki Sürüme Bırakılabilir):**
  1. `namcap` sistemde kurulu olmadığı için statik PKGBUILD lint çalıştırılamamıştır.
  2. Offscreen QML test kapanışında 1 adet Qt iç uyarısı (`QObject::disconnect: Unexpected nullptr parameter`) görülmektedir; QML uyarısı 0'dır.
  3. Gerçek sunucu üzerinde yapay HTTP 429 hız sınırı veya uzun süreli ağ kesintisi zorlanmamış; bu durumlar deterministik birim testleriyle doğrulanmıştır.

---

## 5. Karar
**Zethropol Air Radar v1 (`0.1.0`) kabul kriterlerini karşılamıştır. Kritik sorun yoktur; sürüm `v1 Frozen` olarak dondurulmuştur.** Yeni özellik geliştirmeleri v2 planına bırakılmıştır.
