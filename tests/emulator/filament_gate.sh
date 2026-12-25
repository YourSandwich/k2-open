#!/bin/bash
# Compares two runs of a filament change (options in README.md), Creality's modules and yours, or Creality's twice. Each
# run has to keep pace (pacer_lag.py) and pass filament_live_check.py. Up to the change both have to be alike (diff.py),
# then the change itself and the flush are compared by filament_flow_diff.py, which knows what may differ.
# Ends with 2 when a pair cannot be compared: another pace or link to the main board, or a flush in one run alone.
#   tests/emulator/filament_gate.sh <stock> <ours>
set -euo pipefail
cd "$(dirname "$0")/../.."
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
  echo "== $run: tests/emulator/filament_live_check.py"
  python3 tests/emulator/filament_live_check.py "$run" || fail=1
done

python3 tests/emulator/filament_flow_diff.py --before "$STOCK" "$OUT/stock"
python3 tests/emulator/filament_flow_diff.py --before "$OURS" "$OUT/ours"

echo "== the copies' lengths: tests/emulator/filament_flow_diff.py --counts"
python3 tests/emulator/filament_flow_diff.py --counts "$OUT/stock" "$OUT/ours" || fail=1

echo "== before the flow window: tests/emulator/diff.py"
python3 tests/emulator/diff.py "$OUT/stock" "$OUT/ours" || fail=1

echo "== the script's record before the flow window: tests/emulator_runs/diff.py"
python3 tests/emulator_runs/diff.py "$OUT/stock" "$OUT/ours" || fail=1

echo "== the flow window: tests/emulator/filament_flow_diff.py"
python3 tests/emulator/filament_flow_diff.py "$STOCK" "$OURS" || fail=1
status=0
python3 tests/emulator/filament_flow_diff.py --flush "$STOCK" "$OURS" || status=$?
[ $status != 2 ] || exit 2
[ $status = 0 ] || fail=1

[ "$fail" = 0 ] && echo "== filament change passes" || echo "== filament change FAILS"
exit $fail
