#!/bin/bash
# cfs0's RAM data rows: the given RAM-object C files built at -Oz, judged by const_check.py against stock's own
# __scatterload run under qemu (fn_diff --dump) and kept in ours/ in the census's layout; then ram_cover.py over the
# board's whole build. usage: tests/firmware/fn_diff/cfs0_ram.sh <new out dir> <c file>...
set -euo pipefail
cd "$(dirname "$0")/../../.."
[ $# -ge 2 ] || { echo "usage: cfs0_ram.sh <new out dir> <c file>..." >&2; exit 2; }
out=$(realpath -m "$1")
shift
[ ! -e "$out" ] || { echo "$out exists" >&2; exit 2; }
fw=cfs0_050_G32-cfs0_000_153.bin sum=5b076563f474da1e8741ee88a9b019c2dcb1b7de6c1c651f201f1be61c345dea base=0x08003000
. tests/harness/rootfs.sh
img=$ROOTFS/usr/share/klipper/fw/cfs/$fw
echo "$sum  $img" | sha256sum -c --quiet - || { echo "$img is not stock's $fw" >&2; exit 2; }
src=firmware/cfs/src
mkdir -p "$out/ours" "$out/build"
for t in firmware/cfs/functions.tsv firmware/cfs/functions_app_l3up.tsv firmware/cfs/functions_spl.tsv \
  firmware/cfs/functions_clib.tsv firmware/cfs/functions_des_fm15.tsv firmware/cfs/functions_segger_rtt.tsv \
  firmware/cfs/functions_aes.tsv; do
  tail -n +2 "$t"
done > "$out/rows.tsv"
target=(--target=thumbv7em-none-eabihf -mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
flags=("${target[@]}" -Oz -fno-builtin -fno-inline -std=c99 -fshort-enums -fshort-wchar -ffunction-sections
  -fdata-sections -Wall -Wextra -Werror -I firmware/cfs/include)
cflags_of() {  # cfs0.sh's lookup: the file's own flags in src/cflags.txt, by its path relative to src
  awk -v u="$(realpath -m --relative-to="$src" -- "$1")" '$1 == u {$1 = ""; sub(/^ +/, ""); print}' "$src/cflags.txt"
}
objs=()
for s in "$@"; do
  o=$(realpath -m --relative-to="$src" -- "${s%.c}")  # the folder stays in the name: there are two ram.c
  objs+=("$out/ours/${o//\//_}.o")
  read -ra x <<< "$(cflags_of "$s")"
  clang "${flags[@]}" "${x[@]}" -c -o "${objs[-1]}" "$s"
done
echo "bound: fn_diff build in podman, timeout 300 s"
timeout 300 podman run --rm --arch arm --network none --memory 1g -v "$PWD/tests/firmware/fn_diff:/src:ro" \
  -v "$out:/w" localhost/k2-chelper-buster gcc-8 -static -O1 -std=gnu11 -Wall -Wextra -Werror -o /w/fn_diff \
  /src/fn_diff.c /src/cfs0_fn.c
echo "bound: qemu-arm-static fn_diff --dump in bwrap, timeout 120 s"
timeout 120 bwrap --unshare-all --die-with-parent --new-session --ro-bind / / --dev /dev --proc /proc --tmpfs /tmp \
  --bind "$out" "$out" -- qemu-arm-static "$out/fn_diff" --dump "$out/ram.bin" "$img" __scatterload < /dev/null
echo "bound: const_check.py, timeout 120 s"
judge=0
timeout 120 python3 -I tests/firmware/fn_diff/const_check.py "$img" "$base" "$out/rows.tsv" --ram-dump "$out/ram.bin" \
  "${objs[@]}" -- | tee "$out/ours/result.txt" || judge=$?
mapfile -t cs < <(find "${src:?}" -name '*.c' | LC_ALL=C sort)
mapfile -t ss < <(find "${src:?}" \( -name '*.s' -o -name '*.S' \) | LC_ALL=C sort)
[ ${#cs[@]} -gt 0 ] || { echo "build: no C file in $src" >&2; exit 2; }
declare -A included=()
while IFS= read -r line; do
  inc=${line#*\"} inc=${inc%\"}
  included[$(realpath -m --relative-to=. -- "$(dirname "${line%%:*}")/$inc")]=1
done < <(grep -H -o -E '^#include "[^"]+\.c"' -- "${cs[@]}" || true)
built=()
for s in "${cs[@]}" "${ss[@]}"; do
  [ -z "${included[$s]:-}" ] || continue
  o=$out/build/${s#"$src"/} o=${o%.*}.o
  mkdir -p "$(dirname "$o")"
  if [[ $s == *.c ]]; then
    read -ra x <<< "$(cflags_of "$s")"
    clang "${flags[@]}" "${x[@]}" -c -o "$o" "$s" || { echo "build: $s does not compile" >&2; exit 2; }
  else
    clang "${target[@]}" -c -o "$o" "$s" || { echo "build: $s does not assemble" >&2; exit 2; }
  fi
  built+=("$o")
done
echo "build: ${#cs[@]} C files (${#included[@]} included by another) and ${#ss[@]} assembly files, ${#built[@]} built"
[ ${#built[@]} -gt 0 ] || { echo "build: nothing built" >&2; exit 2; }
cover=0
python3 -I tests/firmware/fn_diff/ram_cover.py "$out/rows.tsv" "$out/ours/result.txt" "${built[@]}" || cover=$?
exit $((judge > cover ? judge : cover))
