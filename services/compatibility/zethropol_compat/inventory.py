"""Read-only Wine prefix application inventory, safe launcher, and verified uninstaller."""

from __future__ import annotations

from dataclasses import dataclass
import hashlib
import os
from pathlib import Path
import re
import shlex
import subprocess
from typing import Any, Callable

from .config import (
    CompatibilityError,
    load_profile_metadata,
    prefix_dir,
    validate_profile_name,
)
from .probe import probe_wine
from .runner import build_launch_plan, execute_launch_plan

UNINSTALL_SECTION_RE = re.compile(
    r"^\[Software\\\\(Wow6432Node\\\\)?Microsoft\\\\Windows\\\\CurrentVersion\\\\Uninstall\\\\([^\]]+)\]",
    re.IGNORECASE,
)
REG_STRING_RE = re.compile(r'^"([^"]+)"="(.*)"$')
SHELL_META_RE = re.compile(r"[;|&$`><\n\r\x00]")
MSI_GUID_RE = re.compile(r"^\{[0-9A-Fa-f]{8}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{12}\}$")

UninstallRunner = Callable[[list[str], dict[str, str], int], tuple[int, str, str]]


def _is_within(path: Path, root: Path) -> bool:
    try:
        path.resolve().relative_to(root.resolve())
        return True
    except ValueError:
        return False


def _reject_root() -> None:
    if hasattr(os, "geteuid") and os.geteuid() == 0:
        raise CompatibilityError("Uygulama kaldırma işlemleri root yetkisiyle çalıştırılamaz.")


def _validate_prefix_safe(profile: str) -> tuple[str, Path, Any]:
    clean = validate_profile_name(profile)
    pfx = prefix_dir(clean)
    if not pfx.exists() or not pfx.is_dir():
        raise CompatibilityError(f"Profil bulunamadı: {clean}")
    if pfx.is_symlink():
        raise CompatibilityError(f"Güvenlik ihlali: prefix dizini symlink olamaz ({pfx}).")
    drive_c = pfx / "drive_c"
    if drive_c.exists() and (drive_c.is_symlink() or not _is_within(drive_c, pfx)):
        raise CompatibilityError("Güvenlik ihlali: drive_c prefix dışına işaret ediyor.")
    meta = load_profile_metadata(pfx)
    return clean, pfx, meta


def _unescape_reg_string(raw: str) -> str:
    return raw.replace(r"\\", "\\").replace(r'\"', '"').strip()


def _resolve_drive_c_path(win_path: str, pfx: Path) -> Path | None:
    cleaned = win_path.strip().strip('"').strip("'")
    if not cleaned or SHELL_META_RE.search(cleaned):
        return None
    if len(cleaned) < 3 or cleaned[1] != ":":
        return None
    drive = cleaned[0].lower()
    if drive != "c":
        return None
    rel_parts = [p for p in cleaned[2:].replace("\\", "/").split("/") if p]
    if not rel_parts or any(p in (".", "..") for p in rel_parts):
        return None
    drive_c = pfx / "drive_c"
    candidate = drive_c.joinpath(*rel_parts)
    if candidate.is_symlink() or not _is_within(candidate, drive_c):
        return None
    return candidate


def _split_windows_command(cmd_str: str) -> list[str] | None:
    if not cmd_str or SHELL_META_RE.search(cmd_str):
        return None
    try:
        # Preserve Windows backslashes by parsing with posix=False then stripping quotes
        tokens = shlex.split(cmd_str, posix=False)
    except ValueError:
        return None
    if not tokens:
        return None
    return [t.strip('"') for t in tokens if t.strip('"')]


def validate_uninstall_command(cmd_str: str, pfx: Path) -> tuple[bool, list[str], str]:
    """Strictly validate a Windows UninstallString against prefix isolation and injection rules."""
    if not cmd_str or not cmd_str.strip():
        return False, [], "Kayıtlı kaldırma komutu bulunamadı."
    if SHELL_META_RE.search(cmd_str):
        return False, [], "Güvenlik engeli: kaldırma komutu yasaklı kabuk karakterleri içeriyor."

    tokens = _split_windows_command(cmd_str)
    if not tokens:
        return False, [], "Kaldırma komutu güvenli biçimde ayrıştırılamadı."

    exe_raw = tokens[0]
    exe_lower = exe_raw.lower().replace("/", "\\")
    args = tokens[1:]

    # Case 1: msiexec /X {GUID} or /uninstall {GUID}
    if exe_lower in ("msiexec", "msiexec.exe", r"c:\windows\system32\msiexec.exe", r"c:\windows\syswow64\msiexec.exe"):
        has_uninstall_flag = False
        safe_args: list[str] = []
        for a in args:
            al = a.lower()
            if al in ("/x", "-x", "/uninstall", "/qn", "/qb", "/quiet", "/passive", "/norestart"):
                if al in ("/x", "-x", "/uninstall"):
                    has_uninstall_flag = True
                safe_args.append(a)
            elif al.startswith("/x{") or al.startswith("/i{"):
                guid = a[2:]
                if MSI_GUID_RE.match(guid) and al.startswith("/x"):
                    has_uninstall_flag = True
                    safe_args.append(a)
                else:
                    return False, [], f"Güvenlik engeli: geçersiz MSI parametresi ({a})."
            elif MSI_GUID_RE.match(a):
                safe_args.append(a)
            else:
                return False, [], f"Güvenlik engeli: doğrulanmamış msiexec argümanı ({a})."
        if not has_uninstall_flag:
            return False, [], "msiexec komutu kaldırma (/x) bayrağı içermiyor."
        return True, ["msiexec.exe", *safe_args], ""

    # Case 2: Direct executable inside prefix drive_c
    resolved = _resolve_drive_c_path(exe_raw, pfx)
    if resolved is None:
        return False, [], "Güvenlik engeli: kaldırma hedefi prefix drive_c dışında veya geçersiz (Z:\\ yasaklı)."
    if not resolved.exists() or not resolved.is_file():
        return False, [], f"Kaldırma çalıştırılabilir dosyası prefix içinde bulunamadı: {exe_raw}"
    if resolved.suffix.lower() != ".exe":
        return False, [], "Güvenlik engeli: yalnızca doğrulanmış .exe kaldırıcıları desteklenir."

    for a in args:
        if SHELL_META_RE.search(a) or ".." in a or a.lower().startswith("z:"):
            return False, [], f"Güvenlik engeli: güvensiz kaldırma argümanı ({a})."

    return True, [exe_raw, *args], ""


def _resolve_launch_target(install_location: str, display_icon: str, pfx: Path) -> tuple[bool, str, str]:
    candidates: list[str] = []
    if display_icon:
        icon_path = display_icon.split(",")[0].strip().strip('"')
        if icon_path.lower().endswith(".exe"):
            candidates.append(icon_path)
    if install_location:
        loc_dir = _resolve_drive_c_path(install_location, pfx)
        if loc_dir is not None and loc_dir.is_dir():
            try:
                exes = sorted(
                    p for p in loc_dir.iterdir()
                    if p.is_file() and not p.is_symlink() and p.suffix.lower() == ".exe"
                    and "unins" not in p.name.lower()
                )
                if exes:
                    return True, str(exes[0]), ""
            except OSError:
                pass
    for c in candidates:
        resolved = _resolve_drive_c_path(c, pfx)
        if resolved is not None and resolved.is_file() and "unins" not in resolved.name.lower():
            return True, str(resolved), ""
    return False, "", "Doğrulanabilir başlatma hedefi (.exe) bulunamadı."


def parse_uninstall_registry(reg_path: Path, source_label: str, pfx: Path) -> list[dict[str, Any]]:
    """Read-only parser for Wine system.reg / user.reg Uninstall entries."""
    if not reg_path.exists() or reg_path.is_symlink() or not _is_within(reg_path, pfx):
        return []
    try:
        text = reg_path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return []

    records: list[dict[str, Any]] = []
    current_key: str | None = None
    current_arch: str = "64-bit"
    current_fields: dict[str, str] = {}

    def flush() -> None:
        nonlocal current_key, current_fields
        if not current_key:
            return
        name = current_fields.get("DisplayName", "").strip()
        if not name:
            # Skip internal/empty keys without DisplayName
            current_key = None
            current_fields = {}
            return
        version = current_fields.get("DisplayVersion", "").strip()
        publisher = current_fields.get("Publisher", "").strip()
        install_date = current_fields.get("InstallDate", "").strip()
        install_location = current_fields.get("InstallLocation", "").strip()
        display_icon = current_fields.get("DisplayIcon", "").strip()
        quiet_uninstall = current_fields.get("QuietUninstallString", "").strip()
        uninstall_str = current_fields.get("UninstallString", "").strip()

        chosen_uninstall = quiet_uninstall or uninstall_str
        uninst_ok, uninst_cmd, uninst_reason = validate_uninstall_command(chosen_uninstall, pfx)
        if not uninst_ok and quiet_uninstall and uninstall_str:
            uninst_ok, uninst_cmd, uninst_reason = validate_uninstall_command(uninstall_str, pfx)

        launch_ok, launch_host_path, launch_reason = _resolve_launch_target(install_location, display_icon, pfx)

        app_id_material = f"{source_label}|{current_arch}|{current_key}"
        app_id = hashlib.sha256(app_id_material.encode("utf-8")).hexdigest()[:16]

        records.append(
            {
                "id": app_id,
                "registry_key": current_key,
                "registry_source": source_label,
                "arch": current_arch,
                "name": name,
                "version": version,
                "publisher": publisher,
                "install_date": install_date,
                "install_location": install_location,
                "launch_supported": launch_ok,
                "launch_target": launch_host_path,
                "launch_reason": launch_reason,
                "uninstall_supported": uninst_ok,
                "uninstall_command": uninst_cmd,
                "uninstall_preview": " ".join(uninst_cmd) if uninst_ok else chosen_uninstall,
                "uninstall_reason": uninst_reason,
            }
        )
        current_key = None
        current_fields = {}

    for line in text.splitlines():
        stripped = line.strip()
        if stripped.startswith("["):
            flush()
            m = UNINSTALL_SECTION_RE.match(stripped)
            if m:
                current_arch = "32-bit" if m.group(1) else "64-bit"
                current_key = m.group(2).strip()
                current_fields = {}
            continue
        if current_key is not None:
            kv = REG_STRING_RE.match(stripped)
            if kv:
                k = kv.group(1)
                v = _unescape_reg_string(kv.group(2))
                current_fields[k] = v

    flush()
    return records


def list_installed_apps(profile: str) -> dict[str, Any]:
    clean, pfx, meta = _validate_prefix_safe(profile)
    apps: list[dict[str, Any]] = []
    apps.extend(parse_uninstall_registry(pfx / "system.reg", "system.reg", pfx))
    apps.extend(parse_uninstall_registry(pfx / "user.reg", "user.reg", pfx))
    apps.sort(key=lambda a: (a["name"].lower(), a["arch"]))
    return {
        "profile": clean,
        "prefix_path": str(pfx),
        "effective_arch": meta.effective_arch,
        "count": len(apps),
        "apps": apps,
    }


def get_installed_app_detail(profile: str, app_id: str) -> dict[str, Any]:
    inv = list_installed_apps(profile)
    for app in inv["apps"]:
        if app["id"] == app_id:
            return {
                "profile": inv["profile"],
                "prefix_path": inv["prefix_path"],
                "app": app,
            }
    raise CompatibilityError(f"Uygulama bulunamadı: {app_id}")


def launch_installed_app(
    profile: str,
    app_id: str,
    *,
    renderer: str | None = None,
    sandbox: bool | None = None,
    dry_run: bool = False,
) -> dict[str, Any]:
    detail = get_installed_app_detail(profile, app_id)
    app = detail["app"]
    if not app["launch_supported"] or not app["launch_target"]:
        raise CompatibilityError(app["launch_reason"] or "Uygulama için doğrulanmış başlatma hedefi yok.")
    plan = build_launch_plan(
        target_path=Path(app["launch_target"]),
        profile=detail["profile"],
        renderer_override=renderer,
        sandbox_override=sandbox,
    )
    if dry_run:
        return {"app": app, "plan": plan.to_dict(), "executed": False}
    rc = execute_launch_plan(plan)
    return {"app": app, "plan": plan.to_dict(), "executed": True, "exit_code": rc}


def _default_uninstall_runner(cmd: list[str], env: dict[str, str], timeout: int) -> tuple[int, str, str]:
    proc = subprocess.run(
        cmd,
        env=env,
        capture_output=True,
        text=True,
        timeout=timeout,
        check=False,
    )
    return proc.returncode, proc.stdout or "", proc.stderr or ""


def uninstall_installed_app(
    profile: str,
    app_id: str,
    *,
    confirm: bool = False,
    timeout: int = 300,
    runner_fn: UninstallRunner | None = None,
) -> dict[str, Any]:
    _reject_root()
    if not confirm:
        raise CompatibilityError("Tekil uygulama kaldırma işlemi için açık kullanıcı onayı (--yes) gereklidir.")

    clean, pfx, meta = _validate_prefix_safe(profile)
    detail = get_installed_app_detail(clean, app_id)
    app = detail["app"]
    if not app["uninstall_supported"] or not app["uninstall_command"]:
        raise CompatibilityError(
            app["uninstall_reason"] or "Bu uygulama için güvenli kaldırma komutu doğrulanamadı."
        )

    w_info = probe_wine()
    wine_bin = w_info.binary or "wine"
    cmd = [wine_bin, *app["uninstall_command"]]

    env = os.environ.copy()
    env["WINEPREFIX"] = str(pfx)
    env["WINE"] = wine_bin
    env["WINEDEBUG"] = "-all"
    env["WINEARCH"] = "win32" if meta.effective_arch == "win32" else "win64"

    exec_fn = runner_fn or _default_uninstall_runner
    try:
        rc, stdout, stderr = exec_fn(cmd, env, timeout)
    except subprocess.TimeoutExpired:
        rc, stdout, stderr = 124, "", f"Kaldırma işlemi zaman aşımına uğradı ({timeout} sn)."
    except OSError as exc:
        rc, stdout, stderr = 127, "", f"Kaldırıcı başlatılamadı: {exc}"

    after_inv = list_installed_apps(clean)
    still_present = any(a["id"] == app_id for a in after_inv["apps"])

    return {
        "profile": clean,
        "prefix_path": str(pfx),
        "app_id": app_id,
        "app_name": app["name"],
        "command": cmd,
        "exit_code": rc,
        "success": rc == 0 and not still_present,
        "still_present": still_present,
        "stdout_tail": stdout[-2000:],
        "stderr_tail": stderr[-2000:],
        "inventory": after_inv,
    }
