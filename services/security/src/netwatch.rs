use crate::app_sandbox::audit_binary_path;
use crate::firewall_profiles::{FirewallProfile, FirewallProfileManager};
use serde::{Deserialize, Serialize};
use std::collections::{BTreeMap, BTreeSet};
use std::process::Command;

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum NetworkTrustLevel {
    Trusted,
    UntrustedPublicWifi,
    Offline,
    Unknown,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct NetworkPolicyStatus {
    pub active_profile: String,
    pub recommended_profile: String,
    pub network_trust: NetworkTrustLevel,
    pub active_connection_name: String,
    pub connection_type: String,
    pub auto_strict_recommended: bool,
    pub dns_filter_profile: String,
    pub apply_execution_enabled: bool,
    pub summary: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct NetworkProfileChangeResult {
    pub ok: bool,
    pub active_profile: String,
    pub syntax_valid: bool,
    pub apply_execution_enabled: bool,
    pub message: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct InterfaceTraffic {
    pub name: String,
    pub rx_bytes: u64,
    pub tx_bytes: u64,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ActiveConnection {
    pub protocol: String,
    pub state: String,
    pub local_addr: String,
    pub remote_addr: String,
    pub process_name: String,
    pub pid: Option<u32>,
    pub binary_path: Option<String>,
    pub is_local_only: bool,
    pub is_unknown: bool,
    pub risk_reason: Option<String>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct AppNetworkPolicyRule {
    pub process_name: String,
    pub action: String, // "allow" | "block"
    pub cgroup_v2_path: Option<String>,
    pub nftables_rule_preview: String,
    pub apply_execution_enabled: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct AppNetworkRuleResult {
    pub ok: bool,
    pub process_name: String,
    pub action: String,
    pub nftables_rule_preview: String,
    pub apply_execution_enabled: bool,
    pub message: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct AppNetworkSummary {
    pub process_name: String,
    pub binary_path: Option<String>,
    pub cgroup_v2_path: Option<String>,
    pub connection_count: usize,
    pub external_count: usize,
    pub unknown_count: usize,
    pub rx_bytes: u64,
    pub tx_bytes: u64,
    pub blocked: bool,
    pub pids: Vec<u32>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct NetWatchSnapshot {
    pub policy: NetworkPolicyStatus,
    pub interfaces: Vec<InterfaceTraffic>,
    pub total_rx_bytes: u64,
    pub total_tx_bytes: u64,
    pub ebpf_telemetry_active: bool,
    pub connections: Vec<ActiveConnection>,
    pub apps: Vec<AppNetworkSummary>,
    pub app_rules: Vec<AppNetworkPolicyRule>,
    pub total_connection_count: usize,
    pub unknown_connection_count: usize,
}

/// Known public/guest Wi-Fi SSID markers that trigger an automatic Strict recommendation.
const PUBLIC_WIFI_MARKERS: &[&str] = &[
    "public",
    "guest",
    "free",
    "wifi",
    "wi-fi",
    "airport",
    "hotel",
    "cafe",
    "starbucks",
    "metro",
    "ibb",
    "avm",
    "mall",
    "hotspot",
    "open",
];

/// Well-known desktop/system process names considered recognized when running from trusted paths.
const KNOWN_PROCESS_NAMES: &[&str] = &[
    "firefox",
    "chromium",
    "google-chrome",
    "brave",
    "vivaldi-bin",
    "NetworkManager",
    "systemd-resolve",
    "systemd-timesyn",
    "sshd",
    "pacman",
    "ollama",
    "zci-daemon",
    "zci-runtime",
    "zethropol-security",
    "zethropol-vault",
    "zethropol-phone",
    "zethropol-netwa",
    "plasmashell",
    "kded6",
    "discover",
    "telegram-deskto",
    "discord",
    "code",
    "curl",
    "git-remote-http",
];

pub fn classify_network_environment(
    connection_name: &str,
    connection_type: &str,
    wifi_security: Option<&str>,
) -> NetworkTrustLevel {
    let conn_type = connection_type.trim().to_ascii_lowercase();
    let name_lower = connection_name.trim().to_ascii_lowercase();

    if conn_type.is_empty() || conn_type == "none" || conn_type == "offline" {
        return NetworkTrustLevel::Offline;
    }

    if conn_type.contains("wifi") || conn_type.contains("wireless") || conn_type == "802-11-wireless"
    {
        if let Some(sec) = wifi_security {
            let s = sec.trim().to_ascii_lowercase();
            if s.is_empty() || s == "--" || s == "none" || s == "open" {
                return NetworkTrustLevel::UntrustedPublicWifi;
            }
        }
        if PUBLIC_WIFI_MARKERS.iter().any(|m| name_lower.contains(m)) {
            return NetworkTrustLevel::UntrustedPublicWifi;
        }
        return NetworkTrustLevel::Trusted;
    }

    if conn_type.contains("ethernet") || conn_type == "802-3-ethernet" || conn_type == "wireguard" {
        return NetworkTrustLevel::Trusted;
    }

    NetworkTrustLevel::Unknown
}

pub fn build_network_policy_status(
    active_profile: FirewallProfile,
    connection_name: &str,
    connection_type: &str,
    wifi_security: Option<&str>,
) -> NetworkPolicyStatus {
    let trust = classify_network_environment(connection_name, connection_type, wifi_security);
    let (recommended, auto_strict, summary) = match trust {
        NetworkTrustLevel::UntrustedPublicWifi => (
            FirewallProfile::Strict,
            true,
            format!(
                "Halka açık/güvenilmeyen Wi-Fi algılandı ({}); Strict profili önerilir.",
                if connection_name.is_empty() {
                    "bilinmeyen ağ"
                } else {
                    connection_name
                }
            ),
        ),
        NetworkTrustLevel::Offline => (
            FirewallProfile::OfflineAi,
            false,
            "Aktif dış ağ bağlantısı yok; yerel Offline-AI modu ile uyumlu.".to_string(),
        ),
        NetworkTrustLevel::Trusted => (
            FirewallProfile::Standard,
            false,
            format!(
                "Güvenilir ağ bağlantısı ({}, {}).",
                if connection_name.is_empty() {
                    "yerel"
                } else {
                    connection_name
                },
                connection_type
            ),
        ),
        NetworkTrustLevel::Unknown => (
            FirewallProfile::Strict,
            true,
            "Ağ güven düzeyi doğrulanamadı; tedbir olarak Strict profili önerilir.".to_string(),
        ),
    };

    NetworkPolicyStatus {
        active_profile: active_profile.as_str().to_string(),
        recommended_profile: recommended.as_str().to_string(),
        network_trust: trust,
        active_connection_name: connection_name.to_string(),
        connection_type: connection_type.to_string(),
        auto_strict_recommended: auto_strict,
        dns_filter_profile: "strict".to_string(),
        apply_execution_enabled: false,
        summary,
    }
}

pub fn apply_network_profile_choice(profile_name: &str) -> (Option<FirewallProfile>, NetworkProfileChangeResult) {
    let Some(profile) = FirewallProfile::parse(profile_name) else {
        return (
            None,
            NetworkProfileChangeResult {
                ok: false,
                active_profile: String::new(),
                syntax_valid: false,
                apply_execution_enabled: false,
                message: format!(
                    "Geçersiz ağ profili '{}'. Desteklenenler: standard, strict, offline_ai.",
                    profile_name
                ),
            },
        );
    };

    let mgr = FirewallProfileManager::default();
    let preview = mgr.preview(profile.as_str());
    (
        Some(profile),
        NetworkProfileChangeResult {
            ok: preview.ok && preview.syntax_valid,
            active_profile: profile.as_str().to_string(),
            syntax_valid: preview.syntax_valid,
            apply_execution_enabled: false,
            message: format!(
                "Ağ profili '{}' olarak güncellendi (canlı nftables uygulaması güvenli kilit altında).",
                profile.as_str()
            ),
        },
    )
}

pub fn parse_proc_net_dev(content: &str) -> Vec<InterfaceTraffic> {
    let mut result = Vec::new();
    for line in content.lines().skip(2) {
        let Some((iface_part, stats_part)) = line.split_once(':') else {
            continue;
        };
        let name = iface_part.trim();
        if name.is_empty() {
            continue;
        }
        let cols: Vec<&str> = stats_part.split_whitespace().collect();
        if cols.len() < 10 {
            continue;
        }
        let rx_bytes = cols[0].parse::<u64>().unwrap_or(0);
        let tx_bytes = cols[8].parse::<u64>().unwrap_or(0);
        result.push(InterfaceTraffic {
            name: name.to_string(),
            rx_bytes,
            tx_bytes,
        });
    }
    result
}

pub fn is_loopback_or_unspecified(addr: &str) -> bool {
    let trimmed = addr.trim();
    trimmed.starts_with("127.")
        || trimmed.starts_with("[::1]")
        || trimmed.starts_with("::1:")
        || trimmed.starts_with("0.0.0.0")
        || trimmed.starts_with("[::]")
        || trimmed.starts_with("*:")
        || trimmed == "*"
}

fn extract_process_info(users_field: &str) -> (String, Option<u32>) {
    // Format from `ss -tunapH`: users:(("firefox",pid=1234,fd=45))
    let mut name = String::new();
    let mut pid = None;

    if let Some(start) = users_field.find("((\"") {
        let after = &users_field[start + 3..];
        if let Some(end) = after.find('"') {
            name = after[..end].to_string();
        }
    }
    if let Some(pid_pos) = users_field.find("pid=") {
        let after = &users_field[pid_pos + 4..];
        let digits: String = after.chars().take_while(|c| c.is_ascii_digit()).collect();
        pid = digits.parse::<u32>().ok();
    }

    if name.is_empty() {
        name = "bilinmeyen-süreç".to_string();
    }
    (name, pid)
}

pub fn evaluate_connection_risk(
    process_name: &str,
    binary_path: Option<&str>,
    remote_addr: &str,
) -> (bool, Option<String>) {
    let local_only = is_loopback_or_unspecified(remote_addr);
    if local_only {
        return (false, None);
    }

    if let Some(path) = binary_path {
        let audit = audit_binary_path(path);
        if !audit.allowed || audit.sandbox_recommended {
            return (
                true,
                Some(format!(
                    "Standart dışı/riskli konumdan dış bağlantı ({}): {}",
                    path, audit.reason
                )),
            );
        }
    }

    if process_name == "bilinmeyen-süreç" {
        return (
            true,
            Some("Süreç bilgisi doğrulanamayan dış bağlantı".to_string()),
        );
    }

    let known = KNOWN_PROCESS_NAMES
        .iter()
        .any(|k| process_name.eq_ignore_ascii_case(k) || process_name.starts_with(k));
    if !known && binary_path.is_none() {
        return (
            true,
            Some(format!(
                "Tanınmayan uygulama '{}' dış hedefe bağlanıyor ({})",
                process_name, remote_addr
            )),
        );
    }

    (false, None)
}

pub fn parse_ss_output(output: &str, resolve_exe: bool) -> Vec<ActiveConnection> {
    let mut connections = Vec::new();
    for line in output.lines() {
        let trimmed = line.trim();
        if trimmed.is_empty() {
            continue;
        }
        let cols: Vec<&str> = trimmed.split_whitespace().collect();
        if cols.len() < 6 {
            continue;
        }
        let protocol = cols[0].to_ascii_uppercase();
        let state = cols[1].to_string();
        let local_addr = cols[4].to_string();
        let remote_addr = cols[5].to_string();
        let users_col = if cols.len() > 6 {
            cols[6..].join(" ")
        } else {
            String::new()
        };

        // Focus on active/established/connecting sockets (skip passive LISTEN sockets with wildcard peer).
        if state == "LISTEN" || state == "UNCONN" {
            continue;
        }

        let (process_name, pid) = extract_process_info(&users_col);
        let binary_path = if resolve_exe {
            pid.and_then(|p| std::fs::read_link(format!("/proc/{}/exe", p)).ok())
                .map(|p| p.to_string_lossy().to_string())
        } else {
            None
        };

        let is_local_only = is_loopback_or_unspecified(&remote_addr);
        let (is_unknown, risk_reason) =
            evaluate_connection_risk(&process_name, binary_path.as_deref(), &remote_addr);

        connections.push(ActiveConnection {
            protocol,
            state,
            local_addr,
            remote_addr,
            process_name,
            pid,
            binary_path,
            is_local_only,
            is_unknown,
            risk_reason,
        });
    }
    connections
}

pub fn parse_proc_cgroup_v2(content: &str) -> Option<String> {
    for line in content.lines() {
        if let Some(path) = line.strip_prefix("0::") {
            let trimmed = path.trim().trim_start_matches('/');
            if !trimmed.is_empty() {
                return Some(trimmed.to_string());
            }
        }
    }
    None
}

pub fn render_cgroup_v2_nft_rule(
    process_name: &str,
    action: &str,
    cgroup_v2_path: Option<&str>,
) -> Result<String, String> {
    let act = action.trim().to_ascii_lowercase();
    if act != "allow" && act != "block" {
        return Err(format!(
            "Geçersiz kural aksiyonu '{}'. Desteklenenler: allow, block.",
            action
        ));
    }
    if process_name.trim().is_empty()
        || !process_name
            .chars()
            .all(|c| c.is_ascii_alphanumeric() || matches!(c, '-' | '_' | '.'))
    {
        return Err("Geçersiz süreç adı (yalnızca güvenli ASCII karakterler kabul edilir).".to_string());
    }

    if let Some(cg) = cgroup_v2_path {
        let clean = cg.trim().trim_start_matches('/');
        if clean.is_empty()
            || !clean
                .chars()
                .all(|c| c.is_ascii_alphanumeric() || matches!(c, '/' | '-' | '_' | '.' | '@' | ':'))
        {
            return Err("Geçersiz cgroup v2 yolu (enjekte karakter engellendi).".to_string());
        }
        let level = clean.split('/').count();
        let verdict = if act == "block" { "drop" } else { "accept" };
        return Ok(format!(
            "table inet zethropol_netwatch {{ chain output {{ type filter hook output priority 0; policy accept; socket cgroupv2 level {} \"{}\" {} comment \"zethropol-app:{}\"; }} }}",
            level, clean, verdict, process_name
        ));
    }

    let verdict = if act == "block" { "drop" } else { "accept" };
    Ok(format!(
        "# cgroup v2 yolu mevcut değil; S3 bwrap --unshare-net veya cgroup scope bekleniyor ({} -> {})",
        process_name, verdict
    ))
}

pub fn build_app_network_rule(
    process_name: &str,
    action: &str,
    cgroup_v2_path: Option<&str>,
) -> (Option<AppNetworkPolicyRule>, AppNetworkRuleResult) {
    let act = action.trim().to_ascii_lowercase();
    match render_cgroup_v2_nft_rule(process_name, &act, cgroup_v2_path) {
        Ok(preview) => {
            let rule = AppNetworkPolicyRule {
                process_name: process_name.to_string(),
                action: act.clone(),
                cgroup_v2_path: cgroup_v2_path.map(|s| s.to_string()),
                nftables_rule_preview: preview.clone(),
                apply_execution_enabled: false,
            };
            let res = AppNetworkRuleResult {
                ok: true,
                process_name: process_name.to_string(),
                action: act.clone(),
                nftables_rule_preview: preview,
                apply_execution_enabled: false,
                message: format!(
                    "'{}' için '{}' kuralı kaydedildi (canlı nftables uygulaması güvenli kilit altında).",
                    process_name, act
                ),
            };
            (Some(rule), res)
        }
        Err(err) => (
            None,
            AppNetworkRuleResult {
                ok: false,
                process_name: process_name.to_string(),
                action: act,
                nftables_rule_preview: String::new(),
                apply_execution_enabled: false,
                message: err,
            },
        ),
    }
}

pub fn summarize_apps(
    connections: &[ActiveConnection],
    rules: &BTreeMap<String, AppNetworkPolicyRule>,
    resolve_proc_meta: bool,
) -> Vec<AppNetworkSummary> {
    let mut grouped: BTreeMap<String, (Option<String>, usize, usize, usize, BTreeSet<u32>)> =
        BTreeMap::new();

    for conn in connections {
        let entry = grouped
            .entry(conn.process_name.clone())
            .or_insert_with(|| (conn.binary_path.clone(), 0, 0, 0, BTreeSet::new()));
        if entry.0.is_none() && conn.binary_path.is_some() {
            entry.0 = conn.binary_path.clone();
        }
        entry.1 += 1;
        if !conn.is_local_only {
            entry.2 += 1;
        }
        if conn.is_unknown {
            entry.3 += 1;
        }
        if let Some(pid) = conn.pid {
            entry.4.insert(pid);
        }
    }

    grouped
        .into_iter()
        .map(
            |(process_name, (binary_path, connection_count, external_count, unknown_count, pids))| {
                let pid_vec: Vec<u32> = pids.into_iter().collect();
                let cgroup_v2_path = if resolve_proc_meta {
                    pid_vec
                        .first()
                        .and_then(|p| std::fs::read_to_string(format!("/proc/{}/cgroup", p)).ok())
                        .and_then(|raw| parse_proc_cgroup_v2(&raw))
                } else {
                    None
                };
                let blocked = rules
                    .get(&process_name)
                    .map(|r| r.action == "block")
                    .unwrap_or(false);
                AppNetworkSummary {
                    process_name,
                    binary_path,
                    cgroup_v2_path,
                    connection_count,
                    external_count,
                    unknown_count,
                    rx_bytes: 0,
                    tx_bytes: 0,
                    blocked,
                    pids: pid_vec,
                }
            },
        )
        .collect()
}

fn probe_nmcli_active_connection() -> (String, String, Option<String>) {
    let out = Command::new("/usr/bin/nmcli")
        .args(["-t", "-f", "NAME,TYPE,DEVICE", "connection", "show", "--active"])
        .output();
    if let Ok(output) = out {
        if output.status.success() {
            let stdout = String::from_utf8_lossy(&output.stdout);
            for line in stdout.lines() {
                let parts: Vec<&str> = line.split(':').collect();
                if parts.len() >= 2 && parts[1] != "loopback" && !parts[0].is_empty() {
                    return (parts[0].to_string(), parts[1].to_string(), None);
                }
            }
        }
    }
    (String::new(), "none".to_string(), None)
}

pub fn collect_live_network_policy_status(active_profile: FirewallProfile) -> NetworkPolicyStatus {
    let (conn_name, conn_type, wifi_sec) = probe_nmcli_active_connection();
    build_network_policy_status(active_profile, &conn_name, &conn_type, wifi_sec.as_deref())
}

pub fn collect_live_netwatch_snapshot(
    active_profile: FirewallProfile,
    rules: &BTreeMap<String, AppNetworkPolicyRule>,
) -> NetWatchSnapshot {
    let policy = collect_live_network_policy_status(active_profile);

    let interfaces = std::fs::read_to_string("/proc/net/dev")
        .map(|raw| parse_proc_net_dev(&raw))
        .unwrap_or_default();

    let mut total_rx_bytes = 0u64;
    let mut total_tx_bytes = 0u64;
    for iface in &interfaces {
        if iface.name != "lo" {
            total_rx_bytes = total_rx_bytes.saturating_add(iface.rx_bytes);
            total_tx_bytes = total_tx_bytes.saturating_add(iface.tx_bytes);
        }
    }

    let ss_raw = Command::new("/usr/bin/ss")
        .args(["-tunapH"])
        .output()
        .ok()
        .filter(|o| o.status.success())
        .map(|o| String::from_utf8_lossy(&o.stdout).to_string())
        .unwrap_or_default();

    let connections = parse_ss_output(&ss_raw, true);
    let apps = summarize_apps(&connections, rules, true);
    let total_connection_count = connections.len();
    let unknown_connection_count = connections.iter().filter(|c| c.is_unknown).count();

    NetWatchSnapshot {
        policy,
        interfaces,
        total_rx_bytes,
        total_tx_bytes,
        ebpf_telemetry_active: false,
        connections,
        apps,
        app_rules: rules.values().cloned().collect(),
        total_connection_count,
        unknown_connection_count,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn public_wifi_triggers_strict_recommendation() {
        let status = build_network_policy_status(
            FirewallProfile::Standard,
            "Airport-Free-WiFi",
            "802-11-wireless",
            Some("--"),
        );
        assert_eq!(status.network_trust, NetworkTrustLevel::UntrustedPublicWifi);
        assert_eq!(status.recommended_profile, "strict");
        assert!(status.auto_strict_recommended);
        assert!(!status.apply_execution_enabled);
    }

    #[test]
    fn wired_ethernet_is_trusted_and_offline_recommends_offline_ai() {
        let wired = build_network_policy_status(
            FirewallProfile::Standard,
            "Wired connection 1",
            "802-3-ethernet",
            None,
        );
        assert_eq!(wired.network_trust, NetworkTrustLevel::Trusted);
        assert_eq!(wired.recommended_profile, "standard");
        assert!(!wired.auto_strict_recommended);

        let offline = build_network_policy_status(FirewallProfile::Standard, "", "none", None);
        assert_eq!(offline.network_trust, NetworkTrustLevel::Offline);
        assert_eq!(offline.recommended_profile, "offline_ai");
    }

    #[test]
    fn parse_proc_net_dev_extracts_rx_and_tx() {
        let sample = "\
Inter-|   Receive                                                |  Transmit
 face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs drop fifo colls carrier compressed
    lo: 1000 10 0 0 0 0 0 0 1000 10 0 0 0 0 0 0
wlan0: 524288 400 0 0 0 0 0 0 131072 200 0 0 0 0 0 0
";
        let ifaces = parse_proc_net_dev(sample);
        assert_eq!(ifaces.len(), 2);
        assert_eq!(ifaces[1].name, "wlan0");
        assert_eq!(ifaces[1].rx_bytes, 524288);
        assert_eq!(ifaces[1].tx_bytes, 131072);
    }

    #[test]
    fn parse_ss_output_flags_unknown_external_and_allows_local_ai() {
        let sample = "\
tcp ESTAB 0 0 127.0.0.1:41000 127.0.0.1:29087 users:((\"ollama\",pid=901,fd=12))
tcp ESTAB 0 0 192.168.1.20:51234 93.184.216.34:443 users:((\"firefox\",pid=2200,fd=55))
tcp ESTAB 0 0 192.168.1.20:51235 198.51.100.77:4444 users:((\"mystery-dropper\",pid=3301,fd=9))
tcp LISTEN 0 128 0.0.0.0:22 0.0.0.0:* users:((\"sshd\",pid=500,fd=3))
";
        let conns = parse_ss_output(sample, false);
        assert_eq!(conns.len(), 3);
        assert!(conns[0].is_local_only);
        assert!(!conns[0].is_unknown);
        assert!(!conns[1].is_unknown);
        assert!(conns[2].is_unknown);
        assert!(conns[2].risk_reason.is_some());

        let apps = summarize_apps(&conns, &BTreeMap::new(), false);
        assert_eq!(apps.len(), 3);
    }

    #[test]
    fn cgroup_v2_parser_and_nft_rule_builder_block_injection() {
        let sample = "0::/user.slice/user-1000.slice/user@1000.service/app.slice/app-firefox-123.scope\n";
        let cg = parse_proc_cgroup_v2(sample).expect("cgroup v2 path");
        assert!(cg.ends_with("app-firefox-123.scope"));

        let (rule, res) = build_app_network_rule("firefox", "block", Some(&cg));
        assert!(res.ok);
        assert!(!res.apply_execution_enabled);
        let r = rule.expect("rule");
        assert!(r.nftables_rule_preview.contains("socket cgroupv2 level 5"));
        assert!(r.nftables_rule_preview.contains("drop"));

        // Injection attempt in cgroup path must fail closed
        let (bad_rule, bad_res) =
            build_app_network_rule("firefox", "block", Some("user.slice; flush ruleset"));
        assert!(bad_rule.is_none());
        assert!(!bad_res.ok);
    }

    #[test]
    fn untrusted_tmp_binary_is_flagged_even_if_named_firefox() {
        let (unknown, reason) = evaluate_connection_risk(
            "firefox",
            Some("/tmp/firefox"),
            "198.51.100.10:443",
        );
        assert!(unknown);
        assert!(reason.unwrap_or_default().contains("/tmp/firefox"));
    }

    #[test]
    fn apply_network_profile_choice_validates_and_keeps_lock() {
        let (prof, res) = apply_network_profile_choice("offline_ai");
        assert_eq!(prof, Some(FirewallProfile::OfflineAi));
        assert!(res.ok);
        assert!(res.syntax_valid);
        assert!(!res.apply_execution_enabled);

        let (bad_prof, bad_res) = apply_network_profile_choice("allow_all");
        assert!(bad_prof.is_none());
        assert!(!bad_res.ok);
    }
}
