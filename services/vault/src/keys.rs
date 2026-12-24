use crate::integrity::{constant_time_eq, sha256_hex};
use serde::{Deserialize, Serialize};
use std::time::{SystemTime, UNIX_EPOCH};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum KeySlotKind {
    UserPassphrase,
    RecoveryKey,
    Tpm2Sealed,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct KeySlotMetadata {
    pub slot_id: u8,
    pub kind: KeySlotKind,
    pub active: bool,
    pub label: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct RecoveryKeyGenerationResult {
    pub ok: bool,
    pub code: String,
    pub message: String,
    /// Returned once to the authorized caller; never persisted in plaintext or logged.
    pub recovery_key: Option<String>,
}

#[derive(Debug, Default)]
pub struct KeySlotStore {
    passphrase_hash: Option<String>,
    recovery_key_hash: Option<String>,
    tpm2_enrolled: bool,
    generation_counter: u64,
}

impl KeySlotStore {
    fn hash_secret(domain: &str, secret: &str) -> String {
        sha256_hex(format!("zethropol-vault-v3:{domain}:{secret}").as_bytes())
    }

    pub fn set_passphrase(&mut self, passphrase: &str) {
        self.passphrase_hash = Some(Self::hash_secret("pass", passphrase));
    }

    pub fn verify_passphrase(&self, passphrase: &str) -> bool {
        match &self.passphrase_hash {
            Some(expected) => {
                let candidate = Self::hash_secret("pass", passphrase);
                constant_time_eq(expected.as_bytes(), candidate.as_bytes())
            }
            None => false,
        }
    }

    pub fn rotate_passphrase(&mut self, old_pass: &str, new_pass: &str) -> Result<(), String> {
        if !self.verify_passphrase(old_pass) {
            return Err("Mevcut parola doğrulanamadı".to_string());
        }
        if new_pass.trim().len() < 8 {
            return Err("Yeni parola en az 8 karakter olmalıdır".to_string());
        }
        self.set_passphrase(new_pass);
        Ok(())
    }

    pub fn generate_recovery_key(&mut self) -> String {
        self.generation_counter = self.generation_counter.wrapping_add(1);
        let nanos = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .map(|d| d.as_nanos())
            .unwrap_or(0);
        let seed = format!(
            "zethropol-recovery:{}:{}:{}",
            nanos,
            self.generation_counter,
            std::process::id()
        );
        let digest = sha256_hex(seed.as_bytes()).to_ascii_uppercase();
        let key = format!(
            "ZETH-{}-{}-{}-{}-{}",
            &digest[0..4],
            &digest[4..8],
            &digest[8..12],
            &digest[12..16],
            &digest[16..20]
        );
        self.recovery_key_hash = Some(Self::hash_secret("recovery", &key));
        key
    }

    pub fn verify_recovery_key(&self, key: &str) -> bool {
        match &self.recovery_key_hash {
            Some(expected) => {
                let normalized = key.trim().to_ascii_uppercase();
                let candidate = Self::hash_secret("recovery", &normalized);
                constant_time_eq(expected.as_bytes(), candidate.as_bytes())
            }
            None => false,
        }
    }

    pub fn list_slots(&self) -> Vec<KeySlotMetadata> {
        vec![
            KeySlotMetadata {
                slot_id: 0,
                kind: KeySlotKind::UserPassphrase,
                active: self.passphrase_hash.is_some(),
                label: "Kullanıcı Parolası".to_string(),
            },
            KeySlotMetadata {
                slot_id: 1,
                kind: KeySlotKind::RecoveryKey,
                active: self.recovery_key_hash.is_some(),
                label: "Harici Kurtarma Anahtarı".to_string(),
            },
            KeySlotMetadata {
                slot_id: 2,
                kind: KeySlotKind::Tpm2Sealed,
                active: self.tpm2_enrolled,
                label: "TPM 2.0 Ölçümlü Kilit (İsteğe Bağlı)".to_string(),
            },
        ]
    }
}
