use crate::integrity::{sha256_hex, verify_core_directory, CoreManifest, ManifestEntry};
use crate::models::{VaultState, REQUIRED_SUBVOLUMES};
use crate::storage::{VaultConfig, VaultManager, VirtualLoopbackDriver};
use crate::vault_service::{Authorizer, VaultService};
use std::fs;
use std::path::PathBuf;
use std::sync::Arc;

struct MockAuthorizer {
    allow: bool,
}

impl Authorizer for MockAuthorizer {
    fn check_action(&self, action_id: &str, _sender: Option<&str>) -> Result<(), String> {
        if self.allow {
            Ok(())
        } else {
            Err(format!("Yetkisiz erişim reddedildi: {action_id}"))
        }
    }
}

fn make_test_manager() -> VaultManager {
    let config = VaultConfig {
        container_path: PathBuf::from("/tmp/zethropol-vault-test/vault.luks"),
        mount_root: PathBuf::from("/tmp/zethropol-vault-test/mnt"),
        execution_enabled: false,
        ..VaultConfig::default()
    };
    VaultManager::new(config, Box::new(VirtualLoopbackDriver::default()))
}

#[test]
fn test_safety_lock_default_disabled() {
    let cfg = VaultConfig::default();
    assert!(!cfg.execution_enabled);
}

#[test]
fn test_sha256_nist_vector() {
    assert_eq!(
        sha256_hex(b"abc"),
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
    );
}

#[test]
fn test_initialize_unlock_verify_and_lock_lifecycle() {
    let mut mgr = make_test_manager();
    assert_eq!(mgr.state(), VaultState::Uninitialized);

    let bad_size = mgr.initialize_container(0, "super-secret-pass");
    assert!(!bad_size.ok);
    assert_eq!(bad_size.code, "invalid-size");

    let weak_pass = mgr.initialize_container(32, "123");
    assert!(!weak_pass.ok);
    assert_eq!(weak_pass.code, "weak-passphrase");

    let init = mgr.initialize_container(32, "zethropol-strong-pass");
    assert!(init.ok);
    assert_eq!(mgr.state(), VaultState::Locked);

    let wrong = mgr.unlock("wrong-passphrase");
    assert!(!wrong.ok);
    assert_eq!(wrong.code, "unlock-failed");
    assert_eq!(mgr.state(), VaultState::Locked);

    let unlocked = mgr.unlock("zethropol-strong-pass");
    assert!(unlocked.ok);
    assert_eq!(mgr.state(), VaultState::Unlocked);

    let layout = mgr.verify_layout();
    assert!(layout.ok);
    assert_eq!(layout.checked_subvolumes, REQUIRED_SUBVOLUMES.len());
    assert!(layout.missing_subvolumes.is_empty());

    mgr.set_active_clients(2);
    let busy_lock = mgr.lock();
    assert!(!busy_lock.ok);
    assert_eq!(busy_lock.code, "busy");
    assert_eq!(mgr.state(), VaultState::Unlocked);

    mgr.set_active_clients(0);
    let locked = mgr.lock();
    assert!(locked.ok);
    assert_eq!(mgr.state(), VaultState::Locked);
}

#[test]
fn test_v3_passphrase_rotation_and_recovery_key() {
    let mut mgr = make_test_manager();
    assert!(mgr.initialize_container(32, "initial-pass-123").ok);

    // Rotate passphrase
    let rot = mgr.rotate_passphrase("initial-pass-123", "rotated-pass-456");
    assert!(rot.ok);

    // Old passphrase must fail; new passphrase must succeed
    assert!(!mgr.unlock("initial-pass-123").ok);
    assert!(mgr.unlock("rotated-pass-456").ok);
    assert!(mgr.lock().ok);

    // Generate recovery key and unlock with it
    let gen = mgr.generate_recovery_key();
    assert!(gen.ok);
    let rec_key = gen.recovery_key.expect("recovery key expected");
    assert!(rec_key.starts_with("ZETH-"));

    assert!(!mgr.unlock_with_recovery_key("ZETH-0000-0000-0000-0000-0000").ok);
    let rec_unlock = mgr.unlock_with_recovery_key(&rec_key);
    assert!(rec_unlock.ok);
    assert_eq!(mgr.state(), VaultState::Unlocked);

    // Key slots must report active passphrase + recovery key without leaking secrets
    let slots = mgr.list_key_slots();
    assert_eq!(slots.len(), 3);
    assert!(slots[0].active);
    assert!(slots[1].active);
    assert!(!slots[2].active);
}

#[test]
fn test_v3_signed_core_manifest_integrity_and_tamper_detection() {
    let root = PathBuf::from("/tmp/zethropol-vault-v3-core-test");
    let _ = fs::remove_dir_all(&root);
    fs::create_dir_all(&root).unwrap();

    let bin_bytes = b"zci-core-binary-v1";
    let cfg_bytes = b"{\"mode\":\"safe\"}";
    fs::write(root.join("zci-core"), bin_bytes).unwrap();
    fs::write(root.join("config.json"), cfg_bytes).unwrap();

    let trusted_key = b"zethropol-vault-v3-dev-trusted-key";
    let mut manifest = CoreManifest {
        core_version: "1.0.0".to_string(),
        key_id: "zethropol-root-1".to_string(),
        entries: vec![
            ManifestEntry {
                relative_path: "zci-core".to_string(),
                sha256: sha256_hex(bin_bytes),
                size_bytes: bin_bytes.len() as u64,
            },
            ManifestEntry {
                relative_path: "config.json".to_string(),
                sha256: sha256_hex(cfg_bytes),
                size_bytes: cfg_bytes.len() as u64,
            },
        ],
        signature_hex: String::new(),
    };
    manifest.sign_with_key(trusted_key);

    // Valid directory + valid signature
    let ok_report = verify_core_directory(&root, &manifest, trusted_key);
    assert!(ok_report.ok);
    assert!(ok_report.signature_valid);
    assert!(ok_report.tampered_files.is_empty());

    // Wrong signing key must fail signature check
    let bad_sig = verify_core_directory(&root, &manifest, b"wrong-key");
    assert!(!bad_sig.ok);
    assert!(!bad_sig.signature_valid);

    // Tamper with a file and verify detection
    fs::write(root.join("zci-core"), b"tampered-binary").unwrap();
    let tampered = verify_core_directory(&root, &manifest, trusted_key);
    assert!(!tampered.ok);
    assert!(tampered.signature_valid);
    assert_eq!(tampered.tampered_files, vec!["zci-core".to_string()]);

    let _ = fs::remove_dir_all(&root);
}

#[test]
fn test_polkit_denial_blocks_privileged_vault_operations() {
    let mgr = make_test_manager();
    let svc = VaultService::new(mgr, Arc::new(MockAuthorizer { allow: false }));

    let init_res = svc.initialize_with_sender(32, "zethropol-strong-pass", Some(":1.42"));
    assert!(!init_res.ok);
    assert_eq!(init_res.code, "permission-denied");

    let unlock_res = svc.unlock_with_sender("zethropol-strong-pass", Some(":1.42"));
    assert!(!unlock_res.ok);
    assert_eq!(unlock_res.code, "permission-denied");

    let lock_res = svc.lock_with_sender(Some(":1.42"));
    assert!(!lock_res.ok);
    assert_eq!(lock_res.code, "permission-denied");

    let rot_res = svc.rotate_passphrase_with_sender("old", "new-strong-pass", Some(":1.42"));
    assert!(!rot_res.ok);
    assert_eq!(rot_res.code, "permission-denied");

    let gen_res = svc.generate_recovery_key_with_sender(Some(":1.42"));
    assert!(!gen_res.ok);
    assert_eq!(gen_res.code, "permission-denied");

    let rec_res = svc.unlock_with_recovery_key_sender("ZETH-1111-2222-3333-4444-5555", Some(":1.42"));
    assert!(!rec_res.ok);
    assert_eq!(rec_res.code, "permission-denied");

    let int_res = svc.verify_core_integrity_with_sender("/tmp", "{}", Some(":1.42"));
    assert!(!int_res.ok);
    assert!(!int_res.signature_valid);
}
