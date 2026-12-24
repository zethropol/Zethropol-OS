use crate::integrity::{constant_time_eq, hmac_sha256_hex, sha256_hex, ManifestEntry};
use serde::{Deserialize, Serialize};
use std::fs;
use std::path::Path;
use std::time::{SystemTime, UNIX_EPOCH};

pub const BACKUP_MANIFEST_FILE: &str = "backup-manifest.json";

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct BackupManifest {
    pub backup_id: String,
    pub created_unix: u64,
    pub source_version: String,
    pub entries: Vec<ManifestEntry>,
    pub signature_hex: String,
}

impl BackupManifest {
    fn canonical_payload(&self) -> String {
        let mut lines = Vec::with_capacity(self.entries.len() + 3);
        lines.push(format!("backup_id={}", self.backup_id));
        lines.push(format!("created_unix={}", self.created_unix));
        lines.push(format!("source_version={}", self.source_version));
        for e in &self.entries {
            lines.push(format!(
                "file={}|size={}|sha256={}",
                e.relative_path, e.size_bytes, e.sha256
            ));
        }
        lines.join("\n")
    }

    pub fn sign(&mut self, key: &[u8]) {
        self.signature_hex = hmac_sha256_hex(key, self.canonical_payload().as_bytes());
    }

    pub fn verify_signature(&self, key: &[u8]) -> bool {
        let expected = hmac_sha256_hex(key, self.canonical_payload().as_bytes());
        constant_time_eq(expected.as_bytes(), self.signature_hex.as_bytes())
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct BackupResult {
    pub ok: bool,
    pub code: String,
    pub message: String,
    pub backup_id: Option<String>,
    pub file_count: usize,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct RestoreResult {
    pub ok: bool,
    pub code: String,
    pub message: String,
    pub restored_files: usize,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct RecoveryReadinessReport {
    pub recovery_key_enrolled: bool,
    pub external_backups_recorded: usize,
    pub active_core_version: Option<String>,
    pub independent_os_recovery: bool,
    pub ready: bool,
}

pub fn create_external_backup(
    source_dir: &Path,
    backup_dir: &Path,
    source_version: &str,
    signing_key: &[u8],
) -> BackupResult {
    if !source_dir.is_dir() {
        return BackupResult {
            ok: false,
            code: "source-not-found".to_string(),
            message: "Yedeklenecek kaynak dizin bulunamadı".to_string(),
            backup_id: None,
            file_count: 0,
        };
    }

    if backup_dir == source_dir || backup_dir.starts_with(source_dir) {
        return BackupResult {
            ok: false,
            code: "same-location-denied".to_string(),
            message: "Harici yedek dizini kaynak Vault dizini ile aynı veya içinde olamaz"
                .to_string(),
            backup_id: None,
            file_count: 0,
        };
    }

    if let Err(e) = fs::create_dir_all(backup_dir) {
        return BackupResult {
            ok: false,
            code: "io-error".to_string(),
            message: format!("Yedek dizini oluşturulamadı: {e}"),
            backup_id: None,
            file_count: 0,
        };
    }

    let read_dir = match fs::read_dir(source_dir) {
        Ok(rd) => rd,
        Err(e) => {
            return BackupResult {
                ok: false,
                code: "io-error".to_string(),
                message: format!("Kaynak dizin okunamadı: {e}"),
                backup_id: None,
                file_count: 0,
            };
        }
    };

    let mut entries = Vec::new();
    for item in read_dir.flatten() {
        let path = item.path();
        if !path.is_file() {
            continue;
        }
        let Some(file_name) = path.file_name().and_then(|n| n.to_str()) else {
            continue;
        };
        let bytes = match fs::read(&path) {
            Ok(b) => b,
            Err(e) => {
                return BackupResult {
                    ok: false,
                    code: "io-error".to_string(),
                    message: format!("Dosya okunamadı ({file_name}): {e}"),
                    backup_id: None,
                    file_count: 0,
                };
            }
        };
        if let Err(e) = fs::write(backup_dir.join(file_name), &bytes) {
            return BackupResult {
                ok: false,
                code: "io-error".to_string(),
                message: format!("Yedek dosyası yazılamadı ({file_name}): {e}"),
                backup_id: None,
                file_count: 0,
            };
        }
        entries.push(ManifestEntry {
            relative_path: file_name.to_string(),
            sha256: sha256_hex(&bytes),
            size_bytes: bytes.len() as u64,
        });
    }

    entries.sort_by(|a, b| a.relative_path.cmp(&b.relative_path));

    let now = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_secs())
        .unwrap_or(0);
    let backup_id = format!("bkp-{now}");
    let mut manifest = BackupManifest {
        backup_id: backup_id.clone(),
        created_unix: now,
        source_version: source_version.to_string(),
        entries,
        signature_hex: String::new(),
    };
    manifest.sign(signing_key);

    let json = match serde_json::to_string_pretty(&manifest) {
        Ok(j) => j,
        Err(e) => {
            return BackupResult {
                ok: false,
                code: "serialize-error".to_string(),
                message: format!("Yedek manifestosu serileştirilemedi: {e}"),
                backup_id: None,
                file_count: 0,
            };
        }
    };

    if let Err(e) = fs::write(backup_dir.join(BACKUP_MANIFEST_FILE), json) {
        return BackupResult {
            ok: false,
            code: "io-error".to_string(),
            message: format!("Yedek manifestosu yazılamadı: {e}"),
            backup_id: None,
            file_count: 0,
        };
    }

    BackupResult {
        ok: true,
        code: "ok".to_string(),
        message: format!(
            "Harici yedek ({backup_id}) oluşturuldu ve imzalandı ({} dosya)",
            manifest.entries.len()
        ),
        backup_id: Some(backup_id),
        file_count: manifest.entries.len(),
    }
}

pub fn verify_and_restore_backup(
    backup_dir: &Path,
    target_dir: &Path,
    trusted_key: &[u8],
) -> RestoreResult {
    let manifest_raw = match fs::read_to_string(backup_dir.join(BACKUP_MANIFEST_FILE)) {
        Ok(s) => s,
        Err(_) => {
            return RestoreResult {
                ok: false,
                code: "manifest-missing".to_string(),
                message: "Yedek manifestosu bulunamadı".to_string(),
                restored_files: 0,
            };
        }
    };

    let manifest: BackupManifest = match serde_json::from_str(&manifest_raw) {
        Ok(m) => m,
        Err(e) => {
            return RestoreResult {
                ok: false,
                code: "manifest-invalid".to_string(),
                message: format!("Yedek manifestosu bozuk: {e}"),
                restored_files: 0,
            };
        }
    };

    if !manifest.verify_signature(trusted_key) {
        return RestoreResult {
            ok: false,
            code: "signature-invalid".to_string(),
            message: "Yedek manifesto imzası doğrulanamadı; geri yükleme reddedildi".to_string(),
            restored_files: 0,
        };
    }

    // Verify all files BEFORE writing anything to target_dir
    let mut staged_payloads: Vec<(String, Vec<u8>)> = Vec::with_capacity(manifest.entries.len());
    for entry in &manifest.entries {
        if entry.relative_path.contains("..") || entry.relative_path.starts_with('/') {
            return RestoreResult {
                ok: false,
                code: "backup-corrupt".to_string(),
                message: format!("Geçersiz yedek dosya yolu: {}", entry.relative_path),
                restored_files: 0,
            };
        }
        let Ok(bytes) = fs::read(backup_dir.join(&entry.relative_path)) else {
            return RestoreResult {
                ok: false,
                code: "backup-corrupt".to_string(),
                message: format!("Eksik yedek dosyası: {}", entry.relative_path),
                restored_files: 0,
            };
        };
        if bytes.len() as u64 != entry.size_bytes || sha256_hex(&bytes) != entry.sha256 {
            return RestoreResult {
                ok: false,
                code: "backup-corrupt".to_string(),
                message: format!(
                    "Bozuk veya değiştirilmiş yedek dosyası tespit edildi: {}",
                    entry.relative_path
                ),
                restored_files: 0,
            };
        }
        staged_payloads.push((entry.relative_path.clone(), bytes));
    }

    if let Err(e) = fs::create_dir_all(target_dir) {
        return RestoreResult {
            ok: false,
            code: "io-error".to_string(),
            message: format!("Hedef geri yükleme dizini oluşturulamadı: {e}"),
            restored_files: 0,
        };
    }

    for (name, bytes) in &staged_payloads {
        if let Err(e) = fs::write(target_dir.join(name), bytes) {
            return RestoreResult {
                ok: false,
                code: "io-error".to_string(),
                message: format!("Geri yükleme yazma hatası ({name}): {e}"),
                restored_files: 0,
            };
        }
    }

    RestoreResult {
        ok: true,
        code: "ok".to_string(),
        message: format!(
            "Yedek ({}) doğrulandı ve geri yüklendi ({} dosya)",
            manifest.backup_id,
            staged_payloads.len()
        ),
        restored_files: staged_payloads.len(),
    }
}
