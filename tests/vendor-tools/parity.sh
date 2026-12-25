#!/bin/bash
# Builds the chip maker's small tools (programs/vendor-tools/build.sh), one part after another, and compares each file as a whole with
# stock's: libraries, names, every loaded byte.
# usage: tests/vendor-tools/parity.sh OUT [PART...]    all when none is named; exit 0 all the same, 1 something differs, 2 not built
set -euo pipefail
[ $# -ge 1 ] || { sed -n '4s/^# //p' "$0" >&2; exit 2; }
OUT=$(realpath -m -- "$1")
shift
cd "$(dirname -- "$0")/../.."
. tests/harness/rootfs.sh
export K2_ROOTFS=$ROOTFS
declare -A files=(
  [ota-burnboot]="lib/libota-burnboot.so sbin/ota-burnboot0 sbin/ota-burnuboot"
  [tinymp3]="lib/libtinymp3.so bin/tinyplayer"
  [libsetlbf]=lib/libsetlbf.so
  [libuapi]=usr/lib/libuapi.so
  [libwirelesscom]=lib/libwirelesscom.so
  [libwifimg]=lib/libwifimg-v2.0.so
)
[ $# -gt 0 ] || set -- ota-burnboot tinymp3 libsetlbf libuapi libwirelesscom libwifimg
mkdir -p "$OUT"
result=0
for part in "$@"; do
  log=$OUT/$part.log
  programs/vendor-tools/build.sh "$part" "$OUT/$part" > "$log" 2>&1 || { cat "$log"; echo "== $part: not built"; result=2; continue; }
  for file in ${files[$part]}; do
    if python3 -I tests/master_server/whole_parity.py "$OUT/$part/${file##*/}" "$file" > "$log" 2>&1; then echo "== $file: the same bytes"
    else
      cat "$log"; echo "== $file: differs"
      [ "$result" = 2 ] || result=1
    fi
  done
done
exit "$result"
