# Zethropol Android Agent — Aşama 2.7.2 Bildirim ve Telemetri Güvenilirliği / UI Hata Görünürlüğü Raporu

**Tarih:** 2026-12-12  
**Durum:** Uygulandı ve otomatik testlerle doğrulandı. APK üretilmedi, commit veya push yapılmadı.

---

## 1. Bildirim Güvenilirliği İncelemesi ve İyileştirme

- **Mevcut davranış doğrulandı:** `POSTED`/`UPDATED`/`REMOVED` sırası, SHA-256 içerik özetiyle yinelenen olay engeli (`NotificationForwardingManager`), `conn_session_id` + `seq` monotonluğu (`AgentWireDispatcher`), `groupingKey` ile güncelleme/kaldırma (`NotificationService`), `SECRET`/OTP/2FA engeli ve `PRIVATE` maskeleme (`NotificationPrivacyFilter` + `DeviceCenterController`) korunmuştur.
- **Giderilen eksik:** `NotificationForwardingManager.onCapabilityUpdated()` içinde ilgisiz bir izin değiştirildiğinde (ör. Telemetri açılıp kapatıldığında) `remoteDenied.set(false)` çağrısı Linux kaynaklı bildirim ret uyarısını erken temizliyordu. Bu satır kaldırıldı; `remoteDenied` artık yalnızca gerçek `AuthReadyAck` onayı (`onRemotePermissionGranted`) veya oturum yenilemesiyle temizlenir.
- **Protokol sınırı (dürüst bildirim):** Mevcut `NotificationEnvelope` (alan 37) tek yönlü event akışıdır (uygulama katmanı ACK/kuyruk yeniden iletimi yoktur). Bağlantı kesiliyken oluşan ve bağlantı gelmeden silinen bildirimler sonradan iletilmez; bağlantı geldiğinde aktif durum çubuğu bildirimleri `syncActiveNotifications()` ile senkronize edilir.

---

## 2. Telemetri Güvenilirliği İncelemesi ve İyileştirme

- **Mevcut davranış doğrulandı:** Pil/şarj, depolama, ağ türü, Android sürüm/API seviyesi, geçersiz değerlerin sıkıştırılması (`DeviceInfoSanitizer`), 60 sn callback kısıtlaması ve 5 dakikalık periyodik senkronizasyon korunmuştur.
- **Giderilen eksik:** `DeviceCenterController::deviceTelemetry()` içinde `isStale` yalnızca `!isOnline` durumuna bakıyordu. Artık `s.updatedAtUtc` 15 dakikadan (900 sn) eskiyse cihaz çevrimiçi olsa bile `isStale = true` olarak işaretlenir; çevrimdışı son bilinen veri de `isStale = true` olarak gösterilmeye devam eder.

---

## 3. UI Hata Görünürlüğü

- Yeni saf Kotlin `AgentStatusMapper` (`android/zethropol-agent/app/src/main/kotlin/org/zethropol/agent/app/ui/AgentStatusMapper.kt`) oluşturuldu ve `MainActivity.kt` Tab 0'a bağlandı.
- Birbirinden ayırt edilebilir, teknik ayrıntı yığmayan, çözüm önerili kullanıcı durumları:
  - Trusted bağlantı yok
  - Servis çalışmıyor (`SERVICE_START`)
  - Servis kullanıcı tarafından durduruldu (`USER_STOPPED`)
  - Ağ bağlantısı yok (`NETWORK_LOST`)
  - Sistem / pil kısıtlaması (`SYSTEM_SUSPENDED`)
  - TLS veya kimlik doğrulama hatası (`AUTH`)
  - Bağlantı yeniden kuruluyor (`RECONNECTING` / `CONNECTING` / `AUTHENTICATING`)
  - Bildirim erişimi kapalı (`notif_system_access`)
  - Bildirim aktarım izni kapalı (`notif_permission`) / Bilgisayarda bildirim izni kapalı (`notif_remote_denied`)
  - Telemetri izni kapalı (`telemetry_permission`)
- Her uyarı kendi bağımsız anahtarıyla yönetilir; bir sorun çözüldüğünde yalnızca kendi uyarısı temizlenir, ilgisiz uyarılar silinmez.

---

## 4. Değiştirilen ve Eklenen Dosyalar

- `android/zethropol-agent/app/src/main/kotlin/org/zethropol/agent/app/ui/AgentStatusMapper.kt` *(yeni)*
- `android/zethropol-agent/app/src/main/kotlin/org/zethropol/agent/app/MainActivity.kt`
- `android/zethropol-agent/app/src/main/kotlin/org/zethropol/agent/app/notifications/NotificationForwardingManager.kt`
- `desktop/device-center/src/ui/DeviceCenterController.cpp`
- `desktop/device-center/tests/DeviceCenterAgentTest.cpp` *(telemetri eskime testi `ctrl.updateDeviceTelemetry()` düzeltmesi)*
- `android/zethropol-agent/app/src/test/kotlin/org/zethropol/agent/app/Stage272NotificationTelemetryUiTest.kt` *(yeni)*

---

## 5. Gizlilik ve Güvenlik Kontrolleri

- `NotificationForwardingManager.onCapabilityUpdated()` içindeki `remoteDenied.set(false)` kaldırılarak ilgisiz izin değişikliklerinde Linux reddi bilgisinin erken silinmesi engellendi; `!isLocalForwardingAllowed()` durumunda `sentHashesByKey.clear()` ile bekleyen/hassas bildirimlerin sızması engellenir.
- 2.6.1'de doğrulanan `onRemotePermissionGranted` ve `onAuthReadyGranted` akışları, `SECRET`/OTP/2FA filtresi, `PRIVATE` maskeleme, Trusted kayıtları, TLS 1.3 + P-256 kimliği ve Room verileri değiştirilmedi.

---

## 6. Bilinen Sınırlamalar ve Gerçek Cihazda Doğrulanacak Senaryolar

- **Protokol sınırı:** `NotificationEnvelope` tek yönlüdür; bağlantı kesikken gelip silinen bildirimler sonradan iletilmez, bağlantı kurulduğunda aktif bildirimler `syncActiveNotifications()` ile eşitlenir.
- **Gerçek cihaz (Samsung Galaxy A04s) doğrulama senaryoları:**
  1. Linux Device Center'da bildirim iznini kapatıp Telemetri iznini açıp kapatırken Android arayüzünde `notif_remote_denied` uyarısının korunduğunun doğrulanması.
  2. 15 dakikadan uzun süre telemetri güncellemesi gelmediğinde çevrimiçi cihazda `isStale = true` görünümü ve yeni snapshot geldiğinde temizlenmesi.
  3. Ağ kesintisi, pil kısıtlaması ve NotificationListener erişimi kapalıyken bağımsız UI uyarılarının eşzamanlı görünürlüğü.

---

## 7. Otomatik Test Sonuçları

- **Linux CMake & CTest:** **18/18 geçti (100%, 3.57 sn)**, 0 hata, 0 uyarı (`device_center_agent_test` içindeki `stage272TelemetryStalenessAndFreshness` dahil).
- **Android Gradle Unit Tests (`./gradlew testDebugUnitTest --offline`):** **BUILD SUCCESSFUL (0 hata)** — `Stage272NotificationTelemetryUiTest` ve önceki tüm Aşama 2.5–2.7.1 testleri geçti.
- **APK:** Üretilmedi (`app-debug.apk` değiştirilmedi).
- **Git:** Commit veya push yapılmadı.
