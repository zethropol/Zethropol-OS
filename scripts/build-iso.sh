#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ISO_DIR="${REPO_ROOT}/iso"
WORK_DIR="${REPO_ROOT}/build/archiso-work"
OUT_DIR="${REPO_ROOT}/releases/iso"
DRY_RUN=0

if [[ "${1:-}" == "--dry-run" ]]; then
    DRY_RUN=1
fi

for required in "${ISO_DIR}/profiledef.sh" "${ISO_DIR}/packages.x86_64" "${ISO_DIR}/pacman.conf"; do
    if [[ ! -f "${required}" ]]; then
        echo "Missing required ISO profile file: ${required}" >&2
        exit 1
    fi
done

bash -n "${ISO_DIR}/profiledef.sh"
bash -n "${ISO_DIR}/airootfs/usr/bin/zethropol-firstboot"

if [[ "${DRY_RUN}" -eq 1 ]]; then
    echo "DRY-RUN OK: profile=${ISO_DIR} work=${WORK_DIR} out=${OUT_DIR}"
    exit 0
fi

if [[ "${EUID}" -ne 0 ]]; then
    echo "mkarchiso requires root privileges. Run with sudo." >&2
    exit 1
fi

if ! command -v mkarchiso >/dev/null 2>&1; then
    echo "mkarchiso is not installed (install archiso package first)." >&2
    exit 1
fi

mkdir -p "${WORK_DIR}" "${OUT_DIR}"
exec mkarchiso -v -w "${WORK_DIR}" -o "${OUT_DIR}" "${ISO_DIR}"
