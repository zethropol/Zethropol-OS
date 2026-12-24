# ZCI Vault — Kullanma Kılavuzu

**Zethropol Core Intelligence Vault (`zethropol-vault`)**, Zethropol OS üzerindeki yapay zekâ bileşenlerinin (`ZCI`, `ZEKANS`, `ZEPICA`, `ZETONE`, `ANCHA`) kalıcı verilerini, Core sürümlerini ve yedeklerini güvenli, izole ve kurtarılabilir biçimde yöneten sistem servisidir.

> **Önemli Not:** Mevcut sürüm (`0.1.0-5`), canlı sistem diskini riske atmayan **sanal/loopback prototip** ve **`execution_enabled=false`** güvenlik kilidiyle çalışır. Gerçek NVMe/root bölümleme işlemleri V8–V9 aşamalarından önce etkinleştirilmez.

---

## 1. Kurulum ve Servisi Başlatma

Paketi kurduktan sonra servisi etkinleştirin (Fish terminal):

```fish
sudo pacman -U /home/Zevor/Zethropol-OS/packages/zethropol-vault/zethropol-vault-0.1.0-5-x86_64.pkg.tar.zst /home/Zevor/Zethropol-OS/packages/zethropol-control-center/zethropol-control-center-0.1.0-24-x86_64.pkg.tar.zst
sudo systemctl enable --now zethropol-vault.service
```

Servisin çalıştığını doğrulayın:

```fish
systemctl status zethropol-vault.service
```

---

## 2. Control Center Üzerinden Kullanım (Önerilen)

1. **Zethropol Control Center**'ı açın ve sol menüden **ZCI Vault** sekmesine geçin.
2. **Üst Durum Kartları:**
   - **Vault Durumu:** `UNINITIALIZED`, `LOCKED`, `UNLOCKED` veya `OFFLINE`
   - **Depolama:** `LUKS2 · Btrfs` ve tanımlı boyut (`GiB`)
   - **Aktif ZCI Core:** Çalışan doğrulanmış Core sürümü
   - **Kurtarma Hazırlığı:** Kurtarma anahtarı + harici yedek durumu
3. **Günlük İşlemler:**
   - **Aç (Unlock):** Parolanızı yazıp **Aç** düğmesine tıklayın (Polkit yönetici doğrulaması istenir).
   - **Kilitle (Lock):** Aktif AI tutamakları kapandıktan sonra Vault'u güvenli biçimde kilitler. Eğer bir AI servisi hâlâ dosya tutuyorsa **Graceful Drain** kilitlemeyi `busy` uyarısıyla engeller.
   - **Snapshot Al:** Mevcut durum için anlık görüntü kaydı oluşturur.
   - **Core Geri Al:** Sorunlu bir güncelleme sonrası önceki doğrulanmış Core sürümüne atomik olarak döner.
4. **Btrfs Alt Hacimleri:** `@zci_core`, `@zci_config`, `@zci_memory`, `@zci_runtime`, `@zci_models_meta`, `@zci_logs`, `@zci_snapshots` alt hacimlerinin bağlı/kilitli durumunu tek ekrandan izleyin.

---

## 3. Terminal (D-Bus / `busctl`) ile Kullanım

Tüm yetkili işlemler **D-Bus + Polkit** üzerinden yürütülür (`org.zethropol.Vault` / `/org/zethropol/Vault` / `org.zethropol.Vault1`):

### Durum ve Alt Hacimleri Görüntüleme
```fish
busctl call org.zethropol.Vault /org/zethropol/Vault org.zethropol.Vault1 GetStatus
busctl call org.zethropol.Vault /org/zethropol/Vault org.zethropol.Vault1 ListSubvolumes
busctl call org.zethropol.Vault /org/zethropol/Vault org.zethropol.Vault1 GetRecoveryReadiness
```

### İlk Kurulum (Container Başlatma — min. 8 karakter parola)
```fish
busctl call org.zethropol.Vault /org/zethropol/Vault org.zethropol.Vault1 InitializeContainer ts 32 "guclu-parolaniz"
```

### Açma (Unlock) ve Kilitleme (Lock)
```fish
busctl call org.zethropol.Vault /org/zethropol/Vault org.zethropol.Vault1 Unlock s "guclu-parolaniz"
busctl call org.zethropol.Vault /org/zethropol/Vault org.zethropol.Vault1 Lock
```

### Parola Değiştirme ve Kurtarma Anahtarı
```fish
# Parola yenileme (eski parola iptal edilir)
busctl call org.zethropol.Vault /org/zethropol/Vault org.zethropol.Vault1 RotatePassphrase ss "eski-parola" "yeni-guclu-parola"

# Harici kurtarma anahtarı üretme (çıktıdaki ZETH-... anahtarını harici ortamda saklayın)
busctl call org.zethropol.Vault /org/zethropol/Vault org.zethropol.Vault1 GenerateRecoveryKey

# Parola unutulduğunda kurtarma anahtarıyla açma
busctl call org.zethropol.Vault /org/zethropol/Vault org.zethropol.Vault1 UnlockWithRecoveryKey s "ZETH-XXXX-XXXX-XXXX-XXXX-XXXX"
```

### Harici Yedekleme ve Doğrulamalı Geri Yükleme
```fish
# Harici yedek oluşturma (hedef dizin kaynak dizinin içinde olamaz)
busctl call org.zethropol.Vault /org/zethropol/Vault org.zethropol.Vault1 CreateExternalBackup ss "/kaynak/dizin" "/mnt/harici-disk/zci-yedek"

# İmzalı ve SHA-256 doğrulamalı geri yükleme (bozuk yedek otomatik reddedilir)
busctl call org.zethropol.Vault /org/zethropol/Vault org.zethropol.Vault1 RestoreExternalBackup ss "/mnt/harici-disk/zci-yedek" "/hedef/dizin"
```

### Core Sürüm Yönetimi ve Geri Dönüş
```fish
busctl call org.zethropol.Vault /org/zethropol/Vault org.zethropol.Vault1 ListCoreReleases
busctl call org.zethropol.Vault /org/zethropol/Vault org.zethropol.Vault1 ListSnapshots
busctl call org.zethropol.Vault /org/zethropol/Vault org.zethropol.Vault1 CreateSnapshot s "guncelleme-oncesi"
busctl call org.zethropol.Vault /org/zethropol/Vault org.zethropol.Vault1 RollbackCore
```

---

## 4. Yapay Zekâ Bileşenlerinin Erişim Sınırları

Hiçbir AI uygulaması Vault'un tamamına doğrudan erişemez:

| Bileşen | İzinli Alt Hacimler | Yasaklı Alanlar |
|---|---|---|
| **ZCI** | `@zci_core` (RO), `@zci_config`, `@zci_memory`, `@zci_runtime` (RW) | — |
| **ZEKANS** | `@zci_config` (RO), `@zci_logs`, `@zci_runtime` (RW) | `@zci_memory`, `@zci_core` |
| **ZEPICA / ZETONE** | `@zci_models_meta` (RO), `@zci_runtime` (RW) | `@zci_memory`, `@zci_core` |
| **ANCHA** | `@zci_config`, `@zci_models_meta` (RO), `@zci_logs` (RW) | `@zci_memory`, `@zci_core` |

---

## 5. Güvenlik ve Sorun Giderme İpuçları
- **Vault kilitlenmiyor (`busy`):** Aktif bir AI tutamağı (`active_clients > 0`) vardır. `ListRuntimeLeases` ile aktif tutamakları kontrol edip serbest bırakın.
- **Kurtarma anahtarı saklama:** `GenerateRecoveryKey` ile üretilen `ZETH-...` anahtarı yalnızca bir kez gösterilir; asla Vault ile aynı diskte tutmayın.
- **Vault kilitliyken OS açılışı:** Zethropol OS'nin temel servisleri Vault'a bağımlı değildir; Vault kilitli veya çevrimdışı olsa bile sistem normal açılır.
