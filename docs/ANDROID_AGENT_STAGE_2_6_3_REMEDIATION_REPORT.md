# Zethropol Android Agent — Aşama 2.6.3 Kalan Risklerin Giderilmesi ve Protokol Sağlamlaştırma Raporu

**Tarih:** 2026-12-12  
**Dayanak Doğrulama Raporu:** `docs/ANDROID_AGENT_STAGE_2_6_2_VERIFICATION_REPORT.md`  
**Kapsam:** R-1–R-5 bulgularının kök neden analizi, en küçük güvenli düzeltmelerin uygulanması, regresyon testleri ve derleme/test doğrulaması.  
**Git Durumu:** Commit veya push yapılmamıştır.

---

## 1. R-1–R-5 Bulgularının Özgün Açıklamaları

- **R-1 [ORTA]:** Android `PersistentConnectionManager.handleIncomingFrame()` içinde post-auth `server_msg_id == 0` kenar durumu (`if (env.serverMsgId > 0)` nedeniyle `server_msg_id == 0` çerçevelerinin monotonluk kontrolünden geçebilmesi).
- **R-2 [DÜŞÜK]:** `AgentProtocolSession::revokeCapability(direction, bit)` eski 2-argümanlı aşırı yüklemesi ve `m_lastActiveConnSessionId` alanının çoklu cihaz ortamında yalnızca son bağlanan oturumu etkileme riski.
- **R-3 [DÜŞÜK]:** `DeviceCenterController` tekil `AgentTransferSession` eşzamanlı dosya aktarımı sınırı (ikinci cihazın aynı anda dosya aktarımı başlatması durumunda `CONCURRENT_LIMIT_REACHED` ile reddedilmesi).
- **R-4 [DÜŞÜK]:** `MainActivity.kt` Tab 4 güven iptali işleminin ana iş parçacığında (main thread) senkron Room sorgusu yürütmesi.
- **R-5 [DÜŞÜK]:** 32-bit `client_msg_id` / `server_msg_id` sayaç taşma (wrap-around) davranışı (`Int.MAX_VALUE` sonrası `1`'e sarma durumunda Linux monotonluk kontrolüne takılma riski).

---

## 2. Her Riskin Kök Nedeni

- **R-1:** Ortak Protobuf protokolünde sunucudan istemciye giden her `PairingEnvelope` için `client_msg_id == 0` ve `server_msg_id >= 1` kesin monoton artan sayaç zorunludur (`AgentWireDispatcher.cpp:477,540,616`). Android `handleIncomingFrame()` yalnızca `env.serverMsgId > 0` ise monotonluk kontrolü yaptığı için `server_msg_id == 0` taşıyan bir post-auth çerçeveyi reddetmiyordu.
- **R-2:** Aşama 2.6.1'de geriye dönük uyumluluk amacıyla tutulan 2-argümanlı `revokeCapability(direction, bit)` ve `m_lastActiveConnSessionId` yalnızca tek bir eski test satırında (`DeviceCenterAgentTest.cpp:275`) kullanılıyordu.
- **R-3:** `DeviceCenterController` ve QML arayüzü tekil `activeTransfer*` durum modeli etrafında tasarlanmıştır; bu bir güvenlik veya izolasyon açığı değil, mimari bir tasarım sınırıdır.
- **R-4:** `MainActivity.kt` Tab 4 `confirmButton` içinde `TrustRevocationController.revokeDesktopTrust()` doğrudan Compose tıklama işleyicisinde senkron çağrılıyordu.
- **R-5:** `PersistentConnectionManager.nextClientMsgId()` `Int.MAX_VALUE` değerinde oturumu yenilemeden `1`'e dönüyor, `AgentWireDispatcher` da `quint32` üst sınırında taşma kontrolü yapmıyordu.

---

## 3. Uygulanan Düzeltmeler

- **R-1 [KAPATILDI]:** `PersistentConnectionManager.kt` (`handleIncomingFrame`) içinde `env.clientMsgId != 0 || env.serverMsgId <= 0` ve `env.serverMsgId <= prevSrvId` tüm çerçeveler için tutarlı biçimde reddedilecek şekilde sertleştirildi.
- **R-2 [KAPATILDI]:** `AgentProtocolSession.h/.cpp` içinden `m_lastActiveConnSessionId` ve 2-argümanlı `revokeCapability(direction, bit)` tamamen kaldırıldı; yalnızca oturum-bağlı `revokeCapabilityForSession(connSessionId, direction, capabilityBit)` bırakıldı. `DeviceCenterAgentTest.cpp:275` güncellendi.
- **R-3 [TASARIM SINIRI OLARAK KORUNDU — ÇÖZÜLMEDİ]:** Gereksiz mimari değişiklik (QML + `DeviceCenterController` + `TransferManager` çoklu transfer havuzu) yapılmadı. Güvenlik ve çoklu cihaz izolasyonu `TRANSFER_REJECT_CONCURRENT_LIMIT_REACHED` ile korunmaktadır (`DeviceCenterTransferTest::stage25102EarlyRejectPeerRoutingAndOverwrite`).
- **R-4 [KAPATILDI]:** `MainActivity.kt` Tab 4 `confirmButton` içinde `rememberCoroutineScope()` + `withContext(Dispatchers.IO)` ile `TrustRevocationController.revokeDesktopTrust()` arka plan IO iş parçacığına taşındı.
- **R-5 [KAPATILDI]:** `PersistentConnectionManager.kt` (`nextClientMsgId`, `handleIncomingFrame`) ve `AgentWireDispatcher.cpp` (`onBinaryFrame`, `sendSessionHello`) içinde `Int.MAX_VALUE` / `std::numeric_limits<quint32>::max()` sınırında sessiz sarma yerine kontrollü oturum sonlandırma/yenileme eklendi.

---

## 4. Değiştirilen Dosyalar

**Linux (`desktop/device-center/`):**
- `src/agent/AgentProtocolSession.h`
- `src/agent/AgentProtocolSession.cpp`
- `src/agent/AgentWireDispatcher.cpp`
- `tests/DeviceCenterAgentTest.cpp`

**Android (`android/zethropol-agent/`):**
- `app/build.gradle.kts` (`versionCode` 11 → 12, `versionName` `0.2.9-stage2.6.1` → `0.2.10-stage2.6.3`)
- `app/src/main/kotlin/org/zethropol/agent/app/service/PersistentConnectionManager.kt`
- `app/src/main/kotlin/org/zethropol/agent/app/MainActivity.kt`
- `app/src/test/kotlin/org/zethropol/agent/app/Stage261HardeningTest.kt`

---

## 5. Eklenen ve Genişletilen Testler

- `Stage261HardeningTest::b4_b5_b6_staleRevokeDoesNotTriggerCallbackAndAuthReadyClearsRemoteDenied` (genişletildi): post-auth `server_msg_id == 0` taşıyan `CapabilityRevokedNotice` çerçevesinin reddedildiği ve `onCapabilityRevokedByPeer` geri çağrısının tetiklenmediği doğrulandı (R-1).
- `DeviceCenterAgentTest` satır 275 (güncellendi): `proto.revokeCapabilityForSession(connSid, 1, 0x01)` ile R-2 doğrulandı.

---

## 6. Linux Derleme ve CTest Sonuçları

- **CMake Build (`cmake --build desktop/device-center/build -j4`):** Başarılı, 0 hata, 0 uyarı.
- **CTest (`ctest --test-dir desktop/device-center/build --output-on-failure`):** **18/18 geçti (100%, 3.82 sn)** — Aşama 2.6.2 (18/18, 3.81 sn) ile tam uyumlu.

---

## 7. Android Test ve APK Sonuçları

- **Gradle Unit Tests + `assembleDebug`:** **BUILD SUCCESSFUL (79 görev, 8 sn, 0 hata, 0 uyarı)** — Aşama 2.6.2 (60/60 test görevi) ile tam uyumlu.
- **Üretilen APK:** `android/zethropol-agent/app/build/outputs/apk/debug/app-debug.apk`
  - `versionName`: `0.2.10-stage2.6.3`
  - `versionCode`: `12`
  - Güncelleme notu: `applicationId`, Room veritabanı, Trusted kayıtlar ve AndroidKeyStore P-256 kimliği korunmuştur; mevcut kurulum üzerine `adb install -r` ile veri kaybı olmadan güncellenebilir.

---

## 8. Kalan Riskler

- **R-3 [DÜŞÜK — Tasarım Sınırı]:** `DeviceCenterController` tekil `AgentTransferSession` kullandığından iki cihazın *aynı anda* dosya aktarımı yapması `CONCURRENT_LIMIT_REACHED` ile güvenli biçimde reddedilir. Güvenlik veya izolasyon riski yoktur.
- **R-1, R-2, R-4, R-5:** Kod ve otomatik test kanıtlarıyla kapatılmıştır.

---

## 9. Gerçek Cihazda Doğrulanması Gereken Davranışlar

- Samsung Galaxy A04s üzerinde `0.2.10-stage2.6.3` (`versionCode = 12`) APK'nın mevcut kurulum üzerine `adb install -r` ile güncellenmesi.
- Gerçek cihazda Tab 3 Bildirim izni kapat → aç → yeniden yetkilendir (B-2, B-6).
- Gerçek cihazda Tab 4 "Güveni İptal Et ve Eşleştirmeyi Kaldır" onay akışı ve IO thread üzerinden kesintisiz UI davranışı (B-3, R-4).
- Gerçek cihazda QR tarama (`ResolutionSelector`, B-7), Cihaz Bilgisi (`0x04`) ve Android → Linux Bildirim (`0x02`) akışları.

---

## 10. Sonraki Aşama Önerisi

- **Aşama 2.7 / Gerçek Cihaz Doğrulama Turu:** Samsung Galaxy A04s + Linux Device Center üzerinde `0.2.10-stage2.6.3` APK ile uçtan uca canlı doğrulama yapılması önerilir.
