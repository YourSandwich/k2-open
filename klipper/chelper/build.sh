#!/bin/bash
# Build a drop-in c_helper.so: stock's Makefile, unmodified, for its open objects in the pinned
# buster image, then a link mirroring Makefile:29 with the three closed objects appended. Each of
# them is "rust" (our crate, only that module compiled in) or "stock" (the GCC 8.3 reader's relink
# of Creality's bytecode, the shipped code word for word; never committed). Output: OUT_DIR/c_helper.so
# Usage: chelper/build.sh OUT_DIR [serial_485_queue=rust|stock] [msgblock_485=rust|stock] [filament_change=rust|stock]
set -euo pipefail
cd "$(dirname "$0")"
OUT=$(realpath -m "$1")
shift
declare -A pick=([serial_485_queue]=rust [msgblock_485]=rust [filament_change]=rust)
for arg in "$@"; do
  [[ $arg =~ ^(serial_485_queue|msgblock_485|filament_change)=(rust|stock)$ ]] || { echo "bad argument: $arg" >&2; exit 2; }
  pick[${BASH_REMATCH[1]}]=${BASH_REMATCH[2]}
done
STOCK=$(realpath "${K2_ROOTFS:-$HOME/k2-firmware/1.1.8.0/rootfs}/usr/share/klipper/klippy/chelper")
mkdir -p "$OUT/standin"
features= stock_objs= extras=
for name in serial_485_queue msgblock_485 filament_change; do
  if [ "${pick[$name]}" = rust ]; then
    features+="$name,"
  else
    stock_objs+="$name.o "
    extras+="../standin/$name.o "
  fi
done
if [ -n "$features" ]; then
  # one target dir per OUT_DIR: a shared one hands a fresh build another source tree's libchelper.a
  CARGO_TARGET_DIR=$OUT/target cargo build --release --quiet --no-default-features --features "${features%,}"
  cp "$OUT/target/armv7-unknown-linux-gnueabihf/release/libchelper.a" "$OUT/"
  extras+="../chelper.o"
fi
if [ -n "$stock_objs" ]; then
  podman run --rm -v "$STOCK":/stock:ro -v "$OUT/standin":/w -w /w localhost/k2-gcc83-lto:c sh -ec "
    for o in $stock_objs; do
      arm-linux-gnueabihf-gcc -flto -fno-use-linker-plugin -O2 -fPIC -r -nostdlib -o \$o /stock/\$o
    done"
fi
podman run --rm --arch arm -v "$STOCK":/stock:ro -v "$OUT":/out -w /out localhost/k2-chelper-buster sh -ec "
rm -rf src && mkdir src && cp -a /stock/. src/ && cd src
make -s CFLAGS='-Wall -g -O2 -flto -fwhole-program -fno-use-linker-plugin -mcpu=cortex-a7 -mfpu=neon -marm -march=armv7ve+neon'
OBJECTS=\$(make -s --no-print-directory --eval 'print-objects: ; @echo \$(OBJECTS)' print-objects)
if [ -n '$features' ]; then
  ar x ../libchelper.a \$(ar t ../libchelper.a | grep '^chelper-')
  nm --defined-only -g chelper-*.o | awk '\$3 !~ /^_R/ {print \$3}' > ../exports.txt
  objcopy --keep-global-symbols=../exports.txt chelper-*.o ../chelper.o
  rm chelper-*.o
fi
# binutils 2.31 only PROVIDEs these; stock's linker defined and exported them
gcc -shared -fPIC -o ../c_helper.so \$OBJECTS $extras -Wl,-u,__bss_start,-u,__bss_start__,-u,__bss_end__,-u,_bss_end__,-u,__end__,-u,_edata,-u,_end
"
