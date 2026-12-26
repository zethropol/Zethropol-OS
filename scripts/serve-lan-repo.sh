#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO_DIR="${REPO_ROOT}/packages/repo/x86_64"
PORT="8080"
BIND_ADDR="0.0.0.0"
DRY_RUN=0
INSTALL_SERVICE=0

usage() {
    echo "Usage: $0 [--port <port>] [--bind <addr>] [--dry-run] [--install-user-service]"
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --port)
            PORT="$2"
            shift 2
            ;;
        --bind)
            BIND_ADDR="$2"
            shift 2
            ;;
        --dry-run)
            DRY_RUN=1
            shift
            ;;
        --install-user-service)
            INSTALL_SERVICE=1
            shift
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

if [[ ! -f "${REPO_DIR}/zethropol-local.db.tar.gz" ]]; then
    echo "ERROR: Local repository database missing at ${REPO_DIR}. Run ./scripts/build-local-repo.sh first." >&2
    exit 1
fi

LAN_IP="$(ip -4 route get 1.1.1.1 2>/dev/null | awk '{for (i=1; i<=NF; i++) if ($i=="src") {print $(i+1); exit}}' || true)"
if [[ -z "${LAN_IP}" ]]; then
    LAN_IP="$(hostname -I 2>/dev/null | awk '{print $1}' || true)"
fi
if [[ -z "${LAN_IP}" ]]; then
    LAN_IP="<ANA_MAKINE_IP>"
fi

PKG_COUNT="$(find "${REPO_DIR}" -maxdepth 1 -name '*.pkg.tar.zst' | wc -l)"

echo "============================================================"
echo "  Zethropol OS — Ev İçi LAN Pacman Deposu"
echo "============================================================"
echo "  Depo dizini : ${REPO_DIR} (${PKG_COUNT} paket)"
echo "  LAN adresi  : http://${LAN_IP}:${PORT}"
echo ""
echo "  Asus D515DA üzerinde /etc/pacman.conf [zethropol-local]"
echo "  bölümünü bir kez şu şekilde güncelleyin:"
echo ""
echo "    [zethropol-local]"
echo "    SigLevel = Optional TrustAll"
echo "    Server = http://${LAN_IP}:${PORT}"
echo "    Server = file:///opt/zethropol-repo"
echo ""
echo "  (Ana makine kapalıyken otomatik /opt/zethropol-repo yedeğine düşer.)"
echo "  Güncelleme için Asus'ta: sudo pacman -Syu"
echo "  Not: Güvenlik duvarı (ufw/nftables) açıksa ${PORT}/tcp portuna"
echo "       yerel ağdan izin verilmesi gerekebilir."
echo "============================================================"

if [[ "${INSTALL_SERVICE}" -eq 1 ]]; then
    UNIT_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/systemd/user"
    UNIT_FILE="${UNIT_DIR}/zethropol-lan-repo.service"
    mkdir -p "${UNIT_DIR}"
    printf '[Unit]\nDescription=Zethropol OS Home LAN Pacman Repository (port %s)\nAfter=network-online.target\n\n[Service]\nType=simple\nWorkingDirectory=%s\nExecStart=/usr/bin/python3 -m http.server %s --bind %s --directory %s\nRestart=on-failure\nRestartSec=5\n\n[Install]\nWantedBy=default.target\n' \
        "${PORT}" "${REPO_ROOT}" "${PORT}" "${BIND_ADDR}" "${REPO_DIR}" > "${UNIT_FILE}"
    systemctl --user daemon-reload
    systemctl --user enable --now zethropol-lan-repo.service
    systemctl --user status zethropol-lan-repo.service --no-pager
    exit 0
fi

if [[ "${DRY_RUN}" -eq 1 ]]; then
    echo "DRY-RUN OK: url=http://${LAN_IP}:${PORT} pkgs=${PKG_COUNT}"
    exit 0
fi

exec python3 -m http.server "${PORT}" --bind "${BIND_ADDR}" --directory "${REPO_DIR}"
