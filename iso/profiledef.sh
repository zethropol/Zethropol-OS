#!/usr/bin/env bash
# shellcheck disable=SC2034

iso_name="zethropol-os"
iso_label="ZETHROPOL_OS_$(date --date="@${SOURCE_DATE_EPOCH:-$(date +%s)}" +%Y%m)"
iso_publisher="Zethropol OS <https://github.com/zethropol/Zethropol-OS>"
iso_application="Zethropol OS Live/Install Medium"
iso_version="0.1.0"
install_dir="zethropol"
buildmodes=('iso')
bootmodes=(
    'bios.syslinux.mbr'
    'bios.syslinux.eltorito'
    'uefi-x64.systemd-boot.esp'
    'uefi-x64.systemd-boot.eltorito'
)
arch="x86_64"
pacman_conf="pacman.conf"
airootfs_image_type="squashfs"
airootfs_image_tool_options=('-comp' 'zstd' '-Xcompression-level' '15' '-b' '1M')
file_permissions=(
    ["/etc/shadow"]="0:0:400"
    ["/usr/bin/zethropol-firstboot"]="0:0:755"
)
