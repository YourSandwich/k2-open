#!/bin/bash
# Differential test: stock c_helper.so against ours (all three objects in Rust), both driven by
# tests/klipper/msgblock_485_diff.py on the stock interpreter.
set -euo pipefail
cd "$(dirname "$0")/../.."
. tests/harness/rootfs.sh
OUT=${K2_CACHE:-$HOME/.cache/k2-open}/work/msgblock_485_diff
mkdir -p "$OUT"
klipper/chelper/build.sh "$OUT/build" 2>&1 \
  | command grep -v -e 'conflicts with -march' -e GNU-stack -e deprecated || true
run() {
  podman run --rm --network none -v "$PWD/tests/klipper/msgblock_485_diff.py":/t.py:ro "$@" \
    --rootfs "$ROOTFS:O" /usr/bin/python3 -B /t.py | command grep -v 'GCC compiler not found'
}
run > "$OUT/stock.txt"
run -v "$OUT/build/c_helper.so":/usr/share/klipper/klippy/chelper/c_helper.so:ro > "$OUT/ours.txt"
cmp "$OUT/stock.txt" "$OUT/ours.txt"
echo "PASS: $(command grep -c '^case' "$OUT/stock.txt") cases, $(wc -l < "$OUT/stock.txt") lines identical, stock c_helper.so vs ours"
