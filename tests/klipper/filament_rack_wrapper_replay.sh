#!/bin/bash
# Parity gate part (b) for filament_rack_wrapper on one form of ours: py (the source run directly) or compiled
# (klipper/toolchain/cython_build.sh). The replay corpus (tests/klipper/filament_rack_wrapper_replay.json, from recorded stock boots) runs
# through stock and ours in tests/harness/drive.py; replay_check.py holds stock's record to the runs' lines and statuses, its
# mutants to a difference, drive_diff.py ours to stock's; a rack whose flush tests box's check `if not ret:` must differ
# (tests/klipper/filament_rack_wrapper_replay_mutant.py). Runs where tests/harness/run.sh may run podman; a failure prints its stderr.
#   tests/klipper/filament_rack_wrapper_replay.sh py|compiled   (K2_KEEP_TMP=1 keeps the temporary directory)
set -euo pipefail
cd "$(dirname "$0")/../.."
M=filament_rack_wrapper
case ${1:-} in
  py) OURS=(tests/harness/ours.py) ;;
  compiled) OURS=(tests/harness/ours.py --compiled) ;;
  *) echo "usage: $0 py|compiled" >&2; exit 2 ;;
esac
GCC='GCC compiler not found. Skipping compilation.'
OUT=$(mktemp -d)
finish() {
  local status=$?
  if [ "$status" != 0 ] && [ -s "$OUT/stderr" ]; then echo "== tests/harness/run.sh's stderr" >&2; cat -- "$OUT/stderr" >&2; fi
  if [ "${K2_KEEP_TMP:-}" = 1 ]; then echo "kept $OUT" >&2; else rm -rf -- "$OUT"; fi
}
trap finish EXIT
run() { tests/harness/run.sh "$@" 2>>"$OUT/stderr" | { grep -vxF "$GCC" || true; }; }

echo "== replay, stock against the runs"
run tests/harness/drive.py $M stock tests/klipper/${M}_replay.py > "$OUT/stock.txt"
python3 tests/harness/replay_check.py tests/klipper/${M}_replay.json "$OUT/stock.txt"
echo "== replay, ours ($1) against stock"
run "${OURS[@]}" tests/harness/drive.py $M stock tests/klipper/${M}_replay.py > "$OUT/ours.txt"
python3 tests/harness/drive_diff.py "$OUT/stock.txt" "$OUT/ours.txt"
echo "== replay, a rack testing box's check 'if not ret:' against stock"
run tests/klipper/${M}_replay_mutant.py $M > "$OUT/mutant.txt"
diffed=0
python3 tests/harness/drive_diff.py "$OUT/stock.txt" "$OUT/mutant.txt" > "$OUT/mutant_diff.txt" || diffed=$?
if [ "$diffed" = 0 ]; then
  echo "the 'if not ret:' mutant holds as stock: the replay does not see that test" >&2
  exit 1
elif [ "$diffed" != 1 ]; then
  echo "drive_diff of the 'if not ret:' mutant exited $diffed, not 1 (differs)" >&2
  exit 1
fi
python3 tests/harness/replay_check.py --flush-mutant tests/klipper/${M}_replay.json "$OUT/stock.txt" "$OUT/mutant.txt"
echo "== replay passes ($1)"
