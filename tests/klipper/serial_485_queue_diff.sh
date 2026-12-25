#!/bin/bash
# Differential test: stock c_helper.so against ours (all three objects in Rust), both driven by
# tests/klipper/serial_485_queue_diff.py over a pty pair on the stock interpreter. Stock runs twice to show the
# transcript itself is deterministic. nice(-20) in the queue's thread fails in the container for both
# (RLIMIT_NICE); that is a harness limit, not a difference.
set -euo pipefail
cd "$(dirname "$0")/../.."
. tests/harness/rootfs.sh
OUT=${K2_CACHE:-$HOME/.cache/k2-open}/work/serial_485_queue_diff
mkdir -p "$OUT"
klipper/chelper/build.sh "$OUT/build" 2>&1 | command grep -v -e 'conflicts with -march' -e GNU-stack -e deprecated || true
run() {
  podman run --rm --network none -v "$PWD/tests/klipper/serial_485_queue_diff.py":/t.py:ro "$@" \
    --rootfs "$ROOTFS:O" /usr/bin/python3 -B /t.py 2>&1 | command grep -v 'GCC compiler not found'
}
run > "$OUT/stock.txt"
run > "$OUT/stock2.txt"
run -v "$OUT/build/c_helper.so":/usr/share/klipper/klippy/chelper/c_helper.so:ro > "$OUT/ours.txt"
cmp "$OUT/stock.txt" "$OUT/stock2.txt"
cmp "$OUT/stock.txt" "$OUT/ours.txt"
! command grep -q TIMEOUT "$OUT/stock.txt"
echo "PASS: $(command grep -c '^==' "$OUT/stock.txt") steps, $(wc -l < "$OUT/stock.txt") lines identical, stock (twice) vs ours"
