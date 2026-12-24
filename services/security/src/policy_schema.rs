use crate::policy_engine::ActionClass;
use serde::{Deserialize, Serialize};

pub const SECURITY_POLICY_SCHEMA_VERSION: &str = "1.0.0";

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum NetworkPolicyMode {
    DenyAll,
    LocalOnly,
    Filtered,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct VaultSubvolumePermission {
    pub subvolume: String,
    pub read: bool,
    pub write: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct AiAgentProfile {
    pub agent_id: String,
    pub max_action_class: ActionClass,
    pub network_mode: NetworkPolicyMode,
    pub vault_permissions: Vec<VaultSubvolumePermission>,
    pub allow_self_modification: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct VaultAuditContract {
    pub vault_service_bus: String,
    pub audit_log_path: String,
    pub tracked_events: Vec<String>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct SecurityPolicyV1 {
    pub schema_version: String,
    pub fail_closed: bool,
    pub agent_profiles: Vec<AiAgentProfile>,
    pub vault_audit_contract: VaultAuditContract,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct VaultAccessDecision {
    pub allowed: bool,
    pub agent_id: String,
    pub subvolume: String,
    pub write_requested: bool,
    pub reason: String,
}

impl SecurityPolicyV1 {
    pub fn default_v1() -> Self {
        Self {
            schema_version: SECURITY_POLICY_SCHEMA_VERSION.to_string(),
            fail_closed: true,
            agent_profiles: vec![
                AiAgentProfile {
                    agent_id: "zci".to_string(),
                    max_action_class: ActionClass::UserSpaceSafe,
                    network_mode: NetworkPolicyMode::LocalOnly,
                    vault_permissions: vec![
                        VaultSubvolumePermission {
                            subvolume: "@zci_core".to_string(),
                            read: true,
                            write: false,
                        },
                        VaultSubvolumePermission {
                            subvolume: "@zci_config".to_string(),
                            read: true,
                            write: true,
                        },
                        VaultSubvolumePermission {
                            subvolume: "@zci_memory".to_string(),
                            read: true,
                            write: true,
                        },
                        VaultSubvolumePermission {
                            subvolume: "@zci_runtime".to_string(),
                            read: true,
                            write: true,
                        },
                    ],
                    allow_self_modification: false,
                },
                AiAgentProfile {
                    agent_id: "zekans".to_string(),
                    max_action_class: ActionClass::UserSpaceSafe,
                    network_mode: NetworkPolicyMode::LocalOnly,
                    vault_permissions: vec![
                        VaultSubvolumePermission {
                            subvolume: "@zci_config".to_string(),
                            read: true,
                            write: false,
                        },
                        VaultSubvolumePermission {
                            subvolume: "@zci_logs".to_string(),
                            read: true,
                            write: true,
                        },
                        VaultSubvolumePermission {
                            subvolume: "@zci_runtime".to_string(),
                            read: true,
                            write: true,
                        },
                    ],
                    allow_self_modification: false,
                },
                AiAgentProfile {
                    agent_id: "zepica".to_string(),
                    max_action_class: ActionClass::UserSpaceSafe,
                    network_mode: NetworkPolicyMode::DenyAll,
                    vault_permissions: vec![
                        VaultSubvolumePermission {
                            subvolume: "@zci_models_meta".to_string(),
                            read: true,
                            write: false,
                        },
                        VaultSubvolumePermission {
                            subvolume: "@zci_runtime".to_string(),
                            read: true,
                            write: true,
                        },
                    ],
                    allow_self_modification: false,
                },
                AiAgentProfile {
                    agent_id: "zetone".to_string(),
                    max_action_class: ActionClass::UserSpaceSafe,
                    network_mode: NetworkPolicyMode::DenyAll,
                    vault_permissions: vec![
                        VaultSubvolumePermission {
                            subvolume: "@zci_models_meta".to_string(),
                            read: true,
                            write: false,
                        },
                        VaultSubvolumePermission {
                            subvolume: "@zci_runtime".to_string(),
                            read: true,
                            write: true,
                        },
                    ],
                    allow_self_modification: false,
                },
                AiAgentProfile {
                    agent_id: "ancha".to_string(),
                    max_action_class: ActionClass::UserSpaceSafe,
                    network_mode: NetworkPolicyMode::LocalOnly,
                    vault_permissions: vec![
                        VaultSubvolumePermission {
                            subvolume: "@zci_config".to_string(),
                            read: true,
                            write: false,
                        },
                        VaultSubvolumePermission {
                            subvolume: "@zci_models_meta".to_string(),
                            read: true,
                            write: false,
                        },
                        VaultSubvolumePermission {
                            subvolume: "@zci_logs".to_string(),
                            read: true,
                            write: true,
                        },
                    ],
                    allow_self_modification: false,
                },
            ],
            vault_audit_contract: VaultAuditContract {
                vault_service_bus: "org.zethropol.Vault".to_string(),
                audit_log_path: "/var/log/zethropol-security/zci-audit.jsonl".to_string(),
                tracked_events: vec![
                    "vault_unlock".to_string(),
                    "vault_lock".to_string(),
                    "vault_integrity_fail".to_string(),
                    "vault_core_rollback".to_string(),
                    "vault_recovery".to_string(),
                ],
            },
        }
    }

    #[cfg_attr(not(test), allow(dead_code))]
    pub fn validate(&self) -> Result<(), String> {
        if self.schema_version != SECURITY_POLICY_SCHEMA_VERSION {
            return Err(format!(
                "Desteklenmeyen politika şema sürümü: {}",
                self.schema_version
            ));
        }
        if !self.fail_closed {
            return Err("Güvenlik politikası fail_closed=true olmak zorundadır".to_string());
        }
        if self.agent_profiles.is_empty() {
            return Err("En az bir AI ajan profili tanımlanmalıdır".to_string());
        }
        for p in &self.agent_profiles {
            if p.agent_id.trim().is_empty() {
                return Err("Boş agent_id yasaktır".to_string());
            }
            if p.allow_self_modification {
                return Err(format!(
                    "Güvenlik ihlali: {} için allow_self_modification=true yasaktır",
                    p.agent_id
                ));
            }
        }
        Ok(())
    }

    pub fn evaluate_vault_access(
        &self,
        agent_id: &str,
        subvolume: &str,
        write: bool,
    ) -> VaultAccessDecision {
        let normalized = agent_id.trim().to_ascii_lowercase();
        let canonical = match normalized.as_str() {
            "zci" | "zci-daemon" | "zci-runtime" => "zci",
            "zekans" | "zekans-code" => "zekans",
            other => other,
        };

        let Some(profile) = self.agent_profiles.iter().find(|p| p.agent_id == canonical) else {
            return VaultAccessDecision {
                allowed: false,
                agent_id: agent_id.to_string(),
                subvolume: subvolume.to_string(),
                write_requested: write,
                reason: format!("Tanınmayan AI profili (fail-closed): {agent_id}"),
            };
        };

        let Some(perm) = profile
            .vault_permissions
            .iter()
            .find(|vp| vp.subvolume == subvolume)
        else {
            return VaultAccessDecision {
                allowed: false,
                agent_id: canonical.to_string(),
                subvolume: subvolume.to_string(),
                write_requested: write,
                reason: format!("{canonical} profilinin {subvolume} alt hacmine erişim izni yok"),
            };
        };

        let allowed = if write { perm.write } else { perm.read };
        VaultAccessDecision {
            allowed,
            agent_id: canonical.to_string(),
            subvolume: subvolume.to_string(),
            write_requested: write,
            reason: if allowed {
                format!("{canonical} için {subvolume} erişimi onaylandı")
            } else {
                format!("{canonical} için {subvolume} yazma izni yok (yalnızca okuma)")
            },
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_s1_default_policy_schema_validates_and_enforces_boundaries() {
        let policy = SecurityPolicyV1::default_v1();
        assert!(policy.validate().is_ok());
        assert_eq!(policy.agent_profiles.len(), 5);

        assert!(policy.evaluate_vault_access("zci", "@zci_memory", true).allowed);
        assert!(!policy.evaluate_vault_access("zekans", "@zci_memory", false).allowed);
        assert!(policy.evaluate_vault_access("zepica", "@zci_models_meta", false).allowed);
        assert!(!policy.evaluate_vault_access("zepica", "@zci_models_meta", true).allowed);
        assert!(!policy.evaluate_vault_access("ancha", "@zci_core", false).allowed);
        assert!(!policy.evaluate_vault_access("unknown-bot", "@zci_runtime", false).allowed);
    }

    #[test]
    fn test_s1_policy_validation_fails_closed() {
        let mut bad_ver = SecurityPolicyV1::default_v1();
        bad_ver.schema_version = "9.9.9".to_string();
        assert!(bad_ver.validate().is_err());

        let mut bad_self_mod = SecurityPolicyV1::default_v1();
        bad_self_mod.agent_profiles[0].allow_self_modification = true;
        assert!(bad_self_mod.validate().is_err());
    }
}
