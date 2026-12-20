"""Read-only Steam/Proton discovery, game inventory, compatibility analysis, and safe launch planning."""

from __future__ import annotations

import os
from pathlib import Path
import re
import shlex
import shutil
from typing import Any

from .config import CompatibilityError
from .probe import VulkanProbeResult, probe_vulkan

APPID_RE = re.compile(r"^\d{1,10}$")
SHELL_META_RE = re.compile(r"[;|&$`><\n\r\x00]")
VDF_KV_RE = re.compile(r'^\s*"([^"]+)"\s+"([^"]*)"\s*$')


def _is_within(path: Path, root: Path) -> bool:
    try:
        path.resolve().relative_to(root.resolve())
        return True
    except ValueError:
        return False


def _reject_root() -> None:
    if hasattr(os, "geteuid") and os.geteuid() == 0:
        raise CompatibilityError("Steam/Proton işlemleri root yetkisiyle çalıştırılamaz.")


def _default_steam_candidates() -> list[Path]:
    home = Path.home()
    candidates: list[Path] = []
    env_root = os.environ.get("ZETHROPOL_STEAM_ROOT", "").strip()
    if env_root:
        candidates.append(Path(env_root))
    candidates.extend(
        [
            home / ".local" / "share" / "Steam",
            home / ".steam" / "steam",
            home / ".var" / "app" / "com.valvesoftware.Steam" / ".local" / "share" / "Steam",
        ]
    )
    return candidates


def _parse_vdf_flat_kv(path: Path) -> dict[str, str]:
    if not path.exists() or not path.is_file():
        return {}
    try:
        text = path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return {}
    out: dict[str, str] = {}
    for line in text.splitlines():
        m = VDF_KV_RE.match(line)
        if m:
            out[m.group(1).lower()] = m.group(2)
    return out


def _parse_library_folders(steam_root: Path) -> list[dict[str, Any]]:
    vdf_path = steam_root / "steamapps" / "libraryfolders.vdf"
    paths: list[Path] = [steam_root]
    if vdf_path.exists() and vdf_path.is_file():
        try:
            text = vdf_path.read_text(encoding="utf-8", errors="replace")
            for m in re.finditer(r'"path"\s+"([^"]+)"', text, re.IGNORECASE):
                raw_p = m.group(1).replace("\\\\", "/").strip()
                if raw_p and not SHELL_META_RE.search(raw_p):
                    p = Path(raw_p)
                    if p not in paths:
                        paths.append(p)
        except OSError:
            pass

    libraries: list[dict[str, Any]] = []
    seen: set[str] = set()
    for p in paths:
        try:
            resolved = str(p.resolve()) if p.exists() else str(p)
        except OSError:
            resolved = str(p)
        if resolved in seen:
            continue
        seen.add(resolved)
        accessible = p.exists() and p.is_dir() and os.access(p, os.R_OK)
        steamapps = p / "steamapps"
        libraries.append(
            {
                "path": str(p),
                "accessible": accessible,
                "has_steamapps": steamapps.exists() and steamapps.is_dir(),
            }
        )
    return libraries


def probe_steam(
    *,
    steam_roots: list[Path] | None = None,
    steam_bin: str | None = None,
) -> dict[str, Any]:
    binary = steam_bin if steam_bin is not None else (shutil.which("steam") or "")
    candidates = steam_roots if steam_roots is not None else _default_steam_candidates()

    detected_root: Path | None = None
    for cand in candidates:
        if cand.exists() and cand.is_dir() and os.access(cand, os.R_OK):
            detected_root = cand
            break

    if not binary and detected_root is None:
        return {
            "installed": False,
            "binary": "",
            "root_path": "",
            "accessible": False,
            "libraries": [],
            "status_message": "Steam sistemde kurulu veya yapılandırılmış değil.",
        }

    libraries = _parse_library_folders(detected_root) if detected_root else []
    accessible = bool(detected_root and os.access(detected_root, os.R_OK))
    msg = (
        f"Steam algılandı ({len(libraries)} kütüphane)."
        if detected_root
        else "Steam ikili dosyası bulundu ancak kullanıcı Steam dizini henüz oluşturulmamış."
    )
    return {
        "installed": True,
        "binary": binary,
        "root_path": str(detected_root) if detected_root else "",
        "accessible": accessible,
        "libraries": libraries,
        "status_message": msg,
    }


def discover_proton_versions(
    libraries: list[dict[str, Any]],
    steam_root: Path | None = None,
) -> list[dict[str, Any]]:
    versions: list[dict[str, Any]] = []
    seen_paths: set[str] = set()

    def inspect_dir(p: Path, source: str) -> None:
        if not p.exists() or not p.is_dir() or p.is_symlink():
            return
        key = str(p.resolve())
        if key in seen_paths:
            return
        seen_paths.add(key)
        proton_exec = p / "proton"
        valid = proton_exec.exists() and proton_exec.is_file() and _is_within(proton_exec, p)
        version_file = p / "version"
        ver_hint = ""
        if version_file.exists() and version_file.is_file() and _is_within(version_file, p):
            try:
                ver_hint = version_file.read_text(encoding="utf-8", errors="replace").strip().splitlines()[0]
            except (OSError, IndexError):
                ver_hint = ""
        name = p.name
        eff_source = source
        if "experimental" in name.lower():
            eff_source = "proton-experimental"
        elif "ge-proton" in name.lower():
            eff_source = "custom-ge"
        versions.append(
            {
                "name": name,
                "source": eff_source,
                "path": str(p),
                "version_hint": ver_hint or name,
                "valid": valid,
            }
        )

    for lib in libraries:
        if not lib.get("accessible"):
            continue
        common = Path(lib["path"]) / "steamapps" / "common"
        if common.exists() and common.is_dir():
            try:
                for child in sorted(common.iterdir()):
                    if child.is_dir() and "proton" in child.name.lower():
                        inspect_dir(child, "steam-official")
            except OSError:
                pass

    if steam_root is not None:
        compat_tools = steam_root / "compatibilitytools.d"
        if compat_tools.exists() and compat_tools.is_dir():
            try:
                for child in sorted(compat_tools.iterdir()):
                    if child.is_dir():
                        inspect_dir(child, "custom")
            except OSError:
                pass

    versions.sort(key=lambda v: v["name"].lower())
    return versions


def analyze_game_compatibility(
    game: dict[str, Any],
    proton_versions: list[dict[str, Any]],
    vulkan_info: VulkanProbeResult | None = None,
) -> dict[str, Any]:
    vk = vulkan_info or probe_vulkan()
    valid_protons = [p for p in proton_versions if p.get("valid")]
    notes: list[str] = []
    missing: list[str] = []

    if not game.get("installed"):
        missing.append("Oyun kurulum dizini diskte bulunamadı.")
    if not valid_protons:
        missing.append("Doğrulanmış Proton sürümü bulunamadı.")
    if not vk.available:
        missing.append("Vulkan desteği algılanamadı (DXVK/VKD3D için Vulkan gerekir).")
    elif not vk.hardware_vulkan_13:
        notes.append("Donanım Vulkan 1.3 algılanamadı; modern DX12/VKD3D oyunlarında sınırlama olabilir.")

    if not game.get("compatdata_exists"):
        notes.append("CompatData (Proton prefix) henüz oluşturulmamış; ilk başlatmada Steam tarafından oluşturulur.")

    notes.append("Anti-cheat durumu otomatik doğrulanamaz; çekirdek seviyesi anti-cheat içeren oyunlar çalışmayabilir.")

    if missing:
        verdict = "blocked"
        verdict_label = "Eksik Gereksinim"
    else:
        verdict = "uncertain"
        verdict_label = "Doğrulama Gerekli (Proton Hazır)"

    return {
        "verdict": verdict,
        "verdict_label": verdict_label,
        "vulkan_ready": bool(vk.available),
        "vulkan_1_3": bool(vk.hardware_vulkan_13),
        "dxvk_vkd3d_note": "DXVK/VKD3D Proton ile birlikte gelir; Vulkan 1.3+ donanım önerilir.",
        "arch_note": "32-bit ve 64-bit Windows kütüphaneleri Proton çalışma zamanı içinde yönetilir.",
        "anticheat_note": "Çekirdek seviyesi anti-cheat atlatma desteklenmez ve yapılmaz.",
        "missing_requirements": missing,
        "notes": notes,
    }


KNOWN_PROTON_APPIDS: frozenset[str] = frozenset(
    {
        "858280",   # Proton 3.7
        "961940",   # Proton 3.16
        "1054830",  # Proton 4.2
        "1113280",  # Proton 4.11
        "1245040",  # Proton 5.0
        "1420170",  # Proton 5.13
        "1493710",  # Proton Experimental
        "1580130",  # Proton 6.3
        "1887720",  # Proton 7.0
        "2180100",  # Proton Hotfix
        "2348590",  # Proton 8.0
        "2805730",  # Proton 9.0
        "3658110",  # Proton 10.0
    }
)
KNOWN_RUNTIME_APPIDS: frozenset[str] = frozenset(
    {
        "228980",   # Steamworks Common Redistributables
        "1070560",  # Steam Linux Runtime 1.0 (scout)
        "1391110",  # Steam Linux Runtime 2.0 (soldier)
        "1628350",  # Steam Linux Runtime 3.0 (sniper)
        "4183110",  # Steam Linux Runtime 4.0
    }
)
PROTON_TOOL_NAME_RE = re.compile(
    r"^(proton(\s+-|\s+\d|\s+experimental|\s+hotfix|\s+next|$)|ge-proton\b)",
    re.IGNORECASE,
)


def classify_steam_app(
    appid: str,
    name: str,
    installdir: str,
    game_dir: Path | None = None,
) -> tuple[str, str]:
    clean_id = appid.strip()
    nl = name.strip().lower()
    il = installdir.strip().lower()
    if clean_id in KNOWN_PROTON_APPIDS:
        return "compatibility_tool", "Uyumluluk Aracı"
    if game_dir is not None and game_dir.exists() and game_dir.is_dir():
        if (game_dir / "proton").is_file() or (game_dir / "compatibilitytool.vdf").is_file():
            return "compatibility_tool", "Uyumluluk Aracı"
    if PROTON_TOOL_NAME_RE.match(nl) or PROTON_TOOL_NAME_RE.match(il):
        return "compatibility_tool", "Uyumluluk Aracı"
    if (
        clean_id in KNOWN_RUNTIME_APPIDS
        or nl.startswith("steam linux runtime")
        or il.startswith("steamlinuxruntime")
        or nl == "steamworks common redistributables"
        or il == "steamworks shared"
    ):
        return "runtime_component", "Çalışma Zamanı Bileşeni"
    return "game", "Oyun"


def scan_steam_games(
    libraries: list[dict[str, Any]],
    proton_versions: list[dict[str, Any]],
    vulkan_info: VulkanProbeResult | None = None,
) -> dict[str, Any]:
    games: list[dict[str, Any]] = []
    skipped_manifests = 0
    seen_appids: set[str] = set()

    for lib in libraries:
        if not lib.get("accessible"):
            continue
        lib_path = Path(lib["path"])
        steamapps = lib_path / "steamapps"
        if not steamapps.exists() or not steamapps.is_dir():
            continue
        try:
            acf_files = sorted(steamapps.glob("appmanifest_*.acf"))
        except OSError:
            continue

        for acf in acf_files:
            if acf.is_symlink() or not _is_within(acf, steamapps):
                skipped_manifests += 1
                continue
            kv = _parse_vdf_flat_kv(acf)
            appid = kv.get("appid", "").strip()
            name = kv.get("name", "").strip()
            installdir = kv.get("installdir", "").strip()
            if not APPID_RE.match(appid) or not name or not installdir or ".." in installdir or "/" in installdir or "\\" in installdir:
                skipped_manifests += 1
                continue
            if appid in seen_appids:
                continue
            seen_appids.add(appid)

            game_dir = steamapps / "common" / installdir
            installed = game_dir.exists() and game_dir.is_dir() and _is_within(game_dir, steamapps)
            compat_dir = steamapps / "compatdata" / appid
            compat_exists = compat_dir.exists() and compat_dir.is_dir() and _is_within(compat_dir, steamapps)

            cat_id, cat_label = classify_steam_app(appid, name, installdir, game_dir=game_dir if installed else None)
            entry: dict[str, Any] = {
                "appid": appid,
                "name": name,
                "category": cat_id,
                "category_label": cat_label,
                "install_dir": str(game_dir),
                "installed": installed,
                "library_path": str(lib_path),
                "compatdata_path": str(compat_dir),
                "compatdata_exists": compat_exists,
                "proton_hint": proton_versions[0]["name"] if proton_versions else "Belirlenemedi",
            }
            entry["compatibility"] = analyze_game_compatibility(entry, proton_versions, vulkan_info=vulkan_info)
            games.append(entry)

    games.sort(key=lambda g: g["name"].lower())
    real_games = [g for g in games if g["category"] == "game"]
    compat_tools = [g for g in games if g["category"] == "compatibility_tool"]
    runtime_comps = [g for g in games if g["category"] == "runtime_component"]
    return {
        "count": len(games),
        "skipped_manifests": skipped_manifests,
        "games": games,
        "real_games": real_games,
        "compatibility_tools": compat_tools,
        "runtime_components": runtime_comps,
        "real_game_count": len(real_games),
        "compatibility_tool_count": len(compat_tools),
        "runtime_component_count": len(runtime_comps),
    }


def get_steam_status(
    *,
    steam_roots: list[Path] | None = None,
    steam_bin: str | None = None,
    vulkan_info: VulkanProbeResult | None = None,
) -> dict[str, Any]:
    steam = probe_steam(steam_roots=steam_roots, steam_bin=steam_bin)
    root_path = Path(steam["root_path"]) if steam["root_path"] else None
    protons = discover_proton_versions(steam["libraries"], steam_root=root_path) if steam["installed"] else []
    inv = scan_steam_games(steam["libraries"], protons, vulkan_info=vulkan_info) if steam["installed"] else {
        "count": 0,
        "skipped_manifests": 0,
        "games": [],
        "real_games": [],
        "compatibility_tools": [],
        "runtime_components": [],
        "real_game_count": 0,
        "compatibility_tool_count": 0,
        "runtime_component_count": 0,
    }
    from .proton import list_proton_installations, parse_compat_tool_mapping

    proton_inv = list_proton_installations(steam_roots=steam_roots, steam_bin=steam_bin) if steam["installed"] else {
        "versions": [],
    }
    enriched_protons = proton_inv["versions"]
    mapping_info = (
        parse_compat_tool_mapping(
            steam_roots=steam_roots,
            steam_bin=steam_bin,
            proton_versions=enriched_protons,
            games=inv["real_games"],
        )
        if steam["installed"]
        else {
            "config_vdf_path": "",
            "available": False,
            "parse_error": "",
            "default_tool": None,
            "mappings": [],
            "mapping_count": 0,
            "missing_count": 0,
        }
    )
    return {
        "steam": steam,
        "proton_versions": enriched_protons,
        "games": inv["games"],
        "real_games": inv["real_games"],
        "compatibility_tools": inv["compatibility_tools"],
        "runtime_components": inv["runtime_components"],
        "game_count": inv["count"],
        "real_game_count": inv["real_game_count"],
        "compatibility_tool_count": inv["compatibility_tool_count"],
        "runtime_component_count": inv["runtime_component_count"],
        "skipped_manifests": inv["skipped_manifests"],
        "compat_tool_mapping": mapping_info,
    }


def build_steam_launch_plan(
    appid: str,
    *,
    proton_name: str = "",
    extra_args: str = "",
    steam_roots: list[Path] | None = None,
    steam_bin: str | None = None,
    vulkan_info: VulkanProbeResult | None = None,
) -> dict[str, Any]:
    _reject_root()
    clean_id = appid.strip()
    if not APPID_RE.match(clean_id):
        raise CompatibilityError(f"Geçersiz Steam AppID: '{appid}'")
    if extra_args and SHELL_META_RE.search(extra_args):
        raise CompatibilityError("Güvenlik engeli: başlatma parametreleri yasaklı kabuk karakterleri içeriyor.")

    parsed_extra: list[str] = []
    if extra_args.strip():
        try:
            parsed_extra = shlex.split(extra_args)
        except ValueError as exc:
            raise CompatibilityError(f"Başlatma parametreleri ayrıştırılamadı: {exc}") from exc
        for tok in parsed_extra:
            if ".." in tok or SHELL_META_RE.search(tok):
                raise CompatibilityError(f"Güvenlik engeli: güvensiz başlatma parametresi ({tok}).")

    status = get_steam_status(steam_roots=steam_roots, steam_bin=steam_bin, vulkan_info=vulkan_info)
    if not status["steam"]["installed"]:
        raise CompatibilityError("Steam kurulu değil; başlatma planı oluşturulamaz.")

    target_game = next((g for g in status["games"] if g["appid"] == clean_id), None)
    if target_game is None:
        raise CompatibilityError(f"AppID {clean_id} Steam kütüphanelerinde bulunamadı.")
    if not target_game["installed"]:
        raise CompatibilityError(f"'{target_game['name']}' kurulum dizini diskte mevcut değil.")

    selected_proton = None
    if proton_name.strip():
        selected_proton = next(
            (p for p in status["proton_versions"] if p["name"] == proton_name.strip() and p["valid"]),
            None,
        )
        if selected_proton is None:
            raise CompatibilityError(f"Seçilen Proton sürümü bulunamadı veya geçersiz: '{proton_name}'")
    elif status["proton_versions"]:
        selected_proton = next((p for p in status["proton_versions"] if p["valid"]), None)

    steam_exec = status["steam"]["binary"] or "steam"
    command = [steam_exec, "-applaunch", clean_id, *parsed_extra]

    return {
        "dry_run": True,
        "requires_confirmation": True,
        "appid": clean_id,
        "game_name": target_game["name"],
        "library_path": target_game["library_path"],
        "compatdata_path": target_game["compatdata_path"],
        "proton": selected_proton,
        "command": command,
        "compatibility": target_game["compatibility"],
    }
