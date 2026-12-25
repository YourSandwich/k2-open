#!/bin/bash
# Builds the two touch panel modules for Creality's kernel 5.4.61 and compares them with the ones in its image. The kernel is
# Allwinner's for the T113, the compiler the one Creality used; both are fetched. Needs 3 GB of space.
# usage: programs/touch-drivers/build.sh WORK      WORK is a new directory, the modules are WORK/*.ko; exit 1 when one differs
set -euo pipefail
here=$(dirname -- "$(realpath -- "$0")")
# shellcheck source=linux/download.sh
. "$here/../../linux/download.sh"
# shellcheck source=tests/harness/rootfs.sh
. "$here/../../tests/harness/rootfs.sh"
[ $# = 1 ] || fail "usage: programs/touch-drivers/build.sh WORK"
work=$(realpath -m -- "$1") stock=$ROOTFS/lib/modules/5.4.61 panels=drivers/input/touchscreen
kernel=dfb63723b8fa0d22459825577f975749011e916e
download https://github.com/bazzonrobocon/t113-x-tina-linux-5.4/archive/$kernel.tar.gz \
  44829c9f8032b04c3049fb9e053435bc84800832f4c83bcceb85e23568fbc63e tina-linux-5.4-dfb63723.tar.gz
download https://github.com/YuzukiHD/sunxi-bsp-toolchains/releases/download/1.0.0/gcc-linaro-5.3.1-2016.05-x86_64_arm-linux-gnueabi.tar.xz \
  77cccd433d680251c8b9bfa01890cb6921548513a39fac35c1f4b9f0a47e5aa4 gcc-linaro-5.3.1-2016.05-x86_64_arm-linux-gnueabi.tar.xz

mkdir -p -- "$(dirname -- "$work")"
mkdir -- "$work" || fail "$work exists"
unpack tina-linux-5.4-dfb63723.tar.gz "$work/linux"
unpack gcc-linaro-5.3.1-2016.05-x86_64_arm-linux-gnueabi.tar.xz "$work/gcc"
cp -R -- "$here/drivers" "$work/linux/"
python3 -I "$here/module.py" firmware "$stock/tlsc6x.ko" > "$work/linux/$panels/tlsc6x/tlsc6x_firmware.h"
echo "obj-\$(CONFIG_TOUCHSCREEN_TLSC6X_TS) += tlsc6x/" >> "$work/linux/$panels/Makefile"
echo "source \"$panels/tlsc6x/Kconfig\"" >> "$work/linux/$panels/Kconfig"

# a warning in each module names the file that raised it, with the path of Creality's build
tree=$(LC_ALL=C grep -aoE '/[[:graph:]]+/include/linux/thread_info\.h' "$stock/tlsc6x.ko") || fail "$stock/tlsc6x.ko names no kernel tree"
tree=${tree%/include/linux/thread_info.h}
podman build --iidfile "$work/tools" -f "$here/../../linux/kernel/Containerfile" "$here/../../linux/kernel" > "$work/build.log" 2>&1 ||
  fail "podman build failed, see $work/build.log"
mkdir -- "$work/out"
podman run --rm --network none ${K2_PODMAN_MEMORY:+--memory "$K2_PODMAN_MEMORY"} -v "$work/linux:$tree" -v "$work/gcc:/gcc:ro" \
  -v "$work/out:/out" -w "$tree" "$(< "$work/tools")" bash -euc '
    export ARCH=arm CROSS_COMPILE=/gcc/bin/arm-linux-gnueabi- KBUILD_MODPOST_WARN=1 # the whole kernel is not built, so its names are unknown
    make O=/out sun8iw20p1smp_t113_recovery_defconfig
    scripts/config --file /out/.config --module TOUCHSCREEN_GT9XXNEW_TS --module TOUCHSCREEN_TLSC6X_TS --set-val NR_CPUS 2
    make O=/out olddefconfig
    for module in "$@"; do
      make O=/out -j4 "$module"
      "${CROSS_COMPILE}objcopy" -x -G __this_module --strip-unneeded -R .comment -R .note.gnu.build-id -R .note.GNU-stack "/out/$module" "/out/${module##*/}"
    done' - $panels/gt9xxnew/gt9xxnew_ts.ko $panels/tlsc6x/tlsc6x.ko >> "$work/build.log" 2>&1 ||
  fail "the modules did not build, see $work/build.log"

result=0
for module in gt9xxnew_ts tlsc6x; do
  mv -- "$work/out/$module.ko" "$work/"
  python3 -I "$here/module.py" compare "$stock/$module.ko" "$work/$module.ko" || result=$?
done
exit "$result"
