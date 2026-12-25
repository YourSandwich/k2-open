#!/bin/bash
# Ours for qk_diff.py: each C file by WCH's GCC 8 in podman, the motor app's flags and includes (firmware/motor/build.sh)
# and its cflags.txt line, at 0x40000, every other name at stock's address, else from ours' libm/libgcc (qk_diff.md).
# usage: tests/firmware/fn_diff/qk_build.sh <toolchain dir> <sdk dir> <src dir> <board> <defsyms|-> <new out dir> <c file>...
set -euo pipefail
IMAGE=docker.io/library/ubuntu@sha256:cdb5fd928fced577cfecf12c8966e830fcdf42ee481fb0b91904eeddc2fe5eff
BASE=0x40000

if [ "${1:-}" = --compile ]; then
    read -r variant gp < /w/board.txt
    TC=/tc/bin/riscv-none-embed
    F=(-march=rv32imafcxw -mabi=ilp32f -msave-restore -O3 -std=gnu99 -fmessage-length=0 -fsigned-char
       -ffunction-sections -fdata-sections -fno-common -DCH32V30x_D8 "-DMOT_VARIANT=$variant")
    V=/sdk/EVT/EXAM/SRC
    I=(-I /w/inc -I "$V/Core" -I "$V/Debug" -I /sdk/EVT/EXAM/GPIO/GPIO_Toggle/User)
    cd /w/obj
    objs=()
    for c in /w/c/*.c; do
        u=$(basename "$c" .c)
        read -ra x <<< "$(sed -n "s/^$u //p" /src/cflags.txt)"
        "$TC-gcc" "${F[@]}" "${x[@]}" "${I[@]}" -I /src -c -o "$u.o" "$c"
        objs+=("$u.o")
    done
    declare -A own=() stock=()
    while read -r _ _ name; do own[$name]=1; done < <("$TC-nm" --defined-only -g "${objs[@]}" | awk 'NF == 3')
    syms=()
    while IFS= read -r line; do
        stock[${line%%=*}]=${line#*=}
        [ -n "${own[${line%%=*}]:-}" ] || syms+=("-Wl,--defsym=$line")
    done < /w/defsyms.txt
    # a unit's own writable statics sit where stock keeps them, or ours would write a copy stock never reads; their
    # rules go before qk_ours.ld's, which would otherwise take each section into its .bss or .data
    placed=()
    while read -r sec; do
        name=${sec#.*.}
        if [ -n "${stock[$name]:-}" ]; then placed+=("    $sec ${stock[$name]} (NOLOAD) : { *($sec) }")
        else echo "qk_build.sh: $sec has no stock address, ours keeps its own copy" >&2; fi
    done < <("$TC-objdump" -h "${objs[@]}" | awk '$2 ~ /^\.(s?bss|s?data)\./ && $3 !~ /^0+$/ { print $2 }' | sort -u)
    { sed -n '1,/^{$/p' /h/qk_ours.ld; printf '%s\n' "${placed[@]}"; sed '1,/^{$/d' /h/qk_ours.ld; } > /w/ours.ld
    "$TC-gcc" "${F[@]}" -nostdlib -nostartfiles -T /w/ours.ld -Wl,--entry=$BASE \
        -Wl,--defsym=__global_pointer\$="$gp" "${syms[@]}" -o /w/ours.elf "${objs[@]}" -lm -lgcc
    exit 0
fi

usage='usage: qk_build.sh <toolchain dir> <sdk dir> <src dir> <board> <defsyms|-> <new out dir> <c file>...'
[ $# -ge 7 ] || { echo "$usage" >&2; exit 2; }
tc=$(realpath -e -- "$1") sdk=$(realpath -e -- "$2") src=$(realpath -e -- "$3") board=$4 defsyms=$5
out=$(realpath -m -- "$6")
shift 6
here=$(cd -- "$(dirname -- "$0")" && pwd)
row=$(awk -F'\t' -v b="$board" 'NR > 1 && $1 == b { print $2, $5 }' "$here/qk_boards.tsv")
[ -n "$row" ] || { echo "qk_build.sh: no board $board in qk_boards.tsv" >&2; exit 2; }
[ -x "$tc/bin/riscv-none-embed-gcc" ] && [ -f "$src/cflags.txt" ] \
    || { echo "qk_build.sh: no toolchain or cflags.txt" >&2; exit 2; }
[ ! -e "$out" ] || { echo "qk_build.sh: $out exists" >&2; exit 2; }
mkdir -p -- "$out/c" "$out/obj" "$out/inc"
echo "$row" > "$out/board.txt"
cp -- "$sdk/EVT/EXAM/SRC/Peripheral/inc/"*.h "$out/inc/"
sed -i 's/#define HSE_VALUE    ((uint32_t)8000000)/#define HSE_VALUE    ((uint32_t)12000000)/' "$out/inc/ch32v30x.h"
command grep -q 'HSE_VALUE    ((uint32_t)12000000)' "$out/inc/ch32v30x.h" \
    || { echo "qk_build.sh: ch32v30x.h's HSE_VALUE did not take the motor board's 12 MHz" >&2; exit 2; }
if [ "$defsyms" = - ]; then : > "$out/defsyms.txt"; else cp -- "$defsyms" "$out/defsyms.txt"; fi
command grep -q -v -E '^[A-Za-z_.$][A-Za-z0-9_.$]*=0x[0-9a-f]{1,8}$' "$out/defsyms.txt" \
    && { echo "qk_build.sh: a defsyms line is not NAME=0xHEX" >&2; exit 2; }
for c in "$@"; do
    [[ $(basename -- "$c") =~ ^fn_[0-9a-f]{5}\.c$ ]] || { echo "qk_build.sh: $c is not fn_<addr>.c" >&2; exit 2; }
    cp -- "$c" "$out/c/"
    for h in "$(dirname -- "$c")"/*.h; do [ ! -f "$h" ] || cp -n -- "$h" "$out/c/"; done
done
timeout 600 podman run --rm --network none --memory 2g -v "$tc:/tc:ro" -v "$sdk:/sdk:ro" -v "$src:/src:ro" \
    -v "$out:/w" -v "$here:/h:ro" "$IMAGE" bash /h/qk_build.sh --compile
