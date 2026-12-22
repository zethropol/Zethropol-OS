# Zethropol OS — Design System: Orbit Chrome – Neon Navy

Resmî görsel renk sistemi: masaüstü ortamı (`zethropol-theme`), Qt6/QML uygulamaları, pencereler, ikonlar, kontrol panelleri, logolar ve wallpaper tasarımları için ortak görsel kimlik.

## 1. Ana Renk Paleti

### Neon Navy — Ana Arayüz Renkleri

| Token | Hex | RGB | Kullanım |
| --- | --- | --- | --- |
| Deep Neon Navy | `#050A18` | `5, 10, 24` | Ana arka plan, masaüstü ve koyu yüzeyler |
| Neon Navy | `#0B132B` | `11, 19, 43` | Pencere ve uygulama arka planları |
| Midnight Blue | `#111D3E` | `17, 29, 62` | Kartlar, paneller ve ikincil yüzeyler |
| Steel Navy | `#1B2A4A` | `27, 42, 74` | Yükseltilmiş yüzeyler ve bölümler |
| Blue Graphite | `#253653` | `37, 54, 83` | Pasif bileşenler ve ince ayrımlar (panel sınırı) |

### Orbit Chrome — Metalik Renkler

| Token | Hex | RGB | Kullanım |
| --- | --- | --- | --- |
| Mirror Chrome | `#F5F8FC` | `245, 248, 252` | Parlak krom, metalik vurgular, ana metin |
| Chrome Silver | `#DCE3EB` | `220, 227, 235` | Ana metalik gümüş, ikon metalik detayı |
| Platinum Silver | `#C2CBD6` | `194, 203, 214` | Açık metal yüzeyler |
| Polished Titanium | `#AEB8C5` | `174, 184, 197` | Titanyum, fırçalanmış metal, ikincil metin |
| Steel Silver | `#8995A5` | `137, 149, 165` | Gölge ve metal geçişleri |
| Graphite Metal | `#515D6D` | `81, 93, 109` | Koyu metalik detaylar |

### Neon Accent — Işık ve Vurgu Renkleri

| Token | Hex | RGB | Kullanım |
| --- | --- | --- | --- |
| Neon Cyan | `#00E5FF` | `0, 229, 255` | Ana teknolojik vurgu, aktif ışık ve odak |
| Electric Blue | `#2979FF` | `41, 121, 255` | Seçili bileşenler ve etkileşimler |
| Electric Violet | `#8055D9` | `128, 85, 217` | İkincil vurgu ve özel teknoloji detayları |
| Soft Cyan | `#72F1FF` | `114, 241, 255` | İnce ışıklar ve açık vurgu |
| Deep Electric Blue | `#1554C0` | `21, 84, 192` | Koyu mavi vurgu yüzeyleri |

## 2. Durum ve İşlev Renkleri

| Token | Hex | RGB | Kullanım |
| --- | --- | --- | --- |
| Success Green | `#20D6A0` | `32, 214, 160` | Başarılı işlem |
| Warning Amber | `#FFB547` | `255, 181, 71` | Uyarı |
| Error Red | `#FF5268` | `255, 82, 104` | Hata |
| Info Blue | `#48A8FF` | `72, 168, 255` | Bilgilendirme |
| Disabled Gray | `#657187` | `101, 113, 135` | Devre dışı |

## 3. Zethropol OS Arayüz Kullanım Standartları

| UI Bileşeni | Önerilen Renk | Token |
| --- | --- | --- |
| Masaüstü arka planı | `#050A18` | Deep Neon Navy |
| Ana pencere | `#0B132B` | Neon Navy |
| İkincil panel | `#111D3E` | Midnight Blue |
| Panel sınırı | `#253653` | Blue Graphite |
| Ana metin | `#F5F8FC` | Mirror Chrome |
| İkincil metin | `#AEB8C5` | Polished Titanium |
| Aktif seçim | `#2979FF` | Electric Blue |
| Aktif ışık | `#00E5FF` | Neon Cyan |
| İkon metalik detay | `#DCE3EB` | Chrome Silver |
| Özel vurgu | `#8055D9` | Electric Violet |

## 4. Metalik Krom Kullanım Standardı

- Krom yalnızca düz gri bir renk olarak kullanılmamalı; gerçek metal yansıması hissi vermelidir.
- Açık gümüş (`#DCE3EB`), koyu grafit (`#515D6D`) ve beyaz yansımalar (`#F5F8FC`) birlikte kullanılmalıdır.
- Metalik yüzeylerde kontrollü Neon Cyan (`#00E5FF`) ve Electric Blue (`#2979FF`) yansımaları bulunabilir.
- Krom efektleri özellikle logo, ikon, donanım göstergeleri ve özel başlık bileşenlerinde öne çıkmalıdır.
- Bütün arayüzü krom yapmak yerine kontrollü ve seçkin kullanılmalıdır.

## 5. Tek Parça Kopyalanabilir Palet

```text
ZETHROPOL OS
DESIGN SYSTEM: ORBIT CHROME – NEON NAVY

NEON NAVY
#050A18  Deep Neon Navy
#0B132B  Neon Navy
#111D3E  Midnight Blue
#1B2A4A  Steel Navy
#253653  Blue Graphite

ORBIT CHROME
#F5F8FC  Mirror Chrome
#DCE3EB  Chrome Silver
#C2CBD6  Platinum Silver
#AEB8C5  Polished Titanium
#8995A5  Steel Silver
#515D6D  Graphite Metal

NEON ACCENTS
#00E5FF  Neon Cyan
#2979FF  Electric Blue
#8055D9  Electric Violet
#72F1FF  Soft Cyan
#1554C0  Deep Electric Blue

STATUS
#20D6A0  Success Green
#FFB547  Warning Amber
#FF5268  Error Red
#48A8FF  Info Blue
#657187  Disabled Gray
```

**Temel tasarım ilkesi:** Neon Navy arayüzün derinliğini, Orbit Chrome metalik karakterini, Neon Accent renkleri teknolojik enerjiyi temsil eder.
