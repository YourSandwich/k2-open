#!/bin/bash
# A whole print: one tests/emulator API-mode boot printing <print file> through gcode/print_benchy.gcode on the seeded
# config (seed_mesh.sh); the other K2_BOOT_* flags come from the caller, as for gate.sh, K2_BOOT_PACE among them. A run
# that dies ends itself: ;@wait_print ends once the print leaves printing. Every 600 s pacer_lag.py --partial judges the
# seconds so far, and the cut path is watched live (cut_watch below). When a second is invalid, the cut path fails, or
# an operator creates <out>.stop, this creates <out>/userland/stop, which ends the script and with it the run the normal
# way (klippy exits, its log is copied). Only if run.sh still runs 600 s after that does it get a TERM, which ends the
# run by run.sh's own stop path: its Renode processes, and the klippy container as far as run.sh stops it (a TERM to the
# shell alone leaves its foreground podman run). Then it waits for this run's Renode processes, so the logs are
# complete. Any file after the print file goes to run.sh as a swap file, as run.sh takes it.
# usage: tests/emulator_runs/print_run.sh <new out dir> <seed dir> <print file> [swap ...]
set -euo pipefail
here=$(dirname "$(realpath "$0")")
out=$(realpath -m "$1") r=${K2_BOOT_PACE:?print_run.sh needs K2_BOOT_PACE}
[ ! -e "$out" ] || { echo "$out exists" >&2; exit 2; }
echo "$(date +%T) start, load $(cut -d' ' -f1-3 /proc/loadavg)"
K2_BOOT_CONFIG=$2 K2_BOOT_PRINT=$3 K2_BOOT_USERLAND=$here/gcode K2_BOOT_API=1 \
  "$here/../emulator/run.sh" "$out" "$here/gcode/print_benchy.gcode" "${@:4}" > "$out.log" 2>&1 &
run=$!
# The cut, from the lever's first press: its blade crossing (mcu.renode.log) and "cut 1, from the cutter's lever"
# (filament_path.log) within 10 virtual s. The live logs, since klippy.log comes only when klippy ends. Reads what
# mcu.renode.log gained since the last poll and sets cut_reason.
cut_wait=$(awk -v r="$r" 'BEGIN { print int(10 / r) + 5 }') read_to=0 pressed= crossed= cut_ok= cut_reason=
cut_watch() {
  local size new
  size=$(stat -c %s "$out/mcu.renode.log" 2>/dev/null) || return 0
  new=$(tail -c +$((read_to + 1)) "$out/mcu.renode.log" \
    | command grep -a -o -E 'cutter: (switch pressed|blade crosses)' | sort -u) || true
  read_to=$((size > 4096 ? size - 4096 : 0))  # a line split at the last read is read again whole
  [[ -n $pressed || $new != *'switch pressed'* ]] || pressed=$SECONDS
  [[ $new != *'blade crosses'* ]] || crossed=1
  if [ -n "$crossed" ] && command grep -a -q -E "^[0-9.]+ cut 1, from the cutter's lever" "$out/filament_path.log" 2>/dev/null
  then
    cut_ok=1
  elif [ -n "$pressed" ] && (( SECONDS - pressed > cut_wait )); then
    cut_reason="cut path: the lever pressed, but no $([ -n "$crossed" ] && echo model cut 1 || echo blade crossing)"
    cut_reason+=" within $cut_wait s"
  fi
}
checked=$SECONDS stopped=
while kill -0 $run 2>/dev/null; do
  sleep 5
  if [ -z "$stopped" ]; then
    reason=
    [ ! -e "$out.stop" ] || reason="operator, $out.stop"
    if [ -z "$reason" ] && (( SECONDS - checked >= 600 )); then
      checked=$SECONDS
      python3 "$here/../emulator/pacer_lag.py" --partial "$out" "$r" > "$out.pacer" 2>&1 \
        || reason="pacer_lag --partial: invalid"
    fi
    if [ -z "$reason" ] && [ -z "$cut_ok" ]; then
      cut_watch
      reason=$cut_reason
    fi
    if [ -n "$reason" ]; then
      echo "$(date +%T) stop file: $reason"
      mkdir -p "$out/userland" && touch "$out/userland/stop"
      stopped=$SECONDS
    fi
  elif (( SECONDS - stopped >= 600 )); then
    echo "$(date +%T) run.sh still running 600 s after the stop file: TERM to run.sh $run, its own stop path;" \
      "the klippy container ends as far as run.sh stops it"
    kill -TERM $run
    break
  fi
done
status=0
wait $run || status=$?
until ! ps -eo args | command grep -a -q -E "^${K2_RENODE:-$HOME/opt/renode-1.17.0/renode} .*$out/"; do sleep 1; done
echo "$(date +%T) end: run.sh exit $status, klippy exit $(cat "$out/exit_code" 2>&1)"
exit $status
