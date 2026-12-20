"""Unit tests for isolated Wine runtime & dependency manager (Winetricks)."""

from __future__ import annotations

import fcntl
import os
from pathlib import Path
import tempfile
import unittest
from unittest import mock

from zethropol_compat.config import CompatibilityError, ProfileMetadata, prefix_dir, write_profile_metadata
from zethropol_compat.probe import WineRuntimeInfo
from zethropol_compat.runtime import (
    build_runtime_plan,
    get_prefix_runtime_status,
    get_runtime_catalog,
    install_prefix_runtime,
    remove_prefix_runtime,
)


def _fake_wine_wow64() -> WineRuntimeInfo:
    return WineRuntimeInfo(
        binary="/usr/bin/wine",
        version="wine-11.23",
        supports_native_win32=False,
        supports_wow64=True,
        mode="wow64-only",
    )


def _fake_winetricks() -> dict:
    return {
        "available": True,
        "binary": "/usr/bin/winetricks",
        "version": "20260125",
        "reason": "",
    }


class RuntimeManagerTests(unittest.TestCase):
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
        self.profile = "test-win64"
        self.pfx = prefix_dir(self.profile)
        (self.pfx / "drive_c" / "windows" / "system32").mkdir(parents=True, exist_ok=True)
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

    def test_catalog_contains_expected_five_components(self) -> None:
        ids = [c["id"] for c in get_runtime_catalog()]
        self.assertEqual(ids, ["vcrun2022", "dotnet48", "dotnetdesktop8", "corefonts", "d3dcompiler_47"])

    def test_dotnet48_is_marked_unsupported_on_wine11_wow64(self) -> None:
        status = get_prefix_runtime_status(
            self.profile,
            wine_info=_fake_wine_wow64(),
            wt_info=_fake_winetricks(),
        )
        by_id = {c["id"]: c for c in status["components"]}
        self.assertEqual(by_id["dotnet48"]["status"], "unsupported")
        self.assertFalse(by_id["dotnet48"]["supported"])
        self.assertEqual(by_id["vcrun2022"]["status"], "not_installed")
        self.assertTrue(by_id["dotnetdesktop8"]["supported"])

        plan = build_runtime_plan(
            self.profile,
            "dotnet48",
            wine_info=_fake_wine_wow64(),
            wt_info=_fake_winetricks(),
        )
        self.assertFalse(plan["supported"])
        with self.assertRaises(CompatibilityError):
            install_prefix_runtime(
                self.profile,
                "dotnet48",
                wine_info=_fake_wine_wow64(),
                wt_info=_fake_winetricks(),
            )

    def test_mock_install_success_updates_status_and_isolates_wineprefix(self) -> None:
        captured: dict = {}

        def fake_runner(cmd: list[str], env: dict[str, str], timeout: int) -> tuple[int, str, str]:
            captured["cmd"] = cmd
            captured["WINEPREFIX"] = env.get("WINEPREFIX")
            (self.pfx / "winetricks.log").write_text("vcrun2022\n", encoding="utf-8")
            return 0, "installed vcrun2022", ""

        res = install_prefix_runtime(
            self.profile,
            "vcrun2022",
            wine_info=_fake_wine_wow64(),
            wt_info=_fake_winetricks(),
            runner_fn=fake_runner,
        )
        self.assertTrue(res["operation"]["success"])
        self.assertEqual(captured["cmd"], ["/usr/bin/winetricks", "-q", "vcrun2022"])
        self.assertEqual(captured["WINEPREFIX"], str(self.pfx))
        by_id = {c["id"]: c for c in res["status"]["components"]}
        self.assertEqual(by_id["vcrun2022"]["status"], "installed")

    def test_failed_install_records_error_without_unsafe_rollback(self) -> None:
        def failing_runner(cmd: list[str], env: dict[str, str], timeout: int) -> tuple[int, str, str]:
            return 1, "", "simulated download failure"

        res = install_prefix_runtime(
            self.profile,
            "corefonts",
            wine_info=_fake_wine_wow64(),
            wt_info=_fake_winetricks(),
            runner_fn=failing_runner,
        )
        self.assertFalse(res["operation"]["success"])
        self.assertFalse(res["operation"]["rollback_performed"])
        self.assertIn("simulated download failure", res["operation"]["error"])
        by_id = {c["id"]: c for c in res["status"]["components"]}
        self.assertEqual(by_id["corefonts"]["status"], "error")

    def test_concurrent_install_on_same_prefix_is_blocked_by_lock(self) -> None:
        lock_path = self.pfx / ".zethropol-runtime.lock"
        with open(lock_path, "a+", encoding="utf-8") as lock_f:
            fcntl.flock(lock_f.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
            try:
                with self.assertRaises(CompatibilityError):
                    install_prefix_runtime(
                        self.profile,
                        "d3dcompiler_47",
                        wine_info=_fake_wine_wow64(),
                        wt_info=_fake_winetricks(),
                    )
            finally:
                fcntl.flock(lock_f.fileno(), fcntl.LOCK_UN)

    def test_rejects_root_execution_and_reports_remove_unsupported(self) -> None:
        with mock.patch("os.geteuid", return_value=0):
            with self.assertRaises(CompatibilityError):
                install_prefix_runtime(
                    self.profile,
                    "vcrun2022",
                    wine_info=_fake_wine_wow64(),
                    wt_info=_fake_winetricks(),
                )
        rm = remove_prefix_runtime(self.profile, "vcrun2022")
        self.assertFalse(rm["supported"])
        self.assertFalse(rm["success"])


if __name__ == "__main__":
    unittest.main()
