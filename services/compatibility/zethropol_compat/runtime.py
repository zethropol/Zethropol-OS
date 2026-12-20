"""Isolated per-prefix Wine runtime and dependency manager (Winetricks integration)."""

from __future__ import annotations

from dataclasses import dataclass
from datetime import datetime, timezone
import fcntl
import json
import os
from pathlib import Path
import shutil
import subprocess
from typing import Any, Callable

from .config import (
    CompatibilityError,
    load_profile_metadata,
    prefix_dir,
    validate_profile_name,
)
from .prefix import audit_prefix
from .probe import WineRuntimeInfo, probe_wine


@dataclass(frozen=True)
class RuntimeComponentSpec:
    component_id: str
    title: str
    category: str
    winetricks_verb: str
    description: str
    requires_pure_win32: bool
    installed_markers: tuple[str, ...]
    uninstall_supported: bool = False
    uninstall_reason: str = (
        "Winetricks otomatik ve güvenli bileşen kaldırmayı desteklemez; "
        "temiz ortam için yeni bir prefix oluşturun."
    )

    def to_dict(self) -> dict[str, Any]:
        return {
            "id": self.component_id,
            "title": self.title,
            "category": self.category,
            "winetricks_verb": self.winetricks_verb,
            "description": self.description,
            "requires_pure_win32": self.requires_pure_win32,
            "uninstall_supported": self.uninstall_supported,
            "uninstall_reason": self.uninstall_reason,
        }


RUNTIME_CATALOG: tuple[RuntimeComponentSpec, ...] = (
    RuntimeComponentSpec(
        component_id="vcrun2022",
        title="Visual C++ 2015–2022 Redistributable",
        category="runtime",
        winetricks_verb="vcrun2022",
        description="Modern Windows uygulamaları için Microsoft Visual C++ çalışma zamanı kütüphaneleri.",
        requires_pure_win32=False,
        installed_markers=(),
    ),
    RuntimeComponentSpec(
        component_id="dotnet48",
        title="Microsoft .NET Framework 4.8",
        category="dotnet",
        winetricks_verb="dotnet48",
        description="Klasik .NET Framework 4.8 çalışma zamanı (Winetricks 64-bit / Wine 11 WoW64 prefix'te kararlı değildir).",
        requires_pure_win32=True,
        installed_markers=(
            "drive_c/windows/dotnet48.installed.workaround",
        ),
    ),
    RuntimeComponentSpec(
        component_id="dotnetdesktop8",
        title="Microsoft .NET Desktop Runtime 8.0",
        category="dotnet",
        winetricks_verb="dotnetdesktop8",
        description="Modern .NET 8 masaüstü uygulamaları (WPF/WinForms) için x86/x64 çalışma zamanı.",
        requires_pure_win32=False,
        installed_markers=(
            "drive_c/Program Files/dotnet/dotnet.exe",
            "drive_c/Program Files (x86)/dotnet/dotnet.exe",
        ),
    ),
    RuntimeComponentSpec(
        component_id="corefonts",
        title="Microsoft Core Fonts",
        category="fonts",
        winetricks_verb="corefonts",
        description="Arial, Times New Roman, Courier New gibi temel Windows yazı tipleri.",
        requires_pure_win32=False,
        installed_markers=(
            "drive_c/windows/Fonts/arial.ttf",
            "drive_c/windows/Fonts/Arial.ttf",
        ),
    ),
    RuntimeComponentSpec(
        component_id="d3dcompiler_47",
        title="Direct3D Shader Compiler (d3dcompiler_47)",
        category="dll",
        winetricks_verb="d3dcompiler_47",
        description="Direct3D 11/12 gölgelendirici derleme kütüphanesi.",
        requires_pure_win32=False,
        installed_markers=(),
    ),
)

RUNTIME_CATALOG_MAP: dict[str, RuntimeComponentSpec] = {
    spec.component_id: spec for spec in RUNTIME_CATALOG
}

CommandRunner = Callable[[list[str], dict[str, str], int], tuple[int, str, str]]


def _utc_now_iso() -> str:
    return datetime.now(timezone.utc).replace(microsecond=0).isoformat()


def _is_within(path: Path, root: Path) -> bool:
    try:
        path.resolve().relative_to(root.resolve())
        return True
    except ValueError:
        return False


def _reject_root() -> None:
    if hasattr(os, "geteuid") and os.geteuid() == 0:
        raise CompatibilityError("Runtime işlemleri root yetkisiyle çalıştırılamaz.")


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


def probe_winetricks(winetricks_bin: str | None = None) -> dict[str, Any]:
    binary = winetricks_bin or shutil.which("winetricks")
    if not binary or not Path(binary).exists():
        return {
            "available": False,
            "binary": "",
            "version": "",
            "reason": "winetricks kurulu değil (pacman ile 'winetricks' paketini kurun).",
        }
    version = ""
    try:
        proc = subprocess.run(
            [binary, "--version"],
            capture_output=True,
            text=True,
            timeout=5,
            check=False,
        )
        out = (proc.stdout or proc.stderr or "").strip().splitlines()
        if out:
            version = out[-1].split()[0]
    except (OSError, subprocess.SubprocessError):
        version = ""
    return {
        "available": True,
        "binary": str(binary),
        "version": version,
        "reason": "",
    }


def _read_winetricks_log(pfx: Path) -> set[str]:
    log_path = pfx / "winetricks.log"
    if not log_path.exists() or log_path.is_symlink() or not _is_within(log_path, pfx):
        return set()
    try:
        return {
            line.strip().lower()
            for line in log_path.read_text(encoding="utf-8", errors="replace").splitlines()
            if line.strip()
        }
    except OSError:
        return set()


def _read_runtime_history(pfx: Path) -> dict[str, Any]:
    hist_path = pfx / ".zethropol-runtime-history.json"
    if not hist_path.exists() or hist_path.is_symlink() or not _is_within(hist_path, pfx):
        return {}
    try:
        data = json.loads(hist_path.read_text(encoding="utf-8"))
        return data if isinstance(data, dict) else {}
    except (OSError, json.JSONDecodeError):
        return {}


def _write_runtime_history(pfx: Path, record: dict[str, Any]) -> None:
    hist_path = pfx / ".zethropol-runtime-history.json"
    if hist_path.is_symlink():
        raise CompatibilityError("Güvenlik ihlali: runtime geçmiş dosyası symlink olamaz.")
    history = _read_runtime_history(pfx)
    entries = history.get("operations", [])
    if not isinstance(entries, list):
        entries = []
    entries.append(record)
    history["operations"] = entries[-25:]
    history["last_operation"] = record
    by_comp = history.get("by_component", {})
    if not isinstance(by_comp, dict):
        by_comp = {}
    by_comp[str(record.get("component_id", ""))] = record
    history["by_component"] = by_comp
    hist_path.write_text(json.dumps(history, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


def _evaluate_component_support(
    spec: RuntimeComponentSpec,
    effective_arch: str,
    wine_info: WineRuntimeInfo,
    wt_info: dict[str, Any],
) -> tuple[bool, str]:
    if not wine_info.binary:
        return False, "Wine çalışma zamanı bulunamadı."
    if not wt_info.get("available"):
        return False, str(wt_info.get("reason") or "winetricks bulunamadı.")
    is_wow64_or_win64 = effective_arch in ("win64", "win64-wow64") or wine_info.mode == "wow64-only"
    if spec.requires_pure_win32 and is_wow64_or_win64:
        return (
            False,
            "Wine 11 WoW64 (64-bit) prefix üzerinde Winetricks 'dotnet48' kararlı olarak desteklenmiyor (saf 32-bit prefix gerektirir).",
        )
    return True, ""


def _is_component_installed(pfx: Path, spec: RuntimeComponentSpec, wt_log: set[str]) -> bool:
    if spec.winetricks_verb.lower() in wt_log:
        return True
    for rel in spec.installed_markers:
        candidate = pfx / rel
        if candidate.exists() and not candidate.is_symlink() and _is_within(candidate, pfx):
            return True
    return False


def get_runtime_catalog() -> list[dict[str, Any]]:
    return [spec.to_dict() for spec in RUNTIME_CATALOG]


def get_prefix_runtime_status(
    profile: str,
    wine_info: WineRuntimeInfo | None = None,
    wt_info: dict[str, Any] | None = None,
) -> dict[str, Any]:
    clean, pfx, meta = _validate_prefix_safe(profile)
    w_info = wine_info or probe_wine()
    wtricks = wt_info or probe_winetricks()
    wt_log = _read_winetricks_log(pfx)
    history = _read_runtime_history(pfx)
    by_comp = history.get("by_component", {}) if isinstance(history.get("by_component"), dict) else {}

    components: list[dict[str, Any]] = []
    for spec in RUNTIME_CATALOG:
        supported, unsupported_reason = _evaluate_component_support(spec, meta.effective_arch, w_info, wtricks)
        installed = _is_component_installed(pfx, spec, wt_log)
        last_op = by_comp.get(spec.component_id, {}) if isinstance(by_comp.get(spec.component_id), dict) else {}

        if not supported:
            state = "unsupported"
            reason = unsupported_reason
        elif installed:
            state = "installed"
            reason = ""
        elif last_op and last_op.get("success") is False:
            state = "error"
            reason = str(last_op.get("error") or "Son kurulum denemesi başarısız oldu.")
        else:
            state = "not_installed"
            reason = ""

        entry = spec.to_dict()
        entry.update(
            {
                "status": state,
                "supported": supported,
                "reason": reason,
                "last_operation": last_op if last_op else None,
            }
        )
        components.append(entry)

    return {
        "profile": clean,
        "prefix_path": str(pfx),
        "effective_arch": meta.effective_arch,
        "wine_version": w_info.version,
        "wine_mode": w_info.mode,
        "winetricks": wtricks,
        "components": components,
        "last_operation": history.get("last_operation"),
    }


def build_runtime_plan(
    profile: str,
    component_id: str,
    wine_info: WineRuntimeInfo | None = None,
    wt_info: dict[str, Any] | None = None,
) -> dict[str, Any]:
    clean, pfx, meta = _validate_prefix_safe(profile)
    spec = RUNTIME_CATALOG_MAP.get(component_id)
    if spec is None:
        raise CompatibilityError(f"Bilinmeyen runtime bileşeni: {component_id}")

    w_info = wine_info or probe_wine()
    wtricks = wt_info or probe_winetricks()
    supported, reason = _evaluate_component_support(spec, meta.effective_arch, w_info, wtricks)
    wt_log = _read_winetricks_log(pfx)
    installed = _is_component_installed(pfx, spec, wt_log)

    wt_bin = str(wtricks.get("binary") or "winetricks")
    command = [wt_bin, "-q", spec.winetricks_verb]

    warnings: list[str] = []
    if not supported:
        warnings.append(reason)
    if installed:
        warnings.append(f"'{spec.component_id}' bu prefix içinde zaten kurulu görünüyor.")
    warnings.append(
        "İşlem yalnızca seçili prefix üzerinde çalışır; başarısızlık durumunda otomatik geri alma yapılmaz, prefix bütünlüğü denetlenir."
    )

    return {
        "action": "install",
        "profile": clean,
        "prefix_path": str(pfx),
        "component": spec.to_dict(),
        "supported": supported,
        "already_installed": installed,
        "reason": reason,
        "command": command,
        "requires_confirmation": True,
        "warnings": warnings,
    }


def _default_runner(cmd: list[str], env: dict[str, str], timeout: int) -> tuple[int, str, str]:
    proc = subprocess.run(
        cmd,
        env=env,
        capture_output=True,
        text=True,
        timeout=timeout,
        check=False,
    )
    return proc.returncode, proc.stdout or "", proc.stderr or ""


def install_prefix_runtime(
    profile: str,
    component_id: str,
    *,
    timeout: int = 900,
    wine_info: WineRuntimeInfo | None = None,
    wt_info: dict[str, Any] | None = None,
    runner_fn: CommandRunner | None = None,
) -> dict[str, Any]:
    _reject_root()
    clean, pfx, meta = _validate_prefix_safe(profile)
    spec = RUNTIME_CATALOG_MAP.get(component_id)
    if spec is None:
        raise CompatibilityError(f"Bilinmeyen runtime bileşeni: {component_id}")

    w_info = wine_info or probe_wine()
    wtricks = wt_info or probe_winetricks()
    supported, reason = _evaluate_component_support(spec, meta.effective_arch, w_info, wtricks)
    if not supported:
        raise CompatibilityError(reason)

    lock_path = pfx / ".zethropol-runtime.lock"
    if lock_path.is_symlink():
        raise CompatibilityError("Güvenlik ihlali: kilit dosyası symlink olamaz.")

    with open(lock_path, "a+", encoding="utf-8") as lock_file:
        try:
            fcntl.flock(lock_file.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError as exc:
            raise CompatibilityError(
                f"'{clean}' prefix'i üzerinde zaten devam eden bir runtime işlemi var."
            ) from exc

        try:
            env = os.environ.copy()
            env["WINEPREFIX"] = str(pfx)
            env["WINE"] = w_info.binary or "wine"
            env["WINEDEBUG"] = "-all"
            if meta.effective_arch == "win32":
                env["WINEARCH"] = "win32"
            else:
                env["WINEARCH"] = "win64"

            cmd = [str(wtricks["binary"]), "-q", spec.winetricks_verb]
            exec_fn = runner_fn or _default_runner
            started_at = _utc_now_iso()
            try:
                rc, stdout, stderr = exec_fn(cmd, env, timeout)
            except subprocess.TimeoutExpired as exc:
                rc = 124
                stdout = (exc.stdout or "") if isinstance(exc.stdout, str) else ""
                stderr = f"İşlem zaman aşımına uğradı ({timeout} sn)."
            except OSError as exc:
                rc = 127
                stdout = ""
                stderr = f"Winetricks çalıştırılamadı: {exc}"

            finished_at = _utc_now_iso()
            success = rc == 0
            post_audit = audit_prefix(clean)

            record = {
                "action": "install",
                "profile": clean,
                "prefix_path": str(pfx),
                "component_id": spec.component_id,
                "winetricks_verb": spec.winetricks_verb,
                "command": cmd,
                "started_at": started_at,
                "finished_at": finished_at,
                "exit_code": rc,
                "success": success,
                "error": "" if success else (stderr.strip() or f"Winetricks çıkış kodu: {rc}"),
                "stdout_tail": stdout[-2000:],
                "stderr_tail": stderr[-2000:],
                "post_audit_passed": post_audit.passed,
                "rollback_performed": False,
            }
            _write_runtime_history(pfx, record)
            return {
                "operation": record,
                "audit": post_audit.to_dict(),
                "status": get_prefix_runtime_status(clean, wine_info=w_info, wt_info=wtricks),
            }
        finally:
            fcntl.flock(lock_file.fileno(), fcntl.LOCK_UN)


def remove_prefix_runtime(profile: str, component_id: str) -> dict[str, Any]:
    _reject_root()
    clean, pfx, _ = _validate_prefix_safe(profile)
    spec = RUNTIME_CATALOG_MAP.get(component_id)
    if spec is None:
        raise CompatibilityError(f"Bilinmeyen runtime bileşeni: {component_id}")
    return {
        "action": "remove",
        "profile": clean,
        "prefix_path": str(pfx),
        "component_id": spec.component_id,
        "supported": False,
        "success": False,
        "reason": spec.uninstall_reason,
    }
