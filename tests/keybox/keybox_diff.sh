#!/bin/bash
# Proves the keybox C reference (programs/keybox/): builds it and its mutant, then keybox_code.py (stock's code, word by
# word) and keybox_diff.py (stock's behaviour under qemu-arm) must pass on ours and fail on the mutant with DIFF lines.
# usage: tests/keybox/keybox_diff.sh WORK   (WORK must not exist; K2_ROOTFS: the stock rootfs, see tests/harness/rootfs.sh)   Exit 0 = proven.
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 2
work=${1:-}
[ -n "$work" ] || { echo "usage: tests/keybox/keybox_diff.sh WORK" >&2; exit 2; }
mkdir -- "$work" || exit 2
. tests/harness/rootfs.sh
{ timeout 600 programs/keybox/build.sh "$work/ours" && timeout 600 programs/keybox/build.sh "$work/mutant" --mutant; } \
  > "$work/build.log" 2>&1 || { cat "$work/build.log"; exit 1; }
fails=0
expect() {
  local label=$1 want=$2 rc
  shift 2
  timeout 900 "$@" > "$work/$label.txt" 2>&1
  rc=$?
  tail -1 "$work/$label.txt"
  if [ "$rc" = "$want" ] && { [ "$want" = 0 ] || command grep -q '^DIFF ' "$work/$label.txt"; }; then
    echo "$label: exit $rc, expected $want"
  else
    echo "$label: exit $rc, expected $want (a failure needs DIFF lines) FAIL"
    fails=$((fails + 1))
  fi
}
expect code 0 python3 -I tests/keybox/keybox_code.py "$ROOTFS/usr/bin/keybox" "$work/ours/keybox"
expect code_mutant 1 python3 -I tests/keybox/keybox_code.py "$ROOTFS/usr/bin/keybox" "$work/mutant/keybox"
expect diff 0 python3 -I tests/keybox/keybox_diff.py "$ROOTFS" "$work/ours/keybox" "$work/diff"
expect diff_mutant 1 python3 -I tests/keybox/keybox_diff.py "$ROOTFS" "$work/mutant/keybox" "$work/diff_mutant"
[ "$fails" = 0 ]
