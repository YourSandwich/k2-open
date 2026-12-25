#!/bin/bash
# Build the belt board firmware bet0_000_001 from this directory's C and WCH's CH32V003 SDK V1.6 with MounRiver's
# GCC 8.2.0, then cmp it with stock's image (STOCK_SHA, checked first). WCH's and MounRiver's files are fetched or read
# here, never committed; their binaries run only in podman with --network none.
# Usage: firmware/belt/build.sh MRS_Toolchain_Linux_X64_V240.tar.xz bet0_023_C03-bet0_000_001.bin [OUT]
# Exit: 0 the image equals stock's, 1 it differs (its first byte that differs past the header's CRC and size named by
# its bet0.map section), 2 cmp could not compare, 3 a step failed or the image given is not stock's. GPLv3.
set -euo pipefail
export LC_ALL=C
TC_SHA=1fae593d27e24466f17c2df0fd00f746143f587fe33e912a78e35142fef82a6d
SDK_COMMIT=cd4b2a14fd0041fc4a552c180343097f07472216
SDK_SHA=784a3b08363cf733e1440a3af2adfd55cd2ae4fbedf4c9594fe34b139261a477
IMAGE=docker.io/library/ubuntu@sha256:cdb5fd928fced577cfecf12c8966e830fcdf42ee481fb0b91904eeddc2fe5eff
STOCK_SHA=a4c03fe286f4da04e8fd31bf50c33717d7bcec6487bc17b050ee17e556075d40

if [ "${1:-}" = --compile ]; then
    TC=/tc/bin/riscv-none-embed
    V=/sdk/SRC
    U=/sdk/User
    F="-march=rv32ecxw -mabi=ilp32e -msmall-data-limit=0 -msave-restore -Os -fmessage-length=0 -fsigned-char
       -ffunction-sections -fdata-sections -fno-common -Wunused -Wuninitialized -g"
    I="-I $V/Peripheral/inc -I $V/Core -I $V/Debug -I $U -I /src"
    cd /out
    rm -f -- ./*.o
    objs=()
    # The link order is the image's: the User group by file name (Creality's files and the SDK's two), then
    # MounRiver's order for the SDK: Startup, Peripheral, Debug, Core.
    for f in /src/belt_mdl.c $U/ch32v00x_it.c /src/cs1237.c /src/flash.c /src/header.c /src/main.c /src/motor.c \
             $U/system_ch32v00x.c /src/timer.c /src/usart.c; do
        o=$(basename "${f%.c}").o
        $TC-gcc $F $I -c -o "$o" "$f"
        objs+=("$o")
    done
    $TC-gcc $F -x assembler-with-cpp -c -o startup_ch32v00x.o $V/Startup/startup_ch32v00x.S
    objs+=(startup_ch32v00x.o)
    for f in $V/Peripheral/src/*.c $V/Debug/debug.c $V/Core/core_riscv.c; do
        o=$(basename "${f%.c}").o
        $TC-gcc $F $I -c -o "$o" "$f"
        objs+=("$o")
    done
    $TC-gcc $F -T Link.ld -nostartfiles -Xlinker --gc-sections -Wl,-Map,bet0.map --specs=nano.specs \
        --specs=nosys.specs -o bet0.elf "${objs[@]}" -lprintf
    $TC-objcopy -O binary bet0.elf bet0.bin
    # The bootloader's header: CRC-16/UMTS (poly 0x8005, MSB-first, init 0) over the image with 0x20c-0x211
    # zero, at 0x20c, then the image size, both little-endian (firmware/README.md, "Image header").
    n=$(stat -c %s bet0.bin)
    c=0
    i=0
    for b in $(od -An -v -tu1 bet0.bin); do
        ((i >= 0x20c && i < 0x212)) && b=0
        c=$((c ^ b << 8))
        for _ in 1 2 3 4 5 6 7 8; do
            c=$(((c & 0x8000 ? c << 1 ^ 0x8005 : c << 1) & 0xffff))
        done
        i=$((i + 1))
    done
    printf "$(printf '\\x%02x' $((c & 255)) $((c >> 8)) $((n & 255)) $((n >> 8 & 255)) $((n >> 16 & 255)) $((n >> 24)))" |
        dd of=bet0.bin bs=1 seek=$((0x20c)) conv=notrunc status=none
    exit 0
fi

# On a difference: any change moves the header's CRC (0x20c-0x211), so the first byte that differs past it, and the
# input section of the map holding its address (the image is linked at 0x2000). Never fails, so the exit stays 1.
differs() {
    local at off='' addr line name='' hit='no input section of bet0.map'
    local -a f
    while read -r at _; do
        if ((at - 1 < 0x20c || at - 1 >= 0x212)); then off=$((at - 1)); break; fi
    done < <(cmp -l -- "$1" "$2" 2> /dev/null)
    if [ -z "$off" ]; then
        echo "$0: no byte past the header's CRC and size differs in the common length; ours $(stat -c %s -- "$1")" \
            "bytes, stock's $(stat -c %s -- "$2")"
        return 0
    fi
    addr=$((0x2000 + off))
    if [ -f "$3" ]; then
        while IFS= read -r line; do
            read -ra f <<< "$line"
            if [[ $line =~ ^\ \.[A-Za-z_] ]]; then name=${f[0]}; f=("${f[@]:1}"); fi
            [[ -n $name && ${#f[@]} -ge 3 && ${f[0]} == 0x* && ${f[1]} == 0x* ]] || continue
            if ((addr >= f[0] && addr < f[0] + f[1])); then
                hit="$name (${f[2]}) +$((addr - f[0]))"
                break
            fi
            name=''
        done < "$3"
    fi
    printf '%s: first difference past the header'"'"'s CRC and size: offset %#x, address %#x, in %s\n' \
        "$0" "$off" "$addr" "$hit"
}

trap 'echo "$0: step failed at line $LINENO" >&2; exit 3' ERR
[ $# -ge 2 ] || { echo "usage: $0 TOOLCHAIN_TARBALL STOCK_BIN [OUT]" >&2; exit 3; }
tarball=$(realpath -- "$1")
stock=$(realpath -- "$2")
[ "$(sha256sum < "$stock" | cut -d' ' -f1)" = "$STOCK_SHA" ] ||
    { echo "$0: $2 is not stock's bet0_023_C03-bet0_000_001.bin (sha256 ${STOCK_SHA:0:16}...)" >&2; exit 3; }
OUT=$(realpath -m -- "${3:-$HOME/.cache/k2-open/bet0}")
here=$(cd -- "$(dirname -- "$0")" && pwd)
mkdir -p "$OUT/tc" "$OUT/sdk" "$OUT/build"

echo "$TC_SHA  $tarball" | sha256sum -c --quiet -
if [ ! -e "$OUT/tc/.extracted" ]; then
    tar -xJf "$tarball" -C "$OUT/tc" --strip-components=2 "Toolchain/RISC-V Embedded GCC"
    touch "$OUT/tc/.extracted"
fi

archive=$OUT/ch32v003-$SDK_COMMIT.tar.gz
if [ ! -f "$archive" ]; then
    curl -fsSL -o "$archive.part" "https://github.com/openwch/ch32v003/archive/$SDK_COMMIT.tar.gz"
    mv -- "$archive.part" "$archive"
fi
echo "$SDK_SHA  $archive" | sha256sum -c --quiet -
if [ ! -e "$OUT/sdk/.extracted" ]; then
    root=ch32v003-$SDK_COMMIT/EVT/EXAM
    tar -xzf "$archive" -C "$OUT/sdk" --strip-components=3 "$root/SRC"
    mkdir -p "$OUT/sdk/User"
    tar -xzf "$archive" -C "$OUT/sdk/User" --strip-components=6 "$root/GPIO/GPIO_Toggle/User"
    touch "$OUT/sdk/.extracted"
fi

# WCH's V1.6 Link.ld with the image's placement: the application at 0x2000 above the bootloader, and the
# version header at offset 0x200 after the vector table.
sed -e 's/ORIGIN = 0x00000000, LENGTH = 16K/ORIGIN = 0x00002000, LENGTH = 7K/' \
    -e '/KEEP(\*(SORT_NONE(\.init)))/{n;s/$/\n      . = 0x200;\n      KEEP(*(.app_header))/}' \
    "$OUT/sdk/SRC/Ld/Link.ld" > "$OUT/build/Link.ld"
grep -q 'ORIGIN = 0x00002000, LENGTH = 7K' "$OUT/build/Link.ld"
grep -q 'KEEP(\*(\.app_header))' "$OUT/build/Link.ld"

podman run --rm --network none --memory 1g -v "$OUT/tc:/tc:ro" -v "$OUT/sdk:/sdk:ro" -v "$here:/src:ro" \
    -v "$OUT/build:/out" "$IMAGE" bash /src/build.sh --compile
rc=0
cmp -- "$OUT/build/bet0.bin" "$stock" || rc=$?
if [ "$rc" -eq 1 ]; then differs "$OUT/build/bet0.bin" "$stock" "$OUT/build/bet0.map"; fi
exit "$rc"
