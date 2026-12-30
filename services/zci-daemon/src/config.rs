use serde::{Deserialize, Serialize};
use std::collections::BTreeMap;
use std::fs;
use std::net::SocketAddr;
use std::path::{Path, PathBuf};

pub const DAEMON_VERSION: &str = "0.2.0-stage3";
pub const DAEMON_BUS_NAME: &str = "org.zethropol.ZciDaemon";
pub const DAEMON_OBJECT_PATH: &str = "/org/zethropol/ZciDaemon";
#[cfg_attr(not(test), allow(dead_code))]
pub const DAEMON_INTERFACE: &str = "org.zethropol.ZciDaemon.v1";

pub const POLICY_BUS_NAME: &str = "org.zethropol.Security";
pub const POLICY_OBJECT_PATH: &str = "/org/zethropol/Security/Policy";
pub const POLICY_INTERFACE: &str = "org.zethropol.Security.Policy.v1";

pub const POLKIT_ACTION_DAEMON_ADMIN: &str = "org.zethropol.zci.daemon.admin";
pub const DEFAULT_PKCHECK_BIN: &str = "/usr/bin/pkcheck";
pub const DEFAULT_CONFIG_FILE: &str = "/etc/zethropol/zci-daemon.json";

pub const DEFAULT_PASSIVE_MODEL_ID: &str = "gemma-4-E4B-it-Q4_K_M";
pub const DEFAULT_PASSIVE_MODEL_PROFILE: &str = "passive-standby-hybrid-cpu-ram-gpu";
pub const DEFAULT_ZCI_CHAT_GATEWAY: &str = "127.0.0.1:19086";
pub const DEFAULT_ZEKANS_GATEWAY: &str = "127.0.0.1:29016";

pub const SUPPORTED_AGENTS: &[&str] = &[
    "zci",
    "zci-chat",
    "zekans",
    "zekans-code",
    "zci-command",
    "zci-vision",
    "zetone",
    "zepica",
    "ancha",
];

pub fn is_supported_agent(agent_id: &str) -> bool {
    SUPPORTED_AGENTS.contains(&agent_id)
}

pub fn supported_agent_list() -> Vec<String> {
    SUPPORTED_AGENTS.iter().map(|s| (*s).to_string()).collect()
}

/// Strictly validates a loopback-only TCP `127.0.0.1:<port>` (or `[::1]:<port>`) unprivileged address.
/// Rejects wildcards (`0.0.0.0`), external IPs, hostnames, and privileged ports (< 1024).
pub fn parse_loopback_gateway_addr(raw: &str) -> Result<SocketAddr, String> {
    let trimmed = raw.trim();
    let addr: SocketAddr = trimmed
        .parse()
        .map_err(|_| format!("Invalid loopback gateway socket address: '{trimmed}'"))?;
    if !addr.ip().is_loopback() {
        return Err(format!(
            "Non-loopback model gateway address rejected: '{}'",
            addr.ip()
        ));
    }
    if addr.port() < 1024 {
        return Err(format!(
            "Privileged model gateway port (< 1024) rejected: {}",
            addr.port()
        ));
    }
    Ok(addr)
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct RuntimeOverridesFile {
    pub max_concurrent_global: Option<u32>,
    pub max_concurrent_per_agent: Option<u32>,
    pub rate_limit_max_requests: Option<u32>,
    pub rate_limit_window_secs: Option<u64>,
    pub action_timeout_ms: Option<u64>,
    pub session_idle_timeout_secs: Option<u64>,
    pub max_read_file_bytes: Option<u64>,
    pub model_gateway_addr: Option<String>,
    pub agent_gateways: Option<BTreeMap<String, String>>,
    pub agent_model_aliases: Option<BTreeMap<String, String>>,
}

#[derive(Debug, Clone)]
pub struct DaemonConfig {
    pub config_file: PathBuf,
    pub pkcheck_bin: PathBuf,
    pub policy_bus_name: String,
    pub policy_object_path: String,
    pub policy_interface: String,
    pub policy_timeout_ms: u64,
    pub max_concurrent_global: u32,
    pub max_concurrent_per_agent: u32,
    pub rate_limit_max_requests: u32,
    pub rate_limit_window_secs: u64,
    pub action_timeout_ms: u64,
    pub session_idle_timeout_secs: u64,
    pub max_read_file_bytes: u64,
    pub max_project_entries: usize,
    pub max_project_depth: usize,
    pub zci_chat_gateway: SocketAddr,
    pub zekans_gateway: SocketAddr,
    pub agent_gateways: BTreeMap<String, SocketAddr>,
    pub agent_model_aliases: BTreeMap<String, String>,
    pub model_runtime_dir_override: Option<PathBuf>,
    pub passive_model_active_vram_estimate_mb: u64,
    pub audit_log_path: Option<PathBuf>,
    pub audit_log_max_bytes: u64,
}

impl Default for DaemonConfig {
    fn default() -> Self {
        Self {
            config_file: PathBuf::from(DEFAULT_CONFIG_FILE),
            pkcheck_bin: PathBuf::from(DEFAULT_PKCHECK_BIN),
            policy_bus_name: POLICY_BUS_NAME.to_string(),
            policy_object_path: POLICY_OBJECT_PATH.to_string(),
            policy_interface: POLICY_INTERFACE.to_string(),
            policy_timeout_ms: 4_000,
            max_concurrent_global: 4,
            max_concurrent_per_agent: 2,
            rate_limit_max_requests: 30,
            rate_limit_window_secs: 60,
            action_timeout_ms: 8_000,
            session_idle_timeout_secs: 300,
            max_read_file_bytes: 262_144,
            max_project_entries: 200,
            max_project_depth: 3,
            zci_chat_gateway: DEFAULT_ZCI_CHAT_GATEWAY
                .parse()
                .expect("static loopback chat gateway"),
            zekans_gateway: DEFAULT_ZEKANS_GATEWAY
                .parse()
                .expect("static loopback zekans gateway"),
            agent_gateways: BTreeMap::new(),
            agent_model_aliases: BTreeMap::new(),
            model_runtime_dir_override: None,
            passive_model_active_vram_estimate_mb: 1_536,
            audit_log_path: Some(PathBuf::from(crate::audit_log::DEFAULT_AUDIT_LOG_PATH)),
            audit_log_max_bytes: crate::audit_log::DEFAULT_AUDIT_LOG_MAX_BYTES,
        }
    }
}

impl DaemonConfig {
    /// Enforce hard compiled-in safety ceilings regardless of reloaded config file contents.
    pub fn clamp_bounds(&mut self) {
        self.policy_timeout_ms = self.policy_timeout_ms.clamp(500, 15_000);
        self.max_concurrent_global = self.max_concurrent_global.clamp(1, 8);
        self.max_concurrent_per_agent = self
            .max_concurrent_per_agent
            .clamp(1, self.max_concurrent_global.min(4));
        self.rate_limit_max_requests = self.rate_limit_max_requests.clamp(1, 120);
        self.rate_limit_window_secs = self.rate_limit_window_secs.clamp(5, 600);
        self.action_timeout_ms = self.action_timeout_ms.clamp(500, 30_000);
        self.session_idle_timeout_secs = self.session_idle_timeout_secs.clamp(10, 3_600);
        self.max_read_file_bytes = self.max_read_file_bytes.clamp(1_024, 524_288);
        self.max_project_entries = self.max_project_entries.clamp(10, 500);
        self.max_project_depth = self.max_project_depth.clamp(1, 5);
    }

    /// Safely apply optional bounded overrides from `self.config_file`.
    /// Never disables fail-closed Policy Engine gating, untrusted wrapping, or Polkit admin checks.
    pub fn reload_from_file(&mut self) -> Result<bool, String> {
        self.reload_from_path(&self.config_file.clone())
    }

    pub fn reload_from_path(&mut self, path: &Path) -> Result<bool, String> {
        if !path.exists() {
            self.clamp_bounds();
            return Ok(false);
        }
        let meta = fs::symlink_metadata(path)
            .map_err(|e| format!("Failed to stat daemon config '{}': {e}", path.display()))?;
        if meta.file_type().is_symlink() || !meta.is_file() {
            return Err("Daemon config must be a regular non-symlink file.".to_string());
        }
        if meta.len() > 65_536 {
            return Err("Daemon config exceeds 64 KiB safety limit.".to_string());
        }
        let raw = fs::read_to_string(path)
            .map_err(|e| format!("Failed to read daemon config: {e}"))?;
        let overrides: RuntimeOverridesFile = serde_json::from_str(&raw)
            .map_err(|e| format!("Invalid daemon config JSON: {e}"))?;

        if let Some(v) = overrides.max_concurrent_global {
            self.max_concurrent_global = v;
        }
        if let Some(v) = overrides.max_concurrent_per_agent {
            self.max_concurrent_per_agent = v;
        }
        if let Some(v) = overrides.rate_limit_max_requests {
            self.rate_limit_max_requests = v;
        }
        if let Some(v) = overrides.rate_limit_window_secs {
            self.rate_limit_window_secs = v;
        }
        if let Some(v) = overrides.action_timeout_ms {
            self.action_timeout_ms = v;
        }
        if let Some(v) = overrides.session_idle_timeout_secs {
            self.session_idle_timeout_secs = v;
        }
        if let Some(v) = overrides.max_read_file_bytes {
            self.max_read_file_bytes = v;
        }
        if let Some(ref gw) = overrides.model_gateway_addr {
            let parsed = parse_loopback_gateway_addr(gw)?;
            self.zci_chat_gateway = parsed;
            self.zekans_gateway = parsed;
        }
        if let Some(ref per_agent_gw) = overrides.agent_gateways {
            let mut validated = BTreeMap::new();
            for (agent, raw_addr) in per_agent_gw {
                let norm = agent.trim().to_ascii_lowercase();
                if !is_supported_agent(&norm) {
                    return Err(format!("Unsupported agent in agent_gateways: '{norm}'"));
                }
                let parsed = parse_loopback_gateway_addr(raw_addr)?;
                validated.insert(norm, parsed);
            }
            self.agent_gateways = validated;
        }
        if let Some(ref aliases) = overrides.agent_model_aliases {
            let mut validated = BTreeMap::new();
            for (agent, alias) in aliases {
                let norm = agent.trim().to_ascii_lowercase();
                let clean_alias = alias.trim();
                if !is_supported_agent(&norm) {
                    return Err(format!("Unsupported agent in agent_model_aliases: '{norm}'"));
                }
                if clean_alias.is_empty()
                    || clean_alias.len() > 128
                    || clean_alias.chars().any(|c| c == '\0' || c.is_control())
                {
                    return Err(format!("Invalid model alias for agent '{norm}'."));
                }
                validated.insert(norm, clean_alias.to_string());
            }
            self.agent_model_aliases = validated;
        }

        self.clamp_bounds();
        Ok(true)
    }

    pub fn gateway_addr_for_agent(&self, agent_id: &str) -> SocketAddr {
        let norm = agent_id.trim().to_ascii_lowercase();
        if let Some(addr) = self.agent_gateways.get(&norm) {
            return *addr;
        }
        if norm == "zekans-code" || norm == "zekans" {
            self.zekans_gateway
        } else {
            self.zci_chat_gateway
        }
    }

    pub fn model_alias_for_agent(&self, agent_id: &str) -> String {
        let norm = agent_id.trim().to_ascii_lowercase();
        if let Some(alias) = self.agent_model_aliases.get(&norm) {
            return alias.clone();
        }
        match norm.as_str() {
            "zekans-code" | "zekans" => "zekans-gemma4-e4b".to_string(),
            "zetone" => "zetone-voice-local".to_string(),
            "zepica" => "zepica-image-local".to_string(),
            "ancha" => "ancha-orchestrator-gemma4-e4b".to_string(),
            _ => "zci-chat-gemma4-e4b".to_string(),
        }
    }
}
