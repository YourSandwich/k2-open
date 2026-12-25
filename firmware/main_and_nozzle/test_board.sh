#!/bin/bash
# Proves board.sh and shim/sitecustomize.py: each committed BOARD.board reads, each malformed copy of noz0_130.board is
# refused with 2, and the build image's python3 prints the pinned stamp, stopping without a well-formed K2_VERSION_TIME.
# usage: firmware/main_and_nozzle/test_board.sh WORK   (WORK must not exist)   Exit 0 = proven.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
work=${1:-}
[ -n "$work" ] || { echo "usage: test_board.sh WORK" >&2; exit 2; }
mkdir -- "$work" || exit 2
. "$here/board.sh" || exit 2
IMG=localhost/k2-klipper-build:bionic
fails=0
expect() {
  if [ "$2" = "$3" ]; then
    echo "$1: exit $2, expected $3"
  else
    echo "$1: exit $2, expected $3 FAIL"
    fails=$((fails + 1))
  fi
}
for f in "$here"/*.board; do
  b=${f##*/}
  b=${b%.board}
  (read_board "$b" "$here")
  expect "$b" $? 0
done
case_sed() {
  sed "$2" -- "$here/noz0_130.board" > "$work/$1.board" || exit 2
  (read_board "$1" "$work") 2> /dev/null
  expect "$1" $? "$3"
}
case_sed copy '' 0
case_sed version '1s/.*/k2-board 2/' 2
case_sed unknown '$a FOO=1' 2
case_sed missing '/^MUTANT_BYTE=/d' 2
case_sed twice '$a CC_EPOCH=1' 2
case_sed badsha 's/^STOCK_SHA=.*/STOCK_SHA=XYZ/' 2
case_sed noequals 's/^CC_EPOCH=.*/CC_EPOCH/' 2
case_sed blank '$s/$/\n/' 2
case_sed traversal 's#^STOCK=.*#STOCK=../x.bin#' 2
case_sed shell 's/^DEFCONFIG=.*/DEFCONFIG=a;b_defconfig/' 2
: > "$work/empty.board"
(read_board empty "$work") 2> /dev/null
expect empty $? 2
head -c 5000 /dev/zero | tr '\0' 'x' > "$work/large.board"
(read_board large "$work") 2> /dev/null
expect large $? 2
ln -s -- "$here/noz0_130.board" "$work/link.board" || exit 2
(read_board link "$work") 2> /dev/null
expect link $? 2
(read_board ../noz0_130 "$work") 2> /dev/null
expect badname $? 2
py() {
  podman run --rm --pull=never --network none -e PYTHONPATH=/shim "$@" -v "$here/shim:/shim:ro" "$IMG" \
    python3 -c 'import time; print(time.strftime("%Y%m%d_%H%M%S"))' 2> /dev/null
}
stamp=$(py -e K2_VERSION_TIME=20241220_143931)
expect "stamp $stamp" $? 0
[ "$stamp" = 20241220_143931 ] || { echo "stamp $stamp, expected 20241220_143931 FAIL"; fails=$((fails + 1)); }
py > /dev/null
rc=$?
expect "no K2_VERSION_TIME" "$([ "$rc" != 0 ] && echo stops || echo runs)" stops
py -e K2_VERSION_TIME=2024-12-20 > /dev/null
rc=$?
expect "malformed K2_VERSION_TIME" "$([ "$rc" != 0 ] && echo stops || echo runs)" stops
[ "$fails" = 0 ]
