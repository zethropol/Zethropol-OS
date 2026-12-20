"""Stage E: Guided Windows EXE/MSI installer manager with pre-install analysis and post-install verification."""

from __future__ import annotations

from datetime import datetime, timezone
import os
from pathlib import Path
import re
from typing import Any, Callable

from .config import (
    CompatibilityError,
    TEMPLATES,
    load_profile_metadata,
    prefix_dir,
    validate_profile_name,
)
from .inventory import list_installed_apps
from .prefix import init_prefix
from .probe import probe_bwrap, probe_translation_layers, probe_vulkan, probe_wine
from .runner import build_launch_plan, execute_launch_plan
from .runtime import get_prefix_runtime_status

SUPPORTED_INSTALLER_EXTS = (".exe", ".msi")
SHELL_META_RE = re.compile(r"[;|&$`><\n\r\x00]")
InstallRunner = Callable[[Any], int]


def _reject_root() -> None:
    if hasattr(os, "geteuid") and os.geteuid() == 0:
        raise CompatibilityError("Windows kurulum işlemleri root yetkisiyle çalıştırılamaz.")


def inspect_installer_file(file_path: str | Path) -> dict[str, Any]:
    raw = str(file_path).strip()
    if not raw or SHELL_META_RE.search(raw) or ".." in Path(raw).parts:
        raise CompatibilityError(f"Geçersiz veya güvensiz kurulum dosyası yolu: '{file_path}'")
    p = Path(raw).expanduser()
    if p.is_symlink():
        raise CompatibilityError("Güvenlik engeli: kurulum dosyası sembolik bağlantı olamaz.")
    if not p.exists() or not p.is_file():
        raise CompatibilityError(f"Kurulum dosyası bulunamadı: {p}")
    if not os.access(p, os.R_OK):
        raise CompatibilityError(f"Kurulum dosyası okunamıyor: {p}")
    ext = p.suffix.lower()
    if ext not in SUPPORTED_INSTALLER_EXTS:
        raise CompatibilityError(f"Desteklenmeyen dosya türü: '{ext}'. Yalnızca .exe ve .msi desteklenir.")
    st = p.stat()
    return {
        "path": str(p.resolve()),
        "name": p.name,
        "kind": "msi" if ext == ".msi" else "exe",
        "size_bytes": st.st_size,
        "readable": True,
    }


def build_install_plan(
    file_path: str | Path,
    profile: str,
    *,
    renderer: str | None = None,
    sandbox: bool | None = None,
    create_prefix: bool = False,
    template: str = "default-win64",
) -> dict[str, Any]:
    info = inspect_installer_file(file_path)
    clean = validate_profile_name(profile)
    if template not in TEMPLATES:
        raise CompatibilityError(f"Desteklenmeyen prefix şablonu: '{template}'")

    pfx = prefix_dir(clean)
    prefix_exists = pfx.exists() and pfx.is_dir()
    if not prefix_exists and not create_prefix:
        raise CompatibilityError(f"Hedef prefix bulunamadı: {clean}")

    w_info = probe_wine()
    vk_info = probe_vulkan()
    layers = probe_translation_layers()
    bwrap_path = probe_bwrap()

    if prefix_exists:
        meta = load_profile_metadata(pfx)
        effective_arch = meta.effective_arch
        rt_status = get_prefix_runtime_status(clean, wine_info=w_info)
        launch_plan_dict = build_launch_plan(
            target_path=Path(info["path"]),
            profile=clean,
            renderer_override=renderer,
            sandbox_override=sandbox,
        ).to_dict()
        missing_runtimes = [
            c["id"] for c in rt_status["components"] if c["status"] == "not_installed" and c["supported"]
        ]
        unsupported_runtimes = [
            {"id": c["id"], "reason": c["reason"], "removable": False}
            for c in rt_status["components"]
            if c["status"] == "unsupported"
        ]
        runtime_components = rt_status["components"]
    else:
        effective_arch = "win64" if template == "default-win64" else ("wow64" if w_info.mode == "wow64" else "win32")
        launch_plan_dict = {
            "profile": clean,
            "prefix_path": str(pfx),
            "target_path": info["path"],
            "sandbox_enabled": True if sandbox is None else bool(sandbox),
            "bwrap_path": bwrap_path or "",
            "note": "Yeni prefix kurulum onayı sonrasında oluşturulacaktır.",
        }
        missing_runtimes = ["vcrun2022", "corefonts", "d3dx9", "directplay"]
        unsupported_runtimes = [
            {
                "id": "dotnet48",
                "reason": "Wine 11 WoW64 ortamında dotnet48 desteklenmez.",
                "removable": False,
            }
        ]
        runtime_components = []

    known_blockers: list[str] = []
    if not w_info.binary:
        known_blockers.append("Sistemde geçerli Wine kurulumu bulunamadı.")
    if not vk_info.available:
        known_blockers.append("Donanım Vulkan desteği algılanamadı; DXVK/VKD3D gerektiren uygulamalar sınırlı çalışabilir.")
    if unsupported_runtimes:
        known_blockers.append("dotnet48 gibi uyumsuz runtime bileşenleri Wine 11 WoW64 ortamında güvenlik nedeniyle engellidir.")

    unverifiable_requirements = [
        "Kurulum dosyasının kesin runtime/DLL bağımlılıkları statik analizle garanti edilemez.",
        "Uygulamanın anti-cheat, çekirdek sürücüsü veya DRM gereksinimleri kurulum öncesi kesin doğrulanamaz.",
    ]

    notes = [
        "Analiz sonucu kesin değildir; kurulum öncesi tespitler mevcut sistem durumuna dayalı ön incelemedir.",
        "Kurulum yalnızca kullanıcı açıkça onayladığında ve seçili prefix içinde bwrap izolasyonuyla çalıştırılır.",
        "Başarısız kurulumda prefix otomatik silinmez, sıfırlanmaz veya kullanıcı verileri geri alınmaz.",
    ]

    return {
        "requires_confirmation": True,
        "analysis_certainty": "uncertain",
        "installer": info,
        "profile": clean,
        "prefix_exists": prefix_exists,
        "create_prefix": bool(create_prefix and not prefix_exists),
        "template": template,
        "prefix_path": str(pfx),
        "effective_arch": effective_arch,
        "wine_version": w_info.version,
        "wine_mode": w_info.mode,
        "vulkan_ready": vk_info.available,
        "vulkan_1_3": vk_info.hardware_vulkan_13,
        "dxvk_available": layers.dxvk_available,
        "vkd3d_available": layers.vkd3d_available,
        "bwrap_available": bool(bwrap_path),
        "runtime_components": runtime_components,
        "missing_optional_runtimes": missing_runtimes,
        "unsupported_runtimes": unsupported_runtimes,
        "known_blockers": known_blockers,
        "unverifiable_requirements": unverifiable_requirements,
        "launch_plan": launch_plan_dict,
        "notes": notes,
    }


def _write_install_log(pfx: Path, lines: list[str]) -> str:
    log_dir = pfx / "zethropol-logs"
    try:
        log_dir.mkdir(parents=True, exist_ok=True)
        stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
        log_path = log_dir / f"install-{stamp}.log"
        log_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
        return str(log_path)
    except OSError:
        return ""


def execute_install(
    file_path: str | Path,
    profile: str,
    *,
    confirm: bool = False,
    renderer: str | None = None,
    sandbox: bool | None = None,
    create_prefix: bool = False,
    template: str = "default-win64",
    runner_fn: InstallRunner | None = None,
) -> dict[str, Any]:
    _reject_root()
    if not confirm:
        raise CompatibilityError("Windows kurulumu başlatmak için açık kullanıcı onayı (--yes) gereklidir.")

    plan = build_install_plan(
        file_path,
        profile,
        renderer=renderer,
        sandbox=sandbox,
        create_prefix=create_prefix,
        template=template,
    )
    clean = plan["profile"]
    pfx = prefix_dir(clean)

    if plan["create_prefix"] and not pfx.exists():
        init_prefix(profile=clean, template=template, renderer=renderer or "auto", sandbox=sandbox)

    before_inv = list_installed_apps(clean)
    before_ids = {a["id"] for a in before_inv["apps"]}

    started_at = datetime.now(timezone.utc).replace(microsecond=0).isoformat()
    launch_plan_obj = build_launch_plan(
        target_path=Path(plan["installer"]["path"]),
        profile=clean,
        renderer_override=renderer,
        sandbox_override=sandbox,
    )

    log_lines = [
        f"[{started_at}] Zethropol Windows Kurulum Yöneticisi",
        f"Dosya: {plan['installer']['path']} ({plan['installer']['kind']}, {plan['installer']['size_bytes']} bayt)",
        f"Prefix: {clean} ({plan['prefix_path']})",
        f"Komut: {' '.join(launch_plan_obj.command)}",
    ]

    exec_fn = runner_fn or execute_launch_plan
    try:
        rc = int(exec_fn(launch_plan_obj))
        status = "succeeded" if rc == 0 else "failed"
        error = "" if rc == 0 else f"Kurulum çıkış kodu: {rc}"
    except KeyboardInterrupt:
        rc = 130
        status = "cancelled"
        error = "Kurulum kullanıcı tarafından iptal edildi."
    except Exception as exc:
        rc = 1
        status = "failed"
        error = str(exc)

    finished_at = datetime.now(timezone.utc).replace(microsecond=0).isoformat()
    log_lines.append(f"[{finished_at}] Durum: {status} (exit_code={rc})")
    if error:
        log_lines.append(f"Hata: {error}")
    log_path = _write_install_log(pfx, log_lines)

    after_inv = list_installed_apps(clean)
    new_apps = [a for a in after_inv["apps"] if a["id"] not in before_ids]

    return {
        "profile": clean,
        "prefix_path": plan["prefix_path"],
        "installer": plan["installer"],
        "started_at": started_at,
        "finished_at": finished_at,
        "exit_code": rc,
        "status": status,
        "success": status == "succeeded",
        "error": error,
        "log_path": log_path,
        "rollback_performed": False,
        "prefix_preserved": True,
        "new_apps": new_apps,
        "inventory": after_inv,
    }
