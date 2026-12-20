"""Safe, read-only desktop application inventory and query engine."""

from __future__ import annotations

import configparser
from pathlib import Path
from typing import Any

DEFAULT_DESKTOP_DIRS = (
    Path("/usr/share/applications"),
    Path("/usr/local/share/applications"),
)
MAX_QUERY_LEN = 128


class ApplicationsError(Exception):
    def __init__(self, code: str, message: str) -> None:
        super().__init__(message)
        self.code = code
        self.message = message


def validate_app_id(app_id: str) -> bool:
    if not isinstance(app_id, str) or not app_id or len(app_id) > 128:
        return False
    if "/" in app_id or "\\" in app_id or ".." in app_id or app_id.startswith("-"):
        return False
    return True


def parse_desktop_file(path: Path) -> dict[str, Any] | None:
    if path.suffix != ".desktop" or not path.is_file():
        return None
    parser = configparser.RawConfigParser(interpolation=None, strict=False)
    try:
        parser.read(path, encoding="utf-8")
    except (OSError, configparser.Error):
        return None

    if not parser.has_section("Desktop Entry"):
        return None
    entry = parser["Desktop Entry"]
    if entry.get("Type", "").strip() != "Application":
        return None
    if entry.get("Hidden", "false").strip().lower() == "true":
        return None
    if entry.get("NoDisplay", "false").strip().lower() == "true":
        return None

    name = entry.get("Name", "").strip()
    if not name:
        return None

    categories = [c.strip() for c in entry.get("Categories", "").split(";") if c.strip()]
    return {
        "id": path.stem,
        "name": name,
        "comment": entry.get("Comment", "").strip(),
        "icon": entry.get("Icon", "").strip(),
        "categories": categories,
        "desktop_file": str(path),
    }


class ApplicationsService:
    def __init__(self, *, search_dirs: tuple[Path, ...] | list[Path] | None = None) -> None:
        self._search_dirs = tuple(search_dirs) if search_dirs is not None else DEFAULT_DESKTOP_DIRS

    def list_applications(self) -> list[dict[str, Any]]:
        seen: dict[str, dict[str, Any]] = {}
        for directory in self._search_dirs:
            if not directory.is_dir():
                continue
            for path in sorted(directory.glob("*.desktop")):
                app = parse_desktop_file(path)
                if app and app["id"] not in seen:
                    seen[app["id"]] = app
        return sorted(seen.values(), key=lambda item: (item["name"].lower(), item["id"]))

    def search_applications(self, query: str) -> list[dict[str, Any]]:
        if not isinstance(query, str):
            raise ApplicationsError("INVALID_QUERY", "Arama sorgusu metin olmalıdır.")
        needle = query.strip().lower()
        if len(needle) > MAX_QUERY_LEN:
            raise ApplicationsError("QUERY_TOO_LONG", "Arama sorgusu çok uzun.")
        apps = self.list_applications()
        if not needle:
            return apps
        return [
            app
            for app in apps
            if needle in app["id"].lower()
            or needle in app["name"].lower()
            or needle in app["comment"].lower()
            or any(needle in cat.lower() for cat in app["categories"])
        ]

    def get_application(self, app_id: str) -> dict[str, Any]:
        if not validate_app_id(app_id):
            raise ApplicationsError("INVALID_APP_ID", f"Geçersiz uygulama kimliği: {app_id!r}")
        for app in self.list_applications():
            if app["id"] == app_id:
                return app
        raise ApplicationsError("APP_NOT_FOUND", f"Uygulama bulunamadı: {app_id}")

    def get_state(self) -> dict[str, Any]:
        apps = self.list_applications()
        return {
            "count": len(apps),
            "read_only": True,
            "search_dirs": [str(d) for d in self._search_dirs],
        }
