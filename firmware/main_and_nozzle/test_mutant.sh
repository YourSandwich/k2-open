#!/bin/bash
# Proves build.sh's check by its mutant: mutant.patch changes one byte of a shutdown string in src/basecmd.c, so
# build.sh must exit 1 with cmp's first difference at the board's MUTANT_BYTE (BOARD.board). Exit 0 = proven.
# usage: firmware/main_and_nozzle/test_mutant.sh [--ours] BOARD WORK   (WORK must not exist; --ours as for build.sh)
set -uo pipefail
ours=()
if [ "${1:-}" = --ours ]; then
  ours=(--ours)
  shift
fi
[ -n "${2:-}" ] || { echo "usage: test_mutant.sh [--ours] BOARD WORK" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
. "$here/board.sh" || exit 2
read_board "$1" "$here" || exit 2
out=$("$here/build.sh" "${ours[@]}" "$1" "$2" "$here/mutant.patch" 2>&1)
rc=$?
printf '%s\n' "$out"
[ "$rc" = 1 ] || { echo "test_mutant.sh: build.sh exited $rc, expected 1" >&2; exit 1; }
case $out in
  *" differ: byte $MUTANT_BYTE, "*) ;;
  *) echo "test_mutant.sh: cmp's first difference is not byte $MUTANT_BYTE" >&2; exit 1 ;;
esac
