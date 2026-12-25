#!/bin/bash
# Parity gate part (b) for serial_485_wrapper on one form of ours: py (the source run directly) or compiled
# (klipper/toolchain/cython_build.sh). The replay probe drives the corpus (tests/klipper/serial_485_wrapper_replay.json, from recorded
# stock boots) through stock and ours over a PTY; bus_replay_check.py holds stock's output to the runs, its mutants to a
# difference, and ours to stock's less c_helper's buffer dumps. --rust <c_helper.so> adds ours on that C queue
# (klipper/chelper/build.sh), for c_helper's gate. Runs where tests/harness/run.sh may run podman; a failure prints run.sh's stderr.
#   tests/klipper/serial_485_wrapper_replay.sh py|compiled [--rust <c_helper.so>]   (K2_KEEP_TMP=1 keeps the temporary dir)
set -euo pipefail
cd "$(dirname "$0")/../.."
M=serial_485_wrapper
case ${1:-} in
  py) OURS=(tests/harness/ours.py) ;;
  compiled) OURS=(tests/harness/ours.py --compiled) ;;
  *) echo "usage: $0 py|compiled [--rust <c_helper.so>]" >&2; exit 2 ;;
esac
RUST=
if [ $# = 3 ] && [ "$2" = --rust ]; then
  RUST=$(realpath "$3")
elif [ $# != 1 ]; then
  echo "usage: $0 py|compiled [--rust <c_helper.so>]" >&2; exit 2
fi
GCC='GCC compiler not found. Skipping compilation.'
OUT=$(mktemp -d)
finish() {
  local status=$?
  if [ "$status" != 0 ] && [ -s "$OUT/stderr" ]; then echo "== tests/harness/run.sh's stderr" >&2; cat -- "$OUT/stderr" >&2; fi
  if [ "${K2_KEEP_TMP:-}" = 1 ]; then echo "kept $OUT" >&2; else rm -rf -- "$OUT"; fi
}
trap finish EXIT
run() { tests/harness/run.sh "$@" 2>>"$OUT/stderr" | { grep -vxF "$GCC" || true; }; }

echo "== bus replay, stock against the runs"
run tests/klipper/${M}_replay.py $M > "$OUT/stock.txt"
python3 tests/harness/bus_replay_check.py tests/klipper/${M}_replay.json "$OUT/stock.txt"
echo "== bus replay, ours ($1) against stock"
run "${OURS[@]}" tests/klipper/${M}_replay.py $M > "$OUT/ours.txt"
python3 tests/harness/bus_replay_check.py --diff "$OUT/stock.txt" "$OUT/ours.txt"
if [ -n "$RUST" ]; then
  echo "== bus replay, ours ($1) on $RUST against stock"
  K2_CHELPER=$RUST run "${OURS[@]}" tests/klipper/${M}_replay.py $M > "$OUT/ours_rust.txt"
  python3 tests/harness/bus_replay_check.py --diff "$OUT/stock.txt" "$OUT/ours_rust.txt"
fi
echo "== bus replay passes ($1)"
