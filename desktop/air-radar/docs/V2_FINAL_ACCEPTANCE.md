# Zethropol Air Radar — v2.0 Final Kabul Raporu

- **Bileşen:** `desktop/air-radar` & `packages/zethropol-air-radar`
- **Sürüm / Paket:** `v2.0` (`zethropol-air-radar 0.2.0-5`)
- **Tarih:** 30 Aralık 2026
- **Taban:** Saf Arch Linux (`core` / `extra` + `zethropol-local`, **0 CachyOS bağımlılığı**)

---

## 1. Tamamlanan Aşamalar (Aşama 1 – Aşama 6)

| Aşama | Paket | Teslimat Özeti | Durum |
|---|---|---|---|
| **Aşama 1** | `0.1.0-7` | Takip edilmeyen 14 çekirdek dosyanın Git'e alınması, mükerrer `desktop/air-radar/packaging/` temizliği, `NO_IMPORT_SCAN` ile CMake uyarılarının sıfırlanması, `-src.tar.gz` + SHA-256 paketleme standardı (`e077006`). | TAMAMLANDI |
| **Aşama 2** | `0.2.0-1` | `OpenSkyProvider`, `Dump1090Provider` (HTTP + yerel dosya), `FailoverFlightProvider` (HTTP 429/hata anında otomatik geçiş + cooldown kurtarma), HUD kaynak/yedek rozeti ve `Kaynak:` seçicisi (`870c676`). | TAMAMLANDI |
| **Aşama 3** | `0.2.0-2` | Tüm 3 sağlayıcıda `squawk` ayrıştırma, `FlightAlertEngine` (Squawk `7500`/`7600`/`7700` + coğrafi çit + cooldown tekilleştirme + `notify-send` / Phone Bridge entegrasyonu), kırmızı acil durum vurgusu ve `Çit:`/`Uyarı` kontrolleri (`f993879`). | TAMAMLANDI |
| **Aşama 4** | `0.2.0-3` | `TurkeyAirspaceData.h` (30 noktalı kıyı/sınır poligonu + 9 ana ATS hava koridoru), yapılandırılabilir `custom-tile` karo sunucusu (sıkı `http`/`https` doğrulama), OSM uyumlu `User-Agent`, `0..512 MB` disk önbellek ve temizleme (`a53ddfa`). | TAMAMLANDI |
| **Aşama 5** | `0.2.0-4` | `AirlineEnrichment.h` (34 havayolu + 19 uçak tipi yerel çözümleme), SQLite kalıcılıklı çoklu uçak izleme listesi (watchlist) + `★` vurgusu/filtresi, `FlightDetailPanel` Canvas İrtifa/Hız profil grafiği, canlı fosfor mini radarlı Plasma 6 plasmoid (`6cd3f9e`). | TAMAMLANDI |
| **Aşama 6** | `0.2.0-5` | 24 saatlik hızlandırılmış (2.880 döngü) kararlılık/soak testi (bellek sınırları, iz budama, HTTP 429 failover/kurtarma, uyarı geçmişi sınırı) ve v2.0 kabul raporu. | TAMAMLANDI |

---

## 2. Güvenlik ve Mimari Doğrulama

- **En Az Yetki:** Uygulama ve Plasma plasmoid tamamen kullanıcı oturumunda çalışır; root yetkisi, sistem servisi veya PolicyKit istisnası gerektirmez.
- **Girdi Doğrulama:**
  - `Dump1090Provider::isValidEndpointUrl` yalnızca `http://`, `https://`, `file://` ve mutlak yerel dosya yollarını kabul eder.
  - `AirRadarModel::normalizeTileHostUrl` yalnızca `http://` ve `https://` şemalarını kabul eder; `file://`, `ftp://`, `javascript:` reddedilir.
  - Tüm dış JSON yanıtları (ADSB.lol, OpenSky, dump1090) sonlu koordinat, geçerli ICAO24 ve aralık sınırlarına göre doğrulanır.
- **Saf Arch Tabanı:** `packages/zethropol-air-radar/PKGBUILD` yalnızca `glibc`, `gcc-libs`, `qt6-base`, `qt6-declarative`, `qt6-location`, `qt6-positioning`, `sqlite`, `hicolor-icon-theme` bağımlılıklarını kullanır; CachyOS bağımlılığı yoktur.
- **Sıfır API Anahtarı Varsayılanı:** Varsayılan `"auto"` modunda hiçbir hesap veya gizli anahtar gerekmeden çalışır.

---

## 3. Otomatik Test ve Paketleme Kanıtı

- `air_radar_core_test`: Tüm çekirdek birim testleri + 24 saatlik (2.880 döngü) simüle soak testi **PASS**.
- `air_radar_qml_smoke_test`: Harita, Retro Radar, Detay Paneli, filtreler, izleme listesi, acil durum ve özel karo kontrolleri sıfır QML uyarısı ile **PASS**.
- Paketleme: Root'suz `makepkg --clean --force` + `scripts/build-local-repo.sh` ile `zethropol-local` deposunda `zethropol-air-radar 0.2.0-5` doğrulandı.
