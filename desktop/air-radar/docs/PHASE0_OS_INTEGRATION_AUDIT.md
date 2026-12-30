# Zethropol Air Radar — Faz 0: OS Entegrasyonu Öncesi Depo Denetimi

**Tarih:** 2026-12-15  
**Ana Depo:** `/home/Zevor/Zethropol-OS/`  
**İncelenen Uygulama:** `desktop/air-radar/`  
**Denetim Türü:** Salt-okunur depo denetimi (hiçbir kaynak/paket/depo dosyası değiştirilmedi)

---

## 1. İncelenen Depo Mimarisi
- **Uygulama Paketleri:** `/home/Zevor/Zethropol-OS/packages/` altında 37 adet `zethropol-*` paket dizini bulunur; her paket kendi `packages/<pkgname>/PKGBUILD` ve `packages/<pkgname>/.SRCINFO` dosyasına sahiptir.
- **Yerel Pacman Deposu:** `packages/repo/manifest.txt` (`<package-filename> <source-path-relative-to-repo-root>` biçiminde 30 kayıt) ve `scripts/build-local-repo.sh` (`zethropol-local` deposu; `repo-add`, `sha256sum`, root'suz `pacman` doğrulaması).
- **Kök Lisans Dosyası:** `/home/Zevor/Zethropol-OS/LICENSE` — **MIT License** (`Copyright (c) 2026 Zethropol`, satır 1–21).

---

## 2. Mevcut Paketleme Standardı
- **İsimlendirme ve Sürüm:** `zethropol-<uygulama>`, `pkgver=0.1.0`, `pkgrel=1`, `arch=('x86_64')`.
- **Kaynak Derleme Yöntemi:** Tüm `packages/zethropol-*/PKGBUILD` dosyaları kaynak koddan derleme yapar (önceden derlenmiş ikili paketleme kullanılmaz). Güncel depo standardı (`packages/zethropol-tv/PKGBUILD`, `packages/zethropol-zci-agent/PKGBUILD`) yerel depo ağacından (`${startdir}/../../desktop/<app>`, `source=()`, `sha256sums=()`) doğrudan ve tekrarlanabilir derleme yapar; `check()` içinde `QT_QPA_PLATFORM=offscreen` ile `ctest` çalıştırır.
- **`.SRCINFO` Üretimi:** `makepkg --printsrcinfo > .SRCINFO` ile üretilir ve `PKGBUILD` `pkgver`/`pkgrel` değerleriyle birebir eşlenir.
- **Lisans & Masaüstü Kuralları:**
  - Lisans: `install -Dm644 "${startdir}/../../LICENSE" "$pkgdir/usr/share/licenses/${pkgname}/LICENSE"`.
  - `.desktop`: `/usr/share/applications/org.zethropol.<app>.desktop`.
  - Simgeler: `/usr/share/icons/hicolor/{256x256,512x512}/apps/zethropol-<app>.png`.

---

## 3. Quick Launch ve Plasma Entegrasyon Bulguları
- **Keşif Mekanizması (`desktop/quick-launch/plugin/src/LauncherStore.cpp:185-186, 354`):**
  - `LauncherStore` doğrudan `/usr/share/applications` ve `/usr/local/share/applications` dizinlerindeki `*.desktop` dosyalarını tarar.
  - Air Radar'ın `org.zethropol.airradar.desktop` dosyası `/usr/share/applications/` altına kurulur (`Name=Zethropol Air Radar`, `Exec=/usr/bin/zethropol-air-radar`, `Icon=zethropol-air-radar`, `Categories=Utility;Network;Qt;`); bu nedenle **Quick Launch ve KDE Plasma Uygulama Menüsü için ek kod değişikliği gerekmeden doğrudan uyumludur**.
- **Simge Çözümleme:** `Icon=zethropol-air-radar` standart Freedesktop `hicolor` tema aramasıyla `/usr/share/icons/hicolor/256x256/apps/zethropol-air-radar.png` ve `512x512/apps/zethropol-air-radar.png` dosyalarını bulur.
- **Arka Plan Süreci & Ağ Politikası:** `desktop/air-radar/src/main.cpp` ve `AirRadarModel::~AirRadarModel()` incelendiğinde uygulama kapatıldığında tüm zamanlayıcılar (`m_pollTimer`, `m_staleTimer`) durdurulur ve `m_provider->cancel()` çağrılır; systemd servisi veya arka plan daemon'u yoktur.

---

## 4. Lisans ve Bağımlılık Sonuçları
- **Uygulama Lisansı:** Kök [LICENSE](file:///home/Zevor/Zethropol-OS/LICENSE) dosyası doğrulandı → **MIT License** (`Copyright (c) 2026 Zethropol`).
- **CMake & Çalışma Zamanı Bağımlılıkları (`desktop/air-radar/CMakeLists.txt`):**
  - Derleme (`makedepends`): `cmake`, `ninja`.
  - Çalışma zamanı (`depends`): `glibc`, `gcc-libs`, `qt6-base` (`Core`, `Gui`, `Network`, `Sql`), `qt6-declarative` (`Qml`, `Quick`, `QuickControls2`), `qt6-location` (`Location` + `osm`/`itemsoverlay` eklentileri), `qt6-positioning` (`Positioning`), `sqlite`, `hicolor-icon-theme`.
  - Üçüncü taraf lisansları: Qt 6 (LGPLv3/GPLv3), SQLite (Public Domain).
- **Veri & Harita Atıfları (`desktop/air-radar/qml/MapView.qml` & `FlightDetailPanel.qml`):**
  - Harita: `© OpenStreetMap contributors` (`MapView.qml` üzerinde görünür atıf + `copyrightsVisible: true`).
  - Uçuş verisi: `ADSB.lol` (`FlightDetailPanel.qml` üzerinde `Veri Kaynağı: ADSB.lol`).
  - **Önemli Dağıtım Notu:** `tile.openstreetmap.org` yüksek hacimli ticari dağıtım için OSM Tile Usage Policy kısıtlarına tabidir; v1 bireysel/masaüstü kullanımı için uygundur ancak yüksek ölçekli ticari dağıtımda kendi barındırılan tile sunucusuna geçiş gerekir.

---

## 5. Air Radar ile Depo Standardı Arasındaki Farklar
1. **Konum Farkı (Çift Paketleme Riski):** Mevcut `desktop/air-radar/packaging/arch/PKGBUILD` dosyası uygulama ağacı içindedir; Zethropol OS depo standardı ise `packages/zethropol-air-radar/PKGBUILD` + `.SRCINFO` konumunu kullanır. İki ayrı PKGBUILD tutulması sürüm/yol sapmasına yol açabilir.
2. **`.SRCINFO` ve `manifest.txt` Eksikliği:** `packages/zethropol-air-radar/` dizini, `.SRCINFO` dosyası ve `packages/repo/manifest.txt` kaydı henüz yoktur.
3. **Relatif Yol Farkı:** `desktop/air-radar/packaging/arch/PKGBUILD` içinde `cmake -S "${startdir}/../.."` ve `LICENSE` için `"${startdir}/../../../../LICENSE"` kullanılırken, `packages/zethropol-air-radar/PKGBUILD` içinde standart `"${startdir}/../../desktop/air-radar"` ve `"${startdir}/../../LICENSE"` kullanılmalıdır.

---

## 6. Faz 1 İçin Gerekli Dosyaların Kesin Listesi
1. `packages/zethropol-air-radar/PKGBUILD` (depo standardı yollarla)
2. `packages/zethropol-air-radar/.SRCINFO` (`makepkg --printsrcinfo` ile üretilmiş)
3. `packages/repo/manifest.txt` içine eklenecek tek satır:
   `zethropol-air-radar-0.1.0-1-x86_64.pkg.tar.zst packages/zethropol-air-radar/zethropol-air-radar-0.1.0-1-x86_64.pkg.tar.zst`

---

## 7. Riskler ve Önlemler
- **İki Farklı Paket Kaynağı Riski:** `packages/zethropol-air-radar/PKGBUILD` tek resmî Arch reçetesi yapılmalı; `desktop/air-radar/packaging/arch/PKGBUILD` Faz 1'de tek kaynakla hizalanmalı veya arşivlenmelidir.
- **Dosya Çakışması:** `/usr/bin/zethropol-air-radar`, `org.zethropol.airradar.desktop` ve `zethropol-air-radar.png` adları mevcut 37 paketin hiçbiriyle çakışmaz.
- **Mevcut Paketlere Etki:** `zethropol-air-radar` hiçbir `zethropol-*` paketine bağımlı değildir; diğer bileşenlere etkisi sıfırdır.

---

## 8. Önerilen Faz 1 Uygulama Sırası
1. `packages/zethropol-air-radar/PKGBUILD` ve `.SRCINFO` dosyalarını oluştur.
2. `packages/zethropol-air-radar/` içinde root'suz `makepkg --clean --force` çalıştır (`2/2` CTest dâhil).
3. `packages/repo/manifest.txt` dosyasına `zethropol-air-radar-0.1.0-1-x86_64.pkg.tar.zst` kaydını ekle ve `scripts/build-local-repo.sh` ile yerel depoyu güncelle.
4. `sudo pacman -U` canlı kurulum adımını tek durma noktasında kullanıcı onayına sun.

---

## 9. Karar
**Zethropol Air Radar v1 (`0.1.0-1`), Faz 1 OS paket deposu entegrasyonuna HAZIRDIR.**
