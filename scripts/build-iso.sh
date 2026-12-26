#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ISO_DIR="${REPO_ROOT}/iso"
LOCAL_REPO_DIR="${REPO_ROOT}/packages/repo/x86_64"
WORK_DIR="${REPO_ROOT}/build/archiso-work"
OUT_DIR="${REPO_ROOT}/releases/iso"
DRY_RUN=0

if [[ "${1:-}" == "--dry-run" ]]; then
    DRY_RUN=1
fi

for required in "${ISO_DIR}/profiledef.sh" "${ISO_DIR}/packages.x86_64" "${ISO_DIR}/pacman.conf"; do
    if [[ ! -f "${required}" ]]; then
        echo "ERROR: Missing required ISO profile file: ${required}" >&2
        exit 1
    fi
done

bash -n "${ISO_DIR}/profiledef.sh"
bash -n "${ISO_DIR}/airootfs/usr/bin/zethropol-firstboot"
bash -n "${ISO_DIR}/airootfs/usr/bin/zethropol-install-launcher"
python3 -m json.tool "${ISO_DIR}/airootfs/etc/zethropol/archinstall-defaults.json" >/dev/null

# Verify local pacman repository database, SHA256SUMS, and symlink integrity
DB_LINK="${LOCAL_REPO_DIR}/zethropol-local.db"
DB_TAR="${LOCAL_REPO_DIR}/zethropol-local.db.tar.gz"
if [[ ! -e "${DB_LINK}" || ! -f "${DB_TAR}" ]]; then
    echo "ERROR: Local repository database missing or broken at ${LOCAL_REPO_DIR}. Run ./scripts/build-local-repo.sh first." >&2
    exit 1
fi

if [[ -f "${LOCAL_REPO_DIR}/SHA256SUMS" ]]; then
    (cd "${LOCAL_REPO_DIR}" && sha256sum -c SHA256SUMS >/dev/null)
fi

REPO_SIGNED=0
if [[ -f "${LOCAL_REPO_DIR}/zethropol-release.gpg" && -f "${LOCAL_REPO_DIR}/zethropol-local.db.tar.gz.sig" ]]; then
    REPO_SIGNED=1
fi

if ! grep -q '@ZETHROPOL_LOCAL_REPO@' "${ISO_DIR}/pacman.conf"; then
    echo "ERROR: iso/pacman.conf must contain @ZETHROPOL_LOCAL_REPO@ placeholder (no hardcoded user paths)." >&2
    exit 1
fi

STAGED_ROOT="$(mktemp -d /tmp/zethropol-iso-stage.XXXXXX)"
cleanup() {
    local rc=$?
    if [[ "${rc}" -ne 0 && "${KEEP_STAGE_ON_ERROR:-0}" == "1" ]]; then
        echo "DIAGNOSTIC: Preserving staging directory at ${STAGED_ROOT}" >&2
    else
        rm -rf "${STAGED_ROOT}"
    fi
}
trap cleanup EXIT

STAGED_PROFILE="${STAGED_ROOT}/profile"
STAGED_PACMAN_CONF="${STAGED_PROFILE}/pacman.conf"
EXPECTED_SERVER="file://${LOCAL_REPO_DIR}"

cp -a "${ISO_DIR}" "${STAGED_PROFILE}"
mkdir -p "${STAGED_PROFILE}/airootfs/opt/zethropol-repo"
cp -a "${LOCAL_REPO_DIR}/." "${STAGED_PROFILE}/airootfs/opt/zethropol-repo/"
if [[ "${REPO_SIGNED}" -eq 1 ]]; then
    mkdir -p "${STAGED_PROFILE}/airootfs/usr/share/pacman/keyrings"
    cp -f "${LOCAL_REPO_DIR}/zethropol-release.gpg" \
        "${STAGED_PROFILE}/airootfs/usr/share/pacman/keyrings/zethropol-release.gpg"
fi
sed "s|@ZETHROPOL_LOCAL_REPO@|${LOCAL_REPO_DIR}|g" "${ISO_DIR}/pacman.conf" > "${STAGED_PACMAN_CONF}"

# Mandatory verification: pacman-conf must resolve zethropol-local Server to the exact workspace repo
RESOLVED_SERVER="$(pacman-conf --config "${STAGED_PACMAN_CONF}" --repo zethropol-local Server)"
if [[ "${RESOLVED_SERVER}" != "${EXPECTED_SERVER}" ]]; then
    echo "ERROR: Staged pacman.conf resolved zethropol-local Server='${RESOLVED_SERVER}', expected '${EXPECTED_SERVER}'." >&2
    cat "${STAGED_PACMAN_CONF}" >&2
    exit 1
fi

if grep -qE '/var/cache/zethropol-repo|@ZETHROPOL_LOCAL_REPO@' "${STAGED_PACMAN_CONF}"; then
    echo "ERROR: Staged pacman.conf still contains stale or unsubstituted repository path." >&2
    cat "${STAGED_PACMAN_CONF}" >&2
    exit 1
fi

VERIFY_DB="${STAGED_ROOT}/db"
mkdir -p "${VERIFY_DB}/sync"
cp -f "${DB_TAR}" "${VERIFY_DB}/sync/zethropol-local.db"

INDEXED_PKGS="$(pacman --config "${STAGED_PACMAN_CONF}" --dbpath "${VERIFY_DB}" -Slq zethropol-local)"
MISSING_PKGS=()
while IFS= read -r pkg; do
    pkg="${pkg%%#*}"
    pkg="${pkg//[[:space:]]/}"
    if [[ -z "${pkg}" || "${pkg}" != zethropol-* ]]; then
        continue
    fi
    if ! printf '%s\n' "${INDEXED_PKGS}" | grep -Fxq "${pkg}"; then
        MISSING_PKGS+=("${pkg}")
    fi
done < "${ISO_DIR}/packages.x86_64"

if [[ ${#MISSING_PKGS[@]} -gt 0 ]]; then
    echo "ERROR: Missing zethropol packages in local repository (${LOCAL_REPO_DIR}): ${MISSING_PKGS[*]}" >&2
    echo "Run ./scripts/build-local-repo.sh after building missing packages." >&2
    exit 1
fi

if [[ "${DRY_RUN}" -eq 1 ]]; then
    SIGN_STATUS="unsigned-dev"
    if [[ "${REPO_SIGNED}" -eq 1 ]]; then
        SIGN_STATUS="gpg-signed"
    fi
    echo "DRY-RUN OK: profile=${ISO_DIR} server=${RESOLVED_SERVER} repo=${SIGN_STATUS} work=${WORK_DIR} out=${OUT_DIR}"
    exit 0
fi

if [[ "${EUID}" -ne 0 ]]; then
    echo "ERROR: mkarchiso requires root privileges. Run with sudo." >&2
    exit 1
fi

if ! command -v mkarchiso >/dev/null 2>&1; then
    echo "ERROR: mkarchiso is not installed (install archiso package first)." >&2
    exit 1
fi

# Always clear WORK_DIR so mkarchiso cannot reuse a stale build/archiso-work/iso.pacman.conf
rm -rf "${WORK_DIR}"
mkdir -p "${WORK_DIR}" "${OUT_DIR}"
exec mkarchiso -v -w "${WORK_DIR}" -o "${OUT_DIR}" "${STAGED_PROFILE}"
