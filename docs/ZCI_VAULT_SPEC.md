# Zethropol Core Intelligence Vault — Teknik Şartname (V1)

**Durum:** V1 Dondurulmuş Tasarım Şartnamesi (Uygulama öncesi referans)  
**Hedef Platform:** Zethropol OS (Arch Linux tabanı · Limine · Btrfs/Snapper · systemd · D-Bus · Polkit · KDE Plasma 6)

> Bu belge **tasarım ve uygulama şartnamesidir**. Belgede tanımlanan Vault servisi, şifreleme, bütünlük doğrulama ve kurtarma mekanizmaları henüz canlı üretim güvencesi değildir; V2–V9 aşamalarında sanal diskler ve kabul testleriyle doğrulanacaktır.

---

## 1. Kapsam ve Mimari Konum

**ZCI Vault**, yapay zekâ uygulamalarından biri değildir; Zethropol OS yapay zekâ ekosisteminin (`ZCI`, `ZEKANS`, `ZEPICA`, `ZETONE`, `ANCHA`) güvenli biçimde kullanacağı **ortak depolama, şifreleme, bütünlük ve yetkilendirilmiş erişim altyapısıdır**.

### 1.1. Sorumluluk Sınırları
- **ZCI Vault kapsamı:** Kalıcı AI verilerinin şifreli depolanması (LUKS2 + Btrfs), Core sürüm izolasyonu ve atomik geri dönüş, Ed25519 imzalı manifesto bütünlüğü, anahtar/kurtarma yönetimi, uygulama bazlı erişim sınırı ve denetim kaydı.
- **Kapsam dışı (`Zethropol Security` ayrı kapsamı):** Küresel yasaklı içerik politikası, çıplaklık/hile filtreleme, tarayıcı/uygulama içerik denetimi ve firewall yeniden yazımı Vault kapsamında değildir; `services/security` yol haritasında ayrı yönetilir.
- **OS Hata İzolasyonu (Fail-Safe):** Temel işletim sistemi servisleri ve sistem kurtarma ortamı Vault'a bağımlı olamaz. Vault kilitli, eksik veya bozuk olsa dahi Zethropol OS normal açılır ve kurtarma ortamına ulaşılabilir.

### 1.2. Mevcut Zethropol OS Altyapısıyla İlişki
- **`services/security`:** Mevcut `policy_engine`, `policy_dbus`, `audit_log` ve `crypto_util` omurgası Vault politika ve denetim kayıtlarıyla entegre edilir; paralel güvenlik motoru yazılmaz.
- **`services/recovery`:** Mevcut Btrfs + Snapper + Limine (`limine-snapper-sync`) + Polkit altyapısı sistem kurtarmasını yönetir. `recovery_service.rs` içindeki `rollback_execution_enabled=false` ve `repair_execution_enabled=false` güvenlik kilitleri korunur; Vault kurtarması bu kilitleri aşmaz.
- **Mevcut AI servisleri (`zci-daemon`, `zci-runtime`, `zci-agent-service`, `zci-chat-service`, `zekans-code`, `zepica`, `zetone`, `ancha`):** V5 aşamasında kademeli göç (migration) ile Vault alt alanlarına bağlanır; hiçbir bileşen Vault köküne doğrudan tam erişim almaz.
- **Control Center (`desktop/control-center`):** Yalnızca arayüz katmanıdır; root yetkisiyle çalışmaz, tüm işlemleri D-Bus + Polkit üzerinden `zethropol-vault.service` aracılığıyla yürütür.

---

## 2. Depolama ve Dosya Sistemi Mimarisi

### 2.1. İkili Konuşlandırma Modeli (Lisans ve Yükseltme Uyumlu)
Seviye 1 (Ücretsiz) → Seviye 2+ yükseltmesinde canlı root bölümünü küçültme riskini ortadan kaldırmak için iki depolama arka ucu desteklenir:

| Senaryo | Arka Uç | Boyut Politikası |
|---|---|---|
| **Seviye 1 (Ücretsiz)** | Yok (disk alanı tüketmez) | 0 GiB |
| **Seviye 1 → Seviye 2+ Yükseltme** | **LUKS2 şifreli loopback container dosyası** (`/var/lib/zethropol/vault.luks`) | Dinamik / esnek (varsayılan 16–32 GiB, genişletilebilir) |
| **Yeni Kurulum (Seviye 2+)** | Fiziksel GPT LUKS2 bölümü veya loopback container | Disk kapasitesine göre uyarlanabilir (500 GB+ diskte ~80 GiB hedef) |

> **Büyük Model Ağırlıkları:** Çok gigabaytlık GGUF/Safetensors model dosyaları Vault içinde tutulmak zorunda değildir; salt-okunur ve SHA-256/manifesto doğrulamalı ayrı bir model deposunda yönetilebilir.

### 2.2. LUKS2 ve Btrfs Alt Hacim Düzeni
- **Şifreleme:** LUKS2 (`aes-xts-plain64`, Argon2id KDF — hedef donanımda açılış süresi ölçülerek ayarlanır).
- **Dosya Sistemi:** Btrfs (alt hacimler + anlık görüntü desteği). Btrfs snapshot'ları **yedekleme değildir**; fiziksel disk arızasına karşı harici şifreli yedekleme şarttır.

| Alt Hacim | Sorumluluk |
|---|---|
| `@zci_core` | İzole ZCI Core sürümleri (`/zci/cores/core-vN`, `active/current`) |
| `@zci_config` | Yapılandırma ve profiller |
| `@zci_memory` | Kalıcı uzun süreli hafıza (geçici sohbet oturumlarından ayrı) |
| `@zci_runtime` | Runtime çalışma verileri |
| `@zci_models_meta` | Model manifestoları ve metadata |
| `@zci_logs` | Vault erişim ve bütünlük denetim kayıtları |
| `@zci_snapshots` | Core sürüm ve kurtarma snapshot'ları |

---

## 3. Güvenlik, Bütünlük ve Yetkilendirme Modeli

### 3.1. Tek Yetkili Servis Mimarisi
Üç ayrı daemon yerine **tek yetkili sistem servisi** kullanılır:
- **Servis:** `zethropol-vault.service` (Rust · `zbus` · `systemd` hardening: `NoNewPrivileges=yes`, kısıtlı dosya sistemi/ağ/capability sınırları).
- **D-Bus Arayüzü:** `org.zethropol.Vault1` (Salt-okunur durum sorguları ve ayrıcalıklı işlemler ayrıştırılmış).
- **Polkit Aksiyonları (D-Bus tek başına yetki değildir):**
  - `org.zethropol.vault.status` — Durum ve sağlık bilgisi okuma
  - `org.zethropol.vault.unlock` — Vault açma / kilitleme
  - `org.zethropol.vault.integrity` — Bütünlük denetimi ve manifesto doğrulama
  - `org.zethropol.vault.manage` — Anahtar yönetimi, snapshot, Core sürüm geçişi
  - `org.zethropol.vault.recovery` — Kurtarma ve harici yedekten geri yükleme

### 3.2. Kriptografik Bütünlük (Pratik Güven Zinciri)
- Btrfs checksum ve standart LUKS2 tek başına kötü niyetli dosya değişikliğini engellemez.
- **Birincil Bütünlük Mekanizması:** **Ed25519 imzalı Core manifestoları** (korumalı genel anahtar ile doğrulama) + sürüm bazlı SHA-256 dosya ağacı.
- **Bootloader / Önyükleme Uyumu:** Zethropol OS'nin mevcut **Limine** önyükleyici yapısına uygun Secure Boot + TPM 2.0 ölçümleri değerlendirilir. Yuvarlanan Arch tabanında yüksek bakım maliyeti nedeniyle sistem geneli IMA appraisal ilk fazda zorunlu değildir; Core bütünlüğü imzalı manifestolarla sağlanır.

### 3.3. Anahtar Yönetimi ve Kurtarma
1. **Kullanıcı parolası:** Birincil erişim anahtarı (oturum açma ile Vault açma bağımsız kalabilir).
2. **TPM 2.0 (isteğe bağlı):** Destekleyen donanımda ölçümlü otomatik açma; tek kurtarma yöntemi olamaz.
3. **Kurtarma anahtarı:** Vault ile aynı diskte tutulmayan harici kurtarma anahtarı.

### 3.4. Uygulama Bazlı Erişim Sınırı
Her yapay zekâ bileşeni yalnızca kendi yetkilendirilmiş alt alanına erişebilir:
- `ZCI`: `@zci_core`, `@zci_memory`, `@zci_config`
- `ZEKANS`: Yalnızca yetkilendirilmiş araç yapılandırması ve işlem kayıtları
- `ZEPICA` / `ZETONE`: Yalnızca kendi model metadata ve üretim yapılandırmaları
- `ANCHA`: Bileşenler arası orkestrasyonda hiçbir bileşenin yetki sınırını aşamaz

---

## 4. Yaşam Döngüsü ve Core Güncelleme Protokolü

### 4.1. Zarif Durdurma ve Kilitleme (Graceful Drain)
Vault kilitlenirken (`umount` / `cryptsetup close` "target is busy" hatasını önlemek için):
1. `zethropol-vault.service` üzerinden `Locking` sinyali yayınlanır.
2. `zci-daemon`, `zci-runtime` ve bağlı AI servisleri yeni yazma isteklerini durdurur, açık dosya tanıtıcılarını kapatır (zaman aşımı ile denetlenir).
3. Btrfs `sync` tamamlanır, alt hacimler ayrılır ve LUKS2 aygıtı kapatılır.

### 4.2. İzole Core Güncelleme ve Atomik Geri Dönüş
1. İmzalı paket ve Ed25519 manifestosu indirilir ve doğrulanır.
2. Çalışan sürüme dokunmadan `/zci/cores/core-v(N+1)` hazırlanır.
3. Bağımlılık ve bütünlük testleri geçerse `active/current` atomik olarak yeni sürüme geçirilir.
4. Sağlık kontrolü başarısız olursa `active/current` otomatik olarak önceki doğrulanmış sürüme döndürülür.

---

## 5. Uygulama Yol Haritası (V1–V9)

1. **V1 — Mimari ve Teknik Şartname (Tamamlandı):** Bu belge.
2. **V2 — Vault Storage Prototipi (Sanal Disk / Loopback):** `zethropol-vault.service` iskeleti, loopback üzerinde LUKS2 + Btrfs alt hacim oluşturma, güvenli açma/kilitleme, graceful drain.
3. **V3 — Bütünlük ve Anahtar Yönetimi:** Ed25519 imzalı Core manifestoları, parola + kurtarma anahtarı + isteğe bağlı TPM 2.0, Polkit politikaları.
4. **V4 — Core Yaşam Döngüsü:** İzole `core-vN` yönetimi, atomik geçiş, snapshot ve otomatik geri dönüş.
5. **V5 — AI Ekosistemi Göçü:** `zci-runtime` (`127.0.0.1:29087`), `zci-daemon`, `zekans-code`, `zepica`, `zetone`, `ancha` için kademeli ve izole erişim entegrasyonu.
6. **V6 — Kurtarma ve Harici Yedekleme:** Harici şifreli yedekleme/geri yükleme, kurtarma anahtarı prosedürü, bağımsız kurtarma ortamı doğrulaması.
7. **V7 — Control Center Entegrasyonu:** Vault durum, açma/kilitleme, bütünlük, snapshot ve yedekleme sayfası (salt D-Bus/Polkit).
8. **V8 — ISO ve Kurulum Entegrasyonu:** Mevcut ISO/Limine önyükleme sorunları çözüldükten sonra Seviye 2+ kurulum ve Seviye 1 → Seviye 2 yükseltme entegrasyonu.
9. **V9 — Kabul Testleri:** Yanlış parola, yetkisiz erişim, değiştirilmiş Core dosyası, başarısız güncelleme geri dönüşü, güç kesintisi, TPM arızası, Vault kilitli iken OS açılışı ve harici yedekten dönüş testleri.

> **Öncelik Kuralı:** Gerçek kullanıcı sistem diski üzerinde bölümleme yapılmadan önce tüm V2–V6 doğrulamaları sanal/loopback disklerde tamamlanır.
