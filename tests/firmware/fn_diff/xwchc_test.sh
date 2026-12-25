#!/bin/bash
# xwchc.h against LLVM 23.1.5's Xwchc decode: every compressed halfword through llvm-objdump with and without +xwchc, then
# xwchc_test compares. usage: tests/firmware/fn_diff/xwchc_test.sh <new scratch dir>   (exit: the test's; 2 setup)
set -euo pipefail
export LC_ALL=C
dir=$1
src=$(dirname "$(readlink -f "$0")")
[ ! -e "$dir" ] || { echo "$dir exists" >&2; exit 2; }
llvm-objdump --version | command grep -q 'LLVM version 23\.' || { echo 'needs llvm-objdump 23' >&2; exit 2; }
mkdir -p -- "$dir"
cc -std=gnu11 -O1 -Wall -Wextra -Werror -o "$dir/xwchc_test" "$src/xwchc_test.c"
"$dir/xwchc_test" --halfwords > "$dir/hw.bin"
(cd "$dir" && llvm-objcopy -I binary -O elf32-littleriscv hw.bin hw.elf) # its symbols name the input path
for m in plain xw; do
  attrs=+c,+m,+a,+f,+zicsr
  [ "$m" = plain ] || attrs=$attrs,+xwchc
  llvm-objdump -D -j .data --triple=riscv32 --mattr="$attrs" "$dir/hw.elf" |
    awk -F'\t' '/^ *[0-9a-f]+:/ {split($1, a, ":"); v = a[2]; gsub(/ /, "", v); gsub(/ /, "", a[1]);
                print a[1] "\t" v "\t" $2 ($3 == "" ? "" : " " $3)}' | sort > "$dir/$m.tsv"
done
join -t $'\t' -o 1.2,1.3,2.3 "$dir/xw.tsv" "$dir/plain.tsv" > "$dir/reference.tsv"
"$dir/xwchc_test" < "$dir/reference.tsv"
