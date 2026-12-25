#!/bin/bash
# Self-test for fn_diff.sh's build, without the differential (K2_FN_DIFF_BUILD_ONLY=1): every MicroLIB file builds as
# build.sh builds it, a level other than the file's is refused, and a copy of fn_diff.sh with the library's old fixed
# flags is stopped by its guard. Needs the stock RFID image as fn_diff.sh does. usage: fn_diff_selftest.sh
set -uo pipefail
cd "$(dirname "$0")/../../.."
base=$HOME/.cache
mkdir -p "$base"
scratch=$(mktemp -d "$base/fn-diff-self-XXXXXX")
trap 'rm -rf -- "${scratch:?}"' EXIT
export K2_FN_DIFF_BUILD_ONLY=1
srcs=(firmware/rfid/src/microlib_*.c)
failed=0

# A case passes when the run exits with want and its output holds the expected line.
check() {
  local name=$1 want=$2 line=$3 rc=0
  shift 3
  "$@" > "$scratch/$name.txt" 2>&1 || rc=$?
  if [ "$rc" = "$want" ] && grep -qF -- "$line" "$scratch/$name.txt"; then
    echo "case $name: exit $rc"
  else
    echo "FAIL $name: exit $rc, want $want and '$line': $(tail -3 "$scratch/$name.txt" | tr '\n' ' ')"
    failed=1
  fi
}

check flags 0 "build: ${#srcs[@]} objects equal to build.sh's" \
  bash tests/firmware/fn_diff/fn_diff.sh "$scratch/flags" z - "${srcs[@]}" -- format_core printf
check level 2 "builds firmware/rfid/src/microlib_double.c at -Oz, not -O0" \
  bash tests/firmware/fn_diff/fn_diff.sh "$scratch/level" 0 - "${srcs[@]}" -- format_core

mkdir -p "$scratch/tree/firmware" "$scratch/tree/tests/firmware" "$scratch/tree/tests/harness"
cp -r firmware/rfid "$scratch/tree/firmware/" && cp -r tests/firmware/fn_diff "$scratch/tree/tests/firmware/" &&
  cp tests/harness/rootfs.sh "$scratch/tree/tests/harness/" || exit 1
tool=$scratch/tree/tests/firmware/fn_diff/fn_diff.sh
old='    rfd0_cflags firmware/rfid/include "$(basename "$s")"'
new='    cflags=(--target=thumbv8m.base-none-eabi -mcpu=cortex-m23 -mfloat-abi=soft -mno-unaligned-access "-O$level"'
new+=' -fno-builtin -fno-inline -std=c99 -fshort-enums -fshort-wchar -ffunction-sections -fdata-sections -Wall -Wextra'
new+=' -Wno-unused-parameter -Werror -I firmware/rfid/include)'
if [ "$(grep -cxF -- "$old" "$tool")" = 1 ]; then
  awk -v old="$old" -v new="$new" '$0 == old {print new; next} {print}' "$tool" > "$tool.new" && mv "$tool.new" "$tool"
  check "mutant fixed flags" 2 "microlib_printf.o builds otherwise than build.sh's" \
    bash "$tool" "$scratch/mutant" z - "${srcs[@]}" -- format_core
else
  echo "FAIL mutant fixed flags: its line is not in fn_diff.sh once"
  failed=1
fi
echo "selftest $([ "$failed" = 0 ] && echo pass || echo FAIL) (3 cases, 1 mutant)"
exit "$failed"
