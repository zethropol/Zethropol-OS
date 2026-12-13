# Zethropol Hız Testi — Aşama 0: Teknik Mimari ve Araştırma Raporu

**Uygulama Adı:** Zethropol Hız Testi (`zethropol-speedtest`)  
**Depo Konumu:** `desktop/speedtest/`  
**Paket Konumu:** `packages/zethropol-speedtest/`  
**Hedef Ortam:** Zethropol OS (Arch/CachyOS tabanlı, KDE Plasma 6 Wayland/X11, Qt 6 / QML + C++17)  
**Tasarım Dili:** Orbit Chrome – Neon Navy (sistem KDE temasından bağımsız sabit palet)  
**Temel İlke:** *Basit kullan. İstediğinde kontrol sende olsun.*  
**Tarih:** 2026-12-13  

---

## 1. Uygulama Kimliği ve Depo İçi Konumu

Zethropol Hız Testi, Zethropol OS için geliştirilecek **bağımsız bir yerel masaüstü uygulamasıdır** (Plasmoid değil, doğrudan başlatılabilir tam ekran/pencere Qt Quick uygulaması; `.desktop` kısayoluyla uygulama menüsünden açılır).

- **Kaynak ağacı:** `desktop/speedtest/`
  - `src/engine/` — Arayüzden tamamen bağımsız C++17 ağ ölçüm motoru (`zethropol_speedtest_core` statik kütüphanesi)
  - `src/app/` — Qt Quick uygulama girişi, QML köprüleri ve yerel veri/geçmiş yönetimi
  - `qml/` — Orbit Chrome – Neon Navy QML arayüzü
  - `tests/` — `CTest` birim, sahte sunucu (loopback mock) ve QML offscreen testleri
  - `packaging/` — `.desktop` dosyası ve uygulama simgesi
- **Paketleme:** `packages/zethropol-speedtest/PKGBUILD` ve `.SRCINFO`

---

## 2. Mevcut Zethropol OS Mimarisiyle Entegrasyon

Depodaki `desktop/control-center`, `desktop/device-center`, `desktop/weather`, `desktop/daily-info`, `desktop/birthday` ve `desktop/serendipity` projeleri incelendiğinde ortak standartlar şöyledir:
- **Derleme:** CMake + Ninja, C++17, `-Wall -Wextra`, `BUILD_TESTING=ON`.
- **Ayrık Çekirdek + QML:** İş mantığı saf C++17 çekirdek kütüphanesinde (`*_core`), arayüz Qt Quick/QML'de tutulur; UI iş parçacığı asla ağ I/O ile bloke edilmez.
- **Güvenlik ve En Az Yetki (`docs/SECURITY.md`):** Uygulama tamamen **kullanıcı yetkisiyle** çalışır; `root`, PolicyKit, ayrıcalıklı systemd servisi, ZCI veya ZEKANS bağımlılığı gerektirmez.
- **Bağımsızlık:** Mevcut Zethropol uygulamalarına veya widget'larına çapraz bağımlılık eklenmez.

---

## 3. Önerilen Yazılım Mimarisi

```
┌────────────────────────────────────────────────────────────────────────┐
│ Qt Quick / QML Arayüzü (Orbit Chrome – Neon Navy)                      │
│  MainWindow.qml ─► SpeedTestView | ServerListView | HistoryView        │
│                    (60 FPS Canvas/Shape hız ibresi + canlı grafik)     │
└─────────────────────────────────┬──────────────────────────────────────┘
                                  │ Signals / Properties (UI Thread)
┌─────────────────────────────────▼──────────────────────────────────────┐
│ SpeedTestController (QObject / QML_ELEMENT)                            │
│  Durum Makinesi: Idle → SelectingServer → Latency → Download →         │
│                  Upload → Computing → Completed | Cancelled | Error    │
└──────┬───────────────────┬─────────────────────┬───────────────────────┘
       │                   │                     │
┌──────▼──────────┐ ┌──────▼──────────────┐ ┌────▼───────────────────────┐
│ Measurement     │ │ ServerRegistry &    │ │ NetworkInspector &         │
│ Engine (Worker) │ │ AutoSelector        │ │ HistoryStore (SQLite)      │
│ • Adaptive HTTP │ │ • Zethropol Servers │ │ • Wi-Fi / Ethernet / VPN   │
│   multi-stream  │ │ • LibreSpeed API    │ │ • IPv4 / IPv6 tespit       │
│ • Loaded Latency│ │ • Custom / Local    │ │ • Ağ değişimi algılama     │
│ • Jitter/Loss   │ │ • Failover & Health │ │ • Sınırsız yerel geçmiş    │
└─────────────────┘ └─────────────────────┘ └────────────────────────────┘
```

- **Ölçüm Motoru (`MeasurementEngine`):** Ayrı iş parçacığında (`QThread` / asenkron olay döngüsü) çalışır; arayüze yalnızca sabit aralıklarla (ör. her 100 ms) özet telemetri sinyali gönderir. Böylece 10 Gbps+ hızlarda bile QML arayüzü donmaz.

---

## 4. Kullanılacak Teknolojiler ve Bağımlılıklar

- **Dil / Derleme:** C++17, CMake ≥ 3.20, Ninja.
- **Çekirdek Kütüphaneler:** `Qt6::Core`, `Qt6::Gui`, `Qt6::Qml`, `Qt6::Quick`, `Qt6::QuickControls2`, `Qt6::Network`, `Qt6::Sql` (SQLite için).
- **Ağ Arayüzü Tespiti:** `QNetworkInterface` + Linux `/sys/class/net/<iface>/` salt-okunur dosya sistemi (bağlantı hızı `speed`, `wireless` dizini, `operstate`, `tun`/`wg` VPN arayüz tespiti) — ek harici kütüphane veya root yetkisi gerektirmez.
- **Yüksek Hızlı Aktarım:** Aşama 1'de `Qt6::Network` (`QNetworkAccessManager` + paralel akışlar) ile başlanır; gerekirse 2.5–10 Gbps+ ölçeğinde sıfır-kopya (zero-copy) veya ham soket / `libcurl` (`CURLOPT_WRITEFUNCTION` ile bellek kopyasız tüketim) arka ucu soyutlanmış `ITransferBackend` arayüzüyle takılabilir.

---

## 5. Açık Kaynak Hız Testi Altyapılarının Karşılaştırması

| Altyapı | Lisans | Protokol / API | Yüksek Hız (1–10 Gbps+) | Kendi Sunucumuz İçin Uygunluk | Değerlendirme |
|---|---|---|---|---|---|
| **LibreSpeed** (`librespeed/speedtest-go` / PHP) | **LGPL-3.0** | HTTP/HTTPS (`/garbage`, `/empty`, `/getIP`), JSON sunucu listesi | **Yüksek** (`speedtest-go` Go backend'i 1–10 Gbps paralel akışta çok düşük CPU tüketir) | **Çok Yüksek** (tek ikili dosya, Docker/systemd, açık JSON sunucu listesi) | **Birincil Önerilen Protokol** — istemci tarafında LGPL uyumlu temiz protokol adaptörü yazılabilir |
| **OpenSpeedTest** | **MIT** | HTTP/HTTPS (`/downloading`, `/upload`), tek ikili/Nginx | **Yüksek** (Nginx/Go ile 10 Gbps destekler) | **Yüksek** (kolay kurulum) | **İkincil / Alternatif Adaptör** — kendi sunucu kurulumu için pratik, ancak halka açık topluluk sunucu ağı LibreSpeed kadar yaygın değil |
| **iperf3** | **BSD-3-Clause** | TCP / UDP ham akış | **Çok Yüksek** (10–100 Gbps referans standardı) | **Orta** (herkese açık internet sunucularında güvenlik/DoS nedeniyle nadir; yerel/laboratuvar doğrulaması için ideal) | **Doğrulama ve İsteğe Bağlı Uzman Modu** — geliştirme ve 1–10 Gbps referans kalibrasyonu için mükemmel |
| **M-Lab NDT7** | **Apache-2.0** | WebSocket / TLS (TCP BBR + kernel `tcp_info`) | **Yüksek** | **Düşük–Orta** (kendi sunucu kurulumu karmaşık, küresel M-Lab ağı ücretsiz) | **Gelecek Sağlayıcı Eklentisi** — gerçek TCP istatistikleri sunar, opsiyonel sağlayıcı olarak eklenebilir |

**Karar:** Tek bir sağlayıcıya bağımlı olunmayacak. `ISpeedTestProvider` soyutlamasıyla:
1. **Zethropol Resmî Sunucuları** (gelecekte `speedtest-go` / Nginx tabanlı kendi sunucularımız),
2. **LibreSpeed uyumlu topluluk/üçüncü taraf sunucuları**,
3. **Kullanıcının kendi özel/yerel sunucusu (Custom URL)**
aynı mimari içinde desteklenecektir.

---

## 6. Test Protokolü ve Ölçüm Algoritmaları

### 6.1 Ölçümlerin Bilimsel Ayrımı
- **Boşta Gecikme (Idle Ping / Latency):** Kısa HTTPS `GET /empty` (veya TCP+HTTP RTT) örneklerinin (en az 10–15 örnek) medyanı ve minimumu. ICMP ping ile HTTP/TCP uygulama katmanı gecikmesi birbirine karıştırılmaz; arayüzde **"HTTP/TCP Gecikmesi (ms)"** olarak açıkça etiketlenir.
- **Jitter (ms):** RFC 3550 yaklaşımına uygun olarak ardışık gecikme örnekleri arasındaki mutlak farkların ortalaması (`mean(|RTT[i] - RTT[i-1]|)`).
- **Yük Altında Gecikme (Loaded Latency — Download & Upload):** İndirme ve yükleme akışları tam yükteyken paralel hafif gecikme probları (her 250–500 ms'de bir) gönderilerek bufferbloat doğrudan ölçülür.
- **Paket Kaybı (%):**
  - **Kritik dürüstlük kuralı:** Saf HTTP/TCP akışında TCP yeniden iletimleri (retransmission) uygulama katmanından gizlenir; bu nedenle HTTP üzerinden sahte paket kaybı yüzdesi **üretilmez**.
  - **Ölçüm yöntemi:** Yalnızca UDP probu destekleyen sunucularda (veya gelecekte Zethropol UDP echo/WebRTC DataChannel uç noktasında) gerçek paket kaybı yüzdesi hesaplanır. Sunucu UDP probunu desteklemiyorsa arayüzde dürüstçe **"Ölçülemedi (TCP/HTTP sunucusu)"** gösterilir.

### 6.2 Hız Hesaplama ve Örnekleme
- **Isınma (Warm-up) penceresi:** TCP Slow Start'ın sonucu aşağı çekmesini önlemek için ilk 1–2 saniye hız ortalamasından hariç tutulur (ancak canlı grafikte gösterilir).
- **Kayan pencere (Sliding Window) + Trimmed Mean:** Anlık hız 100 ms–250 ms pencerelerle hesaplanır; nihai sonuç için aşırı uç (outlier) dilimler temizlenerek kararlı ortalama, minimum, maksimum ve yüzdelik (p50/p95) değerler raporlanır.

---

## 7. Sunucu Keşfi ve Otomatik Seçim

- **Sunucu Kataloğu:** Yerel varsayılan liste + opsiyonel uzaktan güncellenebilir HTTPS JSON sunucu listesi (konum, ülke, sağlayıcı türü: `zethropol` / `community` / `third_party`, IPv4/IPv6 yeteneği, UDP kayıp desteği).
- **Otomatik Seçim:** En yakın/erişilebilir aday sunuculara paralel hafif sağlık + gecikme probu atılır; en düşük kararlı gecikmeye sahip erişilebilir sunucu seçilir.
- **Kapasite ve Hata Yönetimi:** Bir sunucu zaman aşımına uğrarsa veya beklenmedik HTTP 5xx/kesinti verirse otomatik olarak bir sonraki en iyi sunucuya geçilir (failover). Sunucu taraflı tıkanma belirtileri (ör. tüm akışlarda sabit düşük hız + çok düşük CPU) kullanıcıya uyarı olarak not edilebilir.

---

## 8. Yüksek Hızlı Bağlantı Desteği ve Ölçeklenebilirlik (Sınırsız Tavan)

Uygulamada **hiçbir sabit hız üst sınırı** bulunmayacaktır. 200 Mbps, 500 Mbps, 1 Gbps, 2.5 Gbps, 5 Gbps, 10 Gbps ve üzeri bağlantılara uyum için:
- **Adaptif Paralel Akışlar:** Test 4 paralel bağlantıyla başlar; ölçülen hız yükseldikçe ve gecikme izin verdikçe 8 → 16 → 32 akışa dinamik ölçeklenir.
- **Zaman Tabanlı (Sabit Veri Sınırsız) Aktarım:** Sabit 20 MB/50 MB dosya indirmek yerine hedef süre (ör. 10–12 sn) boyunca kesintisiz akış (chunked/streaming) kullanılır; böylece 10 Gbps bağlantıda test 50 ms'de bitip hatalı sonuç vermez.
- **Sıfır-Kopya / Düşük Bellek Tüketimi:** İndirilen baytlar bellekte biriktirilmez, yalnızca bayt sayacı artırılıp anında atılır (`discard`). Yükleme için önceden ayrılmış tek bir rastgele (sıkıştırılamaz) 4–8 MiB tampon tüm akışlarca salt-okunur paylaşılır.

---

## 9. Arayüz ve Ekran Yapısı (Orbit Chrome – Neon Navy)

Sabit renk paleti: `#050A18` (derin arka plan), `#0B132B` (kart yüzeyi), `#111D3E` (ikincil yüzey), `#00E5FF` (elektrik cyan — indirme / ana vurgu), `#2979FF` (cobalt mavi), `#8055D9` (violet — yükleme), `#C4D4EC` / `#8E9FB8` (krom gümüş metinler).

1. **Ana Test Ekranı:** Merkezi dairesel hız göstergesi (dinamik ölçekli: 100 Mbps / 1 Gbps / 10 Gbps otomatik kademe), belirgin **Başlat / Durdur** düğmesi, 5 aşamalı durum çubuğu (Sunucu → Gecikme → İndirme → Yükleme → Sonuç), canlı hız grafiği, özet kartlar (Download, Upload, Ping, Jitter, Paket Kaybı, Loaded Latency) ve aktif sunucu + ağ arayüzü şeridi.
2. **Sunucu Seçim Ekranı:** Otomatik seçim anahtarı, arama/filtreleme, sunucu adı/konumu/gecikmesi/sağlayıcı rozeti ve özel sunucu URL ekleme.
3. **Kapsamlı Sonuç Ekranı:** Tüm temel ve gelişmiş metrikler, IPv4/IPv6 bilgisi, aktarılan toplam veri (MB/GB), ölçüm güvenilirliği notları ve tek tıkla kopyalama/dışa aktarma.
4. **Geçmiş ve Analiz Ekranı:** Tarihe göre sıralı test listesi, zaman içi hız değişim grafiği, en iyi/ortalama istatistikler, seçili kayıt silme ve CSV/JSON dışa aktarma.

---

## 10. Yerel Veri Modeli ve Geçmiş Sistemi

- **Depolama:** `QStandardPaths::AppDataLocation/zethropol_speedtest.db` (**SQLite**, WAL modu) — yapay kayıt sınırı olmadan on binlerce kaydı milisaniyeler içinde sorgular ve sıralar.
- **Şema (`test_runs` tablosu):** `id`, `timestamp_utc`, `status`, `download_mbps`, `download_min_mbps`, `download_max_mbps`, `upload_mbps`, `upload_min_mbps`, `upload_max_mbps`, `ping_ms`, `jitter_ms`, `packet_loss_pct` (NULL olabilir), `loaded_ping_dl_ms`, `loaded_ping_ul_ms`, `bytes_downloaded`, `bytes_uploaded`, `server_id`, `server_name`, `server_location`, `server_provider`, `interface_name`, `connection_type`, `ip_version`, `vpn_detected`, `reliability_note`, `samples_json`.
- **Dışa Aktarma:** Kullanıcı tek tıkla JSON veya CSV olarak dışa aktarabilir ve istediği kayıtları silebilir.

---

## 11. Güvenlik ve Gizlilik

- Kullanıcı açıkça başlatmadıkça arka planda otomatik hız testi yapılmaz.
- Sonuçlar yalnızca yerel SQLite veritabanında tutulur; hiçbir üçüncü taraf sunucuya telemetri gönderilmez.
- Tüm sunucu bağlantıları HTTPS/TLS ve sistem sertifika doğrulamasıyla yapılır (yerel ağda kullanıcı onaylı özel test sunucusu hariç).
- Test sırasında harcanan toplam veri miktarı (MB/GB) canlı ve sonuç ekranında şeffaf biçimde gösterilir.
- Test sırasında ağ arayüzü değişirse veya bağlantı koparsa test güvenilirliği korunarak iptal edilir ve kullanıcıya net gerekçe sunulur.

---

## 12. Performans ve Doğrulama Planı

- **Birim ve Sahte Sunucu Testleri (`CTest`):** Yerel loopback yüksek hızlı mock HTTP sunucusuyla hız hesaplama, warm-up kırpma, jitter, loaded latency, iptal, zaman aşımı, sunucu failover, ağ değişimi iptali ve SQLite kalıcılığı doğrulanır.
- **Gerçek Bağlantı Doğrulama Matrisi:**
  - 200 Mbps fiber (mevcut geliştirme ortamı) + `iperf3` / Speedtest CLI karşılaştırması.
  - Farklı ağ koşulları: `tc netem` ile yapay gecikme, jitter ve paket kaybı simülasyonu.
  - Yüksek hız (1–10 Gbps+) doğrulaması: yerel loopback / LAN `speedtest-go` sunucusu üzerinden CPU/RAM profili ve akış ölçeklenmesi testi.
  - Wi-Fi, Ethernet, VPN, IPv4/IPv6, çevrimdışı ve yarıda iptal senaryoları.

---

## 13. Aşamalı Geliştirme Yol Haritası

| Aşama | Kapsam | Somut Teslimat ve Test Kriteri |
|---|---|---|
| **Aşama 0** | Mimari araştırma ve teknik tasarım | `docs/SPEEDTEST_ARCHITECTURE.md` (tamamlandı) |
| **Aşama 1** | Temel uygulama ve ölçüm motoru | `desktop/speedtest/` iskeleti, `MeasurementEngine` (adaptif paralel download/upload, HTTP/TCP ping, jitter, loaded latency), Orbit Chrome ana ekran, `CTest` + `qmllint` |
| **Aşama 2** | Sunucu seçimi, ağ tespiti ve gelişmiş ölçümler | `ServerRegistry` + otomatik seçim/failover, Wi-Fi/Ethernet/VPN/IPv4/IPv6 tespiti, ağ değişimi koruması, sunucu seçim ekranı |
| **Aşama 3** | Geçmiş, grafikler ve analiz | SQLite `HistoryStore`, geçmiş ekranı, zaman içi grafik, istatistikler, CSV/JSON dışa aktarma |
| **Aşama 4** | Performans, güvenlik ve gerçek bağlantı doğrulaması | 200 Mbps fiber + yerel loopback yüksek hız profili, `tc netem` doğrulaması, TLS/hata dayanıklılığı |
| **Aşama 5** | Paketleme ve Zethropol OS entegrasyonu | `packages/zethropol-speedtest/PKGBUILD` + `.SRCINFO`, `.desktop` entegrasyonu, canlı KDE Plasma 6 doğrulaması |

---

## 14. Teknik Riskler ve Çözüm Önerileri

1. **Üçüncü Taraf Sunucu Kapasite Darboğazı:** Halka açık sunucular 1–10 Gbps bağlantıları doyuramayabilir. **Çözüm:** Çoklu sunucu seçimi, gelecekte Zethropol'un kendi `speedtest-go` sunucuları ve sunucu tıkanma uyarısı.
2. **TCP/HTTP Üzerinde Paket Kaybı Ölçülememesi:** Sahte değer üretmek güvenilirliği zedeler. **Çözüm:** Yalnızca UDP probu destekleyen sunucularda ölçüm; diğerlerinde açıkça *"Ölçülemedi (TCP/HTTP)"* gösterimi.
3. **10 Gbps+ Hızlarda Qt Network CPU Tüketimi:** `QNetworkAccessManager` çok yüksek hızlarda ek yük getirebilir. **Çözüm:** `ITransferBackend` soyutlaması sayesinde gerektiğinde sıfır-kopya `libcurl`/ham soket arka ucuna arayüzü bozmadan geçiş yapılabilir.
4. **VPN / Sanal Arayüz Yanlış Tespiti:** Bazı VPN'ler sistem arayüzünde standart isim kullanmayabilir. **Çözüm:** Yalnızca kesin doğrulanabilen arayüz bilgileri (`tun*`, `wg*`, `tailscale*` vb.) gösterilir; belirsiz durumlarda tahmin yapılmaz.
