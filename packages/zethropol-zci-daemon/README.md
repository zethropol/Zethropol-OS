# zethropol-zci-daemon (`0.2.0-5` — ZCI Daemon v2.0 & Policy-Gated Action Gateway)

Arch Linux package definition for the Zethropol ZCI Daemon (`org.zethropol.ZciDaemon`, `org.zethropol.ZciDaemon.v1`).

> **Status (2026-12-30):** v2.0 release **`zethropol-zci-daemon 0.2.0-5`** (Stages 1–6 complete) is built and verified rootlessly on pure Arch Linux (`17/17` Rust unit, private D-Bus, security fuzz & 24h soak tests with `0` warnings; `3/3` real cross-service `zethropol-security` + `zethropol-zci-daemon` Python D-Bus tests; **0 CachyOS dependencies**) and indexed in `packages/repo/x86_64/`.

## D-Bus & Polkit Identity

- **Bus name:** `org.zethropol.ZciDaemon`
- **Object path:** `/org/zethropol/ZciDaemon`
- **Interface:** `org.zethropol.ZciDaemon.v1`
  - **Session Lifecycle:** `OpenSession`, `SetSessionStandby`, `CloseSession`
  - **Policy-Gated Action Gateway:** `ExecuteAction` (mandatory fail-closed gate via `org.zethropol.Security.Policy.v1.EvaluateAction`, strictly limited to `ReadOnly` and `UserSpaceSafe` classes)
  - **Untrusted Sealing Bridge:** `WrapUntrustedContent` (mandatory fail-closed bridge via `org.zethropol.Security.Policy.v1.WrapUntrustedData`)
  - **Event-Driven Background AI Router:** `DispatchBackgroundEvent` (mandatory fail-closed `EvaluateAiGate` + 30s deduplication + 60/min backpressure)
  - **Operation Cancellation:** `CancelOperation` (caller UID or Polkit `auth_admin`)
  - **Local Read-Only Health & Observability:** `GetDaemonStatus`, `GetState`, `ListSessions`, `GetAuditHistory`, `GetSecurityAlerts`
  - **Polkit Admin (`org.zethropol.zci.daemon.admin`, `auth_admin`):** `TerminateSession`, `ReloadConfig`
  - **Signals:** `SessionStateChanged`, `ActionAudited`, `BackgroundEventDispatched`, `SecurityAlertRaised`

## Runtime Files & Systemd Hardening

- `/usr/lib/zethropol/zethropol-zci-daemon`
- `/etc/dbus-1/system.d/org.zethropol.ZciDaemon.conf` (`<allow own>` strictly limited to `user="root"`)
- `/usr/share/dbus-1/system-services/org.zethropol.ZciDaemon.service`
- `/usr/lib/systemd/system/zethropol-zci-daemon.service` (`ProtectSystem=strict`, `ProtectHome=read-only`, `StateDirectory=zethropol-zci-daemon`, `NoNewPrivileges=yes`, `PrivateTmp=yes`, `PrivateDevices=yes`, `MemoryDenyWriteExecute=yes`, `CapabilityBoundingSet=`, `AmbientCapabilities=`, `RestrictAddressFamilies=AF_UNIX AF_INET`, `IPAddressDeny=any`, `IPAddressAllow=localhost`, strict seccomp filter)
- `/usr/share/polkit-1/actions/org.zethropol.zci.daemon.policy` (`org.zethropol.zci.daemon.admin`, `auth_admin`)
- `/usr/share/licenses/zethropol-zci-daemon/LICENSE`

## Security Invariants

- Strictly depends on `zethropol-security>=0.1.0-3` (`org.zethropol.Security.Policy.v1`); fails closed whenever the Policy Engine is unreachable, times out, or returns an unexpected class outside `ReadOnly`/`UserSpaceSafe`.
- Never writes to `/home` directly (`ProtectHome=read-only`); `UserSpaceSafe` requests are attested as `delegated-userspace-sandbox`.
- Loopback-only (`127.0.0.1`/`::1`, port `>= 1024`) per-agent model gateway routing across all 9 ecosystem agents (`zci`, `zci-chat`, `zekans`, `zekans-code`, `zci-command`, `zci-vision`, `zetone`, `zepica`, `ancha`) with zero VRAM in `Standby`.
- Preserves `services/recovery/src/recovery_service.rs` safety locks (`rollback_execution_enabled=false`, `repair_execution_enabled=false`).
