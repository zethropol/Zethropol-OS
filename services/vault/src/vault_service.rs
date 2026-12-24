use crate::backup_recovery::{
    create_external_backup, verify_and_restore_backup, BackupResult, RecoveryReadinessReport,
    RestoreResult,
};
use crate::core_lifecycle::{CoreLifecycleManager, CoreLifecycleResult, SnapshotRecord};
use crate::integrity::{verify_core_directory, CoreManifest, IntegrityReport};
use crate::keys::RecoveryKeyGenerationResult;
use crate::models::{OperationResult, VaultState};
use crate::runtime_access::{LeaseResult, RuntimeAccessManager};
use crate::storage::VaultManager;
use std::path::Path;
use std::process::Command;
use std::sync::{Arc, Mutex};
use zbus::interface;

pub const POLKIT_ACTION_STATUS: &str = "org.zethropol.vault.status";
pub const POLKIT_ACTION_UNLOCK: &str = "org.zethropol.vault.unlock";
pub const POLKIT_ACTION_INTEGRITY: &str = "org.zethropol.vault.integrity";
pub const POLKIT_ACTION_MANAGE: &str = "org.zethropol.vault.manage";
pub const POLKIT_ACTION_RECOVERY: &str = "org.zethropol.vault.recovery";

const PKCHECK_BIN: &str = "/usr/bin/pkcheck";
const DEFAULT_TRUSTED_MANIFEST_KEY: &[u8] = b"zethropol-vault-v3-dev-trusted-key";

pub trait Authorizer: Send + Sync {
    fn check_action(&self, action_id: &str, sender: Option<&str>) -> Result<(), String>;
}

#[derive(Debug, Default)]
pub struct PolkitAuthorizer;

impl Authorizer for PolkitAuthorizer {
    fn check_action(&self, action_id: &str, sender: Option<&str>) -> Result<(), String> {
        let bus_name = sender.ok_or_else(|| "D-Bus çağıran kimliği doğrulanamadı".to_string())?;
        let output = Command::new(PKCHECK_BIN)
            .arg("--action-id")
            .arg(action_id)
            .arg("--system-bus-name")
            .arg(bus_name)
            .arg("--allow-user-interaction")
            .output()
            .map_err(|e| format!("Polkit doğrulaması çalıştırılamadı: {e}"))?;

        if output.status.success() {
            Ok(())
        } else {
            Err(format!("Polkit yetki reddi ({action_id})"))
        }
    }
}

pub struct VaultService {
    manager: Arc<Mutex<VaultManager>>,
    lifecycle: Arc<Mutex<CoreLifecycleManager>>,
    runtime: Arc<Mutex<RuntimeAccessManager>>,
    backup_count: Arc<Mutex<usize>>,
    authorizer: Arc<dyn Authorizer>,
    trusted_manifest_key: Vec<u8>,
}

impl VaultService {
    pub fn new(manager: VaultManager, authorizer: Arc<dyn Authorizer>) -> Self {
        Self {
            manager: Arc::new(Mutex::new(manager)),
            lifecycle: Arc::new(Mutex::new(CoreLifecycleManager::default())),
            runtime: Arc::new(Mutex::new(RuntimeAccessManager::default())),
            backup_count: Arc::new(Mutex::new(0)),
            authorizer,
            trusted_manifest_key: DEFAULT_TRUSTED_MANIFEST_KEY.to_vec(),
        }
    }

    pub fn initialize_with_sender(
        &self,
        size_gib: u64,
        passphrase: &str,
        sender: Option<&str>,
    ) -> OperationResult {
        if let Err(msg) = self.authorizer.check_action(POLKIT_ACTION_MANAGE, sender) {
            let state = self.manager.lock().unwrap().state();
            return OperationResult::err("permission-denied", msg, state);
        }
        self.manager
            .lock()
            .unwrap()
            .initialize_container(size_gib, passphrase)
    }

    pub fn unlock_with_sender(&self, passphrase: &str, sender: Option<&str>) -> OperationResult {
        if let Err(msg) = self.authorizer.check_action(POLKIT_ACTION_UNLOCK, sender) {
            let state = self.manager.lock().unwrap().state();
            return OperationResult::err("permission-denied", msg, state);
        }
        self.manager.lock().unwrap().unlock(passphrase)
    }

    pub fn lock_with_sender(&self, sender: Option<&str>) -> OperationResult {
        if let Err(msg) = self.authorizer.check_action(POLKIT_ACTION_UNLOCK, sender) {
            let state = self.manager.lock().unwrap().state();
            return OperationResult::err("permission-denied", msg, state);
        }
        self.manager.lock().unwrap().lock()
    }

    pub fn rotate_passphrase_with_sender(
        &self,
        old_pass: &str,
        new_pass: &str,
        sender: Option<&str>,
    ) -> OperationResult {
        if let Err(msg) = self.authorizer.check_action(POLKIT_ACTION_MANAGE, sender) {
            let state = self.manager.lock().unwrap().state();
            return OperationResult::err("permission-denied", msg, state);
        }
        self.manager
            .lock()
            .unwrap()
            .rotate_passphrase(old_pass, new_pass)
    }

    pub fn generate_recovery_key_with_sender(
        &self,
        sender: Option<&str>,
    ) -> RecoveryKeyGenerationResult {
        if let Err(msg) = self.authorizer.check_action(POLKIT_ACTION_MANAGE, sender) {
            return RecoveryKeyGenerationResult {
                ok: false,
                code: "permission-denied".to_string(),
                message: msg,
                recovery_key: None,
            };
        }
        self.manager.lock().unwrap().generate_recovery_key()
    }

    pub fn unlock_with_recovery_key_sender(
        &self,
        recovery_key: &str,
        sender: Option<&str>,
    ) -> OperationResult {
        if let Err(msg) = self.authorizer.check_action(POLKIT_ACTION_RECOVERY, sender) {
            let state = self.manager.lock().unwrap().state();
            return OperationResult::err("permission-denied", msg, state);
        }
        self.manager
            .lock()
            .unwrap()
            .unlock_with_recovery_key(recovery_key)
    }

    pub fn verify_core_integrity_with_sender(
        &self,
        core_root: &str,
        manifest_json: &str,
        sender: Option<&str>,
    ) -> IntegrityReport {
        if let Err(msg) = self.authorizer.check_action(POLKIT_ACTION_INTEGRITY, sender) {
            return IntegrityReport {
                ok: false,
                core_version: String::new(),
                signature_valid: false,
                checked_files: 0,
                missing_files: Vec::new(),
                tampered_files: Vec::new(),
                message: msg,
            };
        }
        let manifest: CoreManifest = match serde_json::from_str(manifest_json) {
            Ok(m) => m,
            Err(e) => {
                return IntegrityReport {
                    ok: false,
                    core_version: String::new(),
                    signature_valid: false,
                    checked_files: 0,
                    missing_files: Vec::new(),
                    tampered_files: Vec::new(),
                    message: format!("Geçersiz manifesto JSON: {e}"),
                };
            }
        };
        verify_core_directory(Path::new(core_root), &manifest, &self.trusted_manifest_key)
    }

    pub fn stage_core_with_sender(
        &self,
        version: &str,
        core_dir: &str,
        manifest_json: &str,
        sender: Option<&str>,
    ) -> CoreLifecycleResult {
        if let Err(msg) = self.authorizer.check_action(POLKIT_ACTION_MANAGE, sender) {
            let lc = self.lifecycle.lock().unwrap();
            return CoreLifecycleResult {
                ok: false,
                code: "permission-denied".to_string(),
                message: msg,
                active_version: lc.active_version().map(str::to_string),
                previous_version: lc.previous_version().map(str::to_string),
            };
        }
        let manifest: CoreManifest = match serde_json::from_str(manifest_json) {
            Ok(m) => m,
            Err(e) => {
                let lc = self.lifecycle.lock().unwrap();
                return CoreLifecycleResult {
                    ok: false,
                    code: "invalid-manifest".to_string(),
                    message: format!("Geçersiz manifesto JSON: {e}"),
                    active_version: lc.active_version().map(str::to_string),
                    previous_version: lc.previous_version().map(str::to_string),
                };
            }
        };
        self.lifecycle.lock().unwrap().stage_release(
            version,
            Path::new(core_dir),
            &manifest,
            &self.trusted_manifest_key,
        )
    }

    pub fn activate_core_with_sender(
        &self,
        version: &str,
        health_ok: bool,
        sender: Option<&str>,
    ) -> CoreLifecycleResult {
        if let Err(msg) = self.authorizer.check_action(POLKIT_ACTION_MANAGE, sender) {
            let lc = self.lifecycle.lock().unwrap();
            return CoreLifecycleResult {
                ok: false,
                code: "permission-denied".to_string(),
                message: msg,
                active_version: lc.active_version().map(str::to_string),
                previous_version: lc.previous_version().map(str::to_string),
            };
        }
        self.lifecycle
            .lock()
            .unwrap()
            .activate_release(version, health_ok)
    }

    pub fn rollback_core_with_sender(&self, sender: Option<&str>) -> CoreLifecycleResult {
        if let Err(msg) = self.authorizer.check_action(POLKIT_ACTION_RECOVERY, sender) {
            let lc = self.lifecycle.lock().unwrap();
            return CoreLifecycleResult {
                ok: false,
                code: "permission-denied".to_string(),
                message: msg,
                active_version: lc.active_version().map(str::to_string),
                previous_version: lc.previous_version().map(str::to_string),
            };
        }
        self.lifecycle.lock().unwrap().rollback()
    }

    pub fn create_snapshot_with_sender(
        &self,
        reason: &str,
        sender: Option<&str>,
    ) -> Result<SnapshotRecord, String> {
        self.authorizer.check_action(POLKIT_ACTION_MANAGE, sender)?;
        Ok(self.lifecycle.lock().unwrap().create_snapshot(reason))
    }

    pub fn request_runtime_lease_with_sender(
        &self,
        component: &str,
        subvolume: &str,
        write: bool,
        sender: Option<&str>,
    ) -> LeaseResult {
        if let Err(msg) = self.authorizer.check_action(POLKIT_ACTION_STATUS, sender) {
            return LeaseResult {
                ok: false,
                code: "permission-denied".to_string(),
                message: msg,
                lease: None,
            };
        }
        let unlocked = self.manager.lock().unwrap().state() == VaultState::Unlocked;
        let mut rt = self.runtime.lock().unwrap();
        let res = rt.acquire_lease(component, subvolume, write, unlocked);
        if res.ok {
            let count = rt.active_count() as u32;
            self.manager.lock().unwrap().set_active_clients(count);
        }
        res
    }

    pub fn release_runtime_lease_inner(&self, lease_id: &str) -> bool {
        let mut rt = self.runtime.lock().unwrap();
        let removed = rt.release_lease(lease_id);
        if removed {
            let count = rt.active_count() as u32;
            self.manager.lock().unwrap().set_active_clients(count);
        }
        removed
    }

    pub fn create_external_backup_with_sender(
        &self,
        source_dir: &str,
        backup_dir: &str,
        sender: Option<&str>,
    ) -> BackupResult {
        if let Err(msg) = self.authorizer.check_action(POLKIT_ACTION_MANAGE, sender) {
            return BackupResult {
                ok: false,
                code: "permission-denied".to_string(),
                message: msg,
                backup_id: None,
                file_count: 0,
            };
        }
        let ver = self
            .lifecycle
            .lock()
            .unwrap()
            .active_version()
            .unwrap_or("unassigned")
            .to_string();
        let res = create_external_backup(
            Path::new(source_dir),
            Path::new(backup_dir),
            &ver,
            &self.trusted_manifest_key,
        );
        if res.ok {
            let mut cnt = self.backup_count.lock().unwrap();
            *cnt += 1;
        }
        res
    }

    pub fn restore_external_backup_with_sender(
        &self,
        backup_dir: &str,
        target_dir: &str,
        sender: Option<&str>,
    ) -> RestoreResult {
        if let Err(msg) = self.authorizer.check_action(POLKIT_ACTION_RECOVERY, sender) {
            return RestoreResult {
                ok: false,
                code: "permission-denied".to_string(),
                message: msg,
                restored_files: 0,
            };
        }
        verify_and_restore_backup(
            Path::new(backup_dir),
            Path::new(target_dir),
            &self.trusted_manifest_key,
        )
    }

    pub fn recovery_readiness(&self) -> RecoveryReadinessReport {
        let slots = self.manager.lock().unwrap().list_key_slots();
        let recovery_key_enrolled = slots.get(1).map(|s| s.active).unwrap_or(false);
        let backups = *self.backup_count.lock().unwrap();
        let active_core = self
            .lifecycle
            .lock()
            .unwrap()
            .active_version()
            .map(str::to_string);
        RecoveryReadinessReport {
            recovery_key_enrolled,
            external_backups_recorded: backups,
            active_core_version: active_core,
            independent_os_recovery: true,
            ready: recovery_key_enrolled && backups > 0,
        }
    }
}

#[interface(name = "org.zethropol.Vault1")]
impl VaultService {
    fn get_status(&self) -> String {
        let status = self.manager.lock().unwrap().status();
        serde_json::to_string(&status).unwrap_or_else(|_| "{}".to_string())
    }

    fn list_subvolumes(&self) -> String {
        let subs = self.manager.lock().unwrap().list_subvolumes();
        serde_json::to_string(&subs).unwrap_or_else(|_| "[]".to_string())
    }

    fn list_key_slots(&self, #[zbus(header)] header: zbus::message::Header<'_>) -> String {
        let sender = header.sender().map(|s| s.as_str());
        if self.authorizer.check_action(POLKIT_ACTION_STATUS, sender).is_err() {
            return "[]".to_string();
        }
        let slots = self.manager.lock().unwrap().list_key_slots();
        serde_json::to_string(&slots).unwrap_or_else(|_| "[]".to_string())
    }

    fn verify_layout(&self) -> String {
        let report = self.manager.lock().unwrap().verify_layout();
        serde_json::to_string(&report).unwrap_or_else(|_| "{}".to_string())
    }

    fn initialize_container(
        &self,
        #[zbus(header)] header: zbus::message::Header<'_>,
        size_gib: u64,
        passphrase: &str,
    ) -> String {
        let sender = header.sender().map(|s| s.as_str());
        let res = self.initialize_with_sender(size_gib, passphrase, sender);
        serde_json::to_string(&res).unwrap_or_else(|_| "{}".to_string())
    }

    fn unlock(
        &self,
        #[zbus(header)] header: zbus::message::Header<'_>,
        passphrase: &str,
    ) -> String {
        let sender = header.sender().map(|s| s.as_str());
        let res = self.unlock_with_sender(passphrase, sender);
        serde_json::to_string(&res).unwrap_or_else(|_| "{}".to_string())
    }

    fn lock(&self, #[zbus(header)] header: zbus::message::Header<'_>) -> String {
        let sender = header.sender().map(|s| s.as_str());
        let res = self.lock_with_sender(sender);
        serde_json::to_string(&res).unwrap_or_else(|_| "{}".to_string())
    }

    fn rotate_passphrase(
        &self,
        #[zbus(header)] header: zbus::message::Header<'_>,
        old_pass: &str,
        new_pass: &str,
    ) -> String {
        let sender = header.sender().map(|s| s.as_str());
        let res = self.rotate_passphrase_with_sender(old_pass, new_pass, sender);
        serde_json::to_string(&res).unwrap_or_else(|_| "{}".to_string())
    }

    fn generate_recovery_key(&self, #[zbus(header)] header: zbus::message::Header<'_>) -> String {
        let sender = header.sender().map(|s| s.as_str());
        let res = self.generate_recovery_key_with_sender(sender);
        serde_json::to_string(&res).unwrap_or_else(|_| "{}".to_string())
    }

    fn unlock_with_recovery_key(
        &self,
        #[zbus(header)] header: zbus::message::Header<'_>,
        recovery_key: &str,
    ) -> String {
        let sender = header.sender().map(|s| s.as_str());
        let res = self.unlock_with_recovery_key_sender(recovery_key, sender);
        serde_json::to_string(&res).unwrap_or_else(|_| "{}".to_string())
    }

    fn verify_core_integrity(
        &self,
        #[zbus(header)] header: zbus::message::Header<'_>,
        core_root: &str,
        manifest_json: &str,
    ) -> String {
        let sender = header.sender().map(|s| s.as_str());
        let report = self.verify_core_integrity_with_sender(core_root, manifest_json, sender);
        serde_json::to_string(&report).unwrap_or_else(|_| "{}".to_string())
    }

    fn list_core_releases(&self) -> String {
        let releases = self.lifecycle.lock().unwrap().list_releases();
        serde_json::to_string(&releases).unwrap_or_else(|_| "[]".to_string())
    }

    fn list_snapshots(&self) -> String {
        let snaps = self.lifecycle.lock().unwrap().list_snapshots();
        serde_json::to_string(&snaps).unwrap_or_else(|_| "[]".to_string())
    }

    fn stage_core_release(
        &self,
        #[zbus(header)] header: zbus::message::Header<'_>,
        version: &str,
        core_dir: &str,
        manifest_json: &str,
    ) -> String {
        let sender = header.sender().map(|s| s.as_str());
        let res = self.stage_core_with_sender(version, core_dir, manifest_json, sender);
        serde_json::to_string(&res).unwrap_or_else(|_| "{}".to_string())
    }

    fn activate_core(
        &self,
        #[zbus(header)] header: zbus::message::Header<'_>,
        version: &str,
        health_ok: bool,
    ) -> String {
        let sender = header.sender().map(|s| s.as_str());
        let res = self.activate_core_with_sender(version, health_ok, sender);
        serde_json::to_string(&res).unwrap_or_else(|_| "{}".to_string())
    }

    fn rollback_core(&self, #[zbus(header)] header: zbus::message::Header<'_>) -> String {
        let sender = header.sender().map(|s| s.as_str());
        let res = self.rollback_core_with_sender(sender);
        serde_json::to_string(&res).unwrap_or_else(|_| "{}".to_string())
    }

    fn create_snapshot(
        &self,
        #[zbus(header)] header: zbus::message::Header<'_>,
        reason: &str,
    ) -> String {
        let sender = header.sender().map(|s| s.as_str());
        match self.create_snapshot_with_sender(reason, sender) {
            Ok(snap) => serde_json::to_string(&snap).unwrap_or_else(|_| "{}".to_string()),
            Err(msg) => serde_json::json!({ "ok": false, "code": "permission-denied", "message": msg }).to_string(),
        }
    }

    fn get_runtime_contract(&self) -> String {
        let contract = self.runtime.lock().unwrap().contract();
        serde_json::to_string(&contract).unwrap_or_else(|_| "{}".to_string())
    }

    fn list_runtime_leases(&self) -> String {
        let leases = self.runtime.lock().unwrap().list_leases();
        serde_json::to_string(&leases).unwrap_or_else(|_| "[]".to_string())
    }

    fn request_runtime_lease(
        &self,
        #[zbus(header)] header: zbus::message::Header<'_>,
        component: &str,
        subvolume: &str,
        write: bool,
    ) -> String {
        let sender = header.sender().map(|s| s.as_str());
        let res = self.request_runtime_lease_with_sender(component, subvolume, write, sender);
        serde_json::to_string(&res).unwrap_or_else(|_| "{}".to_string())
    }

    fn release_runtime_lease(&self, lease_id: &str) -> bool {
        self.release_runtime_lease_inner(lease_id)
    }

    fn get_recovery_readiness(&self) -> String {
        let rep = self.recovery_readiness();
        serde_json::to_string(&rep).unwrap_or_else(|_| "{}".to_string())
    }

    fn create_external_backup(
        &self,
        #[zbus(header)] header: zbus::message::Header<'_>,
        source_dir: &str,
        backup_dir: &str,
    ) -> String {
        let sender = header.sender().map(|s| s.as_str());
        let res = self.create_external_backup_with_sender(source_dir, backup_dir, sender);
        serde_json::to_string(&res).unwrap_or_else(|_| "{}".to_string())
    }

    fn restore_external_backup(
        &self,
        #[zbus(header)] header: zbus::message::Header<'_>,
        backup_dir: &str,
        target_dir: &str,
    ) -> String {
        let sender = header.sender().map(|s| s.as_str());
        let res = self.restore_external_backup_with_sender(backup_dir, target_dir, sender);
        serde_json::to_string(&res).unwrap_or_else(|_| "{}".to_string())
    }

    #[zbus(signal)]
    async fn locking(emitter: &zbus::object_server::SignalEmitter<'_>, reason: &str)
        -> zbus::Result<()>;
}
