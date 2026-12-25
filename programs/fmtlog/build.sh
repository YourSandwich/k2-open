#!/bin/bash
# Builds the logger's three libraries, the same bytes as stock's: libfmt.so.11.1.3 and libfmtlog.so from their published sources
# (fetch.sh), and libfmtlog-wrapper.so, which adds logc.cpp and LogRoller.cpp.
# Needs podman and the stock image (tools/stock_image.sh), whose C library it links.
# usage: programs/fmtlog/build.sh OUT
set -euo pipefail
[ $# = 1 ] || { echo "usage: $0 OUT" >&2; exit 2; }
OUT=$(realpath -m -- "$1")
cd "$(dirname -- "$0")/../.."
. tests/harness/rootfs.sh
. klipper/toolchain/chelper/cross/image.sh
mkdir -p "$OUT"
rm -rf -- "${OUT:?}/src"
programs/fmtlog/fetch.sh "$OUT/src"

podman run --rm --arch "$COMPILER_ARCH" --network none --memory 3g -v "$PWD/programs/fmtlog":/src:ro -v "$OUT":/out \
  -v "$ROOTFS":/rootfs:ro -w /out "$COMPILER" sh -euc '
compile() {
  g++-8 -std=c++17 -O3 -Wall -fno-caller-saves -D_FORTIFY_SOURCE=2 -DNDEBUG -fPIC -marm -mcpu=cortex-a7 -mfpu=neon \
    -mfloat-abi=hard -I src/fmt/include -I src "$@"
}
compile -c -o format.o src/fmt/src/format.cc & format=$!
compile -c -o fmtlog.o src/fmtlog.cc & fmtlog=$!
wait $format; wait $fmtlog
compile -c -o os.o src/fmt/src/os.cc
compile -c -o logc.o /src/logc.cpp
compile -Wno-unused-result -c -o LogRoller.o /src/LogRoller.cpp
gcc-8 -c -o crtbeginS.o /src/crtbeginS.S

# The older linker of stock exports seven names for the ends of the data; this one only provides them when they are used.
rules="-shared -z relro -z now --hash-style=sysv"
$(g++-8 -print-prog-name=ld) $rules --verbose | sed "1,/^=====/d; /^=====/,\$d
  s/PROVIDE (\(_edata\|_end\|__end__\|__bss_start\|__bss_start__\|_bss_end__\|__bss_end__\) = \.)/\1 = ./g" > shared.ld
own() { g++-8 -print-file-name="$1"; }
link() {
  name=$1; soname=$2; shift 2
  g++-8 -shared -nostartfiles -T shared.ld -o "$name" \
    -Wl,-z,relro,-z,now,--hash-style=sysv,--no-as-needed,--build-id=none,--disable-new-dtags,-Bsymbolic-functions,--strip-all,-soname,"$soname" \
    "$(own crti.o)" crtbeginS.o /rootfs/lib/librt.so.1 /rootfs/lib/libpthread.so.0 "$@" "$(own crtendS.o)" "$(own crtn.o)"
}
link libfmt.so.11.1.3 libfmt.so.11 format.o os.o
link libfmtlog.so libfmtlog.so fmtlog.o
link libfmtlog-wrapper.so libfmtlog-wrapper.so fmtlog.o logc.o LogRoller.o'
echo "$OUT: libfmt.so.11.1.3 libfmtlog.so libfmtlog-wrapper.so"
