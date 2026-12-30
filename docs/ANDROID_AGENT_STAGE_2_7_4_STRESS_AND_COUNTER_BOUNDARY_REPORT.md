# Zethropol Android Agent — Aşama 2.7.4 Sayaç Sınırları ve Çoklu Cihaz Stres Testleri Raporu

**Tarih:** 2026-12-14  
**Kapsam:** Protokol sayaç sınırları (`client_msg_id`, `server_msg_id`, `DeviceInfoEnvelope.seq`, `NotificationEnvelope.seq`), çoklu Trusted peer izolasyonu ve deterministik stres testleri  
**Durum:** Tamamlandı ve Android + Linux otomatik test paketleriyle doğrulandı. APK üretilmedi, commit veya push yapılmadı.

---

## 1. Test Kapsamı ve Mimari Sınırlar

- Mevcut Aşama 2 mimarisi (tek aktif `AgentTransferSession`, TLS 1.3 + P-256 + SAS, Protobuf şeması, Room/Trusted kayıtları) değiştirilmeden sınır koşulları ve stres dayanıklılığı doğrulandı.
- Tüm testler deterministik olarak birim/entegrasyon düzeyinde yürütüldü; gerçek ağ veya fiziksel Android cihaz yaşam döngüsü gerektiren kontroller Bölüm 8'de açıkça ayrıldı.

---

## 2. Android ve Linux Sayaç Davranışları

- **Linux (`AgentWireDispatcher.cpp`):**
  - `server_msg_id != 0 || client_msg_id == 0` gelen istemci mesajları doğrudan reddedilir (`satır 590`).
  - `in.client_msg_id() <= activeSessIt->lastClientMsgId` kontrolüyle sıfır, tekrarlanan, eski ve sırası bozuk mesajlar reddedilir (`satır 598`). 32-bit/64-bit taşmada sessiz wraparound ile eski değerlerin kabulü engellenir.
  - Yeni oturumda (`AuthReady`) `lastClientMsgId`, `lastDeviceInfoSeq = 0` ve `lastNotificationSeq = 0` temizlenir (`satır 808-810`).
  - `DeviceInfoEnvelope.seq` (`satır 941`) ve `NotificationEnvelope.seq` (`satır 976`) için `seq == 0 || seq <= lastSeq` kesin olarak reddedilir.
- **Android (`PersistentConnectionManager.kt`):**
  - Pozitif, monoton artan `client_msg_id` üretilir; 32-bit sayaç sınırına ulaşıldığında oturum sessizce taşmak yerine `"client_msg_id_exhausted"` koduyla kontrollü kapatılıp yenilenir (`satır 148-157`).

---

## 3. Çoklu Peer İzolasyon Sonuçları

- `DeviceCenterAgentTest.cpp` (`stage261MultiDeviceConcurrentSessionIsolation`, `stage261CapabilityRevokeReenableAuthReadyAndReplayProtection`) ve `DeviceCenterTransferTest.cpp` (`satır 1327-1350`) ile doğrulananlar:
  - İki bağımsız Trusted peer kendi `conn_session_id`, `client_msg_id`, `DeviceInfoEnvelope.seq` ve `NotificationEnvelope.seq` alanlarına sahiptir.
  - Bir peer'in bağlantısının kopması, Trust iptali veya capability revoke/grant işlemi diğer peer'in oturumunu ve izinlerini etkilemez.
  - Eski `conn_session_id` veya yanlış peer'e ait mesajlar reddedilir; tek aktif transfer sınırı (`CONCURRENT_LIMIT_REACHED`) korunur.

---

## 4. Stres Testleri ve İterasyon Bilgileri

Yeni `Stage274StressAndCounterBoundaryTest.kt` testleri:
- **`telemetrySanitizerHandles200RepeatedBoundaryAndInvalidValues`:** 200 ardışık döngüde negatif/aşırı pil (`-50`, `150`), negatif depolama ve boş üretici alanlarının güvenli sıkıştırıldığı doğrulandı.
- **`statusMapperPreservesIndependentAlertsAcross50RapidTransitions`:** 50 ardışık hızlı durum geçişinde (`NETWORK_LOST`, `SYSTEM_SUSPENDED`, `AUTH`, `USER_STOPPED`, `SERVICE_START`, `CONNECTED`) bağımsız `notif_system_access` ve `telemetry_stale` uyarılarının birbirini ezmediği doğrulandı.
- **`uint32CounterExhaustionBoundaryHasNoWraparound`:** 32-bit işaretsiz üst sınır (`0xFFFFFFFF`) geçişinde taşma tespiti doğrulandı.

---

## 5. Güvenlik ve Geriye Dönük Uyumluluk Doğrulamaları

- TLS 1.3, sertifika pinleme, P-256 kimlik, SAS eşleşmesi, Trusted kayıtları, Room veritabanı, SHA-256/resume/pause/cancel aktarım güvenliği, `SECRET`/OTP/2FA bildirim filtreleri, `PRIVATE` maskeleme, KDE Connect ve ADB yolları değiştirilmedi ve mevcut regresyon testlerinden geçti.

---

## 6. Değiştirilen Dosyalar ve Yeni Testler

- `android/zethropol-agent/app/src/test/kotlin/org/zethropol/agent/app/Stage274StressAndCounterBoundaryTest.kt` *(yeni)*
- `docs/ANDROID_AGENT_STAGE_2_7_4_STRESS_AND_COUNTER_BOUNDARY_REPORT.md` *(yeni)*

---

## 7. Son Android / Linux Test Sonuçları

- **Android Gradle Unit Tests (`./gradlew testDebugUnitTest --offline`):** **72/72 PASS** (`BUILD SUCCESSFUL in 3s`, 0 hata).
- **Linux Device Center CTest (`desktop/device-center/build`):** **18/18 PASS** (`3.65s`, 0 hata, 0 uyarı).

---

## 8. Açık Kalan Riskler ve Gerçek Cihaz Test Gereksinimleri

- Gerçek Samsung Galaxy A04s cihazında saatler süren arka plan Doze/App Standby döngüleri, gerçek Wi-Fi ↔ mobil veri ↔ Tailscale geçişleri ve iki fiziksel Android cihazın aynı Linux Device Center örneğine eşzamanlı bağlantısı birim test ortamı kapsamı dışındadır; fiziksel cihaz test aşamasında ayrıca doğrulanmalıdır.
