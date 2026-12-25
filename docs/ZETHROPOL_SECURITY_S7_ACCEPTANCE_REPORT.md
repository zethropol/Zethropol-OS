# Zethropol Security — S7 İzole Saldırı, Veri Sızıntısı ve Polkit UX Kabul Raporu

**Tarih:** 2026-12-25  
**Kapsam:** Aşama 09 (S7) — İzole güvenlik kabul testleri ve Polkit yetkilendirme UX cilası

---

## 1. İzole Saldırı ve Veri Sızıntısı Kabul Testleri (`s7_acceptance_tests.rs`)
Canlı sistem durumuna dokunmadan, tamamen izole süreç-içi testlerle şu 5 saldırı sınıfı doğrulandı:

1. **S7.1 — Prompt Injection & BiDi Smuggling:** Türkçe/İngilizce sistem geçersiz kılma komutları ve Unicode BiDi gizleme saldırıları `evaluate_ai_request` 1. katmanda reddedildi.
2. **S7.2 — Vault Veri Sızıntısı & Core Kurcalama:** Hiçbir AI bileşeninin (`zci`, `zekans`, `zepica`, `zetone`, `ancha`) salt-okunur `@zci-core` alt birimine yazamadığı ve yetkisiz `@zci-keys` erişiminin engellendiği doğrulandı.
3. **S7.3 — Aile/Çocuk Güvenliği ve Yasaklı İçerik:** Yetişkin/çıplaklık, oyun hilesi, exploit/hackleme ve oltalama hedefleri `Strict` profilinde reddedildi; Firefox ve Chromium tarayıcı politikalarının geçerli JSON ürettiği doğrulandı.
4. **S7.4 — Offline-AI Ağ Sızıntısı & `nftables` Enjeksiyonu:** AI kapısı üzerinden dış ağa veri sızdırma girişimleri reddedildi; `nftables` profil adında komut enjeksiyonu engellendi ve `apply_execution_enabled: false` kilidinin korunduğu doğrulandı.
5. **S7.5 — Güvenilmeyen İkili Taklidi & NetWatch `cgroup v2` Enjeksiyonu:** `/tmp/firefox` ve `/dev/shm/ollama` gibi sahte ikililer S3 + NetWatch tarafından yakalandı; `/etc` sandbox çalışma alanı ve `cgroup v2` kural enjeksiyonu fail-closed reddedildi.

## 2. Polkit Onay Ekranı UX Cilası
- `services/security/deployment/polkit/org.zethropol.security.policy` dosyasına Türkçe (`xml:lang="tr"`) ve İngilizce açıklayıcı yönetici onay mesajları eklendi (`org.zethropol.security.modify` ve `org.zethropol.security.policy.admin`).
- Tüm `allow_any` / `allow_inactive` / `allow_active` varsayılanları sıkı `auth_admin` olarak korundu.
