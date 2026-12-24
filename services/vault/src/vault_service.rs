use crate::models::OperationResult;
use crate::storage::VaultManager;
use std::process::Command;
use std::sync::{Arc, Mutex};
use zbus::interface;

pub const POLKIT_ACTION_STATUS: &str = "org.zethropol.vault.status";
pub const POLKIT_ACTION_UNLOCK: &str = "org.zethropol.vault.unlock";
pub const POLKIT_ACTION_INTEGRITY: &str = "org.zethropol.vault.integrity";
pub const POLKIT_ACTION_MANAGE: &str = "org.zethropol.vault.manage";
pub const POLKIT_ACTION_RECOVERY: &str = "org.zethropol.vault.recovery";

const PKCHECK_BIN: &str = "/usr/bin/pkcheck";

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
    authorizer: Arc<dyn Authorizer>,
}

impl VaultService {
    pub fn new(manager: VaultManager, authorizer: Arc<dyn Authorizer>) -> Self {
        Self {
            manager: Arc::new(Mutex::new(manager)),
            authorizer,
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

    #[zbus(signal)]
    async fn locking(emitter: &zbus::object_server::SignalEmitter<'_>, reason: &str)
        -> zbus::Result<()>;
}
