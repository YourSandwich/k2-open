#!/bin/bash
# G6 for mymovie: tests/klipper/mymovie_motion.gcode booted with stock's mymovie and with ours, on a unit
# past its first boot (K2_BOOT_USERDATA=1): with the image's own config, and with a used printer's
# (saved bed mesh) when K2_UNIT_CONFIG names a copy of its printer_data/config. Each pair must be
# identical under tests/emulator/diff.py.
#   [K2_UNIT_CONFIG=<dir>] tests/klipper/mymovie_boot.sh [our mymovie.cpython-39.so]   (default: klipper/toolchain/cython_build.sh's)
set -euo pipefail
cd "$(dirname "$0")/../.."
CACHE=${K2_CACHE:-$HOME/.cache/k2-open}
OURS=${1:-$CACHE/cython/mymovie.cpython-39.so}
mkdir -p "$CACHE/work/mymovie_boot"
OUT=$(mktemp -d "$CACHE/work/mymovie_boot/run.XXXXXX")
G=tests/klipper/mymovie_motion.gcode
VARIANTS=(fresh)
export K2_BOOT_USERDATA=1
tests/emulator/run.sh "$OUT/fresh_stock" $G
tests/emulator/run.sh "$OUT/fresh_ours" $G "$OURS"
if [ -n "${K2_UNIT_CONFIG:-}" ]; then
  VARIANTS+=(unit)
  K2_BOOT_CONFIG=$K2_UNIT_CONFIG tests/emulator/run.sh "$OUT/unit_stock" $G
  K2_BOOT_CONFIG=$K2_UNIT_CONFIG tests/emulator/run.sh "$OUT/unit_ours" $G "$OURS"
fi
for v in "${VARIANTS[@]}"; do
  echo "== $v: exit $(cat "$OUT/${v}_stock/exit_code") / $(cat "$OUT/${v}_ours/exit_code"),"\
    "$(command grep -c queue_step "$OUT/${v}_stock/mcu.txt") queue_step lines"
  [ "$(cat "$OUT/${v}_stock/exit_code")" = 0 ]
  python3 tests/emulator/diff.py "$OUT/${v}_stock" "$OUT/${v}_ours"
done
echo "PASS: identical (${VARIANTS[*]}; $OUT)"
