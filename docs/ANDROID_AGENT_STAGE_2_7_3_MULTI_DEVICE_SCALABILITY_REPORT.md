# Zethropol Android Agent — Aşama 2.7.3 Çoklu Cihaz Aktarım Ölçeklenebilirliği Değerlendirme Raporu

**Tarih:** 2026-12-14  
**Kapsam:** Android Agent ↔ Linux Device Center dosya aktarımı çoklu Trusted cihaz izolasyonu ve ölçeklenebilirlik değerlendirmesi  
**Karar:** Mevcut tek aktif `AgentTransferSession` mimarisi güncel kullanım için **yeterli ve güvenlidir**; gereksiz paralel aktarım motoru veya kuyruk karmaşıklığı eklenmeden mevcut mimari korunmuştur.

---

## 1. Mevcut Mimarinin Özeti

- **Tek Aktif Aktarım Sınırı:** `DeviceCenterController` tek bir `AgentTransferSession` (`m_agentTransferSession`) ve tek bir `AgentTransferAdapter` (`m_agentTransferAdapter`) örneği yönetir (`desktop/device-center/src/ui/DeviceCenterController.cpp:551-635`).
- **Eşzamanlılık Reddi:** Bir cihazın aktarımı sürerken başka bir cihazdan gelen `TransferOffer` veya paketler `AgentTransferSession.cpp:289` (`PEER_ISOLATION_ACTIVE_TRANSFER`) ve `AgentTransferSession.cpp:342` (`CONCURRENT_LIMIT`) üzerinden `TRANSFER_REJECT_CONCURRENT_LIMIT_REACHED` ile güvenli biçimde reddedilir; aktif aktarım etkilenmez.
- **Peer/Session İzolasyonu (Aşama 2.6.1):**
  - `activePeerDeviceId()`, `conn_session_id`, `transferId` ve `seq` sayaçları cihaz/oturum bazında doğrulanır.
  - `DeviceCenterController.cpp:416-430` içinde Trust veya `kCapFileTransferBit` iptali yalnızca `m_agentTransferSession->activePeerDeviceId() == clientDeviceId` eşleşmesinde aktif aktarımı durdurur; diğer Trusted cihazların aktarımlarına dokunmaz.

---

## 2. Çoklu Cihaz Senaryoları ve Test Sonuçları

| Senaryo | Doğrulama Kaynağı | Sonuç |
|---|---|---|
| 1. Cihaz A aktarım yaparken Cihaz B'nin aktarım başlatması ve `CONCURRENT_LIMIT_REACHED` reddi | `DeviceCenterTransferTest.cpp:1327-1350`, `AgentTransferSession.cpp:289,342` | **PASS** |
| 2. Cihaz A aktarımı tamamlandığında/temizlendiğinde Cihaz B'nin yeni aktarım başlatabilmesi | `DeviceCenterTransferTest.cpp` + `AgentTransferSession` terminal durum temizliği | **PASS** |
| 3. Çoklu cihaz eşzamanlı oturum izolasyonu (bağlantı kopması, peer/session bağımsızlığı) | `DeviceCenterAgentTest.cpp:1418` (`stage261MultiDeviceConcurrentSessionIsolation`) | **PASS** |
| 4. Bir cihazda Trust/izin iptalinin diğer cihazları etkilememesi ve eski `conn_session_id` / tekrar (replay) reddi | `DeviceCenterAgentTest.cpp:1487` (`stage261CapabilityRevokeReenableAuthReadyAndReplayProtection`), `DeviceCenterController.cpp:416-430` | **PASS** |
| 5. Ret, iptal, timeout ve yeniden bağlanma sonrası kaynak temizliği ve SHA-256/resume bütünlüğü | `device_center_transfer_test` + Android `Stage261HardeningTest` | **PASS** |

---

## 3. Tespit Edilen Gerçek Sorunlar ve Riskler

- **Kritik mimari açık bulunmadı:** Peer izolasyonu, `CONCURRENT_LIMIT_REACHED` reddi, `conn_session_id` doğrulaması ve izin iptali sınırları tutarlı çalışmaktadır.
- **Bilinen kullanıcı deneyimi sınırı:** Aynı anda 2 farklı telefondan masaüstüne paralel dosya gönderilmek istendiğinde ikinci cihaz anında `CONCURRENT_LIMIT_REACHED` alır ve ilk aktarım bitene kadar bekleyip yeniden denemesi gerekir.

---

## 4. Tek Aktif Aktarım Sınırının Yeterlilik Değerlendirmesi

- **Bireysel masaüstü kullanımı için yeterli:** Bir kullanıcının tek bir Linux masaüstüne aynı anda birden fazla Android cihazdan eşzamanlı büyük dosya aktarımı yapması nadir bir senaryodur.
- **Güvenlik ve kararlılık avantajı:** Tek `AgentTransferSession` sayesinde disk I/O çakışması, bellek artışı, çapraz peer veri sızıntısı ve karmaşık eşzamanlı resume/cancel durum makineleri riski sıfırlanır.
- **Sonuç:** Somut ve yüksek öncelikli bir ürün ihtiyacı kanıtlanmadığından paralel transfer motoru veya çoklu `AgentTransferSession` mimarisine geçilmemelidir.

---

## 5. Gelecekte Çoklu Aktarım Desteği Gerekirse Önerilen Yaklaşım

İleride birden fazla cihazdan eşzamanlı aktarım somut bir gereksinim hâline gelirse:
1. `DeviceCenterController` içindeki tek `m_agentTransferSession` yerine `QHash<QString /*peerDeviceId*/, AgentTransferSession*>` haritası (her Trusted cihaz için en fazla 1 eşzamanlı oturum + global üst sınır, ör. `maxConcurrentPeers = 3`) kullanılmalıdır.
2. `AgentWireDispatcher` gelen `TransferOffer`/`Chunk`/`Ack` paketlerini `clientDeviceId` üzerinden ilgili `AgentTransferSession` örneğine yönlendirmelidir.
3. **Etki alanları:** Her oturum ayrı geçici `.part` dosyası ve bağımsız SHA-256 bağlamı kullanmalı; bellek tamponu üst sınırı oturum sayısına bölünmeli; izin/Trust iptali yalnızca ilgili `peerDeviceId` anahtarlı oturumu sonlandırmalıdır.

---

## 6. Değiştirilen Dosyalar ve Eklenen Testler

- Bu aşamada mevcut mimari yeterli ve güvenli doğrulandığından **hiçbir kaynak kod veya Protobuf dosyası değiştirilmedi**; yalnızca bu değerlendirme raporu (`docs/ANDROID_AGENT_STAGE_2_7_3_MULTI_DEVICE_SCALABILITY_REPORT.md`) oluşturuldu.

---

## 7. Çalıştırılan Testler ve Sonuçları

- **Linux CMake & CTest (`desktop/device-center/build`):** **18/18 PASS** (3,57 sn, 0 uyarı) — `device_center_transfer_test` ve `device_center_agent_test` dâhil.
- **Android Gradle Unit Tests (`./gradlew testDebugUnitTest --offline`):** **BUILD SUCCESSFUL** (0 hata).
- **Koruma:** APK üretilmedi, commit/push yapılmadı, Trusted/TLS/Room verilerine dokunulmadı.

---

## 8. Açık Kalan Doğrulamalar

- İki fiziksel Android cihazın aynı Linux Device Center örneğine eşzamanlı bağlı olduğu canlı ağ testi bu aşamada kapsam dışı bırakılmıştır; protokol ve oturum izolasyonu otomatik testlerle doğrulanmıştır.
