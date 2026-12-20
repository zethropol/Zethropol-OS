#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ISO_PATH="${REPO_ROOT}/releases/iso/zethropol-os-0.1.0-x86_64.iso"
RUN_BOOT=0
RUN_BOOT_INSTALLED=0

for arg in "$@"; do
    if [[ "${arg}" == "--boot" ]]; then
        RUN_BOOT=1
    elif [[ "${arg}" == "--boot-installed" ]]; then
        RUN_BOOT_INSTALLED=1
    elif [[ "${arg}" != --* ]]; then
        ISO_PATH="${arg}"
    fi
done

TEST_DISK="${ZETHROPOL_TEST_DISK:-/tmp/zethropol-test-disk.qcow2}"

release_test_disk_lock() {
    local disk="$1"
    if [[ ! -f "${disk}" ]] || ! command -v fuser >/dev/null 2>&1; then
        return 0
    fi
    local pids
    pids="$(fuser "${disk}" 2>/dev/null || true)"
    if [[ -n "${pids}" ]]; then
        echo "Releasing stale QEMU lock on ${disk} (PID:${pids})..." >&2
        kill ${pids} 2>/dev/null || true
        sleep 1
        pids="$(fuser "${disk}" 2>/dev/null || true)"
        if [[ -n "${pids}" ]]; then
            kill -9 ${pids} 2>/dev/null || true
            sleep 0.5
        fi
    fi
}

if [[ "${RUN_BOOT_INSTALLED}" -eq 1 ]]; then
    if [[ ! -f "${TEST_DISK}" ]]; then
        echo "ERROR: Installed test disk not found: ${TEST_DISK}" >&2
        echo "       Run './scripts/verify-live-iso.sh --boot' and complete installation first." >&2
        exit 1
    fi
    release_test_disk_lock "${TEST_DISK}"
    KVM_ARGS=()
    if [[ -r /dev/kvm && -w /dev/kvm ]]; then
        KVM_ARGS+=("-enable-kvm")
    fi
    exec qemu-system-x86_64 "${KVM_ARGS[@]}" -m 4096 -smp 2 \
        -nic user,model=virtio-net-pci \
        -drive "file=${TEST_DISK},format=qcow2,if=virtio" \
        -boot c
fi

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
    if [[ ! -f "${TEST_DISK}" ]]; then
        qemu-img create -f qcow2 "${TEST_DISK}" 30G >/dev/null
    else
        release_test_disk_lock "${TEST_DISK}"
    fi
    if [[ -r /proc/sys/net/ipv4/ping_group_range ]]; then
        read -r PING_MIN PING_MAX < /proc/sys/net/ipv4/ping_group_range || true
        USER_GID="$(id -g)"
        if [[ -n "${PING_MIN:-}" && -n "${PING_MAX:-}" ]] && (( USER_GID < PING_MIN || USER_GID > PING_MAX )); then
            echo "WARNING: Host net.ipv4.ping_group_range (${PING_MIN} ${PING_MAX}) blocks ICMP ping in QEMU SLIRP." >&2
            echo "         archinstall network check may fail. Run on host:" >&2
            echo '         sudo sysctl -w net.ipv4.ping_group_range="0 2147483647"' >&2
        fi
    fi
    exec qemu-system-x86_64 "${KVM_ARGS[@]}" -m 4096 -smp 2 \
        -nic user,model=virtio-net-pci \
        -drive "file=${TEST_DISK},format=qcow2,if=virtio" \
        -cdrom "${ISO_PATH}" -boot d
fi
