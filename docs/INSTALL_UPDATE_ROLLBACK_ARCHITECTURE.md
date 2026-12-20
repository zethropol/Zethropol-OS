# Zethropol OS — Unified Install, Update & Rollback Architecture

## Purpose

This document defines and validates the unified lifecycle architecture connecting **Install (Kurulum)**, **Update (Güncelleme)**, and **Rollback / Recovery (Geri Alma)** on Zethropol OS's clean Arch Linux foundation (`ID=zethropol`, `ID_LIKE=arch`).

## Unified Architecture Layers

```mermaid
flowchart TD
    Install["1. Install (Arch Base + zethropol-base + Btrfs/Snapper/Limine)"]
    Lifecycle["2. Runtime Lifecycle (zethropol.target + Configuration + Security)"]
    Update["3. Update (pacman + snap-pac pre/post snapshot + Recovery Preflight)"]
    Verify["4. Post-Update Verification (zethropol.target health + Configuration integrity)"]
    Rollback["5. Rollback / Recovery (zethropol-recovery + Snapper/Limine + Safety Locks)"]

    Install --> Lifecycle
    Lifecycle --> Update
    Update --> Verify
    Verify -->|Healthy| Lifecycle
    Verify -->|Regression / Boot Failure| Rollback
    Rollback --> Lifecycle
```

## 1. Install Architecture (Kurulum)

- **Base Foundation:** Official Arch Linux repositories (`core`, `extra`, `multilib`) + Zethropol OS repository (`[zethropol]`), built via `scripts/build-local-repo.sh` and tracked in `packages/repo/manifest.txt`.
- **OS Identity & Base Package:** `packages/zethropol-base/PKGBUILD` installs:
  - `/usr/lib/zethropol/os-release` (`ID=zethropol`, `ID_LIKE=arch`, zero CachyOS references)
  - `/usr/lib/zethropol/issue`
  - `/usr/lib/systemd/system/zethropol.target` (synchronized with `services/systemd/zethropol.target`)
- **Mandatory Base Dependencies:** `filesystem`, `systemd`, `pacman`, `btrfs-progs`, `snapper`, `snap-pac`.
- **Service Lifecycle Bootstrapping:** `zethropol.target` brings up all core services (`hardware`, `security`, `services`, `configuration`, `monitoring`, `power`, `performance`, `diagnostics`, `recovery`) in a strictly acyclic dependency graph.

## 2. Update Architecture (Güncelleme)

- **Package Engine:** Standard Arch `pacman` transactions consuming official Arch repos and `[zethropol]`.
- **Pre-Update Snapshot Boundary:** `snap-pac` automatically triggers Btrfs/Snapper pre/post snapshots around `pacman` transactions, paired with `zethropol-recovery` pre-update snapshot verification (`docs/PRE_UPDATE_SNAPSHOT_VERIFICATION.md`).
- **Configuration Preservation:** `zethropol-configuration.service` (ordered after `zethropol-security.service` and before `zethropol-recovery.service`) owns structured system configuration state across updates.
- **Post-Update Health Check:** After an update, `zethropol.target` and its constituent services must remain active and acyclic.

## 3. Rollback & Recovery Architecture (Geri Alma)

- **Recovery Authority:** `zethropol-recovery.service` (`services/recovery/src/recovery_service.rs`) evaluates snapshot readiness, boot boundaries, and non-destructive repair policies:
  - `docs/RECOVERY_SUBVOLUME_BOUNDARIES.md`
  - `docs/RECOVERY_BOOT_BOUNDARIES.md`
  - `docs/POST_UPDATE_RECOVERY_SCENARIOS.md`
  - `docs/NON_DESTRUCTIVE_REPAIR_POLICY.md`
  - `docs/RECOVERY_FAILURE_TEST_MATRIX.md`
- **Mandatory Safety Locks:** `rollback_execution_enabled = false` and `repair_execution_enabled = false` remain strictly locked in `services/recovery/src/recovery_service.rs`. No automated test, packaging step, or autonomous workflow may enable or bypass these locks.

## 4. Unified Verification Contract

The automated verification suite `tests/test_install_update_rollback_architecture.py` continuously validates:

1. `zethropol-base` packaging contract, Arch identity (`ID=zethropol`, `ID_LIKE=arch`), zero CachyOS branding, and `zethropol.target` synchronization.
2. Core service lifecycle coupling (`zethropol-security` → `zethropol-configuration` → `zethropol-recovery`) and `zethropol.target` membership.
3. Presence of all required update/recovery architectural contracts and base snapshot dependencies (`pacman`, `btrfs-progs`, `snapper`, `snap-pac`).
4. Strict enforcement of `rollback_execution_enabled: false` and `repair_execution_enabled: false` in `services/recovery/src/recovery_service.rs`.
