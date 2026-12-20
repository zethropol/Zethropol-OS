"""Unified architectural verification for Install, Update, and Rollback processes (Stage 2 - Item 4)."""

from __future__ import annotations

import configparser
from pathlib import Path
import re
import unittest

REPO_ROOT = Path(__file__).resolve().parents[1]
BASE_PKG_DIR = REPO_ROOT / "packages" / "zethropol-base"
SYSTEMD_TARGET = REPO_ROOT / "services" / "systemd" / "zethropol.target"
RECOVERY_RS = REPO_ROOT / "services" / "recovery" / "src" / "recovery_service.rs"
RECOVERY_UNIT = REPO_ROOT / "services" / "recovery" / "deployment" / "systemd" / "zethropol-recovery.service"
CONFIG_UNIT = REPO_ROOT / "services" / "configuration" / "deployment" / "systemd" / "zethropol-configuration.service"
DOCS_DIR = REPO_ROOT / "docs"


def _parse_unit(path: Path) -> configparser.ConfigParser:
    cp = configparser.ConfigParser(interpolation=None, strict=False)
    cp.read(path, encoding="utf-8")
    return cp


class UnifiedInstallUpdateRollbackTests(unittest.TestCase):
    def test_install_base_package_identity_and_dependencies(self) -> None:
        pkgbuild = (BASE_PKG_DIR / "PKGBUILD").read_text(encoding="utf-8")
        for required_dep in ("filesystem", "systemd", "pacman", "btrfs-progs", "snapper", "snap-pac"):
            self.assertIn(f'"{required_dep}"', pkgbuild, f"zethropol-base missing required dependency: {required_dep}")

        os_release = (BASE_PKG_DIR / "os-release").read_text(encoding="utf-8")
        self.assertIn("ID=zethropol", os_release)
        self.assertIn("ID_LIKE=arch", os_release)
        self.assertNotIn("cachy", os_release.lower(), "os-release must not contain CachyOS branding")

    def test_install_base_target_matches_systemd_target(self) -> None:
        base_target = (BASE_PKG_DIR / "zethropol.target").read_text(encoding="utf-8")
        sys_target = SYSTEMD_TARGET.read_text(encoding="utf-8")
        self.assertEqual(base_target, sys_target, "packages/zethropol-base/zethropol.target drifted from services/systemd/zethropol.target")

    def test_update_and_recovery_lifecycle_coupling(self) -> None:
        target_cp = _parse_unit(SYSTEMD_TARGET)
        wants = set(target_cp.get("Unit", "Wants", fallback="").split())
        self.assertIn("zethropol-configuration.service", wants)
        self.assertIn("zethropol-recovery.service", wants)
        self.assertIn("zethropol-security.service", wants)

        cfg_cp = _parse_unit(CONFIG_UNIT)
        self.assertEqual(cfg_cp.get("Unit", "PartOf", fallback="").strip(), "zethropol.target")
        self.assertIn("zethropol-security.service", cfg_cp.get("Unit", "After", fallback="").split())

        rec_cp = _parse_unit(RECOVERY_UNIT)
        self.assertEqual(rec_cp.get("Unit", "PartOf", fallback="").strip(), "zethropol.target")
        self.assertIn("zethropol-configuration.service", rec_cp.get("Unit", "After", fallback="").split())
        self.assertIn("zethropol-configuration.service", rec_cp.get("Unit", "Wants", fallback="").split())

    def test_unified_architecture_documents_present(self) -> None:
        required_docs = (
            "ARCHITECTURE.md",
            "ARCH_BASE_TRANSITION.md",
            "INSTALL_UPDATE_ROLLBACK_ARCHITECTURE.md",
            "PRE_UPDATE_SNAPSHOT_VERIFICATION.md",
            "POST_UPDATE_RECOVERY_SCENARIOS.md",
            "NON_DESTRUCTIVE_REPAIR_POLICY.md",
            "RECOVERY_FAILURE_TEST_MATRIX.md",
        )
        for doc in required_docs:
            p = DOCS_DIR / doc
            self.assertTrue(p.is_file() and p.stat().st_size > 0, f"Missing or empty architecture doc: {doc}")

    def test_recovery_execution_safety_locks_enforced(self) -> None:
        content = RECOVERY_RS.read_text(encoding="utf-8")
        self.assertIn("rollback_execution_enabled: false", content)
        self.assertIn("repair_execution_enabled: false", content)
        self.assertIsNone(
            re.search(r"rollback_execution_enabled\s*[:=]\s*true", content),
            "SECURITY VIOLATION: rollback_execution_enabled must remain false",
        )
        self.assertIsNone(
            re.search(r"repair_execution_enabled\s*[:=]\s*true", content),
            "SECURITY VIOLATION: repair_execution_enabled must remain false",
        )


if __name__ == "__main__":
    unittest.main()
