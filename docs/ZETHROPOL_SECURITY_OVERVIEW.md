# Zethropol Security Nedir, Ne Yapar ve Nasıl Çalışır?

**Zethropol Security (`zethropol-security`)**, Zethropol OS'nin işletim sistemi genelindeki güvenlik politikalarını, yapay zekâ ajanlarının yetki sınırlarını, ağ/firewall profillerini, uygulama izolasyonunu ve denetim kayıtlarını tek bir yetkili sistem servisinde toplayan çekirdek güvenlik katmanıdır.

Kısaca özetlemek gerekirse: **ZCI Vault veriyi şifreli kasada korur; Zethropol Security ise kimin, ne zaman, hangi kurala göre o sisteme ve verilere dokunabileceğini belirler.**

---

## 1. Temel Tasarım İlkeleri
Zethropol Security üç değişmez ilke üzerine kuruludur:
- **Varsayılan Red (Fail-Closed):** Bilinmeyen bir ajan, bozuk bir politika dosyası veya doğrulanamayan bir girdi geldiğinde sistem izin vermek yerine işlemi reddeder.
- **En Az Yetki & Servis Sınırı:** Control Center veya masaüstü uygulamaları hiçbir zaman `root` yetkisiyle çalışmaz. Ayrıcalıklı her istek **D-Bus + PolicyKit (Polkit)** üzerinden servis sınırında doğrulanır.
- **Öz-Değiştirme Kilidi:** Hiçbir yapay zekâ bileşeni kendi güvenlik politikasını, ceza/kilit durumunu, `recovery` kilitlerini veya sistem güvenlik dosyalarını değiştiremez.

---

## 2. Tam Olarak Ne Yapar? (6 Ana Katman)

### A. Aksiyon Sınıflandırma ve Ceza/Kilit Motoru (Çekirdek Politika Motoru)
Her yapay zekâ isteğini deterministik olarak 5 sınıftan birine ayırır (`ReadOnly`, `UserSpaceSafe`, `SystemStateChange`, `Privileged`, `SelfModificationDenied`). Tekrarlayan ihlallerde ajanın ceza puanını artırır ve gerekirse otomatik kilitleme (lockout) uygular. Kilidi yalnızca yönetici (Polkit `auth_admin`) kaldırabilir.

### B. AI Ürün Ailesi Yetki Şeması (`SecurityPolicyV1` — S1)
`ZCI`, `ZEKANS`, `ZEPICA`, `ZETONE` ve `ANCHA` için ayrı ayrı yetki profilleri tanımlar:
- Her bileşenin hangi **ZCI Vault** alt hacmine (`@zci_core`, `@zci_memory`, `@zci_config`, `@zci_models_meta`, `@zci_logs`, `@zci_runtime`) salt-okunur (RO) veya yazılabilir (RW) erişebileceğini belirler.
- Örneğin `ZEKANS` ve `ANCHA`, `@zci_memory` veya `@zci_core` alanlarına dokunamaz; `ZEPICA` ve `ZETONE` varsayılan olarak dış ağa kapalıdır (`DenyAll`).

### C. Firewall & Ağ Kontrolü (`nftables` Profilleri — S2)
Mevcut `ufw` ve AppArmor durumunu izlemenin yanında 3 deterministik `nftables` profili üretir ve doğrular:
- **`Standard`:** Ev/ofis — istenmeyen gelen trafiği düşürür (`policy drop`), mevcut bağlantıları ve loopback'i korur.
- **`Strict`:** Halka açık ağ — ICMP ping dahil tüm gelen trafiği kapatır.
- **`Offline-AI`:** Giden trafik dahil yalnızca yerel `127.0.0.1` (`lo`) iletişimine izin verir; AI bileşenlerini dış ağdan tamamen izole eder.

### D. Uygulama Yolu Denetimi & `bubblewrap` Sandbox (S3)
- Çalıştırılacak ikili dosyaların yolunu denetler: `/usr/bin/` ve `/usr/lib/zethropol/` gibi paket yöneticisi kontrolündeki yolları güvenli sayar; `/tmp/`, `/dev/shm/`, `Downloads/`/`İndirilenler/` yürütmelerini ve `..` (path traversal) girişimlerini reddeder.
- Harici araç veya `ZEKANS` çalıştırmaları için yalnızca hedefli çalışma alanını bağlayan, ağ/PID/IPC izoleli en-az-yetki **`bubblewrap` (`bwrap`)** profili üretir.

### E. Küresel İçerik Politikası & Tarayıcı Politikaları (S4)
- Yetişkin/çıplaklık, hackleme/exploit, oyun hilesi ve zararlı/oltalama kategorilerini `Strict` / `Standard` profillerine göre deterministik olarak engeller.
- Firefox (`policies.json`) ve Chromium (`URLBlocklist`, `ForceGoogleSafeSearch`, `SafeBrowsingProtectionLevel`) için yönetilen tarayıcı politika şablonları üretir.

### F. 4 Katmanlı Birleşik AI Güvenlik Kapısı (S5)
Bir yapay zekâ bileşeninden gelen her istemi veya komutu sırayla 4 kapıdan geçirir:
1. **Ajan Profil & Ağ Sınırı** → Bilinmeyen ajan veya `DenyAll` ağ talebi reddedilir.
2. **Vault Alt Hacim Sınırı** → Yetkisiz alt hacim erişimi reddedilir.
3. **Yıkıcı Komut & Kilit Koruması** → `rm -rf /`, `mkfs.`, `| sh`, `rollback_execution_enabled=true` gibi yıkıcı/kilit aşan kalıplar engellenir.
4. **İstem Enjeksiyonu & İçerik Kapısı** → `untrusted.rs` ile prompt override / gizli karakter (bidi smuggling) saldırıları ve yasaklı içerikler engellenir.

---

## 3. Arka Planda Nasıl Çalışır?

1. **Systemd İzolasyonu:** `zethropol-security.service` açılışta `ProtectSystem=strict`, `NoNewPrivileges=true`, `MemoryDenyWriteExecute=true`, `RestrictAddressFamilies=AF_UNIX` sıkılaştırmalarıyla arka planda başlar.
2. **D-Bus İletişimi:** Sistem veriyolunda `org.zethropol.Security` adını alır. Control Center (**Security** sekmesi — S6) ve diğer Zethropol servisleri tüm sorguları ve doğrulamaları bu D-Bus arayüzünden yapar.
3. **Değiştirilemez Denetim Kaydı (Hash-Chained Audit Log):** Verilen tüm izin/red kararları `/var/log/zethropol-security/zci-audit.jsonl` dosyasına zincirli SHA-256 özetiyle yazılır; kayıt üzerinde sonradan oynama yapılırsa bütünlük kontrolü bunu anında tespit eder.
