use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum FirewallProfile {
    Standard,
    Strict,
    OfflineAi,
}

impl FirewallProfile {
    pub fn parse(raw: &str) -> Option<Self> {
        match raw.trim().to_ascii_lowercase().as_str() {
            "standard" | "default" => Some(Self::Standard),
            "strict" | "public" => Some(Self::Strict),
            "offline_ai" | "offline-ai" | "offlineai" => Some(Self::OfflineAi),
            _ => None,
        }
    }

    pub fn as_str(&self) -> &'static str {
        match self {
            Self::Standard => "standard",
            Self::Strict => "strict",
            Self::OfflineAi => "offline_ai",
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct FirewallProfileSummary {
    pub id: String,
    pub label: String,
    pub description: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct FirewallPreviewResult {
    pub ok: bool,
    pub profile: String,
    pub syntax_valid: bool,
    pub apply_execution_enabled: bool,
    pub ruleset: String,
    pub message: String,
}

pub fn list_firewall_profiles() -> Vec<FirewallProfileSummary> {
    vec![
        FirewallProfileSummary {
            id: "standard".to_string(),
            label: "Standard (Ev / Ofis)".to_string(),
            description: "Gelen tüm istenmeyen trafiği engeller; loopback ve mevcut bağlantılara izin verir."
                .to_string(),
        },
        FirewallProfileSummary {
            id: "strict".to_string(),
            label: "Strict (Halka Açık Ağ)".to_string(),
            description: "ICMP ping dahil tüm gelen trafiği reddeder; yalnızca established/related bağlantılar açıktır."
                .to_string(),
        },
        FirewallProfileSummary {
            id: "offline_ai".to_string(),
            label: "Offline-AI (Yerel İzole)".to_string(),
            description: "Gelen trafiği kapatır; yalnızca loopback (127.0.0.1) yerel AI/D-Bus iletişimine izin verir."
                .to_string(),
        },
    ]
}

pub fn render_nftables_ruleset(profile: FirewallProfile) -> String {
    match profile {
        FirewallProfile::Standard => [
            "table inet zethropol_security {",
            "    chain input {",
            "        type filter hook input priority 0; policy drop;",
            "        iifname \"lo\" accept",
            "        ct state established,related accept",
            "        ct state invalid drop",
            "        ip protocol icmp icmp type echo-request limit rate 4/second accept",
            "    }",
            "    chain forward {",
            "        type filter hook forward priority 0; policy drop;",
            "    }",
            "    chain output {",
            "        type filter hook output priority 0; policy accept;",
            "    }",
            "}",
        ]
        .join("\n"),
        FirewallProfile::Strict => [
            "table inet zethropol_security {",
            "    chain input {",
            "        type filter hook input priority 0; policy drop;",
            "        iifname \"lo\" accept",
            "        ct state established,related accept",
            "        ct state invalid drop",
            "    }",
            "    chain forward {",
            "        type filter hook forward priority 0; policy drop;",
            "    }",
            "    chain output {",
            "        type filter hook output priority 0; policy accept;",
            "    }",
            "}",
        ]
        .join("\n"),
        FirewallProfile::OfflineAi => [
            "table inet zethropol_security {",
            "    chain input {",
            "        type filter hook input priority 0; policy drop;",
            "        iifname \"lo\" accept",
            "        ct state invalid drop",
            "    }",
            "    chain forward {",
            "        type filter hook forward priority 0; policy drop;",
            "    }",
            "    chain output {",
            "        type filter hook output priority 0; policy drop;",
            "        oifname \"lo\" accept",
            "    }",
            "}",
        ]
        .join("\n"),
    }
}

/// Deterministic static validation before any nftables dry-run/apply.
pub fn validate_ruleset_syntax(ruleset: &str) -> Result<(), String> {
    if ruleset.trim().is_empty() {
        return Err("Boş kural seti reddedildi".to_string());
    }
    if !ruleset.contains("table inet zethropol_security") {
        return Err("Beklenen zethropol_security tablosu eksik".to_string());
    }
    if !ruleset.contains("hook input priority 0; policy drop;") {
        return Err("Input zincirinde varsayılan policy drop zorunludur".to_string());
    }
    if ruleset.contains('$') || ruleset.contains('`') || ruleset.contains("&&") {
        return Err("Kural setinde yasaklı kabuk karakteri tespit edildi".to_string());
    }

    let mut depth: i32 = 0;
    for ch in ruleset.chars() {
        if ch == '{' {
            depth += 1;
        } else if ch == '}' {
            depth -= 1;
            if depth < 0 {
                return Err("Dengesiz süslü parantez".to_string());
            }
        }
    }
    if depth != 0 {
        return Err("Kapanmamış blok tespit edildi".to_string());
    }
    Ok(())
}

#[derive(Debug)]
pub struct FirewallProfileManager {
    active_profile: FirewallProfile,
    previous_profile: Option<FirewallProfile>,
    /// Safety lock: keeps live host `nft` mutation disabled by default.
    pub apply_execution_enabled: bool,
}

impl Default for FirewallProfileManager {
    fn default() -> Self {
        Self {
            active_profile: FirewallProfile::Standard,
            previous_profile: None,
            apply_execution_enabled: false,
        }
    }
}

impl FirewallProfileManager {
    #[cfg_attr(not(test), allow(dead_code))]
    pub fn active_profile(&self) -> FirewallProfile {
        self.active_profile
    }

    pub fn preview(&self, profile_name: &str) -> FirewallPreviewResult {
        let Some(profile) = FirewallProfile::parse(profile_name) else {
            return FirewallPreviewResult {
                ok: false,
                profile: profile_name.to_string(),
                syntax_valid: false,
                apply_execution_enabled: self.apply_execution_enabled,
                ruleset: String::new(),
                message: format!("Bilinmeyen firewall profili: {profile_name}"),
            };
        };

        let ruleset = render_nftables_ruleset(profile);
        match validate_ruleset_syntax(&ruleset) {
            Ok(()) => FirewallPreviewResult {
                ok: true,
                profile: profile.as_str().to_string(),
                syntax_valid: true,
                apply_execution_enabled: self.apply_execution_enabled,
                ruleset,
                message: format!("{} profili doğrulandı (önizleme hazır)", profile.as_str()),
            },
            Err(e) => FirewallPreviewResult {
                ok: false,
                profile: profile.as_str().to_string(),
                syntax_valid: false,
                apply_execution_enabled: self.apply_execution_enabled,
                ruleset,
                message: e,
            },
        }
    }

    #[cfg_attr(not(test), allow(dead_code))]
    pub fn stage_profile(&mut self, profile: FirewallProfile) -> Result<String, String> {
        let ruleset = render_nftables_ruleset(profile);
        validate_ruleset_syntax(&ruleset)?;
        self.previous_profile = Some(self.active_profile);
        self.active_profile = profile;
        Ok(ruleset)
    }

    #[cfg_attr(not(test), allow(dead_code))]
    pub fn rollback_profile(&mut self) -> Result<FirewallProfile, String> {
        let prev = self
            .previous_profile
            .take()
            .ok_or_else(|| "Geri dönülecek önceki firewall profili yok".to_string())?;
        self.active_profile = prev;
        Ok(prev)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_s2_all_profiles_render_valid_drop_rulesets() {
        for p in [
            FirewallProfile::Standard,
            FirewallProfile::Strict,
            FirewallProfile::OfflineAi,
        ] {
            let rs = render_nftables_ruleset(p);
            assert!(validate_ruleset_syntax(&rs).is_ok());
            assert!(rs.contains("policy drop;"));
        }
        assert!(render_nftables_ruleset(FirewallProfile::OfflineAi)
            .contains("hook output priority 0; policy drop;"));
    }

    #[test]
    fn test_s2_validator_rejects_injection_and_missing_drop() {
        assert!(validate_ruleset_syntax("").is_err());
        assert!(validate_ruleset_syntax("table inet zethropol_security { $(rm -rf /) }").is_err());
        assert!(validate_ruleset_syntax("table inet zethropol_security { chain input { policy accept; } }").is_err());
    }

    #[test]
    fn test_s2_manager_safety_lock_and_deadman_rollback() {
        let mut mgr = FirewallProfileManager::default();
        assert!(!mgr.apply_execution_enabled);
        assert_eq!(mgr.active_profile(), FirewallProfile::Standard);

        assert!(mgr.stage_profile(FirewallProfile::OfflineAi).is_ok());
        assert_eq!(mgr.active_profile(), FirewallProfile::OfflineAi);

        let rolled = mgr.rollback_profile().unwrap();
        assert_eq!(rolled, FirewallProfile::Standard);
        assert_eq!(mgr.active_profile(), FirewallProfile::Standard);
    }
}
