#!/bin/bash
# Builds the small services and app-server (programs/services/build.sh) and compares each as a whole with stock's: libraries, names, every loaded byte.
# A function whose instructions stand in another order has a 'steps' line in its table: same_steps.py proves that it does the same.
# usage: tests/services/parity.sh OUT [PROGRAM...]    all when none is named; exit 0 all the same bytes, 1 something differs
# (programs/services/README.md says where that is known), 2 not built, 3 a function with a 'steps' line does not do the same
set -euo pipefail
[ $# -ge 1 ] || { echo "usage: $0 OUT [PROGRAM...]" >&2; exit 2; }
OUT=$(realpath -m -- "$1")
shift
cd "$(dirname -- "$0")/../.."
. tests/harness/rootfs.sh
export K2_ROOTFS=$ROOTFS
[ $# -gt 0 ] || set -- Monitor audio-server wifi-server upgrade-server burn-server wipe_data ubus_call device_query device_manager mdns calc_psd boot-play libCrLog app-server
result=0
for program in "$@"; do
  file=usr/bin/$program
  case $program in libCrLog) file=usr/lib/libCrLog.so ;; boot-play) file=sbin/boot-play ;; esac
  programs/services/build.sh "$program" "$OUT/$program" || exit 2
  python3 -I tests/master_server/whole_parity.py "$OUT/$program/${file##*/}" "$file" && rc=0 || rc=$?
  [ "$rc" -le "$result" ] || result=$rc
  mapfile -t tables < <(grep -rlsP '^steps\t' "tests/services/parity/$program")
  [ ${#tables[@]} = 0 ] || python3 -I tests/master_server/same_steps.py "$OUT/$program/${file##*/}" "${tables[@]}" || result=3
done
exit "$result"
