use serde::{Deserialize, Serialize};

pub const REQUIRED_SUBVOLUMES: &[(&str, &str, &str)] = &[
    ("@zci_core", "/zci/cores", "ZCI Core sürümleri (izole)"),
    ("@zci_config", "/zci/config", "Yapılandırma ve profiller"),
    ("@zci_memory", "/zci/memory", "Kalıcı uzun süreli hafıza"),
    ("@zci_runtime", "/zci/runtime", "Runtime çalışma verileri"),
    ("@zci_models_meta", "/zci/models-meta", "Model manifestoları ve metadata"),
    ("@zci_logs", "/zci/logs", "Vault erişim ve bütünlük denetim kayıtları"),
    ("@zci_snapshots", "/zci/snapshots", "Core sürüm ve kurtarma snapshot'ları"),
];

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum VaultState {
    Uninitialized,
    Locked,
    Unlocking,
    Unlocked,
    Locking,
    Error,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum StorageBackendKind {
    LoopbackContainer,
    PhysicalPartition,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct SubvolumeSpec {
    pub name: String,
    pub mount_point: String,
    pub responsibility: String,
    pub present: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct VaultStatus {
    pub version: String,
    pub state: VaultState,
    pub backend: StorageBackendKind,
    pub container_path: String,
    pub size_gib: u64,
    pub execution_enabled: bool,
    pub active_clients: u32,
    pub subvolume_count: usize,
    pub last_error: Option<String>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct LayoutVerification {
    pub ok: bool,
    pub checked_subvolumes: usize,
    pub missing_subvolumes: Vec<String>,
    pub message: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct OperationResult {
    pub ok: bool,
    pub code: String,
    pub message: String,
    pub state: VaultState,
}

impl OperationResult {
    pub fn ok(message: impl Into<String>, state: VaultState) -> Self {
        Self {
            ok: true,
            code: "ok".to_string(),
            message: message.into(),
            state,
        }
    }

    pub fn err(code: impl Into<String>, message: impl Into<String>, state: VaultState) -> Self {
        Self {
            ok: false,
            code: code.into(),
            message: message.into(),
            state,
        }
    }
}
