#!/bin/bash
# rfd0's per-function differential (fn_diff.c, qemu-arm-static) of the given C files, built as build.sh builds them
# (firmware/rfid/cflags.sh; <O level> must be theirs) at 0x08100000, every other symbol at stock's address (functions
# with the Thumb bit, data from rfd0_data.tsv as is); each mutant must be caught; one crashing the harness is neither.
# usage: tests/firmware/fn_diff/fn_diff.sh <new out dir> <O level> <mutants file or -> <c file>... -- <function>...
set -euo pipefail
cd "$(dirname "$0")/../../.."
. firmware/rfid/cflags.sh
out=${1:?usage: fn_diff.sh <new out dir> <O level> <mutants file or -> <c file>... -- <function>...}
level=$2
mutants=$3
shift 3
srcs=()
while [ $# -gt 0 ] && [ "$1" != -- ]; do
  srcs+=("$1")
  shift
done
[ $# -gt 1 ] || { echo "no -- <function>..." >&2; exit 2; }
shift
want=("$@")
for s in "${srcs[@]}"; do
  rfd0_cflags firmware/rfid/include "$(basename "$s")"
  for f in "${cflags[@]}"; do [[ $f != -O* ]] || lv=$f; done
  [ "$lv" = "-O$level" ] || { echo "build.sh builds $s at $lv, not -O$level" >&2; exit 2; }
done
. tests/harness/rootfs.sh
img=$ROOTFS/usr/share/klipper/fw/F008/rfid/rfd0_010_G21-rfd0_000_010.bin
sum=23eeaa282f70afebfe1a1f88d990276e324fad0c4fdc29fe082c6a6809dd43ca
[ "$(sha256sum < "$img" | cut -c1-64)" = "$sum" ] || { echo "$img is not the RFID image of 1.1.7.0 and 1.1.8.0" >&2; exit 2; }
[ ! -e "$out" ] || { echo "$out exists" >&2; exit 2; }
mkdir -p "$out"
out=$(realpath "$out")
clang --version | head -1
tables=(firmware/rfid/functions.tsv firmware/rfid/functions_printf.tsv firmware/rfid/drivers.tsv)
data=tests/firmware/fn_diff/rfd0_data.tsv

build() {
  local dir=$1 objs=() pins=() s o name addr
  shift
  mkdir -p "$dir"
  for s in "$@"; do
    o=$dir/$(basename "${s%.c}").o
    rfd0_cflags firmware/rfid/include "$(basename "$s")"
    clang "${cflags[@]}" -c -o "$o" "$s"
    objs+=("$o")
  done
  while read -r name; do
    addr=$(awk -F'\t' -v n="$name" '$1 == n {print $2; exit}' "${tables[@]}")
    if [ -n "$addr" ]; then
      addr=$((addr | 1))
    else
      addr=$(awk -F'\t' -v n="$name" '$1 == n {print $2; exit}' "$data")
      [ -n "$addr" ] || { echo "no stock address for $name" >&2; return 2; }
    fi
    pins+=("--defsym=$name=$(printf '%#x' $((addr)))")
  done < <(comm -23 <(llvm-nm -u "${objs[@]}" | awk '$1 == "U" {print $2}' | sort -u) \
    <(llvm-nm --defined-only "${objs[@]}" | awk 'NF == 3 {print $3}' | sort -u))
  ld.lld -T tests/firmware/fn_diff/ours.ld "${pins[@]}" "${objs[@]}" -o "$dir/ours.elf"
  llvm-objcopy -O binary "$dir/ours.elf" "$dir/ours.bin"
  llvm-nm --defined-only "$dir/ours.elf" | awk '$2 == "T" {print $3 "=0x" $1}' > "$dir/ours.syms"
}

run() {
  local dir=$1 args=() f line
  shift
  for f in "$@"; do
    line=$(awk -F= -v n="$f" '$1 == n' "$dir/ours.syms")
    [ -n "$line" ] || { echo "ours has no $f" >&2; return 2; }
    args+=("$line")
  done
  echo "bound: qemu-arm-static fn_diff, timeout 120 s"
  timeout 120 qemu-arm-static "$out/fn_diff" "$img" "$dir/ours.bin" "${args[@]}" < /dev/null > "$dir/result.txt" 2>&1 \
    && rc=0 || rc=$?
}

build "$out/ours" "${srcs[@]}"
# The differential tests what the image runs: each object here equals build.sh's of the same tree, byte for byte.
bash firmware/rfid/build.sh "$out/build" "$img" > "$out/build.txt"
for s in "${srcs[@]}"; do
  o=$(basename "${s%.c}").o
  cmp -s "$out/ours/$o" "$out/build/$o" || { echo "$o builds otherwise than build.sh's" >&2; exit 2; }
done
echo "build: ${#srcs[@]} objects equal to build.sh's"
# K2_FN_DIFF_BUILD_ONLY=1 stops here: fn_diff_selftest.sh checks the build and the guard without the differential.
[ -z "${K2_FN_DIFF_BUILD_ONLY:-}" ] || exit 0
echo "bound: harness build in podman, timeout 300 s"
timeout 300 podman run --rm --arch arm --network none --memory 1g -v "$PWD/tests/firmware/fn_diff:/src:ro" \
  -v "$out:/w" localhost/k2-chelper-buster gcc-8 -static -O1 -std=gnu11 -Wall -Wextra -Werror -o /w/fn_diff \
  /src/fn_diff.c /src/rfd0.c
run "$out/ours" "${want[@]}"
diff_rc=$rc
cat "$out/ours/result.txt"
echo "differential exit $diff_rc"
caught=0
crashed=0
total=0
if [ "$mutants" != - ]; then
  while IFS='|' read -r fn file old new; do
    case $fn in '' | '#'*) continue ;; esac
    case " ${want[*]} " in
      *" $fn "*) ;;
      *) echo "mutant line for $fn skipped: not compared in this run"; continue ;;
    esac
    total=$((total + 1))
    dir=$out/mutant$total
    mkdir -p "$dir/src"
    msrcs=()
    for s in "${srcs[@]}"; do
      if [ "$s" = "$file" ]; then
        python3 -I - "$s" "$dir/src/$(basename "$s")" "$old" "$new" <<'PY'
import sys
from pathlib import Path
src, dst, old, new = sys.argv[1:5]
text = Path(src).read_text()
if text.count(old) != 1:
    sys.exit(f'{src}: {old!r} occurs {text.count(old)} times')
Path(dst).write_text(text.replace(old, new))
PY
        msrcs+=("$dir/src/$(basename "$s")")
      else
        msrcs+=("$s")
      fi
    done
    build "$dir" "${msrcs[@]}"
    run "$dir" "$fn"
    n=$(grep -c "^MISMATCH $fn " "$dir/result.txt" || true)
    if [ "$rc" = 1 ] && [ "$n" -gt 0 ]; then
      verdict=caught
      caught=$((caught + 1))
    elif [ "$rc" = 0 ]; then
      verdict=SURVIVED
    else
      verdict="crashed (exit $rc)"
      crashed=$((crashed + 1))
    fi
    echo "mutant $total $fn ($old -> $new): exit $rc, MISMATCH lines $n, $verdict"
  done < "$mutants"
  echo "mutants caught $caught/$total, crashed $crashed"
fi
if [ "$diff_rc" = 0 ] && [ "$caught" = "$total" ]; then
  echo "RESULT pass"
  exit 0
fi
echo "RESULT fail"
exit 1
