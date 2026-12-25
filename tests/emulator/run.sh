#!/bin/bash
# Boot stock klippy inside the stock 1.1.8.0 rootfs; see tests/emulator/README.md.
# usage: tests/emulator/run.sh <new_out_dir> <input.gcode> [swap_file ...]
# no inheritance of the caller's environment beyond the names below, each kept when set (options.md): run.sh starts
# again under env -i with them alone; /proc/$$/environ holds what a process started with, so that run goes on
keep=() other=
while IFS= read -r -d '' e; do
  [[ ${e%%=*} =~ ^(PATH|HOME|USER|XDG_RUNTIME_DIR|CONTAINERS_STORAGE_CONF|DBUS_SESSION_BUS_ADDRESS|TERM|LANG|LANGUAGE|LC_[A-Z]+|TZ|TMPDIR|PYTHONHASHSEED|K2_[A-Za-z0-9_]*)$ ]] &&
    keep+=("$e") || other=1
done < /proc/$$/environ || exit 2
[ -z "$other" ] || exec /usr/bin/env -i "${keep[@]}" "$BASH" "$0" "$@"
set -e
here=$(dirname "$(realpath "$0")")
rootfs=${K2_ROOTFS:-$HOME/k2-firmware/1.1.8.0/rootfs}
[ -z "$K2_BOOT_CFS" ] || [ -n "$K2_BOOT_RS485" ] || { echo "K2_BOOT_CFS needs K2_BOOT_RS485" >&2; exit 2; }
case $K2_BOOT_CFS in
  healthy) cfs_scenario=cfs_healthy ;;
  filament) echo "K2_BOOT_CFS=filament went with the cut stand-in: use K2_BOOT_CFS=filament_a with K2_BOOT_CUTTER=1" >&2; exit 2 ;;
  filament_a|filament_acd) cfs_scenario=cfs_$K2_BOOT_CFS ;;
  *) cfs_scenario=cfs_1 ;;
esac
[[ $cfs_scenario != cfs_filament_* ]] || [ "$K2_BOOT_TOOLHEAD" = empty ] || { echo "K2_BOOT_CFS=$K2_BOOT_CFS needs K2_BOOT_TOOLHEAD=empty" >&2; exit 2; }
[[ $cfs_scenario != cfs_filament_* ]] || [ -n "$K2_BOOT_USERDATA" ] || { echo "K2_BOOT_CFS=$K2_BOOT_CFS needs K2_BOOT_USERDATA" >&2; exit 2; }
# K2_BOOT_USERDATA (options.md): 1 makes the empty userdata dirs, a directory's config/ is copied in too
[[ -z $K2_BOOT_USERDATA || $K2_BOOT_USERDATA = 1 || -d $K2_BOOT_USERDATA/config ]] ||
  { echo "K2_BOOT_USERDATA is 1 or a directory with config/" >&2; exit 2; }
[ -z "$K2_BOOT_BELT" ] || [ -n "$K2_BOOT_RS485" ] || { echo "K2_BOOT_BELT needs K2_BOOT_RS485" >&2; exit 2; }
# the belt boards' scenarios: 1 both in band (belt_21, belt_22); off mdlx below the band (belt_21_low), mdly above it
# (belt_22_high)
case $K2_BOOT_BELT in
  ''|1) belt_scenarios=(belt_21 belt_22) ;;
  off) belt_scenarios=(belt_21_low belt_22_high) ;;
  *) echo "K2_BOOT_BELT is 1 or off" >&2; exit 2 ;;
esac
[ -z "$K2_BOOT_CYCCNT" ] || [ -n "$K2_BOOT_PROBE" ] || { echo "K2_BOOT_CYCCNT needs K2_BOOT_PROBE" >&2; exit 2; }
case $K2_BOOT_CYCCNT in ''|diagnostic|fast) ;; *) echo "K2_BOOT_CYCCNT is diagnostic or fast" >&2; exit 2 ;; esac
[ -z "$K2_BOOT_PACE" ] || [ -n "$K2_BOOT_PROBE" ] || [ -n "$K2_BOOT_SCALE" ] || { echo "K2_BOOT_PACE needs K2_BOOT_PROBE or K2_BOOT_SCALE" >&2; exit 2; }
[ -z "$K2_BOOT_SENSORLESS" ] || { [ -n "$K2_BOOT_PROBE" ] && [ -n "$K2_BOOT_RS485" ]; } || { echo "K2_BOOT_SENSORLESS needs K2_BOOT_PROBE and K2_BOOT_RS485" >&2; exit 2; }
[ -z "$K2_BOOT_CUTTER" ] || [ -n "$K2_BOOT_SENSORLESS" ] || { echo "K2_BOOT_CUTTER needs K2_BOOT_SENSORLESS" >&2; exit 2; }
[ -z "$K2_BOOT_ZMOTION" ] || [ -n "$K2_BOOT_SENSORLESS" ] ||
  { echo "K2_BOOT_ZMOTION needs K2_BOOT_SENSORLESS" >&2; exit 2; }
# K2_BOOT_BUS_RECORD=<run>: the motor boards and the CFS played from that run's bus logs (bus_player.py)
[ -z "$K2_BOOT_BUS_RECORD" ] ||
  { [ -n "$K2_BOOT_LIVE" ] && [ -z "$K2_BOOT_RS485" ] && [ -s "$K2_BOOT_BUS_RECORD/rs485.log" ] && [ -s "$K2_BOOT_BUS_RECORD/extruder.log" ]; } ||
  { echo "K2_BOOT_BUS_RECORD needs K2_BOOT_LIVE, without K2_BOOT_RS485, and is the folder of a run with K2_BOOT_RS485" >&2; exit 2; }
case $K2_BOOT_E_STALL in ''|1) ;; *) echo "K2_BOOT_E_STALL is 1" >&2; exit 2 ;; esac
[ -z "$K2_BOOT_E_STALL" ] || { [ -n "$K2_BOOT_LIVE" ] && [ -n "$K2_BOOT_RS485" ]; } || { echo "K2_BOOT_E_STALL needs K2_BOOT_LIVE and K2_BOOT_RS485" >&2; exit 2; }
# K2_BOOT_SILENT=mcu: mcu's machine loaded, its PTY there, never started, so klippy's connect to it runs out;
# K2_BOOT_PROCD=1: procd's service object stood in inside the container; K2_BOOT_TTYS4=1: a /dev/ttyS4 in the container
# that nobody answers (all three: options.md)
case $K2_BOOT_SILENT in ''|mcu) ;; *) echo "K2_BOOT_SILENT is mcu" >&2; exit 2 ;; esac
[ -z "$K2_BOOT_SILENT" ] || { [ -n "$K2_BOOT_LIVE" ] && [ -z "$K2_BOOT_PROBE" ]; } || { echo "K2_BOOT_SILENT needs K2_BOOT_LIVE, without K2_BOOT_PROBE" >&2; exit 2; }
case $K2_BOOT_PROCD in ''|1) ;; *) echo "K2_BOOT_PROCD is 1" >&2; exit 2 ;; esac
case $K2_BOOT_TTYS4 in ''|1) ;; *) echo "K2_BOOT_TTYS4 is 1" >&2; exit 2 ;; esac
# K2_BOOT_SYSTEM=<image>: the plain Linux of linux/ in place of stock's root filesystem, started by its own script
[ -z "$K2_BOOT_SYSTEM" ] || { [ -n "$K2_BOOT_LIVE" ] && [ $# = 2 ]; } || { echo "K2_BOOT_SYSTEM needs K2_BOOT_LIVE and takes no module files" >&2; exit 2; }
[[ $K2_BOOT_CFS != filament_a && $K2_BOOT_CFS != filament_acd ]] || [ -n "$K2_BOOT_CUTTER" ] || { echo "K2_BOOT_CFS=$K2_BOOT_CFS needs K2_BOOT_CUTTER" >&2; exit 2; }
[[ -z $K2_BOOT_PACE || $K2_BOOT_PACE =~ ^(0\.[0-9]*[1-9][0-9]*|1)$ ]] || { echo "K2_BOOT_PACE is a ratio in (0, 1]" >&2; exit 2; }
# the motor boards called into their bootloader: K2_BOOT_MOTOR_IMAGE and K2_BOOT_MOTE_IMAGE replace stock's motor and
# extruder board image; K2_BOOT_485C sends stock's bootloader broadcast, cold without klippy or warm after it; cold_ext,
# as cold, sends noz0's same request to the extruder board's link alone
for var in K2_BOOT_MOTOR_IMAGE K2_BOOT_MOTE_IMAGE; do
  [ -z "${!var}" ] || { [ -n "$K2_BOOT_RS485" ] && [[ ${!var} = /* ]] && [ -f "${!var}" ] && [ ! -L "${!var}" ]; } ||
    { echo "$var needs K2_BOOT_RS485 and is an absolute path to a regular file, not a symlink" >&2; exit 2; }
done
case $K2_BOOT_485C in ''|cold|warm|cold_ext) ;; *) echo "K2_BOOT_485C is cold, warm or cold_ext" >&2; exit 2 ;; esac
[ -z "$K2_BOOT_485C" ] || { [ -n "$K2_BOOT_LIVE" ] && [ -n "$K2_BOOT_RS485" ] && [ -z "$K2_BOOT_PROBE$K2_BOOT_SCALE$K2_BOOT_CFS$K2_BOOT_BELT$K2_BOOT_E_STALL" ]; } ||
  { echo "K2_BOOT_485C needs K2_BOOT_LIVE and K2_BOOT_RS485, without K2_BOOT_PROBE, K2_BOOT_SCALE, K2_BOOT_CFS, K2_BOOT_BELT or K2_BOOT_E_STALL" >&2; exit 2; }
# K2_BOOT_SRAM_FILL: each bus board's whole SRAM (ch32v30x.repl, 0x20000 at 0x20000000) from this file before the
# emulation starts, as a part's RAM at power-on is not zero
[ -z "$K2_BOOT_SRAM_FILL" ] || { [ -n "$K2_BOOT_485C" ] && [[ $K2_BOOT_SRAM_FILL = /* ]] &&
  [ -f "$K2_BOOT_SRAM_FILL" ] && [ ! -L "$K2_BOOT_SRAM_FILL" ] &&
  [ "$(stat -L -c %s "$K2_BOOT_SRAM_FILL")" = 131072 ]; } ||
  { echo "K2_BOOT_SRAM_FILL needs K2_BOOT_485C and is an absolute path to a regular 131072-byte file, not a symlink" >&2
    exit 2; }
# K2_BOOT_PAGE_FILL: a directory of stored flash pages, <board>.bin of 0x500 bytes each, loaded at 0x08022B00 (the
# device record page, then the parameter area: notes/boards/mot_023.md, "Flash: what the image writes") over
# the erased fill; a board without a file keeps the fill
page_file_ok() { [ -f "$1" ] && [ ! -L "$1" ] && [ "$(stat -L -c %s "$1")" = 1280 ]; }
pages=()
pages_ok() {
  local f
  # in its plain form, so absolute: '-L' misses a symlinked dir written with a trailing '/', '//' or '/.'
  { [ -n "$K2_BOOT_485C" ] && [ ! -L "$K2_BOOT_PAGE_FILL" ] &&
    [ "$K2_BOOT_PAGE_FILL" = "$(realpath -s -- "$K2_BOOT_PAGE_FILL" 2> /dev/null)" ]; } || return 1
  for f in "$K2_BOOT_PAGE_FILL"/*; do
    { [[ ${f##*/} =~ ^(mot8[1-4]|mote)\.bin$ ]] && page_file_ok "$f"; } || return 1
    pages+=("$f")
  done
}
[ -z "$K2_BOOT_PAGE_FILL" ] || pages_ok ||
  { echo "K2_BOOT_PAGE_FILL needs K2_BOOT_485C and is an absolute path to a directory, not a symlink, written as" \
      "realpath -s prints it, of regular 1280-byte files, not symlinks, named mot81.bin to mot84.bin or mote.bin" >&2
    exit 2; }
# K2_SLOT_KLIPPY_CPU (options.md, "Your PC"): the host CPU entry.sh pins klippy to
[[ -z $K2_SLOT_KLIPPY_CPU || ( $K2_SLOT_KLIPPY_CPU =~ ^(0|[1-9][0-9]*)$ && -d /sys/devices/system/cpu/cpu$K2_SLOT_KLIPPY_CPU ) ]] ||
  { echo "K2_SLOT_KLIPPY_CPU is one of this host's CPU numbers" >&2; exit 2; }
# K2_SLOT_CPUS: this host's CPUs, each range upward, no number with a leading zero (bash's arithmetic reads it as
# octal); the loop ends at the first CPU the host lacks
host_cpus() {
  local part c
  for part in ${K2_SLOT_CPUS//,/ }; do
    ((${part%-*} <= ${part#*-})) || return 1
    for ((c = ${part%-*}; c <= ${part#*-}; c++)); do [[ -d /sys/devices/system/cpu/cpu$c ]] || return 1; done
  done
}
[ -z "$K2_SLOT_CPUS" ] ||
  { [[ $K2_SLOT_CPUS =~ ^(0|[1-9][0-9]*)(-(0|[1-9][0-9]*))?(,(0|[1-9][0-9]*)(-(0|[1-9][0-9]*))?)*$ ]] && host_cpus; } ||
  { echo "K2_SLOT_CPUS is a CPU list of this host's CPUs such as 0,2-7, each range upward" >&2; exit 2; }
# K2_BOOT_SCALE=1: klippy's host clock runs at the pacer's ratio r (time.md), so K2_BOOT_IDLE and K2_BOOT_API count
# klippy seconds and become ceil(s / r) seconds here
if [ -n "$K2_BOOT_SCALE" ]; then
  [ "$K2_BOOT_SCALE" = 1 ] || { echo "K2_BOOT_SCALE is 1" >&2; exit 2; }
  [ -n "$K2_BOOT_PACE" ] || { echo "K2_BOOT_SCALE needs K2_BOOT_PACE" >&2; exit 2; }
  faketime=${K2_FAKETIME:-${K2_CACHE:-$HOME/.cache/k2-open}/boot/faketime_tw/libfaketime.so.1}
  [ -f "$faketime" ] || { echo "no $faketime: run tests/emulator/faketime_build.sh" >&2; exit 2; }
  for var in K2_BOOT_IDLE K2_BOOT_API; do
    [ -z "${!var}" ] || printf -v "$var" %s \
      "$(awk -v s="${!var}" -v r="$K2_BOOT_PACE" 'BEGIN { w = s / r; print w == int(w) ? w : int(w) + 1 }')"
  done
fi
# without K2_BOOT_PROBE the Z switches read triggered, so a Z home ends at key357: the input must be named as homing
# no Z, by its sha256 and its name (inputs_without_probe.txt)
if [ -z "$K2_BOOT_PROBE" ]; then
  sum=$(sha256sum < "$2") || { echo "run.sh: cannot read the input $2" >&2; exit 2; }
  grep -qxF "${sum%% *} $(basename "$2")" "$here/inputs_without_probe.txt" ||
    { echo "run.sh: $2 (sha256 ${sum%% *}) is not named in tests/emulator/inputs_without_probe.txt as homing no Z:" \
        "it needs K2_BOOT_PROBE" >&2; exit 2; }
fi
# K2_PODMAN_NAME=<prefix> and K2_PODMAN_MEMORY=<n>[kmg] as tests/harness/run.sh takes them: the klippy container named
# <prefix>_<pid of this shell> (podman is its child here, not exec'd) and capped; unset, as before
limits=()
if [ -n "$K2_PODMAN_NAME" ]; then
  [[ $K2_PODMAN_NAME =~ ^[a-z0-9][a-z0-9_.-]{0,40}$ ]] || { echo "K2_PODMAN_NAME is [a-z0-9][a-z0-9_.-]{0,40}" >&2; exit 2; }
  limits+=(--name "${K2_PODMAN_NAME}_$$")
fi
if [ -n "$K2_PODMAN_MEMORY" ]; then
  [[ $K2_PODMAN_MEMORY =~ ^[1-9][0-9]*[kmg]$ ]] || { echo "K2_PODMAN_MEMORY is <n>[kmg]" >&2; exit 2; }
  limits+=(--memory "$K2_PODMAN_MEMORY")
fi
# K2_PODMAN_SHARES=<n> (2: cpu.weight 1) and K2_PODMAN_SWAP=<n>[kmg], memory plus swap (K2_PODMAN_MEMORY's: no swap)
if [ -n "$K2_PODMAN_SHARES" ]; then
  [[ $K2_PODMAN_SHARES =~ ^[1-9][0-9]*$ ]] || { echo "K2_PODMAN_SHARES is a positive integer" >&2; exit 2; }
  limits+=(--cpu-shares "$K2_PODMAN_SHARES")
fi
if [ -n "$K2_PODMAN_SWAP" ]; then
  [[ $K2_PODMAN_SWAP =~ ^[1-9][0-9]*[kmg]$ ]] && [ -n "$K2_PODMAN_MEMORY" ] ||
    { echo "K2_PODMAN_SWAP is <n>[kmg] and needs K2_PODMAN_MEMORY" >&2; exit 2; }
  limits+=(--memory-swap "$K2_PODMAN_SWAP")
fi
# K2_PODMAN_OPTIONS='<option> <option>': further options for the klippy container, split at blanks
read -ra more <<< "${K2_PODMAN_OPTIONS:-}"
limits+=("${more[@]}")
mkdir "$1"
out=$(realpath "$1")
# the names run.sh hands its children: the allowlist's set ones and bash's own
compgen -e | LC_ALL=C sort > "$out/env.txt"
echo "host $(uname -n) offset $(date +%z)" > "$out/clock.txt"
[ -z "$K2_SLOT_KLIPPY_CPU" ] ||
  echo "slot ${K2_SLOT_HELD:-?} klippy CPU $K2_SLOT_KLIPPY_CPU cpus ${K2_SLOT_CPUS:-?}" > "$out/slot.txt"
[ -z "$K2_BOOT_SCALE" ] || echo "$(realpath "$faketime") $(sha256sum < "$faketime" | cut -d' ' -f1)" > "$out/faketime.txt"
fw=$rootfs/usr/share/klipper/fw/F008
# each version of the firmware has one image for each kind of board
motor_image=${K2_BOOT_MOTOR_IMAGE:-$(echo "$fw"/motor/mot0_023_C30-mot2_002_*.bin)}
mote_image=${K2_BOOT_MOTE_IMAGE:-$(echo "$fw"/mot0_022_C30-mot2_002_*.bin)}
# under a run (c) knob the boards load a read-only copy in the run dir, and images.txt names each board's copy by its
# sum at the load, so the bytes summed are the bytes run
if [ -n "$K2_BOOT_MOTOR_IMAGE$K2_BOOT_MOTE_IMAGE$K2_BOOT_485C" ]; then
  mkdir "$out/images"
  cp "$motor_image" "$out/images/motor.bin"
  cp "$mote_image" "$out/images/mote.bin"
  chmod 444 "$out/images/motor.bin" "$out/images/mote.bin"
  motor_image=$out/images/motor.bin mote_image=$out/images/mote.bin
  : > "$out/images.txt"
fi
sram_fill=
if [ -n "$K2_BOOT_SRAM_FILL" ]; then
  cp "$K2_BOOT_SRAM_FILL" "$out/images/sram.bin"
  chmod 444 "$out/images/sram.bin"
  sram_fill=$out/images/sram.bin
  echo "sram $sram_fill $(sha256sum < "$sram_fill" | cut -d' ' -f1)" > "$out/fill.txt"
fi
# K2_BOOT_PAGE_FILL: each page pages_ok checked as a read-only copy, page.txt '<board> <copy> <sha256>' per copy; the
# dir may change after pages_ok, so nothing else is copied and each copy meets the page rules again (cp -P keeps a
# link a link); left open: a page swapped for a FIFO blocks this cp, the operator's own dir changing mid-run
for f in "${pages[@]}"; do
  board=${f##*/} page=$out/images/page_${f##*/}
  cp -P "$f" "$page"
  page_file_ok "$page" ||
    { echo "K2_BOOT_PAGE_FILL: ${board%.bin} changed between its check and its copy" >&2; exit 2; }
  chmod 444 "$page"
  echo "${board%.bin} $page $(sha256sum < "$page" | cut -d' ' -f1)" >> "$out/page.txt"
done
loaded() { [ ! -e "$out/images.txt" ] || echo "$1 $2 $(sha256sum < "$2" | cut -d' ' -f1)" >> "$out/images.txt"; }
mounts=()
for f in "${@:3}"; do mounts+=(-v "$(realpath "$f")":/swap/"$(basename "$f")":ro); done
[ -z "$K2_BOOT_CONFIG" ] || mounts+=(-v "$(realpath "$K2_BOOT_CONFIG")":/seed-config:ro)
[[ ${K2_BOOT_USERDATA:-1} = 1 ]] || mounts+=(-v "$(realpath "$K2_BOOT_USERDATA/config")":/seed-userdata:ro)
# K2_BOOT_CFS=filament_acd: the slots' materials, which entry.sh copies into creality/userdata/box
[ "$cfs_scenario" != cfs_filament_acd ] || mounts+=(-v "$here/scenarios/cfs_filament_acd.tn_data.json":/seed-box/tn_data.json:ro)
[ -z "$K2_BOOT_PRINT" ] || mounts+=(-v "$(realpath "$K2_BOOT_PRINT")":/mnt/UDISK/printer_data/gcodes/"$(basename "$K2_BOOT_PRINT")":ro)
[ -z "$K2_BOOT_USERLAND" ] || mounts+=(-v "$(realpath "$K2_BOOT_USERLAND")":/userland:ro)
[ -z "$K2_BOOT_SCALE" ] || mounts+=(-e K2_BOOT_SCALE -e K2_BOOT_PACE -v "$faketime":/faketime/libfaketime.so.1:ro)
# K2_SLOT_CPUS: podman starts the container off its caller's CPUs and the user has no cpuset controller for
# --cpuset-cpus, so its first script starts under taskset on the slot's CPUs and klippy's, and pin_helpers.sh keeps
# stock klippy's helpers on the slot's CPUs less klippy's core
pin=()
if [ -n "$K2_SLOT_CPUS" ]; then
  mounts+=(-e K2_SLOT_CPUS)
  mask=$((1 << ${K2_SLOT_KLIPPY_CPU:-1}))
  for part in ${K2_SLOT_CPUS//,/ }; do
    for ((c = ${part%-*}; c <= ${part#*-}; c++)); do mask=$((mask | 1 << c)); done
  done
  pin=(/usr/bin/taskset "$(printf 0x%x "$mask")")
fi
pids=() holds=() names=() starts=()
# a process's start in clock ticks after boot, field 22 of /proc/<pid>/stat, read after the last ')' since the name
# field may hold spaces; empty when it is gone
starttime() { local s; { read -r s < "/proc/$1/stat"; } 2>/dev/null || return 0; set -- ${s##*) }; echo "${20}"; }
# whether pids[i] is still the Renode run.sh started: once bash has reaped it, its PID may name any process of this
# user's, so stop() signals and waits for a PID only while it carries the start time recorded at launch
same() { [ -n "${starts[$1]}" ] && [ "$(starttime "${pids[$1]}")" = "${starts[$1]}" ]; }
cidfile=$(mktemp -u "${TMPDIR:-/tmp}/k2boot.XXXXXX.cid")
# the boards K2_BOOT_485C's frame reaches, whose watchdog halt stop() waits for: the motor boards on the bus; under
# cold_ext the extruder board alone, on its own link
halt_boards() { if [ "$1" = cold_ext ]; then echo mote; else echo mot81 mot82 mot83 mot84; fi; }
stop() {
  # best effort to the end, even after a Renode process has died: under set -e a failed step (kill of a dead pid, a
  # write to a monitor FIFO nobody reads) would end the trap, and so would SIGPIPE; run.sh's exit status stays main's
  local -
  set +e
  trap '' PIPE
  # a TERM to this shell (timeout) leaves its foreground podman running: stop the container, so entry.sh ends the run
  # with its logs, before the MCUs go; after a finished run the container is gone already
  [ ! -s "$cidfile" ] || podman stop --time 60 --cidfile "$cidfile" > /dev/null 2>&1 || true
  rm -f "$cidfile"
  local i m sizes=() bus_log='' bus_console='' bus_timed=''
  # K2_BOOT_485C's bus process: the watchdog halt of each board the frame reaches (halt_boards), waited for at most 120
  # s from here, then every board's boot_key at 0x20001EC0, the word the bootloader is held to read, with the log's size
  # at the read: the part a checker judges.
  local halted_by=$((SECONDS + 120))
  for i in "${!names[@]}"; do
    [ "${names[$i]}" = bus ] || continue
    for m in $(halt_boards "$K2_BOOT_485C"); do
      until grep -a -q "$m/iwdg: core halted" "$out/bus.renode.log" 2>/dev/null || ! same "$i" ||
        [ $SECONDS -ge $halted_by ]; do sleep 0.5; done
    done
  done
  for i in "${!holds[@]}"; do
    same $i || continue
    sizes[$i]=$(stat -c %s "$out/${names[$i]}.renode.console")
    if [ "${names[$i]}" = bus ]; then
      # the virtual time first, then the log's size: what the boards logged by that time lies inside the size
      echo "emulation GetTimeSourceInfo" >&"${holds[$i]}"
      local timed_by=$((SECONDS + 10))
      until tail -c +$((sizes[i] + 1)) "$out/bus.renode.console" 2>/dev/null | grep -a -q 'Quantum: ' && bus_timed=1 ||
        ! same "$i" || [ $SECONDS -ge $timed_by ]; do sleep 0.2; done
      bus_log=$(stat -c %s "$out/bus.renode.log")
      # boot_key.txt reads from the time read on; the answers' wait below looks past it, for the reads' answers
      bus_console=${sizes[$i]} sizes[i]=$(stat -c %s "$out/bus.renode.console")
      printf 'mach set "%s"\nsysbus ReadWord 0x20001EC0\n' mot81 mot82 mot83 mot84 mote >&"${holds[$i]}"
      # each board's whole flash (ch32v30x.repl) at the read: what it programmed, which its log shows only as PG starts
      for m in mot81 mot82 mot83 mot84 mote; do
        printf 'mach set "%s"\nsysbus.flash DumpBinary @%s 0 0x78000\n' "$m" "$out/flash_$m.bin"
      done >&"${holds[$i]}"
      # K2_BOOT_SRAM_FILL: each board's whole SRAM at the read, for sram_fill.py's check against the fill
      [ -z "$sram_fill" ] || for m in mot81 mot82 mot83 mot84 mote; do
        printf 'mach set "%s"\nsysbus.sram DumpBinary @%s 0 0x20000\n' "$m" "$out/sram_$m.bin"
      done >&"${holds[$i]}"
    fi
    # K2_BOOT_BELT: each belt board's Delay_Ms tick factor p_ms, a u16 at gp-0x60c (gp 0x20000830, image 0x301a-0x301e)
    # that Delay_Init sets to 6000 at 48 MHz (0x3794) and Delay_Ms reads (0x37ac); 44 bytes past the receive buffer,
    # the boards' receive-overrun defect zeroes it until reset (notes/issues/belt_mdl.md)
    [[ ${names[$i]} != belt* ]] || echo "sysbus ReadWord 0x20000224" >&${holds[$i]}
    # each GD32 link's BaudRate, frequency / BRR in STM32_UART (gd32f303.repl): usart2 is klippy's link, usart3
    # nozzle_mcu's transparent link; without a process of its own nozzle_mcu is a machine in mcu's
    for m in mcu nozzle_mcu; do
      [ "${names[$i]}" = $m ] || { [ "${names[$i]}" = mcu ] && [[ " ${names[*]} " != *" nozzle_mcu "* ]]; } || continue
      printf 'mach set "%s"\nsysbus.usart2 BaudRate\n' $m >&${holds[$i]}
      [ $m = mcu ] || echo "sysbus.usart3 BaudRate" >&${holds[$i]}
    done
    echo "emulation GetTimeSourceInfo" >&${holds[$i]}
  done
  # a monitor answers in order, so its reads are in once GetTimeSourceInfo's last line is: wait for it, at most 10 s
  # (a loaded monitor can take over a second)
  local answered_by=$((SECONDS + 10))
  for i in "${!sizes[@]}"; do
    until tail -c +$((sizes[i] + 1)) "$out/${names[$i]}.renode.console" 2>/dev/null | grep -a -q 'Quantum: ' ||
      ! same $i || [ $SECONDS -ge $answered_by ]; do sleep 0.2; done
  done
  for i in "${!pids[@]}"; do same $i && kill "${pids[$i]}"; done
  # each Renode process still writes to the run dir while it disposes (the pacer's final line, the boards' counts):
  # return only after they have exited, so the run dir is complete when run.sh returns
  local deadline=$((SECONDS + 60))
  for i in "${!pids[@]}"; do while same $i && [ $SECONDS -lt $deadline ]; do sleep 0.2; done; done
  # a Renode still alive then is killed by its PID and named in the run dir: one that ignores the TERM dies minutes
  # later in ConsoleIOSource, long after this run has ended
  local how
  for i in "${!pids[@]}"; do
    same $i && kill -KILL "${pids[$i]}" 2>/dev/null || continue
    deadline=$((SECONDS + 10))
    while same $i && [ $SECONDS -lt $deadline ]; do sleep 0.2; done
    same $i && how='alive 10 s after KILL' || how=killed
    echo "Renode ${names[$i]} pid ${pids[$i]}: alive 60 s after TERM, $how" | tee -a "$out/renode_kill.txt" >&2
  done
  # the p_ms reads, in decimal, one line per belt board; empty when a console holds no value. The value is the first hex
  # line before the next monitor prompt: a Renode log line can come between
  local v
  [ -z "$K2_BOOT_BELT" ] || for i in "${!names[@]}"; do
    [[ ${names[$i]} == belt* ]] || continue
    v=$(sed 's/\x1b\[[0-9;]*m//g; s/\r//g' "$out/${names[$i]}.renode.console" | sed -n '/ReadWord 0x20000224/,/^(/p' |
      grep -a -o -m1 '^ *0x[0-9A-Fa-f]*' || true)
    echo "${names[$i]} ${v:+$((v))}"
  done > "$out/belt_p_ms.txt"
  # boot_key.txt: '<machine> <boot_key> <bus log bytes at the read> <virtual s at the read>', 'none' where a value is
  # missing, the time also when its answer came after the size read; each read's machine is the last mach set before it
  for i in "${!names[@]}"; do
    [ "${names[$i]}" = bus ] || continue
    tail -c +$((bus_console + 1)) "$out/bus.renode.console" | sed 's/\x1b\[[0-9;]*m//g; s/\r//g' |
      awk -v n="${bus_log:-none}" -v timed="$bus_timed" '
        /mach set "/ { split($0, q, "\""); machine = q[2] }
        /ReadWord 0x20001EC0/ { pending = machine; next }
        pending != "" && /^ *0x[0-9A-Fa-f]+/ { value[pending] = tolower($1); pending = "" }
        pending != "" && /^\(/ { pending = "" }
        /^Elapsed Virtual Time: / && vt == "" { split($4, t, ":"); vt = sprintf("%.6f", t[1] * 3600 + t[2] * 60 + t[3]) }
        END { split("mot81 mot82 mot83 mot84 mote", ms, " ")
              for (k = 1; k <= 5; k++)
                print ms[k], (ms[k] in value ? value[ms[k]] : "none"), n, (vt == "" || timed == "" ? "none" : vt) }' \
      > "$out/boot_key.txt"
  done
  # the BaudRate reads, in decimal, one line per machine and USART: each read's machine is the last mach set before it,
  # its value the first hex line before the next monitor prompt
  [ -z "$K2_BOOT_LIVE" ] || for i in "${!names[@]}"; do
    [[ ${names[$i]} == mcu || ${names[$i]} == nozzle_mcu ]] || continue
    sed 's/\x1b\[[0-9;]*m//g; s/\r//g' "$out/${names[$i]}.renode.console" |
      awk '/mach set "/ { split($0, q, "\""); machine = q[2] }
           /sysbus\.usart[23] BaudRate/ { match($0, /usart[23]/); usart = substr($0, RSTART, RLENGTH); pending = 1; next }
           pending && /^ *0x[0-9A-Fa-f]+/ { print machine, usart, $1; pending = 0 }
           pending && /^\(/ { pending = 0 }'
  done | while read -r m u v; do echo "$m $u $((v))"; done > "$out/links.txt"
  # a relay whose capture stopped or was not written out (entry.sh, relays.txt); pacer_lag.py judges paced runs by it
  [ ! -f "$out/relays.txt" ] || awk '$2 == "origin" { started[$1] } $2 == "exit" { status[$1] = $3 }
    END { for (n in started) if (!(n in status)) print "relay " n ": capture not finished"
          else if (status[n] != "0") print "relay " n ": capture exit " status[n] }' "$out/relays.txt" >&2
}
trap stop EXIT
# one Renode process on a held FIFO: its name (of its files), its commands, the PTY whose existence shows it up
process() {
  mkfifo "$out/$1.renode.in"
  "${K2_RENODE:-$HOME/opt/renode-1.17.0/renode}" --disable-gui --console -e "$2" \
    < "$out/$1.renode.in" > "$out/$1.renode.console" 2>&1 &
  pids+=($!) names+=("$1") starts+=("$(starttime $!)")
  exec {hold}>"$out/$1.renode.in"
  holds+=($hold)
  until [ -e "$out/$3.pty" ]; do kill -0 "${pids[-1]}"; sleep 1; done
}
# one Renode machine in its own process: name, platform script, image, scenario, extra commands after the script,
# variables before it
machine() {
  process "$1" "\$name=\"$1\"; \
\$image=@$3; \$pty=@$out/$1.pty; \$log=@$out/$1.renode.log; \
\$scenario=@$here/scenarios/$4.resc; $6 include @$here/renode/$2; $5 $([ "$1" = "$K2_BOOT_SILENT" ] || echo start)" "$1"
}
if [ -n "$K2_BOOT_LIVE" ]; then
  # K2_BOOT_SCALE=1: each Renode process outside the probe pair holds itself to K2_BOOT_PACE too, one pacer per
  # emulation (time.md)
  party_pace=
  [ -z "$K2_BOOT_SCALE" ] || party_pace="include @Pacer.cs; machine LoadPlatformDescriptionFromString \
\"pacer: Miscellaneous.Pacer @ gpioPortA { ratio: $K2_BOOT_PACE }\";"
  # nozzle_mcu's USART2 (0x40004800, BAUD 0x104 at noz0 image offset 0x728) drives transparent_send
  transparent='emulation CreateUartPtyTerminal "transparent" @'$out/nozzle_mcu.transparent.pty' true; connector Connect sysbus.usart3 transparent;'
  # K2_BOOT_THERMAL=1: each heater and its thermistor follow a fitted plant (models.md); the model's C# once per process
  cs= thermal_mcu= thermal_noz=
  if [ -n "$K2_BOOT_THERMAL" ]; then
    cs='include @HeaterThermal.cs;'
    thermal_mcu='machine LoadPlatformDescription @thermal_mcu.repl;'
    thermal_noz='machine LoadPlatformDescription @thermal_nozzle_mcu.repl;'
  fi
  # K2_BOOT_LIS2DW=1: nozzle_mcu's accelerometer on its software SPI (renode/LIS2DW.cs, lis2dw.repl), at rest
  # (scenarios/lis2dw_rest.resc, notes/lis2dw_mcu_firmware.md)
  lis2dw=
  [ -z "$K2_BOOT_LIS2DW" ] || lis2dw="include @LIS2DW.cs; machine LoadPlatformDescription @lis2dw.repl; include @$here/scenarios/lis2dw_rest.resc;"
  # K2_BOOT_TOOLHEAD=empty powers the toolhead on without filament (scenarios/toolhead_empty.resc); loaded, the default,
  # with it
  noz=nozzle_mcu_25c
  [ "$K2_BOOT_TOOLHEAD" != empty ] || noz=toolhead_empty
  # K2_BOOT_CFS=filament_a, filament_acd: the CFS's filament model and its bridge to nozzle_mcu's extruder steps and
  # PA11 (renode/filament_toolhead.resc, filament_path.md)
  filament_noz= filament_cfs=
  if [[ $cfs_scenario = cfs_filament_* ]]; then
    filament_noz="include @filament_toolhead.resc; python \"filament_path.toolhead(monitor.Machine, '$out/filament_bridge.port', '$out/filament_toolhead.log')\";"
    filament_cfs="python \"filament_path.bridge('$out/filament_bridge.port'); filament_path.log_to('$out/filament_path.log')\";"
  fi
  # K2_BOOT_E_STALL=1: motor e inside nozzle_mcu's emulation, not a process of its own, so its stall line PB3 can join
  # nozzle_mcu's PB12 (renode/motor_e_stall.resc); BlockPtyTerminal.cs once per process, sensorless.resc's in the pair
  e_stall= e_stall_vars=
  if [ -n "$K2_BOOT_E_STALL" ]; then
    e_stall='include @motor_e_stall.resc;'
    [ -n "$K2_BOOT_PROBE" ] && [ -n "$K2_BOOT_SENSORLESS" ] || e_stall="include @BlockPtyTerminal.cs; $e_stall"
    e_stall_vars="\$mote_image=@$mote_image; \$mote_pty=@$out/mote.pty; \
\$mote_scenario=@$here/scenarios/motor_e.resc;"
    loaded mote "$mote_image"
  fi
  # K2_BOOT_485C=cold: no klippy, so no GD32 MCU and no extruder link: the bus boards alone, as freshly powered
  if [[ $K2_BOOT_485C = cold* ]]; then
    :
  elif [ -n "$K2_BOOT_PROBE" ]; then
    # K2_BOOT_CYCCNT: the pair's DWT is PureReadDWT.cs; a platform description cannot redeclare dwt, so the run gets its
    # own copy of gd32f303.repl with only the dwt entry's type and mode changed
    cyccnt=
    if [ -n "$K2_BOOT_CYCCNT" ]; then
      fast=$([ "$K2_BOOT_CYCCNT" = fast ] && echo true || echo false)
      sed "s/^dwt: Miscellaneous\.DWT \(.*\)/dwt: Miscellaneous.PureReadDWT \1\n    fast: $fast/" \
        "$here/renode/gd32f303.repl" > "$out/gd32f303_cyccnt.repl"
      grep -q '^dwt: Miscellaneous\.PureReadDWT ' "$out/gd32f303_cyccnt.repl" || { echo "no dwt entry to swap" >&2; exit 2; }
      cyccnt="include @$here/renode/PureReadDWT.cs; \$platform=@$out/gd32f303_cyccnt.repl;"
    fi
    # K2_BOOT_PACE=<r>: the pair's virtual time held to at most r of host time (renode/Pacer.cs, time.md), on mcu
    pace=
    [ -z "$K2_BOOT_PACE" ] || pace="mach set \"mcu\"; include @Pacer.cs; machine LoadPlatformDescriptionFromString \
\"pacer: Miscellaneous.Pacer @ gpioPortB { ratio: $K2_BOOT_PACE }\"; mach set \"nozzle_mcu\";"
    # K2_BOOT_SENSORLESS=1: the x and y motor boards inside this emulation, under its pacer, their pins joined to
    # mcu's (renode/sensorless.resc); its variables go before mcu_pair.resc, while no machine is selected
    sensorless= sensorless_vars=
    if [ -n "$K2_BOOT_SENSORLESS" ]; then
      sensorless='include @sensorless.resc;'
      sensorless_vars="\$motor_image=@$motor_image; \
\$motor_x_pty=@$out/mot81.pty; \$motor_y_pty=@$out/mot82.pty; \$motor_x_scenario=@$here/scenarios/motor_81.resc; \
\$motor_y_scenario=@$here/scenarios/motor_82.resc; \$walls=@$here/scenarios/sensorless_walls.resc;"
      loaded mot81 "$motor_image"
      loaded mot82 "$motor_image"
    fi
    # K2_BOOT_ZMOTION=1: the z and z1 boards there too, with the Z plant on mcu (renode/zmotion.resc)
    if [ -n "$K2_BOOT_ZMOTION" ]; then
      sensorless="$sensorless include @zmotion.resc;"
      sensorless_vars="$sensorless_vars\$motor_z_pty=@$out/mot83.pty; \$motor_z1_pty=@$out/mot84.pty; \
\$motor_z_scenario=@$here/scenarios/motor_83.resc; \$motor_z1_scenario=@$here/scenarios/motor_84.resc;"
      loaded mot83 "$motor_image"
      loaded mot84 "$motor_image"
    fi
    # K2_BOOT_CUTTER=1: the toolhead's cutter lever on nozzle_mcu's PB9, following the plant (renode/cutter_lever.resc,
    # models.md)
    if [ -n "$K2_BOOT_CUTTER" ]; then
      sensorless="$sensorless include @cutter_lever.resc;"
      # each blade crossing cuts the CFS's filament (filament_path.md)
      [[ $cfs_scenario != cfs_filament_* ]] || sensorless="$sensorless python \"filament_path.lever(monitor.Machine)\";"
      sensorless_vars="$sensorless_vars\$cutter=@$here/scenarios/cutter_lever.resc;"
    fi
    # both GD32s in one emulation, so a GPIO can join them; nozzle_mcu is created last, so the transparent UART is its
    machine mcu mcu_pair.resc "$fw/mcu0_140_G32-mcu0_022_000.bin" mcu_25c \
      "$cs${cs:+mach set \"mcu\"; $thermal_mcu mach set \"nozzle_mcu\"; $thermal_noz}$([ -n "$K2_BOOT_RS485$K2_BOOT_BUS_RECORD" ] && echo "$transparent")$lis2dw$filament_noz$pace$sensorless$e_stall" \
      "$cyccnt$sensorless_vars\$noz_image=@$rootfs/usr/share/klipper/fw/F008/noz0_130_G30-noz0_021_000.bin; \$noz_pty=@$out/nozzle_mcu.pty; \
\$noz_scenario=@$here/scenarios/$noz.resc; \$probe=@$here/scenarios/probe_bed.resc;$e_stall_vars"
    until [ -e "$out/nozzle_mcu.pty" ]; do kill -0 "${pids[-1]}"; sleep 1; done
  else
    machine mcu mcu.resc "$fw/mcu0_140_G32-mcu0_022_000.bin" mcu_25c "$cs$thermal_mcu$party_pace"
    machine nozzle_mcu mcu.resc "$fw/noz0_130_G30-noz0_021_000.bin" $noz "$cs$thermal_noz$([ -n "$K2_BOOT_RS485$K2_BOOT_BUS_RECORD" ] && echo "$transparent")$lis2dw$filament_noz$party_pace$e_stall" \
      "$e_stall_vars"
  fi
  [[ $K2_BOOT_485C = cold* ]] || for mcu in mcu:ttyS2 nozzle_mcu:ttyS3; do
    mounts+=(--device "$(readlink -f "$out/${mcu%:*}.pty")":/dev/${mcu#*:}.renode)
  done
  mounts+=(-e K2_BOOT_LIVE -v "${K2_I2C_SHIM:-${K2_CACHE:-$HOME/.cache/k2-open}/boot/i2c_shim/libi2c_shim.so}":/shim/libi2c_shim.so:ro)
  if [ -n "$K2_BOOT_RS485" ]; then
    ports=
    boards="81 82 83 84"
    if [ -n "$K2_BOOT_SENSORLESS" ]; then
      # the x and y boards answer from the pair's process, under the same device names, and z and z1 under ZMOTION
      boards="83 84" in_pair="81 82"
      [ -z "$K2_BOOT_ZMOTION" ] || boards='' in_pair="81 82 83 84"
      for addr in $in_pair; do
        until [ -e "$out/mot$addr.pty" ]; do kill -0 "${pids[@]}"; sleep 1; done
        mounts+=(--device "$(readlink -f "$out/mot$addr.pty")":/dev/mot$addr)
        ports="$ports /dev/mot$addr"
      done
    fi
    if [ -n "$K2_BOOT_485C" ]; then
      # K2_BOOT_485C: the five boards as machines of one emulation, one Renode process's memory for all
      bus="path add @$here/renode; logFile @$out/bus.renode.log; include @BlockPtyTerminal.cs;"
      for addr in $boards e; do
        img=$motor_image
        [ "$addr" != e ] || img=$mote_image
        bus="$bus mach clear; \$board=\"mot$addr\"; \$image=@$img; \$pty=@$out/mot$addr.pty; \
\$term=\"mot${addr}_term\"; \$scenario=@$here/scenarios/motor_$addr.resc; include @bus_board.resc;"
        loaded "mot$addr" "$img"
      done
      # K2_BOOT_SRAM_FILL: every board's SRAM from the copy once all are built, before the first instruction
      fill=
      [ -z "$sram_fill" ] || for addr in $boards e; do
        fill="$fill mach set \"mot$addr\"; sysbus LoadBinary @$sram_fill 0x20000000;"
      done
      # K2_BOOT_PAGE_FILL: each board with a page copy loads it over its erased flash, after its image, before start
      for addr in $boards e; do
        [ ! -e "$out/images/page_mot$addr.bin" ] ||
          fill="$fill mach set \"mot$addr\"; sysbus LoadBinary @$out/images/page_mot$addr.bin 0x08022B00;"
      done
      process bus "$bus$fill start" mote
    else
      for addr in $boards; do
        machine mot$addr motor.resc "$motor_image" motor_$addr "$party_pace"
        loaded "mot$addr" "$motor_image"
      done
    fi
    for addr in $boards; do
      mounts+=(--device "$(readlink -f "$out/mot$addr.pty")":/dev/mot$addr)
      ports="$ports /dev/mot$addr"
    done
    # real boards are up long before klippy reaches ready: wait until each image polls its RS485 receiver
    # the extruder motor (F008 root image) sits behind nozzle_mcu's transparent UART, not on the bus; under
    # K2_BOOT_E_STALL it answers from nozzle_mcu's process, at the same PTY
    if [ -n "$K2_BOOT_E_STALL" ]; then
      until [ -e "$out/mote.pty" ]; do kill -0 "${pids[@]}"; sleep 1; done
    elif [ -z "$K2_BOOT_485C" ]; then
      machine mote motor.resc "$mote_image" motor_e "$party_pace"
      loaded mote "$mote_image"
    fi
    mounts+=(--device "$(readlink -f "$out/mote.pty")":/dev/mote)
    [[ $K2_BOOT_485C = cold* ]] ||
      mounts+=(--device "$(readlink -f "$out/nozzle_mcu.transparent.pty")":/dev/nozzle_transparent)
    if [ -n "$K2_BOOT_CFS" ]; then
      # one CFS (the measured unit has one box), started alongside the boards. K2_BOOT_CFS=healthy adds its self-check
      # peripherals (scenarios/cfs_healthy.resc, models.md); filament adds the filament model on them
      machine cfs1 cfs.resc "$(echo "$fw"/../cfs/cfs0_050_G32-cfs0_000_*.bin)" \
        "$cfs_scenario" \
        "$filament_cfs$party_pace"
      mounts+=(--device "$(readlink -f "$out/cfs1.pty")":/dev/cfs1)
      ports="$ports /dev/cfs1"
    fi
    if [ -n "$K2_BOOT_BELT" ]; then
      # the two belt tension boards: one image, its address strapped 0x21 (mdlx) or 0x22 (mdly) by the scenario
      for addr in 21 22; do
        machine belt$addr belt.resc "$fw/belt/bet0_023_C03-bet0_000_001.bin" "${belt_scenarios[addr - 21]}" "$party_pace"
        mounts+=(--device "$(readlink -f "$out/belt$addr.pty")":/dev/belt$addr)
        ports="$ports /dev/belt$addr"
      done
      # each board's scenario, one '<board> <scenario>' line per board
      printf 'belt21 %s\nbelt22 %s\n' "${belt_scenarios[@]}" > "$out/belt_scenarios.txt"
    fi
    for m in ${K2_BOOT_SENSORLESS:+x y} ${K2_BOOT_ZMOTION:+z z1}; do
      until grep -q "motor_$m/usart3: receiver polled" "$out/mcu.renode.log" 2>/dev/null; do kill -0 "${pids[@]}"; sleep 1; done
    done
    [ -z "$K2_BOOT_E_STALL" ] || until grep -q 'motor_e/usart3: receiver polled' \
      "$out/$([ -n "$K2_BOOT_PROBE" ] && echo mcu || echo nozzle_mcu).renode.log" 2>/dev/null; do kill -0 "${pids[@]}"; sleep 1; done
    for addr in $boards $([ -n "$K2_BOOT_E_STALL" ] || echo e); do
      log=$out/mot$addr.renode.log polled='usart3: receiver polled'
      [ -z "$K2_BOOT_485C" ] || log=$out/bus.renode.log polled="mot$addr/usart3: receiver polled"
      until grep -q "$polled" "$log" 2>/dev/null; do kill -0 "${pids[@]}"; sleep 1; done
    done
    [ -z "$K2_BOOT_CFS" ] || until grep -q 'receiver armed' "$out/cfs1.renode.log" 2>/dev/null; do kill -0 "${pids[@]}"; sleep 1; done
    for addr in ${K2_BOOT_BELT:+21 22}; do
      until grep -q 'usart1: receiver armed' "$out/belt$addr.renode.log" 2>/dev/null; do kill -0 "${pids[@]}"; sleep 1; done
    done
    # nozzle_mcu's UART sits behind Renode's own PTY terminal, so it takes the link's bytes as they are
    mounts+=(-e K2_BOOT_RS485_PORTS="$ports")
    [[ $K2_BOOT_485C = cold* ]] || mounts+=(-e K2_BOOT_EXTRUDER_LINK="raw:/dev/nozzle_transparent /dev/mote")
  fi
fi
if [ -n "$K2_BOOT_BUS_RECORD" ]; then
  record=$(realpath "$K2_BOOT_BUS_RECORD")
  until [ -e "$out/nozzle_mcu.transparent.pty" ]; do kill -0 "${pids[@]}"; sleep 1; done
  mounts+=(-v "$record/rs485.log":/bus_record/rs485.log:ro -v "$record/extruder.log":/bus_record/extruder.log:ro
    --device "$(readlink -f "$out/nozzle_mcu.transparent.pty")":/dev/nozzle_transparent
    -e K2_BOOT_RS485_PORTS=raw:/dev/played_rs485 -e K2_BOOT_EXTRUDER_LINK="raw:/dev/nozzle_transparent raw:/dev/played_extruder")
fi
system=(-v "${K2_BOOT_DICT:-${K2_CACHE:-$HOME/.cache/k2-open}/boot/dict}":/dict:ro --rootfs "$rootfs:O" "${pin[@]}" /bin/sh /harness/entry.sh)
[ -z "$K2_BOOT_SYSTEM" ] ||
  system=(--platform linux/arm/v7 -v "$(realpath "$here/../../linux")":/system:ro "$K2_BOOT_SYSTEM" "${pin[@]}" bash /system/emulated_boot.sh)
podman run --rm "${limits[@]}" --cidfile "$cidfile" --network none --hostname K2Plus-0001 -e PYTHONHASHSEED="${PYTHONHASHSEED:-0}" -e K2_BOOT_STRACE -e K2_BOOT_IDLE -e K2_BOOT_USERDATA -e K2_BOOT_API -e K2_BOOT_ASK -e K2_SLOT_KLIPPY_CPU -e K2_BOOT_PROCD -e K2_BOOT_485C -e K2_BOOT_TTYS4 \
  -v "$here":/harness:ro \
  -v "$(realpath "$2")":/input.gcode:ro -v "$out":/out "${mounts[@]}" \
  "${system[@]}"
