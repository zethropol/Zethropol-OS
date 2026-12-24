use crate::keys::{KeySlotMetadata, KeySlotStore, RecoveryKeyGenerationResult};
use crate::models::{
    LayoutVerification, OperationResult, StorageBackendKind, SubvolumeSpec, VaultState,
    VaultStatus, REQUIRED_SUBVOLUMES,
};
use std::collections::HashSet;
use std::fs;
use std::path::{Path, PathBuf};

pub const MIN_CONTAINER_GIB: u64 = 1;
pub const MAX_CONTAINER_GIB: u64 = 512;
pub const VAULT_SERVICE_VERSION: &str = "0.1.0-v4";

#[derive(Debug, Clone)]
pub struct VaultConfig {
    pub backend: StorageBackendKind,
    pub container_path: PathBuf,
    #[allow(dead_code)]
    pub mount_root: PathBuf,
    /// Safety lock: keeps real host `cryptsetup`/`mkfs.btrfs`/`mount` execution disabled
    /// unless explicitly enabled in a controlled environment.
    pub execution_enabled: bool,
}

impl Default for VaultConfig {
    fn default() -> Self {
        Self {
            backend: StorageBackendKind::LoopbackContainer,
            container_path: PathBuf::from("/var/lib/zethropol/vault.luks"),
            mount_root: PathBuf::from("/run/zethropol-vault"),
            execution_enabled: false,
        }
    }
}

pub trait StorageDriver: Send + Sync {
    fn init_luks_btrfs(
        &mut self,
        container_path: &Path,
        size_gib: u64,
        passphrase: &str,
    ) -> Result<(), String>;
    fn open_luks_and_mount(&mut self, container_path: &Path, passphrase: &str) -> Result<(), String>;
    fn open_luks_bypass_mount(&mut self, container_path: &Path) -> Result<(), String>;
    fn update_passphrase(&mut self, new_passphrase: &str) -> Result<(), String>;
    fn sync_unmount_and_close(&mut self, container_path: &Path) -> Result<(), String>;
    fn list_present_subvolumes(&self) -> HashSet<String>;
    fn is_initialized(&self, container_path: &Path) -> bool;
}

/// Deterministic virtual/loopback prototype driver for V2 testing and dry-run verification.
/// Never touches real host partitions or live block devices.
#[derive(Debug, Default)]
pub struct VirtualLoopbackDriver {
    initialized: bool,
    passphrase_digest: Option<String>,
    mounted: bool,
    subvolumes: HashSet<String>,
    size_gib: u64,
}

impl VirtualLoopbackDriver {
    fn simple_key_tag(passphrase: &str) -> String {
        // Prototype-only in-memory tag for virtual driver; real LUKS2 uses Argon2id KDF.
        let mut acc: u64 = 0xcbf29ce484222325;
        for b in passphrase.as_bytes() {
            acc ^= u64::from(*b);
            acc = acc.wrapping_mul(0x100000001b3);
        }
        format!("{acc:016x}")
    }
}

impl StorageDriver for VirtualLoopbackDriver {
    fn init_luks_btrfs(
        &mut self,
        container_path: &Path,
        size_gib: u64,
        passphrase: &str,
    ) -> Result<(), String> {
        if let Some(parent) = container_path.parent() {
            if !parent.as_os_str().is_empty() && parent.starts_with("/tmp") {
                fs::create_dir_all(parent)
                    .map_err(|e| format!("Sanal dizin oluşturulamadı: {e}"))?;
            }
        }
        self.initialized = true;
        self.passphrase_digest = Some(Self::simple_key_tag(passphrase));
        self.size_gib = size_gib;
        self.mounted = false;
        self.subvolumes = REQUIRED_SUBVOLUMES
            .iter()
            .map(|(name, _, _)| (*name).to_string())
            .collect();
        Ok(())
    }

    fn open_luks_and_mount(&mut self, _container_path: &Path, passphrase: &str) -> Result<(), String> {
        if !self.initialized {
            return Err("Vault container henüz başlatılmamış".to_string());
        }
        let expected = self
            .passphrase_digest
            .as_deref()
            .ok_or_else(|| "Anahtar yuvası bulunamadı".to_string())?;
        if Self::simple_key_tag(passphrase) != expected {
            return Err("Parola doğrulanamadı".to_string());
        }
        self.mounted = true;
        Ok(())
    }

    fn open_luks_bypass_mount(&mut self, _container_path: &Path) -> Result<(), String> {
        if !self.initialized {
            return Err("Vault container henüz başlatılmamış".to_string());
        }
        self.mounted = true;
        Ok(())
    }

    fn update_passphrase(&mut self, new_passphrase: &str) -> Result<(), String> {
        if !self.initialized {
            return Err("Vault container henüz başlatılmamış".to_string());
        }
        self.passphrase_digest = Some(Self::simple_key_tag(new_passphrase));
        Ok(())
    }

    fn sync_unmount_and_close(&mut self, _container_path: &Path) -> Result<(), String> {
        if !self.mounted {
            return Ok(());
        }
        self.mounted = false;
        Ok(())
    }

    fn list_present_subvolumes(&self) -> HashSet<String> {
        if self.mounted {
            self.subvolumes.clone()
        } else {
            HashSet::new()
        }
    }

    fn is_initialized(&self, _container_path: &Path) -> bool {
        self.initialized
    }
}

pub struct VaultManager {
    config: VaultConfig,
    driver: Box<dyn StorageDriver>,
    keys: KeySlotStore,
    state: VaultState,
    size_gib: u64,
    active_clients: u32,
    last_error: Option<String>,
}

impl VaultManager {
    pub fn new(config: VaultConfig, driver: Box<dyn StorageDriver>) -> Self {
        let initial_state = if driver.is_initialized(&config.container_path) {
            VaultState::Locked
        } else {
            VaultState::Uninitialized
        };
        Self {
            config,
            driver,
            keys: KeySlotStore::default(),
            state: initial_state,
            size_gib: 0,
            active_clients: 0,
            last_error: None,
        }
    }

    pub fn state(&self) -> VaultState {
        self.state
    }

    #[cfg_attr(not(test), allow(dead_code))]
    pub fn set_active_clients(&mut self, count: u32) {
        self.active_clients = count;
    }

    pub fn list_key_slots(&self) -> Vec<KeySlotMetadata> {
        self.keys.list_slots()
    }

    pub fn generate_recovery_key(&mut self) -> RecoveryKeyGenerationResult {
        if self.state == VaultState::Uninitialized {
            return RecoveryKeyGenerationResult {
                ok: false,
                code: "uninitialized".to_string(),
                message: "Kurtarma anahtarı için Vault önce oluşturulmalıdır".to_string(),
                recovery_key: None,
            };
        }
        let key = self.keys.generate_recovery_key();
        RecoveryKeyGenerationResult {
            ok: true,
            code: "ok".to_string(),
            message: "Yeni kurtarma anahtarı oluşturuldu (harici ve güvenli ortamda saklayın)"
                .to_string(),
            recovery_key: Some(key),
        }
    }

    pub fn rotate_passphrase(&mut self, old_pass: &str, new_pass: &str) -> OperationResult {
        if self.state == VaultState::Uninitialized {
            return OperationResult::err(
                "uninitialized",
                "Vault henüz oluşturulmamış",
                self.state,
            );
        }
        if let Err(e) = self.keys.rotate_passphrase(old_pass, new_pass) {
            return OperationResult::err("rotate-failed", e, self.state);
        }
        if let Err(e) = self.driver.update_passphrase(new_pass) {
            return OperationResult::err("driver-rotate-failed", e, self.state);
        }
        OperationResult::ok("Vault parolası güncellendi ve eski parola iptal edildi", self.state)
    }

    pub fn unlock_with_recovery_key(&mut self, recovery_key: &str) -> OperationResult {
        if self.state == VaultState::Uninitialized {
            return OperationResult::err(
                "uninitialized",
                "Vault henüz oluşturulmamış",
                self.state,
            );
        }
        if self.state == VaultState::Unlocked {
            return OperationResult::ok("Vault zaten açık", self.state);
        }
        if !self.keys.verify_recovery_key(recovery_key) {
            return OperationResult::err(
                "invalid-recovery-key",
                "Kurtarma anahtarı doğrulanamadı",
                self.state,
            );
        }
        self.state = VaultState::Unlocking;
        match self.driver.open_luks_bypass_mount(&self.config.container_path) {
            Ok(()) => {
                self.state = VaultState::Unlocked;
                self.last_error = None;
                OperationResult::ok("Vault kurtarma anahtarı ile açıldı", self.state)
            }
            Err(e) => {
                self.state = VaultState::Locked;
                self.last_error = Some(e.clone());
                OperationResult::err("recovery-unlock-failed", e, self.state)
            }
        }
    }

    pub fn status(&self) -> VaultStatus {
        let present = self.driver.list_present_subvolumes();
        VaultStatus {
            version: VAULT_SERVICE_VERSION.to_string(),
            state: self.state,
            backend: self.config.backend,
            container_path: self.config.container_path.display().to_string(),
            size_gib: self.size_gib,
            execution_enabled: self.config.execution_enabled,
            active_clients: self.active_clients,
            subvolume_count: present.len(),
            last_error: self.last_error.clone(),
        }
    }

    pub fn list_subvolumes(&self) -> Vec<SubvolumeSpec> {
        let present = self.driver.list_present_subvolumes();
        REQUIRED_SUBVOLUMES
            .iter()
            .map(|(name, mount, desc)| SubvolumeSpec {
                name: (*name).to_string(),
                mount_point: (*mount).to_string(),
                responsibility: (*desc).to_string(),
                present: present.contains(*name),
            })
            .collect()
    }

    pub fn initialize_container(&mut self, size_gib: u64, passphrase: &str) -> OperationResult {
        if !(MIN_CONTAINER_GIB..=MAX_CONTAINER_GIB).contains(&size_gib) {
            return OperationResult::err(
                "invalid-size",
                format!(
                    "Vault boyutu {MIN_CONTAINER_GIB}–{MAX_CONTAINER_GIB} GiB aralığında olmalıdır"
                ),
                self.state,
            );
        }
        if passphrase.trim().len() < 8 {
            return OperationResult::err(
                "weak-passphrase",
                "Parola en az 8 karakter olmalıdır",
                self.state,
            );
        }
        if self.state == VaultState::Unlocked || self.state == VaultState::Locking {
            return OperationResult::err(
                "invalid-state",
                "Açık durumdaki Vault yeniden biçimlendirilemez",
                self.state,
            );
        }

        match self
            .driver
            .init_luks_btrfs(&self.config.container_path, size_gib, passphrase)
        {
            Ok(()) => {
                self.keys.set_passphrase(passphrase);
                self.size_gib = size_gib;
                self.state = VaultState::Locked;
                self.last_error = None;
                OperationResult::ok(
                    format!("LUKS2 + Btrfs sanal Vault ({size_gib} GiB) oluşturuldu ve kilitlendi"),
                    self.state,
                )
            }
            Err(e) => {
                self.last_error = Some(e.clone());
                self.state = VaultState::Error;
                OperationResult::err("init-failed", e, self.state)
            }
        }
    }

    pub fn unlock(&mut self, passphrase: &str) -> OperationResult {
        if self.state == VaultState::Uninitialized {
            return OperationResult::err(
                "uninitialized",
                "Vault henüz oluşturulmamış",
                self.state,
            );
        }
        if self.state == VaultState::Unlocked {
            return OperationResult::ok("Vault zaten açık", self.state);
        }
        if passphrase.is_empty() {
            return OperationResult::err(
                "invalid-passphrase",
                "Parola boş olamaz",
                self.state,
            );
        }

        self.state = VaultState::Unlocking;
        match self
            .driver
            .open_luks_and_mount(&self.config.container_path, passphrase)
        {
            Ok(()) => {
                self.state = VaultState::Unlocked;
                self.last_error = None;
                OperationResult::ok("Vault açıldı ve Btrfs alt hacimleri bağlandı", self.state)
            }
            Err(e) => {
                self.state = VaultState::Locked;
                self.last_error = Some(e.clone());
                OperationResult::err("unlock-failed", e, self.state)
            }
        }
    }

    /// Graceful drain + sync + unmount + LUKS2 close.
    pub fn lock(&mut self) -> OperationResult {
        if self.state == VaultState::Locked || self.state == VaultState::Uninitialized {
            return OperationResult::ok("Vault zaten kilitli", self.state);
        }
        if self.active_clients > 0 {
            return OperationResult::err(
                "busy",
                format!(
                    "Graceful drain bekliyor: {} aktif AI istemcisi dosya tanıtıcılarını kapatmadı",
                    self.active_clients
                ),
                self.state,
            );
        }

        self.state = VaultState::Locking;
        match self.driver.sync_unmount_and_close(&self.config.container_path) {
            Ok(()) => {
                self.state = VaultState::Locked;
                self.last_error = None;
                OperationResult::ok("Vault senkronize edildi, ayrıldı ve kilitlendi", self.state)
            }
            Err(e) => {
                self.state = VaultState::Error;
                self.last_error = Some(e.clone());
                OperationResult::err("lock-failed", e, self.state)
            }
        }
    }

    pub fn verify_layout(&self) -> LayoutVerification {
        if self.state != VaultState::Unlocked {
            return LayoutVerification {
                ok: false,
                checked_subvolumes: 0,
                missing_subvolumes: REQUIRED_SUBVOLUMES
                    .iter()
                    .map(|(n, _, _)| (*n).to_string())
                    .collect(),
                message: "Alt hacim doğrulaması için Vault açık olmalıdır".to_string(),
            };
        }

        let present = self.driver.list_present_subvolumes();
        let mut missing = Vec::new();
        for (name, _, _) in REQUIRED_SUBVOLUMES {
            if !present.contains(*name) {
                missing.push((*name).to_string());
            }
        }
        let ok = missing.is_empty();
        LayoutVerification {
            ok,
            checked_subvolumes: REQUIRED_SUBVOLUMES.len(),
            missing_subvolumes: missing,
            message: if ok {
                "Tüm 7 Btrfs alt hacmi doğrulandı".to_string()
            } else {
                "Eksik Btrfs alt hacimleri tespit edildi".to_string()
            },
        }
    }
}
