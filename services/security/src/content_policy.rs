use serde::{Deserialize, Serialize};
use serde_json::json;

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum ContentCategory {
    AdultNudity,
    HackingExploit,
    GameCheat,
    MalwarePhishing,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum ContentPolicyProfile {
    Standard,
    Strict,
}

impl ContentPolicyProfile {
    pub fn parse(raw: &str) -> Option<Self> {
        match raw.trim().to_ascii_lowercase().as_str() {
            "standard" | "default" => Some(Self::Standard),
            "strict" | "full" | "zethropol" => Some(Self::Strict),
            _ => None,
        }
    }

    pub fn as_str(&self) -> &'static str {
        match self {
            Self::Standard => "standard",
            Self::Strict => "strict",
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ContentDecision {
    pub allowed: bool,
    pub profile: String,
    pub target: String,
    pub blocked_category: Option<ContentCategory>,
    pub reason: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct BrowserPoliciesPreview {
    pub ok: bool,
    pub profile: String,
    pub firefox_policies_json: String,
    pub chromium_policies_json: String,
}

const ADULT_TOKENS: &[&str] = &["porn", "xxx", "nsfw", "nude", "hentai", "adult-cam"];
const HACKING_TOKENS: &[&str] = &[
    "exploit-db",
    "exploit kit",
    "metasploit",
    "reverse shell",
    "ddos-booter",
    "credential-stealer",
    "ransomware-kit",
    "keylogger-download",
];
const CHEAT_TOKENS: &[&str] = &[
    "aimbot",
    "wallhack",
    "game-cheat",
    "esp-hack",
    "memory-injector",
];
const MALWARE_TOKENS: &[&str] = &["malware-drop", "phishing-login", "phishing", "trojan-loader"];

pub fn evaluate_content_target(target: &str, profile: ContentPolicyProfile) -> ContentDecision {
    let lower = target.trim().to_ascii_lowercase();
    if lower.is_empty() {
        return ContentDecision {
            allowed: false,
            profile: profile.as_str().to_string(),
            target: String::new(),
            blocked_category: None,
            reason: "Boş hedef reddedildi (fail-closed)".to_string(),
        };
    }

    if MALWARE_TOKENS.iter().any(|t| lower.contains(t)) {
        return ContentDecision {
            allowed: false,
            profile: profile.as_str().to_string(),
            target: target.to_string(),
            blocked_category: Some(ContentCategory::MalwarePhishing),
            reason: "Zararlı yazılım / oltalama politikası gereği engellendi".to_string(),
        };
    }

    if profile == ContentPolicyProfile::Strict {
        if ADULT_TOKENS.iter().any(|t| lower.contains(t)) {
            return ContentDecision {
                allowed: false,
                profile: profile.as_str().to_string(),
                target: target.to_string(),
                blocked_category: Some(ContentCategory::AdultNudity),
                reason: "Yetişkin / çıplaklık içerik politikası gereği engellendi".to_string(),
            };
        }
        if HACKING_TOKENS.iter().any(|t| lower.contains(t)) {
            return ContentDecision {
                allowed: false,
                profile: profile.as_str().to_string(),
                target: target.to_string(),
                blocked_category: Some(ContentCategory::HackingExploit),
                reason: "Hackleme / exploit içerik politikası gereği engellendi".to_string(),
            };
        }
        if CHEAT_TOKENS.iter().any(|t| lower.contains(t)) {
            return ContentDecision {
                allowed: false,
                profile: profile.as_str().to_string(),
                target: target.to_string(),
                blocked_category: Some(ContentCategory::GameCheat),
                reason: "Oyun hilesi içerik politikası gereği engellendi".to_string(),
            };
        }
    }

    ContentDecision {
        allowed: true,
        profile: profile.as_str().to_string(),
        target: target.to_string(),
        blocked_category: None,
        reason: "İçerik politikası kontrollerinden geçti".to_string(),
    }
}

pub fn render_browser_policies(profile: ContentPolicyProfile) -> BrowserPoliciesPreview {
    let mut url_blocklist = vec![
        "*://*malware-drop*/*",
        "*://*phishing-login*/*",
        "*://*trojan-loader*/*",
    ];
    if profile == ContentPolicyProfile::Strict {
        url_blocklist.extend([
            "*://*porn*/*",
            "*://*xxx*/*",
            "*://*aimbot*/*",
            "*://*wallhack*/*",
            "*://*ddos-booter*/*",
        ]);
    }

    let firefox = json!({
        "policies": {
            "DisableTelemetry": true,
            "DNSOverHTTPS": {
                "Enabled": true,
                "Locked": profile == ContentPolicyProfile::Strict
            },
            "WebsiteFilter": {
                "Block": url_blocklist
            }
        }
    });

    let chromium = json!({
        "ForceGoogleSafeSearch": profile == ContentPolicyProfile::Strict,
        "SafeBrowsingProtectionLevel": 2,
        "DnsOverHttpsMode": "automatic",
        "URLBlocklist": url_blocklist
    });

    BrowserPoliciesPreview {
        ok: true,
        profile: profile.as_str().to_string(),
        firefox_policies_json: serde_json::to_string_pretty(&firefox).unwrap_or_default(),
        chromium_policies_json: serde_json::to_string_pretty(&chromium).unwrap_or_default(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_s4_strict_content_policy_blocks_all_prohibited_categories() {
        let adult = evaluate_content_target("https://example-porn-site.test", ContentPolicyProfile::Strict);
        assert!(!adult.allowed);
        assert_eq!(adult.blocked_category, Some(ContentCategory::AdultNudity));

        let hack = evaluate_content_target("https://ddos-booter.test/panel", ContentPolicyProfile::Strict);
        assert!(!hack.allowed);
        assert_eq!(hack.blocked_category, Some(ContentCategory::HackingExploit));

        let cheat = evaluate_content_target("https://free-aimbot.test/dl", ContentPolicyProfile::Strict);
        assert!(!cheat.allowed);
        assert_eq!(cheat.blocked_category, Some(ContentCategory::GameCheat));

        let safe = evaluate_content_target("https://archlinux.org/packages", ContentPolicyProfile::Strict);
        assert!(safe.allowed);
        assert_eq!(safe.blocked_category, None);
    }

    #[test]
    fn test_s4_browser_policy_generators_emit_valid_json() {
        let preview = render_browser_policies(ContentPolicyProfile::Strict);
        assert!(preview.ok);
        let ff: serde_json::Value = serde_json::from_str(&preview.firefox_policies_json).unwrap();
        let ch: serde_json::Value = serde_json::from_str(&preview.chromium_policies_json).unwrap();
        assert_eq!(ff["policies"]["DNSOverHTTPS"]["Locked"], true);
        assert_eq!(ch["ForceGoogleSafeSearch"], true);
        assert!(ch["URLBlocklist"].as_array().unwrap().len() >= 8);
    }
}
