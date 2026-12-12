# Zethropol Device Center — Aşama 0: Mimari İnceleme ve Hata Analizi

**Tarih:** 2026-12-08  
**Kapsam:** `/home/Zevor/Zethropol-OS/desktop/device-center` ve `/home/Zevor/Zethropol-OS/packages/zethropol-device-center`  
**Tür:** Salt-okunur mimari denetim ve hata analizi (kod değişikliği yapılmamıştır)

---

## 1. Yönetici Özeti

Zethropol Device Center, Qt6 (6.5+) / QML / C++20 tabanlı, 14 C++ alt modülü, 26 QML bileşeni ve 17 QTest hedefinden oluşan yerel bir masaüstü uygulamasıdır. Çekirdek tasarım (transport-bağımsız `deviceId`, `TrustState`, `PermissionPolicy`, `SecurityAuditService`, atomik JSON kalıcılığı, aktif aktarım koruması ve tek aktif `View3D` GPU kuralı) güçlü ve tutarlıdır.

Ancak Android Agent geliştirilmeden önce çözülmesi veya netleştirilmesi gereken **kritik mimari eksikler ve entegrasyon hataları** doğrulanmıştır:

1. **Ağ/Protokol Katmanı Yokluğu (`AUD-01`, Kritik):** `Qt6::Network` CMake'de bağlı olmasına rağmen `src/` altında hiçbir TCP/UDP/TLS/WebSocket/HTTP sunucusu veya istemcisi yoktur. Tüm iletişim harici CLI araçları (`kdeconnect-cli`, `tailscale`, `adb`, `idevice_id`, `ideviceinfo`) üzerindendir.
2. **Kalıcı Cihaz Kimlik Anahtarı ve Ağ El Sıkışması Yokluğu (`AUD-02`, Kritik):** `PairingManager` yalnızca oturumluk (ephemeral) X25519 + HKDF-SHA256 + SAS uygular; kalıcı Ed25519/X.509 cihaz anahtarı ve ağ üzerinden el sıkışma aktarımı yoktur. Android Agent olmadan gerçek cihazlar `TrustState::Trusted` olamadığı için aktarım, uygulama, depolama, performans ve pano modülleri canlıda `AuthenticationFailed` ile reddedilir.
3. **Pano Eşitleme Somut Adaptörü Yok (`AUD-03`, Yüksek):** `IClipboardAdapter` arayüzü ve `ClipboardSyncManager` kodlanmıştır, ancak üretim kodunda hiçbir somut `IClipboardAdapter` uygulaması ve `registerAdapter()` çağrısı yoktur.
4. **Widget Sistemi Ana Ekranda Render Edilmiyor (`AUD-04`, Yüksek):** `WorkspaceWidgetFrame.qml` tüm proje genelinde 0 referansla yetimdir; `widgetManagerDialog` içindeki sıralama/gizleme işlemleri yalnızca JSON'u günceller, ana ekranda hiçbir etki oluşturmaz.
5. **Bildirim Dışa Aktarma Diske Yazmıyor (`AUD-05`, Yüksek):** `DeviceCenterController::exportNotifications()` yalnızca bellekte içerik döndürür; `NotificationExportDialog.qml` dosya yolu almadan ve diske yazmadan "Dışa aktarma hazır" mesajı gösterir.
6. **8 Kalıcı Ayar Çalışma Zamanında Tüketilmiyor (`AUD-06`, Orta):** Genel, tepsi gizli başlatma, aktarım ve tanılama günlüğü ayarları `app_settings.json` / `tray_settings.json` dosyalarına yazılır ama uygulama tarafından hiç okunmaz.

---

## 2. Mevcut Mimarinin Genel Görünümü

- **Derleme Sistemi (`desktop/device-center/CMakeLists.txt`):** CMake >= 3.20, C++20, `qt_standard_project_setup(REQUIRES 6.5)`.
- **Hedefler:** `zethropol_device_center_core` (statik kütüphane), `zethropol-device-center` (uygulama), `Zethropol.DeviceCenter` (QML modülü v1.0) ve 17 QTest hedefi.
- **Bağımlılıklar:** Zorunlu `Qt6::Core`, `DBus`, `Gui`, `Network`, `Qml`, `Quick`, `QuickControls2`, `OpenSSL::Crypto`; opsiyonel `Qt6::Quick3D` (`ZETHROPOL_HAS_QUICK3D`) ve `PkgConfig::QRENCODE` (`ZETHROPOL_HAS_QRENCODE`).
- **Başlangıç Yaşam Döngüsü (`src/main.cpp:20-66`):**
  1. `DeviceRegistry::reload()`
  2. `ConnectionManager` + 4 adaptör kaydı (`KdeConnectAdapter`, `TailscaleAdapter`, `AdbAdapter`, `IOSDiscoveryAdapter`)
  3. `DeviceCenterController(&registry, &connectionManager)` — tüm diğer servis/manager/model/bridge'leri kendi içinde oluşturur (`TransferManager` kurucuda 3 `CliTransferAdapter` kaydeder)
  4. `TrayController` (`offscreen`/`minimal` ortamda `NullTrayAdapter`, masaüstünde `StatusNotifierItemAdapter`)
  5. `QQmlApplicationEngine` + `QrCodeImageProvider("qr")` + `Main.qml` yüklemesi + `refreshRegisteredKdeConnectOnStartup()`
- **Kapanış Yaşam Döngüsü:** `Main.qml:onClosing` `minimizeToTrayOnClose` veya `hasActiveTransfers` kontrolü yapar; `aboutToQuit` -> `ConnectionManager::cancelAll()` ve `TrayController::shutdown()`.

---

## 3. Modül ve Servis Envanteri

- **C++ (`src/` — 14 alt modül + `main.cpp`, 118 dosya):**
  - `src/core/`: `DeviceTypes`, `DeviceStore`, `DeviceRegistry`, `PairingManager`, `PermissionPolicy`
  - `src/transports/`: `ConnectionState`, `IConnectionAdapter`, `IProcessRunner`, `SystemProcessRunner`, `ConnectionManager`, `KdeConnectAdapter`, `TailscaleAdapter`, `AdbAdapter`, `IOSDiscoveryAdapter`
  - `src/transfer/`: `TransferTypes`, `ITransferAdapter`, `CliTransferAdapter`, `TransferManager`
  - `src/notifications/`: `NotificationTypes`, `NotificationStore`, `NotificationHistory`, `NotificationGrouper`, `NotificationPolicy`, `NotificationService`, `NotificationModel`, `NotificationToastModel`, `NotificationBridge`
  - `src/apps/`: `AppTypes`, `IAppManagementAdapter`, `AdbAppManagementAdapter`, `IOSAppManagementAdapter`, `AppManager`
  - `src/storage/`: `StorageTypes`, `IStorageAdapter`, `AndroidStorageAdapter`, `IOSStorageAdapter`, `StorageManager`
  - `src/performance/`: `PerformanceTypes`, `IPerformanceAdapter`, `AndroidPerformanceAdapter`, `IOSPerformanceAdapter`, `PerformanceAnalyzer`, `PerformanceManager`
  - `src/clipboard/`: `ClipboardTypes`, `IClipboardAdapter`, `ClipboardSyncManager`
  - `src/security/`: `SecurityAuditService`
  - `src/history/`: `ActivityHistoryTypes`, `ActivityHistoryStore`, `ActivityHistoryService`, `ActivityHistoryModel`, `ActivityHistoryBridge`
  - `src/settings/`: `AppSettingsTypes`, `AppSettingsStore`, `SettingsService`
  - `src/tray/`: `TrayTypes`, `ITrayAdapter`, `NullTrayAdapter`, `StatusNotifierItemAdapter`, `TraySettingsStore`, `TrayController`
  - `src/workspace/`: `WorkspaceLayoutTypes`, `WorkspaceLayoutEngine`, `WorkspaceLayoutStore`, `WorkspaceLayoutModel`
  - `src/ui/`: `DeviceCenterController`, `DeviceListModel`, `QrCodeImageProvider`
- **QML (`qml/` — 26 bileşen):** `Main.qml`, `ZethropolButton.qml`, `WorkspaceWidgetFrame.qml` (kullanılmıyor), `DeviceCard.qml`, `Device3DScene.qml`, `Device3DViewport.qml`, `DeviceInteractionCenter.qml`, `InteractionDeviceCard.qml`, `InteractionDeviceWorkspace.qml`, `PairingDialog.qml`, `TransferWindow.qml`, `FileSharingPanel.qml`, `ClipboardSyncPanel.qml`, `AppLibraryDialog.qml`, `StorageOverviewDialog.qml`, `PerformanceDialog.qml`, `NotificationCenterDialog.qml`, `NotificationExportDialog.qml`, `NotificationToastOverlay.qml`, `UnifiedNotificationsPanel.qml`, `SecurityCenterView.qml`, `SecurityEventDetailDialog.qml`, `ActivityHistoryView.qml`, `ActivityDetailDialog.qml`, `ActivityExportDialog.qml`, `SettingsView.qml`.

---

## 4. Gerçek Çağrı Zincirleri ve Veri Akışları

1. **Cihaz Keşfi:** `Main.qml:scanButton` -> `DeviceCenterController::discoverAll()` -> `ConnectionManager::discoverAll()` -> `IConnectionAdapter::startDiscovery()` -> `SystemProcessRunner::runAsync()` (CLI) -> `ConnectionManager::onAdapterDiscoveryFinished()` -> `DeviceListModel::refresh()`.
   - *Doğrulanan KDE Connect akışı:* `KdeConnectAdapter` D-Bus kullanmaz, yalnızca `kdeconnect-cli --list-devices` çıktısını ayrıştırır. Stage 13 canlı doğrulamasında `LAN ile <IP> üzerinde (eşleşmiş ve ulaşılabilir)` biçimi düzeltilerek 2 gerçek cihazın çevrimiçi algılanması sağlanmıştır.
2. **Dosya Aktarımı:** `FileSharingPanel.qml` / `TransferWindow.qml` -> `DeviceCenterController::enqueue*Transfer()` -> `TransferManager::enqueueFileTransfer()` (Trust + İzin + Symlink/Path doğrulama) -> `processQueue()` -> `CliTransferAdapter::startSend()` (`kdeconnect-cli --share` / `tailscale file cp` / `adb push`).
3. **Uygulama / Depolama / Performans:** İlgili dialog -> `DeviceCenterController` -> `AppManager` / `StorageManager` / `PerformanceManager` (`QHash<DevicePlatform, I*Adapter*>`) -> `AdbAppManagementAdapter` / `AndroidStorageAdapter` / `AndroidPerformanceAdapter` (`adb shell ...`) veya iOS adaptörleri (`ideviceinfo`).
4. **Bildirimler & Geçmiş:** `NotificationBridge` / `ActivityHistoryBridge` -> `NotificationService` / `ActivityHistoryService` -> atomik `QSaveFile` JSON depoları -> `NotificationModel` / `NotificationToastModel` / `ActivityHistoryModel`.

---

## 5. Doğrulanmış Mimari Hatalar

- **AUD-01 (Kritik — Mimari Hata / Eksik Altyapı):** `Qt6::Network` bağlı olmasına rağmen ağ/protokol katmanı (TLS/TCP/WebSocket) yoktur; Device Center Android Agent ile doğrudan haberleşemez.
- **AUD-04 (Yüksek — Entegrasyon Hatası):** `WorkspaceWidgetFrame.qml` hiçbir ekranda örneklendirilmemiştir (`Main.qml` yalnızca `workspaceModel.viewMode` kullanır).
- **AUD-07 (Orta — Mimari Hata):** `AppManager`, `StorageManager` ve `PerformanceManager` adaptörleri `QHash<DevicePlatform, ...>` olarak tekil tutar (`AppManager.h:74`, `StorageManager.h:56`, `PerformanceManager.h:57`). Android için hem ADB hem Android Agent adaptörünün eşzamanlı ve kullanıcı tercihine saygılı yönetimi mevcut kayıt yapısıyla doğrudan desteklenmez.
- **AUD-08 (Orta — Mimari Hata / Çalışma Zamanı):** `TransferManager::processQueue()` (`TransferManager.cpp:258`) tüm dosya aktarımlarına sabit `60000 ms` timeout uygular; büyük dosyalarda kesilme riski oluşturur.

---

## 6. Eksik Implementasyonlar

- **AUD-02 (Kritik — Eksik Implementasyon):** Kalıcı cihaz kimlik anahtarı (Ed25519/X.509) ve ağ üzerinden eşleştirme el sıkışması yok; gerçek cihazlar `Trusted` olamıyor.
- **AUD-03 (Yüksek — Eksik Implementasyon):** `IClipboardAdapter` için somut implementasyon ve `ClipboardSyncManager::registerAdapter()` çağrısı yok.
- **AUD-05 (Yüksek — Eksik Implementasyon):** `DeviceCenterController::exportNotifications()` (`DeviceCenterController.cpp:1175-1204`) ve `NotificationExportDialog.qml:126-139` diske dosya yazmıyor.
- **AUD-06 (Orta — Eksik Implementasyon):** 8 ayar (`defaultWorkspaceTab`, `historyDefaultViewMode`, `rememberWindowSize`, `startMinimizedToTray`, `defaultDownloadDir`, `alwaysConfirmOverwrite`, `showTransferWindowOnEnqueue`, `diagnosticsLoggingEnabled`) kaydediliyor ama çalışma zamanında okunmuyor.
- **AUD-09 (Orta — Eksik Implementasyon):** `ITransferAdapter` gerçek zamanlı ilerleme/hız callback'i, chunked resume ve SHA-256 bütünlük doğrulaması içermiyor.
- **AUD-10 (Orta — Eksik Implementasyon):** `NotificationGrouper` olayları gruplar ama uzak Android bildirim ID'sine dayalı strict dedup/güncelleme/kaldırma (`remoteNotificationKey`) yoktur.
- **AUD-11 (Düşük — Eksik Implementasyon):** Uzaktan kontrol (`RemoteInput`, `ScreenMirroring`) için `PermissionPolicy` enumları var ancak servis/adaptör modülü yok (bilinçli olarak devre dışı).

---

## 7. Güvenlik Değerlendirmesi

- **Güçlü Yönler:**
  - `TrustState` (`Untrusted`, `PendingPairing`, `Trusted`, `Revoked`) ve `PermissionPolicy` (varsayılan tüm izinler `false`) servis sınırlarında tutarlı uygulanır.
  - `PairingManager` OpenSSL `EVP` X25519 + `HKDF-SHA256` + 6 haneli SAS + `HMAC-SHA256` + `CRYPTO_memcmp` + anti-replay + hız sınırlama + `OPENSSL_cleanse` kullanır.
  - KDE Connect eşleştirmesi `UserConfirmed` + `Untrusted` olarak ayrılır; Zethropol `Trusted` statüsü yerine geçmez.
  - Tailscale yalnızca ağ katmanı keşfi/ulaşılabilirliği sağlar; tek başına cihaz kimlik doğrulaması sayılmaz.
  - `TransferManager` symlink reddi, `..` traversal engeli, `canonicalFilePath()` ve aktif aktarım sırasında transport kilidi uygular.
  - `security_events.json` normal bildirim/geçmiş temizliğinden izoledir.
- **Tespit Edilen Güvenlik Riskleri:**
  - **AUD-12 (Yüksek — Güvenlik Riski):** `PairingManager::verifyManualCode()` (`PairingManager.cpp:187-189, 394-412`) gerçek bir PAKE (SPAKE2/SRP) değildir; manuel kodu doğrudan HKDF IKM'ye ekler ve yerel karşılaştırır. Ağ üzerinden taşınırsa MITM/offline brute-force riski doğurur.
  - **AUD-05 Yan Etkisi (Orta — Güvenlik/Denetim Riski):** `NotificationExportDialog` dosya yazmadan "Dışa aktarma hazır" göstererek kullanıcıyı güvenlik günlüğünün yedeklendiğine yanıltabilir.

---

## 8. UI ve Servis Entegrasyon Değerlendirmesi

- **Çalışanlar:** Üst navigasyon, `Otomatik`/`Ayrıntılı`/`Kompakt` görünüm modları (Stage 13'te adaptif ve ayrıştırılmış hâle getirildi), `DeviceInteractionCenter` adaptif 1/2/3 sütun düzeni, `SecurityCenterView`, `ActivityHistoryView` (ve `ActivityExportDialog` `QSaveFile` ile diske yazar), `NotificationToastOverlay`.
- **Entegrasyon Hataları:**
  - **AUD-04 (Yüksek):** `WorkspaceWidgetFrame.qml` ana ekrana bağlı değil.
  - **AUD-13 (Orta — Entegrasyon Hatası):** `Main.qml:1155-1165` `navigationRequested` sinyali yalnızca `transfers`, `notifications`, `security` ekranlarını işliyor; `device`, `apps`, `storage`, `performance` no-op.
  - **AUD-14 (Orta — Entegrasyon Hatası):** `TrayController::openDeviceDetailRequested` sinyali `Main.qml` `Connections { target: root.tray }` bloğunda bağlı değil; başka sekmedeyken tepsiden cihaza tıklanınca Cihazlar sekmesine geçmiyor.
  - **AUD-15 (Düşük — Çalışma Zamanı Hatası):** `TransferWindow.qml:76-88` `DropArea` içinde `replace("file://","")` kullanıyor, `decodeURIComponent` yapmadığı için boşluklu dosya adlarında `%20` kalabilir.

---

## 9. Kalıcı Veri ve Ayar Değerlendirmesi

- **Depolar:** `DeviceStore` (şema v3), `WorkspaceLayoutStore` (v1), `AppSettingsStore` (v1), `TraySettingsStore` (v1), `NotificationStore` (normal + güvenlik ayrı dosyalar), `ActivityHistoryStore` (v1), `transfers.json`.
- **Veri Koruma:** Tüm depolar `QSaveFile` / atomik yazım kullanır; bozuk veya daha yeni şema sürümlerinde üzerine yazma koruması (`isProtectedDueToError()` / `m_corruptOrUnsupportedFile`) mevcuttur.
- **Sorun:** Yukarıdaki `AUD-06` kapsamında 8 ayar diske doğru yazılmasına rağmen çalışma zamanında tüketilmemektedir.

---

## 10. Gerçek Cihaz Doğrulama Durumu

- **Statik Kod + 17 QTest (Offscreen/Mock):** 17/17 test geçmektedir (`ctest --test-dir desktop/device-center/build --output-on-failure`). Bu sonuç yalnızca birim/entegrasyon mantığını ve offscreen QML yüklemesini kanıtlar; gerçek cihaz davranışını kanıtlamaz.
- **Gerçek Sistemde Doğrulananlar (Stage 13):** `kdeconnect-cli -l` Türkçe/İngilizce çıktılarının ayrıştırılması ve 2 gerçek cihazın (`AGS3K-W09`, `Galaxy A04s`) çevrimiçi algılanması.
- **Doğrulama Bekleyenler (`AUD-16`, Orta — Doğrulama Eksikliği):**
  - Canlı KDE Plasma Wayland oturumunda `StatusNotifierItemAdapter` + `DBusMenu` tepsi ikonu ve menü aksiyonları.
  - Donanım ivmelenmeli QtQuick3D `Device3DViewport` davranışı.
  - Gerçek Android cihazda `Trusted` eşleştirme sonrası ADB (Uygulama, Depolama, Performans) ve `CliTransferAdapter` (KDE Connect / Tailscale / ADB) aktarımları.
- **Paketleme Notu (`AUD-17`, Düşük — Paketleme Eksikliği):** `packages/zethropol-device-center/PKGBUILD` içinde `qrencode` (`libqrencode`), `qt6-quick3d` ve `libimobiledevice` `depends`/`optdepends` olarak tanımlı değildir.

---

## 11. Android Agent Entegrasyon Gereksinimleri

1. **Sorumluluk Ayrımı:**
   - *Device Center (Linux):* Oturum orkestrasyonu, güven/izin politikası, UI, geçmiş/denetim günlüğü, yerel dosya ve aktarım kuyruğu yönetimi.
   - *Android Agent (Kotlin + Android SDK):* Android Keystore tabanlı kalıcı cihaz anahtarı, QR tarama (`zethropol-pair://v1`), Foreground Service bağlantısı, `NotificationListenerService`, `PackageInstaller` APK kurulumu, depolama/telemetri/pano erişimi.
2. **Protokol ve Güvenlik:**
   - LAN ve Tailscale üzerinde **aynı** sürümlenebilir protokol (TLS 1.3 + karşılıklı kalıcı anahtar/sertifika pinleme + uzunluk-önekli JSON/binary çerçeveleme).
   - İlk eşleştirme: `zethropol-pair://v1` QR + X25519 + SAS + kalıcı Ed25519/X.509 kimlik değişimi. Manuel kod kullanılacaksa gerçek PAKE (SPAKE2) veya TLS+SAS zorunlu olmalıdır.
   - Kullanıcı onayı olmadan hassas işlem (`FileTransfer`, `AppManagement`, `StorageDelete`, `ClipboardSync`, `RemoteInput`) yapılamaz.
3. **Android Sürüm ve OEM Uyumluluğu:**
   - Hedef: Android 10 (API 29) ve üzeri.
   - Android 11–12: Scoped Storage (`MANAGE_EXTERNAL_STORAGE` kısıtları), arka plan konum/Wi-Fi kısıtları.
   - Android 13–15: `POST_NOTIFICATIONS` çalışma zamanı izni, Foreground Service tipleri (`connectedDevice` / `dataSync`), kısıtlı ayarlar (sideloaded APK'lar için `NotificationListenerService` / `AccessibilityService` kilidi).
   - Android 16+: Daha sıkı arka plan ve foreground service politikaları.
   - Huawei EMUI & Samsung One UI: Agresif pil optimizasyonu (App Launch / Sleeping Apps) için kullanıcıya açık pil istisnası yönlendirmesi gerekir.

---

## 12. Risk ve Öncelik Matrisi

- **Kritik:** `AUD-01` (Ağ/protokol katmanı yokluğu), `AUD-02` (Kalıcı cihaz anahtarı ve ağ eşleştirmesi yokluğu).
- **Yüksek:** `AUD-03` (`IClipboardAdapter` yok), `AUD-04` (`WorkspaceWidgetFrame` yetim), `AUD-05` (`NotificationExportDialog` diske yazmıyor), `AUD-12` (Manuel kod PAKE değil).
- **Orta:** `AUD-06` (8 ayar tüketilmiyor), `AUD-07` (`DevicePlatform` tek adaptör kısıtı), `AUD-08` (60s sabit transfer timeout), `AUD-09` (Transfer ilerleme/resume/SHA-256), `AUD-10` (Bildirim strict dedup), `AUD-13` (`navigationRequested` 4 eksik ekran), `AUD-14` (`openDeviceDetailRequested` bağlı değil), `AUD-16` (Canlı Plasma SNI/3D doğrulaması).
- **Düşük:** `AUD-11` (Uzaktan kontrol modülü yok — bilinçli kısıt), `AUD-15` (`TransferWindow` URL decode), `AUD-17` (`PKGBUILD` opsiyonel bağımlılıklar).

---

## 13. Düzeltilmesi Gereken Mevcut Mimari Konular

Android Agent'a geçmeden önce (veya Aşama 1 ile paralel) şu mevcut Device Center hataları kapatılmalıdır:
1. `NotificationExportDialog` + `DeviceCenterController::exportNotifications()` -> `QSaveFile` ile gerçek disk yazımı (`AUD-05`).
2. `WorkspaceWidgetFrame.qml` kararının netleştirilmesi (ana ekrana bağlama veya widget yöneticisi kapsamını dürüstleştirme) (`AUD-04`).
3. `Main.qml` eksik sinyal bağlantıları (`navigationRequested` 4 ekran + `tray.openDeviceDetailRequested`) ve `TransferWindow` `decodeURIComponent` (`AUD-13`, `AUD-14`, `AUD-15`).
4. Kaydedilip tüketilmeyen 8 ayarın çalışma zamanına bağlanması (`AUD-06`).
5. `AppManager`/`StorageManager`/`PerformanceManager` için transport-farkındalıklı Android adaptör yönlendirmesi (`AUD-07`).

---

## 14. Önerilen Hedef Mimari İlkeleri

1. Mevcut Qt6/QML/C++ çekirdek ve güvenlik sınırları (`TrustState`, `PermissionPolicy`, `autoSwitchTransport=false`) aynen korunur.
2. KDE Connect yalnızca mevcut sistem servisi üzerinden kullanılır; ikinci daemon başlatılmaz ve Zethropol güveninin yerine geçmez.
3. LAN ve Tailscale aynı TLS 1.3 + çerçeveli Zethropol Agent protokolünü kullanır.
4. Yetenek izolasyonu: Bir yeteneğin (ör. bildirim veya pano) hata vermesi diğerlerini etkilemez.
5. iOS adaptörleri Android Agent'tan tamamen bağımsız kalır.

---

## 15. Açık Konular ve Henüz Kanıtlanamayan Noktalar

- Canlı KDE Plasma Wayland oturumunda `StatusNotifierItemAdapter` + `DBusMenu` ve donanım ivmelenmeli QtQuick3D davranışı henüz canlı test edilmemiştir.
- Gerçek `Trusted` Android cihaz üzerinde `CliTransferAdapter` ve ADB tabanlı `AppManager`/`StorageManager`/`PerformanceManager` uçtan uca akışları henüz canlı doğrulanmamıştır.
- `WorkspaceWidgetFrame.qml`'in Cihazlar sekmesine mi yoksa ayrı bir özet paneline mi yerleştirileceği ürün kararı olarak netleştirilmelidir.

---

## 16. Sonuç ve Önerilen Sonraki Adım

Device Center'ın çekirdek mimarisi, güvenlik modeli ve 17 QTest altyapısı sağlamdır. Sonraki adım olarak:
1. Önce mevcut Device Center'daki yüksek öncelikli entegrasyon hatalarının (`AUD-04`, `AUD-05`, `AUD-06`, `AUD-13`, `AUD-14`, `AUD-15`) küçük ve kontrollü bir düzeltme turuyla kapatılması,
2. Ardından **Aşama 1** kapsamında Zethropol Agent protokol/güvenlik sözleşmesinin (TLS 1.3 + kalıcı kimlik anahtarı + `zethropol-pair://v1` ağ el sıkışması) kesinleştirilmesi önerilir.

---

## Tablo A — Mevcut Durum

| Modül | Mevcut Durum | Doğrulanmış İşlevler | Hatalar / Eksikler | Android Agent Bağımlılığı |
|---|---|---|---|---|
| `core/` (`DeviceRegistry`, `PairingManager`, `PermissionPolicy`) | Sağlam temel | Atomik v3 JSON, X25519+HKDF+SAS, anti-replay, izin politikası | Kalıcı cihaz anahtarı yok (`AUD-02`); manuel kod PAKE değil (`AUD-12`) | Yüksek (ağ el sıkışması ve `Trusted` geçişi için) |
| `transports/` (`ConnectionManager`, 4 CLI adaptörü) | Çalışıyor (CLI) | KDE Connect (canlı doğrulandı), Tailscale, ADB, iOS keşfi; backoff, transport kilidi | Ağ/protokol katmanı yok (`AUD-01`) | Yüksek (ortak LAN/Tailscale Agent adaptörü) |
| `transfer/` (`TransferManager`, `CliTransferAdapter`) | Kısmen çalışıyor | FIFO kuyruk, yol/symlink güvenliği, `transfers.json`, iptal | Sabit 60s timeout (`AUD-08`); ilerleme/resume/SHA-256 yok (`AUD-09`); `Trusted` blokajı | Yüksek (chunked + resume + SHA-256) |
| `notifications/` | Çalışıyor (yerel) | Gruplama, toast, profiller, ayrı güvenlik günlüğü | Export diske yazmıyor (`AUD-05`); strict dedup yok (`AUD-10`); 4 nav aksiyonu eksik (`AUD-13`) | Orta (Android bildirim aktarımı) |
| `clipboard/` | İşlevsiz | Arayüz, echo/çakışma mantığı (birim testli) | Somut `IClipboardAdapter` yok (`AUD-03`) | Yüksek (ilk somut adaptör) |
| `apps/`, `storage/`, `performance/` | Kısmen çalışıyor (ADB) | ADB ayrıştırma, güvenlik kontrolleri, onay dialogları | Tek `DevicePlatform` adaptör kısıtı (`AUD-07`); `Trusted` blokajı | Orta (kablosuz Agent adaptörleri) |
| `security/`, `history/` | Çalışıyor | Denetim kaydı, `ActivityExportDialog` `QSaveFile`, filtreler | `ActivityHistoryView` varsayılan görünüm ayarını okumuyor (`AUD-06`) | Düşük |
| `settings/`, `tray/`, `workspace/` | Kısmen çalışıyor | Kalıcılık, görünüm modları (`Auto`/`Detailed`/`Compact`), SNI kodu | 8 ayar tüketilmiyor (`AUD-06`); `WorkspaceWidgetFrame` yetim (`AUD-04`); `openDeviceDetailRequested` eksik (`AUD-14`) | Düşük |
| `packages/zethropol-device-center` | Hazır (eksik optdepends) | Ninja build + offscreen CTest | `qrencode`, `qt6-quick3d`, `libimobiledevice` eksik (`AUD-17`) | Yok |

---

## Tablo B — Öncelikli Bulgular

| ID | Bulgu | Sınıf | Önem | Kanıt | Önerilen Çözüm |
|---|---|---|---|---|---|
| AUD-01 | Ağ/protokol katmanı (TLS/TCP/WS) yok | Mimari Hata | Kritik | `CMakeLists.txt`, `src/` (0 `QTcp*`/`QSsl*`/`QWebSocket*` kullanımı) | Aşama 1'de `src/agent/` altında ortak TLS 1.3 çerçeveli protokol katmanı ekle |
| AUD-02 | Kalıcı cihaz anahtarı ve ağ eşleştirmesi yok (`Trusted` blokajı) | Eksik Implementasyon | Kritik | `src/core/PairingManager.cpp`, `src/ui/DeviceCenterController.cpp:1672` | Kalıcı Ed25519/X.509 cihaz anahtarı + ağ üzerinden X25519/SAS el sıkışması |
| AUD-03 | Somut `IClipboardAdapter` yok | Eksik Implementasyon | Yüksek | `src/clipboard/IClipboardAdapter.h`, `ClipboardSyncManager.cpp` | Android Agent üzerinden ilk somut `IClipboardAdapter` gerçeklemesi |
| AUD-04 | `WorkspaceWidgetFrame.qml` ana ekranda render edilmiyor | Entegrasyon Hatası | Yüksek | `qml/WorkspaceWidgetFrame.qml` (0 referans), `qml/Main.qml:898-1007` | Widget'ları ana ekrana bağla veya yönetici kapsamını netleştir |
| AUD-05 | Bildirim dışa aktarma diske dosya yazmıyor | Eksik Implementasyon | Yüksek | `DeviceCenterController.cpp:1175-1204`, `qml/NotificationExportDialog.qml:126-139` | `ActivityExportDialog` gibi dosya yolu + `QSaveFile` yazımı ekle |
| AUD-12 | Manuel kod eşleştirmesi PAKE değil | Güvenlik Riski | Yüksek | `src/core/PairingManager.cpp:187-189, 394-412` | Ağ eşleştirmesinde SPAKE2/PAKE veya TLS+SAS zorunlu kıl |
| AUD-06 | 8 kalıcı ayar çalışma zamanında tüketilmiyor | Eksik Implementasyon | Orta | `qml/Main.qml:9-18`, `ActivityHistoryView.qml:10`, `SettingsService.cpp` | Açılışta ve aktarımda ilgili ayarları `SettingsService`/`TraySettingsStore`'dan oku |
| AUD-07 | `App`/`Storage`/`Performance` platform başına tek adaptör tutuyor | Mimari Hata | Orta | `AppManager.h:74`, `StorageManager.h:56`, `PerformanceManager.h:57` | Transport-farkındalıklı kompozit Android adaptör yönlendirmesi ekle |
| AUD-08 | `TransferManager` sabit `60000 ms` timeout kullanıyor | Mimari Hata | Orta | `src/transfer/TransferManager.cpp:258` | Aktivite/ilerleme tabanlı watchdog timeout'a geç |
| AUD-09 | Transfer ilerleme/hız, resume ve SHA-256 yok | Eksik Implementasyon | Orta | `src/transfer/ITransferAdapter.h`, `CliTransferAdapter.cpp` | `ITransferAdapter`'ı ilerleme/resume/SHA-256 için genişlet |
| AUD-10 | Bildirimlerde uzak ID tabanlı strict dedup yok | Eksik Implementasyon | Orta | `src/notifications/NotificationGrouper.cpp:21-98` | `remoteNotificationKey` ile dedup/güncelleme/kaldırma ekle |
| AUD-13 | `navigationRequested` 4 ekranı (`device`,`apps`,`storage`,`performance`) işlemiyor | Entegrasyon Hatası | Orta | `qml/Main.qml:1155-1165` | Eksik 4 ekran dalını `Main.qml`'de bağla |
| AUD-14 | `TrayController::openDeviceDetailRequested` `Main.qml`'de bağlı değil | Entegrasyon Hatası | Orta | `src/tray/TrayController.cpp:202-209`, `qml/Main.qml:1168-1192` | `Connections { target: root.tray }` içine işleyici ekle |
| AUD-16 | Canlı Plasma SNI/3D ve gerçek `Trusted` Android testi yapılmadı | Doğrulama Eksikliği | Orta | `tests/` (offscreen/mock) | Canlı Plasma ve gerçek Android cihaz doğrulama listesi uygula |
| AUD-15 | `TransferWindow` `DropArea` URL decode eksik (`%20`) | Çalışma Zamanı Hatası | Düşük | `qml/TransferWindow.qml:76-88` | `decodeURIComponent(urlStr.slice(7))` kullan |
| AUD-17 | `PKGBUILD` içinde `qrencode`/`qt6-quick3d`/`libimobiledevice` yok | Eksik Implementasyon | Düşük | `packages/zethropol-device-center/PKGBUILD:8-23` | `optdepends` (veya `depends`) listesine ekle |
