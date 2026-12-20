"""Stage 6 System Integration & Cross-Layer Regression Verification Suite."""

from __future__ import annotations

import re
import subprocess
import sys
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
SERVICES_DIR = REPO_ROOT / "services"
DESKTOP_DIR = REPO_ROOT / "desktop"
CONTROL_CENTER_DIR = DESKTOP_DIR / "control-center"


def _run(cmd: list[str], *, cwd: Path = REPO_ROOT) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        cmd,
        cwd=str(cwd),
        check=False,
        capture_output=True,
        text=True,
        timeout=180,
    )


class SystemIntegrationTests(unittest.TestCase):
    def test_1_dbus_service_and_client_contracts(self) -> None:
        expected_interfaces = {
            "zethropol_applications_client.cpp": ("org.zethropol.Applications", "org.zethropol.Applications.v1"),
            "zethropol_configuration_client.cpp": ("org.zethropol.Configuration", "org.zethropol.Configuration.v1"),
            "zethropol_update_client.cpp": ("org.zethropol.Update", "org.zethropol.Update.v1"),
            "zethropol_power_client.cpp": ("org.zethropol.Power", "org.zethropol.Power.v1"),
            "zethropol_recovery_client.cpp": ("org.zethropol.Recovery", "org.zethropol.Recovery.v1"),
            "zethropol_security_client.cpp": ("org.zethropol.Security", "org.zethropol.Security.v1"),
            "zethropol_monitoring_client.cpp": ("org.zethropol.Monitoring", "org.zethropol.Monitoring.v1"),
            "zethropol_services_client.cpp": ("org.zethropol.Services", "org.zethropol.Services.v1"),
        }
        core_dir = CONTROL_CENTER_DIR / "src" / "core"
        for filename, (bus_name, iface) in expected_interfaces.items():
            cpp = (core_dir / filename).read_text(encoding="utf-8")
            self.assertIn(bus_name, cpp, f"{filename} missing bus name {bus_name}")
            self.assertIn(iface, cpp, f"{filename} missing interface {iface}")
            matches = list(SERVICES_DIR.glob(f"*/deployment/dbus/{bus_name}.conf"))
            self.assertTrue(matches, f"Missing D-Bus policy file for {bus_name}")

    def test_2_polkit_policies_and_recovery_safety_locks(self) -> None:
        policies = list(SERVICES_DIR.glob("*/deployment/polkit/*.policy")) + list(
            SERVICES_DIR.glob("*/diagnostics-helper/polkit/*.policy")
        )
        self.assertGreaterEqual(len(policies), 6)
        for policy_path in policies:
            text = policy_path.read_text(encoding="utf-8")
            self.assertIn("<allow_active>auth_admin", text, f"Expected auth_admin in {policy_path}")

        recovery_rs = (SERVICES_DIR / "recovery" / "src" / "recovery_service.rs").read_text(encoding="utf-8")
        self.assertNotRegex(
            recovery_rs,
            r"rollback_execution_enabled\s*:\s*true",
            "CRITICAL: rollback_execution_enabled must remain false",
        )
        self.assertNotRegex(
            recovery_rs,
            r"repair_execution_enabled\s*:\s*true",
            "CRITICAL: repair_execution_enabled must remain false",
        )

    def test_3_systemd_lifecycle_and_dependencies(self) -> None:
        res = _run([sys.executable, "-m", "unittest", "services/systemd/test_service_dependencies.py"])
        self.assertEqual(res.returncode, 0, f"systemd dependency tests failed:\n{res.stdout}\n{res.stderr}")

    def test_4_control_center_clients_and_qtest(self) -> None:
        cmake = (CONTROL_CENTER_DIR / "CMakeLists.txt").read_text(encoding="utf-8")
        for client in (
            "zethropol_applications_client.cpp",
            "zethropol_configuration_client.cpp",
            "zethropol_update_client.cpp",
            "zethropol_power_client.cpp",
            "zethropol_recovery_client.cpp",
            "zethropol_security_client.cpp",
            "zethropol_monitoring_client.cpp",
            "zethropol_services_client.cpp",
        ):
            self.assertIn(client, cmake, f"{client} not registered in Control Center CMakeLists.txt")

        build_dir = CONTROL_CENTER_DIR / "build"
        if (build_dir / "CTestTestfile.cmake").is_file():
            res = _run(
                [
                    "ctest",
                    "--test-dir",
                    str(build_dir),
                    "-R",
                    "control_center_dbus_clients_test",
                    "--output-on-failure",
                ]
            )
            self.assertEqual(res.returncode, 0, f"Control Center QTest failed:\n{res.stdout}\n{res.stderr}")

    def test_5_theme_and_ui_contracts(self) -> None:
        self.assertTrue((DESKTOP_DIR / "theme" / "CMakeLists.txt").is_file())
        self.assertTrue((CONTROL_CENTER_DIR / "qml" / "Main.qml").is_file())
        self.assertTrue((CONTROL_CENTER_DIR / "qml" / "SystemState.qml").is_file())
        self.assertTrue((SERVICES_DIR / "phone-bridge" / "src" / "DesktopNotificationListener.cpp").is_file())

    def test_6_python_and_rust_core_regression_suites(self) -> None:
        py_suites = [
            [sys.executable, "-m", "unittest", "discover", "-s", "services/configuration/tests"],
            [sys.executable, "-m", "unittest", "discover", "-s", "services/update/tests"],
            [sys.executable, "-m", "unittest", "discover", "-s", "services/applications/tests"],
            [sys.executable, "-m", "unittest", "tests/test_desktop_compatibility.py"],
        ]
        for cmd in py_suites:
            res = _run(cmd)
            self.assertEqual(res.returncode, 0, f"Failed {' '.join(cmd)}:\n{res.stdout}\n{res.stderr}")

        rust_manifests = [
            "services/hardware/Cargo.toml",
            "services/hardware/diagnostics-helper/Cargo.toml",
            "services/diagnostics/Cargo.toml",
            "services/power/Cargo.toml",
            "services/recovery/Cargo.toml",
        ]
        for manifest in rust_manifests:
            res = _run(["cargo", "test", "--offline", "--manifest-path", manifest])
            self.assertEqual(res.returncode, 0, f"Cargo test failed for {manifest}:\n{res.stdout}\n{res.stderr}")


if __name__ == "__main__":
    unittest.main()
