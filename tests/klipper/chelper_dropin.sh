#!/bin/bash
# Drop-in gate for our c_helper.so: build it (switches as in klipper/chelper/build.sh), then require the
# dynamic export set (name + type) to equal stock's, no GLIBC version above 2.28, and klippy's
# chelper.get_ffi() to load it in the stock rootfs and resolve every cdef function.
# Usage: tests/klipper/chelper_dropin.sh [serial_485_queue=rust|stock] [msgblock_485=rust|stock] [filament_change=rust|stock]
set -euo pipefail
cd "$(dirname "$0")/../.."
. tests/harness/rootfs.sh
OUT=${K2_CACHE:-$HOME/.cache/k2-open}/work/dropin
klipper/chelper/build.sh "$OUT" "$@" 2>&1 | command grep -v -e 'conflicts with -march' -e GNU-stack -e deprecated || true
podman run --rm --arch arm -v "$OUT":/b -v "$ROOTFS/usr/share/klipper/klippy/chelper":/stock:ro \
  localhost/k2-chelper-buster sh -ec '
nm -D --defined-only /stock/c_helper.so | awk "{print \$2, \$3}" | sort -k2 > /b/exports_stock.txt
nm -D --defined-only /b/c_helper.so | awk "{print \$2, \$3}" | sort -k2 > /b/exports_ours.txt
diff /b/exports_stock.txt /b/exports_ours.txt
echo "export set identical: $(wc -l < /b/exports_ours.txt) symbols"
v=$(objdump -T /b/c_helper.so | grep -o "GLIBC_[0-9.]*" | sort -uV | tail -1)
echo "highest GLIBC version needed: $v"
[ "$(printf "%s\nGLIBC_2.28\n" "$v" | sort -V | tail -1)" = GLIBC_2.28 ]
'
sha256sum "$OUT/c_helper.so"
podman run --rm --network none -v "$PWD/tests/klipper/chelper_dropin.py":/dropin.py:ro \
  -v "$OUT/c_helper.so":/usr/share/klipper/klippy/chelper/c_helper.so:ro \
  --rootfs "$ROOTFS:O" /usr/bin/python3 -B /dropin.py \
  | command grep -v 'GCC compiler not found'
