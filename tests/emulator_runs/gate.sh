#!/bin/bash
# Userland gate: a stock run and a run with the swap files, each a tests/emulator API-mode boot, compared by
# tests/emulator/diff.py and diff.py. Without --script: start.sh's services for 120 s. With it: klippy alone, the script
# run through its API socket by gcode/start.sh, then 1 s before the SIGTERM. Without swap files: two stock runs. Each
# boot may start Renode, so the gate runs only with K2_SLOT_HELD set: no other Renode run is on this machine.
# usage: tests/emulator_runs/gate.sh [--script <file.gcode>] <new_out_dir> [swap_file ...]   (exit 1 when either differs)
set -euo pipefail
here=$(dirname "$(realpath "$0")")
boot=$here/../emulator
[ -n "${K2_SLOT_HELD:-}" ] || { echo "$0: set K2_SLOT_HELD=1 when no other Renode run is on this machine" >&2; exit 2; }
export K2_BOOT_API=120 K2_BOOT_USERLAND=$here
input=$boot/gcode/empty.gcode
if [ "$1" = --script ]; then
    export K2_BOOT_API=1 K2_BOOT_USERLAND=$here/gcode
    input=$2
    shift 2
else
    [ -z "${K2_BOOT_ASK:-}" ] || K2_BOOT_API=5  # ask.py ends the run
    # klippy writes its CFS files when their folder is there; master-server makes it, sooner or later than klippy looks
    export K2_BOOT_USERDATA=${K2_BOOT_USERDATA:-1}
fi
mkdir "$1"
"$boot/run.sh" "$1/stock" "$input" > "$1/stock.log" 2>&1
"$boot/run.sh" "$1/ours" "$input" "${@:2}" > "$1/ours.log" 2>&1
set +e
python3 "$boot/diff.py" "$1/stock" "$1/ours" > "$1/boot.diff"
boot_status=$?
python3 "$here/diff.py" "$1/stock" "$1/ours" > "$1/userland.diff"
userland_status=$?
echo "boot.diff exit $boot_status, userland.diff exit $userland_status (0: same), in $1"
exit $((boot_status || userland_status))
