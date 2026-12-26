# Aşama 12 — Asus D515DA Gerçek Donanım Beta & 1.0 Kabul Listesi

**Hedef ISO:** `releases/iso/zethropol-os-0.1.0-x86_64.iso` (`x86-64-v1` saf Arch, 40 ücretsiz paket, UEFI + Limine, `zethropol-base 0.1.0-2`)  
**Hedef Donanım:** Asus D515DA (AMD Ryzen / Vega, UEFI)  
**Güvenlik Kuralı:** `services/recovery/src/recovery_service.rs` kilitleri (`rollback_execution_enabled=false`, `repair_execution_enabled=false`) beta boyunca korunur.

---

## 1. Önyükleme & Kurulum (BIOS/UEFI)
- [ ] Asus D515DA BIOS (`F2`): **Secure Boot = Disabled**, **Fast Boot = Disabled**.
- [ ] Önyükleme menüsü (`Esc`): USB bellek (**UEFI**) seçilerek canlı masaüstü açıldı.
- [ ] Masaüstündeki **Zethropol OS Kur** simgesi doğrudan çalıştı (hata yok).
- [ ] Disk: **Btrfs** (varsayılan `/@`, `/@home` alt hacimleri), Önyükleyici: **Limine**, Kullanıcı: sudo yetkili normal kullanıcı.
- [ ] Kurulum sonrası yeniden başlatmada Limine menüsünde **Zethropol OS** göründü ve SDDM → KDE Plasma 6 açıldı.

## 2. Donanım Uyumluluğu (Asus D515DA)
- [ ] **Ekran & Grafik (`amdgpu`):** Doğal çözünürlük (1920×1080), akıcı pencere animasyonları, ekran parlaklığı tuşları (`Fn+F5/F6`).
- [ ] **Ağ (Wi-Fi / Bluetooth):** Wi-Fi ağları listelendi, bağlandı, internet hızı kararlı; Bluetooth açık/eşleşebilir.
- [ ] **Ses (PipeWire):** Dahili hoparlör, mikrofon, ses açma/kapama tuşları ve kulaklık jakı çalışıyor.
- [ ] **Giriş Aygıtları:** Klavye (Türkçe Q), touchpad (çoklu dokunma/kaydırma), USB portları.
- [ ] **Güç & Uyku:** Pil yüzdesi/şarj durumu doğru, kapağı kapatınca uyku (`suspend`) ve uyanma (`resume`) sorunsuz, güç profilleri (`power-profiles-daemon` / `zethropol-power`) değişiyor.
- [ ] **Sıcaklık & Fan:** `zethropol-device-doctor` ve `zethropol-system-monitor` sensörleri ve CPU/RAM/disk bilgilerini doğru okuyor.

## 3. Servisler, Güvenlik & Kurtarma Tatbikatı
- [ ] `systemctl status zethropol.target` → **active**.
- [ ] `cat /etc/os-release` → `PRETTY_NAME="Zethropol OS"`.
- [ ] `sudo find /boot -maxdepth 3` → `/boot/EFI/arch-limine/limine.conf` mevcut ve `/boot` erişimi root-only (`0700`).
- [ ] `findmnt /` → `btrfs` (`subvol=/@`).
- [ ] `zethropol-control-center` → **Güvenlik**, **Ağ/NetWatch**, **Güncellemeler**, **Kurtarma** sekmeleri Polkit yetki akışıyla sorunsuz çalışıyor.
- [ ] `sudo snapper -c root list` (veya ilk paket güncellemesi sonrası `snap-pac` anlık görüntüsü) doğrulanıyor.

## 4. Masaüstü Uygulama Duman Testi
- [ ] **Zethropol Hub:** Açılıyor, kurulu paketleri listeliyor.
- [ ] **Zethropol Control Center:** Tüm sekmeler hatasız açılıyor.
- [ ] **Zethropol TV:** Canlı TV + radyo akışı sesli ve akıcı oynatılıyor, EPG görünüyor.
- [ ] **Zethropol NetWatch:** Canlı bağlantılar ve kural arayüzü çalışıyor.
- [ ] **Zethropol DeviceDoctor / DocLens / MediaForge / Garden / PetCare / RecipeBook:** Açılış kontrolü.

## 5. 1.0 Kararlı Sürüm Geçiş Ölçütü (Go / No-Go)
- Tüm 1–4. bölüm kritik maddeleri geçtiyse, bulunan küçük hata/cila kayıtları kapatıldıktan sonra `v1.0.0` sürüm etiketi (`git tag -a v1.0.0`) ve GPG imzalı final ISO üretimine geçilir.
