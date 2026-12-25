#!/bin/bash
# The CFS boards' per-function differential (call_diff.c under $K2_QEMU with the plugin $K2_INSN_CAP), cfs0's or cfs6's:
# ours from the C files given at 0x08100000, every other symbol at stock's address from the row files -t names (nothing
# is read by default), or the stock image itself (identity, coverage); the rows' spec columns drive the cases. Mutants
# from a file or auto (a return at each entry, each branch inverted, in ours' static helpers too: helper_calls.py). C
# runs also compare constants (const_check.py); -C turns that off, for the selftest's own tables only.
# usage: tests/firmware/fn_diff/cfs0.sh [-b cfs0|cfs6] [-C] [-m LO-HI[:fill]] [-t table]... [-I include dir]... <new out dir> <0|1|2|s|z|identity|coverage> <mutants file|auto|-> [c file]... -- <function>...
set -euo pipefail
cd "$(dirname "$0")/../../.."
usage='usage: cfs0.sh [-b cfs0|cfs6] [-C] [-m LO-HI[:fill]] [-t table]... [-I include dir]... <new out dir> <0|1|2|s|z|identity|coverage> <mutants file|auto|-> [c file]... -- <function>...'
board=cfs0
noconst=
mask=
tables=()
incs=()
while getopts b:Cm:t:I: opt; do
  case $opt in
    b) board=$OPTARG ;;
    C) noconst=1 ;;
    m) mask=$OPTARG ;;
    t) tables+=("$OPTARG") ;;
    I) incs+=(-I "$OPTARG") ;;
    *) echo "$usage" >&2; exit 2 ;;
  esac
done
shift $((OPTIND - 1))
# Each board: its 1.1.8.0 image, that image's sum, its link base and its source; tests/firmware/fn_diff/<board>.c holds its call_diff table.
# own: the only level constants are judged at, the z build taken for the image's flags, not a decoded stock level.
case $board in
  cfs0) fw=cfs0_050_G32-cfs0_000_153.bin sum=5b076563f474da1e8741ee88a9b019c2dcb1b7de6c1c651f201f1be61c345dea base=0x08003000
    own=z srcdir=firmware/cfs/src ;;
  cfs6) fw=cfs6_100_G31-cfs6_236_000.bin sum=3964c5ce8cb1f2849d4ffe9eb8239ca5ec01fc62fd113543a5d1b8b3d957b7a0 base=0x08004000
    own=z srcdir=firmware/cfs_pro/src ;;
  *) echo "unknown board $board" >&2; exit 2 ;;
esac
[ $# -ge 5 ] || { echo "$usage" >&2; exit 2; }
out=$1 level=$2 mutants=$3
shift 3
srcs=()
while [ $# -gt 0 ] && [ "$1" != -- ]; do
  srcs+=("$1")
  shift
done
[ $# -gt 1 ] || { echo "$usage" >&2; exit 2; }
shift
want=("$@")
case $level in
  0 | 1 | 2 | s | z) [ ${#srcs[@]} -gt 0 ] || { echo "-O$level needs c files" >&2; exit 2; } ;;
  identity | coverage) [ ${#srcs[@]} -eq 0 ] || { echo "$level takes no c file" >&2; exit 2; } ;;
  *) echo "$usage" >&2; exit 2 ;;
esac
[ "$level" != coverage ] || [ "$mutants" = - ] || { echo "coverage takes no mutants" >&2; exit 2; }
[ "$mutants" != auto ] || arm-none-eabi-objdump --version > /dev/null 2>&1 ||
  { echo "auto mutants list branches with arm-none-eabi-objdump, which does not run here" >&2; exit 2; }
[ ${#tables[@]} -gt 0 ] || { echo "no row file: name each one with -t" >&2; exit 2; }
[ -f "${K2_QEMU:-}" ] && [ -x "$K2_QEMU" ] && [ -f "${K2_INSN_CAP:-}" ] && [ -r "$K2_INSN_CAP" ] ||
  { echo "K2_QEMU (a qemu-arm built with plugins) and K2_INSN_CAP (insn_cap.so) must name usable files" >&2; exit 2; }
# cflags.txt of the board's source, as firmware/motor's: '<C path relative to src> <flags>' for a file built with its own
# flags. Looked up once per C file given, by position, so a mutant's renamed copy keeps its file's flags.
cflags=()
cf=$srcdir/cflags.txt
if [ ${#srcs[@]} -gt 0 ] && [ -f "$cf" ]; then
  twice=$(awk 'NF {print $1}' "$cf" | LC_ALL=C sort | uniq -d | head -n 1)
  [ -z "$twice" ] || { echo "$cf: $twice listed twice" >&2; exit 2; }
fi
for s in "${srcs[@]}"; do
  x=
  [ ! -f "$cf" ] || x=$(awk -v u="$(realpath -m --relative-to="$srcdir" -- "$s")" \
    '$1 == u {$1 = ""; sub(/^ +/, ""); print}' "$cf")
  cflags+=("$x")
  [ -z "$x" ] || echo "cflags $s: $x"
done
if [ -n "$noconst" ]; then
  for t in "${tables[@]}"; do
    [[ $t == tests/firmware/fn_diff/cfs0_selftest*.tsv && ${t#tests/firmware/fn_diff/} != */* ]] ||
      { echo "-C: $t is not one of the selftest's own tables (tests/firmware/fn_diff/cfs0_selftest*.tsv)" >&2; exit 2; }
  done
  [ -z "$mask" ] || { echo "-C with -m is refused" >&2; exit 2; }
  echo "CONST off (-C): constants not compared"
  trap 'echo "CONST off (-C): constants not compared"' EXIT
fi
. tests/harness/rootfs.sh
img=$ROOTFS/usr/share/klipper/fw/cfs/$fw
[ "$(sha256sum < "$img" | cut -c1-64)" = "$sum" ] || { echo "$img is not the 1.1.8.0 $board image" >&2; exit 2; }
[ ! -e "$out" ] || { echo "$out exists" >&2; exit 2; }
mkdir -p "$out"
out=$(realpath "$out")
ours_base=0x08100000
delta=$((ours_base - base))
image_end=$((base + $(stat -c %s "$img")))
# -m LO-HI[:fill]: that inclusive range zeroed, or with :fill byte i set to (i + 1) mod 256, so a read 1 to 255 bytes
# off gets another byte (any wrong offset in the 48-byte key), in a copy of the image every run loads, stock's and
# identity's ours, so no byte of it can reach a record; named when the run starts and when it ends, whatever the exit.
if [ -n "$mask" ]; then
  arg=$mask how=zeroed src=/dev/zero
  [ "${mask%:fill}" = "$mask" ] || { mask=${mask%:fill} how=filled src=$out/mask_fill.bin; }
  lo=${mask%%-*} hi=${mask#*-}
  [[ $lo =~ ^0x[0-9a-fA-F]+$ && $hi =~ ^0x[0-9a-fA-F]+$ ]] && ((base <= lo && lo <= hi && hi < image_end)) ||
    { echo "-m $arg: not LO-HI in hex inside the image" >&2; exit 2; }
  n=$((hi - lo + 1))
  if [ "$how" = filled ]; then
    for ((i = 1; i <= n; i++)); do
      printf -v x '%02x' $((i & 255))
      printf '%b' "\\x$x"
    done > "$src"
  fi
  cp "$img" "$out/stock.bin"
  dd if="$src" of="$out/stock.bin" bs=1 seek=$((lo - base)) count="$n" conv=notrunc status=none
  cmp -s -n "$n" -i "$((lo - base)):0" "$out/stock.bin" "$src" && cmp -s -n "$((lo - base))" "$img" "$out/stock.bin" &&
    cmp -s -i "$((hi - base + 1))" "$img" "$out/stock.bin" ||
    { echo "-m $arg: the copy is not the image with that range $how" >&2; exit 2; }
  img=$out/stock.bin
  # Built once: the auto mutant loop below reads its patches into $mask.
  mask_line="MASK $mask $how in both images ($n bytes)"
  echo "$mask_line"
  trap 'echo "$mask_line"' EXIT
fi
identity=
[ "$level" != identity ] && [ "$level" != coverage ] || identity=1
# Stock code under random inputs can jump anywhere, the harness's own syscall wrappers included: it runs with the
# host read-only, a private /tmp, and no network or other process in reach.
sandbox=(bwrap --unshare-all --die-with-parent --new-session --ro-bind / / --dev /dev --proc /proc --tmpfs /tmp)
# The flags firmware/cfs's image build shares (one per line), compiled at the z level: its objects are the lanes'.
mapfile -t flags < tests/firmware/fn_diff/cfs_flags.txt
flags+=("-O$level" "${incs[@]}")

for t in "${tables[@]}"; do
  tail -n +2 "$t"
done > "$out/rows.tsv"
dups=$(cut -f1 "$out/rows.tsv" | sort | uniq -d | tr '\n' ' ')
[ -z "$dups" ] || { echo "names in more than one row: $dups" >&2; exit 2; }
# A case set NAME#SET is a row of its own on NAME's code: NAME's row must exist at the same stock address.
sets=$(awk -F'\t' 'NR == FNR {addr[$1] = $2; next}
  (h = index($1, "#")) {b = substr($1, 1, h - 1)
    if (index(substr($1, h + 1), "#")) print $1 ": more than one #"
    else if (!(b in addr)) print $1 ": no row " b
    else if (strtonum(addr[b]) != strtonum($2)) print $1 ": at " $2 ", not at " b "'"'"'s " addr[b]}' \
  "$out/rows.tsv" "$out/rows.tsv")
[ -z "$sets" ] || { echo "$sets" >&2; exit 2; }

field() {
  awk -F'\t' -v n="$1" -v c="$2" '$1 == n {print $c; exit}' "$out/rows.tsv"
}

ours_of() {
  awk -F= -v n="$1" '$1 == n {print $2; exit}' "$2/ours.syms"
}

echo "bound: harness build in podman, timeout 300 s"
# -fno-pie: code that runs while the harness's memory is sealed no-access reads no GOT (buster's gcc-8 defaults to pie);
# 0x9e830000: no image word and no fill value lies within 1 MiB of call_diff or its run region (layout_scan.py)
cc=(localhost/k2-chelper-buster gcc-8 -static -fno-pie "-Wl,-Ttext-segment=0x9e830000" -O1 -std=gnu11 -Wall
  -Wextra -Werror)
# With K2_BUILD_KEEP a folder, the build stays there by its command and sources: a container per change, not per run.
sources=$({ printf '%s\n' "${cc[@]}"; cat tests/firmware/fn_diff/*.[ch]; } | sha256sum | cut -c1-32)
kept=${K2_BUILD_KEEP:+$K2_BUILD_KEEP/$board.$sources}
if [ -n "$kept" ] && [ -x "$kept" ]; then
  cp -- "$kept" "$out/call_diff"
else
  timeout 300 podman run --rm --arch arm --network none --memory 1g -v "$PWD/tests/firmware/fn_diff:/src:ro" -v "$out:/w" \
    "${cc[@]}" -o /w/call_diff /src/call_diff.c /src/sha256.c "/src/$board.c"
  [ -z "$kept" ] || { cp -- "$out/call_diff" "$kept.$$" && mv -- "$kept.$$" "$kept"; }
fi
# qemu exits 1 when it refuses a plugin, as call_diff does on a mismatch: only call_diff's usage exit proves the load.
echo "bound: insn_cap load probe, timeout 30 s"
probe=$(timeout 30 "$K2_QEMU" -plugin "$K2_INSN_CAP" "$out/call_diff" < /dev/null 2>&1) && prc=0 || prc=$?
[ "$prc" = 2 ] && [[ $probe == "usage: call_diff "* ]] ||
  { printf 'insn_cap did not load (exit %s): %s\n' "$prc" "$probe" >&2; exit 2; }

# The map call_diff compares stored addresses by: each function, and each data object in the image (marked d, kept
# exact), that ours defines and a row names, at its address in stock and in ours. RAM data stays out: a map hit skips
# a pointer's bytes.
map() {
  awk -F'\t' -v lo=$((base)) -v hi="$image_end" '
    NR == FNR {
      a = strtonum($2)
      if ($6 != "data")
        stock[$1] = $2
      else if (a >= lo && a < hi) {
        stock[$1] = $2
        kind[$1] = "\td"
      }
      next
    }
    {i = index($0, "="); name = substr($0, 1, i - 1)
      if (name in stock) print stock[name] "\t" substr($0, i + 1) kind[name]}' "$out/rows.tsv" "$1/ours.syms" \
    > "$1/map.tsv"
}

in_image() {
  (($1 >= base && $1 < image_end))
}

build() {
  local dir=$1 objs=() pins=() s o name addr ram x i=0
  shift
  mkdir -p "$dir"
  if [ "$level" = identity ] || [ "$level" = coverage ]; then
    cp "$img" "$dir/ours.bin"
    while IFS=$'\t' read -r name addr _ _ _ args _; do
      [ "${name%%#*}" = "$name" ] || continue
      [ "$args" != data ] || in_image "$addr" || continue
      printf '%s=%#x\n' "$name" $((addr + delta))
    done < "$out/rows.tsv" > "$dir/ours.syms"
    map "$dir" || return 2
    return 0
  fi
  for s in "$@"; do
    # the board's files keep their folder in the object's name: motor.c, rfid.c and others are there twice
    case $s in "$srcdir"/*) o=${s#"$srcdir"/} ;; *) o=$(basename "$s") ;; esac
    o=${o%.c} o=$dir/${o//\//_}.o
    read -ra x <<< "${cflags[i]}"
    i=$((i + 1))
    clang "${flags[@]}" "${x[@]}" -c -o "$o" "$s" || return 2
    objs+=("$o")
  done
  while read -r name; do
    addr=$(field "$name" 2)
    [ -n "$addr" ] || { echo "no row for $name, which ours uses" >&2; return 2; }
    [ "$(field "$name" 6)" = data ] || addr=$((addr | 1))
    pins+=("--defsym=$name=$(printf '%#x' $((addr)))")
  done < <(comm -23 <(llvm-nm -u "${objs[@]}" | awk '$1 == "U" {print $2}' | sort -u) \
    <(llvm-nm --defined-only "${objs[@]}" | awk 'NF == 3 {print $3}' | sort -u))
  ld.lld -T tests/firmware/fn_diff/ours.ld "${pins[@]}" "${objs[@]}" -o "$dir/ours.elf" || return 2
  ram=$(llvm-nm --defined-only "$dir/ours.elf" | awk '$2 ~ /^[bBdDcC]$/ {print $3}' | tr '\n' ' ')
  [ -z "$ram" ] || { echo "ours defines RAM data ($ram): give each a data row, define it outside the files compared" >&2; return 2; }
  llvm-objcopy -O binary "$dir/ours.elf" "$dir/ours.bin" || return 2
  llvm-nm --defined-only "$dir/ours.elf" | awk '$2 ~ /^[TtRr]$/ {print $3 "=0x" $1}' > "$dir/ours.syms"
  llvm-nm -S --defined-only "$dir/ours.elf" > "$dir/ours.sizes"
  map "$dir" || return 2
  printf '%s\n' "${objs[@]}" > "$dir/objs.list"
}

# A fill's target and a stub's callee may be a row's name: the address of its row, a callee's ours entry beside it.
resolve_fill() {
  local item=$1 op rest target
  op=${item%%@*}
  rest=${item#*@}
  target=${rest%%[+=:]*}
  rest=${rest#"$target"}
  if [[ $target != [0-9]* ]]; then
    target=$(field "$target" 2)
    [ -n "$target" ] || { echo "fill $item: no row for its target" >&2; return 2; }
  fi
  printf '%s@%s%s' "$op" "$target" "$rest"
}

resolve_stub() {
  local item=$1 dir=$2 callee rest stock ours=0 size
  callee=${item%%:*}
  rest=${item#"$callee"}
  if [[ $callee == [0-9]* ]]; then
    stock=$callee
  else
    stock=$(field "$callee" 2)
    size=$(field "$callee" 3)
    [ -n "$stock" ] && [ "$(field "$callee" 6)" != data ] || { echo "stub $item: no function row for $callee" >&2; return 2; }
    [ $((size)) -ge 8 ] || { echo "stub $item: $callee is $size bytes, its trap needs 8" >&2; return 2; }
    ours=$(ours_of "$callee" "$dir")
  fi
  [ "$level" != identity ] && [ "$level" != coverage ] || ours=$((stock + delta))
  if [ $((${ours:-0})) -ne 0 ]; then
    printf '%#x@%#x%s' $((stock)) $((ours)) "$rest"
  else
    printf '%#x%s' $((stock)) "$rest"
  fi
}

spec() {
  local dir=$1 name row stock args ret fills stubs ours item items f s
  shift
  for name in "$@"; do
    row=$(awk -F'\t' -v n="$name" '$1 == n' "$out/rows.tsv")
    [ -n "$row" ] || { echo "no row for $name" >&2; return 2; }
    IFS=$'\t' read -r _ stock _ _ _ args ret fills stubs <<< "$row"
    [ -n "$stubs" ] && [ "$args" != data ] || { echo "$name: a data row, or no spec columns" >&2; return 2; }
    ours=$(ours_of "${name%%#*}" "$dir")
    [ -n "$ours" ] || { echo "ours has no ${name%%#*}" >&2; return 2; }
    f=-
    if [ "$fills" != - ]; then
      f=
      read -r -a items <<< "$fills"
      for item in "${items[@]}"; do
        f+="${f:+ }$(resolve_fill "$item")" || return 2
      done
    fi
    s=-
    if [ "$stubs" != - ]; then
      s=
      read -r -a items <<< "$stubs"
      for item in "${items[@]}"; do
        s+="${s:+ }$(resolve_stub "$item" "$dir")" || return 2
      done
    fi
    printf '%s\t%#x\t%#x\t%s\t%s\t%s\t%s\n' "$name" $((stock)) $((ours)) "$args" "$ret" "$f" "$s"
  done > "$dir/spec.tsv"
}

run() {
  local dir=$1 bound=3600 objs=() c
  shift
  spec "$dir" "$@" || { rc=2; return 0; }
  echo "bound: call_diff under qemu-arm with insn_cap in bwrap, timeout $bound s"
  timeout "$bound" "${sandbox[@]}" "$K2_QEMU" -plugin "$K2_INSN_CAP" "$out/call_diff" "$img" "$dir/ours.bin" \
    "$dir/spec.tsv" --map "$dir/map.tsv" ${identity:+--identity} ${first:+--first-mismatch} < /dev/null \
    > "$dir/result.txt" 2>&1 && rc=0 || rc=$?
  [ "$rc" != 124 ] || { echo "call_diff passed its real-time net, timeout $bound s" >> "$dir/result.txt"; rc=2; }
  [ -z "$noconst" ] && [ -f "$dir/objs.list" ] || return 0
  if [ "$level" != "$own" ]; then
    echo "CONST not judged at -O$level: $board's constants are judged at -O$own" >> "$dir/result.txt"
    return 0
  fi
  mapfile -t objs < "$dir/objs.list"
  echo "bound: const_check.py, timeout 120 s"
  timeout 120 python3 -I tests/firmware/fn_diff/const_check.py "$img" "$base" "$out/rows.tsv" "${objs[@]}" -- "$@" \
    >> "$dir/result.txt" 2>&1 && c=0 || c=$?
  case $c in
    0) ;;
    1) [ "$rc" != 0 ] || rc=1 ;;
    *) rc=2 ;;
  esac
}

# first_number FILE SCRIPT: the first number sed -n SCRIPT prints, 0 when it prints none.
first_number() {
  local v
  v=$(sed -n "$2" "$1" | head -n 1)
  echo "${v:-0}"
}

# verdict DIR ROW...: over the rows a mutant was judged on, rc 1 is caught by a mismatch other than ours alone hanging
# (a MISMATCH line, or call_diff's count past its BUDGET line's), killed by non-termination when ours alone hanging is
# all it did, 0 survived, anything else crashed (neither).
verdict() {
  local dir=$1 n=0 hl=0 m=0 h=0 r
  shift
  for r in "$@"; do
    n=$((n + $(grep -c "^MISMATCH $r " "$dir/result.txt" || true)))
    hl=$((hl + $(grep -c "^MISMATCH $r .*, ours hung (signal " "$dir/result.txt" || true)))
    m=$((m + $(first_number "$dir/result.txt" "s/^function $r stock .* mismatches \([0-9]*\) .*/\1/p")))
    h=$((h + $(first_number "$dir/result.txt" "s/^BUDGET $r: .*, mismatches where only ours hung \([0-9]*\)\$/\1/p")))
  done
  if [ "$rc" = 1 ] && { [ $((n - hl)) -gt 0 ] || [ $((m - h)) -gt 0 ]; }; then
    echo caught
  elif [ "$rc" = 1 ] && [ "$h" -gt 0 ]; then
    echo "killed by non-termination"
  elif [ "$rc" = 0 ]; then
    echo SURVIVED
  else
    echo "crashed (exit $rc)"
  fi
}

xor_byte() {
  local b
  b=$(od -An -tu1 -j "$2" -N1 "$1" | tr -d ' ')
  printf '%b' "\\$(printf '%03o' $((b ^ $3)))" | dd of="$1" bs=1 seek="$2" conv=notrunc status=none
}

first=
build "$out/ours" "${srcs[@]}"
if [ "$level" = coverage ]; then
  cov_rc=0
  for fn in "${want[@]}"; do
    dir=$out/cov_$fn
    mkdir -p "$dir"
    cp "$out/ours/ours.bin" "$out/ours/ours.syms" "$out/ours/map.tsv" "$dir/"
    spec "$dir" "$fn"
    stock=$(field "$fn" 2)
    size=$(field "$fn" 3)
    echo "bound: coverage run of $fn under qemu-arm with insn_cap in bwrap, timeout 120 s"
    timeout 120 "${sandbox[@]}" --bind "$dir" "$dir" "$K2_QEMU" -plugin "$K2_INSN_CAP" -d in_asm \
      -dfilter "$stock+$size" \
      -D "$dir/in_asm.log" "$out/call_diff" "$img" "$dir/ours.bin" "$dir/spec.tsv" --map "$dir/map.tsv" --identity \
      < /dev/null \
      > "$dir/result.txt" 2>&1 \
      && rc=0 || rc=$?
    grep -E '^(function|MISMATCH)' "$dir/result.txt" || true
    echo "bound: coverage.py, timeout 60 s"
    timeout 60 python3 -I tests/firmware/fn_diff/coverage.py "$fn" "$img" "$base" "$stock" "$size" "$dir/in_asm.log" \
      || cov_rc=1
    [ "$rc" = 0 ] || cov_rc=1
  done
  echo "coverage exit $cov_rc"
  exit "$cov_rc"
fi
run "$out/ours" "${want[@]}"
diff_rc=$rc
[ "$diff_rc" != 2 ] || { cat "$out/ours/result.txt"; echo "differential exit 2"; echo "RESULT refused"; exit 2; }
cat "$out/ours/result.txt"
echo "differential exit $diff_rc"
caught=0
killed=0
crashed=0
total=0
first=1
# Mutants belong to a base function and are judged over its rows in this run: the base and its case sets.
bases=()
for fn in "${want[@]}"; do
  case " ${bases[*]} " in *" ${fn%%#*} "*) ;; *) bases+=("${fn%%#*}") ;; esac
done
rows_of() {
  local r
  for r in "${want[@]}"; do
    [ "${r%%#*}" != "$1" ] || printf '%s\n' "$r"
  done
}
# mutate NAME ADDR SIZE ROW...: a return at the function's entry and each of its branches inverted, one at a time, each
# judged over the rows.
mutate() {
  local fn=$1 a=$2 size=$3 listing lst insns branches brc lrc at enc mn p off mask dir v patches
  shift 3
  if [ "$level" = identity ]; then
    listing=(arm-none-eabi-objdump -D -b binary -m arm -M force-thumb "--adjust-vma=$ours_base" "$out/ours/ours.bin")
  else
    listing=(arm-none-eabi-objdump -d "$out/ours/ours.elf")
  fi
  patches=("$a 0 entry")
  # A listing failed or not read, taken as no branch, would leave the entry mutant alone and pass: both refuse.
  lrc=0
  lst=$("${listing[@]}" "--start-address=$a" "--stop-address=$((a + size))") || lrc=$?
  [ "$lrc" = 0 ] || { echo "$fn: arm-none-eabi-objdump exit $lrc, no branch listing"; echo "RESULT refused"; exit 2; }
  insns=$(awk -F'\t' 'NF >= 3 && $1 ~ /^ *[0-9a-f]+:$/ {gsub(/ /, "", $1); print $1 "\t" $2 "\t" $3}' <<< "$lst")
  [ -n "$insns" ] || { echo "$fn: no instruction read in the objdump listing"; echo "RESULT refused"; exit 2; }
  brc=0
  branches=$(grep -E "$bpat" <<< "$insns") || brc=$?
  [ "$brc" -le 1 ] || { echo "$fn: the branch filter exit $brc"; echo "RESULT refused"; exit 2; }
  while IFS=$'\t' read -r at enc mn _; do
    [ -n "$at" ] || continue
    at=$((0x${at%:}))
    enc=${enc// /}
    case $mn in
      b[a-z][a-z] | b[a-z][a-z].n) [ "${#enc}" = 4 ] && patches+=("$at 1 1 $mn") ;;
      b[a-z][a-z].w) [ "${#enc}" = 8 ] && patches+=("$at 0 64 $mn") ;;
      cbz | cbnz) patches+=("$at 1 8 $mn") ;;
      # the condition's low bit, and the mask bit of every further instruction, which is relative to it
      it | it[te] | it[te][te] | it[te][te][te])
        [ "${enc:2:1}" != e ] && patches+=("$at 0 $((32 - (16 >> (${#mn} - 2)))) $mn") ;;
    esac
  done <<< "$branches"
  for p in "${patches[@]}"; do
    read -r at off mask mn <<< "$p"
    total=$((total + 1))
    dir=$out/mutant$total
    mkdir -p "$dir"
    cp "$out/ours/ours.bin" "$out/ours/ours.syms" "$out/ours/map.tsv" "$dir/"
    if [ "$mask" = entry ]; then
      printf '\x70\x47' | dd of="$dir/ours.bin" bs=1 seek=$((at - ours_base)) conv=notrunc status=none
      mn="bx lr at entry"
    else
      xor_byte "$dir/ours.bin" $((at - ours_base + off)) "$mask"
    fi
    run "$dir" "$@"
    v=$(verdict "$dir" "$@")
    case $v in
      caught) caught=$((caught + 1)) ;;
      "killed by non-termination") killed=$((killed + 1)) ;;
      SURVIVED) survived+=("$fn@$(printf '%#x' "$at")") ;;
      *) crashed=$((crashed + 1)) ;;
    esac
    echo "mutant $total $fn $(printf '%#x' "$at") ($mn): exit $rc, $v"
  done
}
if [ "$mutants" = auto ]; then
  survived=()
  bpat=$'\t(b(eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le)(\\.[nw])?|cbn?z|it[te]{0,3})$'
  for fn in "${bases[@]}"; do
    mapfile -t group < <(rows_of "$fn")
    if [ "$level" = identity ]; then
      size=$(field "$fn" 3)
    else
      size=0x$(awk -v n="$fn" '$4 == n {print $2; exit}' "$out/ours/ours.sizes")
    fi
    mutate "$fn" $(($(ours_of "$fn" "$out/ours") & ~1)) "$size" "${group[@]}"
  done
  # Ours' static helpers have no row: each is judged over the rows of every function of this run that reaches it.
  if [ "$level" != identity ]; then
    arm-none-eabi-objdump -d "$out/ours/ours.elf" > "$out/ours/ours.list" ||
      { echo "arm-none-eabi-objdump exit $?, no listing of ours"; echo "RESULT refused"; exit 2; }
    python3 -I tests/firmware/fn_diff/helper_calls.py "$out/ours/ours.list" "$out/ours/ours.sizes" "${bases[@]}" \
      > "$out/ours/helpers.list" || { echo "helper_calls.py exit $?"; echo "RESULT refused"; exit 2; }
    while read -r at size fn by; do
      group=()
      while read -r b; do mapfile -t -O "${#group[@]}" group < <(rows_of "$b"); done <<< "${by//,/$'\n'}"
      mutate "$fn" $((at)) "$size" "${group[@]}" < /dev/null
    done < "$out/ours/helpers.list"
  fi
  echo "mutants caught $caught/$total, crashed $crashed, survived: ${survived[*]:-none}"
  echo "mutants killed by non-termination $killed/$total"
elif [ "$mutants" != - ]; then
  while IFS='|' read -r fn file old new; do
    case $fn in '' | '#'*) continue ;; esac
    case " ${bases[*]} " in
      *" $fn "*) mapfile -t group < <(rows_of "$fn") ;;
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
    if build "$dir" "${msrcs[@]}"; then
      run "$dir" "${group[@]}"
      v=$(verdict "$dir" "${group[@]}")
    else
      v="build failed (neither)"
    fi
    case $v in
      caught) caught=$((caught + 1)) ;;
      "killed by non-termination") killed=$((killed + 1)) ;;
      SURVIVED) ;;
      *) crashed=$((crashed + 1)) ;;
    esac
    echo "mutant $total $fn ($old -> $new): $v"
  done < "$mutants"
  echo "mutants caught $caught/$total, crashed $crashed"
  echo "mutants killed by non-termination $killed/$total"
fi
if [ "$diff_rc" = 0 ] && [ $((caught + killed)) = "$total" ]; then
  echo "RESULT pass"
  exit 0
fi
echo "RESULT fail"
exit 1
