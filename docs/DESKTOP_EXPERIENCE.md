# Zethropol Desktop Experience (Aşama 9)

## Amaç

Zethropol Desktop Experience, Zethropol OS'nin kullanıcıya dönük bütünleşik masaüstü katmanını, **Orbit Chrome – Neon Navy** görsel kimliğini, adaptif masaüstü davranışlarını, ortak widget/sistem bildirim yönlendirmesini ve ticari ürün seviyesi özellik ayrıştırmasını tanımlar.

## Mimari

`GUI / Widgets / Desktop Experience -> Configuration & Zethropol D-Bus Services -> Linux Subsystem`

- Masaüstü katmanı ayrıcalıksız kullanıcı oturumunda çalışır; doğrudan düşük seviye Linux alt sistemlerini değiştirmez.
- Tüm masaüstü tercihleri ve sistem ürün seviyesi politikası `org.zethropol.Configuration.v1` (`services/configuration/`) şeması üzerinden doğrulanır.

## Temel Bileşenler

1. **Görsel Kimlik (`desktop/theme/`, `desktop/window-glow/`, `desktop/widget-scaling/`):**
   - `Orbit Chrome – Neon Navy` (`orbit-chrome-neon-navy`) renk şeması, Kvantum/Plasma teması, pencere parıltısı ve ölçeklendirme.
2. **Bütünleşik Kontrol ve Ekosistem (`desktop/control-center/`, `desktop/hub/`, 21 masaüstü bileşeni):**
   - Control Center, System Monitor, Hub ve bağımsız Plasma 6 widget/uygulamaları (`weather`, `tv`, `speedtest`, `tekno-haber`, `air-radar`, `notes`, `todo`, `quick-launch`, `quick-access` vb.).
3. **Adaptif Masaüstü Motoru (`desktop/experience/zethropol_desktop_experience/adaptive.py`):**
   - Güç/pil durumu, tam ekran, oyun veya sunum oturumlarına göre deterministik profil üretir (`balanced`, `power-saver`, `focus`, `gaming`, `presentation`).
   - Animasyon düzeyi (`full`/`reduced`/`minimal`), pencere parıltısı, widget yenileme ölçeği ve Rahatsız Etme (DND) durumunu koordine eder.
4. **Ortak Widget ve Sistem Bildirim Merkezi (`desktop/experience/zethropol_desktop_experience/notifications.py`):**
   - Sistem servisleri (`security`, `recovery`, `update`, `power`, `hardware`) ve masaüstü widget'larından gelen bildirimleri tek şemada yönlendirir.
   - Kritik sistem uyarıları (`security`, `recovery`, `battery`, `hardware-fault`) DND/Odak/Oyun modunda dahi kullanıcıya ulaşır; düşük/normal öncelikli widget bildirimleri özet kuyruğuna (*digest*) alınır.
5. **Ticari Ürün Seviyesi Ayrıştırması (`desktop/experience/zethropol_desktop_experience/tiers.py`):**
   - Varsayılan-kapalı (*fail-closed*) `DesktopFeatureGate` matrisi ile özellikleri `community`, `pro` ve `enterprise` seviyelerine ayırır:
     - **Community:** Orbit Chrome – Neon Navy teması, Control Center çekirdeği, temel widget'lar, temel dengeli/güç tasarrufu adaptif modları ve ortak bildirim yönlendirmesi.
     - **Pro:** Otomatik Focus/Gaming/Presentation adaptif profilleri, gelişmiş pencere parıltısı/opaklık ön ayarları, Phone Bridge çoklu cihaz bildirim eşitlemesi ve ZCI/ZEKANS hızlı masaüstü erişimi.
     - **Enterprise:** Yönetici kilitli kurumsal tema/bildirim politikaları (`system.product.tier`, `requires_admin=True`) ve filo sağlık özeti katmanı.

## Yapılandırma Anahtarları (`services/configuration/`)

| Anahtar | Kapsam | Yetki | Varsayılan |
|---|---|---|---|
| `user.ui.theme` | `user` | Kullanıcı | `orbit-chrome-neon-navy` |
| `user.notifications.enabled` | `user` | Kullanıcı | `true` |
| `user.desktop.adaptive_mode` | `user` | Kullanıcı | `auto` |
| `user.desktop.widget_opacity` | `user` | Kullanıcı | `88` |
| `user.desktop.window_glow_enabled` | `user` | Kullanıcı | `true` |
| `user.desktop.notification_bridge_enabled` | `user` | Kullanıcı | `true` |
| `user.desktop.dnd_on_fullscreen` | `user` | Kullanıcı | `true` |
| `system.product.tier` | `system` | Yönetici (Polkit) | `community` |

## Güvenlik İlkeleri

- Ticari seviye (`system.product.tier`) yalnızca `system` kapsamında ve Polkit yönetici yetkisiyle değiştirilebilir.
- Bilinmeyen özellik kimlikleri `DesktopFeatureGate` tarafından varsayılan-kapalı (`False`) olarak reddedilir.
- Recovery kilitleri (`rollback_execution_enabled=false`, `repair_execution_enabled=false`) masaüstü katmanından değiştirilemez.
