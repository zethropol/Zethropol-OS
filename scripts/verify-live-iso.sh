#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ISO_PATH="${1:-${REPO_ROOT}/releases/iso/zethropol-os-0.1.0-x86_64.iso}"
RUN_BOOT=0

for arg in "$@"; do
    if [[ "${arg}" == "--boot" ]]; then
        RUN_BOOT=1
    elif [[ "${arg}" != --* ]]; then
        ISO_PATH="${arg}"
    fi
done

if [[ ! -f "${ISO_PATH}" ]]; then
    echo "ERROR: ISO not found: ${ISO_PATH}" >&2
    exit 1
fi

TMP_DIR="$(mktemp -d /tmp/zethropol-iso-verify.XXXXXX)"
trap 'rm -rf "${TMP_DIR}"' EXIT

bsdtar -xf "${ISO_PATH}" -C "${TMP_DIR}" zethropol/boot/x86_64/initramfs-linux.img
INITRD="${TMP_DIR}/zethropol/boot/x86_64/initramfs-linux.img"
HOOKS_LIST="$(lsinitcpio -l "${INITRD}")"

REQUIRED_HOOKS=(
    "hooks/archiso"
    "hooks/archiso_loop_mnt"
    "hooks/archiso_pxe_common"
    "hooks/archiso_pxe_http"
    "hooks/archiso_pxe_nbd"
    "hooks/archiso_pxe_nfs"
)

MISSING=()
for hook in "${REQUIRED_HOOKS[@]}"; do
    if ! printf '%s\n' "${HOOKS_LIST}" | grep -Fxq "${hook}"; then
        MISSING+=("${hook}")
    fi
done

if [[ ${#MISSING[@]} -gt 0 ]]; then
    echo "ERROR: Missing required archiso hooks in initramfs: ${MISSING[*]}" >&2
    exit 1
fi

echo "INITRAMFS HOOKS OK: all ${#REQUIRED_HOOKS[@]} archiso hooks verified in ${ISO_PATH}"

if [[ "${RUN_BOOT}" -eq 1 ]]; then
    KVM_ARGS=()
    if [[ -r /dev/kvm && -w /dev/kvm ]]; then
        KVM_ARGS+=("-enable-kvm")
    fi
    exec qemu-system-x86_64 "${KVM_ARGS[@]}" -m 4096 -smp 2 -cdrom "${ISO_PATH}" -boot d
fi
