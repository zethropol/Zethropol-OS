"""Unit tests for Zethropol OS Configuration Service (docs/CONFIGURATION.md contract)."""

from __future__ import annotations

from pathlib import Path
import tempfile
import unittest

from zethropol_config.schema import ConfigurationError
from zethropol_config.store import ConfigurationService


class ConfigurationServiceTests(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.tmp_path = Path(self._tmp.name)
        self.sys_cfg = self.tmp_path / "etc" / "system.json"
        self.usr_cfg = self.tmp_path / "home" / "user.json"

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def test_missing_config_returns_predictable_defaults(self) -> None:
        svc = ConfigurationService(system_config_path=self.sys_cfg, user_config_path=self.usr_cfg)
        st = svc.get_state()
        self.assertEqual(st["active"]["system.update.channel"]["value"], "stable")
        self.assertEqual(st["active"]["system.update.channel"]["source"], "default")
        self.assertTrue(st["active"]["system.update.require_pre_snapshot"]["value"])
        self.assertEqual(st["active"]["user.ui.theme"]["value"], "orbit-chrome-neon-navy")

    def test_user_config_writes_without_admin_and_creates_backup(self) -> None:
        svc = ConfigurationService(system_config_path=self.sys_cfg, user_config_path=self.usr_cfg)
        res1 = svc.apply_changes({"user.notifications.enabled": False})
        self.assertTrue(res1["applied"])
        self.assertFalse(svc.get_value("user.notifications.enabled")["value"])

        res2 = svc.apply_changes({"user.notifications.enabled": True})
        self.assertTrue(res2["applied"])
        self.assertTrue(self.usr_cfg.with_suffix(".json.bak").is_file())

    def test_system_config_requires_authorization_fail_closed(self) -> None:
        svc_denied = ConfigurationService(system_config_path=self.sys_cfg, user_config_path=self.usr_cfg)
        with self.assertRaises(ConfigurationError) as ctx:
            svc_denied.apply_changes({"system.update.channel": "testing"})
        self.assertEqual(ctx.exception.code, "AUTHORIZATION_DENIED")
        self.assertFalse(self.sys_cfg.exists())

        svc_allowed = ConfigurationService(
            system_config_path=self.sys_cfg,
            user_config_path=self.usr_cfg,
            authorizer=lambda action: action == "org.zethropol.configuration.modify_system",
        )
        res = svc_allowed.apply_changes(
            {"system.update.channel": "testing", "system.recovery.auto_snapshot_retention": 15}
        )
        self.assertTrue(res["applied"])
        self.assertEqual(svc_allowed.get_value("system.update.channel")["value"], "testing")
        self.assertEqual(svc_allowed.get_value("system.recovery.auto_snapshot_retention")["value"], 15)

    def test_invalid_unknown_and_unsupported_values_rejected(self) -> None:
        svc = ConfigurationService(
            system_config_path=self.sys_cfg,
            user_config_path=self.usr_cfg,
            authorizer=lambda _: True,
        )
        for bad in (
            {"nonexistent.key": "x"},
            {"system.update.channel": "nightly"},
            {"system.recovery.auto_snapshot_retention": 999},
            {"system.update.require_pre_snapshot": "yes"},
        ):
            with self.assertRaises(ConfigurationError):
                svc.apply_changes(bad)

    def test_corrupt_config_fails_safely_and_symlink_rejected(self) -> None:
        self.usr_cfg.parent.mkdir(parents=True, exist_ok=True)
        self.usr_cfg.write_text("{corrupt json", encoding="utf-8")
        svc = ConfigurationService(system_config_path=self.sys_cfg, user_config_path=self.usr_cfg)
        st = svc.get_state()
        self.assertTrue(len(st["warnings"]) > 0)
        with self.assertRaises(ConfigurationError) as ctx:
            svc.apply_changes({"user.notifications.enabled": False})
        self.assertEqual(ctx.exception.code, "CORRUPT_EXISTING_CONFIG")

        # Symlink rejected
        real_file = self.tmp_path / "real.json"
        real_file.write_text("{}", encoding="utf-8")
        link_cfg = self.tmp_path / "link.json"
        link_cfg.symlink_to(real_file)
        svc_link = ConfigurationService(system_config_path=self.sys_cfg, user_config_path=link_cfg)
        with self.assertRaises(ConfigurationError) as ctx2:
            svc_link.get_value("user.ui.theme")
        self.assertEqual(ctx2.exception.code, "SYMLINK_REJECTED")


if __name__ == "__main__":
    unittest.main()
