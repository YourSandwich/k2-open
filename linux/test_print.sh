#!/bin/bash
# The first file (first.gcode) on the whole emulated printer in slow motion: it heats, homes against the frame and moves,
# and at the end the modelled head must be where klippy believes it is. About 40 minutes on a PC with little else to do.
# usage: linux/test_print.sh [--by-hand] WORK      WORK: a finished folder of linux/build.sh
# --by-hand: does not start the file but waits until you do, in Fluidd on http://127.0.0.1:4408 (K2_WEB_PORT);
# the page stays for a minute after the end
# K2_BOOT_PACE: the fraction of real time, 0.08 by default (tests/emulator/time.md)
set -euo pipefail
here=$(dirname -- "$(realpath -- "$0")")
by_hand=()
if [ "${1:-}" = --by-hand ]; then by_hand=(--by-hand); shift; fi
[ $# = 1 ] && [ -f "$1/image" ] || { echo "usage: linux/test_print.sh [--by-hand] WORK" >&2; exit 2; }
export K2_WEB_PORT=${K2_WEB_PORT:-4408} K2_BOOT_PACE=${K2_BOOT_PACE:-0.08}
export K2_BOOT_SCALE=1 K2_BOOT_PROBE=1 K2_BOOT_SENSORLESS=1 K2_BOOT_E_STALL=1 K2_BOOT_CYCCNT=fast K2_BOOT_THERMAL=1
said=$(mktemp "$1/print.XXXXXX")
"$here/run.sh" --web "$1" > "$said" &
printer=$!
trap 'kill $printer 2> /dev/null || true; wait' EXIT
until grep -q '^Debian' "$said"; do
  kill -0 $printer 2> /dev/null || { cat "$said"; exit 1; }
  sleep 2
done
cat "$said"
run=$(sed -n 's|.*log: \(.*\)/klippy.log$|\1|p' "$said")
status=0
python3 "$here/print_check.py" watch "$K2_WEB_PORT" "$run" "${by_hand[@]}" || status=1
# somebody who watches the page sees the finished print too
[ ${#by_hand[@]} = 0 ] || sleep 60
# the model writes its last position when the emulation ends
kill $printer
wait $printer || true
python3 "$here/print_check.py" end "$run" || status=1
exit $status
