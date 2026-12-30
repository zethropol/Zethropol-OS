//! Stage 3 (0.2.0-2) — Size-bounded, symlink-safe rotating JSONL audit sink.
//!
//! Security invariant:
//! Only writes structured `GatewayAuditRecord` metadata (never raw payloads, prompts,
//! tokens, or file contents). Refuses symlink targets and fails gracefully if the
//! configured state directory is unavailable in unprivileged test environments.

use crate::sessions::GatewayAuditRecord;
use std::fs::{self, OpenOptions};
use std::io::Write;
use std::path::{Path, PathBuf};

pub const DEFAULT_AUDIT_LOG_PATH: &str = "/var/lib/zethropol-zci-daemon/audit.jsonl";
pub const DEFAULT_AUDIT_LOG_MAX_BYTES: u64 = 2 * 1024 * 1024; // 2 MiB

#[derive(Debug, Clone)]
pub struct AuditLogSink {
    path: PathBuf,
    max_bytes: u64,
}

impl AuditLogSink {
    pub fn new(path: PathBuf, max_bytes: u64) -> Self {
        Self {
            path,
            max_bytes: max_bytes.clamp(1_024, 10 * 1024 * 1024),
        }
    }

    pub fn path(&self) -> &Path {
        &self.path
    }

    fn is_symlink_path(p: &Path) -> bool {
        fs::symlink_metadata(p)
            .map(|m| m.file_type().is_symlink())
            .unwrap_or(false)
    }

    /// Appends a single JSONL audit record, rotating to `.1` if size exceeds `max_bytes`.
    pub fn append(&self, record: &GatewayAuditRecord) -> Result<(), String> {
        if self.path.as_os_str().is_empty() {
            return Ok(());
        }
        if Self::is_symlink_path(&self.path) {
            return Err("Audit log path must not be a symlink.".to_string());
        }
        if let Some(parent) = self.path.parent() {
            if !parent.exists() {
                fs::create_dir_all(parent)
                    .map_err(|e| format!("Failed creating audit log directory: {e}"))?;
            }
        }

        // Rotate if existing file is at or above max_bytes
        if let Ok(meta) = fs::symlink_metadata(&self.path) {
            if meta.file_type().is_symlink() {
                return Err("Audit log target became a symlink.".to_string());
            }
            if meta.len() >= self.max_bytes {
                let rotated = PathBuf::from(format!("{}.1", self.path.display()));
                if !Self::is_symlink_path(&rotated) {
                    let _ = fs::rename(&self.path, &rotated);
                }
            }
        }

        let line = serde_json::to_string(record)
            .map_err(|e| format!("Failed serializing audit record: {e}"))?;

        let mut file = OpenOptions::new()
            .create(true)
            .append(true)
            .open(&self.path)
            .map_err(|e| format!("Failed opening audit log: {e}"))?;
        writeln!(file, "{line}").map_err(|e| format!("Failed writing audit log: {e}"))?;
        Ok(())
    }

    /// Reads up to `limit` (clamped 1..=200) most recent JSONL lines from disk (oldest-to-newest).
    pub fn read_recent(&self, limit: usize) -> Vec<String> {
        let cap = limit.clamp(1, 200);
        if self.path.as_os_str().is_empty() || Self::is_symlink_path(&self.path) {
            return Vec::new();
        }
        let Ok(raw) = fs::read_to_string(&self.path) else {
            return Vec::new();
        };
        let mut lines: Vec<String> = raw
            .lines()
            .map(str::trim)
            .filter(|l| !l.is_empty() && l.starts_with('{'))
            .map(ToString::to_string)
            .collect();
        if lines.len() > cap {
            lines.drain(0..(lines.len() - cap));
        }
        lines
    }
}
