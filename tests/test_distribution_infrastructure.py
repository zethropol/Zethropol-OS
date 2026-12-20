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
            "plasma-desktop",
            "sddm",
            "mesa",
            "pipewire",
            "zethropol-theme",
            "zethropol-system-monitor",
        ):
            self.assertIn(required, pkgs, f"Missing {required} from iso/packages.x86_64")

        autologin = ISO_DIR / "airootfs/etc/sddm.conf.d/autologin.conf"
        self.assertTrue(autologin.is_file(), "Missing SDDM autologin.conf")
        self.assertIn("User=zethropol", autologin.read_text(encoding="utf-8"))
        dm_link = ISO_DIR / "airootfs/etc/systemd/system/display-manager.service"
        self.assertTrue(dm_link.is_symlink(), "Missing display-manager.service symlink")

        pacman_conf = (ISO_DIR / "pacman.conf").read_text(encoding="utf-8")
        self.assertIn("[zethropol-local]", pacman_conf)
        self.assertIn("Server = file://@ZETHROPOL_LOCAL_REPO@", pacman_conf)
        self.assertNotIn("/home/", pacman_conf)
        self.assertIn("[core]", pacman_conf)
        self.assertIn("[extra]", pacman_conf)

    def test_local_repo_db_symlinks_and_stage4_packages_present(self) -> None:
        repo_dir = PACKAGES_DIR / "repo" / "x86_64"
        db_link = repo_dir / "zethropol-local.db"
        db_tar = repo_dir / "zethropol-local.db.tar.gz"
        files_link = repo_dir / "zethropol-local.files"
        files_tar = repo_dir / "zethropol-local.files.tar.gz"

        self.assertTrue(db_tar.is_file(), "Missing zethropol-local.db.tar.gz")
        self.assertTrue(db_link.exists() and db_link.resolve() == db_tar.resolve(), "Broken zethropol-local.db symlink")
        self.assertTrue(files_tar.is_file(), "Missing zethropol-local.files.tar.gz")
        self.assertTrue(files_link.exists() and files_link.resolve() == files_tar.resolve(), "Broken zethropol-local.files symlink")

        manifest = (PACKAGES_DIR / "repo" / "manifest.txt").read_text(encoding="utf-8")
        for pkg in (
            "zethropol-base-0.1.0-1-any.pkg.tar.zst",
            "zethropol-configuration-0.1.0-1-any.pkg.tar.zst",
            "zethropol-update-0.1.0-1-any.pkg.tar.zst",
            "zethropol-applications-0.1.0-1-any.pkg.tar.zst",
        ):
            self.assertIn(pkg, manifest, f"Missing {pkg} from packages/repo/manifest.txt")
            self.assertTrue((repo_dir / pkg).is_file(), f"Missing {pkg} in packages/repo/x86_64/")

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

    def test_mkinitcpio_archiso_hooks_config_present(self) -> None:
        archiso_conf = ISO_DIR / "airootfs/etc/mkinitcpio.conf.d/archiso.conf"
        self.assertTrue(archiso_conf.is_file(), f"Missing {archiso_conf}")
        text = archiso_conf.read_text(encoding="utf-8")
        for hook in (
            "archiso",
            "archiso_loop_mnt",
            "archiso_pxe_common",
            "archiso_pxe_nbd",
            "archiso_pxe_http",
            "archiso_pxe_nfs",
        ):
            self.assertIn(hook, text, f"Missing hook {hook} in archiso.conf")
        self.assertFalse(
            (ISO_DIR / "airootfs/etc/mkinitcpio.d/linux.preset").exists(),
            "Custom linux.preset should not override releng default in main ISO profile",
        )

    def test_firstboot_unit_and_script(self) -> None:
        script = ISO_DIR / "airootfs/usr/bin/zethropol-firstboot"
        unit = ISO_DIR / "airootfs/etc/systemd/system/zethropol-firstboot.service"
        self.assertTrue(script.is_file())
        self.assertTrue(unit.is_file())
        unit_text = unit.read_text(encoding="utf-8")
        self.assertIn("Before=display-manager.service zethropol.target", unit_text)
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
        script_text = script.read_text(encoding="utf-8")
        self.assertIn('rm -rf "${WORK_DIR}"', script_text)
        self.assertIn("pacman-conf --config", script_text)

        res = subprocess.run([str(script), "--dry-run"], check=False, capture_output=True, text=True)
        self.assertEqual(res.returncode, 0, f"dry-run failed: {res.stderr}")
        expected_server = f"server=file://{PACKAGES_DIR / 'repo' / 'x86_64'}"
        self.assertIn("DRY-RUN OK", res.stdout)
        self.assertIn(expected_server, res.stdout)
        self.assertNotIn("/var/cache/zethropol-repo", res.stdout)


if __name__ == "__main__":
    unittest.main()
