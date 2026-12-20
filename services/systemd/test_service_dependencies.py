"""Validates Zethropol OS systemd service dependency DAG and zethropol.target lifecycle."""

from __future__ import annotations

import configparser
from pathlib import Path
import unittest

REPO_ROOT = Path(__file__).resolve().parents[2]
SERVICES_DIR = REPO_ROOT / "services"
TARGET_FILE = SERVICES_DIR / "systemd" / "zethropol.target"

CORE_SERVICES = {
    "zethropol-hardware.service",
    "zethropol-security.service",
    "zethropol-services.service",
    "zethropol-configuration.service",
    "zethropol-monitoring.service",
    "zethropol-power.service",
    "zethropol-performance.service",
    "zethropol-diagnostics.service",
    "zethropol-recovery.service",
    "zethropol-update.service",
    "zethropol-applications.service",
}

EXPECTED_DEPS = {
    "zethropol-configuration.service": {"zethropol-security.service"},
    "zethropol-monitoring.service": {"zethropol-hardware.service"},
    "zethropol-power.service": {"zethropol-hardware.service"},
    "zethropol-performance.service": {"zethropol-hardware.service", "zethropol-power.service"},
    "zethropol-diagnostics.service": {"zethropol-hardware.service", "zethropol-monitoring.service"},
    "zethropol-recovery.service": {"zethropol-configuration.service"},
    "zethropol-update.service": {"zethropol-security.service", "zethropol-recovery.service"},
}


def _parse_unit(path: Path) -> configparser.ConfigParser:
    cp = configparser.ConfigParser(interpolation=None, strict=False)
    cp.read(path, encoding="utf-8")
    return cp


class SystemdDependencyLifecycleTests(unittest.TestCase):
    def _load_all_units(self) -> dict[str, configparser.ConfigParser]:
        units: dict[str, configparser.ConfigParser] = {}
        for p in SERVICES_DIR.glob("*/deployment/systemd/zethropol-*.service"):
            units[p.name] = _parse_unit(p)
        return units

    def test_zethropol_target_includes_all_core_services(self) -> None:
        self.assertTrue(TARGET_FILE.is_file(), f"Missing {TARGET_FILE}")
        cp = _parse_unit(TARGET_FILE)
        wants = set(cp.get("Unit", "Wants", fallback="").split())
        self.assertTrue(CORE_SERVICES.issubset(wants), f"Missing from zethropol.target: {CORE_SERVICES - wants}")

    def test_core_services_part_of_target_and_expected_dependencies(self) -> None:
        units = self._load_all_units()
        for name in CORE_SERVICES:
            self.assertIn(name, units, f"Core service unit missing: {name}")
            cp = units[name]
            self.assertEqual(cp.get("Unit", "PartOf", fallback="").strip(), "zethropol.target", name)
            after = set(cp.get("Unit", "After", fallback="").split())
            wants = set(cp.get("Unit", "Wants", fallback="").split())
            for dep in EXPECTED_DEPS.get(name, set()):
                self.assertIn(dep, after, f"{name} missing After={dep}")
                self.assertIn(dep, wants, f"{name} missing Wants={dep}")

    def test_dependency_graph_is_strictly_acyclic(self) -> None:
        units = self._load_all_units()
        graph: dict[str, set[str]] = {}
        for name, cp in units.items():
            deps = set(cp.get("Unit", "After", fallback="").split()) | set(cp.get("Unit", "Wants", fallback="").split())
            graph[name] = {d for d in deps if d in units}

        # DFS cycle detection
        state: dict[str, int] = {}  # 0=unvisited, 1=visiting, 2=done

        def visit(node: str) -> None:
            st = state.get(node, 0)
            if st == 1:
                self.fail(f"Circular systemd dependency detected involving {node}")
            if st == 2:
                return
            state[node] = 1
            for nxt in graph.get(node, set()):
                visit(nxt)
            state[node] = 2

        for node in graph:
            visit(node)


if __name__ == "__main__":
    unittest.main()
