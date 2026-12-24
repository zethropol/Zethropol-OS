use crate::models::{VaultState, REQUIRED_SUBVOLUMES};
use crate::storage::{VaultConfig, VaultManager, VirtualLoopbackDriver};
use crate::vault_service::{Authorizer, VaultService};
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
fn test_initialize_unlock_verify_and_lock_lifecycle() {
    let mut mgr = make_test_manager();
    assert_eq!(mgr.state(), VaultState::Uninitialized);

    // Reject invalid size and weak passphrase
    let bad_size = mgr.initialize_container(0, "super-secret-pass");
    assert!(!bad_size.ok);
    assert_eq!(bad_size.code, "invalid-size");

    let weak_pass = mgr.initialize_container(32, "123");
    assert!(!weak_pass.ok);
    assert_eq!(weak_pass.code, "weak-passphrase");

    // Initialize virtual LUKS2 + Btrfs container
    let init = mgr.initialize_container(32, "zethropol-strong-pass");
    assert!(init.ok);
    assert_eq!(mgr.state(), VaultState::Locked);

    // Wrong passphrase must fail and keep Vault locked
    let wrong = mgr.unlock("wrong-passphrase");
    assert!(!wrong.ok);
    assert_eq!(wrong.code, "unlock-failed");
    assert_eq!(mgr.state(), VaultState::Locked);

    // Correct passphrase unlocks and exposes all 7 subvolumes
    let unlocked = mgr.unlock("zethropol-strong-pass");
    assert!(unlocked.ok);
    assert_eq!(mgr.state(), VaultState::Unlocked);

    let layout = mgr.verify_layout();
    assert!(layout.ok);
    assert_eq!(layout.checked_subvolumes, REQUIRED_SUBVOLUMES.len());
    assert!(layout.missing_subvolumes.is_empty());

    // Graceful drain blocks locking while AI clients still hold handles
    mgr.set_active_clients(2);
    let busy_lock = mgr.lock();
    assert!(!busy_lock.ok);
    assert_eq!(busy_lock.code, "busy");
    assert_eq!(mgr.state(), VaultState::Unlocked);

    // Once drained, lock succeeds cleanly
    mgr.set_active_clients(0);
    let locked = mgr.lock();
    assert!(locked.ok);
    assert_eq!(mgr.state(), VaultState::Locked);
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
}
