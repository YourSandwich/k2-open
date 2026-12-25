#!/bin/bash
# One whole emulated printer: the boards of tests/emulator, klippy, and everything that stock's start scripts start, all from
# the root file system ROOTFS. It opens the screen's pages, asks the page's, Fluidd's and Moonraker's ports, starts two prints, sees
# them heat and stops them. No network, no sync(); whatever writes a board or the system is a stand-in. Takes about eight minutes and 8 GB.
# BOARDS=<run>: the motor boards and the CFS played from an earlier run (K2_BOOT_BUS_RECORD), for a busy PC: 4 GB in place of 8.
# BOARDS=none: a klippy without boards, as in tests/emulator_runs/gate.sh. Nothing heats, so the prints are left out.
# usage: tests/emulator_runs/whole_printer.sh ROOTFS OUT [STOCK_OUT]    exit 0 all PASS, 1 something FAILs, 2 no run
# ROOTFS: a whole tree, read only. STOCK_OUT: the OUT of a run with stock's tree; then programs, ports and pages are held against it.
# The pictures in OUT hold stock's own graphics: OUT stays out of the repository.
set -euo pipefail
[ $# = 2 ] || [ $# = 3 ] || { echo "usage: $0 ROOTFS OUT [STOCK_OUT]" >&2; exit 2; }
rootfs=$(realpath -- "$1") OUT=$(realpath -m -- "$2") stock=${3:+$(realpath -- "$3")}
[ -x "$rootfs/usr/bin/master-server" ] || { echo "$1 is no root file system of the printer" >&2; exit 2; }
[ ! -e "$OUT" ] || { echo "$2 exists" >&2; exit 2; }
cd "$(dirname -- "$0")/../.."
here=tests/emulator_runs/whole_printer
. klipper/toolchain/chelper/cross/image.sh

mkdir -p "$OUT/userland"
cp "$here"/{start.sh,instances.sh,scene.py,job.gcode} "$OUT/userland/"
podman run --rm --arch "$COMPILER_ARCH" --network none --memory 1g -v "$PWD/tests/display_server":/panel:ro -v "$PWD/$here":/src:ro \
  -v "$OUT/userland":/out "$COMPILER" sh -c 'for f in /panel/panel.c /src/robust.c; do
    gcc-8 -O2 -Wall -Wextra -Werror -shared -fPIC -nostartfiles -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -o /out/$(basename $f .c).so $f -ldl || exit 1
  done'

# klippy homes and measures the bed before a print from Fluidd, and homing needs slow motion: switched off
mkdir "$OUT/config"
cp "$rootfs"/usr/share/klipper/config/F008_CR0CN240319C13/*.cfg "$OUT/config/"
sed -i 's/^forced_leveling: *true/forced_leveling: false/' "$OUT/config/printer.cfg"
grep -q '^forced_leveling: false' "$OUT/config/printer.cfg" || { echo "no forced_leveling in the tree's printer.cfg" >&2; exit 2; }

case ${BOARDS:-} in
  '') boards=(K2_BOOT_LIVE=1 K2_BOOT_THERMAL=1 K2_BOOT_RS485=1 K2_BOOT_CFS=healthy) ;;
  none) boards=() && touch "$OUT/userland/no_boards" ;;
  *) boards=(K2_BOOT_LIVE=1 K2_BOOT_THERMAL=1 K2_BOOT_BUS_RECORD="$BOARDS") ;;
esac
rc=0
env "${boards[@]}" K2_BOOT_CONFIG="$OUT/config" K2_ROOTFS="$rootfs" K2_BOOT_USERDATA=1 K2_BOOT_PROCD=1 K2_BOOT_API=1 \
  K2_BOOT_USERLAND="$OUT/userland" K2_PODMAN_MEMORY=3g K2_PODMAN_OPTIONS="--security-opt seccomp=$PWD/tests/services/no_sync.json ${K2_PODMAN_OPTIONS:-}" \
  tests/emulator/run.sh "$OUT/run" tests/emulator/gcode/empty.gcode > "$OUT/console" 2>&1 || rc=$?
[ -s "$OUT/run/scene/checks.tsv" ] || { tail -n 20 "$OUT/console" >&2; echo "the printer did not start: run.sh ended with $rc" >&2; exit 2; }
python3 -I "$here/judge.py" "$OUT" ${stock:+"$stock"}
