"""D-Bus adapter for org.zethropol.Applications.v1 (read-only inventory)."""

from __future__ import annotations

import json
from pathlib import Path
from typing import Any

from .inventory import ApplicationsError, ApplicationsService

DBUS_BUS_NAME = "org.zethropol.Applications"
DBUS_OBJECT_PATH = "/org/zethropol/Applications"
DBUS_INTERFACE = "org.zethropol.Applications.v1"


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


class ApplicationsDBusAdapter:
    def __init__(self, *, search_dirs: tuple[Path, ...] | list[Path] | None = None) -> None:
        self._service = ApplicationsService(search_dirs=search_dirs)

    def get_state(self) -> str:
        return _ok("ok", "Uygulama envanteri durumu alındı.", self._service.get_state())

    def list_applications(self) -> str:
        apps = self._service.list_applications()
        return _ok("ok", "Uygulamalar listelendi.", {"count": len(apps), "applications": apps})

    def search_applications(self, query: str) -> str:
        try:
            apps = self._service.search_applications(query)
            return _ok("ok", "Uygulama araması tamamlandı.", {"count": len(apps), "applications": apps})
        except ApplicationsError as exc:
            return _err(exc.code, exc.message)

    def get_application(self, app_id: str) -> str:
        try:
            app = self._service.get_application(app_id)
            return _ok("ok", "Uygulama bilgisi alındı.", app)
        except ApplicationsError as exc:
            return _err(exc.code, exc.message)
