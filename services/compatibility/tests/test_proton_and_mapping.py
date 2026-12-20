"""Stage F tests: Proton / GE-Proton manager and read-only CompatToolMapping analyzer."""

from __future__ import annotations

import hashlib
import io
import json
from pathlib import Path
import tarfile
import tempfile
import unittest
from unittest import mock

from zethropol_compat.config import CompatibilityError
from zethropol_compat.proton import (
    install_ge_proton,
    list_proton_installations,
    parse_compat_tool_mapping,
    remove_ge_proton,
)


def _make_tar_gz(files: dict[str, bytes], symlinks: dict[str, str] | None = None) -> bytes:
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w:gz") as tf:
        for name, data in files.items():
            ti = tarfile.TarInfo(name=name)
            ti.size = len(data)
            tf.addfile(ti, io.BytesIO(data))
        if symlinks:
            for name, target in symlinks.items():
                ti = tarfile.TarInfo(name=name)
                ti.type = tarfile.SYMTYPE
                ti.linkname = target
                tf.addfile(ti)
    return buf.getvalue()


class ProtonAndCompatMappingTests(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.tmp_path = Path(self._tmp.name)
        self.steam_root = self.tmp_path / "Steam"
        (self.steam_root / "steamapps" / "common").mkdir(parents=True)
        (self.steam_root / "compatibilitytools.d").mkdir(parents=True)
        (self.steam_root / "config").mkdir(parents=True)

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def _add_proton(self, base: Path, name: str, *, valid: bool = True) -> Path:
        d = base / name
        d.mkdir(parents=True, exist_ok=True)
        if valid:
            (d / "proton").write_text("#!/bin/sh\n", encoding="utf-8")
            (d / "version").write_text(f"1700000000 {name}\n", encoding="utf-8")
            (d / "compatibilitytool.vdf").write_text(
                f'"compatibilitytools"\n{{\n  "compat_tools"\n  {{\n    "{name}"\n    {{\n      "display_name" "{name}"\n    }}\n  }}\n}}\n',
                encoding="utf-8",
            )
        return d

    def test_discovery_official_experimental_ge_and_broken(self) -> None:
        common = self.steam_root / "steamapps" / "common"
        compat = self.steam_root / "compatibilitytools.d"
        self._add_proton(common, "Proton 9.0", valid=True)
        self._add_proton(common, "Proton - Experimental", valid=True)
        self._add_proton(compat, "GE-Proton9-20", valid=True)
        self._add_proton(compat, "GE-Proton9-Broken", valid=False)

        inv = list_proton_installations(steam_roots=[self.steam_root], steam_bin="/usr/bin/steam")
        by_name = {v["name"]: v for v in inv["versions"]}
        self.assertEqual(inv["count"], 4)
        self.assertEqual(inv["valid_count"], 3)
        self.assertEqual(by_name["Proton 9.0"]["source"], "steam-official")
        self.assertFalse(by_name["Proton 9.0"]["removable"])
        self.assertEqual(by_name["Proton - Experimental"]["source"], "proton-experimental")
        self.assertFalse(by_name["Proton - Experimental"]["removable"])
        self.assertEqual(by_name["GE-Proton9-20"]["source"], "custom-ge")
        self.assertTrue(by_name["GE-Proton9-20"]["removable"])
        self.assertFalse(by_name["GE-Proton9-Broken"]["valid"])

    def test_ge_proton_download_checksum_mismatch_unsafe_archive_cancel_and_duplicate(self) -> None:
        tag = "GE-Proton9-25"
        archive_name = f"{tag}.tar.gz"
        good_tar = _make_tar_gz(
            {
                f"{tag}/proton": b"#!/bin/sh\n",
                f"{tag}/compatibilitytool.vdf": b'"compatibilitytools" { "compat_tools" { "GE-Proton9-25" {} } }\n',
            }
        )
        good_sha256 = hashlib.sha256(good_tar).hexdigest()

        releases_json = json.dumps(
            [
                {
                    "tag_name": tag,
                    "name": tag,
                    "published_at": "2026-12-01T00:00:00Z",
                    "assets": [
                        {
                            "name": archive_name,
                            "browser_download_url": f"https://example.invalid/{archive_name}",
                            "size": len(good_tar),
                        },
                        {
                            "name": f"{archive_name}.sha256sum",
                            "browser_download_url": f"https://example.invalid/{archive_name}.sha256sum",
                            "size": 90,
                        },
                    ],
                }
            ]
        ).encode("utf-8")

        def ok_fetcher(url: str) -> bytes:
            if "releases" in url:
                return releases_json
            if url.endswith(".sha256sum"):
                return f"{good_sha256}  {archive_name}\n".encode("utf-8")
            return good_tar

        # Requires confirmation
        with self.assertRaises(CompatibilityError):
            install_ge_proton(tag, confirm=False, steam_roots=[self.steam_root], steam_bin="/usr/bin/steam", fetcher=ok_fetcher)

        # Rejects root
        with mock.patch("os.geteuid", return_value=0):
            with self.assertRaises(CompatibilityError):
                install_ge_proton(tag, confirm=True, steam_roots=[self.steam_root], steam_bin="/usr/bin/steam", fetcher=ok_fetcher)

        # Checksum mismatch rejected and leaves no broken dir
        def bad_cs_fetcher(url: str) -> bytes:
            if url.endswith(".sha256sum"):
                return f"{'0' * 64}  {archive_name}\n".encode("utf-8")
            return ok_fetcher(url)

        with self.assertRaises(CompatibilityError):
            install_ge_proton(tag, confirm=True, steam_roots=[self.steam_root], steam_bin="/usr/bin/steam", fetcher=bad_cs_fetcher)
        self.assertFalse((self.steam_root / "compatibilitytools.d" / tag).exists())

        # Unsafe archive (traversal & symlink escape) rejected
        evil_tar = _make_tar_gz({f"{tag}/../escape.txt": b"evil"})
        evil_sha = hashlib.sha256(evil_tar).hexdigest()

        def evil_fetcher(url: str) -> bytes:
            if "releases" in url:
                return releases_json
            if url.endswith(".sha256sum"):
                return f"{evil_sha}  {archive_name}\n".encode("utf-8")
            return evil_tar

        with self.assertRaises(CompatibilityError):
            install_ge_proton(tag, confirm=True, steam_roots=[self.steam_root], steam_bin="/usr/bin/steam", fetcher=evil_fetcher)
        self.assertFalse((self.steam_root / "compatibilitytools.d" / tag).exists())

        # Interrupted download leaves no broken dir
        def cancel_fetcher(url: str) -> bytes:
            if "releases" in url:
                return releases_json
            raise KeyboardInterrupt()

        with self.assertRaises(KeyboardInterrupt):
            install_ge_proton(tag, confirm=True, steam_roots=[self.steam_root], steam_bin="/usr/bin/steam", fetcher=cancel_fetcher)
        self.assertFalse((self.steam_root / "compatibilitytools.d" / tag).exists())

        # Successful install with SHA256 verification
        res = install_ge_proton(tag, confirm=True, steam_roots=[self.steam_root], steam_bin="/usr/bin/steam", fetcher=ok_fetcher)
        self.assertTrue(res["success"])
        self.assertEqual(res["checksum_status"], "verified_sha256")
        self.assertTrue((self.steam_root / "compatibilitytools.d" / tag / "proton").is_file())

        # Duplicate install blocked
        with self.assertRaises(CompatibilityError):
            install_ge_proton(tag, confirm=True, steam_roots=[self.steam_root], steam_bin="/usr/bin/steam", fetcher=ok_fetcher)

    def test_compat_tool_mapping_readonly_multi_appid_missing_corrupt_and_in_use_removal_block(self) -> None:
        common = self.steam_root / "steamapps" / "common"
        compat = self.steam_root / "compatibilitytools.d"
        self._add_proton(common, "Proton - Experimental", valid=True)
        self._add_proton(compat, "GE-Proton9-20", valid=True)
        self._add_proton(compat, "GE-Proton9-Unused", valid=True)

        vdf_path = self.steam_root / "config" / "config.vdf"
        vdf_content = (
            '"InstallConfigStore"\n{\n  "Software"\n  {\n    "Valve"\n    {\n      "Steam"\n      {\n'
            '        "CompatToolMapping"\n        {\n'
            '          "0"\n          {\n            "name" "proton_experimental"\n            "config" ""\n            "priority" "75"\n          }\n'
            '          "1091500"\n          {\n            "name" "GE-Proton9-20"\n            "config" ""\n            "priority" "250"\n          }\n'
            '          "292030"\n          {\n            "name" "GE-Proton8-Missing"\n            "config" ""\n            "priority" "250"\n          }\n'
            '        }\n      }\n    }\n  }\n}\n'
        )
        vdf_path.write_text(vdf_content, encoding="utf-8")
        before_bytes = vdf_path.read_bytes()

        res = parse_compat_tool_mapping(
            steam_roots=[self.steam_root],
            steam_bin="/usr/bin/steam",
            games=[{"appid": "1091500", "name": "Cyberpunk 2077"}],
        )
        self.assertTrue(res["available"])
        self.assertEqual(res["mapping_count"], 2)
        self.assertEqual(res["missing_count"], 1)
        self.assertIsNotNone(res["default_tool"])
        self.assertEqual(res["default_tool"]["source"], "steam_default")
        self.assertTrue(res["default_tool"]["tool_available"])

        by_app = {m["appid"]: m for m in res["mappings"]}
        self.assertEqual(by_app["1091500"]["game_name"], "Cyberpunk 2077")
        self.assertTrue(by_app["1091500"]["tool_available"])
        self.assertFalse(by_app["292030"]["tool_available"])
        self.assertNotEqual(by_app["292030"]["warning"], "")

        # Verify config.vdf was NOT modified
        self.assertEqual(vdf_path.read_bytes(), before_bytes)

        # Removal of in-use GE-Proton must be blocked
        with self.assertRaises(CompatibilityError):
            remove_ge_proton("GE-Proton9-20", confirm=True, steam_roots=[self.steam_root], steam_bin="/usr/bin/steam")
        self.assertTrue((compat / "GE-Proton9-20").exists())

        # Removal of official Proton must be blocked
        with self.assertRaises(CompatibilityError):
            remove_ge_proton("Proton - Experimental", confirm=True, steam_roots=[self.steam_root], steam_bin="/usr/bin/steam")

        # Removal of unused GE-Proton succeeds
        rem = remove_ge_proton("GE-Proton9-Unused", confirm=True, steam_roots=[self.steam_root], steam_bin="/usr/bin/steam")
        self.assertTrue(rem["success"])
        self.assertFalse((compat / "GE-Proton9-Unused").exists())

        # Corrupt config.vdf handled gracefully without crashing
        vdf_path.write_text('{{{{ "broken" "vdf', encoding="utf-8")
        corrupt = parse_compat_tool_mapping(steam_roots=[self.steam_root], steam_bin="/usr/bin/steam")
        self.assertEqual(corrupt["mapping_count"], 0)


if __name__ == "__main__":
    unittest.main()
