#!/bin/bash
# Build the keybox reference as stock was built: gcc-8 8.3.0 in the pinned buster image (klipper/toolchain/chelper/Containerfile),
# stock's target flags (Tag_CPU_name 7VE, VFPv3 + NEON, hard float, ARM code, EXEC, no stack protector), main's
# unit -Os with _FORTIFY_SOURCE=2 (stock calls __printf_chk and packs its strings unaligned), the library units
# -O0 -fPIC (stock spills every value and reaches its data pc-relative), linked in stock's address order.
# --mutant moves copy1 one sector, for the differential's run that must fail.
# Usage: programs/keybox/build.sh OUT_DIR [--mutant]
set -euo pipefail
cd "$(dirname "$0")"
[ $# -eq 1 ] || { [ $# -eq 2 ] && [ "$2" = --mutant ]; } || { echo "usage: $0 OUT_DIR [--mutant]" >&2; exit 2; }
OUT=$(realpath -m "$1")
SRC=$PWD
mkdir -p "$OUT"
if [ $# -eq 2 ]; then
  SRC=$OUT/mutant_src
  rm -rf -- "${SRC:?}"
  mkdir -p "$SRC"
  cp -- ./*.c ./*.h "$SRC"/
  sed -i 's/\* 16 + 8) \* 0x200)/* 16 + 9) * 0x200)/' "$SRC/sunxi_secure_storage.h"
  grep -q '\* 16 + 9) \* 0x200)' "$SRC/sunxi_secure_storage.h" || { echo "mutant edit did not apply" >&2; exit 2; }
fi
podman run --rm --arch arm --network none --memory 2g -v "$SRC":/src:ro -v "$OUT":/out -w /src \
  localhost/k2-chelper-buster sh -ec '
T="-marm -march=armv7ve -mfpu=neon -mfloat-abi=hard -fno-stack-protector -Wall -Wextra -Werror"
gcc-8 $T -c -Os -fno-pie -D_FORTIFY_SOURCE=2 -o /out/keybox.o keybox.c
for u in sunxi_secure_storage sst_storage crc32; do gcc-8 $T -c -O0 -fPIC -o /out/$u.o $u.c; done
gcc-8 -marm -no-pie -o /out/keybox /out/keybox.o /out/sunxi_secure_storage.o /out/sst_storage.o /out/crc32.o'
