#!/bin/bash
# mymovie and trapq: tests/klipper/mymovie_trapq.py with stock c_helper.so and with ours (klipper/chelper/build.sh, the
# three closed objects in Rust). Both runs must pass and pull the same trapq moves.
#   tests/klipper/mymovie_trapq.sh [our mymovie, container path]   (default /cache/cython/mymovie.cpython-39.so)
set -euo pipefail
cd "$(dirname "$0")/../.."
OURS=${1:-/cache/cython/mymovie.cpython-39.so}
OUT=${K2_CACHE:-$HOME/.cache/k2-open}/work/mymovie_trapq
mkdir -p "$OUT"
klipper/chelper/build.sh "$OUT/build" 2>&1 | command grep -v -e 'conflicts with -march' -e GNU-stack -e deprecated || true
tests/harness/run.sh tests/klipper/mymovie_trapq.py "$OURS" | command grep -v 'GCC compiler not found' | tee "$OUT/stock_chelper.txt"
K2_CHELPER="$OUT/build/c_helper.so" tests/harness/run.sh tests/klipper/mymovie_trapq.py "$OURS" \
  | command grep -v 'GCC compiler not found' | tee "$OUT/rust_chelper.txt"
cmp "$OUT/stock_chelper.txt" "$OUT/rust_chelper.txt"
echo "PASS: identical with stock c_helper.so and with ours"
