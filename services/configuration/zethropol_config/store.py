"""Atomic, schema-validated Configuration Service separating system policy and user preferences."""

from __future__ import annotations

import json
import os
from pathlib import Path
import shutil
import tempfile
from typing import Any, Callable

from .schema import SCHEMA, ConfigurationError, get_spec

Authorizer = Callable[[str], bool]
POLKIT_MODIFY_SYSTEM_ACTION = "org.zethropol.configuration.modify_system"


def _deny_all(_action: str) -> bool:
    return False


class ConfigurationService:
    def __init__(
        self,
        *,
        system_config_path: Path | None = None,
        user_config_path: Path | None = None,
        authorizer: Authorizer | None = None,
    ) -> None:
        self.system_config_path = system_config_path or Path("/etc/zethropol/system.json")
        self.user_config_path = user_config_path or (Path.home() / ".config" / "zethropol" / "user.json")
        self._authorizer: Authorizer = authorizer or _deny_all

    def _path_for_scope(self, scope: str) -> Path:
        if scope == "system":
            return self.system_config_path
        if scope == "user":
            return self.user_config_path
        raise ConfigurationError("INVALID_SCOPE", f"Geçersiz kapsam: '{scope}'")

    def _load_scope_raw(self, scope: str) -> tuple[dict[str, Any], str]:
        path = self._path_for_scope(scope)
        if not path.exists():
            return {}, ""
        if path.is_symlink():
            raise ConfigurationError("SYMLINK_REJECTED", f"Yapılandırma dosyası sembolik bağlantı olamaz: {path}")
        try:
            data = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError) as exc:
            return {}, f"Yapılandırma okunamadı ({path}): {exc}"
        if not isinstance(data, dict):
            return {}, f"Yapılandırma kök nesnesi sözlük değil: {path}"
        return data, ""

    def _atomic_write_json(self, path: Path, payload: dict[str, Any]) -> None:
        if path.is_symlink():
            raise ConfigurationError("SYMLINK_REJECTED", f"Sembolik bağlantıya yazma reddedildi: {path}")
        path.parent.mkdir(parents=True, exist_ok=True)
        if path.exists():
            backup = path.with_suffix(path.suffix + ".bak")
            shutil.copy2(path, backup)
        fd, tmp_name = tempfile.mkstemp(prefix=".zethropol-cfg-", suffix=".tmp", dir=str(path.parent))
        tmp_path = Path(tmp_name)
        try:
            with os.fdopen(fd, "w", encoding="utf-8") as fh:
                json.dump(payload, fh, ensure_ascii=False, indent=2, sort_keys=True)
                fh.write("\n")
                fh.flush()
                os.fsync(fh.fileno())
            os.replace(tmp_path, path)
        except Exception as exc:
            try:
                tmp_path.unlink(missing_ok=True)
            except OSError:
                pass
            raise ConfigurationError("WRITE_FAILED", f"Yapılandırma atomik yazılamadı: {exc}") from exc

    def validate_changes(self, changes: dict[str, Any]) -> dict[str, Any]:
        if not isinstance(changes, dict) or not changes:
            raise ConfigurationError("EMPTY_CHANGES", "Doğrulanacak yapılandırma değişikliği boş olamaz.")
        validated: dict[str, Any] = {}
        scopes: set[str] = set()
        for key, raw_val in changes.items():
            spec = get_spec(key)
            validated[key] = spec.validate(raw_val)
            scopes.add(spec.scope)
        return {
            "valid": True,
            "requested": dict(changes),
            "validated": validated,
            "scopes": sorted(scopes),
        }

    def get_value(self, key: str) -> dict[str, Any]:
        spec = get_spec(key)
        raw, warning = self._load_scope_raw(spec.scope)
        if key in raw:
            try:
                val = spec.validate(raw[key])
                source = "configured"
            except ConfigurationError:
                val = spec.default
                source = "default_fallback"
        else:
            val = spec.default
            source = "default"
        return {
            "key": key,
            "scope": spec.scope,
            "value": val,
            "default": spec.default,
            "source": source,
            "requires_admin": spec.requires_admin,
            "warning": warning,
        }

    def get_state(self) -> dict[str, Any]:
        sys_raw, sys_warn = self._load_scope_raw("system")
        usr_raw, usr_warn = self._load_scope_raw("user")
        active: dict[str, Any] = {}
        for key in sorted(SCHEMA):
            active[key] = self.get_value(key)
        return {
            "system_config_path": str(self.system_config_path),
            "user_config_path": str(self.user_config_path),
            "warnings": [w for w in (sys_warn, usr_warn) if w],
            "active": active,
            "raw_counts": {"system": len(sys_raw), "user": len(usr_raw)},
        }

    def apply_changes(self, changes: dict[str, Any]) -> dict[str, Any]:
        check = self.validate_changes(changes)
        validated: dict[str, Any] = check["validated"]

        by_scope: dict[str, dict[str, Any]] = {"system": {}, "user": {}}
        for key, val in validated.items():
            spec = get_spec(key)
            if spec.requires_admin and not self._authorizer(POLKIT_MODIFY_SYSTEM_ACTION):
                raise ConfigurationError(
                    "AUTHORIZATION_DENIED",
                    f"'{key}' sistem yapılandırmasını değiştirmek için yönetici yetkilendirmesi ({POLKIT_MODIFY_SYSTEM_ACTION}) gereklidir.",
                )
            by_scope[spec.scope][key] = val

        for scope, scope_changes in by_scope.items():
            if not scope_changes:
                continue
            current, warn = self._load_scope_raw(scope)
            if warn:
                raise ConfigurationError("CORRUPT_EXISTING_CONFIG", warn)
            merged = dict(current)
            merged.update(scope_changes)
            self._atomic_write_json(self._path_for_scope(scope), merged)

        return {
            "applied": True,
            "requested": check["requested"],
            "validated": validated,
            "active": {k: self.get_value(k)["value"] for k in validated},
        }
