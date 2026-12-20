"""D-Bus service adapter and Polkit authorizer for org.zethropol.Configuration.v1."""

from __future__ import annotations

import json
import re
import subprocess
from pathlib import Path
from typing import Any, Callable

from .schema import ConfigurationError
from .store import ConfigurationService, POLKIT_MODIFY_SYSTEM_ACTION

DBUS_BUS_NAME = "org.zethropol.Configuration"
DBUS_OBJECT_PATH = "/org/zethropol/Configuration"
DBUS_INTERFACE = "org.zethropol.Configuration.v1"
PKCHECK_BIN = "/usr/bin/pkcheck"

_BUS_NAME_RE = re.compile(r"^:[0-9]+\.[0-9]+$|^[A-Za-z_][A-Za-z0-9_-]*(\.[A-Za-z_][A-Za-z0-9_-]*)+$")


def validate_bus_name(sender: str | None) -> bool:
    if not sender or len(sender) > 255:
        return False
    return bool(_BUS_NAME_RE.match(sender))


def pkcheck_authorize(action_id: str, sender: str | None, *, pkcheck_bin: str = PKCHECK_BIN) -> bool:
    if not validate_bus_name(sender):
        return False
    if action_id != POLKIT_MODIFY_SYSTEM_ACTION:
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


class ConfigurationDBusAdapter:
    """Protocol-level handler for org.zethropol.Configuration.v1."""

    def __init__(
        self,
        *,
        system_config_path: Path | None = None,
        user_config_path: Path | None = None,
        authorizer_factory: Callable[[str | None], Callable[[str], bool]] | None = None,
        on_state_changed: Callable[[dict[str, Any]], None] | None = None,
    ) -> None:
        self._system_config_path = system_config_path
        self._user_config_path = user_config_path
        self._authorizer_factory = authorizer_factory or (
            lambda sender: (lambda action: pkcheck_authorize(action, sender))
        )
        self._on_state_changed = on_state_changed

    def _service_for(self, sender: str | None = None) -> ConfigurationService:
        return ConfigurationService(
            system_config_path=self._system_config_path,
            user_config_path=self._user_config_path,
            authorizer=self._authorizer_factory(sender),
        )

    def get_state(self) -> str:
        svc = self._service_for(None)
        return _ok("ok", "Yapılandırma durumu alındı.", svc.get_state())

    def get_value(self, key: str) -> str:
        svc = self._service_for(None)
        try:
            return _ok("ok", "Yapılandırma değeri alındı.", svc.get_value(key))
        except ConfigurationError as exc:
            return _err(exc.code, exc.message)

    def validate_changes(self, changes_json: str) -> str:
        try:
            changes = json.loads(changes_json)
        except json.JSONDecodeError as exc:
            return _err("INVALID_JSON", f"Geçersiz JSON: {exc}")
        if not isinstance(changes, dict):
            return _err("INVALID_PAYLOAD", "Değişiklik yükü JSON nesnesi olmalıdır.")
        svc = self._service_for(None)
        try:
            return _ok("ok", "Yapılandırma değişiklikleri doğrulandı.", svc.validate_changes(changes))
        except ConfigurationError as exc:
            return _err(exc.code, exc.message)

    def apply_changes(self, changes_json: str, *, sender: str | None = None) -> str:
        try:
            changes = json.loads(changes_json)
        except json.JSONDecodeError as exc:
            return _err("INVALID_JSON", f"Geçersiz JSON: {exc}")
        if not isinstance(changes, dict):
            return _err("INVALID_PAYLOAD", "Değişiklik yükü JSON nesnesi olmalıdır.")
        svc = self._service_for(sender)
        try:
            result = svc.apply_changes(changes)
        except ConfigurationError as exc:
            return _err(exc.code, exc.message)

        if self._on_state_changed is not None:
            self._on_state_changed(svc.get_state())
        return _ok("ok", "Yapılandırma değişiklikleri uygulandı.", result)
