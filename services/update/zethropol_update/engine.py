"""Safe, fail-closed package update planning and authorized execution engine."""

from __future__ import annotations

import hashlib
import re
import shutil
import subprocess
from pathlib import Path
from typing import Any, Callable

POLKIT_UPDATE_APPLY_ACTION = "org.zethropol.update.apply"
DEFAULT_MIN_FREE_MB = 1024
DEFAULT_PACMAN_LOCK = Path("/var/lib/pacman/db.lck")

_PKG_NAME_RE = re.compile(r"^[a-z0-9][a-z0-9@._+-]{0,127}$")
_CHECKUPDATES_LINE_RE = re.compile(r"^([a-z0-9][a-z0-9@._+-]*)\s+(\S+)\s+->\s+(\S+)$")


class UpdateError(Exception):
    def __init__(self, code: str, message: str) -> None:
        super().__init__(message)
        self.code = code
        self.message = message

    def to_dict(self) -> dict[str, str]:
        return {"code": self.code, "message": self.message}


def validate_package_name(name: str) -> bool:
    if not isinstance(name, str) or not name or name.startswith("-") or ".." in name:
        return False
    return bool(_PKG_NAME_RE.match(name))


def parse_checkupdates_output(stdout: str) -> list[dict[str, str]]:
    updates: list[dict[str, str]] = []
    for raw_line in stdout.splitlines():
        line = raw_line.strip()
        if not line:
            continue
        match = _CHECKUPDATES_LINE_RE.match(line)
        if not match:
            continue
        name, current_ver, target_ver = match.groups()
        if not validate_package_name(name):
            continue
        updates.append(
            {
                "name": name,
                "current_version": current_ver,
                "target_version": target_ver,
            }
        )
    return updates


def _deny_all(_action: str) -> bool:
    return False


def _default_checkupdates_runner() -> tuple[int, str, str]:
    try:
        res = subprocess.run(
            ["/usr/bin/checkupdates"],
            check=False,
            capture_output=True,
            text=True,
            timeout=60,
        )
        return res.returncode, res.stdout, res.stderr
    except (OSError, subprocess.SubprocessError) as exc:
        return 1, "", str(exc)


def _default_free_mb() -> int:
    usage = shutil.disk_usage("/")
    return int(usage.free // (1024 * 1024))


class UpdateService:
    def __init__(
        self,
        *,
        authorizer: Callable[[str], bool] | None = None,
        checkupdates_runner: Callable[[], tuple[int, str, str]] | None = None,
        executor: Callable[[list[str]], tuple[int, str, str]] | None = None,
        pacman_lock_path: Path = DEFAULT_PACMAN_LOCK,
        min_free_mb: int = DEFAULT_MIN_FREE_MB,
        free_mb_provider: Callable[[], int] | None = None,
    ) -> None:
        self._authorizer = authorizer or _deny_all
        self._checkupdates_runner = checkupdates_runner or _default_checkupdates_runner
        self._executor = executor
        self._pacman_lock_path = pacman_lock_path
        self._min_free_mb = min_free_mb
        self._free_mb_provider = free_mb_provider or _default_free_mb
        self._plans: dict[str, dict[str, Any]] = {}
        self._last_status: dict[str, Any] = {
            "state": "idle",
            "available_count": 0,
            "last_plan_id": None,
        }

    def get_state(self) -> dict[str, Any]:
        return {
            **self._last_status,
            "pacman_lock_present": self._pacman_lock_path.exists(),
            "min_free_mb": self._min_free_mb,
        }

    def check_updates(self) -> dict[str, Any]:
        rc, stdout, stderr = self._checkupdates_runner()
        # checkupdates returns 0 when updates exist, 2 when up-to-date.
        if rc not in (0, 2):
            raise UpdateError("CHECK_FAILED", f"Güncelleme denetimi başarısız: {stderr.strip() or rc}")
        updates = parse_checkupdates_output(stdout) if rc == 0 else []
        self._last_status["available_count"] = len(updates)
        self._last_status["state"] = "updates_available" if updates else "up_to_date"
        return {
            "count": len(updates),
            "updates": updates,
        }

    def build_plan(
        self,
        packages: list[str],
        *,
        snapshot_verified: bool = False,
    ) -> dict[str, Any]:
        if not isinstance(packages, list) or not packages:
            raise UpdateError("EMPTY_PLAN", "Güncelleme planı için en az bir paket gereklidir.")

        cleaned: list[str] = []
        for pkg in packages:
            if not validate_package_name(pkg):
                raise UpdateError("INVALID_PACKAGE", f"Geçersiz paket adı reddedildi: {pkg!r}")
            if pkg not in cleaned:
                cleaned.append(pkg)

        lock_clear = not self._pacman_lock_path.exists()
        free_mb = self._free_mb_provider()
        disk_ok = free_mb >= self._min_free_mb

        blocking: list[str] = []
        if not lock_clear:
            blocking.append("pacman_lock_present")
        if not disk_ok:
            blocking.append("insufficient_disk_space")
        if not snapshot_verified:
            blocking.append("pre_update_snapshot_unverified")

        digest = hashlib.sha256(",".join(sorted(cleaned)).encode("utf-8")).hexdigest()[:12]
        plan_id = f"plan-{digest}"
        plan = {
            "plan_id": plan_id,
            "packages": cleaned,
            "pre_checks": {
                "pacman_lock_clear": lock_clear,
                "disk_space_ok": disk_ok,
                "free_mb": free_mb,
                "min_free_mb": self._min_free_mb,
                "snapshot_verified": bool(snapshot_verified),
            },
            "ready": len(blocking) == 0,
            "blocking_reasons": blocking,
        }
        self._plans[plan_id] = plan
        self._last_status["last_plan_id"] = plan_id
        self._last_status["state"] = "plan_ready" if plan["ready"] else "plan_blocked"
        return plan

    def apply_plan(self, plan_id: str, *, approved: bool = False) -> dict[str, Any]:
        if not approved:
            raise UpdateError("APPROVAL_REQUIRED", "Güncelleme yürütmesi için açık kullanıcı onayı gereklidir.")

        plan = self._plans.get(plan_id)
        if plan is None:
            raise UpdateError("PLAN_NOT_FOUND", f"Güncelleme planı bulunamadı: {plan_id}")

        if not plan["ready"]:
            raise UpdateError(
                "PLAN_NOT_READY",
                f"Plan yürütmeye hazır değil: {', '.join(plan['blocking_reasons'])}",
            )

        if not self._authorizer(POLKIT_UPDATE_APPLY_ACTION):
            raise UpdateError(
                "AUTHORIZATION_DENIED",
                f"Paket güncellemesi için yönetici yetkilendirmesi ({POLKIT_UPDATE_APPLY_ACTION}) gereklidir.",
            )

        # TOCTOU guard: re-verify pacman lock immediately before execution.
        if self._pacman_lock_path.exists():
            raise UpdateError("PACMAN_LOCK_PRESENT", "Pacman kilidi aktif; işlem durduruldu.")

        if self._executor is None:
            raise UpdateError("EXECUTOR_UNAVAILABLE", "Paket yürütücü yapılandırılmadı.")

        rc, stdout, stderr = self._executor(list(plan["packages"]))
        if rc != 0:
            self._last_status["state"] = "failed"
            raise UpdateError(
                "EXECUTION_FAILED",
                f"Paket güncellemesi başarısız (kod {rc}): {stderr.strip() or stdout.strip()}",
            )

        self._last_status["state"] = "completed"
        return {
            "plan_id": plan_id,
            "applied_packages": list(plan["packages"]),
            "stdout": stdout,
        }
