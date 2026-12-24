use serde::{Deserialize, Serialize};
use std::path::Path;

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum BinaryLocationClass {
    SystemManaged,
    UserLocal,
    UntrustedLocation,
    InvalidPath,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct BinaryAuditReport {
    pub allowed: bool,
    pub path: String,
    pub location_class: BinaryLocationClass,
    pub sandbox_recommended: bool,
    pub reason: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct SandboxPreviewResult {
    pub ok: bool,
    pub workspace_dir: String,
    pub network_isolated: bool,
    pub bwrap_args: Vec<String>,
    pub message: String,
}

pub fn audit_binary_path(raw_path: &str) -> BinaryAuditReport {
    let trimmed = raw_path.trim();
    if trimmed.is_empty() || !trimmed.starts_with('/') || trimmed.contains("..") || trimmed.contains('\0') {
        return BinaryAuditReport {
            allowed: false,
            path: trimmed.to_string(),
            location_class: BinaryLocationClass::InvalidPath,
            sandbox_recommended: true,
            reason: "Geçersiz veya göreli yürütme yolu reddedildi (fail-closed)".to_string(),
        };
    }

    if trimmed.starts_with("/tmp/")
        || trimmed.starts_with("/var/tmp/")
        || trimmed.starts_with("/dev/shm/")
        || trimmed.contains("/Downloads/")
        || trimmed.contains("/İndirilenler/")
    {
        return BinaryAuditReport {
            allowed: false,
            path: trimmed.to_string(),
            location_class: BinaryLocationClass::UntrustedLocation,
            sandbox_recommended: true,
            reason: "Geçici veya indirilenler dizininden doğrudan yürütme engellendi".to_string(),
        };
    }

    if trimmed.starts_with("/usr/bin/")
        || trimmed.starts_with("/usr/lib/zethropol/")
        || trimmed.starts_with("/usr/sbin/")
    {
        return BinaryAuditReport {
            allowed: true,
            path: trimmed.to_string(),
            location_class: BinaryLocationClass::SystemManaged,
            sandbox_recommended: false,
            reason: "Sistem/paket yöneticisi tarafından yönetilen güvenilir yürütme yolu"
                .to_string(),
        };
    }

    BinaryAuditReport {
        allowed: true,
        path: trimmed.to_string(),
        location_class: BinaryLocationClass::UserLocal,
        sandbox_recommended: true,
        reason: "Kullanıcı alanı yürütülebilir dosyası — izole sandbox önerilir".to_string(),
    }
}

/// Builds a least-privilege `bubblewrap` (`bwrap`) isolation command for ZEKANS or external tool execution.
pub fn build_bwrap_preview(workspace_dir: &str, network_allowed: bool) -> SandboxPreviewResult {
    let ws = workspace_dir.trim();
    let p = Path::new(ws);
    if ws.is_empty()
        || !p.is_absolute()
        || ws.contains("..")
        || ws == "/"
        || ws.starts_with("/etc")
        || ws.starts_with("/boot")
        || ws.starts_with("/var/lib/zethropol")
        || ws.starts_with("/root")
    {
        return SandboxPreviewResult {
            ok: false,
            workspace_dir: ws.to_string(),
            network_isolated: !network_allowed,
            bwrap_args: Vec::new(),
            message: "Hassas sistem dizini veya geçersiz çalışma alanı sandbox için reddedildi"
                .to_string(),
        };
    }

    let mut args = vec![
        "--unshare-pid".to_string(),
        "--unshare-ipc".to_string(),
        "--unshare-uts".to_string(),
        "--die-with-parent".to_string(),
        "--new-session".to_string(),
        "--ro-bind".to_string(),
        "/usr".to_string(),
        "/usr".to_string(),
        "--symlink".to_string(),
        "usr/lib".to_string(),
        "/lib".to_string(),
        "--symlink".to_string(),
        "usr/lib64".to_string(),
        "/lib64".to_string(),
        "--proc".to_string(),
        "/proc".to_string(),
        "--dev".to_string(),
        "/dev".to_string(),
        "--tmpfs".to_string(),
        "/tmp".to_string(),
        "--bind".to_string(),
        ws.to_string(),
        ws.to_string(),
        "--chdir".to_string(),
        ws.to_string(),
    ];

    if !network_allowed {
        args.insert(0, "--unshare-net".to_string());
    }

    SandboxPreviewResult {
        ok: true,
        workspace_dir: ws.to_string(),
        network_isolated: !network_allowed,
        bwrap_args: args,
        message: "En-az-yetki bubblewrap sandbox profili oluşturuldu".to_string(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_s3_binary_audit_classifies_and_blocks_untrusted_locations() {
        let sys = audit_binary_path("/usr/lib/zethropol/zethropol-vault");
        assert!(sys.allowed);
        assert_eq!(sys.location_class, BinaryLocationClass::SystemManaged);
        assert!(!sys.sandbox_recommended);

        let tmp = audit_binary_path("/tmp/dropper.sh");
        assert!(!tmp.allowed);
        assert_eq!(tmp.location_class, BinaryLocationClass::UntrustedLocation);

        let dl = audit_binary_path("/home/Zevor/Downloads/tool.bin");
        assert!(!dl.allowed);
        assert_eq!(dl.location_class, BinaryLocationClass::UntrustedLocation);

        let trav = audit_binary_path("/usr/bin/../../etc/shadow");
        assert!(!trav.allowed);
        assert_eq!(trav.location_class, BinaryLocationClass::InvalidPath);
    }

    #[test]
    fn test_s3_bwrap_builder_isolates_network_and_rejects_sensitive_roots() {
        let bad_root = build_bwrap_preview("/", false);
        assert!(!bad_root.ok);

        let bad_vault = build_bwrap_preview("/var/lib/zethropol/vault", false);
        assert!(!bad_vault.ok);

        let ok = build_bwrap_preview("/home/Zevor/projects/demo", false);
        assert!(ok.ok);
        assert!(ok.network_isolated);
        assert!(ok.bwrap_args.contains(&"--unshare-net".to_string()));
        assert!(ok.bwrap_args.contains(&"--unshare-pid".to_string()));
        assert!(ok.bwrap_args.contains(&"/home/Zevor/projects/demo".to_string()));
    }
}
