#!/bin/bash
# mymovie runtime record (tests/klipper/mymovie_drive.py) on the stock interpreter.
#   tests/klipper/mymovie_drive.sh                  stock twice, byte-identical; the record is the reference
#                                           tests/recorded/mymovie.drive.txt
#   tests/klipper/mymovie_drive.sh ours <impl>      our implementation (a container path, e.g. /cache/...)
#                                           against the committed reference
# CPU time per scenario lands in $OUT/<run>.cpu.
set -euo pipefail
cd "$(dirname "$0")/../.."
OUT=${K2_CACHE:-$HOME/.cache/k2-open}/work/mymovie_drive
mkdir -p "$OUT"
REF=tests/recorded/mymovie.drive.txt
if [ "${1:-stock}" = stock ]; then
  tests/harness/run.sh tests/klipper/mymovie_drive.py stock > "$OUT/stock1.txt" 2> "$OUT/stock1.cpu"
  tests/harness/run.sh tests/klipper/mymovie_drive.py stock > "$OUT/stock2.txt" 2> "$OUT/stock2.cpu"
  cmp "$OUT/stock1.txt" "$OUT/stock2.txt"
  echo "PASS: two stock runs identical, $(command grep -c '^== ' "$OUT/stock1.txt") scenarios, $(wc -l < "$OUT/stock1.txt") lines ($OUT/stock1.txt)"
else
  tests/harness/run.sh tests/klipper/mymovie_drive.py ours "$2" > "$OUT/ours.txt" 2> "$OUT/ours.cpu"
  diff "$REF" "$OUT/ours.txt"
  echo "PASS: ours identical to $REF"
fi
