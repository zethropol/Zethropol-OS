# Zethropol Android Agent — Aşama 2.6.4 Nihai Doğrulama ve Aşama 2.7 Yol Haritası

**Tarih:** 2026-12-12  
**Çalışma Modu:** Salt okunur nihai doğrulama ve Aşama 2.7 planlaması (hiçbir kaynak kod değiştirilmedi, APK üretilmedi/yüklenmedi, Room/TLS/Trusted kayıtlarına dokunulmadı, commit/push yapılmadı).  
**Dayanak Raporlar:**
- `docs/ANDROID_AGENT_STAGE_2_6_INTEGRATION_AUDIT.md`
- `docs/ANDROID_AGENT_STAGE_2_6_1_HARDENING_REPORT.md`
- `docs/ANDROID_AGENT_STAGE_2_6_2_VERIFICATION_REPORT.md`
- `docs/ANDROID_AGENT_STAGE_2_6_3_REMEDIATION_REPORT.md`

---

## 1. R-1–R-5 Nihai Bağımsız Doğrulama Sonuçları

| Risk | Önem | Durum | Doğrulama Kanıtı |
|---|---|---|---|
| **R-1** (`server_msg_id == 0` / eski / yinelenen) | ORTA | **KAPATILDI VE DOĞRULANDI** | `PersistentConnectionManager.kt` (`handleIncomingFrame`: `env.clientMsgId != 0 \|\| env.serverMsgId <= 0` ve `env.serverMsgId <= prevSrvId` reddi); `Stage261HardeningTest::b4_b5_b6_staleRevokeDoesNotTriggerCallbackAndAuthReadyClearsRemoteDenied` |
| **R-2** (`m_lastActiveConnSessionId` ve 2-arg `revokeCapability`) | DÜŞÜK | **KAPATILDI VE DOĞRULANDI** | `AgentProtocolSession.h/.cpp` içinden tamamen kaldırıldı; tüm revokasyonlar `revokeCapabilityForSession(connSessionId, ...)` üzerinden yürütülüyor; `DeviceCenterAgentTest` |
| **R-3** (Tekil `AgentTransferSession` eşzamanlı transfer sınırı) | DÜŞÜK | **TASARIM SINIRI (KORUNDU)** | `AgentTransferSession` ikinci eşzamanlı cihazı deterministik biçimde `TRANSFER_REJECT_CONCURRENT_LIMIT_REACHED` ile reddeder ve kaynak/kilit sızıntısı oluşturmaz (`DeviceCenterTransferTest::stage25102EarlyRejectPeerRoutingAndOverwrite`) |
| **R-4** (Tab 4 güven iptali IO dispatcher) | DÜŞÜK | **KAPATILDI VE DOĞRULANDI** | `MainActivity.kt` Tab 4 `confirmButton` içinde `rememberCoroutineScope()` + `withContext(Dispatchers.IO)` ile `TrustRevocationController.revokeDesktopTrust()` ana iş parçacığından ayrıldı |
| **R-5** (32-bit sayaç taşması) | DÜŞÜK | **KAPATILDI VE DOĞRULANDI** | `PersistentConnectionManager.kt` (`nextClientMsgId`, `handleIncomingFrame`) ve `AgentWireDispatcher.cpp` (`onBinaryFrame`, `sendSessionHello`) içinde `Int.MAX_VALUE` / `std::numeric_limits<quint32>::max()` sınırında sessiz sarma yerine kontrollü oturum sonlandırma/yenileme uygulanıyor |

---

## 2. Çoklu Cihaz ve Transfer İzolasyonu Doğrulaması

- **Bağımsız bağlantılar & oturum/capability izolasyonu:** `AgentProtocolSession::m_activeSessionsByPeer` ve `m_revokedMasksBySession` her Trusted cihaz için ayrı `conn_session_id` ve ayrı revokasyon maskesi tutar (`DeviceCenterAgentTest::stage261MultiDeviceConcurrentSessionIsolation`).
- **Eşzamanlı transfer istekleri:** İki Trusted cihaz (`devA`, `devB`) aynı anda transfer başlattığında `devA` aktarımı sürerken `devB` deterministik biçimde `TRANSFER_REJECT_CONCURRENT_LIMIT_REACHED` ile reddedilir (`DeviceCenterTransferTest::stage25102EarlyRejectPeerRoutingAndOverwrite`).
- **Transfer kilidi temizliği:** Aktarım tamamlandığında, iptal edildiğinde, hata oluştuğunda veya bağlantı koptuğunda (`onConnectionLost`) kilit temizlenir ve sonraki geçerli aktarım kabul edilir (`device_center_transfer_test`).

---

## 3. Önceki Özelliklerin Bütünlüğü

Dosya aktarımı (`0x01`, receiver-decides, 64 KiB chunk, 128 KiB frame, SHA-256, pause/resume/cancel), Android → Linux bildirim aktarımı (`0x02`, `POSTED`/`UPDATED`/`REMOVED`, `SECRET`/`PRIVATE`/OTP filtresi), Linux → Android bildirim aktarımı (`services/phone-bridge` izole), cihaz bilgisi telemetrisi (`0x04`), QR + SAS eşleştirme, TLS 1.3 sertifika pinleme ve P-256 Trusted kimlikleri tüm otomatik testlerle korunmuştur.

---

## 4. Taze Derleme ve Otomatik Test Sonuçları

| Paket / Komut | Aşama 2.6.2 | Aşama 2.6.3 | Aşama 2.6.4 (Taze Koşum) |
|---|---|---|---|
| Linux CMake Build | 0 hata, 0 uyarı | 0 hata, 0 uyarı | `ninja: no work to do.`, 0 hata, 0 uyarı |
| Linux CTest | 18/18 (3.81 sn) | 18/18 (3.82 sn) | **18/18 (100%, 3.83 sn)** |
| Android Gradle Unit Tests (`--rerun-tasks`) | 60/60 (19 sn), 0 uyarı | 79 görev (APK dâhil, 8 sn) | **60/60 (13 sn), 0 hata, 0 uyarı** |
| Mevcut APK (`app-debug.apk`) | `0.2.9-stage2.6.1` | `0.2.10-stage2.6.3` (`v12`, `31M`) | Dokunulmadı (`Ara 12 19:49`, `31M`) |

---

## 5. Kalan Riskler ve Tasarım Sınırları

- **Açık güvenlik açığı:** Yoktur (B-1–B-7 ve R-1, R-2, R-4, R-5 kapatılmıştır).
- **Bilinen tasarım sınırı (R-3):** Linux `DeviceCenterController` tekil `AgentTransferSession` kullanır; eşzamanlı ikinci transfer güvenli biçimde `CONCURRENT_LIMIT_REACHED` ile reddedilir.

---

## 6. Gerçek Cihaz Doğrulamasına Bırakılan Maddeler (Otomatik Testlerden Ayrı)

Aşağıdaki maddeler otomatik birim/entegrasyon testlerinde doğrulanmış olsa da **gerçek cihazda (Samsung Galaxy A04s)** henüz doğrulanmamıştır:
1. `0.2.10-stage2.6.3` (`versionCode = 12`) APK'nın mevcut kurulum üzerine veri kaybı olmadan güncellenmesi (`adb install -r`) ve mevcut Trusted eşleştirmenin korunması.
2. Tab 3 Bildirim izni kapat → aç → yeniden yetkilendir ve Linux ret uyarısının temizlenmesi (B-2, B-6).
3. Tab 4 "Güveni İptal Et ve Eşleştirmeyi Kaldır" onay penceresi, IO thread akıcılığı ve yeniden başlatma kalıcılığı (B-3, R-4).
4. CameraX `ResolutionSelector` ile gerçek kamerada QR tarama (B-7).
5. Cihaz Bilgisi (`0x04`) ve Android → Linux Bildirim (`0x02`) canlı uçtan uca akışı.

---

## 7. Aşama 2.7 Yol Haritası

Tamamlanmış özellikler (eşleştirme, TLS 1.3 pinleme, iki yönlü dosya aktarımı, telemetri, iki yönlü bildirim aktarımı, çoklu cihaz oturum izolasyonu) kapsam dışında tutulmuş; Huawei MatePad T10s ve iOS açılmamıştır.

### Aşama 2.7.1 — Canlı Cihaz Doğrulama ve Pil/Servis Dayanıklılığı
- **Hedef:** Samsung Galaxy A04s üzerinde `0.2.10-stage2.6.3` APK ile Aşama 2.5.11.2–2.6.3 canlı doğrulamasını tamamlamak; One UI pil optimizasyonu / Doze altında `AgentForegroundService` yeniden bağlanma davranışını sertleştirmek.
- **Kapsam:** Pil optimizasyonu durumu göstergesi, ağ geçişi (Wi-Fi ↔ Tailscale) reconnect gecikme/backoff ince ayarı, canlı cihaz hata/log kontrolü.
- **Bağımlılıklar:** Aşama 2.6.4 tamamlanması.
- **Tamamlanma Koşulları:** Bölüm 6'daki 5 canlı cihaz maddesinin tamamı geçer; ağ değişiminde kesintisiz otomatik yeniden bağlanma doğrulanır.

### Aşama 2.7.2 — Bildirim ve Telemetri Güvenilirliği ile UI Hata Görünürlüğü
- **Hedef:** Uzun süreli oturumlarda bildirim senkronizasyonu ve kullanıcıya dönük hata/durum geri bildirimini iyileştirmek.
- **Kapsam:** Bildirim yeniden bağlantı sonrası toplu senkronizasyon (burst) hız sınırlaması, Android Tab 1/3/4 üzerinde bağlantı/izin/iptal hataları için tutarlı durum kartları, telemetri yenileme zaman damgası görünürlüğü.
- **Bağımlılıklar:** Aşama 2.7.1.
- **Tamamlanma Koşulları:** Linux CTest + Android Gradle birim testleri genişletilir ve geçer; gizlilik filtresi (SECRET/PRIVATE/OTP) regresyonu 0.

### Aşama 2.7.3 — Çoklu Cihaz Aktarım Ölçeklenebilirliği (İsteğe Bağlı / R-3)
- **Hedef:** İhtiyaç duyulduğunda iki Trusted Android cihazının aynı anda dosya aktarımı yapabilmesini sağlamak.
- **Kapsam:** `DeviceCenterController` içinde peer bazlı `AgentTransferSession` havuzu ve QML çoklu aktarım listesi görünümü.
- **Bağımlılıklar:** Aşama 2.7.1.
- **Tamamlanma Koşulları:** İki eşzamanlı cihazdan paralel dosya aktarımı SHA-256 doğrulamasıyla tamamlanır; mevcut tekil transfer testleri ve receiver-decides politikası korunur.

### Aşama 2.7.4 — Otomatik Test Kapsamı ve Uzun Süreli Kararlılık Testleri
- **Hedef:** Protokol sayaç sınırları, çoklu cihaz yükü ve uzun süreli oturum kararlılığı için otomatik test derinliğini artırmak.
- **Kapsam:** 32-bit sayaç sınır/yenileme birim testleri (Android + Linux), çoklu cihaz eşzamanlı bildirim + telemetri + transfer stres testi.
- **Bağımlılıklar:** Aşama 2.7.2.
- **Tamamlanma Koşulları:** Tüm yeni stres/sınır testleri Linux CTest ve Android Gradle paketlerinde deterministik olarak geçer.
