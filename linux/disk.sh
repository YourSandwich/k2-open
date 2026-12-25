#!/bin/bash
# Makes the root file system for one of the printer's two slots (ON_THE_PRINTER.md, part B): the built system with systemd,
# the services of services/ and an ssh server that lets in the given key alone. The Wi-Fi chip's own program and its calibration
# come out of your unpacked firmware 1.1.8.0 (K2_ROOTFS): they are Broadcom's, so do not pass the disk on.
# usage: linux/disk.sh WORK KERNEL_WORK SSH_KEY.pub
# WORK: a folder of linux/build.sh; KERNEL_WORK: of linux/kernel/build.sh; the result is WORK/rootfs.img
set -euo pipefail
here=$(dirname -- "$(realpath -- "$0")")
fail() { echo "linux/disk.sh: $*" >&2; exit 2; }
[ $# = 3 ] && [ -f "$1/image" ] && [ -d "$1/context" ] && [ -d "$2/modules" ] && [ -f "$3" ] || fail "usage: linux/disk.sh WORK KERNEL_WORK SSH_KEY.pub"
work=$(realpath -- "$1")
size=314572800  # bytes of the printer's partitions rootfsA and rootfsB (docs/hardware.md)
context=$work/context
chip=${K2_ROOTFS:-$HOME/k2-firmware/1.1.8.0/rootfs}/lib/firmware
rm -rf -- "${context:?}/disk"
cp -R -- "$here/disk" "$context/disk"
cp -R -- "$2/modules/lib/modules" "$context/disk/usr/lib/"
if [ -f "$chip/fw_bcm43456c5_ag.bin" ]; then  # under the names that Linux's driver asks for
  install -D -m 644 -- "$chip/fw_bcm43456c5_ag.bin" "$context/disk/usr/lib/firmware/brcm/brcmfmac43456-sdio.bin"
  install -m 644 -- "$chip/nvram_ap6256.txt" "$context/disk/usr/lib/firmware/brcm/brcmfmac43456-sdio.txt"
else
  echo "linux/disk.sh: no Wi-Fi: its chip's own program is not in $chip" >&2
fi
whole=system
[ ! -d "$context/services-src" ] || whole=services  # built with --services
install -D -m 600 -- "$3" "$context/disk/root/.ssh/authorized_keys"
podman build --platform linux/arm/v7 ${K2_PODMAN_MEMORY:+--memory "$K2_PODMAN_MEMORY"} --iidfile "$work/disk.image" \
  --build-arg whole=$whole --target disk -f "$here/Containerfile" "$context" >> "$work/build.log" 2>&1 || fail "podman build failed, see $work/build.log"
rm -f -- "$work/rootfs.img"
truncate -s $size "$work/rootfs.img"
# shellcheck disable=SC2016  # the inner shell reads its own arguments
podman unshare sh -c 'root=$(podman image mount "$1") && mke2fs -q -t ext4 -L k2-root -m 0 -d "$root" "$2"; status=$?; podman image unmount "$1" > /dev/null; exit $status' \
  sh "$(< "$work/disk.image")" "$work/rootfs.img" || fail "the system does not fit into $size bytes"
# ext4 keeps 4 MiB for itself, and a start writes keys, logs and settings: a full disk does not start
free=$(dumpe2fs -h "$work/rootfs.img" 2> /dev/null | awk -F: '/^Free blocks/ {n = $2} /^Block size/ {b = $2} END {print int(n * b / 1048576) - 4}')
[ "$free" -ge 30 ] || fail "only $free MiB of the slot stay free"
echo "$work/rootfs.img, $free MiB free"
