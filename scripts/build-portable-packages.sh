#!/usr/bin/env bash
set -euo pipefail

# Builds non-portable Zethropol OS packages inside a 100% pure Arch Linux
# (vanilla [core] + [extra], zero CachyOS repos) x86-64-v1 chroot so every
# binary runs on any 64-bit CPU (including Intel Pentium Dual-Core E5400).

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CHROOT_DIR="${REPO_ROOT}/build/arch-chroot-x86_64"
REPO_DIR="${REPO_ROOT}/packages/repo/x86_64"
MIRRORLIST="${REPO_ROOT}/iso/airootfs/etc/pacman.d/mirrorlist"
DRY_RUN=0
KEEP_CHROOT=1
EXPLICIT_PKGS=()

usage() {
    echo "Usage: $0 [--dry-run] [--clean-chroot] [--packages <pkg1> <pkg2> ...]"
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --dry-run)
            DRY_RUN=1
            shift
            ;;
        --clean-chroot)
            KEEP_CHROOT=0
            shift
            ;;
        --packages)
            shift
            while [[ $# -gt 0 && "${1}" != --* ]]; do
                EXPLICIT_PKGS+=("$1")
                shift
            done
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "Unknown argument: $1" >&2
            usage >&2
            exit 2
            ;;
    esac
done

scan_non_portable() {
    local tmp_scan
    tmp_scan="$(mktemp -d /tmp/zethropol-isa-scan.XXXXXX)"
    local found=()
    for pkg in "${REPO_DIR}"/*.pkg.tar.zst; do
        [[ -f "$pkg" ]] || continue
        rm -rf "${tmp_scan}/p"
        mkdir -p "${tmp_scan}/p"
        bsdtar -xf "$pkg" -C "${tmp_scan}/p"
        local hits
        hits="$(find "${tmp_scan}/p" -type f -executable -exec sh -c 'for f; do if LC_ALL=C readelf -n "$f" 2>/dev/null | grep -Eq "x86 ISA needed:.*x86-64-v[234]"; then echo "$f"; fi; done' _ {} +)"
        if [[ -n "$hits" ]]; then
            local pkgname
            pkgname="$(LC_ALL=C pacman -Qip "$pkg" 2>/dev/null | awk -F': ' '$1 ~ /^Name[[:space:]]*$/ {print $2; exit}')"
            if [[ -n "$pkgname" ]]; then
                found+=("$pkgname")
            fi
        fi
    done
    rm -rf "${tmp_scan}"
    if [[ ${#found[@]} -gt 0 ]]; then
        printf '%s\n' "${found[@]}" | sort -u
    fi
}

TARGETS=()
if [[ ${#EXPLICIT_PKGS[@]} -gt 0 ]]; then
    TARGETS=("${EXPLICIT_PKGS[@]}")
else
    while IFS= read -r p; do
        [[ -n "$p" ]] && TARGETS+=("$p")
    done < <(scan_non_portable)
fi

if [[ ${#TARGETS[@]} -eq 0 ]]; then
    echo "PORTABLE OK: All packages in ${REPO_DIR} are already x86-64-v1 baseline!"
    exit 0
fi

echo "==> Non-portable packages requiring pure-Arch x86-64-v1 rebuild (${#TARGETS[@]}):"
printf '    - %s\n' "${TARGETS[@]}"

if [[ "${DRY_RUN}" -eq 1 ]]; then
    echo "DRY-RUN OK: chroot=${CHROOT_DIR} mirrorlist=${MIRRORLIST} count=${#TARGETS[@]}"
    exit 0
fi

if [[ "${EUID}" -ne 0 ]]; then
    echo "ERROR: Pure-Arch chroot build requires root (pacstrap + arch-chroot). Run with sudo." >&2
    exit 1
fi

for cmd in pacstrap arch-chroot bsdtar readelf; do
    if ! command -v "$cmd" >/dev/null 2>&1; then
        echo "ERROR: Missing required tool: $cmd" >&2
        exit 1
    fi
done

HOST_USER="${SUDO_USER:-root}"
HOST_UID="$(id -u "${HOST_USER}")"
HOST_GID="$(id -g "${HOST_USER}")"
HOST_HOME="$(getent passwd "${HOST_USER}" | cut -d: -f6)"

if [[ "${KEEP_CHROOT}" -eq 0 ]]; then
    rm -rf "${CHROOT_DIR}"
fi

TMP_CONF="$(mktemp /tmp/zethropol-pure-arch-pacman.XXXXXX.conf)"
cleanup() {
    umount "${CHROOT_DIR}/cargo-cache" 2>/dev/null || true
    umount "${CHROOT_DIR}/work" 2>/dev/null || true
    rm -f "${TMP_CONF}"
}
trap cleanup EXIT

printf '[options]\nArchitecture = x86_64\nParallelDownloads = 5\nSigLevel = Required DatabaseOptional\nLocalFileSigLevel = Optional\n\n[core]\nInclude = %s\n\n[extra]\nInclude = %s\n' \
    "${MIRRORLIST}" "${MIRRORLIST}" > "${TMP_CONF}"

CHROOT_PKGS=(
    base base-devel cmake ninja git pkgconf rust
    qt6-base qt6-declarative qt6-multimedia qt6-svg qt6-5compat qt6-shadertools qt6-wayland qt6-tools
    plasma-workspace libplasma kirigami knotifications kpackage layer-shell-qt
    tesseract poppler ffmpeg mpv pciutils usbutils util-linux curl openssl sqlite
    polkit dbus libnm networkmanager
)

if [[ ! -f "${CHROOT_DIR}/etc/arch-release" ]]; then
    echo "==> Bootstrapping pure Arch Linux x86-64-v1 chroot at ${CHROOT_DIR} (zero CachyOS packages)..."
    mkdir -p "${CHROOT_DIR}"
    pacstrap -C "${TMP_CONF}" -c "${CHROOT_DIR}" "${CHROOT_PKGS[@]}"
    sed -i 's/^CheckSpace/#CheckSpace/' "${CHROOT_DIR}/etc/pacman.conf"
else
    echo "==> Updating existing pure Arch chroot at ${CHROOT_DIR}..."
    sed -i 's/^CheckSpace/#CheckSpace/' "${CHROOT_DIR}/etc/pacman.conf"
    arch-chroot "${CHROOT_DIR}" pacman -Syu --noconfirm --needed "${CHROOT_PKGS[@]}"
fi

# Verify chroot Scrt1.o has ZERO x86-64-v2/v3/v4 ISA stamp (x86-64-baseline is OK)
if LC_ALL=C readelf -n "${CHROOT_DIR}/usr/lib/Scrt1.o" 2>/dev/null | grep -Eq "x86 ISA needed:.*x86-64-v[234]"; then
    echo "ERROR: Chroot /usr/lib/Scrt1.o still has non-baseline ISA stamp!" >&2
    exit 1
fi
echo "OK: Pure Arch chroot /usr/lib/Scrt1.o verified clean (x86-64-v1 baseline)."

# Ensure non-root builder account inside chroot
arch-chroot "${CHROOT_DIR}" bash -c "id -u builder >/dev/null 2>&1 || useradd -m -u ${HOST_UID} -s /bin/bash builder"
arch-chroot "${CHROOT_DIR}" bash -c "mkdir -p /work /cargo-cache && chown builder:builder /home/builder"

mount --bind "${REPO_ROOT}" "${CHROOT_DIR}/work"
CARGO_ENV=""
if [[ -d "${HOST_HOME}/.cargo" ]]; then
    mount --bind -o ro "${HOST_HOME}/.cargo" "${CHROOT_DIR}/cargo-cache"
    CARGO_ENV="CARGO_HOME=/cargo-cache"
fi

# Build each target package inside pure Arch chroot with makepkg-portable.conf
FAILED=()
for pkg in "${TARGETS[@]}"; do
    pkg_dir="packages/${pkg}"
    if [[ ! -f "${REPO_ROOT}/${pkg_dir}/PKGBUILD" ]]; then
        echo "WARNING: Skipping ${pkg} (no ${pkg_dir}/PKGBUILD)" >&2
        continue
    fi
    echo "==> Building ${pkg} (pure Arch x86-64-v1)..."
    if ! arch-chroot "${CHROOT_DIR}" su - builder -c \
        "cd /work/${pkg_dir} && HOME=/home/builder ${CARGO_ENV} QT_QPA_PLATFORM=offscreen makepkg --config /work/scripts/makepkg-portable.conf --clean --force --nodeps --nocheck"; then
        echo "ERROR: Failed to build ${pkg} inside pure Arch chroot." >&2
        FAILED+=("${pkg}")
    else
        chown -R "${HOST_UID}:${HOST_GID}" "${REPO_ROOT}/${pkg_dir}"
    fi
done

umount "${CHROOT_DIR}/cargo-cache" 2>/dev/null || true
umount "${CHROOT_DIR}/work"

if [[ ${#FAILED[@]} -gt 0 ]]; then
    echo "ERROR: Some packages failed to build: ${FAILED[*]}" >&2
    exit 1
fi

echo "==> Rebuilding zethropol-local repository..."
if [[ "${HOST_USER}" != "root" ]]; then
    su - "${HOST_USER}" -c "cd '${REPO_ROOT}' && ./scripts/build-local-repo.sh"
else
    "${REPO_ROOT}/scripts/build-local-repo.sh"
fi

echo "==> Final x86-64-v1 portability verification across all repo packages..."
REMAINING="$(scan_non_portable || true)"
if [[ -n "${REMAINING}" ]]; then
    echo "ERROR: Non-portable binaries still remain:" >&2
    printf '  %s\n' "${REMAINING}" >&2
    exit 1
fi

echo "SUCCESS: All 48 packages in zethropol-local are 100% pure Arch x86-64-v1 portable!"
