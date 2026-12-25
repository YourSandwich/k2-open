#!/bin/bash
# Builds the camera programs (programs/camera/build.sh), four at a time, and compares each as a whole with stock's: libraries, names, every
# loaded byte.
# usage: tests/camera/parity.sh OUT [PART...]    all when none is named; exit 0 all the same, 1 something differs, 2 not built
set -euo pipefail
[ $# -ge 1 ] || { sed -n '4s/^# //p' "$0" >&2; exit 2; }
OUT=$(realpath -m -- "$1")
shift
cd "$(dirname -- "$0")/../.."
. tests/harness/rootfs.sh
export K2_ROOTFS=$ROOTFS
[ $# -gt 0 ] || set -- libshm capture cam_app cam_sub_app ai_capture libai_capture libdelivery webrtc webrtc_local cam_util
mkdir -p "$OUT"
check() {
  local part=$1 file=usr/bin/$1
  [[ $part != lib* ]] || file=usr/lib/$part.so
  programs/camera/build.sh "$part" "$OUT/$part" || return 2
  python3 -I tests/master_server/whole_parity.py "$OUT/$part/${file##*/}" "$file"
}
result=0 pids=() parts=()
finish() {
  wait "${pids[0]}" && rc=0 || rc=$?
  echo "== ${parts[0]}: $([ "$rc" = 0 ] && echo 'the same bytes' || echo "exit $rc")"
  [ "$rc" = 0 ] || cat "$OUT/${parts[0]}.log"
  [ "$rc" -le "$result" ] || result=$rc
  pids=("${pids[@]:1}") parts=("${parts[@]:1}")
}
for part in "$@"; do
  [ "${#pids[@]}" -lt 4 ] || finish
  check "$part" > "$OUT/$part.log" 2>&1 &
  pids+=($!) parts+=("$part")
done
while [ "${#pids[@]}" -gt 0 ]; do finish; done
exit "$result"
