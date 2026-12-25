#!/bin/bash
# The bed mesh, stage 2 over two live runs of tests/emulator_runs/gcode/leveling_cold.gcode, stock's G29 from a cold start,
# made one at a time on one revision with the cold homing's flags and K2_BOOT_THERMAL=1 (K2_BOOT_LIVE=1 K2_BOOT_PROBE=1
# K2_BOOT_RS485=1 K2_BOOT_SENSORLESS=1 K2_BOOT_THERMAL=1 K2_BOOT_SCALE=1 K2_BOOT_PACE=<r> K2_BOOT_CYCCNT=fast
# K2_BOOT_USERDATA=1, API script mode): <stock>, and <ours> with every ported module swapped in, or a second stock run.
# It passes when each run is valid by tests/emulator/pacer_lag.py at its own r, tests/emulator/g5_diff.py (--mask-caller
# for a .py swap set) passes on copies without the probe-derived values and the heaters' PWM and readings
# (leveling_diff.py --before-log), and tests/emulator/leveling_diff.py --cold passes on those values, the heaters' PWM
# counts and config_end/.
# A pair on different mcu links or r, or with a run whose link cannot be told, exits 2 first (tests/emulator/link.py).
#   tests/emulator/leveling_cold_gate.sh [--mask-caller] <stock> <ours>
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

python3 tests/emulator/leveling_diff.py --before-log "$STOCK" "$OUT/stock"
python3 tests/emulator/leveling_diff.py --before-log "$OURS" "$OUT/ours"
echo "== the cold G28 and the motion after it: tests/emulator/g5_diff.py ${MASK[*]}"
python3 tests/emulator/g5_diff.py "${MASK[@]}" "$OUT/stock" "$OUT/ours" || fail=1

echo "== the probe-derived values, the heaters' PWM counts and config_end/: tests/emulator/leveling_diff.py --cold"
python3 tests/emulator/leveling_diff.py --cold "$STOCK" "$OURS" || fail=1
exit $fail
