# Zethropol Sky Data — Lisanslar ve Kaynak Bildirimleri

Bu dizindeki statik gökyüzü veri dosyaları ve astronomi algoritmaları aşağıdaki kaynaklara ve lisanslara dayanır:

1. **Yale Bright Star Catalog (BSC5) / Hipparcos (`ofrohn/d3-celestial` `stars.6.json`)**
   - **Dosya:** `stars_bsc5.json`
   - **Lisans:** Public Domain (BSC5 / Hipparcos) + BSD-3-Clause (`ofrohn/d3-celestial` veri paketlemesi).
   - **Kapsam & Sınırlar:** J2000.0 epoku; mag ≤ 5.5 tüm parlak yıldızlar + takımyıldızı çizgi düğüm yıldızları (toplam 2.854 yıldız, ~202 KB).

2. **IAU 88 Takımyıldızı Tanımları (`ofrohn/d3-celestial` `constellations.lines.json`)**
   - **Dosya:** `constellations_iau88.json`
   - **Lisans:** Public Domain (IAU 88 standart adlandırma) + BSD-3-Clause (`ofrohn/d3-celestial` çizgi segmentleri) + Zethropol Türkçe astronomi adlandırması.
   - **Kapsam & Sınırlar:** 88/88 takımyıldızının tamamı kod, Latince/Türkçe ad, merkez koordinatı ve toplam 741 gerçek yıldız çizgi segmentiyle yer alır (~20 KB).

3. **IMO Visual Meteor Shower Working List**
   - **Dosya:** `meteor_showers_imo.json`
   - **Kaynak:** International Meteor Organization (IMO) yıllık görsel meteor yağmuru takvimi.
   - **Sınırlar:** Yalnızca yıllık aktif tarih aralığı, tepe günü, radyan (J2000 RA/Dec) ve tipik ZHR bilgisi içerir. Tekil meteor tahmini yapmaz; görsel etkinlik `DataProvenance::Simulated` olarak işaretlenir.

4. **Astronomi Hesaplama Algoritmaları (`AstronomyEngine`)**
   - **Kaynaklar:**
     - Jean Meeus, *Astronomical Algorithms* (2nd ed., Willmann-Bell) — Güneş (Ch. 25), Ay (Ch. 47), Ay paralaksı (Ch. 40), parlak kenar pozisyon açısı (Ch. 48).
     - E. M. Standish (JPL, 1992) — 1800–2050 AD gezegen yörünge elemanları.
     - G. G. Saemundsson (1986) — Atmosferik kırılma formülü.
     - Referans uyumluluk: CosineKitty `astronomy-engine` (MIT License) ile uyumlu girdi/çıktı modeli.
   - **Doğruluk Sınırları:**
     - Güneş konumu: ~0.01°, doğuş/batış ±1–2 dk.
     - Ay konumu: ~0.05°–0.1°, doğuş/batış ±2–3 dk, büyük evre zamanları ±5–10 dk.
     - 5 gezegen (Merkür–Satürn): 1800–2050 arası ~0.05°–0.2° (görsel gökyüzü simülasyonu için yeterli).
     - Yıldız/gezegen görünürlük tahmini (`SkyVisibilityEstimate`): Ölçülmüş ışık kirliliği verisi olmadan teorik karanlık gökyüzü + alacakaranlık + Ay ışığı + hava kütlesi sönümlemesi modelidir (`lightPollutionMeasured = false`, `DataProvenance::Simulated`).

5. **Meteorolojik ve Uzay Hava Durumu Veri Kaynakları**
   - **Open-Meteo (`api.open-meteo.com` & `air-quality-api.open-meteo.com`):** CC BY 4.0 (ticari olmayan kullanım ücretsiz, atıf zorunlu; hava kalitesi verisi CAMS/Copernicus modeline dayanır).
   - **MGM (`servis.mgm.gov.tr`):** T.C. Meteoroloji Genel Müdürlüğü anlık gözlem verileri (`DataProvenance::Observed`).
   - **NOAA SWPC (`https://services.swpc.noaa.gov/products/noaa-planetary-k-index-forecast.json`):** ABD Ulusal Okyanus ve Atmosfer Dairesi — Uzay Hava Durumu Tahmin Merkezi (NOAA Space Weather Prediction Center) 3 saatlik jeomanyetik Kp gözlem/tahmin verisi. ABD Federal kamu malı (U.S. Government public domain) kapsamındadır; yalnızca veri kaynağı olarak kullanılır ve uygulamanın kendi kaynak kodu lisansını belirlemez. Veri `DataProvenance::Observed` / `Forecast`, görsel Aurora perdeleri ise `DataProvenance::Simulated` olarak ayrılır.
