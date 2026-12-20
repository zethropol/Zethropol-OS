"""Unit and security tests for per-prefix Windows version, DPI, and DLL override tweaks."""

from __future__ import annotations

import os
from pathlib import Path
import tempfile
import unittest
from unittest import mock

from zethropol_compat.config import CompatibilityError, ProfileMetadata, prefix_dir, write_profile_metadata
from zethropol_compat.probe import WineRuntimeInfo
from zethropol_compat.tweaks import (
    get_prefix_tweaks,
    remove_prefix_dll_override,
    set_prefix_dll_override,
    set_prefix_dpi,
    set_prefix_windows_version,
)


class PrefixTweaksTests(unittest.TestCase):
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
        self.profile = "tweaks-win64"
        self.pfx = prefix_dir(self.profile)
        self.pfx.mkdir(parents=True, exist_ok=True)
        (self.pfx / "user.reg").write_text(
            'WINE REGISTRY Version 2\n\n'
            '[Software\\\\Wine\\\\DllOverrides]\n'
            '"d3d11"="native,builtin"\n\n'
            '[Control Panel\\\\Desktop]\n'
            '"FontSmoothing"="2"\n',
            encoding="utf-8",
        )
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

    def test_windows_version_and_dpi_preserve_existing_entries_and_create_backup(self) -> None:
        res_v = set_prefix_windows_version(self.profile, "win11")
        self.assertEqual(res_v["windows_version"], "win11")
        self.assertTrue(Path(res_v["backup_path"]).exists())

        res_d = set_prefix_dpi(self.profile, 144)
        self.assertEqual(res_d["dpi"], 144)
        self.assertEqual(res_d["tweaks"]["dpi"], 144)

        # Existing unrelated keys must be preserved
        reg_text = (self.pfx / "user.reg").read_text(encoding="utf-8")
        self.assertIn('"FontSmoothing"="2"', reg_text)
        self.assertIn('"d3d11"="native,builtin"', reg_text)

        # Out-of-range DPI and unsupported Windows version must fail
        with self.assertRaises(CompatibilityError):
            set_prefix_dpi(self.profile, 48)
        with self.assertRaises(CompatibilityError):
            set_prefix_dpi(self.profile, 999)
        with self.assertRaises(CompatibilityError):
            set_prefix_windows_version(self.profile, "win95")

        # Wine < 7.0 rejects win11
        old_wine = WineRuntimeInfo(
            binary="/usr/bin/wine",
            version="wine-6.0",
            supports_native_win32=True,
            supports_wow64=True,
            mode="multiarch",
        )
        with self.assertRaises(CompatibilityError):
            set_prefix_windows_version(self.profile, "win11", wine_info=old_wine)

    def test_dll_override_add_remove_risky_warning_and_injection_rejection(self) -> None:
        res = set_prefix_dll_override(self.profile, "d3dcompiler_47.dll", "native,builtin")
        self.assertEqual(res["dll"], "d3dcompiler_47")
        self.assertFalse(res["risky"])
        dlls = {d["dll"]: d["mode"] for d in res["tweaks"]["dll_overrides"]}
        self.assertEqual(dlls["d3dcompiler_47"], "native,builtin")
        self.assertEqual(dlls["d3d11"], "native,builtin")

        # Risky core DLL triggers warning
        risky = set_prefix_dll_override(self.profile, "ntdll", "builtin")
        self.assertTrue(risky["risky"])
        self.assertTrue(risky["warning"])

        # Remove only targeted DLL
        rm = remove_prefix_dll_override(self.profile, "d3dcompiler_47")
        dlls_after = {d["dll"]: d["mode"] for d in rm["tweaks"]["dll_overrides"]}
        self.assertNotIn("d3dcompiler_47", dlls_after)
        self.assertIn("d3d11", dlls_after)

        # Registry injection / invalid mode rejected
        for bad in ['foo"="bar', 'foo\n[Evil]', '../evil', 'bad;cmd']:
            with self.assertRaises(CompatibilityError):
                set_prefix_dll_override(self.profile, bad, "native")
        with self.assertRaises(CompatibilityError):
            set_prefix_dll_override(self.profile, "d3d9", "evil_mode")

    def test_rejects_root_execution(self) -> None:
        with mock.patch("os.geteuid", return_value=0):
            with self.assertRaises(CompatibilityError):
                set_prefix_dpi(self.profile, 120)


if __name__ == "__main__":
    unittest.main()
