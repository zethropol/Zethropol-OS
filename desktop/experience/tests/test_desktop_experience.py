"""Unit tests for Zethropol Desktop Experience (Stage 9)."""

from __future__ import annotations

import json
import subprocess
import sys
import unittest
from pathlib import Path

EXP_ROOT = Path(__file__).resolve().parents[1]
if str(EXP_ROOT) not in sys.path:
    sys.path.insert(0, str(EXP_ROOT))

from zethropol_desktop_experience import (
    AdaptiveDesktopEngine,
    DesktopContext,
    DesktopExperienceCoordinator,
    DesktopFeatureGate,
    DesktopNotification,
    NotificationHub,
    ProductTier,
)


class TierGatingTests(unittest.TestCase):
    def test_fail_closed_unknown_feature(self) -> None:
        gate = DesktopFeatureGate(ProductTier.ENTERPRISE)
        self.assertFalse(gate.is_enabled("desktop.nonexistent.feature"))

    def test_community_pro_enterprise_hierarchy(self) -> None:
        comm = DesktopFeatureGate("community")
        pro = DesktopFeatureGate("pro")
        ent = DesktopFeatureGate("enterprise")

        self.assertTrue(comm.is_enabled("desktop.theme.orbit_chrome"))
        self.assertFalse(comm.is_enabled("desktop.adaptive.advanced_profiles"))
        self.assertFalse(comm.is_enabled("desktop.policy.managed_lock"))

        self.assertTrue(pro.is_enabled("desktop.adaptive.advanced_profiles"))
        self.assertTrue(pro.is_enabled("desktop.notifications.phone_bridge_sync"))
        self.assertFalse(pro.is_enabled("desktop.policy.managed_lock"))

        self.assertTrue(ent.is_enabled("desktop.policy.managed_lock"))
        self.assertTrue(ent.is_enabled("desktop.telemetry.fleet_overlay"))


class AdaptiveDesktopTests(unittest.TestCase):
    def test_auto_low_battery_triggers_power_saver(self) -> None:
        engine = AdaptiveDesktopEngine()
        decision = engine.evaluate(DesktopContext(on_battery=True, battery_percent=20, tier="community"))
        self.assertEqual(decision.active_mode, "power-saver")
        self.assertEqual(decision.animation_level, "minimal")
        self.assertFalse(decision.window_glow)
        self.assertEqual(decision.widget_refresh_scale, 2.0)

    def test_community_downgrades_advanced_mode_to_balanced(self) -> None:
        engine = AdaptiveDesktopEngine()
        decision = engine.evaluate(DesktopContext(user_mode="gaming", tier="community"))
        self.assertEqual(decision.active_mode, "balanced")
        self.assertTrue(decision.tier_downgraded)

    def test_pro_allows_auto_gaming_and_presentation(self) -> None:
        engine = AdaptiveDesktopEngine()
        gaming = engine.evaluate(DesktopContext(gaming_session_active=True, tier="pro"))
        self.assertEqual(gaming.active_mode, "gaming")
        self.assertTrue(gaming.dnd_active)
        self.assertFalse(gaming.tier_downgraded)

        pres = engine.evaluate(DesktopContext(presentation_active=True, tier="pro"))
        self.assertEqual(pres.active_mode, "presentation")
        self.assertTrue(pres.dnd_active)
        self.assertFalse(pres.window_glow)


class NotificationHubTests(unittest.TestCase):
    def test_widget_notification_queued_in_dnd_while_critical_system_bypasses(self) -> None:
        engine = AdaptiveDesktopEngine()
        hub = NotificationHub()
        gaming = engine.evaluate(DesktopContext(gaming_session_active=True, tier="pro"))

        widget_res = hub.route(
            DesktopNotification(
                source_type="widget",
                source_id="zethropol-weather",
                category="weather",
                title="Hava Durumu",
                body="Akşam yağmur bekleniyor.",
                priority="normal",
            ),
            gaming,
        )
        self.assertFalse(widget_res.delivered_desktop)
        self.assertTrue(widget_res.queued_for_digest)
        self.assertEqual(len(hub.digest_queue), 1)

        sec_res = hub.route(
            DesktopNotification(
                source_type="system",
                source_id="zethropol-security",
                category="security",
                title="Güvenlik Uyarısı",
                body="Yetkisiz erişim denemesi engellendi.",
                priority="normal",
            ),
            gaming,
        )
        self.assertTrue(sec_res.delivered_desktop)
        self.assertTrue(sec_res.forwarded_phone_bridge)
        self.assertEqual(sec_res.reason, "critical-bypass-dnd")
        self.assertEqual(hub.clear_digest(), 1)

    def test_community_does_not_forward_to_phone_bridge(self) -> None:
        coord = DesktopExperienceCoordinator({"system.product.tier": "community"})
        res = coord.route_notification(
            DesktopNotification(
                source_type="widget",
                source_id="zethropol-tekno-haber",
                category="news",
                title="Tekno Haber",
                body="Yeni sürüm yayımlandı.",
            )
        )
        self.assertTrue(res.delivered_desktop)
        self.assertFalse(res.forwarded_phone_bridge)


class CliTests(unittest.TestCase):
    def test_cli_status_and_features_json(self) -> None:
        cli = EXP_ROOT / "bin" / "zethropol-desktop-experience"
        proc = subprocess.run(
            [sys.executable, str(cli), "--tier", "pro", "--gaming", "status"],
            capture_output=True,
            text=True,
            check=True,
        )
        payload = json.loads(proc.stdout)
        self.assertEqual(payload["tier"], "pro")
        self.assertEqual(payload["decision"]["active_mode"], "gaming")


if __name__ == "__main__":
    unittest.main()
