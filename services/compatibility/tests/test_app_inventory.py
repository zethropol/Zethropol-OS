"""Unit and security tests for Wine prefix application inventory and single-app uninstall."""

from __future__ import annotations

import os
from pathlib import Path
import tempfile
import unittest
from unittest import mock

from zethropol_compat.config import CompatibilityError, ProfileMetadata, prefix_dir, write_profile_metadata
from zethropol_compat.inventory import (
    list_installed_apps,
    uninstall_installed_app,
    validate_uninstall_command,
)


class AppInventoryTests(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self._env_patch = mock.patch.dict(
            os.environ,
            {
                "XDG_DATA_HOME": self._tmp.name,
                "XDG_CONFIG_HOME": self._tmp.name,
            },
        )
        self._env_patch.start()
        self.profile = "inv-win64"
        self.pfx = prefix_dir(self.profile)
        self.app_dir = self.pfx / "drive_c" / "Program Files" / "DemoApp"
        self.app_dir.mkdir(parents=True, exist_ok=True)
        (self.app_dir / "demo.exe").write_bytes(b"MZ")
        (self.app_dir / "unins000.exe").write_bytes(b"MZ")
        (self.pfx / "dosdevices").mkdir(parents=True, exist_ok=True)
        write_profile_metadata(
            self.pfx,
            ProfileMetadata(
                schema_version=1,
                profile=self.profile,
                template="default-win64",
                requested_arch="win64",
                effective_arch="win64-wow64",
                windows_version="win10",
                renderer="auto",
                locale="tr_TR.UTF-8",
                sandbox=True,
                created_at="2026-12-19T00:00:00+00:00",
                wine_binary="/usr/bin/wine",
                wine_version="wine-11.23",
            ),
        )

    def tearDown(self) -> None:
        self._env_patch.stop()
        self._tmp.cleanup()

    def test_parses_64bit_and_32bit_registry_without_modifying_files(self) -> None:
        sys_reg = self.pfx / "system.reg"
        content = (
            'WINE REGISTRY Version 2\n\n'
            '[Software\\\\Microsoft\\\\Windows\\\\CurrentVersion\\\\Uninstall\\\\DemoApp64] 1700000000\n'
            '"DisplayName"="Demo App 64"\n'
            '"DisplayVersion"="2.1.0"\n'
            '"Publisher"="Zethropol Labs"\n'
            '"InstallLocation"="C:\\\\Program Files\\\\DemoApp"\n'
            '"UninstallString"="\\"C:\\\\Program Files\\\\DemoApp\\\\unins000.exe\\" /VERYSILENT"\n\n'
            '[Software\\\\Wow6432Node\\\\Microsoft\\\\Windows\\\\CurrentVersion\\\\Uninstall\\\\MsiApp32] 1700000001\n'
            '"DisplayName"="MSI Tool 32"\n'
            '"UninstallString"="MsiExec.exe /X {12345678-1234-1234-1234-1234567890AB} /qn"\n\n'
            '[Software\\\\Microsoft\\\\Windows\\\\CurrentVersion\\\\Uninstall\\\\MalformedNoName] 1700000002\n'
            'BROKEN_LINE_WITHOUT_QUOTES\n'
        )
        sys_reg.write_text(content, encoding="utf-8")
        before_mtime = sys_reg.stat().st_mtime_ns

        inv = list_installed_apps(self.profile)
        self.assertEqual(inv["count"], 2)
        by_name = {a["name"]: a for a in inv["apps"]}

        demo = by_name["Demo App 64"]
        self.assertEqual(demo["arch"], "64-bit")
        self.assertEqual(demo["version"], "2.1.0")
        self.assertEqual(demo["publisher"], "Zethropol Labs")
        self.assertTrue(demo["launch_supported"])
        self.assertTrue(demo["uninstall_supported"])

        msi = by_name["MSI Tool 32"]
        self.assertEqual(msi["arch"], "32-bit")
        self.assertEqual(msi["version"], "")
        self.assertTrue(msi["uninstall_supported"])
        self.assertEqual(sys_reg.stat().st_mtime_ns, before_mtime)

    def test_rejects_shell_injection_z_drive_traversal_and_symlink_escape(self) -> None:
        bad_cmds = [
            'C:\\Program Files\\DemoApp\\unins000.exe; rm -rf /',
            'C:\\Program Files\\DemoApp\\unins000.exe && id',
            'Z:\\usr\\bin\\sh -c id',
            'C:\\Program Files\\..\\..\\etc\\passwd.exe',
            'msiexec.exe /X {NOT-A-GUID}',
        ]
        for cmd in bad_cmds:
            ok, _, reason = validate_uninstall_command(cmd, self.pfx)
            self.assertFalse(ok, f"Expected rejection for: {cmd}")
            self.assertTrue(reason)

        # Symlink escaping prefix
        escape_link = self.app_dir / "escape.exe"
        escape_link.symlink_to("/bin/sh")
        ok, _, _ = validate_uninstall_command('C:\\Program Files\\DemoApp\\escape.exe', self.pfx)
        self.assertFalse(ok)

    def test_uninstall_requires_confirm_and_verifies_rescan(self) -> None:
        sys_reg = self.pfx / "system.reg"
        sys_reg.write_text(
            '[Software\\\\Microsoft\\\\Windows\\\\CurrentVersion\\\\Uninstall\\\\DemoApp64] 1700000000\n'
            '"DisplayName"="Demo App 64"\n'
            '"UninstallString"="\\"C:\\\\Program Files\\\\DemoApp\\\\unins000.exe\\" /S"\n',
            encoding="utf-8",
        )
        inv = list_installed_apps(self.profile)
        app_id = inv["apps"][0]["id"]

        with self.assertRaises(CompatibilityError):
            uninstall_installed_app(self.profile, app_id, confirm=False)

        captured: dict = {}

        def fake_uninstaller(cmd: list[str], env: dict[str, str], timeout: int) -> tuple[int, str, str]:
            captured["cmd"] = cmd
            captured["WINEPREFIX"] = env.get("WINEPREFIX")
            # Simulate app uninstaller removing its registry entry
            sys_reg.write_text("WINE REGISTRY Version 2\n", encoding="utf-8")
            return 0, "uninstalled", ""

        res = uninstall_installed_app(
            self.profile,
            app_id,
            confirm=True,
            runner_fn=fake_uninstaller,
        )
        self.assertTrue(res["success"])
        self.assertFalse(res["still_present"])
        self.assertEqual(res["inventory"]["count"], 0)
        self.assertEqual(captured["WINEPREFIX"], str(self.pfx))


if __name__ == "__main__":
    unittest.main()
