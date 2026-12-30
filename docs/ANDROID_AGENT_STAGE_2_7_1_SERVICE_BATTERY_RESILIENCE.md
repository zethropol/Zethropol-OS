# Zethropol Android Agent — Aşama 2.7.1 Android Servis ve Pil Dayanıklılığı

**Tarih:** 2026-12-12  
**Durum:** Uygulandı ve otomatik testlerle doğrulandı. Gerçek cihaz testi yapılmadı (toplu oturuma bırakıldı). Commit/push yapılmadı. **APK üretilmedi** (`versionCode = 12`, `0.2.10-stage2.6.3` değişmedi).

---

## 1. Mevcut Davranış ve Tespit Edilen Riskler (değişiklik öncesi)

| # | Bileşen | Bulgu | Etki |
|---|---|---|---|
| S-1 | `PersistentConnectionManager` | Kapatılan WebSocket'in `onClosed`/`onFailure` olayları, yeni bağlantıyı da yıkıyordu (soket başına kimlik yok). `disconnectByUser → resume` veya ağ değişiminde yeni oturum yanlışlıkla sıfırlanıp ikinci bir reconnect planlanabiliyordu. | Yinelenen reconnect / bağlantı fırtınası |
| S-2 | `userDisconnected` | Yalnızca bellekteydi. `START_STICKY` ile süreç yeniden başlatılınca kullanıcının durdurduğu bağlantı **otomatik yeniden bağlanıyordu**. | Gereksinim ihlali |
| S-3 | Ağ callback'i | `registerNetworkCallback` (tüm ağlar): Wi-Fi aktifken mobil ağ kaybı sağlıklı oturumu düşürüyordu; Wi-Fi↔mobil geçişinde eski ağa bağlı soket canlı kalıyordu; dalgalanan ağda anında ve sınırsız reconnect. | Gereksiz kesinti / kaynak tüketimi |
| S-4 | Android 15 (target 35) | `dataSync` FGS ~6 saat sınırı için `onTimeout` yoktu; `startForeground` istisnası yakalanmıyordu. | ANR / çökme riski |
| S-5 | Servis başlatma | `initializeOnce` hata verirse `initialized=true` kalıyor ve durum kullanıcıya yansımıyordu. `serviceExecutor.execute` `onDestroy` ile yarışabiliyordu. | Sessiz arıza |
| S-6 | DeviceInfo | `ACTION_BATTERY_CHANGED` her %1'de snapshot gönderimini tetikliyordu; aynı oturumda tekrar `CONNECTED` yayını zorunlu (force) yeniden gönderim yapıyordu. | Gereksiz iş / trafik |
| S-7 | Güven iptali | `ACTION_REVOKE_TRUST` `disconnectByUser()` çağırıyordu → kalıcı hâle gelseydi başka Trusted bilgisayara bağlanmayı da engelleyecekti. | Yan etki |
| S-8 | Durum görünürlüğü | Hata türü (kullanıcı durdurma / ağ / sistem askıya alma / servis başlatma / taşıma / kimlik) ayırt edilemiyordu; Doze/pil tasarrufu bağlantı hatasından ayrılmıyordu. | Yanıltıcı durum |

Zaten sağlam bulunanlar (değiştirilmedi): paralel bağlantıyı engelleyen `connectingOrConnected` CAS, üstel backoff + jitter, WorkManager/WakeLock kullanılmaması (0 kullanım), receiver/callback'lerin `onDestroy`'da güvenli kaldırılması, `NotificationForwardingManager` içerik özeti (hash) ile yinelenen bildirim engeli, aktarım resume mekanizması (`onConnectionLostCallback → AndroidTransferEngine.onConnectionLost`).

---

## 2. Uygulanan Değişiklikler

**`PersistentConnectionManager.kt`**
- **Soket nesli (generation):** Her `connectToPeer`/`closeActiveSocket` nesli artırır; eski dinleyicinin `onOpen/onMessage/onClosed/onFailure` olayları yok sayılır (S-1).
- **Kalıcı kullanıcı durdurma:** `userDisconnectedInitial` + `onUserDisconnectedChanged` (S-2).
- **`onDefaultNetworkChanged()`**: bayat soketi bırakıp tek seferde yeniden bağlanır (S-3).
- **`onNetworkAvailable()` hız sınırı:** `networkReconnectMinIntervalMs` (varsayılan 2 sn); çok erken tetikleme **düşürülmez, ertelenir** (S-3).
- **`suspendBySystem()`**: sistem askıya alması; reconnect planlamaz, kullanıcı bayrağına dokunmaz; `shutdown()` bu durumu ezmez (S-4, S-8).
- **`disconnectForTrustRevocation()`**: kullanıcı-durdurma bayrağını işaretlemeden oturumu kapatır, varsa diğer Trusted bilgisayara bağlanır (S-7).
- **`reconnectIfDisconnected()`**: Doze/pil tasarrufu çıkışında yalnızca bağlantı yoksa yeniden dener.
- **`AgentFailureKind`** (`USER_STOPPED`, `NETWORK_LOST`, `SYSTEM_SUSPENDED`, `SERVICE_START`, `TRANSPORT`, `AUTH`) `AgentConnectionSnapshot.failureKind` alanı olarak eklendi (varsayılan `NONE`; geriye dönük uyumlu) (S-8).

**`AgentForegroundService.kt`**
- Kalıcı kullanıcı-durdurma bayrağı `SharedPreferences` (`zethropol_agent_service_state`) ile bağlandı; yeni eşleştirme `resumeConnect` ile bayrağı temizler (`MainActivity.onTrusted`).
- `registerDefaultNetworkCallback` + `NetworkTransitionTracker`: yalnızca varsayılan ağın kaybı oturumu düşürür; çifte kayıt koruması.
- `onTimeout(startId, fgsType)` (Android 15): `suspendBySystem` + `stopSelf`; `startForeground` istisnası yakalanır → `SERVICE_START` durumu, `START_NOT_STICKY` (S-4).
- `initializeOnce` hata yakalama: `initialized` sıfırlanır, `ERROR/SERVICE_START` durumu yayınlanır (S-5).
- `runOnService`: `RejectedExecutionException` ve callback istisnalarını yutar (S-5).
- Pil/güç alıcısı: `ACTION_POWER_SAVE_MODE_CHANGED` ve `ACTION_DEVICE_IDLE_MODE_CHANGED` eklendi; durum metni `PowerStateHint` ile Doze/pil tasarrufu bağlamı taşır; Doze çıkışında `reconnectIfDisconnected`. Çifte kayıt koruması.
- Aynı metin/aktarım durumu için bildirim güncellemesi atlanır (reconnect döngüsünde bildirim gürültüsü yok).
- WakeLock/WorkManager **eklenmedi** (gereksiz).

**`ServiceResilienceSupport.kt` (yeni):** `NetworkTransitionTracker`, `PowerStateHint` (Android çerçevesinden bağımsız, birim test edilebilir).

**`DeviceInfoCollector.kt` (`DeviceInfoSyncManager`)**
- `minNonForcedIntervalMs` (serviste 60 sn): sık pil/ağ callback'leri kısıtlanır; zorunlu (`force`) gönderimler etkilenmez.
- Aynı oturumda tekrarlanan `onSessionConnected()` artık zorunlu yeniden gönderim yapmaz.
- **5 dakikalık periyodik senkronizasyon korundu**: sistem alarmı/wake lock kullanmaz, yalnızca bağlı oturumda çalışır, aynı snapshot tekrar gönderilmez; ek sıklık düşürme gerekmedi.

**`MainActivity.kt`:** eşleştirme tamamlanınca `startOrSync` yerine `resumeConnect` (önceki kullanıcı durdurmasını temizler).

---

## 3. Eklenen Testler (`Stage271ServiceResilienceTest`, 16 test, 0 hata)

| Senaryo | Test |
|---|---|
| Servisin/başlatma isteğinin çoklu çağrılması → tek WebSocket | `repeatedStartRequestsCreateOnlyOneWebSocket` |
| Kontrollü durdurma/yeniden başlatma; eski soket olayları yeni bağlantıyı etkilemez | `staleSocketCallbacksNeverAffectTheNewConnection` |
| Kullanıcı durdurması kalıcı ve yeniden başlatmadan sonra korunur | `userStopIsPersistedAndSurvivesServiceRestart` |
| Trusted/Room kayıtları yeniden başlatma/durdurma döngülerinde korunur | `trustAndRoomRecordsSurviveServiceRestartAndStopCycles` |
| Ağ kesilip geri gelir → tam bir yeni soket | `networkLossThenReturnReconnectsExactlyOnceWithoutDuplicateSockets` |
| Dalgalanan ağ → fırtına yok | `flappingNetworkIsRateLimitedInsteadOfStormingReconnects` |
| Varsayılan ağ geçişi → bayat soket kapanır, tek reconnect | `defaultNetworkSwitchDropsStaleSocketAndReconnectsOnce` |
| Ağ izleyici: ikincil ağ kaybı yok sayılır | `networkTrackerIgnoresLossOfNonDefaultNetworkAndDetectsRealSwitch` |
| Sistem askıya alma ≠ hata ≠ kullanıcı durdurma | `systemSuspensionIsNotAFailureNorAUserStop` |
| Güven iptali kullanıcı-durdurma sayılmaz, diğer Trusted korunur | `trustRevocationTeardownDoesNotMarkUserStopAndHonoursOtherTrustedDesktops` |
| Doze çıkışı recovery, yinelenen soket yok | `reconnectIfDisconnectedRecoversAfterDozeWithoutDuplicates` |
| Aktarım resume kancası (bağlantı kaybı bildirimi) çalışır | `activeTransferResumeHookStillFiresOnConnectionLoss` |
| DeviceInfo kısıtlama + tekrar `CONNECTED`'da yinelenmeme | `deviceInfoIsThrottledAndNotDuplicatedOnRepeatedConnectedPublish` |
| Bildirim yinelenmesi + OTP/SECRET filtresi korunur | `notificationsAreNotDuplicatedAndSensitiveOnesStayFiltered` |
| Hata türleri ayırt edilebilir | `failureKindsAreDistinguishable` |
| Pil/Doze durum ipucu | `powerHintAnnotatesOnlyDisconnectedStatesAndNeverDuplicates` |

Mevcut aktarım (`AndroidTransferEngineTest`, `Stage25102…`, `Stage25104…`, `Stage2510ResilienceTest`), bildirim (`Stage25113…`), telemetri (`Stage25112…`) ve güvenlik (`Stage261HardeningTest`) testleri değiştirilmeden geçmeye devam etti.

---

## 4. Test Sonuçları

| Paket | Önceki (2.6.4) | Şimdi |
|---|---|---|
| Android Gradle unit tests (`testDebugUnitTest` + modül testleri) | BUILD SUCCESSFUL, 0 hata | **BUILD SUCCESSFUL, 0 hata**; yeni 16 test dâhil, 0 başarısız |
| Linux CMake/CTest (Linux kodu değişmedi) | 18/18 (3.83 sn) | **18/18 (3.86 sn)** |

APK üretilmedi; `compileDebugKotlin` ve `compileDebugUnitTestKotlin` başarılı.

---

## 5. Kalan Riskler ve Sınırlar

1. **Android bileşenleri JVM'de doğrulanamıyor:** `AgentForegroundService` yaşam döngüsü (`onStartCommand` çoklu çağrı, `onTimeout`, `registerDefaultNetworkCallback`, `BroadcastReceiver` kayıt/silme, `SharedPreferences`) projede Robolectric/instrumentation olmadığı için yalnızca kod incelemesi ve çıkarılmış saf mantık testleriyle (`NetworkTransitionTracker`, `PowerStateHint`, yönetici testleri) doğrulandı. Gerçek cihaz/emülatör gerekir.
2. `onTimeout` sonrası dataSync FGS, uygulama ön plana alınana kadar arka plandan yeniden başlatılamaz (Android 15 kuralı); bağlantı kullanıcı uygulamayı açınca kurulur. Bu platform sınırıdır.
3. Servis yeniden başlatıldığında `NotificationForwardingManager` hash önbelleği bellekte olduğundan etkin bildirimler bir kez yeniden `POSTED` gönderilir; Linux tarafında `grouping key` ile güncelleme olarak işlenir (ek tekrar bildirimi üretmez, önceki davranışla aynı).
4. Pil optimizasyonu muafiyeti (`REQUEST_IGNORE_BATTERY_OPTIMIZATIONS`) bilinçli olarak eklenmedi; kullanıcı onayı/Play politikası gerektirir, sonraki aşamada UI ile ele alınabilir.
5. R-3 tasarım sınırı (tek `AgentTransferSession`) korundu.

---

## 6. Gerçek Cihazda Sonradan Doğrulanması Gereken Maddeler (Samsung Galaxy A04s)

- Servis çoklu başlatma: uygulama aç/kapat, bildirimden dönüş; tek bağlantı.
- Wi-Fi ↔ mobil/Tailscale geçişi ve uçak modu aç/kapa: tek reconnect, kesinti süresi.
- Pil tasarrufu ve Doze'da durum metni (ipucu) ve Doze çıkışında otomatik toparlanma.
- "Bağlantıyı kes" sonrası uygulamayı görev yöneticisinden kapatıp/süreç öldürülünce servisin **yeniden bağlanmaması**; "Yeniden bağlan" ile bağlanması.
- Yeni eşleştirme sonrası otomatik bağlanma.
- Aktif dosya aktarımı sırasında ağ kesintisi → `PAUSED_DISCONNECTED` → resume.
- Android 15 cihazda `dataSync` zaman aşımı davranışı (A04s Android sürümüne bağlı; mümkün değilse emülatör).
- Bildirim ve telemetri (60 sn kısıtlama) akışı, Linux Device Center'da tekrar eden kayıt olmaması.
- Mevcut Trusted eşleşmenin güncellemeden sonra korunması (`adb install -r`; kaldırma/veri temizleme gerekmez).

---

## 7. APK

Üretilmedi. Telefondaki uygulama **bu değişikliklerle henüz güncellenmedi**; gerçek cihaz oturumundan önce yeni APK üretilip normal güncelleme (`adb install -r`) ile kurulmalı (kaldırma, veri temizleme veya yeniden eşleştirme gerekmez). O aşamada `versionCode` 12 → 13 artırılmalıdır.
