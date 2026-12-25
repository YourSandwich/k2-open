#!/bin/bash
# Differential test: stock c_helper.so against ours (all three objects in Rust), both driven by
# tests/klipper/filament_change_diff.py on the stock interpreter.
set -euo pipefail
cd "$(dirname "$0")/../.."
. tests/harness/rootfs.sh
OUT=${K2_CACHE:-$HOME/.cache/k2-open}/work/filament_change_diff
mkdir -p "$OUT"
klipper/chelper/build.sh "$OUT/build" 2>&1 \
  | command grep -v -e 'conflicts with -march' -e GNU-stack -e deprecated || true
run() {
  podman run --rm --network none -v "$PWD/tests/klipper/filament_change_diff.py":/t.py:ro -v "$OUT":/out "${@:2}" \
    --rootfs "$ROOTFS:O" /usr/bin/python3 -B /t.py "/out/$1.txt" \
    | command grep -v 'GCC compiler not found' > "$OUT/$1.stdout"
}
run stock
run ours -v "$OUT/build/c_helper.so":/usr/share/klipper/klippy/chelper/c_helper.so:ro
cmp "$OUT/stock.txt" "$OUT/ours.txt"
cmp "$OUT/stock.stdout" "$OUT/ours.stdout"
echo "PASS: $(wc -l < "$OUT/stock.txt") lines identical, main printed: $(cat "$OUT/stock.stdout")"
