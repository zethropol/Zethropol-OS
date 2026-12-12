# Zethropol Android Agent — Aşama 2.6.1 Sertleştirme ve Çoklu Cihaz Oturum Düzeltmeleri Raporu

**Tarih:** 2026-12-12  
**Dayanak Denetim:** `docs/ANDROID_AGENT_STAGE_2_6_INTEGRATION_AUDIT.md`  
**Kapsam:** B-1–B-7 bulgularının giderilmesi, 4 eksik regresyon testi alanının kapatılması, Linux Device Center ve Android Agent otomatik doğrulaması.  
**Git Durumu:** Commit veya push yapılmamıştır.  
**Gerçek Cihaz Doğrulaması:** Henüz yapılmamıştır (Samsung Galaxy A04s üzerinde güncel APK ile doğrulama beklenmektedir).

---

## 1. B-1–B-7 Bulguları: Önceki Durum ve Uygulanan Çözümler

### B-1 [YÜKSEK] — Çoklu Cihaz Oturum İzolasyonu
- **Önceki Durum:** `AgentProtocolSession` tek bir `m_activeConnSessionId` ve global `m_revokedMasks` haritası saklıyordu. İkinci bir Trusted cihaz `SessionAuth` tamamladığında birinci cihazın `conn_session_id` değeri eziliyor, bir cihazın bağlantısı kesildiğinde veya yetkisi iptal edildiğinde diğer cihaz etkileniyordu.
- **Uygulanan Çözüm:** `AgentProtocolSession` içinde oturumlar peer bazlı `m_activeSessionsByPeer` (`QHash<QString, QByteArray>`) ve oturum bazlı `m_revokedMasksBySession` (`QHash<QByteArray, QHash<quint32, quint64>>`) yapılarına taşındı. `verifyClientSessionAuth`, `invalidateConnectionSession`, `handleAuthReadyRequest`, `revokeCapabilityForSession`, `hasActiveTrustedSession`, `canExecuteIncomingOperation` ve `revokePeerTrust` yalnızca ilgili cihaz/oturum üzerinde çalışacak şekilde güncellendi. Tek cihaz geriye dönük uyumluluğu korundu.

### B-2 [YÜKSEK] — `CapabilityRevokedNotice` Sonrası İzinlerin Yeniden Etkinleşmesi
- **Önceki Durum:** `AgentWireDispatcher` Android kaynaklı `CapabilityRevokedNotice` aldığında `m_proto->setPeerCapabilityPolicy()` çağırarak Linux'un `DeviceRegistry` kaynaklı kalıcı izin maskesini sıfırlıyordu. Android izni tekrar açıp `AuthReadyRequest` gönderdiğinde Linux izni hâlâ açık olmasına rağmen `granted = 0` dönüyordu.
- **Uygulanan Çözüm:** `AgentWireDispatcher` artık Android kaynaklı `CapabilityRevokedNotice` geldiğinde `m_proto->revokeCapabilityForSession(connSessionId, direction, revokedBits)` ile yalnızca geçici oturum revokasyon maskesini güncelliyor; Linux `DeviceRegistry` politikası korunuyor. `AgentProtocolSession::handleAuthReadyRequest()` güncel `DeviceRegistry` politikasını esas alarak `granted = requestedCapabilities & policyMask` hesaplıyor ve yeniden yetkilendirilen bitleri oturum revokasyon maskesinden temizliyor. Yeniden bağlantı gerekmeden kapat → aç → yeniden yetkilendir akışı çalışıyor.

### B-3 [ORTA] — Güveni İptal Etme ve Eşleştirmeyi Kaldırma
- **Önceki Durum:** Android `MainActivity.kt` Tab 4 içindeki *"Güveni İptal Et ve Eşleştirmeyi Kaldır"* düğmesi yalnızca yerel Compose durumunu ve `pairingController.cancel()` çağrısını çalıştırıyor; Room üzerindeki `Trusted` kaydını veya `AgentForegroundService` oturumunu sonlandırmıyordu.
- **Uygulanan Çözüm:**
  - Yeni `TrustRevocationController` (`app/src/main/kotlin/org/zethropol/agent/app/service/TrustRevocationController.kt`) eklendi: yalnızca hedef `serverDeviceId` için `repository.revokeTrust(deviceId)` (`TrustState.REVOKED`, `permissionsActive = false`, `CapabilityPolicy(0, 0)`) uygular, endpoint önbelleğini temizler ve servis oturumunu sonlandırır; diğer Trusted bilgisayar kayıtlarına ve AndroidKeyStore P-256 kimliğine dokunmaz.
  - `AgentForegroundService` içine `ACTION_REVOKE_TRUST` / `revokeTrustForDesktop(context, serverDeviceId)` eklendi.
  - `MainActivity.kt` Tab 4 düğmesine onay penceresi (`AlertDialog`), hata gösterimi ve yalnızca işlem başarılı olduğunda UI sıfırlama mantığı bağlandı.

### B-4 [ORTA] — Post-Auth Mesaj Sıra ve Tekrar Kontrolü
- **Önceki Durum:** `AgentWireDispatcher::onBinaryFrame()` yalnızca `client_msg_id != 0` ve `server_msg_id == 0` kontrolü yapıyor; oturum sonrası `client_msg_id`, `DeviceInfoEnvelope.seq` ve `NotificationEnvelope.seq` monotonluk kontrolünü uygulamıyordu. Android tarafında da `server_msg_id` monotonluğu kontrol edilmiyordu.
- **Uygulanan Çözüm:**
  - Linux `SocketSessionState` içine soket/oturum bazlı `lastClientMsgId`, `lastDeviceInfoSeq` ve `lastNotificationSeq` eklendi. `Authenticated` aşamada yinelenen veya geriye saran `client_msg_id` (`STALE_OR_DUPLICATE_CLIENT_MSG_ID`), `DeviceInfoEnvelope.seq` (`STALE_OR_DUPLICATE_DEVICE_INFO_SEQ`) ve `NotificationEnvelope.seq` (`STALE_OR_DUPLICATE_NOTIFICATION_SEQ`) reddedilir. Yeniden bağlantıda sayaçlar sıfırlanır. Dosya aktarımı retry/ACK/pause/resume/duplicate chunk idempotency davranışı korunmuştur.
  - Android `PersistentConnectionManager` içine oturum bazlı `activeLastServerMsgId` ve `env.clientMsgId == 0` doğrulaması eklendi.

### B-5 [ORTA] — `AuthReadyAck` Kimlik Alanları ve Capability Revoke Callback
- **Önceki Durum:** Linux `AuthReadyAck` içine `responder_device_id` ve `peer_device_id` yazmıyor, Android de telden doğrulamıyordu. Android `CAPABILITY_REVOKED_NOTICE` işlerken `applyCapabilityRevoked(...)` sonucunu kontrol etmeden `onCapabilityRevokedByPeer` tetikliyordu.
- **Uygulanan Çözüm:**
  - Linux `AgentWireDispatcher::onBinaryFrame()` (`kAuthReadyRequest`) gelen `peerId`'nin aktif soket oturumuyla eşleştiğini doğrular (`AUTH_READY_PEER_MISMATCH`) ve `AuthReadyAck` içine `responder_device_id` (sunucu kimliği) ile `peer_device_id` (istemci kimliği) alanlarını yazar.
  - Android `PersistentConnectionManager` `AUTH_READY_ACK` içinde `responderDeviceId == record.serverDeviceId`, `peerDeviceId == clientId` ve `authorizationManager.applyIncomingAck(...).isSuccess` doğrulamasını zorunlu kılar; uyuşmazlıkta oturumu kapatır.
  - `CAPABILITY_REVOKED_NOTICE` işlenirken `onCapabilityRevokedByPeer` yalnızca `authorizationManager.applyCapabilityRevoked(...).isSuccess` ise tetiklenir.

### B-6 [DÜŞÜK] — Bildirim İzni Yeniden Açıldığında UI Durumu
- **Önceki Durum:** Linux bildirim iznini kapattıktan sonra yeniden açtığında Android tarafındaki `remotePermissionDenied` uyarısı bir sonraki bağlantıya kadar temizlenmiyordu.
- **Uygulanan Çözüm:** `NotificationForwardingManager::onRemotePermissionGranted()` eklendi ve `PersistentConnectionManager::onAuthReadyGranted` geri çağrısı üzerinden `AgentForegroundService`'e bağlandı. `AuthReadyAck` `CAP_NOTIFICATIONS_BIT (0x02)` iznini yeniden verdiğinde yalnızca ilgili ret bayrağı temizlenir; yerel/sistem izin hataları korunur.

### B-7 [DÜŞÜK] — Deprecation Uyarıları
- **Önceki Durum:** `MainActivity.kt:162` (`androidx.compose.ui.platform.LocalLifecycleOwner`) ve `CameraQrScannerView.kt:80` (`ImageAnalysis.Builder.setTargetResolution`) derleme uyarıları üretiyordu.
- **Uygulanan Çözüm:** `MainActivity.kt` `androidx.lifecycle.compose.LocalLifecycleOwner` kullanımına, `CameraQrScannerView.kt` ise CameraX `ResolutionSelector` + `ResolutionStrategy` API'sine taşındı. Derleme uyarıları **0**'a indi.

---

## 2. Değiştirilen ve Eklenen Dosyalar

**Linux Device Center (`desktop/device-center/`):**
- `src/agent/AgentProtocolSession.h`
- `src/agent/AgentProtocolSession.cpp`
- `src/agent/AgentWireDispatcher.h`
- `src/agent/AgentWireDispatcher.cpp`
- `tests/DeviceCenterAgentTest.cpp`
- `tests/DeviceCenterTransferTest.cpp`

**Android Agent (`android/zethropol-agent/`):**
- `app/build.gradle.kts` (`versionCode` 10 → 11, `versionName` `0.2.8-stage2.5.11.3` → `0.2.9-stage2.6.1`)
- `app/src/main/kotlin/org/zethropol/agent/app/MainActivity.kt`
- `app/src/main/kotlin/org/zethropol/agent/app/qr/CameraQrScannerView.kt`
- `app/src/main/kotlin/org/zethropol/agent/app/notifications/NotificationForwardingManager.kt`
- `app/src/main/kotlin/org/zethropol/agent/app/service/AgentForegroundService.kt`
- `app/src/main/kotlin/org/zethropol/agent/app/service/PersistentConnectionManager.kt`
- `app/src/main/kotlin/org/zethropol/agent/app/service/TrustRevocationController.kt` *(yeni)*
- `app/src/test/kotlin/org/zethropol/agent/app/PersistentConnectionManagerTest.kt`
- `app/src/test/kotlin/org/zethropol/agent/app/Stage261HardeningTest.kt` *(yeni)*

---

## 3. Çoklu Cihaz Oturum İzolasyonu Doğrulaması

- `DeviceCenterAgentTest::stage261MultiDeviceConcurrentSessionIsolation()` ile iki ayrı Trusted cihaz (`devA`, `devB`) aynı `AgentProtocolSession` üzerinde eşzamanlı `SessionAuth` oturumu açmıştır.
- Her iki cihazın `conn_session_id` değerinin bağımsız olduğu, çapraz oturum kimliklerinin reddedildiği, `devA` için `NOTIFICATIONS (0x02)` iptalinin `devB`'yi ve `devA`'nın diğer izinlerini (`0x01`, `0x04`) etkilemediği, `devA` disconnect ve `revokePeerTrust(devA)` sonrası `devB`'nin kesintisiz çalışmaya devam ettiği doğrulanmıştır.
- Ek olarak `DeviceCenterTransferTest::stage25102EarlyRejectPeerRoutingAndOverwrite()` içinde `devB`'nin önceden `devA` oturumuyla test edildiği tespit edilerek `devB` için bağımsız `SessionAuth` oturumu tanımlanmış ve çoklu cihaz transfer izolasyonu doğrulanmıştır.

---

## 4. Capability Revoke / Re-Enable Sonuçları

- `DeviceCenterAgentTest::stage261CapabilityRevokeReenableAuthReadyAndReplayProtection()` gerçek TLS 1.3 WebSocket üzerinde:
  1. `AuthReadyRequest (0x07)` → `AuthReadyAck (granted = 0x07)` doğrulandı.
  2. Android kaynaklı `CapabilityRevokedNotice (0x02)` sonrası `NOTIFICATIONS (0x02)` reddedilirken `FILE_TRANSFER (0x01)` ve `DEVICE_INFO (0x04)` aktif kaldı; Linux kalıcı politikası korundu.
  3. Yeniden bağlantı olmadan gönderilen yeni `AuthReadyRequest (0x07)` ile `NOTIFICATIONS (0x02)` yeniden `granted` oldu ve gelen bildirim tekrar kabul edildi.

---

## 5. AuthReadyAck ve Mesaj Sıra Kontrolü

- Linux `AuthReadyAck` içinde `responder_device_id` ve `peer_device_id` doğrulandı (`DeviceCenterAgentTest`).
- Android `Stage261HardeningTest::b5_authReadyAckRejectsMismatchedResponderOrPeerIdentity()` yanlış `responder_device_id` gönderildiğinde oturumun `CONNECTED` durumuna geçmediğini ve geçersiz kılındığını doğruladı.
- Linux tarafında duplicate `client_msg_id` (`STALE_OR_DUPLICATE_CLIENT_MSG_ID`), duplicate `NotificationEnvelope.seq` (`STALE_OR_DUPLICATE_NOTIFICATION_SEQ`) reddedildi ve reconnect sonrasında yeni oturumun sayaçları temiz başlattığı doğrulandı.
- Android tarafında duplicate `server_msg_id` ve eski `revocation_seq` ile `onCapabilityRevokedByPeer` geri çağrısının tetiklenmediği doğrulandı.

---

## 6. Regresyon Testlerinin Ayrıntıları (4 Eksik Alanın Kapatılması)

1. **İki Trusted cihazın eşzamanlı oturumu:** `DeviceCenterAgentTest::stage261MultiDeviceConcurrentSessionIsolation` — **GEÇTİ**.
2. **Android izin kapat → aç → yeniden yetkilendir:** `DeviceCenterAgentTest::stage261CapabilityRevokeReenableAuthReadyAndReplayProtection` & `Stage261HardeningTest::b4_b5_b6_staleRevokeDoesNotTriggerCallbackAndAuthReadyClearsRemoteDenied` — **GEÇTİ**.
3. **Post-auth duplicate/stale mesaj reddi & reconnect:** `DeviceCenterAgentTest::stage261CapabilityRevokeReenableAuthReadyAndReplayProtection` & `Stage261HardeningTest::b4_b5_b6_staleRevokeDoesNotTriggerCallbackAndAuthReadyClearsRemoteDenied` — **GEÇTİ**.
4. **Android güven iptali (B-3) tutarlılığı:** `Stage261HardeningTest::b3_trustRevocationRevokesOnlyTargetDesktopAndKeepsOtherTrustedDesktops` — **GEÇTİ**.

---

## 7. Linux ve Android Derleme / Test Sonuçları

| Paket / Komut | Aşama 2.6 (Önceki) | Aşama 2.6.1 (Güncel) | Durum |
|---|---|---|---|
| Linux CMake Build (`cmake --build desktop/device-center/build -j4`) | 0 hata, 0 uyarı | 0 hata, 0 uyarı | **BAŞARILI** |
| Linux CTest (`ctest --test-dir desktop/device-center/build --output-on-failure`) | 18/18 geçti (3.31 sn) | **18/18 geçti (4.10 sn)** (yeni Stage 2.6.1 testleri dâhil) | **BAŞARILI** |
| Android Gradle Unit Tests + `assembleDebug` | 60/60 görev, 2 deprecation uyarısı | **BUILD SUCCESSFUL (79 görev, 0 hata, 0 deprecation uyarısı)** | **BAŞARILI** |

---

## 8. Üretilen APK Bilgisi ve Güncelleme Gereksinimi

Android kaynak kodları değiştiği için güncel debug APK yeniden oluşturulmuştur:

- **Dosya:** `android/zethropol-agent/app/build/outputs/apk/debug/app-debug.apk`
- **versionName:** `0.2.9-stage2.6.1`
- **versionCode:** `11` (önceki: `10`)
- **Dosya Boyutu:** `31M`
- **Güncelleme Notu:** `applicationId` (`org.zethropol.agent`), Room veritabanı şeması ve AndroidKeyStore P-256 kimliği korunmuştur. Mevcut APK kaldırılmadan ve uygulama verileri temizlenmeden doğrudan üzerine güncelleme (`adb install -r`) yapılabilir; yeniden eşleştirme gerekmez.

---

## 9. Gerçek Cihazda Henüz Doğrulanmamış Davranışlar

- Samsung Galaxy A04s üzerinde güncel `0.2.9-stage2.6.1` APK'nın mevcut kurulum üzerine güncellenmesi (`adb install -r`) ve mevcut Trusted eşleştirmenin korunması.
- Gerçek cihazda Tab 3 üzerinden Bildirim iznini kapat → aç → yeniden yetkilendir akışı ve Linux Device Center'da bildirimlerin yeniden görünmesi (B-2 & B-6).
- Gerçek cihazda Tab 4 "Güveni İptal Et ve Eşleştirmeyi Kaldır" onay penceresi ve uygulama yeniden başlatıldığında eski bağlantının geri gelmemesi (B-3).
- Gerçek cihazda CameraX `ResolutionSelector` ile QR tarama doğrulaması (B-7).

---

## 10. Kalan Sorunlar ve Sonraki Aşama Önerisi

- **Kalan bilinen sınır:** `DeviceCenterController` tek bir `AgentTransferSession` örneği kullandığından iki cihazın *aynı anda* dosya aktarımı yapması hâlâ `CONCURRENT_LIMIT_REACHED` ile güvenli biçimde reddedilir (oturum/bildirim/telemetri eşzamanlılığı ise tam desteklenir).
- **Sonraki aşama önerisi:** Samsung Galaxy A04s üzerinde `0.2.9-stage2.6.1` APK ve güncel Linux Device Center derlemesi ile canlı doğrulama turunun (Aşama 2.5.11.2 Cihaz Bilgisi + Aşama 2.5.11.3 Bildirim + Aşama 2.6.1 B-2/B-3/B-6/B-7) gerçekleştirilmesi.
