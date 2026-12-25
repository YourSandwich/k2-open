#!/bin/bash
# Starts stock's display-server and ours, each beside stock's master-server in stock's root filesystem, opens the same pages by touch and
# compares what stands on the panel, which messages each program sent and which shared memories it opened. Without a network and
# without klippy: nothing moves; a print and a fault are only written into the shared memory.
# The pictures hold stock's own graphics: OUT stays out of the repository. OUT/PAGE.png has stock's page, ours and what differs.
# usage: tests/display_server/pages_diff.sh OUR_PROGRAM OUT [STOCK_PROGRAM]     exit 0 all alike, 1 something differs
# OUR_PROGRAM: what programs/display_server/build.sh made. STOCK_PROGRAM: another file in the place of stock's, to see that a
# difference is found. PAGES="NAME NAME=X,Y..." opens others: a touch at X, Y of the page before, 800 x 480. LANGUAGE=N: English is 1.
# SYSTEM=IMAGE and - for OUR_PROGRAM: the screen of a linux/build.sh --services, started by its own script in that Linux. It gets
# stock's FreeType, because a newer one draws the edges of the letters otherwise (FREETYPE=own leaves it).
set -euo pipefail
[ $# = 2 ] || [ $# = 3 ] || { echo "usage: $0 OUR_PROGRAM OUT [STOCK_PROGRAM]" >&2; exit 2; }
OUT=$(realpath -m -- "$2") other=${3:-}
if [ -z "${SYSTEM:-}" ]; then ours=$(realpath -- "$1"); fi
[ -z "$other" ] || other=$(realpath -- "$other")
cd "$(dirname -- "$0")/../.."
. tests/harness/rootfs.sh
. klipper/toolchain/chelper/cross/image.sh
stock=${other:-$ROOTFS/usr/bin/display-server}
read -ra pages <<< "${PAGES:-home files=40,240 move=40,144 cfs=329,26 settings=40,336 start=40,48 print fault}"

rm -rf -- "${OUT:?}/harness"
mkdir -p "$OUT/harness"
cp tests/display_server/pages.py tests/emulator/bin/get_sn_mac.sh "$OUT/harness/"
podman run --rm --arch "$COMPILER_ARCH" --network none -v "$PWD/tests/display_server":/src:ro -v "$OUT/harness":/out "$COMPILER" \
  gcc-8 -O2 -Wall -Wextra -Werror -shared -fPIC -nostartfiles -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -o /out/panel.so /src/panel.c -ldl

start() { # SIDE PROGRAM PODMAN_ARGUMENT...: the last ones name the system it runs in
  local side=$1 program=$2
  shift 2
  rm -rf -- "${OUT:?}/$side"
  mkdir -p "$OUT/$side"
  # no sync(): master-server calls it at its start, and it would write out the whole PC
  podman run --rm --network none --memory 2g --security-opt seccomp=tests/services/no_sync.json -v "$OUT/$side":/out -e LANGUAGE="${LANGUAGE:-1}" \
    -v "$OUT/harness":/harness:ro -v "$OUT/harness/get_sn_mac.sh":/usr/bin/get_sn_mac.sh:ro "$@" \
    /usr/bin/python3 /harness/pages.py "$program" "${pages[@]}" > "$OUT/$side/console" 2>&1
}
start stock /program -v "$stock":/program:ro --rootfs "$ROOTFS:O" & first=$!
if [ -n "${SYSTEM:-}" ]; then
  freetype=()
  [ "${FREETYPE:-}" = own ] || freetype=(-v "$(realpath "$ROOTFS/usr/lib/libfreetype.so.6")":/usr/lib/arm-linux-gnueabihf/libfreetype.so.6:ro)
  start ours /usr/lib/k2/display-server --platform linux/arm/v7 "${freetype[@]}" "$SYSTEM" & second=$!
else
  start ours /program -v "$ours":/program:ro --rootfs "$ROOTFS:O" & second=$!
fi
rc=0
wait "$first" || rc=2
wait "$second" || rc=2
[ $rc = 0 ] || { tail -n 5 "$OUT"/*/console >&2; exit $rc; }
python3 -I tests/display_server/pages_compare.py "$OUT" "${pages[@]%%=*}" || rc=1
if diff -u --label stock/sent --label ours/sent "$OUT/stock/sent" "$OUT/ours/sent"; then
  echo "the same messages and shared memories, $(wc -l < "$OUT/ours/sent") lines"
else rc=1; fi
exit $rc
