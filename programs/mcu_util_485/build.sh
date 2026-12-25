#!/bin/bash
# Build the C reference of mcu_util_485 for the unit's ABI as programs/mcu_util/build.sh builds mcu_util (gcc-8 8.3.0,
# glibc 2.28, klipper/chelper/build.sh's target flags, -Os, _FORTIFY_SOURCE=2), linked against the stock rootfs's own
# libjson-c.so.5 (json-c 0.14) and libCrLog.so, so NEEDED is stock's. Fails on another NEEDED or a symbol version
# above GLIBC_2.28. usage: programs/mcu_util_485/build.sh [out_dir]   (default ~/.cache/k2-open/flash)
set -euo pipefail
here=$(dirname "$(realpath "$0")")
out=$(realpath -m "${1:-$HOME/.cache/k2-open/flash}")
. "$(dirname "$0")/../../tests/harness/rootfs.sh"
mkdir -p "$out"
podman run --rm --arch arm --network none -v "$here":/src:ro -v "$out":/out -v "$ROOTFS/usr/lib":/stock:ro \
  localhost/k2-chelper-buster sh -c '
  set -e
  gcc-8 -std=gnu99 -Os -mcpu=cortex-a7 -mfpu=neon -marm -march=armv7ve+neon -D_FORTIFY_SOURCE=2 \
    -Wall -Wextra -Werror -o /out/mcu_util_485 /src/mcu_util_485.c -L/stock -Wl,-rpath-link=/stock \
    -Wl,--no-as-needed -lrt -lpthread -lm -l:libCrLog.so -l:libjson-c.so.5
  needed=$(objdump -p /out/mcu_util_485 | sed -n "s/^ *NEEDED *//p" | tr "\n" " ")
  [ "$needed" = "librt.so.1 libpthread.so.0 libm.so.6 libCrLog.so libjson-c.so.5 libc.so.6 " ] ||
    { echo "NEEDED $needed is not stock'"'"'s"; exit 1; }
  objdump -T /out/mcu_util_485 > /tmp/dynsym
  grep -o "GLIBC_[0-9.]*" /tmp/dynsym | sort -u -V > /out/mcu_util_485.glibc
  [ -s /out/mcu_util_485.glibc ] || { echo "no GLIBC symbol version read"; exit 1; }
  rc=0; grep -v -x -E "GLIBC_2\.([0-9]|1[0-9]|2[0-8])(\.[0-9]+)?" /out/mcu_util_485.glibc || rc=$?
  [ "$rc" -eq 1 ] || { echo "a symbol version above GLIBC_2.28, or grep failed (rc $rc)"; exit 1; }'
sha256sum "$out/mcu_util_485"
tr '\n' ' ' < "$out/mcu_util_485.glibc"
echo
