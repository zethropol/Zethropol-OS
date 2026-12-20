"""Stage F: Proton / GE-Proton version manager and read-only Steam CompatToolMapping analyzer."""

from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import tarfile
import tempfile
from typing import Any, Callable
import urllib.error
import urllib.request

from .config import CompatibilityError
from .steam import _is_within, _reject_root, discover_proton_versions, probe_steam

GE_PROTON_RELEASES_URL = "https://api.github.com/repos/GloriousEggroll/proton-ge-custom/releases"
SAFE_TAG_RE = re.compile(r"^[A-Za-z0-9._-]{1,80}$")
APPID_RE = re.compile(r"^\d{1,10}$")

HttpBytesFetcher = Callable[[str], bytes]


def _default_https_fetch(url: str) -> bytes:
    if not url.startswith("https://"):
        raise CompatibilityError(f"Güvenlik engeli: yalnızca HTTPS bağlantılara izin verilir ({url}).")
    req = urllib.request.Request(
        url,
        headers={
            "User-Agent": "Zethropol-OS-Compatibility/0.1",
            "Accept": "application/vnd.github+json",
        },
    )
    try:
        with urllib.request.urlopen(req, timeout=30) as resp:
            return resp.read()
    except (urllib.error.URLError, TimeoutError, OSError) as exc:
        raise CompatibilityError(f"Upstream indirilemedi ({url}): {exc}") from exc


def _read_compat_tool_internal_name(tool_dir: Path) -> str:
    vdf = tool_dir / "compatibilitytool.vdf"
    if not vdf.exists() or not vdf.is_file() or vdf.is_symlink() or not _is_within(vdf, tool_dir):
        return ""
    try:
        text = vdf.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""
    m = re.search(r'"compat_tools"\s*\{\s*"([^"]+)"', text, re.IGNORECASE)
    return m.group(1).strip() if m else ""


def list_proton_installations(
    *,
    steam_roots: list[Path] | None = None,
    steam_bin: str | None = None,
) -> dict[str, Any]:
    steam = probe_steam(steam_roots=steam_roots, steam_bin=steam_bin)
    root_path = Path(steam["root_path"]) if steam["root_path"] else None
    raw_versions = discover_proton_versions(steam["libraries"], steam_root=root_path) if steam["installed"] else []

    compat_tools_dir = (root_path / "compatibilitytools.d") if root_path else None
    enriched: list[dict[str, Any]] = []
    for v in raw_versions:
        p = Path(v["path"])
        internal_name = _read_compat_tool_internal_name(p)
        in_compat_d = bool(compat_tools_dir and _is_within(p, compat_tools_dir))
        removable = bool(in_compat_d and v["source"] == "custom-ge")
        item = dict(v)
        item["internal_name"] = internal_name or v["name"]
        item["removable"] = removable
        item["in_compatibilitytools_d"] = in_compat_d
        enriched.append(item)

    return {
        "steam": steam,
        "compatibilitytools_dir": str(compat_tools_dir) if compat_tools_dir else "",
        "versions": enriched,
        "count": len(enriched),
        "valid_count": sum(1 for v in enriched if v["valid"]),
    }


def _tokenize_vdf(text: str) -> list[str]:
    tokens: list[str] = []
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        if ch.isspace():
            i += 1
            continue
        if ch == "/" and i + 1 < n and text[i + 1] == "/":
            nl = text.find("\n", i)
            i = n if nl == -1 else nl + 1
            continue
        if ch in ("{", "}"):
            tokens.append(ch)
            i += 1
            continue
        if ch == '"':
            i += 1
            buf: list[str] = []
            while i < n:
                c = text[i]
                if c == "\\" and i + 1 < n:
                    buf.append(text[i + 1])
                    i += 2
                    continue
                if c == '"':
                    i += 1
                    break
                buf.append(c)
                i += 1
            tokens.append("".join(buf))
            continue
        # Unquoted token fallback (tolerant)
        start = i
        while i < n and not text[i].isspace() and text[i] not in ('{', '}', '"'):
            i += 1
        tokens.append(text[start:i])
    return tokens


def _parse_vdf_block(tokens: list[str], idx: int) -> tuple[dict[str, Any], int]:
    out: dict[str, Any] = {}
    n = len(tokens)
    while idx < n:
        tok = tokens[idx]
        if tok == "}":
            return out, idx + 1
        if tok == "{":
            idx += 1
            continue
        key = tok
        idx += 1
        if idx >= n:
            break
        if tokens[idx] == "{":
            sub, idx = _parse_vdf_block(tokens, idx + 1)
            out[key] = sub
        elif tokens[idx] == "}":
            break
        else:
            out[key] = tokens[idx]
            idx += 1
    return out, idx


def _find_compat_tool_mapping_dict(node: Any) -> dict[str, Any] | None:
    if not isinstance(node, dict):
        return None
    for k, v in node.items():
        if k.lower() == "compattoolmapping" and isinstance(v, dict):
            return v
        if isinstance(v, dict):
            found = _find_compat_tool_mapping_dict(v)
            if found is not None:
                return found
    return None


def parse_compat_tool_mapping(
    *,
    steam_roots: list[Path] | None = None,
    steam_bin: str | None = None,
    proton_versions: list[dict[str, Any]] | None = None,
    games: list[dict[str, Any]] | None = None,
) -> dict[str, Any]:
    """Read-only parser for Steam config/config.vdf CompatToolMapping."""
    steam = probe_steam(steam_roots=steam_roots, steam_bin=steam_bin)
    root_path = Path(steam["root_path"]) if steam["root_path"] else None
    config_vdf = (root_path / "config" / "config.vdf") if root_path else None

    if proton_versions is None:
        proton_versions = list_proton_installations(steam_roots=steam_roots, steam_bin=steam_bin)["versions"]

    # Build lookup index by both folder name and internal VDF name (case-insensitive)
    tool_index: dict[str, dict[str, Any]] = {}
    for v in proton_versions:
        tool_index[v["name"].lower()] = v
        iname = v.get("internal_name", "")
        if iname:
            tool_index[iname.lower()] = v
        # Official Steam internal names like proton_experimental / proton_9
        norm = re.sub(r"[^a-z0-9]+", "_", v["name"].lower()).strip("_")
        if norm:
            tool_index[norm] = v

    game_names: dict[str, str] = {}
    if games:
        for g in games:
            game_names[str(g.get("appid", ""))] = str(g.get("name", ""))

    if config_vdf is None or not config_vdf.exists() or not config_vdf.is_file():
        return {
            "config_vdf_path": str(config_vdf) if config_vdf else "",
            "available": False,
            "parse_error": "",
            "default_tool": None,
            "mappings": [],
            "mapping_count": 0,
            "missing_count": 0,
        }

    if config_vdf.is_symlink() or (root_path and not _is_within(config_vdf, root_path)):
        return {
            "config_vdf_path": str(config_vdf),
            "available": False,
            "parse_error": "Güvenlik engeli: config.vdf sembolik bağlantı veya Steam dizini dışında.",
            "default_tool": None,
            "mappings": [],
            "mapping_count": 0,
            "missing_count": 0,
        }

    try:
        raw_text = config_vdf.read_text(encoding="utf-8", errors="replace")
        tokens = _tokenize_vdf(raw_text)
        tree, _ = _parse_vdf_block(tokens, 0)
        mapping_block = _find_compat_tool_mapping_dict(tree)
    except Exception as exc:
        return {
            "config_vdf_path": str(config_vdf),
            "available": False,
            "parse_error": f"config.vdf ayrıştırılamadı: {exc}",
            "default_tool": None,
            "mappings": [],
            "mapping_count": 0,
            "missing_count": 0,
        }

    if not mapping_block:
        return {
            "config_vdf_path": str(config_vdf),
            "available": True,
            "parse_error": "",
            "default_tool": None,
            "mappings": [],
            "mapping_count": 0,
            "missing_count": 0,
        }

    default_tool: dict[str, Any] | None = None
    mappings: list[dict[str, Any]] = []

    for appid_key, entry in sorted(mapping_block.items()):
        if not isinstance(entry, dict):
            continue
        tool_name = str(entry.get("name", "")).strip()
        if not tool_name:
            continue
        matched = tool_index.get(tool_name.lower())
        tool_available = bool(matched and matched.get("valid"))
        warning = ""
        if matched is None:
            warning = f"Atanmış Proton aracı ('{tool_name}') kurulu envanterde bulunamadı."
        elif not matched.get("valid"):
            warning = f"Atanmış Proton aracı ('{tool_name}') bozuk veya eksik."

        record: dict[str, Any] = {
            "appid": str(appid_key),
            "game_name": game_names.get(str(appid_key), f"AppID {appid_key}"),
            "tool_name": tool_name,
            "matched_proton": matched["name"] if matched else "",
            "tool_available": tool_available,
            "source": "steam_default" if str(appid_key) == "0" else "game_override",
            "priority": str(entry.get("priority", "")),
            "warning": warning,
        }
        if str(appid_key) == "0":
            default_tool = record
        elif APPID_RE.match(str(appid_key)):
            mappings.append(record)

    return {
        "config_vdf_path": str(config_vdf),
        "available": True,
        "parse_error": "",
        "default_tool": default_tool,
        "mappings": mappings,
        "mapping_count": len(mappings),
        "missing_count": sum(1 for m in mappings if not m["tool_available"]),
    }


def fetch_ge_proton_releases(
    *,
    limit: int = 10,
    fetcher: HttpBytesFetcher | None = None,
) -> list[dict[str, Any]]:
    fetch_fn = fetcher or _default_https_fetch
    raw = fetch_fn(f"{GE_PROTON_RELEASES_URL}?per_page={max(1, min(limit, 25))}")
    try:
        data = json.loads(raw.decode("utf-8", errors="replace"))
    except json.JSONDecodeError as exc:
        raise CompatibilityError(f"GE-Proton sürüm listesi JSON olarak ayrıştırılamadı: {exc}") from exc

    if not isinstance(data, list):
        raise CompatibilityError("GE-Proton sürüm listesi beklenmeyen biçimde döndü.")

    releases: list[dict[str, Any]] = []
    for rel in data:
        if not isinstance(rel, dict):
            continue
        tag = str(rel.get("tag_name", "")).strip()
        if not SAFE_TAG_RE.match(tag):
            continue
        assets = rel.get("assets", [])
        if not isinstance(assets, list):
            continue
        tar_asset = None
        sha256_asset = None
        sha512_asset = None
        for a in assets:
            if not isinstance(a, dict):
                continue
            aname = str(a.get("name", ""))
            url = str(a.get("browser_download_url", ""))
            if not url.startswith("https://"):
                continue
            if aname.endswith(".tar.gz"):
                tar_asset = a
            elif aname.endswith(".sha256sum"):
                sha256_asset = a
            elif aname.endswith(".sha512sum"):
                sha512_asset = a
        if tar_asset is None:
            continue
        checksum_algo = "sha256" if sha256_asset else ("sha512" if sha512_asset else "none")
        checksum_url = (
            str(sha256_asset["browser_download_url"])
            if sha256_asset
            else (str(sha512_asset["browser_download_url"]) if sha512_asset else "")
        )
        releases.append(
            {
                "tag": tag,
                "name": str(rel.get("name") or tag),
                "published_at": str(rel.get("published_at", "")),
                "archive_name": str(tar_asset["name"]),
                "archive_url": str(tar_asset["browser_download_url"]),
                "size_bytes": int(tar_asset.get("size") or 0),
                "checksum_algo": checksum_algo,
                "checksum_url": checksum_url,
            }
        )
    return releases


def _parse_checksum_file(text: str, archive_name: str) -> str:
    for line in text.splitlines():
        parts = line.strip().split()
        if not parts:
            continue
        digest = parts[0].strip().lower()
        if len(parts) == 1:
            return digest
        fname = parts[-1].lstrip("*").strip()
        if fname == archive_name or Path(fname).name == archive_name:
            return digest
    return ""


def _safe_extract_tar_gz(archive_path: Path, dest_dir: Path) -> None:
    dest_resolved = dest_dir.resolve()
    try:
        with tarfile.open(archive_path, mode="r:gz") as tf:
            members = tf.getmembers()
            for m in members:
                if m.name.startswith("/") or "\\" in m.name or ".." in Path(m.name).parts:
                    raise CompatibilityError(f"Güvenlik engeli: arşivde güvensiz yol tespit edildi ({m.name}).")
                if m.isdev() or m.isfifo():
                    raise CompatibilityError(f"Güvenlik engeli: arşivde desteklenmeyen özel dosya ({m.name}).")
                target = (dest_resolved / m.name).resolve()
                if not _is_within(target, dest_resolved):
                    raise CompatibilityError(f"Güvenlik engeli: arşiv hedef dizin dışına yazmaya çalışıyor ({m.name}).")
                if m.issym() or m.islnk():
                    link_target = Path(m.linkname)
                    if link_target.is_absolute():
                        raise CompatibilityError(f"Güvenlik engeli: arşivde mutlak sembolik bağlantı ({m.name}).")
                    resolved_link = (target.parent / link_target).resolve()
                    if not _is_within(resolved_link, dest_resolved):
                        raise CompatibilityError(
                            f"Güvenlik engeli: arşivdeki sembolik bağlantı hedef dizin dışına çıkıyor ({m.name})."
                        )
            tf.extractall(path=dest_resolved)
    except tarfile.TarError as exc:
        raise CompatibilityError(f"Arşiv bozuk veya açılamadı: {exc}") from exc


def install_ge_proton(
    tag: str,
    *,
    confirm: bool = False,
    allow_unverified_checksum: bool = False,
    steam_roots: list[Path] | None = None,
    steam_bin: str | None = None,
    fetcher: HttpBytesFetcher | None = None,
) -> dict[str, Any]:
    _reject_root()
    if not confirm:
        raise CompatibilityError("GE-Proton indirmek ve kurmak için açık kullanıcı onayı (--yes) gereklidir.")
    clean_tag = tag.strip()
    if not SAFE_TAG_RE.match(clean_tag):
        raise CompatibilityError(f"Geçersiz GE-Proton sürüm etiketi: '{tag}'")

    steam = probe_steam(steam_roots=steam_roots, steam_bin=steam_bin)
    if not steam["installed"] or not steam["root_path"]:
        raise CompatibilityError("Steam kurulu değil veya kullanıcı Steam dizini bulunamadı.")

    compat_dir = Path(steam["root_path"]) / "compatibilitytools.d"
    compat_dir.mkdir(parents=True, exist_ok=True)
    final_dir = compat_dir / clean_tag
    if final_dir.exists():
        raise CompatibilityError(f"'{clean_tag}' zaten kurulu ({final_dir}).")

    lock_path = compat_dir / f".zethropol-lock-{clean_tag}"
    try:
        fd = os.open(str(lock_path), os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
        os.close(fd)
    except FileExistsError as exc:
        raise CompatibilityError(f"'{clean_tag}' için devam eden başka bir indirme/kurulum işlemi var.") from exc

    staging_dir = Path(tempfile.mkdtemp(prefix=f".zethropol-staging-{clean_tag}-", dir=str(compat_dir)))
    fetch_fn = fetcher or _default_https_fetch
    try:
        releases = fetch_ge_proton_releases(limit=25, fetcher=fetch_fn)
        rel = next((r for r in releases if r["tag"] == clean_tag), None)
        if rel is None:
            raise CompatibilityError(f"Upstream GE-Proton sürümü bulunamadı: '{clean_tag}'")

        archive_bytes = fetch_fn(rel["archive_url"])
        archive_path = staging_dir / rel["archive_name"]
        archive_path.write_bytes(archive_bytes)

        checksum_status = "unverified"
        expected_digest = ""
        actual_digest = ""
        if rel["checksum_url"] and rel["checksum_algo"] in ("sha256", "sha512"):
            cs_bytes = fetch_fn(rel["checksum_url"])
            expected_digest = _parse_checksum_file(cs_bytes.decode("utf-8", errors="replace"), rel["archive_name"])
            if not expected_digest:
                raise CompatibilityError("Upstream checksum dosyası geçerli özet içermiyor.")
            h = hashlib.sha256() if rel["checksum_algo"] == "sha256" else hashlib.sha512()
            h.update(archive_bytes)
            actual_digest = h.hexdigest().lower()
            if actual_digest != expected_digest:
                raise CompatibilityError(
                    f"Checksum uyuşmazlığı ({rel['checksum_algo']}): beklenen {expected_digest[:16]}..., "
                    f"hesaplanan {actual_digest[:16]}..."
                )
            checksum_status = f"verified_{rel['checksum_algo']}"
        elif not allow_unverified_checksum:
            raise CompatibilityError(
                "Güvenlik politikası: upstream tarafından güvenilir checksum yayımlanmamış; doğrulamasız kurulum reddedildi."
            )

        extract_root = staging_dir / "extracted"
        extract_root.mkdir(parents=True, exist_ok=True)
        _safe_extract_tar_gz(archive_path, extract_root)

        # Locate extracted GE-Proton root directory
        candidates = [c for c in extract_root.iterdir() if c.is_dir()]
        if len(candidates) == 1 and (candidates[0] / "proton").is_file():
            extracted_tool = candidates[0]
        elif (extract_root / "proton").is_file():
            extracted_tool = extract_root
        else:
            raise CompatibilityError("Arşiv geçerli bir Proton kurulumu ('proton' ikilisi) içermiyor.")

        extracted_tool.rename(final_dir)
        return {
            "success": True,
            "tag": clean_tag,
            "install_path": str(final_dir),
            "size_bytes": len(archive_bytes),
            "checksum_status": checksum_status,
            "checksum_algo": rel["checksum_algo"],
            "checksum_actual": actual_digest,
        }
    finally:
        shutil.rmtree(staging_dir, ignore_errors=True)
        try:
            lock_path.unlink(missing_ok=True)
        except OSError:
            pass


def remove_ge_proton(
    name: str,
    *,
    confirm: bool = False,
    steam_roots: list[Path] | None = None,
    steam_bin: str | None = None,
) -> dict[str, Any]:
    _reject_root()
    if not confirm:
        raise CompatibilityError("GE-Proton sürümünü kaldırmak için açık kullanıcı onayı (--yes) gereklidir.")
    clean_name = name.strip()
    if not SAFE_TAG_RE.match(clean_name):
        raise CompatibilityError(f"Geçersiz Proton sürüm adı: '{name}'")

    inv = list_proton_installations(steam_roots=steam_roots, steam_bin=steam_bin)
    target = next((v for v in inv["versions"] if v["name"] == clean_name), None)
    if target is None:
        raise CompatibilityError(f"Belirtilen Proton sürümü bulunamadı: '{clean_name}'")
    if not target["removable"]:
        raise CompatibilityError(
            f"Güvenlik engeli: '{clean_name}' resmi veya yönetilmeyen bir Proton sürümüdür; Zethropol üzerinden silinemez."
        )

    mapping = parse_compat_tool_mapping(
        steam_roots=steam_roots,
        steam_bin=steam_bin,
        proton_versions=inv["versions"],
    )
    in_use = [
        m["appid"]
        for m in mapping["mappings"]
        if m["matched_proton"] == clean_name or m["tool_name"].lower() == clean_name.lower()
    ]
    if mapping["default_tool"] and (
        mapping["default_tool"]["matched_proton"] == clean_name
        or mapping["default_tool"]["tool_name"].lower() == clean_name.lower()
    ):
        in_use.append("0 (Steam Varsayılanı)")
    if in_use:
        raise CompatibilityError(
            f"'{clean_name}' şu oyun/ayar eşleştirmelerinde kullanımda olduğu için kaldırılamaz: {', '.join(in_use)}"
        )

    compat_dir = Path(inv["compatibilitytools_dir"])
    target_path = Path(target["path"])
    if target_path.is_symlink() or not _is_within(target_path, compat_dir):
        raise CompatibilityError("Güvenlik engeli: hedef dizin compatibilitytools.d sınırları dışında.")

    shutil.rmtree(target_path)
    return {
        "success": True,
        "removed": clean_name,
        "removed_path": str(target_path),
    }
