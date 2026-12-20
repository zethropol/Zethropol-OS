"""Tests for Stage D Steam/Proton classification and Stage E Windows EXE/MSI installer manager."""

from __future__ import annotations

import os
from pathlib import Path
import tempfile
import unittest
from unittest import mock

from zethropol_compat.config import CompatibilityError, ProfileMetadata, prefix_dir, write_profile_metadata
from zethropol_compat.installer import build_install_plan, execute_install, inspect_installer_file
from zethropol_compat.probe import VulkanProbeResult
from zethropol_compat.steam import classify_steam_app, get_steam_status


class InstallerAndSteamClassificationTests(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.tmp_path = Path(self._tmp.name)
        self._old_xdg = os.environ.get("XDG_DATA_HOME")
        os.environ["XDG_DATA_HOME"] = str(self.tmp_path / "xdg-data")

    def tearDown(self) -> None:
        if self._old_xdg is None:
            os.environ.pop("XDG_DATA_HOME", None)
        else:
            os.environ["XDG_DATA_HOME"] = self._old_xdg
        self._tmp.cleanup()

    def _create_fake_prefix(self, profile: str = "test-win64") -> Path:
        pfx = prefix_dir(profile)
        (pfx / "drive_c" / "windows" / "system32").mkdir(parents=True, exist_ok=True)
        (pfx / "dosdevices").mkdir(parents=True, exist_ok=True)
        (pfx / "system.reg").write_text("WINE REGISTRY Version 2\n", encoding="utf-8")
        (pfx / "user.reg").write_text("WINE REGISTRY Version 2\n", encoding="utf-8")
        meta = ProfileMetadata(
            schema_version=1,
            profile=profile,
            template="default-win64",
            requested_arch="win64",
            effective_arch="win64",
            renderer="auto",
            locale="tr_TR.UTF-8",
            windows_version="win10",
            sandbox=True,
            wine_binary="/usr/bin/wine",
            wine_version="wine-11.23",
            created_at="2026-12-20T00:00:00Z",
        )
        write_profile_metadata(pfx, meta)
        return pfx

    def test_inspect_installer_file_validates_exe_msi_and_security(self) -> None:
        exe = self.tmp_path / "setup.exe"
        msi = self.tmp_path / "app.msi"
        bad = self.tmp_path / "script.sh"
        exe.write_bytes(b"MZ" + b"\x00" * 64)
        msi.write_bytes(b"\xd0\xcf\x11\xe0" + b"\x00" * 64)
        bad.write_text("#!/bin/sh\n", encoding="utf-8")

        info_exe = inspect_installer_file(exe)
        self.assertEqual(info_exe["kind"], "exe")
        self.assertEqual(info_exe["name"], "setup.exe")
        self.assertTrue(info_exe["readable"])

        info_msi = inspect_installer_file(msi)
        self.assertEqual(info_msi["kind"], "msi")

        with self.assertRaises(CompatibilityError):
            inspect_installer_file(bad)
        with self.assertRaises(CompatibilityError):
            inspect_installer_file(str(self.tmp_path / ".." / "setup.exe"))
        with self.assertRaises(CompatibilityError):
            inspect_installer_file(str(exe) + ";rm -rf /")

        link = self.tmp_path / "link.exe"
        link.symlink_to(exe)
        with self.assertRaises(CompatibilityError):
            inspect_installer_file(link)

    def test_build_install_plan_analysis_and_prefix_selection(self) -> None:
        self._create_fake_prefix("office64")
        exe = self.tmp_path / "office-setup.exe"
        exe.write_bytes(b"MZ" + b"\x00" * 32)

        plan = build_install_plan(exe, "office64")
        self.assertTrue(plan["requires_confirmation"])
        self.assertEqual(plan["analysis_certainty"], "uncertain")
        self.assertEqual(plan["profile"], "office64")
        self.assertTrue(plan["prefix_exists"])
        self.assertFalse(plan["create_prefix"])
        self.assertTrue(any(u["id"] == "dotnet48" and u["removable"] is False for u in plan["unsupported_runtimes"]))
        self.assertGreater(len(plan["unverifiable_requirements"]), 0)

        with self.assertRaises(CompatibilityError):
            build_install_plan(exe, "nonexistent-pfx")

        new_plan = build_install_plan(exe, "new-pfx", create_prefix=True, template="classic-win32")
        self.assertTrue(new_plan["create_prefix"])
        self.assertFalse(prefix_dir("new-pfx").exists())

    def test_execute_install_success_failure_cancel_and_security(self) -> None:
        pfx = self._create_fake_prefix("apps64")
        exe = self.tmp_path / "demo-setup.exe"
        exe.write_bytes(b"MZ" + b"\x00" * 32)

        # Requires explicit confirmation
        with self.assertRaises(CompatibilityError):
            execute_install(exe, "apps64", confirm=False)

        # Rejects root execution
        with mock.patch("os.geteuid", return_value=0):
            with self.assertRaises(CompatibilityError):
                execute_install(exe, "apps64", confirm=True)

        # Success case: runner adds an app to system.reg
        def ok_runner(_plan: object) -> int:
            (pfx / "system.reg").write_text(
                'WINE REGISTRY Version 2\n\n'
                '[Software\\\\Microsoft\\\\Windows\\\\CurrentVersion\\\\Uninstall\\\\DemoApp]\n'
                '"DisplayName"="Demo Windows App"\n'
                '"DisplayVersion"="1.2.3"\n'
                '"Publisher"="Demo Corp"\n'
                '"UninstallString"="C:\\\\Program Files\\\\DemoApp\\\\uninstall.exe"\n',
                encoding="utf-8",
            )
            return 0

        res_ok = execute_install(exe, "apps64", confirm=True, runner_fn=ok_runner)
        self.assertTrue(res_ok["success"])
        self.assertEqual(res_ok["status"], "succeeded")
        self.assertFalse(res_ok["rollback_performed"])
        self.assertTrue(res_ok["prefix_preserved"])
        self.assertEqual(len(res_ok["new_apps"]), 1)
        self.assertEqual(res_ok["new_apps"][0]["name"], "Demo Windows App")
        self.assertTrue(Path(res_ok["log_path"]).is_file())

        # Failure case: non-zero exit preserves prefix and records log
        res_fail = execute_install(exe, "apps64", confirm=True, runner_fn=lambda _p: 1603)
        self.assertFalse(res_fail["success"])
        self.assertEqual(res_fail["status"], "failed")
        self.assertEqual(res_fail["exit_code"], 1603)
        self.assertFalse(res_fail["rollback_performed"])
        self.assertTrue(pfx.exists())
        self.assertTrue(Path(res_fail["log_path"]).is_file())

        # Cancel case: KeyboardInterrupt -> cancelled
        def cancel_runner(_plan: object) -> int:
            raise KeyboardInterrupt()

        res_cancel = execute_install(exe, "apps64", confirm=True, runner_fn=cancel_runner)
        self.assertFalse(res_cancel["success"])
        self.assertEqual(res_cancel["status"], "cancelled")
        self.assertEqual(res_cancel["exit_code"], 130)
        self.assertTrue(pfx.exists())

    def test_steam_classification_separates_tools_runtimes_and_real_games(self) -> None:
        # Real game whose title happens to contain "Proton" must NOT be misclassified as a tool
        self.assertEqual(classify_steam_app("999999", "Proton Bus Simulator", "ProtonBus"), ("game", "Oyun"))
        self.assertEqual(classify_steam_app("1493710", "Proton - Experimental", "Proton - Experimental"), ("compatibility_tool", "Uyumluluk Aracı"))
        self.assertEqual(classify_steam_app("1628350", "Steam Linux Runtime 3.0 (sniper)", "SteamLinuxRuntime_sniper"), ("runtime_component", "Çalışma Zamanı Bileşeni"))

        steam_root = self.tmp_path / "Steam"
        steamapps = steam_root / "steamapps"
        common = steamapps / "common"
        common.mkdir(parents=True)

        # Create 3 manifests: 1 Proton tool, 1 Steam Linux Runtime, 1 real game
        (common / "Proton - Experimental").mkdir()
        (common / "Proton - Experimental" / "proton").write_text("#!/bin/sh\n", encoding="utf-8")
        (steamapps / "appmanifest_1493710.acf").write_text(
            '"AppState"\n{\n  "appid" "1493710"\n  "name" "Proton - Experimental"\n  "installdir" "Proton - Experimental"\n}\n',
            encoding="utf-8",
        )
        (common / "SteamLinuxRuntime_sniper").mkdir()
        (steamapps / "appmanifest_1628350.acf").write_text(
            '"AppState"\n{\n  "appid" "1628350"\n  "name" "Steam Linux Runtime 3.0 (sniper)"\n  "installdir" "SteamLinuxRuntime_sniper"\n}\n',
            encoding="utf-8",
        )
        (common / "ProtonBus").mkdir()
        (steamapps / "appmanifest_999999.acf").write_text(
            '"AppState"\n{\n  "appid" "999999"\n  "name" "Proton Bus Simulator"\n  "installdir" "ProtonBus"\n}\n',
            encoding="utf-8",
        )

        vk = VulkanProbeResult(available=True, hardware_vulkan_13=True, devices=[], reason="ok")
        status = get_steam_status(steam_roots=[steam_root], steam_bin="/usr/bin/steam", vulkan_info=vk)
        self.assertEqual(status["game_count"], 3)
        self.assertEqual(status["real_game_count"], 1)
        self.assertEqual(status["compatibility_tool_count"], 1)
        self.assertEqual(status["runtime_component_count"], 1)
        self.assertEqual(status["real_games"][0]["name"], "Proton Bus Simulator")
        self.assertEqual(status["compatibility_tools"][0]["appid"], "1493710")
        self.assertEqual(status["runtime_components"][0]["appid"], "1628350")


if __name__ == "__main__":
    unittest.main()
