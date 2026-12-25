#!/bin/bash
# mymovie's compiled form against stock's blob:
# - every imported symbol with its version, and NEEDED: identical;
# - ELF attributes: identical but for Tag_CPU_name (7-A for 7VE, notes/cython_build.md);
# - tests/harness/surface.py and tests/harness/init_probe.py: identical to mymovie.surface.txt and init.txt;
# - exports: reported, since stock's hand-written C++ API cannot exist in a .pyx port (DEVIATIONS).
#   tests/klipper/mymovie_form.sh   (ours: ~/.cache/k2-open/cython/mymovie.cpython-39.so)
set -euo pipefail
cd "$(dirname "$0")/../.."
. tests/harness/rootfs.sh
STOCK=$ROOTFS/usr/share/klipper/klippy/mymodule/mymovie.cpython-39.so
OURS=${K2_CACHE:-$HOME/.cache/k2-open}/cython/mymovie.cpython-39.so
OUT=${K2_CACHE:-$HOME/.cache/k2-open}/work/mymovie_form
GCC='GCC compiler not found. Skipping compilation.'
REF=tests/recorded/mymovie
[ -f "$OURS" ] || { echo "no $OURS: ./build.sh makes it" >&2; exit 2; }
mkdir -p "$OUT"
imports() { objdump -T "$1" | awk '/\*UND\*/ {print $(NF-1), $NF}' | sort -u; }
exports() { objdump -T "$1" | awk '!/\*UND\*/ && $2 ~ /[gw]/ {print $NF}' | sort -u; }
needed() { readelf -d "$1" | awk '/NEEDED/ {print $NF}' | sort; }
diff <(imports "$STOCK") <(imports "$OURS")
diff <(needed "$STOCK") <(needed "$OURS")
diff <(readelf -A "$STOCK" | command grep -v Tag_CPU_name) <(readelf -A "$OURS" | command grep -v Tag_CPU_name)
tests/harness/run.sh tests/klipper/mymovie_ours.py /cache/cython/mymovie.cpython-39.so tests/harness/surface.py mymodule.mymovie \
  | command grep -vxF "$GCC" > "$OUT/surface.txt"
diff $REF.surface.txt "$OUT/surface.txt"
tests/harness/run.sh tests/klipper/mymovie_ours.py /cache/cython/mymovie.cpython-39.so tests/harness/init_probe.py mymodule.mymovie - \
  "--setup=$(cat tests/klipper/mymovie.setup.py)" | command grep -vxF "$GCC" > "$OUT/init.txt"
diff $REF.init.txt "$OUT/init.txt"
echo "PASS: $(imports "$STOCK" | wc -l) imports and NEEDED identical, attributes identical but Tag_CPU_name, surface and init identical"
echo "exports: stock $(exports "$STOCK" | wc -l), ours $(exports "$OURS" | wc -l), common $(comm -12 <(exports "$STOCK") <(exports "$OURS") | wc -l)"
