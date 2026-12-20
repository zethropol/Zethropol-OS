"""Unit tests for Zethropol OS Update Service (engine, D-Bus, Polkit, deployment)."""

from __future__ import annotations

import json
import sys
import tempfile
import unittest
from pathlib import Path

SERVICE_ROOT = Path(__file__).resolve().parent.parent
if str(SERVICE_ROOT) not in sys.path:
    sys.path.insert(0, str(SERVICE_ROOT))

from zethropol_update.dbus_service import (
    DBUS_BUS_NAME,
    DBUS_INTERFACE,
    UpdateDBusAdapter,
    pkcheck_authorize,
    validate_bus_name,
)
from zethropol_update.engine import (
    POLKIT_UPDATE_APPLY_ACTION,
    UpdateError,
    UpdateService,
    parse_checkupdates_output,
    validate_package_name,
)


class UpdateServiceTests(unittest.TestCase):
    def test_validate_package_name_and_parse_checkupdates(self) -> None:
        for ok in ("linux", "zethropol-base", "lib32-mesa", "gcc-libs", "python+foo"):
            self.assertTrue(validate_package_name(ok), ok)
        for bad in ("", "-Syu", "--noconfirm", "../etc", "pkg;id", "pkg name", "UPPER"):
            self.assertFalse(validate_package_name(bad), bad)

        parsed = parse_checkupdates_output(
            "linux 6.12.1-1 -> 6.12.2-1\n"
            "bad;pkg 1.0 -> 2.0\n"
            "zethropol-base 0.1.0-1 -> 0.1.0-2\n"
        )
        self.assertEqual(len(parsed), 2)
        self.assertEqual(parsed[0]["name"], "linux")
        self.assertEqual(parsed[1]["target_version"], "0.1.0-2")

    def test_build_plan_blocks_on_lock_disk_and_snapshot(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            lock = Path(td) / "db.lck"
            lock.write_text("1234", encoding="utf-8")
            svc = UpdateService(
                pacman_lock_path=lock,
                min_free_mb=2048,
                free_mb_provider=lambda: 512,
            )
            plan = svc.build_plan(["linux"], snapshot_verified=False)
            self.assertFalse(plan["ready"])
            self.assertEqual(
                set(plan["blocking_reasons"]),
                {"pacman_lock_present", "insufficient_disk_space", "pre_update_snapshot_unverified"},
            )

    def test_apply_plan_is_fail_closed_for_approval_polkit_and_toctou_lock(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            lock = Path(td) / "db.lck"
            executed: list[list[str]] = []
            svc = UpdateService(
                authorizer=lambda _a: False,
                pacman_lock_path=lock,
                free_mb_provider=lambda: 4096,
                executor=lambda pkgs: (executed.append(pkgs) or (0, "ok", "")),
            )
            plan = svc.build_plan(["linux"], snapshot_verified=True)
            self.assertTrue(plan["ready"])

            with self.assertRaises(UpdateError) as ctx:
                svc.apply_plan(plan["plan_id"], approved=False)
            self.assertEqual(ctx.exception.code, "APPROVAL_REQUIRED")

            with self.assertRaises(UpdateError) as ctx:
                svc.apply_plan(plan["plan_id"], approved=True)
            self.assertEqual(ctx.exception.code, "AUTHORIZATION_DENIED")

            # Authorize, then simulate TOCTOU lock appearing after plan creation
            svc._authorizer = lambda action: action == POLKIT_UPDATE_APPLY_ACTION
            lock.write_text("busy", encoding="utf-8")
            with self.assertRaises(UpdateError) as ctx:
                svc.apply_plan(plan["plan_id"], approved=True)
            self.assertEqual(ctx.exception.code, "PACMAN_LOCK_PRESENT")
            self.assertEqual(executed, [])

            # Clear lock -> authorized execution succeeds
            lock.unlink()
            res = svc.apply_plan(plan["plan_id"], approved=True)
            self.assertEqual(res["applied_packages"], ["linux"])
            self.assertEqual(executed, [["linux"]])

    def test_dbus_adapter_envelopes_and_state_changed(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            events: list[dict] = []
            adapter = UpdateDBusAdapter(
                authorizer_factory=lambda sender: (lambda _a: sender == ":1.77"),
                checkupdates_runner=lambda: (0, "linux 6.12.1-1 -> 6.12.2-1\n", ""),
                executor=lambda pkgs: (0, f"updated {','.join(pkgs)}", ""),
                pacman_lock_path=Path(td) / "db.lck",
                free_mb_provider=lambda: 4096,
                on_state_changed=events.append,
            )

            chk = json.loads(adapter.check_updates())
            self.assertTrue(chk["success"])
            self.assertEqual(chk["data"]["count"], 1)

            plan_resp = json.loads(
                adapter.build_plan(json.dumps({"packages": ["linux"], "snapshot_verified": True}))
            )
            self.assertTrue(plan_resp["success"])
            plan_id = plan_resp["data"]["plan_id"]

            denied = json.loads(
                adapter.apply_plan(
                    json.dumps({"plan_id": plan_id, "approved": True}),
                    sender=":1.10",
                )
            )
            self.assertFalse(denied["success"])
            self.assertEqual(denied["code"], "AUTHORIZATION_DENIED")
            self.assertEqual(len(events), 0)

            applied = json.loads(
                adapter.apply_plan(
                    json.dumps({"plan_id": plan_id, "approved": True}),
                    sender=":1.77",
                )
            )
            self.assertTrue(applied["success"])
            self.assertEqual(len(events), 1)
            self.assertEqual(events[0]["state"], "completed")

    def test_pkcheck_and_deployment_contracts(self) -> None:
        self.assertTrue(validate_bus_name(":1.50"))
        self.assertFalse(pkcheck_authorize(POLKIT_UPDATE_APPLY_ACTION, "bad;id"))
        self.assertFalse(pkcheck_authorize("org.zethropol.other", ":1.50"))

        conf = (SERVICE_ROOT / "deployment/dbus/org.zethropol.Update.conf").read_text(encoding="utf-8")
        policy = (SERVICE_ROOT / "deployment/polkit/org.zethropol.update.policy").read_text(encoding="utf-8")
        unit = (SERVICE_ROOT / "deployment/systemd/zethropol-update.service").read_text(encoding="utf-8")
        self.assertIn(DBUS_BUS_NAME, conf)
        self.assertIn(DBUS_INTERFACE, conf)
        self.assertIn(POLKIT_UPDATE_APPLY_ACTION, policy)
        self.assertIn("<allow_active>auth_admin</allow_active>", policy)
        self.assertIn("PartOf=zethropol.target", unit)


if __name__ == "__main__":
    unittest.main()
