"""Stage 9 (Zethropol Desktop Experience) end-to-end integration verification."""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]
CONFIG_ROOT = REPO_ROOT / "services" / "configuration"
EXP_ROOT = REPO_ROOT / "desktop" / "experience"

for p in (CONFIG_ROOT, EXP_ROOT):
    if str(p) not in sys.path:
        sys.path.insert(0, str(p))

from zethropol_config.schema import SCHEMA, get_spec
from zethropol_desktop_experience import DesktopExperienceCoordinator, DesktopNotification


class Stage9DesktopExperienceIntegrationTests(unittest.TestCase):
    def test_configuration_schema_contains_stage9_keys(self) -> None:
        expected_keys = (
            "user.ui.theme",
            "user.notifications.enabled",
            "user.desktop.adaptive_mode",
            "user.desktop.widget_opacity",
            "user.desktop.window_glow_enabled",
            "user.desktop.notification_bridge_enabled",
            "user.desktop.dnd_on_fullscreen",
            "system.product.tier",
        )
        for key in expected_keys:
            self.assertIn(key, SCHEMA)

        tier_spec = get_spec("system.product.tier")
        self.assertEqual(tier_spec.scope, "system")
        self.assertTrue(tier_spec.requires_admin)
        self.assertEqual(tier_spec.default, "community")

    def test_coordinator_uses_configuration_defaults(self) -> None:
        defaults = {k: spec.default for k, spec in SCHEMA.items()}
        coord = DesktopExperienceCoordinator(defaults)
        snap = coord.status_snapshot()
        self.assertEqual(snap["theme"], "orbit-chrome-neon-navy")
        self.assertEqual(snap["tier"], "community")
        self.assertEqual(snap["decision"]["active_mode"], "balanced")

    def test_docs_and_theme_artifacts_exist(self) -> None:
        doc = (REPO_ROOT / "docs" / "DESKTOP_EXPERIENCE.md").read_text(encoding="utf-8")
        self.assertIn("Orbit Chrome", doc)
        self.assertIn("DesktopFeatureGate", doc)
        self.assertIn("system.product.tier", doc)
        self.assertTrue((REPO_ROOT / "desktop" / "theme" / "CMakeLists.txt").is_file())
        self.assertTrue((REPO_ROOT / "desktop" / "hub" / "CMakeLists.txt").is_file())

    def test_recovery_locks_remain_false(self) -> None:
        recovery_src = (
            REPO_ROOT / "services" / "recovery" / "src" / "recovery_service.rs"
        ).read_text(encoding="utf-8")
        self.assertIn("rollback_execution_enabled: false", recovery_src)
        self.assertIn("repair_execution_enabled: false", recovery_src)


if __name__ == "__main__":
    unittest.main()
