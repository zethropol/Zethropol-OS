# Zethropol Security — Mimari Kapsam ve Uygulama Yol Haritası

**Durum:** Tasarım ve Yol Haritası (V1 — `docs/ZCI_VAULT_SPEC.md` ile uyumlu)  
**Dayanaklar:** `docs/SECURITY.md`, `docs/ZCI_VAULT_SPEC.md`, `services/security/`

> Bu belge **Zethropol Security** için planlanan geliştirme yol haritasıdır. Mevcut `services/security` omurgası dışındaki ileri aşama yetenekleri (içerik politikası, uygulama denetimi, nftables firewall motoru, tarayıcı politikası) henüz üretimde tamamlanmış değildir; S1–S7 aşamalarında test ve doğrulamayla hayata geçirilecektir.

---

## 1. Zethropol Security vs. ZCI Vault Sınırı

İki sistem birlikte çalışır ancak birbirinin yerine geçmez:
- **ZCI Vault (`docs/ZCI_VAULT_SPEC.md`):** AI verilerinin şifreli depolanması (LUKS2 + Btrfs), Ed25519 imzalı Core bütünlüğü, anahtar ve kurtarma yönetimi.
- **Zethropol Security (`services/security`):** İşletim sistemi geneli güvenlik politikaları, ağ/firewall denetimi, uygulama sandbox'ı, içerik/kullanım politikaları, AI ajan yetki sınırları ve merkezi denetim kaydı (audit log).

---

## 2. Mevcut Altyapı (Depoda Doğrulanan Temel)

`services/security/src/` altında halihazırda çalışan çekirdek bileşenler:
- **`security_service.rs`:** `ufw` durum sorgulama, AppArmor yüklü/enforcing profil sayımı, Polkit (`org.zethropol.security.modify`) kontrolü.
- **`policy_engine.rs` (`0.1.0-stage08`):** Deterministik aksiyon sınıflandırması (`ReadOnly`, `UserSpaceSafe`, `SystemStateChange`, `Privileged`, `SelfModificationDenied`), `zekans-code` çalışma alanı sınırı.
- **`untrusted.rs`:** Güvenilmez dış girdilerin denetimi ve sarmalanması.
- **`policy_state.rs` & `audit_log.rs`:** Ajan ceza/kısıtlama durumu (`/var/lib/zethropol-security/zci-policy-state.json`) ve yapılandırılmış JSONL denetim kaydı (`/var/log/zethropol-security/zci-audit.jsonl`).
- **`policy_dbus.rs`:** D-Bus arayüzü ve `deployment/systemd/zethropol-security.service` hardening profili.

---

## 3. Zethropol Security Sorumluluk Alanları

1. **Sistem ve Servis Yetki Sınırı:** En az yetki, Polkit doğrulaması, `systemd` hardening ve D-Bus politika ayrımı.
2. **Ağ ve Firewall Yönetimi:** Varsayılan kapalı gelen trafik, uygulama/profil bazlı kural yönetimi, gerekirse `ufw` üstünden native **`nftables`** motoruna geçiş.
3. **Uygulama Sandbox ve Paket Denetimi:** AppArmor/Bubblewrap profilleri, yüklenen uygulamaların kaynak/imza/izin denetimi.
4. **Küresel İçerik ve Kullanım Politikası (Vault'tan Ayrılan Kapsam):**
   - Zararlı/yasaklı içerik kategorilerinin (hackleme araçları, oyun hilesi/exploit kaynakları, çıplaklık/yetişkin içeriği) kademeli ve şeffaf politika motoruyla engellenmesi.
   - Tarayıcı politikaları (Chromium/Firefox yönetilen enterprise politikaları + yerel DNS/RPZ veya filtreleme profili).
   - Yerel AI (`ZCI`, `ZEKANS`, `ZEPICA`, `ZETONE`, `ANCHA`) istem ve çıktı güvenlik kapıları.
5. **AI Güvenlik Sınırı (ZCI Security Boundary):** Mevcut `policy_engine.rs` omurgasının tüm AI ürün ailesine (`ZCI`, `ZEKANS`, `ZEPICA`, `ZETONE`, `ANCHA`) ve Vault erişim politikalarına genişletilmesi.
6. **Merkezi Denetim ve Olay Kaydı (Audit):** Tüm politika redleri, güvenlik ihlalleri ve Vault erişim olaylarının tek bir doğrulanabilir JSONL akışında toplanması.

---

## 4. Uygulama Yol Haritası (S1–S7)

### Aşama S1 — Politika Şeması ve Mevcut Omurga Sertleştirme
- `services/security` içindeki `policy_engine.rs` ve `audit_log.rs` için sürüm kontrollü politika şeması (`SecurityPolicyV1`).
- `ZCI`, `ZEKANS`, `ZEPICA`, `ZETONE`, `ANCHA` için ayrı ayrı yetki profillerinin tanımlanması.
- Vault (`zethropol-vault.service`) ile ortak `audit_log` ve Polkit sözleşmesinin kesinleştirilmesi.

### Aşama S2 — Firewall ve Ağ Kontrolü (`nftables` / Profil Yönetimi)
- Mevcut `ufw` okuma/kontrol katmanının genişletilmesi; ileri profiller için native `nftables` kural üretici ve doğrulayıcı motorun değerlendirilmesi.
- Varsayılan profiller: `Standard` (ev/ofis), `Strict` (halka açık ağ), `Offline-AI` (AI servislerinin dış ağa tamamen kapatılması).
- Kural değişikliklerinde otomatik geri alma (dead-man switch / syntax check) koruması.

### Aşama S3 — Uygulama Sandbox ve Yüklenen Uygulama Denetimi
- Kritik sistem ve masaüstü bileşenleri için AppArmor profillerinin `enforce` moduna alınması.
- Kurulan/çalıştırılan uygulamalar için kaynak doğrulaması (`pacman` / resmi depo / yerel depo vs. bilinmeyen ikili uyarısı).
- `ZEKANS` ve harici araç çağrıları için izole çalışma alanı (`bubblewrap` / `systemd-run` veya sınırlı namespace).

### Aşama S4 — Küresel İçerik Politikası ve Tarayıcı Denetimi
- **İçerik Politika Motoru:** Kategori bazlı (yetişkin/çıplaklık, hackleme/exploit, oyun hilesi, zararlı alan adları) deterministik kural seti ve yerel önbellekli liste yönetimi.
- **Tarayıcı Yönetimi:** Firefox (`policies.json`) ve Chromium tabanlı tarayıcılar (`/etc/chromium/policies/managed/`) için sistem politikası üretimi (güvenli arama zorlaması, zararlı uzantı engeli, DNS-over-HTTPS politika uyumu).
- **Yerel DNS / Ağ Filtresi:** Sistem genelinde tutarlı alan adı engelleme katmanı (bypass koruması ile).
- **Şeffaflık ve Kademe:** Kullanıcıya net engel nedeni gösterimi; ticari ürün kademesine (Seviye 2+) uygun politika profilleri.

### Aşama S5 — AI Ekosistemi Güvenlik Kapıları
- `ZCI`, `ZEKANS`, `ZEPICA`, `ZETONE` ve `ANCHA` için ortak politika denetimi (`policy_engine.rs` üzerinden).
- Yasaklı komut/araç kalıpları, istem enjeksiyonu (`untrusted.rs`) ve yetkisiz dosya/ağ erişimi engellemesi.
- Vault açıkken bile her AI bileşeninin yalnızca kendi izinli alt hacmine erişebilmesinin doğrulanması.

### Aşama S6 — Control Center Güvenlik Yönetimi
- `desktop/control-center` içinde Güvenlik sayfasının genişletilmesi:
  - Firewall durumu ve profil seçimi
  - AppArmor / Sandbox durumu
  - İçerik politikası profilleri ve durum göstergeleri
  - AI ajan yetki sınırları ve son güvenlik/denetim olayları
- Tüm işlemler salt D-Bus + Polkit üzerinden `zethropol-security.service` ile yürütülür.

### Aşama S7 — Doğrulama ve Kabul Testleri
- Birim ve entegrasyon testleri (`cargo test`, izole ağ/dosya sistemi testleri):
  - Yetkisiz kullanıcı firewall veya içerik politikasını değiştirememeli (Polkit reddi).
  - `SelfModificationDenied` ve yasaklı komutlar `policy_engine` tarafından kesin reddedilmeli.
  - Güvenilmez girdi (`untrusted.rs`) politika sınırını aşamamalı.
  - Firewall kural hatasında mevcut bağlantı/sistem kilitlenmeden eski kurala dönülmeli.
  - Tarayıcı politikaları ve içerik filtresi test profillerinde beklenen engellemeyi doğrulamalı.
  - Tüm red/ihlaller `audit_log` içinde eksiksiz ve değiştirilemez biçimde kayıt altına alınmalı.

---

## 5. Geliştirme Sırası ve Bağımlılıklar

1. **S1** (Politika şeması + Vault ortak denetim sözleşmesi) → **V2** (`zethropol-vault.service` prototipi) ile paralel ilerleyebilir.
2. **S2** (Firewall) ve **S3** (Sandbox/AppArmor) → Canlı sistem kurallarını bozmadan önce test ortamında doğrulanır.
3. **S4** (İçerik politikası & tarayıcı denetimi) → S2 ağ katmanı netleştikten sonra uygulanır.
4. **S5–S6** (AI kapıları + Control Center) → Vault V5 ve V7 ile uyumlu birleştirilir.
