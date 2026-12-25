#!/bin/bash
# Builds the AI programs and their library (programs/ai/build.sh), one after another, and compares each as a whole with stock's: libraries,
# names, every loaded byte.
# usage: tests/ai/parity.sh OUT [PART...]    all when none is named; exit 0 all the same, 1 something differs, 2 not built
set -euo pipefail
[ $# -ge 1 ] || { sed -n '4s/^# //p' "$0" >&2; exit 2; }
OUT=$(realpath -m -- "$1")
shift
cd "$(dirname -- "$0")/../.."
. tests/harness/rootfs.sh
export K2_ROOTFS=$ROOTFS
[ $# -gt 0 ] || set -- detection yolo_attention EMdetection ai_engine libncnn_yolov5
mkdir -p "$OUT"
result=0
for part in "$@"; do
  file=usr/bin/$part log=$OUT/$part.log rc=0
  [[ $part != lib* ]] || file=usr/lib/$part.so
  if programs/ai/build.sh "$part" "$OUT/$part" > "$log" 2>&1; then
    python3 -I tests/master_server/whole_parity.py "$OUT/$part/${file##*/}" "$file" > "$log" 2>&1 || rc=$?
  else rc=2; fi
  echo "== $part: $([ "$rc" = 0 ] && echo 'the same bytes' || echo "exit $rc")"
  [ "$rc" = 0 ] || cat "$log"
  [ "$rc" -le "$result" ] || result=$rc
done
exit "$result"
