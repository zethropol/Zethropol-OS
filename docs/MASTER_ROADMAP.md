# Zethropol OS — Güncel 12 Aşamalı Ana Yol Haritası

**Son Güncelleme:** 2026-12-27  
**Hedef:** Zethropol OS 1.0 Kararlı Sürüm (Arch Linux · Limine · Btrfs/Snapper · KDE Plasma 6 · Rust/D-Bus/Polkit · ZCI + Vault + Security)

---

## 01 — Ürün Tanımı ve Mimari Tasarım
- **Durum:** Tamamlandı / Canlı Referans
- **Kapsam:** Zethropol Core Intelligence (**ZCI**) ana çekirdek şemsiyesi ve uzman bileşenleri (`ZEKANS`, `ZEPICA`, `ZETONE`, `ANCHA`), ticari kademeler (Seviye 1 Ücretsiz, Seviye 2+ Vault & Security), tehdit modeli ve 1.0 kabul ölçütleri.
- **Paket Dağıtım Kuralı:** ZCI, yerel AI ve otomasyonel uygulamalar yalnızca ücretli sürümlerde yer alır; bunlar dışındaki tüm masaüstü/sistem uygulamaları doğrudan `zethropol-local` deposuna (`packages/repo/manifest.txt` + `scripts/build-local-repo.sh`) eklenir.
- **Dayanaklar:** `docs/ARCHITECTURE.md`, `docs/SECURITY.md`, `docs/ZCI_VAULT_SPEC.md`, `docs/ZETHROPOL_SECURITY_ROADMAP.md`.

## 02 — Geliştirme Altyapısı ve GitHub
- **Durum:** Tamamlandı (Yerel Doğrulama + GitHub CI Hazır)
- **Mevcut:** Yerel Git akışı, root'suz `makepkg --clean --force`, 41 paketlik `zethropol-local` deposu (`scripts/build-local-repo.sh`), push/PR bazlı hafif GitHub CI (`.github/workflows/ci.yml`: kurtarma kilidi bekçisi + `security`/`vault`/`recovery` Rust `cargo test` + `control-center` QTest) ve yerel eşleniği (`scripts/ci-local.sh`).
- **Sürüm Etiketleme:** Dönüm noktası etiketleri (`git tag -a v0.9.0-security-vault-ci`) push aşamasında uygulanır.

## 03 — Temel OS ve Masaüstü Platformu
- **Durum:** İleri Düzeyde
- **Mevcut:** Arch Linux tabanı, **Limine** önyükleyici, KDE Plasma 6, `zethropol-base`, Neon Navy tema ve widget sistemi.
- **Varsayılan Masaüstü Araçları:** `zethropol-control-center`, `zethropol-hub`, `zethropol-quick-converter`, `zethropol-context-lens`, `zethropol-translator`, `zethropol-tv`.

## 04 — Temel Sistem Servisleri
- **Durum:** Tamamlandı (Faz 1 & Faz 2 — `zethropol-security` Ağ Politikası + `zethropol-netwatch 0.1.0-2`)
- **Mevcut:** `hardware`, `power`, `monitoring`, `performance`, `services`, `diagnostics`, `compatibility`, `phone-bridge` (tümü D-Bus + Polkit + systemd hardening), `zethropol-security` Ağ Politikası & NetWatch D-Bus uçları (`GetNetworkPolicyStatus`, `SetNetworkProfile`, `GetNetwatchSnapshot`, Polkit onaylı `SetAppNetworkRule`, `ListAppNetworkRules`), cgroup v2 `nftables` kural üretici ve bağımsız Qt6/QML **Zethropol NetWatch** (`desktop/netwatch`) uygulaması.

## 05 — Güncelleme ve Kurtarma Altyapısı
- **Durum:** Mevcut Sistemle Devam (Stabil)
- **Mevcut:** `zethropol-recovery`, `limine-snapper-sync`, Control Center `UpdateInstaller` ve `zethropol-update-helper`.
- **Güvenlik Kilitleri:** `services/recovery/src/recovery_service.rs` içindeki `rollback_execution_enabled=false` ve `repair_execution_enabled=false` kilitleri korunur.

## 06 — ZCI Güvenlik Mimarisi ve Vault
- **Durum:** V1–V7 Tamamlandı (`zethropol-vault 0.1.0-5` + Control Center ZCI Vault sekmesi)
- **Kalan (V8–V9):** Gerçek LUKS2 + Btrfs + TPM 2.0 + ISO entegrasyonu.
- **Kural:** Gerçek donanıma geçmeden önce tüm disk/kurtarma testleri **QEMU/KVM sanal makinesinde** doğrulanır.

## 07 — ZCI Çalışma Zamanı ve Yerel Modeller
- **Durum:** Tamamlandı (Çekirdek + Arka Plan Olay Tabanlı Yönlendirici)
- **Mevcut:** `zci-daemon`, `zci-runtime`, `zci-chat`, `local-inference`, Ollama (`127.0.0.1:29087`) ve `services/zci-daemon/src/event_bus.rs` (olay tabanlı gömülü yönlendirici: sistem arızası → `ZETONE`, zamanlı görev → `ZEKANS`, görsel → `ZEPICA`, orkestrasyon → `ANCHA`).

## 08 — ZCI ile OS Servislerinin Bütünleşmesi
- **Durum:** Tamamlandı (Zorunlu `EvaluateAiGate` Kapısı Bağlandı)
- **Kural:** Arayüz veya arka plan tetiklemesi fark etmeksizin tüm AI bileşenleri (`ZCI`, `ZEKANS`, `ZEPICA`, `ZETONE`, `ANCHA`) her araç/sistem/veri çağrısında **Vault erişim matrisi** ve **Security S5 `EvaluateAiGate`** kapısından zorunlu geçer (`dispatch_with_mandatory_gate`, erişilemez durumda fail-closed).

## 09 — Güvenlik Politikaları ve Akıllı Kullanıcı Deneyimi
- **Durum:** S1–S7 Tamamlandı (`zethropol-security` + Control Center S6 paneli + S7 izole kabul testleri & Polkit UX)
- **Temel Vizyon:** Veri sızıntısını sıfırlamak, gömülü AI'ın saldırı yüzeyi olmasını engellemek ve çocukların/ailelerin güvenle bilgiye erişebileceği korumalı bir internet ortamı sunmak (yetişkin/çıplaklık, hackleme/exploit, oyun hilesi ve zararlı/oltalama engellemesi).
- **Tamamlanan (S7):** İzole saldırı/veri sızıntısı kabul testleri (`s7_acceptance_tests.rs`), Türkçe/İngilizce Polkit onay ekranı UX cilası (`org.zethropol.security.policy`) ve kabul raporu (`docs/ZETHROPOL_SECURITY_S7_ACCEPTANCE_REPORT.md`).

## 10 — Zethropol TV ve Bütünleşik Masaüstü
- **Durum:** Tamamlandı (`zethropol-tv 0.1.0-26` · 114/114 EPG · Son Gözden Geçirme Tamam)
- **Kapsam:** `zethropol-tv`, 15 sekmeli `zethropol-control-center`, ortak Neon Navy tasarım dili ve kısayol/menü bütünlüğü son kontrolü tamamlandı. *(Eksik uygulama logoları ve `docs/showcase/` tanıtım yazıları şu an için opsiyonel olarak ertelendi.)*

## 11 — Paketleme, ISO ve Güvenli Dağıtım
- **Durum:** Tamamlandı (Temiz QEMU/KVM UEFI + Limine + Btrfs + 40 Paket + GPG Doğrulandı)
- **Kapsam:** 48 paketlik `zethropol-local` deposu (`--gpg-key` imzalama/doğrulama ve `SHA256SUMS`), 40 ücretsiz paket + `bootloader_config: Limine` ile ISO/`archinstall` eşitlemesi, `scripts/verify-stage11-readiness.sh` 6/6 kabul paketi ve gerçek **QEMU/KVM UEFI OVMF** canlı kurulum → kurulu disk önyükleme testi (`/boot/EFI/arch-limine/limine.conf`, `btrfs /@ zstd:3`, `zethropol.target active`, `40/40` paket) doğrulandı.

## 12 — Beta, Kararlılık ve İlk Kararlı Sürüm (1.0)
- **Durum:** Canlı Donanım Betası Başarıyla Çalışıyor (**Asus D515DA**)
- **Hedef Test Donanımı:** **Asus D515DA** (UEFI + Limine + Btrfs + KDE Plasma 6 kuruldu; ev içi kalıcı LAN `pacman` deposu `zethropol-lan-repo.service` ile canlı OTA güncelleme doğrulandı; gerçek donanımda yakalanan `fakeroot`, AUR/Flatpak nötr UX, `zethropol-configuration` 226/NAMESPACE, `zethropol-base` fastfetch logosu ve `zethropol-hardware` NVMe `smartctl 7.5` JSON hataları paketlenip canlı doğrulandı).

---

## Kaldığımız Yer (2026-12-26) & Sıradaki Adımlar

### Son Oturumda Tamamlananlar (2026-12-25 / 26)
- [x] **02 — Hafif CI:** `.github/workflows/ci.yml` + `scripts/ci-local.sh` (kurtarma kilidi bekçisi, `security`/`vault`/`recovery` Rust `cargo test`, Control Center QTest 13/13) + `RecoveryTest.cpp` `VaultBridge` düzeltmesi
- [x] **04 (Faz 1 & 2) — Ağ Politikası & NetWatch:** `services/security/src/netwatch.rs` + Polkit onaylı cgroup v2 `nftables` kuralları + `zethropol-netwatch` (`0.1.0-3`, logolu)
- [x] **09 (S7) — Güvenlik Kabul & Polkit UX:** `s7_acceptance_tests.rs` (38/38 test), `content_policy.rs` sertleştirme, Türkçe/İngilizce `org.zethropol.security.policy` ve `docs/ZETHROPOL_SECURITY_S7_ACCEPTANCE_REPORT.md`
- [x] **07–08 — Gömülü Arka Plan AI Olay Akışı:** `services/zci-daemon/src/event_bus.rs` (`ZETONE` arıza uyarısı, `ZEKANS` zamanlı görev) + zorunlu fail-closed `EvaluateAiGate` (11/11 test)
- [x] **ResourcePulse Entegrasyonu:** `zethropol-system-monitor` (`0.1.0-11`, 2/2 QTest) içine canlı darboğaz teşhis şeridi eklendi
- [x] **Yeni `zethropol-local` Masaüstü Uygulamaları (Depo: 48 Paket, Zethropol Hub'da görünür):**
  - `zethropol-doclens` (`0.1.0-2` — Faz 1 & 2: çevrimdışı OCR, alan/tablo çıkarımı, aranabilir PDF, SANE tarayıcı, toplu klasör işleme, logolu)
  - `zethropol-mediaforge` (`0.1.0-2` — Faz 1 & 2: video/ses/görsel dönüştürme, kırpma, boyut karşılaştırması, ses+video birleştirme, toplu klasör, logolu)
  - `zethropol-device-doctor` (`0.1.0-2` — Faz 1 & 2: PCI/sürücü/USB/disk/sıcaklık tanılama, MD/JSON rapor, donanım geçmişi & snapshot farkı)
  - `zethropol-recipe-book` (`0.1.0-3` — tarif defteri, porsiyon ölçekleme, alışveriş listesi, web arama + `schema.org/Recipe` JSON-LD içe aktarım, PDF/JSON toplu kitap içe/dışa aktarım, Cafe&Lounge kategorileri)
  - `zethropol-garden` (`0.1.0-1` — bitki bakımı, sulama geri sayımı, gelişim günlüğü, özellik & fotoğraf ile tür tanıma, genişletilebilir katalog)
  - `zethropol-pet-care` (`0.1.0-1` — evcil hayvan pasaportu, aşı/parazit takvimi, randevu/kilo günlüğü, ırk tanıma sihirbazı, belirti/zoonoz ön değerlendirme, mobil uyumlu `schema_version: 1` + `docs/showcase/zethropol-pet-care.md`)

- [x] **10 — Zethropol TV (`0.1.0-26`) & Bütünleşik Masaüstü Son Gözden Geçirme:** Doğuş/Demirören/Can/Turkuvaz/TürkMedya kanalları, akış onarımları (Radyo Viva, Pal Slow, Red Bull TV, a2 TV, Tay TV), 114/114 EPG kapsamı ve `.desktop`/Hub metaveri cilası

- [x] **11 — Paketleme, ISO ve Güvenli Dağıtım (Tamamlandı):** 48/48 paket saf Arch Linux temiz chroot ile `%100 x86-64-v1` (sıfır CachyOS izi — Pentium E5400'den Asus D515DA'ya tam uyumlu), 40 ücretsiz paket + `archinstall` 4.5 `bootloader_config: Limine` eşitlemesi, `zethropol-base 0.1.0-2` **Zethropol OS** Limine/`os-release` markalaması, `--gpg-key` depo/paket imzalama, `--uefi` OVMF QEMU desteği ve temiz **QEMU/KVM UEFI + Limine** canlı kurulum → kurulu disk + canlı masaüstü uygulama açılış doğrulaması (`Zethropol Hub`, `Control Center`, `Zethropol TV`, `NetWatch` doğrulandı)

- [x] **12 (Asus D515DA İlk Gerçek Donanım Beta Kurulumu & Canlı Düzeltmeler):**
  - Asus D515DA'ya temiz UEFI + Limine + Btrfs kurulumu yapıldı (`56` paketlik depo, `48` ücretsiz paket, `zethropol-market-widget 0.2.0-2` + `zethropol-earthquake-widget 0.1.0-8` + 7 ek uygulama/widget dahil).
  - Kalıcı ev içi LAN `pacman` deposu (`scripts/serve-lan-repo.sh --port 8888 --install-user-service`) kuruldu ve Asus'a canlı güncelleme akışı doğrulandı.
  - Gerçek donanım betasında yakalanan 4 hata kalıcı çözülüp canlı doğrulandı: `fakeroot` bağımlılığı + `zethropol-control-center 0.1.0-26` (eksik isteğe bağlı AUR/Flatpak nötr `disabled`), `zethropol-configuration 0.1.0-2` (`ConfigurationDirectory=zethropol`, systemd `226/NAMESPACE` düzeltmesi), `zethropol-base 0.1.0-3` (sistem geneli Zethropol `fastfetch` logosu), `zethropol-hardware 0.1.0-8` (`WDC PC SN530` + `smartctl 7.5` NVMe Diagnostics JSON dayanıklılığı).

### Sıradaki Adımlar
- [ ] **12 (1.0 Final Hazırlık):** Yeni paketleri `sudo ./scripts/build-portable-packages.sh` ile `%100 x86-64-v1` eşitle → GPG imzalı 1.0 final ISO üretimi → uzun süreli Asus D515DA kararlılık/uyku/kurtarma doğrulaması → `v1.0.0` sürüm etiketi
- [ ] **Web & Uzak Depo:** Web sitesi açıldığında HTTPS uzak `pacman` deposu (`SigLevel = Required DatabaseRequired`) yayına alma
- [ ] **Opsiyonel / İleri Cila:** Eksik uygulama logoları (`DeviceDoctor`, `RecipeBook`, `Garden`, `PetCare`) ve `docs/showcase/` web tanıtım yazıları
- [ ] **Mobil (İleri Adım):** `Zethropol PetCare` Android (Google Play Store) sürümü planlaması (`schema_version: 1` uyumlu)

