"""Stage 5 desktop component, package, and D-Bus service compatibility verification."""

from __future__ import annotations

import re
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
DESKTOP_DIR = REPO_ROOT / "desktop"
PACKAGES_DIR = REPO_ROOT / "packages"
SERVICES_DIR = REPO_ROOT / "services"

WIDGET_PACKAGE_ALIASES = {
    "earthquake": "zethropol-earthquake-widget",
    "notes": "zethropol-notes-widget",
    "quick-access": "zethropol-quick-access-widget",
    "quick-launch": "zethropol-quick-launch-widget",
}
NON_PACKAGED_VARIANTS = {"tv-win7"}


class DesktopCompatibilityTests(unittest.TestCase):
    def _desktop_components(self) -> list[Path]:
        return sorted(p for p in DESKTOP_DIR.iterdir() if p.is_dir())

    def test_all_desktop_components_have_valid_cmake_project(self) -> None:
        components = self._desktop_components()
        self.assertGreaterEqual(len(components), 21)
        for comp in components:
            cmake = comp / "CMakeLists.txt"
            self.assertTrue(cmake.is_file(), f"Missing CMakeLists.txt in {comp.name}")
            text = cmake.read_text(encoding="utf-8")
            self.assertRegex(
                text,
                r"project\s*\(",
                f"CMakeLists.txt in {comp.name} must declare project()",
            )

    def test_packaged_desktop_components_have_valid_pkgbuild_metadata(self) -> None:
        for comp in self._desktop_components():
            if comp.name in NON_PACKAGED_VARIANTS:
                continue
            pkg_name = WIDGET_PACKAGE_ALIASES.get(comp.name, f"zethropol-{comp.name}")
            pkg_dir = PACKAGES_DIR / pkg_name
            self.assertTrue(pkg_dir.is_dir(), f"Missing package dir {pkg_name} for desktop/{comp.name}")
            pkgbuild = pkg_dir / "PKGBUILD"
            self.assertTrue(pkgbuild.is_file(), f"Missing PKGBUILD in {pkg_name}")
            content = pkgbuild.read_text(encoding="utf-8")
            self.assertRegex(content, r"(?m)^pkgname=", f"Missing pkgname in {pkg_name}/PKGBUILD")
            self.assertRegex(content, r"(?m)^pkgver=", f"Missing pkgver in {pkg_name}/PKGBUILD")
            self.assertRegex(content, r"(?m)^pkgrel=", f"Missing pkgrel in {pkg_name}/PKGBUILD")

    def test_control_center_dbus_clients_match_defined_services(self) -> None:
        core_dir = DESKTOP_DIR / "control-center" / "src" / "core"
        referenced_services: set[str] = set()
        for cpp in core_dir.glob("*.cpp"):
            text = cpp.read_text(encoding="utf-8")
            for match in re.findall(r'"(org\.zethropol\.[A-Z][A-Za-z0-9]+)"', text):
                referenced_services.add(match)

        self.assertGreaterEqual(len(referenced_services), 8)
        defined_dbus_files = {
            p.stem for p in SERVICES_DIR.glob("*/deployment/dbus/org.zethropol.*")
        }
        for svc_name in sorted(referenced_services):
            self.assertIn(
                svc_name,
                defined_dbus_files,
                f"Control Center references {svc_name} but no deployment D-Bus definition exists under services/",
            )


if __name__ == "__main__":
    unittest.main()
