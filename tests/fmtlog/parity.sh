#!/bin/bash
# Compares the logger's three libraries in OUT (programs/fmtlog/build.sh) with stock's: libraries, names and every loaded byte.
# usage: tests/fmtlog/parity.sh OUT   (exit 0 all the same, 1 something differs, 2 a file is missing)
set -euo pipefail
[ $# = 1 ] || { echo "usage: $0 OUT" >&2; exit 2; }
OUT=$(realpath -- "$1")
cd "$(dirname -- "$0")/../.."
. tests/harness/rootfs.sh
export K2_ROOTFS=$ROOTFS
result=0
for library in libfmt.so.11.1.3 libfmtlog.so libfmtlog-wrapper.so; do
  echo "$library:"
  python3 -I tests/master_server/whole_parity.py "$OUT/$library" "usr/lib/$library" && rc=0 || rc=$?
  [ "$rc" -le "$result" ] || result=$rc
done
exit "$result"
