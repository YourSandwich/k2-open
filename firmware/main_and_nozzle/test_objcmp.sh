#!/bin/bash
# Proves objcmp.py by its mutants on copies of one vendor object: itself (exit 0), a .comment byte flipped (1), .comment
# renamed to an unknown section (2), an objcopy rewrite alone (0) and with oid_lookup renamed (1). Exit 0 = proven.
# usage: firmware/main_and_nozzle/test_objcmp.sh OBJECT WORK   (WORK must not exist)
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
obj=${1:-}
work=${2:-}
[ -f "$obj" ] && [ -n "$work" ] || { echo "usage: test_objcmp.sh OBJECT WORK" >&2; exit 2; }
mkdir -- "$work" || exit 2
fails=0
expect() {
  python3 -I "$here/objcmp.py" "$obj" "$work/$2" > "$work/$2.out" 2>&1
  local rc=$?
  echo "$2: objcmp exit $rc, expected $1"
  [ "$rc" = "$1" ] || fails=$((fails + 1))
}
flip_at() {
  local hits
  hits=$(grep -obUaF -- "$2" "$work/$1" | cut -d: -f1)
  [ "$(printf '%s\n' "$hits" | grep -c .)" = 1 ] || { echo "$1: '$2' is not in the object exactly once"; exit 2; }
  printf '%s' "$4" | dd of="$work/$1" bs=1 seek=$((hits + $3)) conv=notrunc status=none || exit 2
}
cp -- "$obj" "$work/self.o" && cp -- "$obj" "$work/comment.o" && cp -- "$obj" "$work/unknown.o" || exit 2
flip_at comment.o "GCC: (GNU Tools" 0 g
flip_at unknown.o ".comment" 7 x
arm-none-eabi-objcopy "$obj" "$work/rewrite.o" || exit 2
arm-none-eabi-objcopy --redefine-sym oid_lookup=oid_lookuq "$obj" "$work/renamed.o" || exit 2
expect 0 self.o
expect 1 comment.o
expect 2 unknown.o
expect 0 rewrite.o
expect 1 renamed.o
[ "$fails" = 0 ]
