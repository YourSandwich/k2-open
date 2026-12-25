#!/bin/bash
# The input shaper over two live runs of tests/emulator_runs/gcode/inputshaper.gcode made one at a time on one revision
# (K2_BOOT_LIVE=1 K2_BOOT_PROBE=1 K2_BOOT_RS485=1 K2_BOOT_SENSORLESS=1 K2_BOOT_LIS2DW=1 K2_BOOT_SCALE=1 K2_BOOT_PACE=<r>
# K2_BOOT_CYCCNT=fast K2_BOOT_USERDATA=1, API script mode, no CFS): <stock>, and <ours> with every ported module swapped
# in, or a second stock run. It passes when each run is valid by tests/emulator/pacer_lag.py at its own r from klippy's
# start, tests/emulator/diff.py (--mask-caller for a .py swap set) and diff.py (the scripted record) pass on copies
# without what drifts between stock runs (shaper_diff.py --before), and shaper_diff.py passes on the runs. A pair on
# different mcu links or r, or with a run whose link cannot be told, exits 2 first (tests/emulator/link.py).
#   tests/emulator_runs/shaper_gate.sh [--mask-caller] <stock> <ours>
set -euo pipefail
cd "$(dirname "$0")/../.."
MASK=()
[ "$1" != --mask-caller ] || { MASK=(--mask-caller); shift; }
STOCK=$1 OURS=$2
echo "== the mcu link, one for both runs: tests/emulator/link.py"
python3 tests/emulator/link.py "$STOCK" "$OURS"
OUT=$(mktemp -d)
trap 'rm -rf -- "$OUT"' EXIT
fail=0

for run in "$STOCK" "$OURS"; do
  echo "== $run: swaps"
  cat "$run/swaps.txt" 2>/dev/null || echo "none"
  r=$(command grep -a -o 'FAKETIME=+0.0x[0-9.]*' "$run/command.txt" | cut -dx -f2) ||
    { echo "$run: no K2_BOOT_SCALE ratio in command.txt" >&2; exit 2; }
  echo "== $run: tests/emulator/pacer_lag.py at r $r"
  python3 tests/emulator/pacer_lag.py "$run" "$r" || fail=1
done

echo "== without what drifts: tests/emulator_runs/shaper_diff.py --before"
python3 tests/emulator_runs/shaper_diff.py --before "$STOCK" "$OUT/stock"
python3 tests/emulator_runs/shaper_diff.py --before "$OURS" "$OUT/ours"
echo "== without what drifts: tests/emulator/diff.py ${MASK[*]}"
python3 tests/emulator/diff.py "${MASK[@]}" "$OUT/stock" "$OUT/ours" || fail=1
echo "== the scripted record without what drifts: tests/emulator_runs/diff.py"
python3 tests/emulator_runs/diff.py "$OUT/stock" "$OUT/ours" || fail=1
echo "== the sweeps, the fits, the saved config, the CSVs, X's and Y's stepping: tests/emulator_runs/shaper_diff.py"
python3 tests/emulator_runs/shaper_diff.py "$STOCK" "$OURS" || fail=1
exit $fail
