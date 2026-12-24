use serde::{Deserialize, Serialize};
use std::collections::BTreeMap;

pub const DEFAULT_ZCI_RUNTIME_ENDPOINT: &str = "http://127.0.0.1:29087";

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum AiComponent {
    Zci,
    Zekans,
    Zepica,
    Zetone,
    Ancha,
}

impl AiComponent {
    pub fn parse(raw: &str) -> Option<Self> {
        match raw.trim().to_ascii_lowercase().as_str() {
            "zci" | "zci-daemon" | "zci-runtime" => Some(Self::Zci),
            "zekans" | "zekans-code" => Some(Self::Zekans),
            "zepica" => Some(Self::Zepica),
            "zetone" => Some(Self::Zetone),
            "ancha" => Some(Self::Ancha),
            _ => None,
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum AccessMode {
    ReadOnly,
    ReadWrite,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct RuntimeLease {
    pub lease_id: String,
    pub component: AiComponent,
    pub subvolume: String,
    pub mode: AccessMode,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct LeaseResult {
    pub ok: bool,
    pub code: String,
    pub message: String,
    pub lease: Option<RuntimeLease>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct RuntimeContract {
    pub runtime_endpoint: String,
    pub active_lease_count: usize,
    pub enforced_components: Vec<String>,
}

/// Deterministic least-privilege subvolume access matrix for Zethropol AI product family.
/// No AI component receives unrestricted root access to the Vault.
pub fn is_access_allowed(component: AiComponent, subvolume: &str, mode: AccessMode) -> bool {
    match (component, subvolume, mode) {
        // ZCI: core (RO), config/memory/runtime (RW)
        (AiComponent::Zci, "@zci_core", AccessMode::ReadOnly) => true,
        (AiComponent::Zci, "@zci_config" | "@zci_memory" | "@zci_runtime", _) => true,

        // ZEKANS: config (RO), logs/runtime (RW) — no memory/core access
        (AiComponent::Zekans, "@zci_config", AccessMode::ReadOnly) => true,
        (AiComponent::Zekans, "@zci_logs" | "@zci_runtime", _) => true,

        // ZEPICA & ZETONE: models_meta (RO), runtime (RW) — no memory/core access
        (AiComponent::Zepica | AiComponent::Zetone, "@zci_models_meta", AccessMode::ReadOnly) => {
            true
        }
        (AiComponent::Zepica | AiComponent::Zetone, "@zci_runtime", _) => true,

        // ANCHA: orchestrator gets config/models_meta (RO) and logs (RW) — cannot read/write raw memory or core
        (AiComponent::Ancha, "@zci_config" | "@zci_models_meta", AccessMode::ReadOnly) => true,
        (AiComponent::Ancha, "@zci_logs", _) => true,

        _ => false,
    }
}

#[derive(Debug, Default)]
pub struct RuntimeAccessManager {
    leases: BTreeMap<String, RuntimeLease>,
    seq: u64,
}

impl RuntimeAccessManager {
    pub fn active_count(&self) -> usize {
        self.leases.len()
    }

    pub fn list_leases(&self) -> Vec<RuntimeLease> {
        self.leases.values().cloned().collect()
    }

    pub fn contract(&self) -> RuntimeContract {
        RuntimeContract {
            runtime_endpoint: DEFAULT_ZCI_RUNTIME_ENDPOINT.to_string(),
            active_lease_count: self.leases.len(),
            enforced_components: vec![
                "zci".to_string(),
                "zekans".to_string(),
                "zepica".to_string(),
                "zetone".to_string(),
                "ancha".to_string(),
            ],
        }
    }

    pub fn acquire_lease(
        &mut self,
        component_name: &str,
        subvolume: &str,
        write: bool,
        vault_unlocked: bool,
    ) -> LeaseResult {
        if !vault_unlocked {
            return LeaseResult {
                ok: false,
                code: "vault-locked".to_string(),
                message: "Vault kilitliyken AI çalışma zamanı erişimi verilemez".to_string(),
                lease: None,
            };
        }

        let Some(component) = AiComponent::parse(component_name) else {
            return LeaseResult {
                ok: false,
                code: "unknown-component".to_string(),
                message: format!("Tanınmayan AI bileşeni: {component_name}"),
                lease: None,
            };
        };

        let mode = if write {
            AccessMode::ReadWrite
        } else {
            AccessMode::ReadOnly
        };

        if !is_access_allowed(component, subvolume, mode) {
            return LeaseResult {
                ok: false,
                code: "access-denied".to_string(),
                message: format!(
                    "Erişim reddedildi: {component_name} bileşeninin {subvolume} alt hacmine ({mode:?}) izni yok"
                ),
                lease: None,
            };
        }

        self.seq += 1;
        let lease_id = format!("lease-{:04}", self.seq);
        let lease = RuntimeLease {
            lease_id: lease_id.clone(),
            component,
            subvolume: subvolume.to_string(),
            mode,
        };
        self.leases.insert(lease_id, lease.clone());

        LeaseResult {
            ok: true,
            code: "ok".to_string(),
            message: format!("{component_name} için {subvolume} erişim tutamağı verildi"),
            lease: Some(lease),
        }
    }

    pub fn release_lease(&mut self, lease_id: &str) -> bool {
        self.leases.remove(lease_id).is_some()
    }
}
