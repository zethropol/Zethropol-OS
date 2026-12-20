"""Unit tests for org.zethropol.Configuration.v1 D-Bus adapter and deployment contracts."""

from __future__ import annotations

import json
import sys
import tempfile
import unittest
from pathlib import Path

SERVICE_ROOT = Path(__file__).resolve().parent.parent
if str(SERVICE_ROOT) not in sys.path:
    sys.path.insert(0, str(SERVICE_ROOT))

from zethropol_config.dbus_service import (
    ConfigurationDBusAdapter,
    DBUS_BUS_NAME,
    DBUS_INTERFACE,
    pkcheck_authorize,
    validate_bus_name,
)
from zethropol_config.schema import SCHEMA


class ConfigurationDBusTests(unittest.TestCase):
    def _first_key(self, *, requires_admin: bool) -> tuple[str, object]:
        for key, spec in SCHEMA.items():
            if spec.requires_admin == requires_admin:
                return key, spec.default
        raise AssertionError(f"No schema key found for requires_admin={requires_admin}")

    def test_validate_bus_name(self) -> None:
        self.assertTrue(validate_bus_name(":1.42"))
        self.assertTrue(validate_bus_name("org.zethropol.ControlCenter"))
        for bad in (None, "", ":1.a", "-a", "bad;id", "foo bar", "a" * 260):
            self.assertFalse(validate_bus_name(bad), f"expected invalid: {bad!r}")

    def test_pkcheck_fails_closed_for_invalid_sender_or_action(self) -> None:
        self.assertFalse(pkcheck_authorize("org.zethropol.configuration.modify_system", None))
        self.assertFalse(pkcheck_authorize("org.zethropol.configuration.modify_system", "bad;id"))
        self.assertFalse(pkcheck_authorize("org.zethropol.other.action", ":1.42"))

    def test_get_state_get_value_and_validate(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            adapter = ConfigurationDBusAdapter(
                system_config_path=Path(td) / "system.json",
                user_config_path=Path(td) / "user.json",
                authorizer_factory=lambda _sender: (lambda _action: False),
            )
            state_resp = json.loads(adapter.get_state())
            self.assertTrue(state_resp["success"])
            self.assertIn("active", state_resp["data"])

            user_key, user_val = self._first_key(requires_admin=False)
            val_resp = json.loads(adapter.get_value(user_key))
            self.assertTrue(val_resp["success"])
            self.assertEqual(val_resp["data"]["key"], user_key)

            valid_resp = json.loads(adapter.validate_changes(json.dumps({user_key: user_val})))
            self.assertTrue(valid_resp["success"])
            self.assertTrue(valid_resp["data"]["valid"])

            bad_json = json.loads(adapter.validate_changes("{not-json"))
            self.assertFalse(bad_json["success"])
            self.assertEqual(bad_json["code"], "INVALID_JSON")

    def test_apply_changes_enforces_polkit_and_emits_state_changed(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            events: list[dict] = []
            admin_key, admin_val = self._first_key(requires_admin=True)
            user_key, user_val = self._first_key(requires_admin=False)

            denied_adapter = ConfigurationDBusAdapter(
                system_config_path=Path(td) / "system.json",
                user_config_path=Path(td) / "user.json",
                authorizer_factory=lambda _sender: (lambda _action: False),
                on_state_changed=events.append,
            )
            denied = json.loads(
                denied_adapter.apply_changes(json.dumps({admin_key: admin_val}), sender=":1.10")
            )
            self.assertFalse(denied["success"])
            self.assertEqual(denied["code"], "AUTHORIZATION_DENIED")
            self.assertEqual(len(events), 0)

            user_ok = json.loads(
                denied_adapter.apply_changes(json.dumps({user_key: user_val}), sender=":1.10")
            )
            self.assertTrue(user_ok["success"])
            self.assertEqual(len(events), 1)

            allowed_adapter = ConfigurationDBusAdapter(
                system_config_path=Path(td) / "system.json",
                user_config_path=Path(td) / "user.json",
                authorizer_factory=lambda sender: (lambda _action: sender == ":1.99"),
                on_state_changed=events.append,
            )
            admin_ok = json.loads(
                allowed_adapter.apply_changes(json.dumps({admin_key: admin_val}), sender=":1.99")
            )
            self.assertTrue(admin_ok["success"])
            self.assertEqual(len(events), 2)

    def test_deployment_files_match_dbus_daemon_contract(self) -> None:
        conf = (SERVICE_ROOT / "deployment/dbus/org.zethropol.Configuration.conf").read_text(encoding="utf-8")
        dbus_svc = (SERVICE_ROOT / "deployment/dbus/org.zethropol.Configuration.service").read_text(encoding="utf-8")
        unit = (SERVICE_ROOT / "deployment/systemd/zethropol-configuration.service").read_text(encoding="utf-8")

        self.assertIn(DBUS_BUS_NAME, conf)
        self.assertIn(DBUS_INTERFACE, conf)
        self.assertIn("/usr/bin/zethropol-configuration-daemon", dbus_svc)
        self.assertIn("Type=dbus", unit)
        self.assertIn(f"BusName={DBUS_BUS_NAME}", unit)
        self.assertIn("PartOf=zethropol.target", unit)


if __name__ == "__main__":
    unittest.main()
