#!/bin/bash
# Self-test for build.sh (firmware/README.md): this tree builds stock's image, exit 0;
# copies with one change exit 1 naming their first difference, a constant in Proto_Init by its map section, the CRC's
# polynomial as the header alone; an image that is not stock's is refused, exit 3, with nothing built. Each build
# runs as RUNNER... bash build.sh into build.sh's OUT. GPLv3.
# usage: firmware/belt/build_selftest.sh TOOLCHAIN_TARBALL STOCK_BIN OUT [RUNNER...]; exit 0 every case passes, 1 not.
set -uo pipefail
[ $# -ge 3 ] || { echo "usage: $0 TOOLCHAIN_TARBALL STOCK_BIN OUT [RUNNER...]" >&2; exit 2; }
tarball=$(realpath -- "$1") && stock=$(realpath -- "$2") && out=$(realpath -m -- "$3") || exit 2
shift 3
runner=("$@")
here=$(cd -- "$(dirname -- "$0")" && pwd)
mkdir -p -- "$out" || exit 2
scratch=$(mktemp -d -- "$out/selftest.XXXXXX") || exit 2
trap 'rm -rf -- "${scratch:?}"' EXIT
failed=0

# check NAME WANT PATTERN IMAGE OUT [FILE SED]: a copy of this directory, SED applied to its FILE (which must change),
# built against IMAGE into OUT; it passes on exit WANT with PATTERN (a regex) in the output.
check() {
    local name=$1 want=$2 pattern=$3 image=$4 into=$5 file=${6:-} expr=${7:-} said rc=0
    if ! mkdir -- "$scratch/$name" || ! cp -r -- "$here/." "$scratch/$name/"; then
        echo "FAIL $name: no copy"
        failed=1
        return
    fi
    if [ -n "$file" ]; then
        sed -i -e "$expr" "$scratch/$name/$file"
        if cmp -s -- "$here/$file" "$scratch/$name/$file"; then
            echo "FAIL $name: '$expr' changes nothing in $file"
            failed=1
            return
        fi
    fi
    said=$("${runner[@]}" bash "$scratch/$name/build.sh" "$tarball" "$image" "$into" 2>&1) || rc=$?
    if [ "$rc" = "$want" ] && [[ $said =~ $pattern ]]; then
        echo "ok   $name: exit $rc${BASH_REMATCH[0]:+, ${BASH_REMATCH[0]}}"
    else
        echo "FAIL $name: exit $rc, want $want and /$pattern/; its last lines: $(tail -3 <<< "$said" | tr '\n' '|')"
        failed=1
    fi
}

past='past the header.s CRC and size'
check tree 0 '' "$stock" "$out"
at='offset 0x[0-9a-f]+, address 0x[0-9a-f]+'
check proto 1 "first difference $past: $at, in \.text\.Proto_Init \([^)]*belt_mdl\.o\)" \
    "$stock" "$out" belt_mdl.c 's/? 0x22 : 0x21;/? 0x22 : 0x23;/'
check crc 1 "no byte $past differs in the common length; ours 6560 bytes, stock.s 6560$" \
    "$stock" "$out" build.sh 's/c << 1 ^ 0x8005 : c << 1/c << 1 ^ 0x1021 : c << 1/'
cp -- "$stock" "$scratch/other.bin" && printf x >> "$scratch/other.bin"
check other 3 'is not stock.s bet0_023_C03-bet0_000_001\.bin' "$scratch/other.bin" "$scratch/other-out"
if [ -e "$scratch/other-out" ]; then echo "FAIL other: $scratch/other-out was made"; failed=1; fi
echo "selftest $([ "$failed" = 0 ] && echo pass || echo FAIL)"
exit "$failed"
