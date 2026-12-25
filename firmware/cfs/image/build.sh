#!/bin/bash
# Build the CFS box main board's image, with the header an updater expects: RT-Thread 5.0.2 from upstream and our C; of
# Creality's image only the key tables (firmware/cfs/image/README.md, also on why it goes into no real box). Free tools:
# clang, lld, llvm-objcopy, git, python3.
# usage: firmware/cfs/image/build.sh STOCK_BIN OUT   (CFS0_CACHE: the fetched sources; CFS0_RTCONFIG: a
#        directory with another rtconfig.h, for the check that a wrong one is seen)
# exit 0 OUT/cfs0.bin and OUT/cfs0.elf built, else not. OUT must not exist.
set -euo pipefail
export LC_ALL=C
export SOURCE_DATE_EPOCH=1788341040 # RT-Thread prints its build time; stock's (2026-09-02) keeps two builds equal
[ $# -eq 2 ] || { echo "usage: $0 STOCK_BIN OUT" >&2; exit 2; }
here=$(cd -- "$(dirname -- "$0")" && pwd)
board=$(dirname -- "$here")
tree=$(cd -- "$board/../.." && pwd)
stock=$(realpath -- "$1")
[ ! -e "$2" ] || { echo "$0: $2 exists" >&2; exit 2; }
mkdir -p -- "$2/obj" "$2/gen" "$2/src"
out=$(realpath -- "$2")
cache=${CFS0_CACHE:-$HOME/.cache/k2-open/cfs0-image}
"$here/fetch.sh" "$cache"

# The two generated files hold stock's key bytes: they and their objects go when the build ends, whatever its end.
trap 'rm -rf -- "${out:?}/gen" "${out:?}/src"' EXIT
chmod 700 -- "$out/gen"
python3 -I "$board/gen_des_fm15_data.py" "$stock" "$out/gen/des_fm15_data.c"
python3 -I "$board/gen_aes_keys.py" "$stock" "$out/gen/aes_keys.c"

cp -R -- "$cache/rt-thread/bsp" "$out/src/bsp"
patch -s -p1 -d "$out/src" < "$here/rtthread/cfs0_bsp.patch"
rtt=$cache/rt-thread
gd32=$out/src/bsp/gd32/arm
vendor=$gd32/libraries/GD32F30x_Firmware_Library

mapfile -t app_flags < "$tree/tests/firmware/fn_diff/cfs_flags.txt"
core_flags=("${app_flags[@]:0:4}")
# What Arm's compiler kept and clang takes out, because C leaves it undefined: rt_vsnprintf's test for a wrapped end, for one, without
# which sprintf writes nothing.
as_armcc=(-fno-strict-overflow -fno-strict-aliasing -fno-delete-null-pointer-checks -fno-finite-loops)
app_flags+=(-Oz "${as_armcc[@]}" -I "$board/include")
kernel_flags=("${core_flags[@]}" -Oz "${as_armcc[@]}" -std=gnu11 -fno-builtin -fshort-enums -fno-common -ffunction-sections
    -fdata-sections -w -DGD32F30X_HD -DUSE_STDPERIPH_DRIVER -I "${CFS0_RTCONFIG:-$here/port}" -I "$here/port"
    -isystem "$here/port/libc" -I "$rtt/include" -I "$rtt/components/drivers/include" -I "$rtt/components/finsh"
    -I "$rtt/components/libc/compilers/common" -I "$rtt/libcpu/arm/cortex-m4" -I "$gd32/libraries/gd32_drivers"
    -I "$gd32/gd32303e-eval/board" -I "$vendor/CMSIS" -I "$vendor/CMSIS/GD/GD32F30x/Include"
    -I "$vendor/GD32F30x_standard_peripheral/Include" -I "$board/include")

# One record per object: its name, its source, then its flags, NUL after each and an empty field at the end.
compilations() {
    local file extra more
    printf '%s\0' exports.o "$here/port/app_exports.c" "${kernel_flags[@]}" ''
    while read -r file extra; do
        read -ra more <<< "$extra"
        case $file in
            bsp/*) printf '%s\0' "rtt_$(basename -- "$file").o" "$out/src/$file" "${kernel_flags[@]}" "${more[@]}" '' ;;
            *) printf '%s\0' "rtt_$(basename -- "$file").o" "$rtt/$file" "${kernel_flags[@]}" "${more[@]}" '' ;;
        esac
    done < "$here/rtthread/sources.txt"
    for file in app_header board rtt_console startup printf strtod; do
        printf '%s\0' "port_$file.o" "$here/port/$file.c" "${kernel_flags[@]}" -Wall -Werror -Wno-unused-parameter ''
    done
    while read -r file; do
        printf '%s\0' "llvm_$(basename -- "$file").o" "$cache/llvm/$file" "${core_flags[@]}" -Oz "${as_armcc[@]}" -fno-builtin \
            -ffunction-sections -fdata-sections -I "$cache/llvm" ''
    done < "$here/llvm/build.txt"
    # fm15_tag.c is part of fm15l013.c; clib's start-up and stdio are armlib's, which port/ replaces.
    for file in "$board"/src/*/*.c; do
        file=${file#"$board"/src/}
        case $file in
            des_fm15/fm15_tag.c | clib/startup.c | clib/stdio.c) continue ;;
        esac
        read -ra more <<< "$(awk -v u="$file" '$1 == u {$1 = ""; print}' "$board/src/cflags.txt")"
        printf '%s\0' "app_${file//\//_}.o" "$board/src/$file" "${app_flags[@]}" "${more[@]}" ''
    done
    for file in des_fm15_data aes_keys; do
        printf '%s\0' "../gen/$file.o" "$out/gen/$file.c" "${app_flags[@]}" ''
    done
}
cd -- "$out/obj"
running=0
object=()
while IFS= read -r -d '' field; do
    if [ -n "$field" ]; then
        object+=("$field")
        continue
    fi
    clang "${object[@]:2}" -c -o "${object[0]}" "${object[1]}" &
    object=()
    running=$((running + 1))
    if [ "$running" -ge "${CFS0_JOBS:-8}" ]; then
        wait -n
        running=$((running - 1))
    fi
done < <(compilations)
while [ "$running" -gt 0 ]; do
    wait -n
    running=$((running - 1))
done

cd -- "$out"
# Where our C has a run-time function of its own, it wins over LLVM's.
for file in obj/llvm_*.o; do
    llvm-objcopy --weaken "$file"
done
# The order decides which start-up function runs first within a level: the app's, then the drivers' by name.
objects=(obj/exports.o obj/rtt_*.o obj/port_*.o obj/llvm_*.o obj/app_*.o gen/*.o)
llvm-nm --defined-only --extern-only "${objects[@]}" | awk 'NF == 3 {print $3}' | sort -u > defined.txt
python3 -I "$here/ram_layout.py" "$board" defined.txt > ram.ld
ld.lld --gc-sections -T "$here/cfs0.ld" -Map cfs0.map -o cfs0.elf "${objects[@]}"
llvm-objcopy -O binary cfs0.elf linked.bin
# 175672 bytes is the length of Creality's image, the longest that the box's loader is known to have taken.
python3 -I "$board/../app_header.py" write linked.bin cfs0.bin 175672
python3 -I "$board/../app_header.py" check cfs0.bin 175672 cfs0_900_000
rm -- linked.bin
