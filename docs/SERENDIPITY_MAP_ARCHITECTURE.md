# Zethropol Kör Uçuş (Serendipity Map) — Teknik Mimari ve Aşama 0 Denetimi

**Proje:** Zethropol Kör Uçuş (`Zethropol Serendipity Map`)  
**Widget Kimliği:** `org.zethropol.plasma.serendipity`  
**QML Modül URI:** `org.zethropol.serendipity 1.0`  
**Hedef Ortam:** KDE Plasma 6 (Wayland / X11), Qt 6 / QML + C++17  
**Tasarım Dili:** Orbit Chrome – Neon Navy (sistem temasından bağımsız sabit palet)  
**Tarih:** 2026-12-13  

---

## 1. Proje Hedefi ve Kapsam

Zethropol Kör Uçuş, kullanıcının tek bir düğmeyle dünyanın uzak, ıssız, jeolojik olarak sıra dışı veya tarihî bir noktasını keşfetmesini sağlayan **bağımsız bir KDE Plasma 6 masaüstü widget'ıdır**.

Her keşifte widget:
1. Seçilen konumun **uydu görüntüsünü** ana görsel alanda gösterir.
2. **Konum adı, ülke ve kategori** bilgisini sunar.
3. Konumu özetleyen **tam iki cümlelik** doğrulanabilir coğrafi açıklama gösterir.
4. Kullanıcıya **Yeni Keşif** düğmesi, **Haritada Aç** bağlantısı (ör. OpenStreetMap / geo URI) ve **kaynak/atıf** erişimi sunar.

### Depo Denetimi ve Bağımsızlık İlkesi
Depodaki mevcut Plasma 6 widget'ları (`desktop/daily-info/` ve `desktop/birthday/`) incelendiğinde ortak ve kanıtlanmış bir bağımsız widget şablonu görülmektedir:

| Bileşen | `desktop/daily-info` | `desktop/birthday` | `desktop/serendipity` (Önerilen) |
|---|---|---|---|
| **Widget ID** | `org.zethropol.plasma.dailyinfo` | `org.zethropol.plasma.birthday` | `org.zethropol.plasma.serendipity` |
| **QML URI** | `org.zethropol.dailyinfo 1.0` | `org.zethropol.birthday 1.0` | `org.zethropol.serendipity 1.0` |
| **C++ Çekirdek** | `zethropol_dailyinfo_core` + `_qml` | `zethropol_birthday_core` + `_qml` | `zethropol_serendipity_core` + `_qml` |
| **Veri / Katalog** | JSON katalog (`qrc` + harici) | Atomik `QSaveFile` JSON | Gömülü/harici JSON katalog + önbellek |
| **Test** | `CTest` (offscreen QtTest) + `qmllint` | `CTest` (offscreen QtTest) + `qmllint` | `CTest` (offscreen QtTest) + `qmllint` |
| **Paketleme** | `packages/zethropol-daily-info/PKGBUILD` | `packages/zethropol-birthday/PKGBUILD` | `packages/zethropol-serendipity/PKGBUILD` |

**Kesin sınırlar:**
- `desktop/serendipity/` diğer widget'lardan (`daily-info`, `birthday`, `weather`) tamamen bağımsız olacak; ortak kütüphane veya çapraz bağımlılık oluşturulmayacaktır.
- `AGENTS.md` ve `docs/SECURITY.md` gereği en az yetki ilkesi korunur; ayrıcalıklı servis, D-Bus/PolicyKit yükseltmesi, ZCI veya ZEKANS entegrasyonu bulunmaz.
- Yalnızca HTTPS üzerinden doğrulanmış izinli (allowlist) uç noktalara salt-okunur istek yapılır; kullanıcı verisi yerel `QStandardPaths::AppDataLocation` ve `QStandardPaths::CacheLocation` dizinlerinde tutulur.

---

## 2. Teknik Kaynak Karşılaştırması

Aşağıdaki yedi kaynak; kimlik doğrulama, ücretsiz kota, lisans/atıf, görsel/veri kalitesi, kesinti dayanıklılığı ve masaüstü widget uygunluğu açısından değerlendirilmiştir. Kesinleşmemiş veya zamanla değişebilen kota/koşullar açıkça **doğrulama gerektirir** şeklinde işaretlenmiştir.

### 2.1 Uydu Görüntüsü Kaynakları

| Kaynak | Kimlik Doğrulama | Ücretsiz Kullanım / Kota | Lisans ve Atıf | Görüntü Kalitesi | Kesinti / Hata Riski | Widget Uygunluğu |
|---|---|---|---|---|---|---|
| **Esri World Imagery** (`services.arcgisonline.com` / WMTS / XYZ karo) | Temel karo erişiminde anahtar gerekmeden çalışabilen uç noktalar bulunsa da resmî ticari/uygulama kullanımında ArcGIS API anahtarı ve kullanım koşulları geçerlidir (**doğrulama gerektirir**) | Resmî ücretsiz geliştirici katmanı kotalıdır; anahtarsız doğrudan karo çekimi kullanım şartlarını ihlal edebilir | Esri, Maxar, Earthstar Geographics vb. veri sağlayıcılarına açık atıf zorunludur; önbellekleme/yeniden dağıtım kısıtlıdır | Çok yüksek (sub-metre / yüksek çözünürlüklü küresel mozaik) | Yüksek erişilebilirlik, ancak API anahtarsız erişimde 403/engelleme riski | **Koşullu / Riskli** (anahtarsız üretim kullanımı önerilmez; lisans doğrulaması şart) |
| **NASA GIBS** (`gibs.earthdata.nasa.gov` WMTS / WMS) | **Gerekmez** (anonim HTTPS erişimi) | Ücretsiz, anahtarsız; makul kullanım (fair-use) beklenir, aşırı isteklerde hız sınırlaması uygulanabilir | Kamu malı / NASA EOSDIS açık veri; kaynak atfı (örn. *NASA GIBS / Blue Marble / MODIS / VIIRS*) önerilir | Orta–düşük (~250 m–500 m günlük uydu; Blue Marble ~500 m). Küçük kalıntılar için yetersiz, büyük coğrafi/jeolojik oluşumlar ve adalar için yeterli | Genellikle kararlı; nadiren katman/tarih bazlı boş karo (bulut örtüsü) | **Yüksek (Birincil Anahtarsız Uydu Seçeneği)** — özellikle büyük ölçekli coğrafi/doğal oluşumlar için |
| **Copernicus Data Space / Sentinel Hub** | **Zorunlu** (OAuth2 istemci kimliği / kullanıcı hesabı ve token yenileme gerekir) | Ücretsiz araştırma/kişisel kota mevcuttur (**güncel aylık işlem birimi kotası doğrulama gerektirir**) | Copernicus Sentinel verisi açık ve ücretsizdir; *Contains modified Copernicus Sentinel data* atfı gerekir | Yüksek (10 m Sentinel-2 gerçek renkli görüntü) | Token süresi dolması, kota aşımı (429) ve işlem gecikmesi riski | **Düşük (Doğrudan Widget İçin)** — dağıtılan açık kaynak masaüstü widget'ına gizli OAuth anahtarı gömülemez |

### 2.2 Coğrafi Bilgi ve Medya Kaynakları

| Kaynak | Kimlik Doğrulama | Ücretsiz Kullanım / Kota | Lisans ve Atıf | Veri Kalitesi | Kesinti / Hata Riski | Widget Uygunluğu |
|---|---|---|---|---|---|---|
| **Wikipedia REST API** (`tr.wikipedia.org/api/rest_v1/page/summary/...` ve `en.wikipedia.org`) | **Gerekmez** (açıklayıcı `User-Agent` başlığı zorunludur) | Ücretsiz; makul istek hızında yüksek limit (Wikimedia API kullanım politikasına tabi) | **CC BY-SA 4.0** (metin) + kaynak bağlantısı ve atıf gerekir | Yüksek; özet (`extract`) alanı 2 cümle üretimi için ideal | Düşük kesinti; Türkçe madde yoksa İngilizce geri dönüş veya yerel yedek gerekir | **Çok Yüksek (Birincil Bilgi Kaynağı)** |
| **Wikidata** (`wikidata.org/wiki/Special:EntityData/Q....json` / SPARQL) | **Gerekmez** (`User-Agent` gerekir) | Ücretsiz; SPARQL uç noktasında ağır sorgularda zaman aşımı/hız sınırı olabilir | **CC0 1.0** (kamu malı) | Yapısal koordinat, ülke, kategori ve Wikipedia/Commons bağlantıları için çok güvenilir | SPARQL uç noktası zaman zaman yavaşlayabilir; Q-ID ile doğrudan varlık/katalog eşlemesi daha güvenlidir | **Yüksek (Katalog Doğrulama ve Meta Veri)** |
| **Wikimedia Commons** (API / dosya bağlantıları) | **Gerekmez** (`User-Agent` gerekir) | Ücretsiz; makul kullanım ve önbellekleme beklenir | Dosya bazlı (CC BY-SA, CC BY, CC0, Kamu Malı); **eser sahibi + lisans atfı** zorunludur | Çok yüksek; uydu/hava fotoğrafları (ör. NASA/ESA/USGS Commons yüklemeleri) yüksek çözünürlüklüdür | Düşük; bazı dosyalarda küçük resim oluşturma gecikebilir | **Çok Yüksek (Tamamlayıcı Yüksek Çözünürlüklü Uydu/Hava Fotoğrafı)** |
| **GeoNames** (`api.geonames.org`) | **Zorunlu** (`username` parametresi) | Ücretsiz hesap saatlik/günlük kredi limitlidir (**güncel limit doğrulama gerektirir**) | **CC BY 4.0** (atıf zorunlu) | Yer adları ve koordinatlar için iyi; açıklayıcı ansiklopedik metin sunmaz | Paylaşımlı kullanıcı adı kota aşımına uğrar | **Düşük** — widget'a gömülü ortak kullanıcı adı ölçeklenmez |

---

## 3. Lisans ve Erişim Değerlendirmesi (Önerilen Strateji)

Dağıtılan bir açık kaynak Plasma 6 widget'ında **gizli API anahtarı veya OAuth sırrı gömülmemelidir**. Bu nedenle Aşama 1–2 için en temiz, yasal ve sürdürülebilir kaynak stratejisi:

1. **Küratörlü Yerel Konum Kataloğu (Birincil Seçim Havuzu):**
   - `desktop/serendipity/data/locations.json` içinde doğrulanmış, benzersiz kimlikli, Wikidata Q-ID ve Wikipedia/Commons bağlantılı konumlar tutulur.
   - Her kayıt, çevrimdışı veya ağ kesintisinde dahi çalışacak **doğrulanmış 2 cümlelik Türkçe yedek açıklama** içerebilir.
2. **Uydu Görüntüsü Katmanı (İki Kademeli Anahtarsız Mimari):**
   - **Birincil:** **NASA GIBS** (WMTS/WMS — ör. `BlueMarble_ShadedRelief_Bathymetry` veya `VIIRS_SNPP_CorrectedReflectance_TrueColor`, koordinat ve uygun yakınlaştırma düzeyiyle dinamik karo/görüntü) — tamamen anahtarsız ve kamu malı.
   - **İkincil / Yüksek Çözünürlük Tamamlayıcı:** Katalogda `commonsFile` alanı tanımlı konumlar için **Wikimedia Commons** üzerinde barındırılan açık lisanslı NASA/ESA/USGS uydu görüntüleri (eser sahibi + lisans bilgisiyle birlikte).
   - **Gelecek/İsteğe Bağlı:** Kullanıcının kendi API anahtarını ayarlara girmesi hâlinde Esri veya Sentinel Hub desteği ileriki bir aşamada opsiyonel sağlayıcı olarak eklenebilir; varsayılan kurulumda anahtar istenmez.
3. **Coğrafi Bilgi Katmanı:**
   - **Wikipedia REST API** (`tr.wikipedia.org` öncelikli, gerekirse `en.wikipedia.org` veya yerel doğrulanmış 2 cümlelik özet).
   - Tüm HTTP isteklerinde standart `User-Agent: ZethropolSerendipity/0.1 (https://github.com/zethropol/Zethropol-OS)` başlığı ve sıkı HTTPS alan adı izin listesi (`gibs.earthdata.nasa.gov`, `tr.wikipedia.org`, `en.wikipedia.org`, `upload.wikimedia.org`, `commons.wikimedia.org`) uygulanır.

---

## 4. Önerilen Mimari

```
┌──────────────────────────────────────────────────────────────────────┐
│ Plasma 6 Widget (org.zethropol.plasma.serendipity)                   │
│  main.qml ──► CompactRepresentation.qml / FullRepresentation.qml     │
│               configGeneral.qml (Ayarlar: kategori filtresi,         │
│               önbellek temizleme, geçmiş sınırı)                     │
└───────────────────────────────┬──────────────────────────────────────┘
                                │ QML Properties / Q_INVOKABLE
┌───────────────────────────────▼──────────────────────────────────────┐
│ SerendipityController (QML_ELEMENT, C++17)                           │
│  • Asenkron keşif akışını yönetir (state: Idle/Loading/Ready/Error)  │
│  • Tekrar önleme ve başarısız konum eleme                            │
│  • Zaman aşımı, iptal (yeni tıklamada önceki isteği iptal)           │
└───────┬──────────────────┬──────────────────┬────────────────────────┘
        │                  │                  │
┌───────▼────────┐ ┌───────▼────────┐ ┌───────▼───────────────┐
│ LocationCatalog│ │ ImageryProvider│ │ GeoInfoProvider       │
│ (JSON + harici │ │ • NASA GIBS    │ │ • Wikipedia REST API  │
│  katalog)      │ │ • Commons      │ │ • 2-Cümle Normalizer  │
│ • Kategori     │ │ • Fallback     │ │ • Yerel yedek özet    │
│   dengeleme    │ │   durumu       │ └───────────────────────┘
└───────┬────────┘ └───────┬────────┘
        │                  │
┌───────▼──────────────────▼───────────────────────────────────────────┐
│ DiscoveryHistory & DiskCache                                         │
│  • AppDataLocation/zethropol_serendipity_history.json (atomik)       │
│  • CacheLocation/serendipity/images/<id>.jpg (boyut sınırlı, LRU)    │
└──────────────────────────────────────────────────────────────────────┘
```

### Bileşen Sorumlulukları ve Veri Akışı
1. **Keşif Motoru (`SerendipityController`):** Kullanıcı **Yeni Keşif** düğmesine bastığında çalışan önceki ağ isteklerini iptal eder, `LocationCatalog`'dan dengeli ve tekrar etmeyen bir aday seçer, görüntü ve bilgi sağlayıcılarını paralel/asenkron tetikler.
2. **Konum Kataloğu (`LocationCatalog`):** Gömülü `qrc` JSON kataloğunu (ve varsa `AppDataLocation/catalogs/` altındaki harici JSON'ları) yükler, şema doğrulaması yapar.
3. **Görüntü Sağlayıcı Katmanı (`ImageryProvider`):** Önce disk önbelleğini kontrol eder; yoksa `QNetworkAccessManager` ile HTTPS üzerinden görüntüyü indirir, boyut (ör. maks. 4 MiB) ve geçerli görsel formatı doğrulaması yapar. Görüntü alınamazsa otomatik olarak alternatif sağlayıcıya veya zarif **görüntü yok (fallback)** durumuna geçer.
4. **Coğrafi Bilgi Sağlayıcı Katmanı (`GeoInfoProvider`):** Wikipedia REST özetini çeker ve **Tam İki Cümle Üreticisi** (`SentenceFormatter`) üzerinden geçirir:
   - Kısaltmaları (`M.Ö.`, `km.`, `vb.`) bölmeden cümle sınırlarını ayırır.
   - 2'den fazla cümle varsa ilk 2 anlamlı cümleyi seçer; 1 cümle varsa konum/kategori/ülke bilgisinden deterministik, uydurmasız ikinci cümleyi (ör. koordinat ve kategori bağlamı) tamamlar veya katalogdaki doğrulanmış 2 cümlelik özeti kullanır.
5. **Yerel Keşif Geçmişi ve Önbellek (`DiscoveryHistory` / `DiskCache`):**
   - Yalnızca son keşfedilen konumların `id` ve zaman damgalarını atomik `QSaveFile` ile saklar (`zethropol_serendipity_history.json`).
   - Başarısız olan (ör. 404/bozuk görüntü dönen) konumlar geçici soğuma listesine alınır; art arda aynı arızalı konuma takılma engellenir (en fazla 3 aday denemesi).
   - Görsel önbelleği üst sınırla (ör. 32 MiB / en fazla 40 görsel, LRU temizlik) sınırlandırılır.

---

## 5. Konum Kataloğu ve Veri Modeli

### Kategoriler (6 Dengeli Kategori)
1. `remote` — **Issız Coğrafyalar** (ör. Point Nemo, Kerguelen Adaları, Tristan da Cunha)
2. `island` — **Adalar** (ör. Sokotra, Surtsey, Paskalya Adası)
3. `geology` — **Jeolojik Oluşumlar** (ör. Richat Yapısı, Danakil Çöküntüsü, Büyük Mavi Çukur)
4. `historic` — **Tarihi Kalıntılar** (ör. Göbeklitepe, Petra, Nan Madol)
5. `natural` — **Doğal Oluşumlar** (ör. Salar de Uyuni, Lençóis Maranhenses, Pamukkale)
6. `unusual` — **Sıra Dışı Coğrafi Şekiller** (ör. Kalp/Göz biçimli atoller, Nazca bölgesi, Kutup kraterleri)

### Kayıt Şeması (`locations.json`)
```json
{
  "id": "geo-richat-structure",
  "name": "Richat Yapısı (Sahra'nın Gözü)",
  "latitude": 21.124,
  "longitude": -11.402,
  "country": "Moritanya",
  "category": "geology",
  "wikidataId": "Q1135822",
  "wikipediaTitleTr": "Richat_Yapısı",
  "wikipediaTitleEn": "Richat_Structure",
  "infoUrl": "https://tr.wikipedia.org/wiki/Richat_Yap%C4%B1s%C4%B1",
  "imagery": {
    "suitable": true,
    "preferredProvider": "nasa_gibs",
    "zoomLevel": 9,
    "commonsFile": "Richat_Structure_from_space.jpg",
    "attribution": "NASA Earth Observatory / GIBS"
  },
  "fallbackSummaryTr": [
    "Richat Yapısı, Moritanya'nın Sahra Çölü'nde yaklaşık 40 kilometre çapında dairesel bir jeolojik kubbedir.",
    "Uzaydan belirgin eşmerkezli halkalar hâlinde görülen bu oluşum, aşınma sonucu ortaya çıkan katmanlı kayaçlardan meydana gelir."
  ]
}
```

### Kategori Dengeleme ve Tekrar Önleme Algoritması
- **Tekrar Penceresi:** Son $N$ keşif (ör. `min(katalog_boyutu / 2, 25)`) bellek/geçmişten dışlanır; tüm katalog gezildiğinde geçmiş penceresi yumuşak biçimde sıfırlanır.
- **Kategori Dengeleme:** Son 2 keşifte kullanılan kategorilerin ağırlığı düşürülür; en az gösterilen kategorilere öncelik verilerek 6 kategori arasında doğal denge korunur.

---

## 6. Arayüz Taslağı (Orbit Chrome – Neon Navy)

Sabit renk paleti: Derin uzay arka planı (`#050A18`), kart yüzeyi (`#0B132B`), ikincil yüzey (`#111D3E`), vurgu cyan (`#00E5FF`), elektrik mavi (`#2979FF`), mor aksan (`#8055D9`), krom kenarlıklar (`#2A448A` / `#C4D4EC`).

```
┌───────────────────────────────────────────────┐
│ [KÖR UÇUŞ]      [Jeolojik Oluşumlar]   [↻]    │
├───────────────────────────────────────────────┤
│                                               │
│             UYDU GÖRÜNTÜSÜ ALANI              │
│         (16:10 / adaptif, yumuşak fade)       │
│  [Alt şerit: Kaynak / Atıf • Koordinatlar]    │
│                                               │
├───────────────────────────────────────────────┤
│ Richat Yapısı (Sahra'nın Gözü)   • Moritanya  │
│                                               │
│ Richat Yapısı, Moritanya'nın Sahra Çölü'nde   │
│ yaklaşık 40 km çapında dairesel bir jeolojik  │
│ kubbedir. Uzaydan belirgin halkalar hâlinde   │
│ görülen oluşum, aşınan kayaçlardan oluşur.    │
│                                               │
│  [  Yeni Keşif  ]   [Haritada Aç]  [Kaynak]   │
└───────────────────────────────────────────────┘
```

- **Kompakt Görünüm (`CompactRepresentation`):** Panelde küçük ikon + mevcut konumun kısa adı/ülkesi; tıklandığında tam kart açılır.
- **Adaptif Boyutlandırma:** Dar (280 px), standart (396 px) ve geniş (520+ px) boyutlarda görüntü oranı ve metin kırılması taşma olmadan ölçeklenir.

---

## 7. Hata ve Çevrimdışı Davranış

- **İnternet Yok / Zaman Aşımı:** Katalogdan seçilen konum için önce disk önbelleğindeki görüntü kontrol edilir; yoksa uydu görüntüsü alanında koordinat + kategori rozeti + *"Çevrimdışı — uydu görüntüsü yüklenemedi"* şık alternatif görünümü (fallback) gösterilir. İki cümlelik açıklama, katalogdaki doğrulanmış `fallbackSummaryTr` üzerinden kesintisiz sunulur.
- **Kısmi Hata (Görüntü var, Wikipedia yok):** Görüntü gösterilir, açıklama `fallbackSummaryTr` ile doldurulur.
- **Bozuk/Eksik Katalog veya Geçmiş Dosyası:** `zethropol_daily_info` Aşama 2.5 ilkesine benzer şekilde bozuk geçmiş dosyası sessizce üzerine yazılmaz; bellek içi geçici geçmişle güvenli biçimde çalışmaya devam edilir.

---

## 8. Test Stratejisi

- **C++ Birim Testleri (`CTest`, offscreen):**
  - Katalog yükleme, şema doğrulama, geçersiz koordinat/kayıt reddi.
  - Kategori dengeleme, tekrar önleme penceresi ve başarısız konum eleme (mock sağlayıcı ile).
  - Tam 2 cümle üreticisi (`SentenceFormatter`): 1, 2, 5 cümleli metinler ve `M.Ö.` / `km.` kısaltmaları.
  - Atomik geçmiş kaydı, yeniden yükleme kalıcılığı ve LRU önbellek boyut sınırı.
  - HTTPS alan adı izin listesi doğrulaması (izin dışı URL'lerin reddi).
- **QML ve Arayüz Testleri:**
  - `FullRepresentation.qml`, `CompactRepresentation.qml`, `configGeneral.qml` offscreen yükleme ve `280 px` / `396 px` / `520 px` yeniden boyutlandırma testleri (0 QML uyarısı).
  - `qmllint` (tüm QML dosyalarında 0 hata/uyarı).

---

## 9. Aşamalı Geliştirme Planı

- **Aşama 1 (Çekirdek & Çevrimdışı Çalışan Widget):** `desktop/serendipity/` iskeleti, `LocationCatalog`, `SerendipityController`, 2 cümle biçimlendirici, ilk doğrulanmış katalog (en az 18–24 dengeli konum), Orbit Chrome QML arayüzü, `CTest` ve `qmllint`.
- **Aşama 2 (Canlı Uydu Görüntüsü & Wikipedia Entegrasyonu):** `ImageryProvider` (NASA GIBS + Wikimedia Commons), `GeoInfoProvider` (Wikipedia REST API), LRU disk önbelleği, HTTPS izin listesi, hata/çevrimdışı dayanıklılık testleri.
- **Aşama 3 (Paketleme ve Canlı Plasma Doğrulaması):** `packages/zethropol-serendipity/PKGBUILD` ve `.SRCINFO`, `makepkg` ile `0.1.0-1` paketi, gerçek KDE Plasma 6 oturumunda görsel ve etkileşim testi.

---

## 10. Açık Teknik Riskler

1. **NASA GIBS Çözünürlük Sınırı:** GIBS günlük/Blue Marble katmanları (~250 m–500 m) büyük jeolojik yapılar ve adalar için çok uygundur; ancak küçük tarihî kalıntılar (ör. tek bir antik yapı) için çözünürlük yetersiz kalabilir. **Çözüm:** Küçük ölçekli tarihî/doğal konumlarda katalogda `commonsFile` (NASA/ESA/USGS açık lisanslı yüksek çözünürlüklü uydu/hava fotoğrafı) önceliklendirilir.
2. **Esri / Sentinel Hub Lisans ve Anahtar Kısıtı:** Anahtarsız doğrudan Esri karo kullanımı hizmet şartlarıyla çelişebilir; Sentinel Hub ise OAuth2 gerektirir. **Çözüm:** Varsayılan sağlayıcı olarak yalnızca anahtarsız ve açık lisanslı NASA GIBS + Wikimedia Commons kullanılır.
3. **Wikimedia Hız Sınırı / `User-Agent` Politikası:** `User-Agent` eksik veya genel olursa 403/429 dönebilir. **Çözüm:** Özel `User-Agent` başlığı, disk önbelleği ve istek iptali/debouncing uygulanır.
4. **Türkçe Wikipedia Kapsamı:** Bazı uzak/ıssız konumların Türkçe Wikipedia maddesi kısa veya eksik olabilir. **Çözüm:** Her katalog kaydında doğrulanmış 2 cümlelik `fallbackSummaryTr` bulundurulur.
