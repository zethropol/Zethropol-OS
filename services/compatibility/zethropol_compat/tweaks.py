"""Per-prefix Wine tweaks: Windows version, DPI scaling, and safe DLL override management."""

from __future__ import annotations

from datetime import datetime, timezone
import os
from pathlib import Path
import re
import shutil
from typing import Any

from .config import (
    CompatibilityError,
    load_profile_metadata,
    prefix_dir,
    validate_profile_name,
    write_profile_metadata,
)
from .probe import WineRuntimeInfo, probe_wine

SUPPORTED_WIN_VERSIONS: tuple[str, ...] = ("win7", "win81", "win10", "win11")
MIN_DPI = 96
MAX_DPI = 480
ALLOWED_DLL_MODES: tuple[str, ...] = ("native", "builtin", "native,builtin", "builtin,native")
DLL_NAME_RE = re.compile(r"^[A-Za-z0-9_.-]{1,64}$")
RISKY_CORE_DLLS: frozenset[str] = frozenset(
    {
        "ntdll",
        "kernel32",
        "kernelbase",
        "user32",
        "gdi32",
        "advapi32",
        "ws2_32",
        "msvcrt",
        "ole32",
        "rpcrt4",
    }
)


def _is_within(path: Path, root: Path) -> bool:
    try:
        path.resolve().relative_to(root.resolve())
        return True
    except ValueError:
        return False


def _reject_root() -> None:
    if hasattr(os, "geteuid") and os.geteuid() == 0:
        raise CompatibilityError("Prefix ince ayar işlemleri root yetkisiyle çalıştırılamaz.")


def _validate_prefix_safe(profile: str) -> tuple[str, Path, Any]:
    clean = validate_profile_name(profile)
    pfx = prefix_dir(clean)
    if not pfx.exists() or not pfx.is_dir():
        raise CompatibilityError(f"Profil bulunamadı: {clean}")
    if pfx.is_symlink():
        raise CompatibilityError(f"Güvenlik ihlali: prefix dizini symlink olamaz ({pfx}).")
    user_reg = pfx / "user.reg"
    if user_reg.exists() and (user_reg.is_symlink() or not _is_within(user_reg, pfx)):
        raise CompatibilityError("Güvenlik ihlali: user.reg prefix dışına işaret ediyor.")
    meta = load_profile_metadata(pfx)
    return clean, pfx, meta


def _parse_wine_major_version(version_str: str) -> int | None:
    m = re.search(r"(\d+)\.(\d+)", version_str or "")
    if not m:
        return None
    try:
        return int(m.group(1))
    except ValueError:
        return None


def _backup_reg_file(pfx: Path, reg_path: Path) -> Path:
    backup_dir = pfx / ".zethropol-reg-backups"
    if backup_dir.is_symlink():
        raise CompatibilityError("Güvenlik ihlali: yedek dizini symlink olamaz.")
    backup_dir.mkdir(parents=True, exist_ok=True)
    ts = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    backup_path = backup_dir / f"{reg_path.name}.{ts}.bak"
    if reg_path.exists():
        shutil.copy2(reg_path, backup_path)
    else:
        backup_path.write_text("WINE REGISTRY Version 2\n", encoding="utf-8")
    if not backup_path.exists():
        raise CompatibilityError("Geri alma yedeği oluşturulamadı; işlem iptal edildi.")
    return backup_path


def _read_reg_lines(reg_path: Path) -> list[str]:
    if not reg_path.exists():
        return ["WINE REGISTRY Version 2", ""]
    return reg_path.read_text(encoding="utf-8", errors="replace").splitlines()


def _find_section_bounds(lines: list[str], section_header: str) -> tuple[int, int] | None:
    target = f"[{section_header.lower()}]"
    start = -1
    for i, line in enumerate(lines):
        s = line.strip()
        if s.startswith("["):
            end_bracket = s.find("]")
            if end_bracket > 0 and s[: end_bracket + 1].lower() == target:
                start = i
                break
    if start < 0:
        return None
    end = len(lines)
    for j in range(start + 1, len(lines)):
        if lines[j].strip().startswith("["):
            end = j
            break
    return start, end


def _get_section_kv(lines: list[str], section_header: str) -> dict[str, str]:
    bounds = _find_section_bounds(lines, section_header)
    if bounds is None:
        return {}
    start, end = bounds
    out: dict[str, str] = {}
    for line in lines[start + 1 : end]:
        s = line.strip()
        if not s or s.startswith("#") or s.startswith(";"):
            continue
        m = re.match(r'^"([^"]+)"=(.*)$', s)
        if m:
            out[m.group(1)] = m.group(2).strip()
    return out


def _upsert_section_key(reg_path: Path, section_header: str, key: str, raw_value: str | None) -> None:
    """Safely insert, update, or remove a single key in a Wine .reg section while preserving all other entries."""
    lines = _read_reg_lines(reg_path)
    bounds = _find_section_bounds(lines, section_header)
    key_prefix = f'"{key}"='.lower()

    if bounds is None:
        if raw_value is None:
            return
        if lines and lines[-1].strip() != "":
            lines.append("")
        lines.append(f"[{section_header}]")
        lines.append(f'"{key}"={raw_value}')
        lines.append("")
    else:
        start, end = bounds
        found_idx = -1
        for i in range(start + 1, end):
            if lines[i].strip().lower().startswith(key_prefix):
                found_idx = i
                break
        if raw_value is None:
            if found_idx >= 0:
                del lines[found_idx]
        else:
            new_line = f'"{key}"={raw_value}'
            if found_idx >= 0:
                lines[found_idx] = new_line
            else:
                insert_at = end
                while insert_at > start + 1 and lines[insert_at - 1].strip() == "":
                    insert_at -= 1
                lines.insert(insert_at, new_line)

    reg_path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def validate_dll_name(dll_name: str) -> tuple[str, bool, str]:
    cleaned = dll_name.strip()
    if cleaned.lower().endswith(".dll"):
        cleaned = cleaned[:-4]
    if not cleaned or not DLL_NAME_RE.match(cleaned) or ".." in cleaned:
        raise CompatibilityError(f"Geçersiz veya güvensiz DLL adı: '{dll_name}'")
    lower = cleaned.lower()
    if lower in RISKY_CORE_DLLS:
        return (
            lower,
            True,
            f"Uyarı: '{lower}' çekirdek Windows/Wine DLL'idir. Override etmek prefix kararsızlığına yol açabilir.",
        )
    return lower, False, ""


def validate_dll_mode(mode: str) -> str:
    cleaned = mode.strip().lower()
    if cleaned not in ALLOWED_DLL_MODES:
        raise CompatibilityError(
            f"Geçersiz DLL yükleme modu: '{mode}'. İzin verilenler: {', '.join(ALLOWED_DLL_MODES)}"
        )
    return cleaned


def get_prefix_tweaks(profile: str, wine_info: WineRuntimeInfo | None = None) -> dict[str, Any]:
    clean, pfx, meta = _validate_prefix_safe(profile)
    w_info = wine_info or probe_wine()
    user_reg = pfx / "user.reg"
    lines = _read_reg_lines(user_reg)

    # Windows version
    wine_sec = _get_section_kv(lines, r"Software\\Wine")
    raw_ver = wine_sec.get("Version", "").strip('"')
    win_version = raw_ver if raw_ver in SUPPORTED_WIN_VERSIONS else (meta.windows_version or "win10")

    # DPI (LogPixels)
    desktop_sec = _get_section_kv(lines, r"Control Panel\\Desktop")
    dpi = 96
    raw_dpi = desktop_sec.get("LogPixels", "")
    if raw_dpi.lower().startswith("dword:"):
        try:
            parsed = int(raw_dpi.split(":", 1)[1], 16)
            if MIN_DPI <= parsed <= MAX_DPI:
                dpi = parsed
        except ValueError:
            pass

    # DLL Overrides
    dll_sec = _get_section_kv(lines, r"Software\\Wine\\DllOverrides")
    overrides: list[dict[str, Any]] = []
    for k, v in sorted(dll_sec.items(), key=lambda kv: kv[0].lower()):
        mode_val = v.strip('"')
        is_risky = k.lower().lstrip("*") in RISKY_CORE_DLLS
        overrides.append(
            {
                "dll": k,
                "mode": mode_val,
                "risky": is_risky,
            }
        )

    return {
        "profile": clean,
        "prefix_path": str(pfx),
        "wine_version": w_info.version,
        "windows_version": win_version,
        "supported_windows_versions": list(SUPPORTED_WIN_VERSIONS),
        "dpi": dpi,
        "min_dpi": MIN_DPI,
        "max_dpi": MAX_DPI,
        "dll_overrides": overrides,
    }


def set_prefix_windows_version(
    profile: str,
    version: str,
    *,
    wine_info: WineRuntimeInfo | None = None,
) -> dict[str, Any]:
    _reject_root()
    clean, pfx, meta = _validate_prefix_safe(profile)
    ver = version.strip().lower()
    if ver not in SUPPORTED_WIN_VERSIONS:
        raise CompatibilityError(
            f"Desteklenmeyen Windows sürümü: '{version}'. Desteklenenler: {', '.join(SUPPORTED_WIN_VERSIONS)}"
        )
    w_info = wine_info or probe_wine()
    major = _parse_wine_major_version(w_info.version)
    if ver == "win11" and major is not None and major < 7:
        raise CompatibilityError(f"Windows 11 profili için Wine 7.0+ gereklidir (mevcut: {w_info.version}).")

    user_reg = pfx / "user.reg"
    backup = _backup_reg_file(pfx, user_reg)
    _upsert_section_key(user_reg, r"Software\\Wine", "Version", f'"{ver}"')

    meta.windows_version = ver
    write_profile_metadata(pfx, meta)

    return {
        "profile": clean,
        "windows_version": ver,
        "backup_path": str(backup),
        "tweaks": get_prefix_tweaks(clean, wine_info=w_info),
    }


def set_prefix_dpi(profile: str, dpi: int) -> dict[str, Any]:
    _reject_root()
    clean, pfx, _ = _validate_prefix_safe(profile)
    if not isinstance(dpi, int) or isinstance(dpi, bool) or dpi < MIN_DPI or dpi > MAX_DPI:
        raise CompatibilityError(f"Geçersiz DPI değeri: {dpi}. Desteklenen aralık: {MIN_DPI}–{MAX_DPI}.")

    user_reg = pfx / "user.reg"
    backup = _backup_reg_file(pfx, user_reg)
    hex_val = f"dword:{dpi:08x}"
    _upsert_section_key(user_reg, r"Control Panel\\Desktop", "LogPixels", hex_val)

    return {
        "profile": clean,
        "dpi": dpi,
        "backup_path": str(backup),
        "tweaks": get_prefix_tweaks(clean),
    }


def set_prefix_dll_override(profile: str, dll_name: str, mode: str) -> dict[str, Any]:
    _reject_root()
    clean, pfx, _ = _validate_prefix_safe(profile)
    clean_dll, risky, warning = validate_dll_name(dll_name)
    clean_mode = validate_dll_mode(mode)

    user_reg = pfx / "user.reg"
    backup = _backup_reg_file(pfx, user_reg)
    _upsert_section_key(user_reg, r"Software\\Wine\\DllOverrides", clean_dll, f'"{clean_mode}"')

    return {
        "profile": clean,
        "dll": clean_dll,
        "mode": clean_mode,
        "risky": risky,
        "warning": warning,
        "backup_path": str(backup),
        "tweaks": get_prefix_tweaks(clean),
    }


def remove_prefix_dll_override(profile: str, dll_name: str) -> dict[str, Any]:
    _reject_root()
    clean, pfx, _ = _validate_prefix_safe(profile)
    clean_dll, _, _ = validate_dll_name(dll_name)

    user_reg = pfx / "user.reg"
    backup = _backup_reg_file(pfx, user_reg)
    _upsert_section_key(user_reg, r"Software\\Wine\\DllOverrides", clean_dll, None)

    return {
        "profile": clean,
        "removed_dll": clean_dll,
        "backup_path": str(backup),
        "tweaks": get_prefix_tweaks(clean),
    }
