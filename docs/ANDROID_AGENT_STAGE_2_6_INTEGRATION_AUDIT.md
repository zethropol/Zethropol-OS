# Zethropol Android Agent — Aşama 2.6 Entegrasyon Bütünlüğü ve Güvenlik Denetimi

**Tarih:** 2026-12-12  
**Kapsam:** Zethropol Android Agent (`0.2.8-stage2.5.11.3`, `versionCode = 10`) ↔ Linux Device Center (`desktop/device-center`)  
**Çalışma Modu:** Salt okunur teknik denetim ve mevcut otomatik test doğrulaması (hiçbir kaynak kod değiştirilmedi, yeni APK üretilmedi, commit/push yapılmadı).  
**Kapsam Dışı:** Huawei MatePad T10s, iOS, canlı cihaz testleri.

---

## 1. Genel Değerlendirme

Android Agent ile Linux Device Center arasındaki çekirdek güvenlik ve aktarım altyapısı (TLS 1.3 + sertifika pinleme, P-256 cihaz kimliği, QR + SAS eşleştirme, iki yönlü dosya aktarımı `0x01`, cihaz bilgisi telemetrisi `0x04` ve Android → Linux bildirim aktarımı `0x02`) tek bir ortak Protobuf şema kaynağından (`proto/*.proto`) beslenmekte ve tüm mevcut otomatik testlerden (`Linux CTest 18/18`, `Android Gradle 60/60 task`) başarıyla geçmektedir.

Bununla birlikte, bu salt okunur denetimde **üretim kalitesinde çoklu cihaz eşzamanlı oturumu**, **çalışma zamanı capability yeniden açma tutarlılığı**, **Android güven iptali düğmesinin kalıcılığı** ve **protokol katmanı tekrar (replay) / alan doğrulaması** bakımından giderilmesi gereken **7 somut bulgu** (`2 YÜKSEK`, `3 ORTA`, `2 DÜŞÜK`) tespit edilmiştir. Kritik (KRİTİK) seviyede gizli anahtar sızıntısı, kimlik doğrulama atlatması veya dosya aktarımı güvenlik kilidi ihlali bulunmamıştır.

---

## 2. Protokol Uyumluluk Tablosu

Android (`android/zethropol-agent/protocol`) ve Linux (`desktop/device-center/CMakeLists.txt`) aynı kök dizindeki `proto/` dosyalarını doğrudan derlemektedir; şema ayrışması (drift) yoktur.

| Bileşen / Alan | Protobuf Tanımı | Android Uygulaması | Linux Uygulaması | Durum |
|---|---|---|---|---|
| `PairingEnvelope` (1–4) | `protocol_version=1`, `session_id`, `client_msg_id`, `server_msg_id` (`reserved 5..9`) | `PersistentConnectionManager.kt`, `AndroidTransferEngine.kt`, `DeviceInfoCollector.kt`, `NotificationForwardingManager.kt` (`nextClientMsgId()`) | `AgentWireDispatcher::onBinaryFrame()` (`in.protocol_version() == 1`, `server_msg_id == 0`, `client_msg_id != 0`) | **UYUMLU** (Not: post-auth `client_msg_id` monotonluk kontrolü eksik — bkz. Bulgu B-4) |
| Pairing (10–25) | `PairHello`..`PairFinalizedAck`, `CertRotationNotice`/`Chain`, `PairAbort` | `AndroidPairingController.kt`, `PairingStateMachine.kt` | `AgentWireDispatcher::onBinaryFrame()`, `AgentProtocolSession.cpp` | **UYUMLU** |
| Session (26–29) | `SessionHello`, `SessionHelloAck`, `SessionAuth`, `SessionAuthAck` | `PersistentConnectionManager.kt`, `DeviceSessionManager.kt` | `AgentWireDispatcher::sendSessionHello()`, `AgentProtocolSession::verifyClientSessionAuth()` | **UYUMLU** (Not: tekil `m_activeConnSessionId` — bkz. Bulgu B-1) |
| Authorization (30–32) | `AuthReadyRequest (30)`, `AuthReadyAck (31)`, `CapabilityRevokedNotice (32)` | `PersistentConnectionManager.kt`, `AuthorizationManager.kt` | `AgentWireDispatcher::onBinaryFrame()`, `AgentProtocolSession::handleAuthReadyRequest()` | **KISMİ UYUM** (`AuthReadyAck` `responder_device_id`/`peer_device_id` Linux'ta doldurulmuyor; bkz. Bulgu B-5) |
| `TransferEnvelope` (35) | `proto/zethropol_agent_transfer_v1.proto` (64 KiB chunk, 128 KiB max wire frame) | `AndroidTransferEngine.kt`, `TransferProtocolValidator.kt` | `AgentTransferSession.cpp`, `AgentWireDispatcher.cpp` | **UYUMLU** |
| `DeviceInfoEnvelope` (36) | `proto/zethropol_agent_events_v1.proto` (`DeviceInfoSnapshot`, `DeviceInfoRequest`) | `DeviceInfoCollector.kt`, `AgentForegroundService.kt` | `AgentWireDispatcher.cpp`, `DeviceCenterController.cpp` | **UYUMLU** |
| `NotificationEnvelope` (37) | `proto/zethropol_agent_events_v1.proto` (`AndroidNotificationEvent`, `POSTED`/`UPDATED`/`REMOVED`) | `NotificationForwardingManager.kt`, `AgentNotificationListenerService.kt` | `AgentWireDispatcher.cpp`, `DeviceCenterController.cpp`, `NotificationService.cpp` | **UYUMLU** |

- Mevcut `1–35` alan numaraları değiştirilmemiş ve yeniden kullanılmamıştır.
- `reserved` aralıkları (`5..9`, `11..15` vb.) korunmuştur.

---

## 3. Capability ve İzin Denetimi

Merkezi sabitler Android (`AgentCapabilities.kt`) ve Linux (`AgentProtocolSession.h`) tarafında birebir örtüşmektedir:

| Capability | Bit | Android Room Kalıcılığı | Linux `DeviceRegistry` | Çalışma Zamanı Senkronizasyonu | Bağımsızlık / İzolasyon |
|---|---:|---|---|---|---|
| `FILE_TRANSFER` | `0x01` | `CapabilityPolicy` (`androidToDesktopMask`, `desktopToAndroidMask` ayrı) | `DevicePermissionSet::fileTransfer` (varsayılan `false`) | Receiver-decides modeli; Linux iptalinde yalnızca aktif inbound transfer `PERMISSION_DENIED` ile durur | Diğer bitleri etkilemez |
| `NOTIFICATIONS` | `0x02` | `androidToDesktopMask` + bağımsız sistem `NotificationListenerService` erişimi | `DevicePermissionSet::notifications` (varsayılan `false`) | Linux kapatınca `CapabilityRevokedNotice` gönderir; Android kapatınca anında durur | **DİKKAT:** Android'den kapatılıp tekrar açılınca Linux bellek içi maskesi geri yüklenmiyor (bkz. Bulgu B-2) |
| `DEVICE_INFO` | `0x04` | `androidToDesktopMask` | `DevicePermissionSet::deviceInfo` (varsayılan `false`) | Linux açıldığında `DeviceInfoRequest` ile taze snapshot ister | **DİKKAT:** Aynı `CapabilityRevokedNotice` bellek içi maske sorunu `0x04` için de geçerlidir (bkz. Bulgu B-2) |

- **Dosya aktarımı receiver-decides modeli:** Korunmaktadır. `TransferManager::enqueueFileTransfer()` içinde Android Agent (`receiverDecidesFileTransferPermission() == true`) için gönderici alıcı iznine takılmadan teklif gönderebilir; KDE Connect ve ADB davranışı etkilenmemiştir.
- **Trusted olmayan / geçersiz oturumlar:** `AgentWireDispatcher` alan 35, 36 ve 37 için `SocketSessionStage::Authenticated`, 16 baytlık `conn_session_id` (sabit zamanlı karşılaştırma) ve `AgentProtocolSession::hasActiveTrustedSession()` zorunlu kılmaktadır.

---

## 4. Güvenlik Bulguları

- **TLS 1.3 ve Sertifika Pinleme:** Linux `AgentTlsServer.cpp:222` (`QSsl::TlsV1_3`) ve Android `OkHttpTransportFactory.buildPinnedTls13Client(..., requireStrictExtensions = true)` ile zorunlu kılınmıştır.
- **Kalıcı P-256 Kimliği:** AndroidKeyStore (`AndroidKeystoreIdentityStore`) ve Linux `AgentIdentityStore` (`0600` izinleri, bozuk anahtarı üzerine yazmama koruması) doğrulanmıştır.
- **Log Sızıntı Taraması:** `android/zethropol-agent/app/src/main/kotlin/` içinde `Log.*`/`println` çağrısı **0**; `desktop/device-center/src/agent/`, `src/notifications/` ve `DeviceCenterController.cpp` içinde `qDebug`/`qInfo`/`qWarning`/`qCritical` çağrısı **0** olarak doğrulanmıştır. Hassas bildirim, QR sırrı veya özel anahtar loglanması bulunmamaktadır.
- **Bildirim Gizlilik Filtresi:** `NotificationPrivacyFilter` fail-closed çalışmaktadır; `SECRET` ve OTP/2FA/banka bildirimleri tamamen engellenir, `PRIVATE` bildirimlerde başlık ve metin maskelenir. Linux `DeviceCenterController.cpp` içinde derinlik savunması olarak `SECRET` yeniden reddedilir ve `PRIVATE` için `NotificationPrivacyClass::SecuritySensitive` uygulanır.
- **Dosya Aktarımı Bütünlüğü:** `.part` / `.part.meta`, SHA-256 doğrulaması, atomik `rename()` sonrası varlık/boyut/SHA-256 kontrolü ve `overwrite=false` varsayılanı korunmaktadır.
- **Bildirim Yönlerinin Bağımsızlığı:** `services/phone-bridge/src/` (Linux → Android) ile `desktop/device-center/src/agent/` (Android → Linux) arasında hiçbir ortak durum veya çapraz bağımlılık yoktur (`grep` ile doğrulandı).

---

## 5. Yaşam Döngüsü ve Bağlantı Yönetimi

- **Android Foreground Service:** `AgentForegroundService` (`START_STICKY`, `dataSync`) bağlantıyı Compose/Activity yaşam döngüsünden bağımsız tutar; `onDestroy()` sırasında broadcast receiver, `NetworkCallback`, `AgentNotificationListenerService.setBridge(null)`, `NotificationForwardingManager`, `DeviceInfoSyncManager`, `AndroidTransferEngine` ve `PersistentConnectionManager` sırayla kapatılır.
- **Sistem Bildirim Erişimi:** `MainActivity.kt` `Lifecycle.Event.ON_RESUME` ile `Settings.Secure` (`enabled_notification_listeners`) durumunu yeniden okur; sistem erişimi kaldırıldığında aktarım durur.
- **Bağlantı Kopması / Yeniden Bağlanma:** `PersistentConnectionManager::handleTransportClosedOrFailed()` oturumu ve `AuthorizationManager`'ı geçersiz kılar; `DeviceInfoSyncManager` ve `NotificationForwardingManager` eski oturum önbelleğini temizler. Linux `ConnectionManager::setAgentSessionDisconnected()` telemetriyi `isStale = true` (`[Son bilinen / çevrimdışı]`) olarak işaretler.
- **Eksiklik (bkz. Bulgu B-3):** Android `MainActivity.kt:797-808` üzerindeki *"Güveni İptal Et ve Eşleştirmeyi Kaldır"* düğmesi yalnızca yerel Compose durumunu sıfırlamakta, Room'daki `Trusted` kaydını veya arka plan servisini sonlandırmamaktadır.
- **Çoklu Cihaz Eşzamanlılığı (bkz. Bulgu B-1):** `AgentWireDispatcher` birden fazla `QWebSocket*` oturumunu ayrı tutsa da `AgentProtocolSession` tek bir `m_activeConnSessionId` sakladığı için iki Trusted cihazın **eşzamanlı** aktif oturumu birbirini geçersiz kılar. Ayrıca `DeviceCenterController` tek bir `AgentTransferSession` örneği kullandığı için eşzamanlı ikinci cihazın dosya aktarımı güvenli biçimde `CONCURRENT_LIMIT` ile reddedilir (izolasyon bozulmaz, ancak eşzamanlı çift transfer desteklenmez).

---

## 6. Regresyon Denetimi

| # | İşlev | Durum | Dayanak |
|---|---|---|---|
| 1 | QR ile eşleştirme | **KORUNDU** | `device_center_agent_test`, `pairing:test` |
| 2 | Kalıcı Trusted cihaz kimliği | **KORUNDU** | `AgentIdentityStore`, `RoomPairedDesktopRepository`, `DeviceRegistry` |
| 3 | TLS 1.3 bağlantısı ve pinleme | **KORUNDU** | `AgentTlsServer.cpp:222`, `transport:test` |
| 4 | İki yönlü dosya aktarımı (`0x01`) | **KORUNDU** | `device_center_transfer_test`, `:app:testDebugUnitTest` |
| 5 | Pause / Resume / Cancel | **KORUNDU** | `device_center_transfer_test`, `AndroidTransferEngine` testleri |
| 6 | SHA-256 bütünlük doğrulaması | **KORUNDU** | `AgentTransferSession::handleComplete()`, `AndroidTransferEngine` |
| 7 | Alıcı-kararlı dosya aktarım izni | **KORUNDU** | `TransferManager.cpp`, `AgentTransferSession.cpp`, `device_center_transfer_test` |
| 8 | Android → Linux bildirim aktarımı (`0x02`) | **KORUNDU** | `Stage25113NotificationForwardingTest`, `device_center_agent_test` |
| 9 | Linux → Android bildirim aktarımı | **KORUNDU** | `services/phone-bridge` tamamen izole |
| 10 | Bildirim güncelleme ve kaldırma | **KORUNDU** | `NotificationService::publishOrUpdateNormalByGroupingKey()`, `removeNormalByGroupingKey()` |
| 11 | Bildirim gizlilik filtresi (SECRET/PRIVATE/OTP) | **KORUNDU** | `NotificationPrivacyFilter`, `DeviceCenterController.cpp` |
| 12 | Cihaz bilgisi ve telemetri (`0x04`) | **KORUNDU** | `Stage25112DeviceInfoTest`, `device_center_agent_test` |
| 13 | Capability izinlerinin kalıcılığı | **KORUNDU** | Room `CapabilityPolicy` & Linux `DevicePermissionSet` |
| 14 | Çoklu cihaz izolasyonu | **KISMİ** | Tekil transfer/bildirim/telemetri izolasyonu geçiyor; eşzamanlı iki aktif oturumda `m_activeConnSessionId` çakışması mevcut (Bulgu B-1) |

---

## 7. Otomatik Test Sonuçları

Bu denetimde kaynak kod değiştirilmeden mevcut derleme ve test paketleri taze olarak çalıştırılmıştır:

- **Linux Device Center CMake Build** (`cmake --build desktop/device-center/build -j4`): **Başarılı** (`ninja: no work to do.`, 0 hata, 0 uyarı).
- **Linux CTest** (`ctest --test-dir desktop/device-center/build --output-on-failure`): **18/18 geçti (100%, 3.31 sn)**.
- **Android Gradle Unit Tests** (`gradlew testDebugUnitTest :core:test :protocol:test :security:test :authorization:test :pairing:test :transport:test --rerun-tasks`): **BUILD SUCCESSFUL (60/60 görev yürütüldü, 12 sn, 0 hata)**.
  - *Bilgilendirici derleme uyarıları:* `MainActivity.kt:162` (`LocalLifecycleOwner` deprecation) ve `CameraQrScannerView.kt:80` (`setTargetResolution` deprecation).
- **Mevcut APK Durumu:** Dokunulmadı (`android/zethropol-agent/app/build/outputs/apk/debug/app-debug.apk`, `0.2.8-stage2.5.11.3`, `versionCode = 10`, `31M`).

**Eksik Otomatik Test Alanları (yalnızca raporlandı, kod yazılmadı):**
1. İki Trusted Android cihazının Linux `AgentWireDispatcher` + `AgentProtocolSession` üzerinde **eşzamanlı** aktif `SessionAuth` oturumu açması testi.
2. Android tarafında bir iznin (`0x02` veya `0x04`) kapatılıp (`CapabilityRevokedNotice`) ardından yeniden açılması (`AuthReadyRequest`) sonrasında Linux'un `DeviceRegistry` iznine göre tekrar kabul etmesi testi.
3. Post-auth `DeviceInfoEnvelope.seq` / `NotificationEnvelope.seq` ve `client_msg_id` tekrar/geriye sarma (replay) reddi testi.
4. Android `MainActivity` "Güveni İptal Et" akışının Room + `AgentForegroundService` temizliği testi.

---

## 8. Tespit Edilen Sorunlar ve Önem Dereceleri

### [YÜKSEK] B-1 — `AgentProtocolSession` içinde tekil `m_activeConnSessionId` ve global `m_revokedMasks`
- **Konum:** `desktop/device-center/src/agent/AgentProtocolSession.cpp` (`verifyClientSessionAuth` s. 347–348, `invalidateConnectionSession` s. 354–360, `handleAuthReadyRequest` s. 372, `revokeCapability` s. 395–399, `hasActiveTrustedSession` s. 401–409, `canExecuteIncomingOperation` s. 411–425).
- **Bulgu:** `AgentWireDispatcher` birden fazla eşzamanlı `QWebSocket*` oturumunu `m_socketSessions` haritasında tutarken, `AgentProtocolSession` yalnızca tek bir `m_activeConnSessionId` ve peer'dan bağımsız tek bir `m_revokedMasks` haritası saklamaktadır. İkinci bir Trusted cihaz bağlandığında birinci cihazın `conn_session_id` değeri ezilmekte ve birinci cihazın tüm aktif işlemleri reddedilmektedir; ikinci cihaz koptuğunda oturum tamamen sıfırlanmaktadır.

### [YÜKSEK] B-2 — Android kaynaklı `CapabilityRevokedNotice` sonrası Linux bellek içi capability maskesinin geri dönmemesi
- **Konum:** `desktop/device-center/src/agent/AgentWireDispatcher.cpp` (`onBinaryFrame`, `kCapabilityRevokedNotice` s. 855–865) ve `AgentProtocolSession.cpp` (`handleAuthReadyRequest` s. 384–387).
- **Bulgu:** Android kullanıcısı Bildirim (`0x02`) veya Cihaz Bilgisi (`0x04`) iznini kapattığında gönderilen `CapabilityRevokedNotice`, Linux'ta `m_proto->setPeerCapabilityPolicy()` ile `allowedCapabilitiesAndroidToDesktop` bitini sıfırlamaktadır. Kullanıcı aynı izni Android'den tekrar açtığında gönderilen `AuthReadyRequest`, Linux `DeviceRegistry` izni hâlâ açık olmasına rağmen sıfırlanmış bellek içi maske nedeniyle `granted = 0` döner ve gelen bildirim/telemetri reddedilir (Device Center yeniden başlatılana veya Linux'ta izin kapatılıp açılana kadar düzelmez).

### [ORTA] B-3 — Android "Güveni İptal Et ve Eşleştirmeyi Kaldır" düğmesinin Room ve servis durumunu sıfırlamaması
- **Konum:** `android/zethropol-agent/app/src/main/kotlin/org/zethropol/agent/app/MainActivity.kt` (Tab 4, s. 797–808).
- **Bulgu:** Düğme yalnızca `pairingController.cancel()` ve Compose bellek içi `perm*` değişkenlerini sıfırlamakta; `RoomPairedDesktopRepository` üzerindeki `TrustState` kaydını `REVOKED` yapmamakta ve `AgentForegroundService`'in kalıcı bağlantısını kesmemektedir. Uygulama yeniden açıldığında eski Trusted bağlantı otomatik olarak geri gelir.

### [ORTA] B-4 — Post-auth `client_msg_id` ve `DeviceInfoEnvelope`/`NotificationEnvelope` `seq` monotonluk kontrolü eksikliği
- **Konum:** `desktop/device-center/src/agent/AgentWireDispatcher.cpp` (`onBinaryFrame` s. 577–580, `kDeviceInfoEnvelope` s. 884–910, `kNotificationEnvelope` s. 912–942).
- **Bulgu:** Oturum sonrası çerçevelerde `client_msg_id != 0` ve `server_msg_id == 0` kontrol edilmekte ancak soket başına `client_msg_id`'nin kesin monoton artışı (`> lastClientMsgId`) ve `DeviceInfoEnvelope.seq` / `NotificationEnvelope.seq` değerlerinin oturum içi monotonluğu doğrulanmamaktadır. TLS 1.3 kayıt katmanı ağ içi tekrarı engellese de protokol katmanı derinlik savunması eksiktir.

### [ORTA] B-5 — `AuthReadyAck` ve `CapabilityRevokedNotice` doğrulama eksiklikleri
- **Konum:** `desktop/device-center/src/agent/AgentWireDispatcher.cpp` (`kAuthReadyRequest` s. 814–820) ve `android/zethropol-agent/app/src/main/kotlin/org/zethropol/agent/app/service/PersistentConnectionManager.kt` (`AUTH_READY_ACK` s. 492–510, `CAPABILITY_REVOKED_NOTICE` s. 526–547).
- **Bulgu:**
  1. Linux `AuthReadyAck` içine `responder_device_id` (alan 5) ve `peer_device_id` (alan 6) yazmamakta; Android ise bunları telden doğrulamak yerine yerel `record.serverDeviceId` ve `clientId` ile doldurmaktadır.
  2. Android `CAPABILITY_REVOKED_NOTICE` işlerken `authorizationManager.applyCapabilityRevoked(...)` dönüş sonucunu (`AgentResult.isSuccess`) kontrol etmeden `onCapabilityRevokedByPeer` geri çağrısını tetiklemektedir; bu nedenle eski `revocation_seq` veya uyuşmayan `conn_session_id` taşıyan bir bildirim yine de UI durumunu etkileyebilir.

### [DÜŞÜK] B-6 — Linux `notifications` iznini çalışma zamanında tekrar açtığında Android ret uyarısının canlı temizlenmemesi
- **Konum:** `desktop/device-center/src/ui/DeviceCenterController.cpp` (`syncAgentPeerCapabilities` s. 435–438) ve `android/zethropol-agent/app/src/main/kotlin/org/zethropol/agent/app/notifications/NotificationForwardingManager.kt` (`remoteDenied`).
- **Bulgu:** Linux bildirim iznini kapattığında `CapabilityRevokedNotice` ile Android UI'da ret uyarısı görünür; ancak Linux izni tekrar açtığında Android'e bir yenileme bildirimi gitmediği için yeni bildirimler başarıyla iletilse bile Android İzinler sekmesindeki kırmızı ret metni bir sonraki bağlantıya kadar kalır.

### [DÜŞÜK] B-7 — Android Compose / CameraX deprecation uyarıları
- **Konum:** `MainActivity.kt:162` (`androidx.compose.ui.platform.LocalLifecycleOwner`) ve `CameraQrScannerView.kt:80` (`ImageAnalysis.Builder.setTargetResolution`).
- **Bulgu:** İşlevsel hata oluşturmamaktadır; ileri sürümlerde kaldırılmadan güncel API'lere (`androidx.lifecycle.compose.LocalLifecycleOwner`, `ResolutionSelector`) taşınması önerilir.

---

## 9. Önerilen Düzeltme Sıralaması

1. **B-1 (YÜKSEK):** `AgentProtocolSession` içinde `m_activeConnSessionId` ve `m_revokedMasks` yapılarını peer/oturum bazlı haritalara (`QHash<QString, QByteArray> m_activeSessionsByPeer` + `QHash<QByteArray, QHash<quint32, quint64>>`) dönüştür; eşzamanlı iki Trusted cihaz testi ekle.
2. **B-2 (YÜKSEK):** `AgentWireDispatcher` içinde `kCapabilityRevokedNotice` alırken `DeviceRegistry`'deki kalıcı Linux alıcı politikasını ezmek yerine oturum bazlı revokasyon kullan ve yeni `AuthReadyRequest` geldiğinde Linux'un güncel `DeviceRegistry` politikasını esas al; kapat-aç regresyon testi ekle.
3. **B-5 (ORTA):** Linux `AuthReadyAck`'te `responder_device_id` ve `peer_device_id` alanlarını doldur, Android'de doğrula; `PersistentConnectionManager`'da `onCapabilityRevokedByPeer` çağrısını yalnızca `applyCapabilityRevoked(...).isSuccess` durumunda tetikle.
4. **B-4 (ORTA):** `AgentWireDispatcher::onBinaryFrame()` içinde soket bazlı `lastClientMsgId` ve oturum bazlı `lastDeviceInfoSeq` / `lastNotificationSeq` monotonluk doğrulamasını ekle.
5. **B-3 (ORTA):** Android Tab 4 "Güveni İptal Et" düğmesine kullanıcı onay penceresi, Room `REVOKED` güncellemesi, `AgentForegroundService.disconnectByUser()` ve aktif oturum kapatma akışını bağla.
6. **B-6 & B-7 (DÜŞÜK):** `NotificationForwardingManager` içinde başarılı gönderim sonrası `remoteDenied` bayrağını sıfırlama (veya Linux'tan `AuthReady` / senkronizasyon) + Compose/CameraX deprecation temizliği.

---

## 10. Sonraki Geliştirme Aşamasının Kapsamı (Önerilen Aşama 2.6.1)

Yeni özellik eklemeden önce **Aşama 2.6.1 — Sertleştirme ve Çoklu Cihaz Oturum Düzeltmeleri** kapsamında:
- Yukarıdaki 1–6 maddelerinin uygulanması,
- 4 eksik otomatik regresyon testinin Linux CTest ve Android Gradle paketlerine eklenmesi,
- Ardından Samsung Galaxy A04s üzerinde Aşama 2.5.11.2 (Cihaz Bilgisi) + Aşama 2.5.11.3 (Android → Linux Bildirim) + B-2/B-3 gerçek cihaz doğrulama turunun tek bir güncel APK ile tamamlanması önerilir.
