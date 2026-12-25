#!/bin/bash
# mymovie's allocations: tests/klipper/mymovie_heap.py on stock and on ours; the counts must be identical.
#   tests/klipper/mymovie_heap.sh [our mymovie, container path]   (default /cache/cython/mymovie.cpython-39.so)
set -euo pipefail
cd "$(dirname "$0")/../.."
OURS=${1:-/cache/cython/mymovie.cpython-39.so}
OUT=${K2_CACHE:-$HOME/.cache/k2-open}/work/mymovie_heap
mkdir -p "$OUT"
tests/harness/run.sh tests/klipper/mymovie_heap.py stock | command grep -v 'GCC compiler not found' | tee "$OUT/stock.txt"
tests/harness/run.sh tests/klipper/mymovie_heap.py "$OURS" | command grep -v 'GCC compiler not found' | tee "$OUT/ours.txt"
cmp "$OUT/stock.txt" "$OUT/ours.txt"
echo "PASS: identical allocation counts"
