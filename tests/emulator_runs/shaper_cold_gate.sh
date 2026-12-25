#!/bin/bash
# Compares two runs of the input shaper from cold (gcode/inputshaper_cold.gcode with shaper_gate.sh's options),
# Creality's modules and yours, or Creality's twice. Each run has to keep pace (pacer_lag.py). Then homing and sweeps
# (g5_diff.py), the records from the homing's probe on (diff.py) and the fits, the saved settings and the CSV files
# (shaper_diff.py --cold) are compared.
# Stall flags, sample counts, file names and process numbers are masked, they differ in every run.
# Ends with 2 when a pair cannot be compared: another pace or link to the main board.
#   tests/emulator_runs/shaper_cold_gate.sh [--mask-caller] <stock> <ours>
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

echo "== the stall flag after homing, each board's window: tests/emulator_runs/cut_pos_diff.py --stall-flag"
python3 tests/emulator_runs/cut_pos_diff.py --stall-flag "$STOCK" "$OUT/stock"
python3 tests/emulator_runs/cut_pos_diff.py --stall-flag "$OURS" "$OUT/ours"
echo "== without what drifts, X's and Y's lines kept: tests/emulator_runs/shaper_diff.py --masked"
python3 tests/emulator_runs/shaper_diff.py --masked "$OUT/stock"
python3 tests/emulator_runs/shaper_diff.py --masked "$OUT/ours"
echo "== the cold G28 and the motion after it: tests/emulator/g5_diff.py ${MASK[*]}"
python3 tests/emulator/g5_diff.py "${MASK[@]}" "$OUT/stock" "$OUT/ours" || fail=1
# only after g5_diff.py, whose N5 reads the wipe's offsets from the records
python3 tests/emulator_runs/shaper_diff.py --record "$OUT/stock"
python3 tests/emulator_runs/shaper_diff.py --record "$OUT/ours"
echo "== the scripted record from the cold G28's probe result on: tests/emulator_runs/diff.py"
python3 tests/emulator_runs/diff.py "$OUT/stock" "$OUT/ours" || fail=1
# the G28 runs inside INPUTSHAPER's macro, so INPUTSHAPER's result stands for it (shaper_diff.py's COLD_SCRIPTS)
echo "== the sweeps, the fits, the saved config, the CSVs, each run's cold G28: tests/emulator_runs/shaper_diff.py --cold"
python3 tests/emulator_runs/shaper_diff.py --cold "$STOCK" "$OURS" || fail=1
exit $fail
