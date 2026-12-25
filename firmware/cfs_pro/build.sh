#!/bin/bash
# Build the CFS Pro main board's program with stock's compiler and switches, compare each function with stock's bytes
# (parity.py), link it and compare the whole image: Creality's part from src/, RT-Thread nano 4.1.1 and GigaDevice's GD32F30x library 3.0.1 (its
# start-up file 3.0.3) and SEGGER's RTT 7.94a from published copies, fetched by commit and checked by sum, the kernel's
# and SEGGER's printf with a small patch. The stock image's own keys are taken from the image given. The compiler runs
# in podman without a network. OUT/cfs_pro.bin is the image, OUT/open.tsv names Creality's functions that are not equal.
# usage: firmware/cfs_pro/build.sh gcc-arm-none-eabi-9-2019-q4-major-x86_64-linux.tar.bz2 cfs6_100_G31-cfs6_236_000.bin [OUT]
# exit 0 every function and the image are equal to stock's, 1 one is not, 3 a step failed. GPLv3.
set -euo pipefail
export LC_ALL=C
TC_SHA=bcd840f839d5bf49279638e9f67890b2ef3a7c9c7a9b25271e83ec4ff41d177a
STOCK_SHA=3964c5ce8cb1f2849d4ffe9eb8239ca5ec01fc62fd113543a5d1b8b3d957b7a0
IMAGE=docker.io/library/ubuntu@sha256:cdb5fd928fced577cfecf12c8966e830fcdf42ee481fb0b91904eeddc2fe5eff

if [ "${1:-}" = --compile ]; then
    library=/up/library/Firmware/GD32F30x_standard_peripheral
    system=/up/system/gd32f30x/cmsis/gd/gd32f30x
    flags=(-mcpu=cortex-m4 -mthumb -Os -ffunction-sections -fdata-sections -std=gnu11 -Wall -Wno-format -DGD32F30X_HD
        -I /src/include -I /up/kernel/rt-thread/include -I "$library/Include" -I "$system/include"
        -I /up/core/bsp/gd32/arm/libraries/GD32F30x_Firmware_Library/CMSIS
        -I /out/include -I /up/rtt/RTT -I /up/rtt/Config -DBUFFER_SIZE_UP=2048 -DBUFFER_SIZE_DOWN=64)
    cd /out
    grep -v '^#' /src/sources.txt | while read -r origin file built; do
        case $origin in
            ours) from=/src/src/$file ;;
            kernel) from=/up/kernel/rt-thread/$file ;;
            library) from=$library/Source/$file ;;
            system) from=$system/source/$file ;;
            rtt) from=/up/rtt/RTT/$file ;;
            changed) from=/out/include/$file ;;
        esac
        printf '%s\0' "$(date -u -d "${built:-2026-09-23 18:00:00}" +%s)" "${origin}_$(tr / _ <<< "${file%.*}").o" "$from"
    done | xargs -0 -n 3 -P 4 bash -c \
        'SOURCE_DATE_EPOCH=${*: -3:1} /tc/bin/arm-none-eabi-gcc "${@:1:$#-3}" -c -o "${@: -2:1}" "${@: -1}"' _ "${flags[@]}"
    objects() {
        grep -v '^#' /src/sources.txt | while read -r origin file _; do
            echo "${origin}_$(tr / _ <<< "${file%.*}").o"
        done
    }
    mapfile -t objects < <(objects)
    for section in text rodata bss; do
        for object in "${objects[@]}"; do
            awk -v object="$object" -v section=".$section" '$1 == object && index($2, section) == 1 {
                $1 = ""; print "*" object "(" substr($0, 2) ")" }' /src/link_order.txt
            echo "*$object(.$section*)"
        done > "$section.ld"
    done
    /tc/bin/arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb --specs=nano.specs --specs=nosys.specs -T /src/cfs_pro.ld \
        -Wl,--gc-sections -Wl,-Map=cfs_pro.map -o cfs_pro.elf "${objects[@]}"
    /tc/bin/arm-none-eabi-objcopy -O binary cfs_pro.elf cfs_pro.raw
    exit 0
fi

trap 'echo "$0: step failed at line $LINENO" >&2; exit 3' ERR
[ $# -ge 2 ] || { echo "usage: $0 TOOLCHAIN_TARBALL STOCK_BIN [OUT]" >&2; exit 3; }
tarball=$(realpath -- "$1")
stock=$(realpath -- "$2")
echo "$STOCK_SHA  $stock" | sha256sum -c --quiet -
echo "$TC_SHA  $tarball" | sha256sum -c --quiet -
out=$(realpath -m -- "${3:-$HOME/.cache/k2-open/cfs_pro}")
here=$(cd -- "$(dirname -- "$0")" && pwd)
mkdir -p "$out/tc" "$out/up"
if [ ! -e "$out/tc/.extracted" ]; then
    tar -xjf "$tarball" -C "$out/tc" --strip-components=1 --exclude='*/share/doc'
    touch "$out/tc/.extracted"
fi

tree_sha() {
    (cd -- "$1" && find . -path ./.git -prune -o -type f -print0 | sort -z | xargs -0 sha256sum) | sha256sum | cut -c1-64
}
# take NAME SHA REPOSITORY COMMIT PATH...: these paths of a commit in up/NAME, whose files have this sum
take() {
    local dir=$out/up/$1 sha=$2 url=https://github.com/$3 commit=$4
    if [ ! -d "$dir" ]; then
        rm -rf -- "${dir:?}.part"
        git init -q "$dir.part"
        git -C "$dir.part" remote add origin "$url"
        git -C "$dir.part" config remote.origin.promisor true
        git -C "$dir.part" config remote.origin.partialclonefilter blob:none
        git -C "$dir.part" sparse-checkout set --no-cone "${@:5}"
        git -C "$dir.part" fetch -q --depth 1 --filter=blob:none origin "$commit"
        git -C "$dir.part" checkout -q "$commit"
        mv -- "$dir.part" "$dir"
    fi
    [ "$(tree_sha "$dir")" = "$sha" ] || { echo "$0: $dir is not the pinned tree; remove it to fetch it again" >&2; exit 3; }
}
take kernel f9ad204e747d108cab1311f04ee64158a4c5a625179580e59aec19710dcbca1c RT-Thread/rtthread-nano \
    8afd041631ec44653c2de45581bcdae15fb2ae06 \
    /rt-thread/LICENSE /rt-thread/src/ /rt-thread/include/ /rt-thread/libcpu/arm/cortex-m4/
take library 8041cbd1c7fe89b452c8c7dd3d33317e47aa273d8b890a8a09c00a42faabfd42 EBiCS/BAFANG_GD32F303RCT6 \
    3e94912d24cae1fefa9cc3a2cb3b3853b76a8557 /Firmware/GD32F30x_standard_peripheral/
take system dcd3fedbb2942f4f492188e5b10d4e52d2ab8f7dd5c17a4fa3414e66a1024504 zephyrproject-rtos/hal_gigadevice \
    0d5f4f06e8119ceab2d001f7abac55e5ea80f4ae /gd32f30x/cmsis/gd/gd32f30x/
take rtt 721c048a1180166a5aa01d912e4a8b3e636d66d256a2e7ed4fd883a5ce182c98 adfernandes/segger-rtt \
    0022265202e4f6e7a44cf0e15e447d75b573c371 /RTT/ /Config/ /LICENSE.md
take core 1f4f9bed9474b9f4feb9a8349b317b5d268f510dca35e94125713c9a765e8bbc RT-Thread/rt-thread \
    4fc88fa894269c3eab3389697ff3810d3c786f32 '/bsp/gd32/arm/libraries/GD32F30x_Firmware_Library/CMSIS/core_*.h'

rm -rf -- "${out:?}/build"
mkdir -p "$out/build/include"
python3 -I "$here/stock_keys.py" "$stock" "$out/build/include/stock_keys.h" "$out/build/include/stock_pictures.bin"
patch -s -o "$out/build/include/SEGGER_RTT_printf.c" "$out/up/rtt/RTT/SEGGER_RTT_printf.c" "$here/segger_rtt_printf.patch"
patch -s -o "$out/build/include/kservice.c" "$out/up/kernel/rt-thread/src/kservice.c" "$here/kservice.patch"
podman run --rm --network none --memory 1g -v "$out/tc:/tc:ro" -v "$out/up:/up:ro" -v "$here:/src:ro" \
    -v "$out/build:/out" "$IMAGE" bash /src/build.sh --compile
rc=0
python3 -I "$here/parity.py" -o "$out/open.tsv" "$stock" "$out"/build/*.o || rc=$?
python3 -I "$here/../app_header.py" write "$out/build/cfs_pro.raw" "$out/cfs_pro.bin" 0x3C000
if cmp -- "$stock" "$out/cfs_pro.bin"; then
    echo "the image is equal to stock's"
elif [ "$rc" = 0 ]; then
    rc=1
fi
exit "$rc"
