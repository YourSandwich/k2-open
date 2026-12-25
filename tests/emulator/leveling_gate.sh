#!/bin/bash
# The bed mesh, stage 1 (tests/emulator/leveling_diff.py) over two live runs of
# tests/emulator/gcode/leveling_stage1.gcode made one at a time on one revision (K2_BOOT_LIVE=1 K2_BOOT_RS485=1
# K2_BOOT_PROBE=1 K2_BOOT_USERDATA=1 K2_BOOT_CYCCNT=fast K2_BOOT_SCALE=1 K2_BOOT_PACE=<r> K2_BOOT_IDLE=45): <stock>, and
# <ours> with every ported module swapped in, or a second stock run, both on one mcu link and at one r
# (tests/emulator/link.py; exit 2 otherwise). It passes when each run is valid by tests/emulator/pacer_lag.py at its own r
# from klippy's start, tests/emulator/diff.py (--mask-caller for a .py swap set) passes on copies without the
# probe-derived values (leveling_diff.py --before), and tests/emulator/leveling_diff.py passes on those values.
#   tests/emulator/leveling_gate.sh [--mask-caller] <stock> <ours>
set -euo pipefail
cd "$(dirname "$0")/../.."
MASK=()
[ "$1" != --mask-caller ] || { MASK=(--mask-caller); shift; }
STOCK=$1 OURS=$2
OUT=$(mktemp -d)
trap 'rm -rf -- "$OUT"' EXIT
fail=0

echo "== mcu link: tests/emulator/link.py"
python3 tests/emulator/link.py "$STOCK" "$OURS"

for run in "$STOCK" "$OURS"; do
  echo "== $run: swaps"
  cat "$run/swaps.txt" 2>/dev/null || echo "none"
  r=$(command grep -a -o 'FAKETIME=+0.0x[0-9.]*' "$run/command.txt" | cut -dx -f2) ||
    { echo "$run: no K2_BOOT_SCALE ratio in command.txt" >&2; exit 2; }
  echo "== $run: tests/emulator/pacer_lag.py at r $r"
  python3 tests/emulator/pacer_lag.py "$run" "$r" || fail=1
done

python3 tests/emulator/leveling_diff.py --before "$STOCK" "$OUT/stock"
python3 tests/emulator/leveling_diff.py --before "$OURS" "$OUT/ours"
echo "== without the probe-derived values: tests/emulator/diff.py ${MASK[*]}"
python3 tests/emulator/diff.py "${MASK[@]}" "$OUT/stock" "$OUT/ours" || fail=1

echo "== the probe-derived values: tests/emulator/leveling_diff.py"
python3 tests/emulator/leveling_diff.py "$STOCK" "$OURS" || fail=1
exit $fail
