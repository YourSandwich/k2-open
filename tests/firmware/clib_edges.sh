#!/bin/bash
# The CFS main board's C library: Arm's in Creality's image and ours in the image of firmware/cfs/image/build.sh, on edge
# values (clib_edges.c) under qemu-arm. What differs must be what clib_edges.txt says. Needs clang, lld, qemu-arm-static.
# usage: tests/firmware/clib_edges.sh STOCK_BIN BUILD_FOLDER [NEW_LIST]   (NEW_LIST: write what differs there)
# exit 0 as listed, 1 not, 2 bad input
set -euo pipefail
[ $# -eq 2 ] || [ $# -eq 3 ] || { sed -n '4,5s/^# //p' "$0" >&2; exit 2; }
here=$(cd -- "$(dirname -- "$0")" && pwd)
tree=$(cd -- "$here/../.." && pwd)
stock=$1 ours=$2/cfs0
qemu=${K2_QEMU:-qemu-arm-static}
for f in "$stock" "$ours.bin" "$ours.elf"; do [ -r "$f" ] || { echo "$f: not there" >&2; exit 2; }; done
dir=$(mktemp -d -- "${TMPDIR:-${XDG_CACHE_HOME:-$HOME/.cache}}/clib_edges.XXXXXX")
trap 'rm -rf -- "${dir:?}"' EXIT

mapfile -t flags < "$here/fn_diff/cfs_flags.txt"
clang "${flags[@]:0:4}" -Os -std=gnu11 -fno-builtin -fomit-frame-pointer -Wall -Wextra -Werror -c -o "$dir/edges.o" \
    "$here/clib_edges.c"

# Our name of each function, Arm's, and ours in the image.
names="f_atoi atoi atoi
f_atof __hardfp_atof atof
f_sprintf __2sprintf sprintf
f_errno __aeabi_errno_addr __aeabi_errno_addr
f_ddiv _ddiv __aeabi_ddiv
f_dmul _dmul __aeabi_dmul
f_uldivmod _ll_udiv __aeabi_uldivmod
f_dcmpeq _dcmpeq __aeabi_cdcmpeq
f_cdcmple _dcmple __aeabi_cdcmple
f_cdrcmple _drcmple __aeabi_cdrcmple
f_locale __rt_locale -
f_lc_ctype _get_lc_ctype -
f_lc_numeric _get_lc_numeric -"
llvm-nm --defined-only "$ours.elf" | awk '{print $3, "0x" $1}' > "$dir/ours"
awk -F'\t' '{print $3, $1}' "$tree/firmware/cfs/arm_library.tsv" > "$dir/stock"

# run IMAGE SYMBOLS COLUMN: the guest linked to the functions of that image
run() {
    local pins=() name of at
    while read -r name of; do
        [ "$of" != - ] || continue
        at=$(awk -v n="$of" '$1 == n {print $2; exit}' "$2")
        [ -n "$at" ] || { echo "no address for $of" >&2; return 2; }
        pins+=("--defsym=$name=$at+1")
    done < <(cut -d' ' -f1,"$3" <<< "$names")
    ld.lld -static -e _start "${pins[@]}" -o "$dir/edges" "$dir/edges.o"
    "$qemu" "$dir/edges" "$1"
}
run "$stock" "$dir/stock" 2 > "$dir/stock.txt"
run "$ours.bin" "$dir/ours" 3 > "$dir/ours.txt"
calls=$(wc -l < "$dir/stock.txt")
[ "$calls" -gt 100 ] && [ "$calls" = "$(wc -l < "$dir/ours.txt")" ] || { echo "the two runs do not match up" >&2; exit 2; }
diff --unchanged-line-format= --old-line-format='Arm  %L' --new-line-format='ours %L' "$dir/stock.txt" "$dir/ours.txt" \
    > "$dir/differs.txt" || [ $? = 1 ]
[ $# = 2 ] || cp -- "$dir/differs.txt" "$3"
echo "$calls calls, $(grep -c '^Arm' "$dir/differs.txt" || true) of them differ"
diff "$here/clib_edges.txt" "$dir/differs.txt" && echo "as clib_edges.txt says"
