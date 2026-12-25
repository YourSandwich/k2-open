#!/bin/bash
# Builds libCrLog.so as stock's was, with the start code and the linker's rules that programs/fmtlog/ has for its libraries.
# Two of its functions reach their end without a return value, as in stock: hence -Wno-return-type.
# Before the first run: tests/master_server/headers.sh, and the stock image (tools/stock_image.sh), whose libraries it links.
# usage: programs/services/libCrLog/build.sh OUT      the library is OUT/libCrLog.so
set -euo pipefail
[ $# = 1 ] || { echo "usage: $0 OUT" >&2; exit 2; }
OUT=$(realpath -m -- "$1")
cd "$(dirname -- "$0")/../../.."
. tests/harness/rootfs.sh
. klipper/toolchain/chelper/cross/image.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
. tests/harness/header_stamp.sh
need_headers "$HEADERS" tests/master_server/headers.sh
mkdir -p "$OUT"
podman run --rm --arch "$COMPILER_ARCH" --network none --memory 1g -v "$PWD":/src:ro -v "$HEADERS":/headers:ro -v "$ROOTFS":/rootfs:ro \
  -v "$OUT":/out -w /out "$COMPILER" sh -euc '
for name in CrLog CrPthread; do
  gcc-8 -Os -fno-caller-saves -D_FORTIFY_SOURCE=2 -fPIC -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon \
    -Wall -Wextra -Werror -Wno-unused-result -Wno-return-type -I /headers -c -o "$name.o" "/src/programs/services/libCrLog/$name.c"
done
gcc-8 -c -o crtbeginS.o /src/programs/fmtlog/crtbeginS.S
# The older linker of stock exports seven names for the ends of the data; this one only provides them when they are used.
rules="-shared -z relro --hash-style=sysv"
$(gcc-8 -print-prog-name=ld) $rules --verbose | sed "1,/^=====/d; /^=====/,\$d
  s/PROVIDE (\(_edata\|_end\|__end__\|__bss_start\|__bss_start__\|_bss_end__\|__bss_end__\) = \.)/\1 = ./g" > shared.ld
own() { gcc-8 -print-file-name="$1"; }
gcc-8 -shared -nostartfiles -T shared.ld -o libCrLog.so \
  -Wl,-z,relro,--hash-style=sysv,--no-as-needed,--build-id=none,--disable-new-dtags,--strip-all \
  "$(own crti.o)" crtbeginS.o CrLog.o CrPthread.o /rootfs/lib/libpthread.so.0 -L /rootfs/usr/lib -l:libjson-c.so.5 \
  "$(own crtendS.o)" "$(own crtn.o)"'
echo "$OUT/libCrLog.so"
