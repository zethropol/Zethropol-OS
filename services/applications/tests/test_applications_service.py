"""Unit tests for Zethropol OS Applications Service (read-only inventory and D-Bus)."""

from __future__ import annotations

import json
import sys
import tempfile
import unittest
from pathlib import Path

SERVICE_ROOT = Path(__file__).resolve().parent.parent
if str(SERVICE_ROOT) not in sys.path:
    sys.path.insert(0, str(SERVICE_ROOT))

from zethropol_applications.dbus_service import (
    ApplicationsDBusAdapter,
    DBUS_BUS_NAME,
    DBUS_INTERFACE,
)
from zethropol_applications.inventory import validate_app_id


class ApplicationsServiceTests(unittest.TestCase):
    def _write_desktop(self, directory: Path, filename: str, body: str) -> None:
        (directory / filename).write_text(body, encoding="utf-8")

    def test_inventory_lists_filters_and_searches_safely(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            d = Path(td)
            self._write_desktop(
                d,
                "org.zethropol.ControlCenter.desktop",
                "[Desktop Entry]\nType=Application\nName=Zethropol Control Center\n"
                "Comment=System settings\nIcon=zethropol\nCategories=System;Settings;\n",
            )
            self._write_desktop(
                d,
                "hidden.desktop",
                "[Desktop Entry]\nType=Application\nName=Hidden App\nNoDisplay=true\n",
            )
            self._write_desktop(
                d,
                "link.desktop",
                "[Desktop Entry]\nType=Link\nName=Not An App\n",
            )

            adapter = ApplicationsDBusAdapter(search_dirs=[d])
            state = json.loads(adapter.get_state())
            self.assertTrue(state["success"])
            self.assertTrue(state["data"]["read_only"])
            self.assertEqual(state["data"]["count"], 1)

            listed = json.loads(adapter.list_applications())
            self.assertEqual(listed["data"]["count"], 1)
            self.assertEqual(listed["data"]["applications"][0]["id"], "org.zethropol.ControlCenter")

            found = json.loads(adapter.search_applications("settings"))
            self.assertEqual(found["data"]["count"], 1)

            detail = json.loads(adapter.get_application("org.zethropol.ControlCenter"))
            self.assertTrue(detail["success"])
            self.assertEqual(detail["data"]["name"], "Zethropol Control Center")

            bad_id = json.loads(adapter.get_application("../etc/passwd"))
            self.assertFalse(bad_id["success"])
            self.assertEqual(bad_id["code"], "INVALID_APP_ID")

            missing = json.loads(adapter.get_application("nonexistent"))
            self.assertFalse(missing["success"])
            self.assertEqual(missing["code"], "APP_NOT_FOUND")

    def test_validate_app_id_and_deployment_contracts(self) -> None:
        self.assertTrue(validate_app_id("org.zethropol.ControlCenter"))
        for bad in ("", "../x", "a/b", "-flag", "a" * 200):
            self.assertFalse(validate_app_id(bad), bad)

        conf = (SERVICE_ROOT / "deployment/dbus/org.zethropol.Applications.conf").read_text(encoding="utf-8")
        unit = (SERVICE_ROOT / "deployment/systemd/zethropol-applications.service").read_text(encoding="utf-8")
        self.assertIn(DBUS_BUS_NAME, conf)
        self.assertIn(DBUS_INTERFACE, conf)
        self.assertIn("PartOf=zethropol.target", unit)
        self.assertIn("ProtectSystem=strict", unit)


if __name__ == "__main__":
    unittest.main()
