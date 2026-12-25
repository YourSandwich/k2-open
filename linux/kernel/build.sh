#!/bin/bash
# Builds a current kernel for the printer's board: mainline Linux with the device tree k2plus.dts, the options and patches of
# OpenK2OS (openk2os/), and what a Debian needs besides (debian.config). WORK/zImage is the kernel, WORK/modules its modules,
# WORK/bootA.img and WORK/bootB.img are what the vendor's boot loader starts, each with its own root partition.
# usage: linux/kernel/build.sh WORK      WORK is a new directory; K2_JOBS compilers at once, 4 by default
set -euo pipefail
here=$(dirname -- "$(realpath -- "$0")")
# shellcheck source=linux/download.sh
. "$here/../download.sh"
[ $# = 1 ] || fail "usage: linux/kernel/build.sh WORK"
work=$(realpath -m -- "$1")
version=6.18.64
download https://cdn.kernel.org/pub/linux/kernel/v6.x/linux-$version.tar.xz \
  020d45510c539972e6f14c5c71566878d3b7ef56fb082b3e09134f2ebaade562 linux-$version.tar.xz

mkdir -p -- "$(dirname -- "$work")"
mkdir -- "$work" || fail "$work exists"
unpack linux-$version.tar.xz "$work/linux"
tree=$work/linux/arch/arm/boot/dts/allwinner
for patch in "$here"/openk2os/*.patch "$here"/{rtc_days,tlsc6x}.patch; do patch -s -p1 -F0 -d "$work/linux" < "$patch"; done
cp -- "$here"/openk2os/*.dts "$here/k2plus.dts" "$tree/"
# the text of a start goes to the printer's screen too, tty0, where systemd writes as well: what a start that fails can still say
# interrupts and the kernel's own work on the first core, the second one is Klipper's; Wi-Fi stays with its access point
arguments='clk_ignore_unused console=ttyS0,115200 console=tty0 fbcon=rotate:1 panic=10 irqaffinity=0 rcu_nocbs=1 brcmfmac.roamoff=1'
for slot in A:6 B:7; do
  cat > "$tree/k2plus-${slot%:*}.dts" << EOF
#include "k2plus.dts"
/ { chosen { bootargs = "$arguments root=/dev/mmcblk0p${slot#*:} rootfstype=ext4 rw rootwait=40"; }; };
EOF
done
mkdir -- "$work/emulated"
cp -- "$here/emulated_tlsc6x.c" "$work/emulated/"
echo 'obj-m := emulated_tlsc6x.o' > "$work/emulated/Makefile"
cp -- "$here/debian.config" "$here/openk2os/k2plus.config" "$here/openk2os/mkbootimg.py" "$work/linux/"

podman build --iidfile "$work/tools" -f "$here/Containerfile" "$here" > "$work/build.log" 2>&1 || fail "podman build failed, see $work/build.log"
cat > "$work/make.sh" <<'EOF'
set -e
cd /work/linux
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- KBUILD_BUILD_USER=k2 KBUILD_BUILD_HOST=k2 KBUILD_BUILD_TIMESTAMP=2026-12-22
make -s sunxi_defconfig
scripts/kconfig/merge_config.sh -m .config k2plus.config debian.config
make -s olddefconfig
# an option the kernel drops without a word would show on the printer first
python3 - k2plus.config debian.config << 'EOP'
import sys
wanted = {}
for path in sys.argv[1:]:
    wanted.update((line.split('=')[0], line) for line in open(path).read().splitlines() if line.startswith('CONFIG_'))
dropped = set(wanted.values()) - set(open('.config').read().splitlines())
sys.exit(f'not taken: {sorted(dropped)}' if dropped else 0)
EOP
make -s -j"$1" allwinner/k2plus-A.dtb allwinner/k2plus-B.dtb
make -s -j"$1" zImage modules
make -s M=/work/emulated modules
for modules in '' M=/work/emulated; do make -s INSTALL_MOD_PATH=/work/modules INSTALL_MOD_STRIP=1 $modules modules_install; done
# unpacked, the kernel and behind it its own packed form must end below the memory of the vendor's OP-TEE
python3 - << 'EOP'
import os, sys
ends = {name: int(address, 16) for address, _, name in map(str.split, open('System.map')) if name in ('_text', '_end')}
top = 0x40008000 + ends['_end'] - ends['_text'] + os.path.getsize('arch/arm/boot/zImage') + 0x200000
sys.exit(f'the kernel reaches {top:#x}, OP-TEE begins at 0x41900000' if top > 0x41900000 else 0)
EOP
for slot in A B; do
  python3 mkbootimg.py --kernel arch/arm/boot/zImage --append-dtb \
    --dtb arch/arm/boot/dts/allwinner/k2plus-$slot.dtb --output /work/boot$slot.img
done
cp arch/arm/boot/zImage .config /work/
EOF
podman run --rm --network none ${K2_PODMAN_MEMORY:+--memory "$K2_PODMAN_MEMORY"} -v "$work:/work" "$(< "$work/tools")" \
  bash /work/make.sh "${K2_JOBS:-4}" >> "$work/build.log" 2>&1 || fail "the kernel did not build, see $work/build.log"
cp -- "$tree/k2plus-A.dtb" "$work/k2plus.dtb"
ls -l -- "$work/zImage" "$work"/boot?.img
