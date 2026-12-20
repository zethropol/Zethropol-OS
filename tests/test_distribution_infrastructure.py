"""Stage 7 distribution, archiso profile, first-boot, and package sync verification."""

from __future__ import annotations

import subprocess
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
ISO_DIR = REPO_ROOT / "iso"
PACKAGES_DIR = REPO_ROOT / "packages"
SCRIPTS_DIR = REPO_ROOT / "scripts"


class DistributionInfrastructureTests(unittest.TestCase):
    def test_archiso_profile_and_packages_contract(self) -> None:
        profile = (ISO_DIR / "profiledef.sh").read_text(encoding="utf-8")
        self.assertIn('iso_name="zethropol-os"', profile)
        self.assertIn('arch="x86_64"', profile)
        self.assertIn("'bios.syslinux'", profile)
        self.assertIn("'uefi.systemd-boot'", profile)
        self.assertNotIn("bios.syslinux.mbr", profile)
        self.assertNotIn("uefi-x64.systemd-boot.esp", profile)
        self.assertIn("/usr/bin/zethropol-firstboot", profile)

        pkgs = {
            line.strip()
            for line in (ISO_DIR / "packages.x86_64").read_text(encoding="utf-8").splitlines()
            if line.strip() and not line.strip().startswith("#")
        }
        for required in (
            "base",
            "linux",
            "mkinitcpio",
            "mkinitcpio-archiso",
            "syslinux",
            "efibootmgr",
            "btrfs-progs",
            "snapper",
            "limine",
            "zethropol-base",
            "zethropol-configuration",
            "zethropol-update",
            "zethropol-applications",
            "zethropol-control-center",
        ):
            self.assertIn(required, pkgs, f"Missing {required} from iso/packages.x86_64")

        pacman_conf = (ISO_DIR / "pacman.conf").read_text(encoding="utf-8")
        self.assertIn("[zethropol-local]", pacman_conf)
        self.assertIn("[core]", pacman_conf)
        self.assertIn("[extra]", pacman_conf)

    def test_bios_syslinux_and_uefi_efiboot_configs_present(self) -> None:
        for rel in (
            "syslinux/syslinux.cfg",
            "syslinux/archiso_sys.cfg",
            "syslinux/archiso_sys-linux.cfg",
            "syslinux/archiso_head.cfg",
            "syslinux/archiso_tail.cfg",
            "efiboot/loader/loader.conf",
            "efiboot/loader/entries/01-zethropol-linux.conf",
        ):
            self.assertTrue((ISO_DIR / rel).is_file(), f"Missing {rel}")

        entry = (ISO_DIR / "efiboot/loader/entries/01-zethropol-linux.conf").read_text(encoding="utf-8")
        self.assertIn("archisobasedir=%INSTALL_DIR%", entry)
        self.assertIn("archisosearchuuid=%ARCHISO_UUID%", entry)

    def test_firstboot_unit_and_script(self) -> None:
        script = ISO_DIR / "airootfs/usr/bin/zethropol-firstboot"
        unit = ISO_DIR / "airootfs/etc/systemd/system/zethropol-firstboot.service"
        self.assertTrue(script.is_file())
        self.assertTrue(unit.is_file())
        unit_text = unit.read_text(encoding="utf-8")
        self.assertIn("Before=zethropol.target", unit_text)
        self.assertIn("ExecStart=/usr/bin/zethropol-firstboot", unit_text)

    def test_zethropol_base_target_synced_and_service_pkgbuilds_valid(self) -> None:
        src_target = (REPO_ROOT / "services/systemd/zethropol.target").read_text(encoding="utf-8")
        pkg_target = (PACKAGES_DIR / "zethropol-base/zethropol.target").read_text(encoding="utf-8")
        self.assertEqual(src_target, pkg_target)

        for pkg in ("zethropol-configuration", "zethropol-update", "zethropol-applications"):
            pkgbuild = PACKAGES_DIR / pkg / "PKGBUILD"
            self.assertTrue(pkgbuild.is_file(), f"Missing {pkgbuild}")
            res = subprocess.run(["bash", "-n", str(pkgbuild)], check=False, capture_output=True, text=True)
            self.assertEqual(res.returncode, 0, res.stderr)

    def test_build_iso_dry_run_succeeds_without_root(self) -> None:
        script = SCRIPTS_DIR / "build-iso.sh"
        res = subprocess.run([str(script), "--dry-run"], check=False, capture_output=True, text=True)
        self.assertEqual(res.returncode, 0, f"dry-run failed: {res.stderr}")
        self.assertIn("DRY-RUN OK", res.stdout)


if __name__ == "__main__":
    unittest.main()
