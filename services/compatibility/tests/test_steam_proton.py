"""Unit and security tests for Stage D Steam/Proton discovery, inventory, analysis, and launch planning."""

from __future__ import annotations

from pathlib import Path
import tempfile
import unittest
from unittest import mock

from zethropol_compat.config import CompatibilityError
from zethropol_compat.probe import VulkanProbeResult
from zethropol_compat.steam import analyze_game_compatibility, build_steam_launch_plan, get_steam_status


def _fake_vk(available: bool = True, hw13: bool = True) -> VulkanProbeResult:
    return VulkanProbeResult(
        available=available,
        hardware_vulkan_13=hw13,
        devices=[],
        reason="" if available else "no vulkan",
    )


class SteamProtonTests(unittest.TestCase):
    def test_steam_not_installed_returns_clean_status(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            st = get_steam_status(steam_roots=[Path(tmp) / "missing"], steam_bin="", vulkan_info=_fake_vk())
            self.assertFalse(st["steam"]["installed"])
            self.assertEqual(st["game_count"], 0)
            self.assertEqual(st["proton_versions"], [])
            with self.assertRaises(CompatibilityError):
                build_steam_launch_plan("12345", steam_roots=[Path(tmp) / "missing"], steam_bin="")

    def test_multi_library_multi_proton_corrupt_manifest_and_launch_plan(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "Steam"
            lib2 = Path(tmp) / "SteamLib2"
            (root / "steamapps" / "common" / "Proton - Experimental").mkdir(parents=True)
            (root / "steamapps" / "common" / "Proton - Experimental" / "proton").write_text("#!/bin/sh\n", encoding="utf-8")
            (root / "steamapps" / "common" / "Proton 9.0").mkdir(parents=True)
            (root / "steamapps" / "common" / "Proton 9.0" / "proton").write_text("#!/bin/sh\n", encoding="utf-8")
            (root / "compatibilitytools.d" / "GE-Proton9-20").mkdir(parents=True)
            (root / "compatibilitytools.d" / "GE-Proton9-20" / "proton").write_text("#!/bin/sh\n", encoding="utf-8")

            # Multi-library VDF
            (root / "steamapps" / "libraryfolders.vdf").write_text(
                f'"libraryfolders"\n{{\n  "0" {{ "path" "{root}" }}\n  "1" {{ "path" "{lib2}" }}\n}}\n',
                encoding="utf-8",
            )

            # Game 1: Installed with compatdata in lib2
            (lib2 / "steamapps" / "common" / "DemoGame").mkdir(parents=True)
            (lib2 / "steamapps" / "compatdata" / "400").mkdir(parents=True)
            (lib2 / "steamapps" / "appmanifest_400.acf").write_text(
                '"AppState"\n{\n  "appid" "400"\n  "name" "Portal Demo"\n  "installdir" "DemoGame"\n}\n',
                encoding="utf-8",
            )

            # Game 2: Missing install dir & no compatdata
            (root / "steamapps" / "appmanifest_500.acf").write_text(
                '"AppState"\n{\n  "appid" "500"\n  "name" "Missing Files Game"\n  "installdir" "DoesNotExist"\n}\n',
                encoding="utf-8",
            )

            # Corrupt manifest + traversal manifest (must be skipped safely)
            (root / "steamapps" / "appmanifest_bad.acf").write_text("CORRUPT{{{", encoding="utf-8")
            (root / "steamapps" / "appmanifest_999.acf").write_text(
                '"AppState"\n{\n  "appid" "999"\n  "name" "Evil"\n  "installdir" "../../etc"\n}\n',
                encoding="utf-8",
            )

            st = get_steam_status(steam_roots=[root], steam_bin="/usr/bin/steam", vulkan_info=_fake_vk())
            self.assertTrue(st["steam"]["installed"])
            self.assertEqual(len(st["steam"]["libraries"]), 2)
            self.assertEqual(len(st["proton_versions"]), 3)
            sources = {p["source"] for p in st["proton_versions"]}
            self.assertIn("proton-experimental", sources)
            self.assertIn("custom-ge", sources)
            self.assertIn("steam-official", sources)

            self.assertEqual(st["game_count"], 2)
            self.assertEqual(st["skipped_manifests"], 2)
            by_id = {g["appid"]: g for g in st["games"]}
            self.assertTrue(by_id["400"]["installed"])
            self.assertTrue(by_id["400"]["compatdata_exists"])
            self.assertEqual(by_id["400"]["compatibility"]["verdict"], "uncertain")
            self.assertFalse(by_id["500"]["installed"])
            self.assertEqual(by_id["500"]["compatibility"]["verdict"], "blocked")

            # Safe dry-run launch plan
            plan = build_steam_launch_plan(
                "400",
                proton_name="GE-Proton9-20",
                extra_args="-novid -fullscreen",
                steam_roots=[root],
                steam_bin="/usr/bin/steam",
                vulkan_info=_fake_vk(),
            )
            self.assertTrue(plan["dry_run"])
            self.assertTrue(plan["requires_confirmation"])
            self.assertEqual(plan["command"], ["/usr/bin/steam", "-applaunch", "400", "-novid", "-fullscreen"])
            self.assertEqual(plan["proton"]["name"], "GE-Proton9-20")

            # Security rejections: shell injection, path traversal, invalid AppID, root
            for bad_args in ["; rm -rf /", "$(id)", "--cfg ../../etc/passwd"]:
                with self.assertRaises(CompatibilityError):
                    build_steam_launch_plan("400", extra_args=bad_args, steam_roots=[root], steam_bin="/usr/bin/steam")
            with self.assertRaises(CompatibilityError):
                build_steam_launch_plan("abc;id", steam_roots=[root], steam_bin="/usr/bin/steam")
            with mock.patch("os.geteuid", return_value=0):
                with self.assertRaises(CompatibilityError):
                    build_steam_launch_plan("400", steam_roots=[root], steam_bin="/usr/bin/steam")

    def test_vulkan_probe_result_matrix_13_legacy_and_missing(self) -> None:
        game = {"installed": True, "compatdata_exists": True}
        protons = [{"name": "Proton 9.0", "valid": True}]

        r_ok = analyze_game_compatibility(game, protons, vulkan_info=_fake_vk(True, True))
        self.assertTrue(r_ok["vulkan_ready"])
        self.assertTrue(r_ok["vulkan_1_3"])
        self.assertEqual(r_ok["verdict"], "uncertain")

        r_legacy = analyze_game_compatibility(game, protons, vulkan_info=_fake_vk(True, False))
        self.assertTrue(r_legacy["vulkan_ready"])
        self.assertFalse(r_legacy["vulkan_1_3"])
        self.assertEqual(r_legacy["verdict"], "uncertain")

        r_missing = analyze_game_compatibility(game, protons, vulkan_info=_fake_vk(False, False))
        self.assertFalse(r_missing["vulkan_ready"])
        self.assertEqual(r_missing["verdict"], "blocked")


if __name__ == "__main__":
    unittest.main()
