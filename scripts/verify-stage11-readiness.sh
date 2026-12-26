#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${REPO_ROOT}"

SKIP_CI=0
REQUIRE_V1=0
for arg in "$@"; do
    case "${arg}" in
        --skip-ci) SKIP_CI=1 ;;
        --require-v1) REQUIRE_V1=1 ;;
    esac
done

echo "==> [1/7] Shell syntax checks for Stage 11 scripts & ISO profile"
for f in \
    scripts/build-local-repo.sh \
    scripts/build-iso.sh \
    scripts/build-portable-packages.sh \
    scripts/verify-live-iso.sh \
    scripts/ci-local.sh \
    iso/profiledef.sh \
    iso/airootfs/usr/bin/zethropol-firstboot \
    iso/airootfs/usr/bin/zethropol-install-launcher \
    packages/zethropol-base/zethropol-brand-system; do
    bash -n "${f}"
done
echo "OK: All shell scripts pass syntax verification."

echo "==> [2/7] Validate archinstall-defaults.json, Limine default, and ISO package parity"
python3 -c '
import json
from pathlib import Path

root = Path(".")
defaults = json.loads((root / "iso/airootfs/etc/zethropol/archinstall-defaults.json").read_text())
bl_cfg = defaults.get("bootloader_config", {})
bl = bl_cfg.get("bootloader")
assert bl == "Limine", f"Expected bootloader_config.bootloader=Limine, got {bl}"
assert bl_cfg.get("uki") is False, f"Expected bootloader_config.uki=False, got {bl_cfg.get('uki')}"
assert "limine" in defaults.get("packages", []), "Expected limine in archinstall-defaults.json packages"

iso_pkgs = set()
for line in (root / "iso/packages.x86_64").read_text().splitlines():
    line = line.split("#", 1)[0].strip()
    if line.startswith("zethropol-"):
        iso_pkgs.add(line)

arch_pkgs = {p for p in defaults.get("packages", []) if p.startswith("zethropol-")}
assert iso_pkgs == arch_pkgs, f"Package mismatch: iso-only={iso_pkgs - arch_pkgs}, archinstall-only={arch_pkgs - iso_pkgs}"

paid_only = {
    "zethropol-vault", "zethropol-zci-daemon", "zethropol-zci-runtime",
    "zethropol-zci-chat", "zethropol-zci-agent", "zethropol-zepica",
    "zethropol-zetone", "zethropol-ancha",
}
leaked = iso_pkgs & paid_only
assert not leaked, f"Paid Tier-2+ packages must not be pre-installed in free ISO: {leaked}"

manifest_pkgs = set()
for line in (root / "packages/repo/manifest.txt").read_text().splitlines():
    line = line.strip()
    if not line or line.startswith("#"):
        continue
    manifest_pkgs.add(line.split()[0])

print(f"OK: {len(iso_pkgs)} free zethropol-* packages synced between ISO & archinstall (bootloader=Limine); {len(manifest_pkgs)} total packages in manifest.")
'

echo "==> [3/7] Rebuild local pacman repository (unsigned default)"
./scripts/build-local-repo.sh >/dev/null
echo "OK: Local repository rebuilt and verified."

echo "==> [4/7] Isolated ephemeral GPG signing & verification test"
TMP_GPG_TEST="$(mktemp -d /tmp/zethropol-gpg-test.XXXXXX)"
trap 'rm -rf "${TMP_GPG_TEST}"' EXIT
mkdir -p "${TMP_GPG_TEST}/gnupg" "${TMP_GPG_TEST}/repo"
chmod 700 "${TMP_GPG_TEST}/gnupg"

GNUPGHOME="${TMP_GPG_TEST}/gnupg" gpg --batch --passphrase '' \
    --quick-generate-key "Zethropol Release Test <release@zethropol.local>" ed25519 sign never >/dev/null 2>&1
TEST_FPR="$(GNUPGHOME="${TMP_GPG_TEST}/gnupg" gpg --list-secret-keys --with-colons | awk -F: '/^fpr:/ {print $10; exit}')"
if [[ -z "${TEST_FPR}" ]]; then
    echo "ERROR: Failed to generate ephemeral GPG test key." >&2
    exit 1
fi

GNUPGHOME="${TMP_GPG_TEST}/gnupg" ./scripts/build-local-repo.sh \
    --out "${TMP_GPG_TEST}/repo" \
    --gpg-key "${TEST_FPR}" >/dev/null

test -f "${TMP_GPG_TEST}/repo/zethropol-release.gpg"
test -f "${TMP_GPG_TEST}/repo/zethropol-local.db.tar.gz.sig"
test -f "${TMP_GPG_TEST}/repo/SHA256SUMS"
(cd "${TMP_GPG_TEST}/repo" && sha256sum -c SHA256SUMS >/dev/null)
echo "OK: Ephemeral GPG signing & verification passed (key=${TEST_FPR})."

echo "==> [5/7] ISO build dry-run verification"
./scripts/build-iso.sh --dry-run

echo "==> [6/7] x86-64-v1 ISA portability check"
ISA_OUT="$(./scripts/build-portable-packages.sh --dry-run)"
printf '%s\n' "${ISA_OUT}"
if [[ "${REQUIRE_V1}" -eq 1 ]] && printf '%s\n' "${ISA_OUT}" | grep -q "Non-portable packages"; then
    echo "ERROR: --require-v1 set, but non-portable packages remain. Run: sudo ./scripts/build-portable-packages.sh" >&2
    exit 1
fi

if [[ "${SKIP_CI}" -eq 0 ]]; then
    echo "==> [7/7] Local CI suite (recovery locks, Rust tests, Control Center QTest)"
    ./scripts/ci-local.sh
else
    echo "==> [7/7] Local CI suite skipped (--skip-ci)"
fi

echo "STAGE 11 READINESS VERIFICATION PASSED."
