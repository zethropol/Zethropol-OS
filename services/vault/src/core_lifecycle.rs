use crate::integrity::{verify_core_directory, CoreManifest};
use serde::{Deserialize, Serialize};
use std::collections::BTreeMap;
use std::path::Path;
use std::time::{SystemTime, UNIX_EPOCH};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum CoreReleaseStatus {
    Staged,
    Active,
    Previous,
    RolledBack,
    Failed,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct CoreReleaseRecord {
    pub version: String,
    pub core_dir: String,
    pub status: CoreReleaseStatus,
    pub key_id: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct SnapshotRecord {
    pub id: String,
    pub core_version: String,
    pub reason: String,
    pub created_unix: u64,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct CoreLifecycleResult {
    pub ok: bool,
    pub code: String,
    pub message: String,
    pub active_version: Option<String>,
    pub previous_version: Option<String>,
}

impl CoreLifecycleResult {
    fn ok(
        message: impl Into<String>,
        active: Option<String>,
        previous: Option<String>,
    ) -> Self {
        Self {
            ok: true,
            code: "ok".to_string(),
            message: message.into(),
            active_version: active,
            previous_version: previous,
        }
    }

    fn err(
        code: impl Into<String>,
        message: impl Into<String>,
        active: Option<String>,
        previous: Option<String>,
    ) -> Self {
        Self {
            ok: false,
            code: code.into(),
            message: message.into(),
            active_version: active,
            previous_version: previous,
        }
    }
}

#[derive(Debug, Default)]
pub struct CoreLifecycleManager {
    releases: BTreeMap<String, CoreReleaseRecord>,
    active_version: Option<String>,
    previous_version: Option<String>,
    snapshots: Vec<SnapshotRecord>,
    snapshot_seq: u64,
}

impl CoreLifecycleManager {
    pub fn active_version(&self) -> Option<&str> {
        self.active_version.as_deref()
    }

    pub fn previous_version(&self) -> Option<&str> {
        self.previous_version.as_deref()
    }

    pub fn list_releases(&self) -> Vec<CoreReleaseRecord> {
        self.releases.values().cloned().collect()
    }

    pub fn list_snapshots(&self) -> Vec<SnapshotRecord> {
        self.snapshots.clone()
    }

    pub fn create_snapshot(&mut self, reason: &str) -> SnapshotRecord {
        self.snapshot_seq += 1;
        let now = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .map(|d| d.as_secs())
            .unwrap_or(0);
        let snap = SnapshotRecord {
            id: format!("snap-{:04}", self.snapshot_seq),
            core_version: self
                .active_version
                .clone()
                .unwrap_or_else(|| "none".to_string()),
            reason: reason.to_string(),
            created_unix: now,
        };
        self.snapshots.push(snap.clone());
        snap
    }

    /// Stage an isolated Core version after verifying its cryptographic signature and file hashes.
    /// Existing active Core is never modified if verification fails.
    pub fn stage_release(
        &mut self,
        version: &str,
        core_dir: &Path,
        manifest: &CoreManifest,
        trusted_key: &[u8],
    ) -> CoreLifecycleResult {
        if version.trim().is_empty() || manifest.core_version != version {
            return CoreLifecycleResult::err(
                "version-mismatch",
                "Sürüm adı ile manifesto sürümü uyuşmuyor",
                self.active_version.clone(),
                self.previous_version.clone(),
            );
        }

        let report = verify_core_directory(core_dir, manifest, trusted_key);
        if !report.ok {
            return CoreLifecycleResult::err(
                "integrity-failed",
                format!("Core {version} bütünlük kontrolünden geçemedi: {}", report.message),
                self.active_version.clone(),
                self.previous_version.clone(),
            );
        }

        self.releases.insert(
            version.to_string(),
            CoreReleaseRecord {
                version: version.to_string(),
                core_dir: core_dir.display().to_string(),
                status: CoreReleaseStatus::Staged,
                key_id: manifest.key_id.clone(),
            },
        );

        CoreLifecycleResult::ok(
            format!("Core {version} doğrulandı ve pasif olarak hazırlandı"),
            self.active_version.clone(),
            self.previous_version.clone(),
        )
    }

    /// Atomically switch active Core to a staged version.
    /// Creates a pre-activation snapshot and automatically rolls back if health check fails.
    pub fn activate_release(&mut self, version: &str, health_check_ok: bool) -> CoreLifecycleResult {
        if !self.releases.contains_key(version) {
            return CoreLifecycleResult::err(
                "not-found",
                format!("Hazırlanmış Core sürümü bulunamadı: {version}"),
                self.active_version.clone(),
                self.previous_version.clone(),
            );
        }

        if self.active_version.is_some() {
            self.create_snapshot(&format!("pre-activate-{version}"));
        }

        let prior = self.active_version.clone();

        if !health_check_ok {
            if let Some(rec) = self.releases.get_mut(version) {
                rec.status = CoreReleaseStatus::Failed;
            }
            return CoreLifecycleResult::err(
                "auto-rollback",
                format!(
                    "Core {version} sağlık kontrolünden geçemedi; önceki sürüm korundu ({})",
                    prior.as_deref().unwrap_or("yok")
                ),
                self.active_version.clone(),
                self.previous_version.clone(),
            );
        }

        if let Some(ref old_ver) = prior {
            if old_ver != version {
                if let Some(old_rec) = self.releases.get_mut(old_ver) {
                    old_rec.status = CoreReleaseStatus::Previous;
                }
                self.previous_version = Some(old_ver.clone());
            }
        }

        if let Some(rec) = self.releases.get_mut(version) {
            rec.status = CoreReleaseStatus::Active;
        }
        self.active_version = Some(version.to_string());

        CoreLifecycleResult::ok(
            format!("Core {version} etkinleştirildi"),
            self.active_version.clone(),
            self.previous_version.clone(),
        )
    }

    /// Atomically roll back to the previous verified Core version.
    pub fn rollback(&mut self) -> CoreLifecycleResult {
        let Some(prev) = self.previous_version.clone() else {
            return CoreLifecycleResult::err(
                "no-previous",
                "Geri dönülecek önceki doğrulanmış Core sürümü yok",
                self.active_version.clone(),
                self.previous_version.clone(),
            );
        };

        if let Some(ref cur) = self.active_version {
            if let Some(cur_rec) = self.releases.get_mut(cur) {
                cur_rec.status = CoreReleaseStatus::RolledBack;
            }
        }
        if let Some(prev_rec) = self.releases.get_mut(&prev) {
            prev_rec.status = CoreReleaseStatus::Active;
        }

        let old_active = self.active_version.take();
        self.active_version = Some(prev.clone());
        self.previous_version = old_active;

        CoreLifecycleResult::ok(
            format!("Core atomik olarak {prev} sürümüne geri alındı"),
            self.active_version.clone(),
            self.previous_version.clone(),
        )
    }
}
