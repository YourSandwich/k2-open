#!/bin/bash
# Compile the RFID board's app reference (firmware/rfid/src) with host clang in stock's code shape: -O0, Armv8-M
# Baseline, short enums; MicroLIB's part at -Oz (firmware/rfid/README.md). Given the
# stock image, it also builds the tag key table from it (gen_tag_keys.py; the repo has no key byte); link.sh links.
# usage: firmware/rfid/build.sh <out dir> [stock image]
set -euo pipefail
out=${1:?usage: build.sh <out dir> [stock image]}
here=$(cd -- "$(dirname -- "$0")" && pwd)
mkdir -p -- "$out"
clang --version | head -1
. "$here/cflags.sh"
for s in "$here"/src/*.c; do
  rfd0_cflags "$here/include" "$(basename -- "$s")"
  clang "${cflags[@]}" -c -o "$out/$(basename -- "${s%.c}").o" "$s"
done
for s in "$here"/src/*.s; do
  clang --target=thumbv8m.base-none-eabi -mcpu=cortex-m23 -c -o "$out/$(basename -- "${s%.s}").o" "$s"
done
if [ $# -ge 2 ]; then
  python3 -I "$here/gen_tag_keys.py" "$2" "$out/tag_keys.c"
  rfd0_cflags "$here/include" tag_keys.c
  clang "${cflags[@]}" -c -o "$out/tag_keys.o" "$out/tag_keys.c"
fi
