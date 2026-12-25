#!/bin/bash
# Build the C reference of mcu_util for the unit's ABI: gcc-8 8.3.0 against glibc 2.28 in the pinned buster image
# (klipper/toolchain/chelper/Containerfile), stock's target flags (klipper/chelper/build.sh), -Os (its checksum code has stock's
# loop shape, -O2's does not) and _FORTIFY_SOURCE=2 (stock's __printf_chk calls pass flag 1). Fails unless NEEDED is
# stock's and every symbol version is GLIBC_2.28 or lower.
# usage: programs/mcu_util/build.sh [out_dir]   (default ~/.cache/k2-open/flash)
set -euo pipefail
here=$(dirname "$(realpath "$0")")
out=$(realpath -m "${1:-$HOME/.cache/k2-open/flash}")
mkdir -p "$out"
podman run --rm --arch arm --network none -v "$here":/src:ro -v "$out":/out localhost/k2-chelper-buster sh -c '
  set -e
  gcc-8 -std=gnu99 -Os -mcpu=cortex-a7 -mfpu=neon -marm -march=armv7ve+neon -D_FORTIFY_SOURCE=2 \
    -Wall -Wextra -Werror -o /out/mcu_util /src/mcu_util.c -Wl,--no-as-needed -lrt -lpthread
  needed=$(objdump -p /out/mcu_util | sed -n "s/^ *NEEDED *//p" | tr "\n" " ")
  [ "$needed" = "librt.so.1 libpthread.so.0 libc.so.6 " ] || { echo "NEEDED $needed is not stock'"'"'s"; exit 1; }
  objdump -T /out/mcu_util > /tmp/dynsym
  grep -o "GLIBC_[0-9.]*" /tmp/dynsym | sort -u -V > /out/mcu_util.glibc
  [ -s /out/mcu_util.glibc ] || { echo "no GLIBC symbol version read"; exit 1; }
  rc=0; grep -v -x -E "GLIBC_2\.([0-9]|1[0-9]|2[0-8])(\.[0-9]+)?" /out/mcu_util.glibc || rc=$?
  [ "$rc" -eq 1 ] || { echo "a symbol version above GLIBC_2.28, or grep failed (rc $rc)"; exit 1; }'
sha256sum "$out/mcu_util"
tr '\n' ' ' < "$out/mcu_util.glibc"
echo
