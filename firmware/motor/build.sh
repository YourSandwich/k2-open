#!/bin/bash
# Build the motor app mot2_002_081 (mot_023 or mot_022) from src/, WCH's SDK and MounRiver's GCC, else stand-ins over
# stock's image (gen_standins.py). Creality's data values enter this repository only as C in their natural form
# (src/data.c), never as stock's files or raw bytes: no image, no .incbin of it, no byte dump dressed as an array.
# WCH's and MounRiver's files stay out too, their binaries in podman only. GPLv3.
# Usage: firmware/motor/build.sh MRS_Toolchain_Linux_X64_V240.tar.xz <stock image> [OUT [TAG]]
# TAG replaces the version in a second copy of the image, so that a board can be told from one with stock's.
# Exit: 0 the pinned image (IMAGE_SHA, IMAGE_SHA_022), any tagged one off it only in version and CRC; 1 not; 3 failed.
set -euo pipefail
export LC_ALL=C
TC_SHA=1fae593d27e24466f17c2df0fd00f746143f587fe33e912a78e35142fef82a6d
SDK_COMMIT=73b89715a5144249036c5ec945cb00309fdeb81e
SDK_SHA=c229033613f314861ba6a3d077b49a3b81843f345e5962100c6fe0acd48f5190
IMAGE=docker.io/library/ubuntu@sha256:cdb5fd928fced577cfecf12c8966e830fcdf42ee481fb0b91904eeddc2fe5eff
IMAGE_SHA=62be50710a48b0fe7d1df45943183aab6fd55e0659c2aa186c287e955bb24801
IMAGE_SHA_022=fe91105e6722364a09742b47dbfde4316eba5d9c937a382df4e51c70f30e880a

if [ "${1:-}" = --compile ]; then
    read -r variant < /b/variant.txt
    tag=${2:-}
    TC=/tc/bin/riscv-none-embed
    V=/sdk/EVT/EXAM/SRC
    U=/sdk/EVT/EXAM/GPIO/GPIO_Toggle/User
    F=(-march=rv32imafcxw -mabi=ilp32f -msave-restore -O3 -std=gnu99 -fmessage-length=0 -fsigned-char
       -ffunction-sections -fdata-sections -fno-common -DCH32V30x_D8 "-DMOT_VARIANT=$variant")
    I=(-I /b/inc -I "$V/Core" -I "$V/Debug" -I "$U")
    cd /out
    rm -f -- ./*.o
    cp /b/*.bin /b/app_place.ld /b/app_sdk.ld /b/app_moved.ld .
    objs=()
    # The link order is the image's: the interrupt handlers, WCH's SystemInit, the header, the start-up, Creality's
    # data, the app functions by address (C where src/ has it, else the stand-in), then the SDK.
    "$TC-gcc" "${F[@]}" "${I[@]}" -I /b/src -c -o ch32v30x_it.o /b/src/ch32v30x_it.c
    "$TC-gcc" "${F[@]}" "${I[@]}" -c -o system_ch32v30x.o "$U/system_ch32v30x.c"
    "$TC-gcc" "${F[@]}" -c -o header.o /b/header.c
    "$TC-gcc" "${F[@]}" -x assembler-with-cpp -c -o startup.o /b/startup_D8.S
    # C_<unit> for each unit with C: app.S leaves that unit's small statics to its file (app.S, "From here each small
    # static").
    cdefs=()
    while read -r u; do
        if [ -f "/b/src/$u.c" ]; then cdefs+=("-DC_$u"); fi
    done < /b/app_order.txt
    "$TC-gcc" "${F[@]}" "${cdefs[@]}" -x assembler-with-cpp -c -o app.o /b/app.S
    "$TC-gcc" "${F[@]}" "${I[@]}" -I /b/src -c -o data.o /b/src/data.c
    objs+=(ch32v30x_it.o system_ch32v30x.o header.o startup.o app.o data.o)
    # A file can hold several units (src/groups.txt: its unit, then the units it holds); those get no stand-in.
    declare -A covered=()
    if [ -f /b/src/groups.txt ]; then
        while read -r -a g; do
            if [ -f "/b/src/${g[0]}.c" ]; then for m in "${g[@]:1}"; do covered[$m]=1; done; fi
        done < /b/src/groups.txt
    fi
    while read -r u; do
        if [ -n "${covered[$u]:-}" ]; then continue; fi
        if [ -f "/b/src/$u.c" ]; then
            read -ra x <<< "$(sed -n "s/^$u //p" /b/src/cflags.txt)"
            "$TC-gcc" "${F[@]}" "${x[@]}" "${I[@]}" -I /b/src -c -o "$u.o" "/b/src/$u.c"
        else
            "$TC-gcc" "${F[@]}" -x assembler-with-cpp -c -o "$u.o" "/b/$u.S"
        fi
        objs+=("$u.o")
    done < /b/app_order.txt
    for f in "$V"/Peripheral/src/*.c; do
        o=$(basename "${f%.c}").o
        "$TC-gcc" "${F[@]}" "${I[@]}" -c -o "$o" "$f"
        objs+=("$o")
    done
    "$TC-gcc" "${F[@]}" "${I[@]}" -I /b/src -c -o dbgw.o /b/src/dbgw.c
    # Stock's _write is src/dbgw.c; WCH's is renamed out of its way.
    "$TC-gcc" "${F[@]}" "${I[@]}" -D_write=_write_wch -c -o debug.o "$V/Debug/debug.c"
    "$TC-gcc" "${F[@]}" "${I[@]}" -c -o core_riscv.o "$V/Core/core_riscv.c"
    objs+=(dbgw.o debug.o core_riscv.o)
    sed 's/^/-Wl,-u,/' /b/roots.txt /b/app_roots.txt /b/src/roots.txt > roots.args
    sed 's/^/-Wl,--defsym=/' /b/src/defsyms.txt > defsyms.args
    mapfile -t roots < roots.args
    mapfile -t defsyms < defsyms.args
    "$TC-gcc" "${F[@]}" -T /b/mot.ld -nostartfiles -Xlinker --gc-sections -Wl,-Map,mot.map --specs=nano.specs \
        --specs=nosys.specs "${roots[@]}" "${defsyms[@]}" -o mot.elf "${objs[@]}" -lm
    "$TC-objcopy" -O binary mot.elf mot.bin
    # The bootloader's header: CRC-16/UMTS (poly 0x8005, MSB-first, init 0) over the image with 0x20c-0x211 zero,
    # at 0x20c, then the image size, both little-endian (firmware/README.md, "Image header").
    stamp() {
        local n c=0 i=0 b
        n=$(stat -c %s "$1")
        for b in $(od -An -v -tu1 "$1"); do
            ((i >= 0x20c && i < 0x212)) && b=0
            c=$((c ^ b << 8))
            for _ in 1 2 3 4 5 6 7 8; do
                c=$(((c & 0x8000 ? c << 1 ^ 0x8005 : c << 1) & 0xffff))
            done
            i=$((i + 1))
        done
        printf '%b' "$(printf '\\x%02x' $((c & 255)) $((c >> 8)) \
            $((n & 255)) $((n >> 8 & 255)) $((n >> 16 & 255)) $((n >> 24)))" |
            dd of="$1" bs=1 seek=$((0x20c)) conv=notrunc status=none
    }
    [ "$(dd if=mot.bin bs=1 skip=$((0x200)) count=12 status=none)" = mot2_002_081 ]
    stamp mot.bin
    if [ -n "$tag" ]; then
        t=mot2_0${variant}_C30-$tag.bin
        cp mot.bin "$t"
        printf %s "$tag" | dd of="$t" bs=1 seek=$((0x200)) conv=notrunc status=none
        stamp "$t"
    fi
    exit 0
fi

trap 'echo "$0: step failed at line $LINENO" >&2; exit 3' ERR
tag=${4:-}
[[ $# -ge 2 && $tag =~ ^(mot2_[0-9]{3}_[0-9]{3})?$ ]] ||
    { echo "usage: $0 TOOLCHAIN_TARBALL STOCK_BIN [OUT [mot2_DDD_DDD]]" >&2; exit 3; }
tarball=$(realpath -- "$1")
stock=$(realpath -- "$2")
OUT=$(realpath -m -- "${3:-$HOME/.cache/k2-open/mot}")
here=$(cd -- "$(dirname -- "$0")" && pwd)
mkdir -p "$OUT/tc" "$OUT/sdk"

echo "$TC_SHA  $tarball" | sha256sum -c --quiet -
if [ ! -e "$OUT/tc/.extracted" ]; then
    tar -xJf "$tarball" -C "$OUT/tc" --strip-components=2 "Toolchain/RISC-V Embedded GCC"
    touch "$OUT/tc/.extracted"
fi

archive=$OUT/ch32v307-$SDK_COMMIT.tar.gz
if [ ! -f "$archive" ]; then
    curl -fsSL -o "$archive.part" "https://github.com/openwch/ch32v307/archive/$SDK_COMMIT.tar.gz"
    mv -- "$archive.part" "$archive"
fi
echo "$SDK_SHA  $archive" | sha256sum -c --quiet -
if [ ! -e "$OUT/sdk/.extracted" ]; then
    root=ch32v307-$SDK_COMMIT/EVT/EXAM
    tar -xzf "$archive" -C "$OUT/sdk" --strip-components=1 "$root/SRC" "$root/GPIO/GPIO_Toggle/User"
    touch "$OUT/sdk/.extracted"
fi

# The staging tree the container reads: this directory's files, the stand-ins over stock's image, and WCH's two
# patched files. It is made anew each run, so a unit that moved into C leaves no stale copy behind.
rm -rf -- "${OUT:?}/build"
mkdir -p "$OUT/build/b" "$OUT/build/out"
b=$OUT/build/b
cp -r -- "$here/src" "$here/app.S" "$here/header.c" "$here/roots.txt" "$here/mot.ld" "$b/"
python3 -I "$here/gen_standins.py" "$stock" "$b"
# The crystal is 12 MHz (mot_023 0x7400), not the SDK's 8 MHz.
mkdir "$b/inc"
cp -- "$OUT/sdk/EVT/EXAM/SRC/Peripheral/inc/"*.h "$b/inc/"
sed -i 's/#define HSE_VALUE    ((uint32_t)8000000)/#define HSE_VALUE    ((uint32_t)12000000)/' "$b/inc/ch32v30x.h"
grep -q 'HSE_VALUE    ((uint32_t)12000000)' "$b/inc/ch32v30x.h"
# WCH's V2.2 start-up with the image's highcode copy after the stack set-up (mot_023 0x3744).
printf '\t%s\n' 'la a0, _highcode_lma' 'la a1, _highcode_vma_start' 'la a2, _highcode_vma_end' 'bgeu a1, a2, 2f' \
    > "$OUT/build/highcode.S"
printf '1:\n' >> "$OUT/build/highcode.S"
printf '\t%s\n' 'lw t0, (a0)' 'sw t0, (a1)' 'addi a0, a0, 4' 'addi a1, a1, 4' 'bltu a1, a2, 1b' \
    >> "$OUT/build/highcode.S"
sed "/^\tla sp, _eusrstack\$/r $OUT/build/highcode.S" "$OUT/sdk/EVT/EXAM/SRC/Startup/startup_ch32v30x_D8.S" \
    > "$b/startup_D8.S"
[ "$(grep -c '_highcode_vma_end' "$b/startup_D8.S")" = 1 ]

timeout 900 podman run --rm --network none --memory 2g -v "$OUT/tc:/tc:ro" -v "$OUT/sdk:/sdk:ro" -v "$b:/b:ro" \
    -v "$here:/src:ro" -v "$OUT/build/out:/out" "$IMAGE" bash /src/build.sh --compile "$tag"
# A unit off its stock address or over its span fails the build here; parity.py reads the table it writes.
python3 -I "$here/placement.py" "$b" "$OUT/build/out"
variant=$(cat "$b/variant.txt")
case $variant in
    23) pin=$IMAGE_SHA ;;
    22) pin=$IMAGE_SHA_022 ;;
    *) echo "$0: gen_standins wrote a variant this script has no pin for" >&2; exit 3 ;;
esac
rc=0
echo "$pin  $OUT/build/out/mot.bin" | sha256sum -c --quiet - || rc=1
if [ -n "$tag" ]; then
    # cmp -l counts from 1: the version and the CRC are image offsets 0x200-0x20d, 513-526 here.
    o=$OUT/build/out
    tagged=$o/mot2_0${variant}_C30-$tag.bin
    cmp -l -- "$o/mot.bin" "$tagged" > "$o/tag.cmp" || [ $? = 1 ]
    awk '$1 < 513 || $1 > 526 {exit 1}' "$o/tag.cmp" || rc=1
    # The app starts at 0x3000; the device record page at 0x22B00 ends its room.
    python3 -I "$here/../app_header.py" check "$tagged" $((0x22B00 - 0x3000)) "$tag" || rc=1
    echo "tagged: $(sha256sum "$tagged" | cut -c1-64) ${tagged##*/}, $(wc -l < "$o/tag.cmp") bytes from mot.bin"
fi
exit "$rc"
