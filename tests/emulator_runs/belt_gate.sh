#!/bin/bash
# Compares two runs of the belt tension (options in tests/emulator/README.md; or gcode/belt_tension_off.gcode with
# K2_BOOT_BELT=off), Creality's modules and yours, or Creality's twice. Each run has to keep pace (pacer_lag.py) and
# pass belt_check.py, then the records are compared without what the x and y boards' stall race moves (cut_pos_diff.py
# --before, belt_diff.py, racing_pair.py).
# Ends: 1 a difference, 2 a pair that cannot be compared, 3 a belt board's receive bug struck, 4 a reading is undecided.
#   tests/emulator_runs/belt_gate.sh [--mask-caller] <stock> <ours>      (--mask-caller: your modules are .py files)
set -euo pipefail
cd "$(dirname "$0")/../.."
MASK=()
[ "$1" != --mask-caller ] || { MASK=(--mask-caller); shift; }
STOCK=$1 OURS=$2
echo "== the mcu link, one for both runs: tests/emulator/link.py"
python3 tests/emulator/link.py "$STOCK" "$OURS"
OUT=$(mktemp -d)
trap 'rm -rf -- "$OUT"' EXIT
fail=0 fired=0 undecided=0

for run in "$STOCK" "$OURS"; do
  echo "== $run: swaps"
  cat "$run/swaps.txt" 2>/dev/null || echo "none"
  r=$(command grep -a -o 'FAKETIME=+0.0x[0-9.]*' "$run/command.txt" | cut -dx -f2) ||
    { echo "$run: no K2_BOOT_SCALE ratio in command.txt" >&2; exit 2; }
  echo "== $run: tests/emulator/pacer_lag.py at r $r"
  python3 tests/emulator/pacer_lag.py "$run" "$r" || fail=1
  echo "== $run: tests/emulator_runs/belt_check.py"
  status=0
  python3 tests/emulator_runs/belt_check.py "$run" || status=$?
  case $status in 0) ;; 3) fired=1 ;; 4) undecided=1 ;; *) fail=1 ;; esac
done

echo "== the stall flag after homing, each board's window: tests/emulator_runs/cut_pos_diff.py --before"
python3 tests/emulator_runs/cut_pos_diff.py --before "$STOCK" "$OUT/stock"
python3 tests/emulator_runs/cut_pos_diff.py --before "$OURS" "$OUT/ours"
echo "== off target, mdlx's readings after BELT_MDL_INFO's: tests/emulator_runs/belt_diff.py --before-off"
python3 tests/emulator_runs/belt_diff.py --before-off "$OUT/stock"
python3 tests/emulator_runs/belt_diff.py --before-off "$OUT/ours"
echo "== without what the race moves: tests/emulator/diff.py ${MASK[*]}"
python3 tests/emulator/diff.py "${MASK[@]}" "$OUT/stock" "$OUT/ours" || fail=1
echo "== the scripted record without what the race moves: tests/emulator_runs/diff.py"
python3 tests/emulator_runs/diff.py "$OUT/stock" "$OUT/ours" || fail=1
echo "== the race: tests/emulator/racing_pair.py"
python3 tests/emulator/racing_pair.py "$STOCK" "$OURS" || fail=1
echo "== X's and Y's runs, the approaches, the stall flags: tests/emulator_runs/belt_diff.py"
python3 tests/emulator_runs/belt_diff.py "$STOCK" "$OURS" || fail=1
[ $fired = 0 ] || { echo "not judged: a belt board's receive defect fired"; exit 3; }
[ $fail = 0 ] || exit 1
[ $undecided = 0 ] || { echo "undecided: a reading equal to the conversion before the one latched"; exit 4; }
