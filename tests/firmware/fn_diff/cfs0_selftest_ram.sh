#!/bin/bash
# const_check's relocated RAM row on a real compile, run by cfs0_selftest.sh: cfs0_selftest_ram.c with cfs0_ram.sh's
# flags reads equal against stock's start bytes, its seam mutant (the relocation section removed) DIFF.
# usage: tests/firmware/fn_diff/cfs0_selftest_ram.sh <new out dir>   (exit 0 both as wanted, 1 not, 2 bad input)
set -uo pipefail
cd "$(dirname "$0")/../../.." || exit 2
out=${1:?usage: cfs0_selftest_ram.sh <new out dir>}
[ ! -e "$out" ] || { echo "$out exists" >&2; exit 2; }
mkdir -p "$out" || exit 2
d=tests/firmware/fn_diff
. tests/harness/rootfs.sh
kimg=$ROOTFS/usr/share/klipper/fw/cfs/cfs0_050_G32-cfs0_000_153.bin
flags=(--target=thumbv7em-none-eabihf -mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard -Oz -fno-builtin -fno-inline
  -std=c99 -fshort-enums -fshort-wchar -ffunction-sections -fdata-sections -Wall -Wextra -Werror)
{ grep -P '^(__scatterload|clib_decompress|clib_zeroinit)\t' firmware/cfs/functions_clib.tsv &&
  tail -n +2 "$d/cfs0_selftest_ram.tsv"; } > "$out/rows.tsv" || exit 2
clang "${flags[@]}" -c -o "$out/ram.o" "$d/cfs0_selftest_ram.c" || exit 2
llvm-objcopy --remove-section=.rel.data.selftest_list "$out/ram.o" "$out/seam.o" || exit 2
fail=0
judge() {  # judge NAME OBJECT EXIT LINE: const_check over OBJECT exits EXIT and prints a line matching LINE
  local rc=0
  python3 -I "$d/const_check.py" "$kimg" 0x08003000 "$out/rows.tsv" "$2" -- > "$out/$1.log" 2>&1 || rc=$?
  if [ "$rc" = "$3" ] && grep -q -E "$4" "$out/$1.log"; then
    echo "$1: exit $rc, $(grep -E "$4" "$out/$1.log")"
  else
    echo "$1: exit $rc, want $3 and a line matching $4"
    fail=1
  fi
}
judge real "$out/ram.o" 0 '^RAM data selftest_list: equal$'
judge seam "$out/seam.o" 1 '^RAM data selftest_list: DIFF \+0x0: '
echo "const_ram: $([ "$fail" = 0 ] && echo pass || echo FAIL)"
exit "$fail"
