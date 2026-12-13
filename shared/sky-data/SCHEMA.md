# Zethropol Sky Data — Platform Bağımsız Veri Sözleşmesi (Linux & Android)

Bu belge, `desktop/weather` (C++17/Qt6) ile gelecekte geliştirilecek Android hava durumu bileşeni arasında paylaşılabilecek veri biçimlerini tanımlar.

> **Not:** Henüz Android Kotlin/JVM portu geliştirilip doğrulanmadığı için C++17 ve Kotlin arasında birebir sayısal eşdeğerlik iddiası yapılmaz; port oluşturulduğunda aynı test vektörleriyle (ör. 2026-06-21 10:05 UTC İstanbul) çapraz doğrulama yapılmalıdır.

## 1. Veri Kaynağı / Şeffaflık Etiketi (`DataProvenance`)
- `"astronomical"`: Çevrimdışı deterministik astronomik hesaplama.
- `"observed"`: Gerçek yer istasyonu gözlemi (örn. MGM).
- `"forecast"`: Sayısal hava tahmini modeli (örn. Open-Meteo).
- `"simulated"`: Görsel görünürlük tahmini, bulut dokusu/hareketi veya meteor yağmuru aktivite simülasyonu.

## 2. Statik Katalog Biçimleri (`shared/sky-data/`)
- `stars_bsc5.json`: `{ schemaVersion, source, epoch, stars: [{ hr, name, ra, dec, mag, bv }] }`
- `constellations_iau88.json`: `{ schemaVersion, source, epoch, constellations: [{ code, latin, turkish, centerRa, centerDec, segments: [[hrA, hrB], ...] }] }`
- `meteor_showers_imo.json`: `{ schemaVersion, source, showers: [{ id, nameTr, startMonth, startDay, peakMonth, peakDay, endMonth, endDay, radiantRa, radiantDec, zhr }] }`

## 3. Astronomi Girdi / Çıktı Sözleşmesi
- **Girdi:** `{ latitudeDeg, longitudeDeg, elevationMeters, utcIsoTime }`
- **Çıktı Grupları:**
  - `SunState`: `raDeg`, `decDeg`, `horizontal { altitudeDeg, trueAltitudeDeg, azimuthDeg, airmass }`, `sunriseUtc`, `sunsetUtc`, `civil/nautical/astronomical Dawn/DuskUtc`, `provenance`
  - `MoonState`: `raDeg`, `decDeg`, `distanceKm`, `horizontalParallaxDeg`, `horizontal`, `phaseAngleDeg`, `illuminationFraction`, `phaseNameTr`, `brightLimbPositionAngleDeg`, `parallacticAngleDeg`, `moonriseUtc`, `moonsetUtc`, `nextMajorPhaseNameTr`, `nextMajorPhaseUtc`, `hoursToNextMajorPhase`, `provenance`
  - `PlanetState[]`: `id`, `nameTr`, `raDeg`, `decDeg`, `distanceAu`, `elongationDeg`, `apparentMagnitude`, `horizontal`, `estimatedVisible`, `visibilityScore`, `visibilityReasonTr`, `positionProvenance`, `visibilityProvenance`
  - `SkyVisibilityEstimate`: `zenithLimitingMagnitude`, `targetLimitingMagnitude`, `airmass`, `lightPollutionMeasured`, `provenance`
