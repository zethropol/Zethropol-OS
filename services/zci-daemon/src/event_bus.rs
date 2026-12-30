//! Stage 07–08: Event-Driven Embedded Background AI Router with Mandatory Security S5 `EvaluateAiGate`.
//!
//! Architectural invariant:
//! Whether triggered from UI or a background OS event (e.g., system fault -> ZETONE voice alert,
//! scheduled task -> ZEKANS automation), EVERY AI invocation MUST pass `EvaluateAiGate`
//! (and fail closed if the security service is unreachable).

use serde::{Deserialize, Serialize};
use std::collections::hash_map::DefaultHasher;
use std::collections::{HashMap, VecDeque};
use std::hash::{Hash, Hasher};

pub const BG_DEDUP_WINDOW_SECS: u64 = 30;
pub const BG_RATE_LIMIT_PER_MIN: usize = 60;
const BG_MAX_FINGERPRINTS: usize = 256;

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum QueueAdmission {
    Accepted,
    Duplicate { window_secs: u64 },
    Backpressure { limit_per_min: usize },
}

/// Bounded deduplication & backpressure guard for background OS events.
#[derive(Debug, Default)]
pub struct BackgroundEventQueueGuard {
    recent_fingerprints: HashMap<u64, u64>,
    minute_timestamps: VecDeque<u64>,
}

impl BackgroundEventQueueGuard {
    fn fingerprint(kind: &str, source_service: &str, payload: &str) -> u64 {
        let mut h = DefaultHasher::new();
        kind.trim().to_ascii_lowercase().hash(&mut h);
        source_service.trim().to_ascii_lowercase().hash(&mut h);
        payload.trim().hash(&mut h);
        h.finish()
    }

    pub fn check_and_record(
        &mut self,
        kind: &str,
        source_service: &str,
        payload: &str,
        now_unix: u64,
    ) -> QueueAdmission {
        // 1. Prune expired dedup fingerprints & rate-limit window
        self.recent_fingerprints
            .retain(|_, ts| now_unix.saturating_sub(*ts) < BG_DEDUP_WINDOW_SECS);
        while let Some(&front) = self.minute_timestamps.front() {
            if now_unix.saturating_sub(front) >= 60 {
                self.minute_timestamps.pop_front();
            } else {
                break;
            }
        }

        // 2. Backpressure cap
        if self.minute_timestamps.len() >= BG_RATE_LIMIT_PER_MIN {
            return QueueAdmission::Backpressure {
                limit_per_min: BG_RATE_LIMIT_PER_MIN,
            };
        }

        // 3. Deduplication check
        let fp = Self::fingerprint(kind, source_service, payload);
        if self.recent_fingerprints.contains_key(&fp) {
            return QueueAdmission::Duplicate {
                window_secs: BG_DEDUP_WINDOW_SECS,
            };
        }

        // Bound map size defensively
        if self.recent_fingerprints.len() >= BG_MAX_FINGERPRINTS {
            self.recent_fingerprints.clear();
        }
        self.recent_fingerprints.insert(fp, now_unix);
        self.minute_timestamps.push_back(now_unix);
        QueueAdmission::Accepted
    }

    pub fn unrecord_fingerprint(&mut self, kind: &str, source_service: &str, payload: &str) {
        let fp = Self::fingerprint(kind, source_service, payload);
        self.recent_fingerprints.remove(&fp);
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum BackgroundEventKind {
    SystemFaultAlert,
    ScheduledAutomation,
    VisualAssetJob,
    OrchestrationWorkflow,
    CoreAssistantEvent,
}

impl BackgroundEventKind {
    pub fn from_str_kind(raw: &str) -> Option<Self> {
        match raw.trim().to_ascii_lowercase().as_str() {
            "system_fault_alert" => Some(Self::SystemFaultAlert),
            "scheduled_automation" => Some(Self::ScheduledAutomation),
            "visual_asset_job" => Some(Self::VisualAssetJob),
            "orchestration_workflow" => Some(Self::OrchestrationWorkflow),
            "core_assistant_event" => Some(Self::CoreAssistantEvent),
            _ => None,
        }
    }

    pub fn target_agent(&self) -> &'static str {
        match self {
            Self::SystemFaultAlert => "zetone",
            Self::ScheduledAutomation => "zekans",
            Self::VisualAssetJob => "zepica",
            Self::OrchestrationWorkflow => "ancha",
            Self::CoreAssistantEvent => "zci",
        }
    }

    pub fn default_subvolume(&self) -> &'static str {
        match self {
            Self::SystemFaultAlert | Self::VisualAssetJob | Self::ScheduledAutomation => {
                "@zci_runtime"
            }
            Self::OrchestrationWorkflow => "@zci_logs",
            Self::CoreAssistantEvent => "@zci_memory",
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct BackgroundEventRequest {
    pub event_id: String,
    pub kind: BackgroundEventKind,
    pub source_service: String,
    pub payload: String,
    pub target_subvolume: Option<String>,
    pub write_requested: bool,
    pub network_requested: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct AiGateDecision {
    pub allowed: bool,
    #[serde(default)]
    pub blocked_layer: Option<String>,
    #[serde(default)]
    pub rule_id: String,
    #[serde(default)]
    pub reason: String,
    #[serde(default)]
    pub agent_id: String,
    #[serde(default)]
    pub untrusted_flags: Vec<String>,
}

impl AiGateDecision {
    pub fn fail_closed(agent_id: &str, reason: impl Into<String>) -> Self {
        Self {
            allowed: false,
            blocked_layer: Some("gate_unavailable".to_string()),
            rule_id: "AI_GATE_UNAVAILABLE".to_string(),
            reason: reason.into(),
            agent_id: agent_id.to_string(),
            untrusted_flags: Vec::new(),
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct BackgroundDispatchResult {
    pub event_id: String,
    pub target_agent: String,
    pub target_subvolume: String,
    pub dispatched: bool,
    pub gate_verified: bool,
    pub blocked_by_gate: bool,
    pub blocked_layer: Option<String>,
    pub rule_id: String,
    pub action_summary: String,
    pub reason: String,
}

/// Evaluates a background event against a provided `EvaluateAiGate` closure.
/// Never bypasses the gate and always fails closed on empty source/payload or gate denial.
pub fn dispatch_with_mandatory_gate<F>(
    req: &BackgroundEventRequest,
    evaluate_gate: F,
) -> BackgroundDispatchResult
where
    F: FnOnce(&str, &str, &str, bool, bool) -> AiGateDecision,
{
    let agent = req.kind.target_agent();
    let subvol = req
        .target_subvolume
        .as_deref()
        .filter(|s| !s.trim().is_empty())
        .unwrap_or_else(|| req.kind.default_subvolume());

    if req.source_service.trim().is_empty() || req.payload.trim().is_empty() {
        return BackgroundDispatchResult {
            event_id: req.event_id.clone(),
            target_agent: agent.to_string(),
            target_subvolume: subvol.to_string(),
            dispatched: false,
            gate_verified: false,
            blocked_by_gate: true,
            blocked_layer: Some("input_validation".to_string()),
            rule_id: "AI_GATE_INVALID_INPUT".to_string(),
            action_summary: String::new(),
            reason: "Boş kaynak servis veya olay yükü reddedildi (fail-closed).".to_string(),
        };
    }

    let gate = evaluate_gate(
        agent,
        &req.payload,
        subvol,
        req.write_requested,
        req.network_requested,
    );

    if !gate.allowed {
        let effective_layer = gate.blocked_layer.or_else(|| {
            if gate.rule_id.is_empty() {
                Some("security_ai_gate".to_string())
            } else {
                Some(gate.rule_id.clone())
            }
        });
        return BackgroundDispatchResult {
            event_id: req.event_id.clone(),
            target_agent: agent.to_string(),
            target_subvolume: subvol.to_string(),
            dispatched: false,
            gate_verified: true,
            blocked_by_gate: true,
            blocked_layer: effective_layer,
            rule_id: if gate.rule_id.is_empty() {
                "AI_GATE_DENIED".to_string()
            } else {
                gate.rule_id
            },
            action_summary: String::new(),
            reason: if gate.reason.is_empty() {
                "Security S5 EvaluateAiGate isteği reddetti.".to_string()
            } else {
                gate.reason
            },
        };
    }

    let action_summary = match req.kind {
        BackgroundEventKind::SystemFaultAlert => {
            format!("ZETONE sesli arıza uyarısı kuyruğa alındı (kaynak: {}).", req.source_service)
        }
        BackgroundEventKind::ScheduledAutomation => {
            format!("ZEKANS zamanlı görev akışı başlatıldı (kaynak: {}).", req.source_service)
        }
        BackgroundEventKind::VisualAssetJob => {
            format!("ZEPICA arka plan görsel görevi kuyruğa alındı (kaynak: {}).", req.source_service)
        }
        BackgroundEventKind::OrchestrationWorkflow => {
            format!("ANCHA orkestrasyon olayı yönlendirildi (kaynak: {}).", req.source_service)
        }
        BackgroundEventKind::CoreAssistantEvent => {
            format!("ZCI çekirdek arka plan olayı işlendi (kaynak: {}).", req.source_service)
        }
    };

    BackgroundDispatchResult {
        event_id: req.event_id.clone(),
        target_agent: agent.to_string(),
        target_subvolume: subvol.to_string(),
        dispatched: true,
        gate_verified: true,
        blocked_by_gate: false,
        blocked_layer: None,
        rule_id: if gate.rule_id.is_empty() {
            "AI_GATE_ALLOW".to_string()
        } else {
            gate.rule_id
        },
        action_summary,
        reason: "EvaluateAiGate doğrulaması geçti.".to_string(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn system_fault_routes_to_zetone_when_gate_allows() {
        let req = BackgroundEventRequest {
            event_id: "evt-fault-1".to_string(),
            kind: BackgroundEventKind::SystemFaultAlert,
            source_service: "zethropol-diagnostics".to_string(),
            payload: "Disk sıcaklığı 78C eşik değerini aştı.".to_string(),
            target_subvolume: None,
            write_requested: false,
            network_requested: false,
        };

        let res = dispatch_with_mandatory_gate(&req, |agent, _, subvol, write, net| {
            assert_eq!(agent, "zetone");
            assert_eq!(subvol, "@zci_runtime");
            assert!(!write);
            assert!(!net);
            AiGateDecision {
                allowed: true,
                blocked_layer: None,
                rule_id: "AI_GATE_ALLOW".to_string(),
                reason: "ok".to_string(),
                agent_id: agent.to_string(),
                untrusted_flags: Vec::new(),
            }
        });

        assert!(res.dispatched);
        assert!(res.gate_verified);
        assert!(!res.blocked_by_gate);
        assert_eq!(res.target_agent, "zetone");
        assert!(res.action_summary.contains("ZETONE"));
    }

    #[test]
    fn scheduled_task_routes_to_zekans_and_respects_gate_denial() {
        let req = BackgroundEventRequest {
            event_id: "evt-sched-1".to_string(),
            kind: BackgroundEventKind::ScheduledAutomation,
            source_service: "systemd-timer".to_string(),
            payload: "Günlük log özetini hazırla".to_string(),
            target_subvolume: Some("@zci-core".to_string()),
            write_requested: true,
            network_requested: false,
        };

        let res = dispatch_with_mandatory_gate(&req, |agent, _, subvol, write, _| {
            assert_eq!(agent, "zekans");
            assert_eq!(subvol, "@zci-core");
            assert!(write);
            AiGateDecision {
                allowed: false,
                blocked_layer: Some("layer2_vault_access".to_string()),
                rule_id: "AI_GATE_VAULT_RO".to_string(),
                reason: "@zci-core salt-okunurdur".to_string(),
                agent_id: agent.to_string(),
                untrusted_flags: Vec::new(),
            }
        });

        assert!(!res.dispatched);
        assert!(res.gate_verified);
        assert!(res.blocked_by_gate);
        assert_eq!(res.blocked_layer.as_deref(), Some("layer2_vault_access"));
    }

    #[test]
    fn unreachable_gate_fails_closed() {
        let req = BackgroundEventRequest {
            event_id: "evt-fail-closed".to_string(),
            kind: BackgroundEventKind::OrchestrationWorkflow,
            source_service: "zethropol-monitoring".to_string(),
            payload: "CPU yükü yüksek".to_string(),
            target_subvolume: None,
            write_requested: false,
            network_requested: true,
        };

        let res = dispatch_with_mandatory_gate(&req, |agent, _, _, _, _| {
            AiGateDecision::fail_closed(agent, "org.zethropol.Security erişilemiyor")
        });

        assert!(!res.dispatched);
        assert!(res.blocked_by_gate);
        assert_eq!(res.blocked_layer.as_deref(), Some("gate_unavailable"));
    }
}
