"""D-Bus adapter and Polkit authorizer for org.zethropol.Update.v1."""

from __future__ import annotations

import json
import re
import subprocess
from pathlib import Path
from typing import Any, Callable

from .engine import (
    DEFAULT_MIN_FREE_MB,
    DEFAULT_PACMAN_LOCK,
    POLKIT_UPDATE_APPLY_ACTION,
    UpdateError,
    UpdateService,
)

DBUS_BUS_NAME = "org.zethropol.Update"
DBUS_OBJECT_PATH = "/org/zethropol/Update"
DBUS_INTERFACE = "org.zethropol.Update.v1"
PKCHECK_BIN = "/usr/bin/pkcheck"

_BUS_NAME_RE = re.compile(r"^:[0-9]+\.[0-9]+$|^[A-Za-z_][A-Za-z0-9_-]*(\.[A-Za-z_][A-Za-z0-9_-]*)+$")


def validate_bus_name(sender: str | None) -> bool:
    if not sender or len(sender) > 255:
        return False
    return bool(_BUS_NAME_RE.match(sender))


def pkcheck_authorize(action_id: str, sender: str | None, *, pkcheck_bin: str = PKCHECK_BIN) -> bool:
    if not validate_bus_name(sender) or action_id != POLKIT_UPDATE_APPLY_ACTION:
        return False
    try:
        res = subprocess.run(
            [
                pkcheck_bin,
                "--action-id",
                action_id,
                "--system-bus-name",
                sender,
                "--allow-user-interaction",
            ],
            check=False,
            capture_output=True,
            timeout=120,
        )
        return res.returncode == 0
    except (OSError, subprocess.SubprocessError):
        return False


def _ok(code: str, message: str, data: Any) -> str:
    return json.dumps(
        {"success": True, "code": code, "message": message, "data": data},
        ensure_ascii=False,
    )


def _err(code: str, message: str, data: Any = None) -> str:
    return json.dumps(
        {"success": False, "code": code, "message": message, "data": data or {}},
        ensure_ascii=False,
    )


class UpdateDBusAdapter:
    def __init__(
        self,
        *,
        authorizer_factory: Callable[[str | None], Callable[[str], bool]] | None = None,
        checkupdates_runner: Callable[[], tuple[int, str, str]] | None = None,
        executor: Callable[[list[str]], tuple[int, str, str]] | None = None,
        pacman_lock_path: Path = DEFAULT_PACMAN_LOCK,
        min_free_mb: int = DEFAULT_MIN_FREE_MB,
        free_mb_provider: Callable[[], int] | None = None,
        on_state_changed: Callable[[dict[str, Any]], None] | None = None,
    ) -> None:
        self._authorizer_factory = authorizer_factory or (
            lambda sender: (lambda action: pkcheck_authorize(action, sender))
        )
        self._on_state_changed = on_state_changed
        self._service = UpdateService(
            authorizer=lambda _a: False,
            checkupdates_runner=checkupdates_runner,
            executor=executor,
            pacman_lock_path=pacman_lock_path,
            min_free_mb=min_free_mb,
            free_mb_provider=free_mb_provider,
        )

    def get_state(self) -> str:
        return _ok("ok", "Güncelleme durumu alındı.", self._service.get_state())

    def check_updates(self) -> str:
        try:
            data = self._service.check_updates()
            return _ok("ok", "Güncelleme denetimi tamamlandı.", data)
        except UpdateError as exc:
            return _err(exc.code, exc.message)

    def build_plan(self, payload_json: str) -> str:
        try:
            payload = json.loads(payload_json)
        except json.JSONDecodeError as exc:
            return _err("INVALID_JSON", f"Geçersiz JSON: {exc}")
        if not isinstance(payload, dict):
            return _err("INVALID_PAYLOAD", "Plan yükü JSON nesnesi olmalıdır.")
        packages = payload.get("packages", [])
        snapshot_verified = bool(payload.get("snapshot_verified", False))
        try:
            plan = self._service.build_plan(packages, snapshot_verified=snapshot_verified)
            return _ok("ok", "Güncelleme planı oluşturuldu.", plan)
        except UpdateError as exc:
            return _err(exc.code, exc.message)

    def apply_plan(self, payload_json: str, *, sender: str | None = None) -> str:
        try:
            payload = json.loads(payload_json)
        except json.JSONDecodeError as exc:
            return _err("INVALID_JSON", f"Geçersiz JSON: {exc}")
        if not isinstance(payload, dict):
            return _err("INVALID_PAYLOAD", "Uygulama yükü JSON nesnesi olmalıdır.")
        plan_id = str(payload.get("plan_id", ""))
        approved = bool(payload.get("approved", False))
        self._service._authorizer = self._authorizer_factory(sender)
        try:
            result = self._service.apply_plan(plan_id, approved=approved)
        except UpdateError as exc:
            return _err(exc.code, exc.message)
        finally:
            self._service._authorizer = lambda _a: False

        if self._on_state_changed is not None:
            self._on_state_changed(self._service.get_state())
        return _ok("ok", "Güncelleme planı uygulandı.", result)
