# Zethropol Android Agent — Aşama 2.6.2 Bağımsız Doğrulama ve Kalan Riskler Raporu

**Tarih:** 2026-12-12  
**Çalışma Modu:** Salt okunur bağımsız teknik doğrulama (hiçbir kaynak kod değiştirilmedi, APK üretilmedi/yüklenmedi, Room/TLS/Trusted kayıtlarına dokunulmadı, commit/push yapılmadı).  
**Dayanak Belgeler:**
- `docs/ANDROID_AGENT_STAGE_2_6_INTEGRATION_AUDIT.md`
- `docs/ANDROID_AGENT_STAGE_2_6_1_HARDENING_REPORT.md`

---

## 1. Genel Değerlendirme

Aşama 2.6.1 kapsamında uygulanan **B-1–B-7** düzeltmeleri kaynak kod incelemesi ve taze otomatik test koşumlarıyla bağımsız olarak doğrulanmıştır. Tüm 7 bulgunun temel kök nedenleri giderilmiş, Linux CTest (**18/18 geçti, 3.81 sn**) ve Android Gradle (`--rerun-tasks`, **60/60 görev, 19 sn, 0 hata, 0 uyarı**) eksiksiz başarıyla geçmiştir.

Bağımsız derin inceleme sonucunda kritik veya yüksek seviyeli yeni bir güvenlik açığı bulunmamıştır; ancak ileriki sertleştirme turunda ele alınması önerilen **1 ORTA** ve **4 DÜŞÜK** seviyeli kalan risk/sınır (`R-1`–`R-5`) kanıtlarıyla raporlanmıştır. Gerçek cihaz testleri bu aşamada yapılmamıştır.

---

## 2. B-1–B-7 Bağımsız Doğrulama Sonuçları

| Bulgu | Önem | Bağımsız Durum | Kanıt (Dosya / Fonksiyon / Test) |
|---|---|---|---|
| **B-1** | YÜKSEK | **DOĞRULANDI** | `AgentProtocolSession.h/.cpp` (`m_activeSessionsByPeer`, `m_revokedMasksBySession`, `verifyClientSessionAuth`, `invalidateConnectionSession`, `revokePeerTrust`); `DeviceCenterAgentTest::stage261MultiDeviceConcurrentSessionIsolation`, `DeviceCenterTransferTest::stage25102EarlyRejectPeerRoutingAndOverwrite` |
| **B-2** | YÜKSEK | **DOĞRULANDI** | `AgentWireDispatcher.cpp` (`kCapabilityRevokedNotice` → `revokeCapabilityForSession`), `AgentProtocolSession.cpp` (`handleAuthReadyRequest`); `DeviceCenterAgentTest::stage261CapabilityRevokeReenableAuthReadyAndReplayProtection`, `stage25111ProtocolAndCapabilityContract` |
| **B-3** | ORTA | **DOĞRULANDI** | `TrustRevocationController.kt` (`revokeDesktopTrust`), `AgentForegroundService.kt` (`ACTION_REVOKE_TRUST`, `revokeTrustForDesktop`), `MainActivity.kt` (Tab 4 `AlertDialog`); `Stage261HardeningTest::b3_trustRevocationRevokesOnlyTargetDesktopAndKeepsOtherTrustedDesktops` |
| **B-4** | ORTA | **DOĞRULANDI (Kısmi Not: R-1)** | `AgentWireDispatcher.h/.cpp` (`lastClientMsgId`, `lastDeviceInfoSeq`, `lastNotificationSeq`), `PersistentConnectionManager.kt` (`activeLastServerMsgId`); `DeviceCenterAgentTest::stage261CapabilityRevokeReenableAuthReadyAndReplayProtection`, `Stage261HardeningTest::b4_b5_b6_staleRevokeDoesNotTriggerCallbackAndAuthReadyClearsRemoteDenied` |
| **B-5** | ORTA | **DOĞRULANDI** | `AgentWireDispatcher.cpp` (`kAuthReadyRequest` → `responder_device_id`, `peer_device_id`, `AUTH_READY_PEER_MISMATCH`), `PersistentConnectionManager.kt` (`AUTH_READY_ACK`, `CAPABILITY_REVOKED_NOTICE` → `revokeRes.isSuccess`); `Stage261HardeningTest::b5_authReadyAckRejectsMismatchedResponderOrPeerIdentity` |
| **B-6** | DÜŞÜK | **DOĞRULANDI** | `NotificationForwardingManager.kt` (`onRemotePermissionGranted`), `PersistentConnectionManager.kt` (`onAuthReadyGranted`), `AgentForegroundService.kt`; `Stage261HardeningTest::b4_b5_b6_staleRevokeDoesNotTriggerCallbackAndAuthReadyClearsRemoteDenied` |
| **B-7** | DÜŞÜK | **DOĞRULANDI** | `MainActivity.kt` (`androidx.lifecycle.compose.LocalLifecycleOwner`), `CameraQrScannerView.kt` (`ResolutionSelector` + `ResolutionStrategy`); Gradle `--rerun-tasks` çıktısında 0 deprecation uyarısı |

---

## 3. Çoklu Cihaz İzolasyonu

- **Eşzamanlı oturumlar:** `AgentProtocolSession::m_activeSessionsByPeer` her `clientDeviceId` için bağımsız `connSessionId` saklar; `verifyClientSessionAuth()` yalnızca ilgili peer'ın eski `connSessionId` kaydını ve onun `m_revokedMasksBySession` girdisini temizler.
- **Disconnect / Reconnect / Trust Revoke / Capability Revoke:**
  - `invalidateConnectionSession(connSessionId)` yalnızca eşleşen `connSessionId` kaydını kaldırır.
  - `revokePeerTrust(clientDeviceId)` yalnızca ilgili peer'ı `Revoked` yapar ve yalnızca onun aktif oturumunu siler.
  - `revokeCapabilityForSession(connSessionId, direction, capabilityBit)` yalnızca hedef oturumun maskesini günceller.
  - `DeviceCenterAgentTest::stage261MultiDeviceConcurrentSessionIsolation` iki Trusted cihaz (`devA`, `devB`) üzerinde tüm bu senaryoları otomatik olarak doğrulamaktadır.
- **Global kalan durum taraması:**
  - `m_lastActiveConnSessionId` yalnızca geriye dönük uyumluluk için tutulan 2-argümanlı `revokeCapability(direction, bit)` aşırı yüklemesinde kullanılmaktadır (`AgentProtocolSession.cpp:401-407`); canlı `AgentWireDispatcher` yolu bunu kullanmaz (bkz. Risk R-2).
  - Eşleştirme (pairing) durumu (`m_stage`, `m_activePairingSocket`) tasarım gereği tekil QR davetiyesi bazlıdır ve post-pairing çoklu oturumları etkilemez.

---

## 4. Capability Yaşam Döngüsü

`FILE_TRANSFER (0x01)`, `NOTIFICATIONS (0x02)` ve `DEVICE_INFO (0x04)` için doğrulanan davranışlar:
- **İlk yetkilendirme & `AuthReadyRequest`/`AuthReadyAck`:** `AgentProtocolSession::handleAuthReadyRequest()` yalnızca aktif `connSessionId` ve `Trusted && permissionsActive` durumunda `granted = requestedCapabilities & policyMask` döner.
- **Android kaynaklı `CapabilityRevokedNotice`:** `AgentWireDispatcher.cpp:876-884` artık `setPeerCapabilityPolicy()` çağırmaz; `revokeCapabilityForSession()` kullanır. Linux `DeviceRegistry` ve `peer->allowedCapabilitiesAndroidToDesktop` kalıcı politikası **değişmez**.
- **Aynı oturumda yeniden yetkilendirme:** Android izni tekrar açıp `AuthReadyRequest` gönderdiğinde `handleAuthReadyRequest()` güncel `policyMask` ile `granted` hesaplar ve `m_revokedMasksBySession[connSessionId][direction]` içindeki yeniden verilen bitleri temizler; yeniden bağlantı gerekmez.
- **İzolasyon:** `0x02` iptali `0x01` ve `0x04` bitlerini etkilemez (`DeviceCenterAgentTest::stage261CapabilityRevokeReenableAuthReadyAndReplayProtection` ve `stage25111ProtocolAndCapabilityContract`).

---

## 5. Trust Revocation

- **Room kalıcılığı:** `TrustRevocationController::revokeDesktopTrust()` (`TrustRevocationController.kt:15-33`) yalnızca geçerli `DeviceId` için `repository.revokeTrust(deviceId)` çağırır (`TrustState.REVOKED`, `permissionsActive = false`, `CapabilityPolicy(0L, 0L)`).
- **Servis oturumu ve diğer cihazlar:** `AgentForegroundService.kt:77-86` (`ACTION_REVOKE_TRUST`) yalnızca aktif oturumun `serverDeviceId` değeri hedef `targetDeviceId` ile eşleşiyorsa oturumu kapatır ve bildirim/telemetri/transfer durumlarını temizler. Diğer Trusted bilgisayarlar, AndroidKeyStore P-256 kimliği ve TLS sertifikası korunur.
- **Hata ve tutarlılık:** Geçersiz kimlikte veya `repository.revokeTrust()` `false` döndüğünde işlem hata döner; `MainActivity.kt` UI durumunu yalnızca `result.onSuccess` bloğunda sıfırlar, hata durumunda `revokeError` gösterir.
- **Otomatik test kanıtı:** `Stage261HardeningTest::b3_trustRevocationRevokesOnlyTargetDesktopAndKeepsOtherTrustedDesktops`.

---

## 6. Post-Auth Mesaj Güvenliği

- **Linux (`AgentWireDispatcher.cpp`):**
  - `in.server_msg_id() != 0 || in.client_msg_id() == 0` tüm çerçevelerde reddedilir (`INVALID_DIRECTION_COUNTER`).
  - `Authenticated` aşamada `in.client_msg_id() <= activeSessIt->lastClientMsgId` reddedilir (`STALE_OR_DUPLICATE_CLIENT_MSG_ID`).
  - `kDeviceInfoEnvelope` ve `kNotificationEnvelope` içinde `seq == 0 || seq <= last*Seq` reddedilir (`STALE_OR_DUPLICATE_DEVICE_INFO_SEQ`, `STALE_OR_DUPLICATE_NOTIFICATION_SEQ`). Sayaçlar yalnızca yetki kontrolü geçildikten sonra ilerletilir.
  - Reconnect ile yeni `SocketSessionState` sıfırdan başlar (`lastClientMsgId = 0`, `lastDeviceInfoSeq = 0`, `lastNotificationSeq = 0`).
- **Android (`PersistentConnectionManager.kt`):**
  - `env.clientMsgId != 0` reddedilir.
  - `activeLastServerMsgId` ile `server_msg_id` tekrarı/geriye sarması reddedilir (`env.serverMsgId > 0` için; `serverMsgId == 0` kenar durumu için bkz. Risk R-1).
- **Dosya aktarımı uyumluluğu:** `TransferEnvelope` akışındaki ACK, retry, pause/resume ve duplicate chunk idempotency davranışı korunmuştur (`device_center_transfer_test` 14/14 alt test geçti).

---

## 7. Bildirim ve Telemetri Regresyonu

- **Android → Linux bildirim (`0x02`):** `POSTED`/`UPDATED`/`REMOVED`, `SECRET`/`PRIVATE`/OTP/2FA gizlilik filtreleri (`NotificationPrivacyFilter` + `DeviceCenterController.cpp`), çoklu cihaz bildirim izolasyonu ve eski oturum reddi korunmuştur (`DeviceCenterAgentTest::stage25113NotificationForwardingEndToEndAndSecurity`, `Stage25113NotificationForwardingTest`).
- **Linux → Android bildirim:** `services/phone-bridge/` tamamen bağımsızdır; bu aşamalarda hiçbir çapraz bağımlılık eklenmemiştir.
- **Telemetri (`0x04`):** `DeviceInfoSnapshot` ve `DeviceInfoRequest` izolasyonu korunmuştur (`DeviceCenterAgentTest::stage25112DeviceInfoEndToEndAndIsolation`, `Stage25112DeviceInfoTest`).

---

## 8. Dosya Aktarımı Regresyonu

- İki yönlü aktarım, receiver-decides izin modeli, 64 KiB chunk / 128 KiB maksimum frame, SHA-256 doğrulaması, pause/resume/cancel, reconnect sonrası `conn_session_id` doğrulaması, `.part`/`.part.meta` temizliği ve çoklu cihaz transfer izolasyonu `device_center_transfer_test` ve Android `:app:testDebugUnitTest` paketleriyle doğrulanmıştır (tümü geçti).

---

## 9. Derleme ve Test Sonuçları (Taze Koşum Karşılaştırması)

| Paket / Komut | Aşama 2.6.1 | Aşama 2.6.2 (Taze Koşum) | Sonuç |
|---|---|---|---|
| Linux CMake Build (`cmake --build desktop/device-center/build -j4`) | 0 hata, 0 uyarı | `ninja: no work to do.`, 0 hata, 0 uyarı | **GEÇTİ** |
| Linux CTest (`ctest --test-dir desktop/device-center/build --output-on-failure`) | 18/18 geçti (4.10 sn) | **18/18 geçti (3.81 sn)** | **GEÇTİ** |
| Android Gradle Unit Tests (`--rerun-tasks`, APK üretilmedi) | 79 görev (APK dâhil), 0 hata, 0 uyarı | **60/60 görev yürütüldü (19 sn), 0 hata, 0 uyarı** | **GEÇTİ** |
| Mevcut Debug APK (`app-debug.apk`) | `0.2.9-stage2.6.1`, `versionCode=11`, `31M` | Dokunulmadı (`Ara 12 19:14`, `31M`) | **KORUNDU** |

---

## 10. Kalan Güvenlik ve Mimari Riskler (Önem Sırasına Göre)

1. **[ORTA] R-1 — Android `handleIncomingFrame()` içinde post-auth `server_msg_id == 0` kenar durumu:**
   - **Konum:** `PersistentConnectionManager.kt:416-423`.
   - **Risk:** `if (env.serverMsgId > 0)` koşulu nedeniyle post-auth bir çerçeve `server_msg_id == 0` taşırsa monotonluk kontrolünden geçebilir.
   - **Önerilen Çözüm:** `sessionManager.activeSession() != null` durumunda `env.serverMsgId <= 0 || env.serverMsgId <= prevSrvId` çerçevelerini açıkça reddetmek.
2. **[DÜŞÜK] R-2 — `AgentProtocolSession::revokeCapability(direction, bit)` eski aşırı yüklemesi ve `m_lastActiveConnSessionId`:**
   - **Konum:** `AgentProtocolSession.h:151,195`, `AgentProtocolSession.cpp:401-407`.
   - **Risk:** Canlı `AgentWireDispatcher` güvenli `revokeCapabilityForSession()` kullanmasına rağmen, ileride 2-argümanlı aşırı yükleme çoklu cihaz ortamında çağrılırsa yalnızca son bağlanan oturumu etkiler.
   - **Önerilen Çözüm:** 2-argümanlı aşırı yüklemeyi yalnızca tekil testlere sınırlamak veya kaldırıp tüm çağrıları `revokeCapabilityForSession()` üzerine taşımak.
3. **[DÜŞÜK] R-3 — `DeviceCenterController` tekil `AgentTransferSession` eşzamanlı transfer sınırı:**
   - **Konum:** `DeviceCenterController.cpp`.
   - **Risk:** Güvenlik veya izolasyon ihlali yoktur; ancak iki cihaz aynı anda dosya aktarımı yapamaz (ikinci cihaz `CONCURRENT_LIMIT_REACHED` alır).
   - **Önerilen Çözüm:** Çoklu eşzamanlı transfer gereksinimi doğarsa peer bazlı `AgentTransferSession` havuzuna geçmek.
4. **[DÜŞÜK] R-4 — `MainActivity.kt` Tab 4 güven iptali ana iş parçacığı çağrısı:**
   - **Konum:** `MainActivity.kt` (Tab 4 `confirmButton`).
   - **Risk:** `TrustRevocationController.revokeDesktopTrust()` ana iş parçacığında senkron Room sorgusu yapar; işlevsel hata üretmese de IO executor'a taşınması UI akıcılığı açısından daha iyidir.
5. **[DÜŞÜK] R-5 — 32-bit `client_msg_id` / `server_msg_id` taşma davranışı:**
   - **Konum:** `PersistentConnectionManager.kt:129-130`, `AgentWireDispatcher.cpp:585-591`.
   - **Risk:** Tek bir oturumda `2^31 - 1` çerçeve aşılırsa `1`'e sarma Linux monotonluk kontrolüne takılır. Pratikte olasılığı çok düşüktür; taşma eşiğinde kontrollü oturum yenileme (reconnect) politikası yeterlidir.

---

## 11. Gerçek Cihaz Testine Bırakılan Maddeler

- Samsung Galaxy A04s üzerinde `0.2.9-stage2.6.1` (`versionCode = 11`) APK'nın mevcut kurulum üzerine veri kaybı olmadan güncellenmesi (`adb install -r`).
- Gerçek cihazda Tab 3 Bildirim izni kapat → aç → yeniden yetkilendir ve Linux ret uyarısının temizlenmesi (B-2, B-6).
- Gerçek cihazda Tab 4 "Güveni İptal Et ve Eşleştirmeyi Kaldır" onay akışı ve uygulama yeniden açılışında kalıcılık kontrolü (B-3).
- Gerçek cihazda CameraX `ResolutionSelector` ile QR tarama doğrulaması (B-7).
- Gerçek cihazda Aşama 2.5.11.2 (Cihaz Bilgisi) ve Aşama 2.5.11.3 (Android → Linux Bildirim) uçtan uca doğrulaması.

---

## 12. Önerilen Sonraki Geliştirme Aşaması

- **Öneri:** Önce mevcut `0.2.9-stage2.6.1` APK ile Samsung Galaxy A04s üzerinde gerçek cihaz doğrulama turunun tamamlanması; ardından `R-1` (`server_msg_id == 0` reddi) ve `R-4` (async trust revocation) gibi küçük iyileştirmelerin bir sonraki sürüm (`2.6.3` veya `2.7`) kapsamına alınması önerilir.
