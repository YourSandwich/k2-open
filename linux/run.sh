#!/bin/bash
# Boots the built system against the emulated boards of tests/emulator/run.sh until klippy is ready with its motors and its
# CFS box; one verdict line. Every option of tests/emulator/options.md works here too; an empty one takes a part away.
# usage: linux/run.sh [--web] WORK      WORK: a folder of linux/build.sh, built first when it does not exist
# --web: Fluidd's page on http://127.0.0.1:4408 (K2_WEB_PORT), until Ctrl-C.
set -euo pipefail
fail() { echo "linux/run.sh: $*" >&2; exit 2; }
web=
if [ "${1:-}" = --web ]; then web=${K2_WEB_PORT:-4408}; shift; fi
[ $# = 1 ] || fail "usage: linux/run.sh [--web] WORK"
repo=$(realpath -- "$(dirname -- "$0")/..")
renode=${K2_RENODE:-$HOME/opt/renode-1.17.0/renode}
[ -x "$renode" ] || fail "no Renode at $renode"
work=$(realpath -m -- "$1")
[ -d "$work" ] || "$repo/linux/build.sh" "$work"
[ -f "$work/image" ] && [ -d "$work/emulation" ] || fail "$work holds no finished build of the whole system"
out=$(mktemp -u "$work/run.XXXXXX")

[ -z "${K2_BOOT_BUS_RECORD:-}" ] || : "${K2_BOOT_RS485=}" "${K2_BOOT_CFS=}"
export K2_BOOT_LIVE=1 K2_BOOT_RS485="${K2_BOOT_RS485-1}" K2_BOOT_CFS="${K2_BOOT_CFS-healthy}"
export K2_BOOT_SYSTEM K2_ROOTFS=$work/boards K2_I2C_SHIM=$work/emulation/libi2c_shim.so K2_FAKETIME=$work/emulation/libfaketime.so.1
K2_BOOT_SYSTEM=$(< "$work/image")
[ -z "$web" ] || export K2_BOOT_API="${K2_BOOT_API-86400}"
# the screen of an image with Creality's programs: its picture is a file, its touch panel a pipe
[ ! -e "$work/emulation/panel.so" ] ||
  export K2_PODMAN_OPTIONS="${K2_PODMAN_OPTIONS:-} -v $work/emulation/panel.so:/screen/panel.so:ro -v $repo/tests/display_server/pages.py:/screen/pages.py:ro"
relay=
"$repo/tests/emulator/run.sh" "$out" "$repo/tests/emulator/gcode/empty.gcode" &
printer=$!
# tests/emulator/run.sh ends the container and the boards in order on a TERM
stop() { kill ${relay:+"$relay"} "$printer" 2> /dev/null || true; wait; }
trap stop EXIT
trap 'exit 130' INT TERM
if [ -n "$web" ]; then
  until [ -S "$out/web.sock" ]; do
    kill -0 $printer 2> /dev/null || fail "the emulation did not start, see $out"
    sleep 1
  done
  # from its own folder: a socket's path may have 107 characters
  (cd -- "$out" && exec python3 "$repo/linux/port_relay.py" "$web" web.sock) &
  relay=$!
  echo "Fluidd: http://127.0.0.1:$web, Ctrl-C ends it"
fi
until [ -e "$out/state" ] || ! kill -0 $printer 2> /dev/null; do sleep 1; done
state='the emulation did not start'
[ ! -e "$out/state" ] || state=$(< "$out/state")
[ ! -s "$out/screen.raw" ] || python3 -I "$repo/tests/display_server/pages_compare.py" --png "$out/screen.raw" "$out/screen.png"
echo "Debian 12 armhf: $state | $(< "$work/sources") | log: $out/klippy.log"
status=0
wait $printer || status=1
exit $status
