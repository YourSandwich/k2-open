#!/bin/bash
# call_diff's selftest on cfs0's and cfs6's stock images: each harness rule both ways, equal where it must be and its
# mutants, bad rows and wrong fixtures caught.
# usage: tests/firmware/fn_diff/cfs0_selftest.sh <new out dir>   (exit 0 pass, 1 fail)
set -uo pipefail
cd "$(dirname "$0")/../../.." || exit 1
out=${1:?usage: cfs0_selftest.sh <new out dir>}
[ ! -e "$out" ] || { echo "$out exists" >&2; exit 1; }
mkdir -p "$out" && out=$(cd "$out" && pwd) || exit 1
d=tests/firmware/fn_diff
. tests/harness/rootfs.sh
# copy TREE: this tool and what it reads, in a tree of its own
copy() { mkdir -p "$1/tests/firmware" "$1/tests/harness" && cp -r "$d" "$1/tests/firmware/" && cp tests/harness/rootfs.sh "$1/tests/harness/"; }
kimg=$ROOTFS/usr/share/klipper/fw/cfs/cfs0_050_G32-cfs0_000_153.bin
fail=0
# The string cases compare with bytes of the image; clang finds the header they come in through CPATH.
python3 -I "$d/cfs0_selftest_stock.py" "$kimg" "$out/cfs0_selftest_stock.h" || exit 1
export CPATH=$out

# expect NAME EXIT PATTERN... -- CFS0_ARGS...: cfs0.sh's exit must be EXIT and each pattern a line of its log; pre holds
# the options before them, cfs0 (if set) a mutant copy of cfs0.sh to run instead.
pre=(-t "$d/cfs0_selftest.tsv")
cfs0=
expect() {
  local name=$1 want=$2 rc=0 p pats=()
  shift 2
  while [ "$1" != -- ]; do
    pats+=("$1")
    shift
  done
  shift
  bash "${cfs0:-$d/cfs0.sh}" "${pre[@]}" "$out/$name" "$@" > "$out/$name.log" 2>&1 || rc=$?
  [ "$rc" = "$want" ] || { echo "$name: exit $rc, want $want"; fail=1; }
  for p in "${pats[@]}"; do
    grep -q -E -- "$p" "$out/$name.log" || { echo "$name: no line /$p/"; fail=1; }
  done
  echo "$name: exit $rc"
}

same=(selftest_080228da selftest_08006dbe selftest_0800b606 selftest_0800d2aa selftest_080143b0)
expect identity 0 '^cfs0 TOTAL 10000 MISMATCH 0 FUNCTIONS 5 CUT 0 WILD 0$' \
  '^function selftest_0800d2aa .* calls 2000$' '^RESULT pass$' -- identity - -- "${same[@]}"
expect fixture 0 '^mutants caught 2/2, crashed 0$' '^RESULT pass$' -- \
  z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest.c" -- selftest_080228da
expect auto 0 '^mutants caught ([0-9]+)/\1, crashed 0, survived: none$' '^RESULT pass$' -- identity auto -- "${same[@]}"
expect coverage 0 '^coverage selftest_08006dbe 0x8006dbe\+0x24: reached 18 of 18 instructions; unreached none$' -- \
  coverage - -- selftest_08006dbe
# Over 64 KiB of llvm-nm output after the compared function's line: no reader of it may stop early under pipefail.
for i in $(seq -w 1 4000); do
  printf 'void zpad_%s(void) {}\n' "$i"
done > "$out/big.c"
expect bigelf 0 '^mutants caught ([0-9]+)/\1, crashed 0, survived: none$' '^RESULT pass$' -- \
  z auto "$d/cfs0_selftest.c" "$out/big.c" -- selftest_080228da
# Ours stores its own entry where stock stores stock's: the map makes the two words the same function.
expect fnmap 0 '^cfs0 TOTAL 2000 MISMATCH 0 FUNCTIONS 1 CUT 0 WILD 0$' '^RESULT pass$' -- \
  z - "$d/cfs0_selftest.c" -- selftest_0800ce86
# A row file beside a copy of the harness that no -t names stays unread: it repeats a name, which would refuse the run.
copy "$out/tree" && mkdir -p "$out/tree/firmware/cfs" &&
  printf 'function\taddress\tstock_size\tname_source\tknown\targs\tret\tfills\tstubs\n%s\n' \
    $'selftest_080228da\t0x08003000\t0x8\tours\tplanted\t-\t-\t-\t-' > "$out/tree/firmware/cfs/functions_planted.tsv"
rc=0
bash "$out/tree/$d/cfs0.sh" -t "$d/cfs0_selftest.tsv" "$out/planted" identity - -- selftest_080228da \
  > "$out/planted.log" 2>&1 || rc=$?
[ "$rc" = 0 ] && grep -q -x 'RESULT pass' "$out/planted.log" || { echo "planted: exit $rc, want 0 and RESULT pass"; fail=1; }
echo "planted: exit $rc"
# A branch behind a callee's other return, or behind a byte a callee writes, is tested only with drawn returns or
# out-writes: with the old forms its mutants survive, with the new ones they die.
expect stubs_old 1 '^mutants caught .* survived: .*selftest_0800b088@.*selftest_08014576@' -- \
  identity auto -- selftest_0800b088 selftest_08014576
expect stubs_new 0 '^mutants caught ([0-9]+)/\1, crashed 0, survived: none$' '^RESULT pass$' -- \
  identity auto -- selftest_0800b088_drawn selftest_08014576_out
# Auto mode's branch listing: objdump off PATH refuses before the differential; a listing that fails or reads no
# instruction, or a failing branch filter (bpat broken in a copy), refuses the run. A copy without the case's check,
# and those of the listing's exit and instructions after it, falls back to the entry mutant alone and passes.
offpath='' n=0
IFS=: read -r -a pdirs <<< "$PATH"
for p in "${pdirs[@]}"; do
  if [ -e "$p/arm-none-eabi-objdump" ]; then
    n=$((n + 1))
    mkdir -p "$out/nobin/$n" &&
      find "$p" -mindepth 1 -maxdepth 1 ! -name arm-none-eabi-objdump -exec ln -s -t "$out/nobin/$n" {} + || fail=1
    p=$out/nobin/$n
  fi
  offpath=${offpath:+$offpath:}$p
done
# shellcheck disable=SC2016 # the shim's own text, expanded when the shim runs
mkdir -p "$out/shim" && printf '%s\n' '#!/bin/sh' '[ "$1" = --version ] && exit 0' 'echo "shim: no listing" >&2' \
  'exit 3' > "$out/shim/arm-none-eabi-objdump" && chmod +x "$out/shim/arm-none-eabi-objdump" || fail=1
# shellcheck disable=SC2016 # the shim's own text, expanded when the shim runs
mkdir -p "$out/shim2" && printf '%s\n' '#!/bin/sh' '[ "$1" = --version ] && exit 0' \
  'echo " 800b088:  b5 70    push {r4, r5, r6, lr}"' > "$out/shim2/arm-none-eabi-objdump" &&
  chmod +x "$out/shim2/arm-none-eabi-objdump" || fail=1
# mutant NAME OLD NEW [OLD NEW]...: a copy of the harness under $out/NAME whose cfs0.sh has each OLD (once in it) made
# its NEW.
mutant() {
  local m=$out/$1
  shift
  copy "$m" || return 1
  while [ $# -ge 2 ]; do
    [ "$(grep -c -F -e "$1" "$m/$d/cfs0.sh")" = 1 ] || return 1
    awk -v old="$1" -v new="$2" '{i = index($0, old); if (i) $0 = substr($0, 1, i - 1) new substr($0, i + length(old))
      print}' "$m/$d/cfs0.sh" > "$m/cfs0.sh.new" && mv -- "$m/cfs0.sh.new" "$m/$d/cfs0.sh" || return 1
    shift 2
  done
  [ $# = 0 ]
}
# shellcheck disable=SC2016 # cfs0.sh's own text, matched as it stands
probe='arm-none-eabi-objdump --version > /dev/null 2>&1 ||' check='[ "$lrc" = 0 ] ||' parsed='[ -n "$insns" ] ||'
# shellcheck disable=SC2016 # cfs0.sh's own text, matched as it stands
filter='[ "$brc" -le 1 ] ||' bline="bpat=\$'" t='true ||' broken="bpat='(' #"
mutant mut_off "$probe" "$t" "$check" "$t" "$parsed" "$t" || { echo "mut_off: the mutant copy failed"; fail=1; }
mutant mut_fails "$check" "$t" "$parsed" "$t" || { echo "mut_fails: the mutant copy failed"; fail=1; }
mutant mut_layout "$parsed" "$t" || { echo "mut_layout: the mutant copy failed"; fail=1; }
mutant filter_bad "$bline" "$broken" || { echo "filter_bad: the copy failed"; fail=1; }
mutant filter_bad_mutant "$bline" "$broken" "$filter" "$t" ||
  { echo "filter_bad_mutant: the mutant copy failed"; fail=1; }
PATH=$offpath expect objdump_off 2 '^auto mutants list branches with arm-none-eabi-objdump, which does not run here$' \
  -- identity auto -- selftest_0800b088
PATH=$offpath cfs0=$out/mut_off/$d/cfs0.sh expect objdump_off_mutant 0 \
  '^mutants caught 1/1, crashed 0, survived: none$' -- identity auto -- selftest_0800b088
PATH=$out/shim:$PATH expect objdump_fails 2 '^selftest_0800b088: arm-none-eabi-objdump exit 3, no branch listing$' \
  '^RESULT refused$' -- identity auto -- selftest_0800b088
PATH=$out/shim:$PATH cfs0=$out/mut_fails/$d/cfs0.sh expect objdump_fails_mutant 0 \
  '^mutants caught 1/1, crashed 0, survived: none$' -- identity auto -- selftest_0800b088
PATH=$out/shim2:$PATH expect objdump_layout 2 '^selftest_0800b088: no instruction read in the objdump listing$' \
  '^RESULT refused$' -- identity auto -- selftest_0800b088
PATH=$out/shim2:$PATH cfs0=$out/mut_layout/$d/cfs0.sh expect objdump_layout_mutant 0 \
  '^mutants caught 1/1, crashed 0, survived: none$' -- identity auto -- selftest_0800b088
cfs0=$out/filter_bad/$d/cfs0.sh expect filter_broken 2 '^selftest_0800b088: the branch filter exit [0-9]+$' \
  '^RESULT refused$' -- identity auto -- selftest_0800b088
cfs0=$out/filter_bad_mutant/$d/cfs0.sh expect filter_broken_mutant 0 \
  '^mutants caught 1/1, crashed 0, survived: none$' -- identity auto -- selftest_0800b088
# A printf callee: ss logs a shorter call's leftover registers, s lets a wrong argument through, v takes exactly what
# the format names; a format it cannot read to its NUL or parse is logged alone and counted, never followed.
expect fmt_ss 1 'callee call [0-9]+: stub 0 \(stock 0x8020074\) arguments differ' '^RESULT fail$' -- \
  z - "$d/cfs0_selftest.c" -- selftest_08005654_ss
expect fmt_s 1 '^mutant 1 selftest_08005654_s .*: SURVIVED$' -- \
  z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest.c" -- selftest_08005654_s
expect fmt_v 0 '^mutants caught 2/2, crashed 0$' '^RESULT pass$' -- \
  z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest.c" -- selftest_08005654
fallback=(selftest_08005444_cap selftest_08005444_end selftest_08005444_conv selftest_08005444_other)
expect fmt_fallback 1 '^cfs0 TOTAL 12000 MISMATCH 0 FUNCTIONS 6 CUT 0 WILD 0 CAPPED 4$' \
  "${fallback[@]/#/^FORMAT }" '^function selftest_08005444_end .* faults 0 .* CAPPED$' \
  '^CAP selftest_08005444_cap: strings cut at 256 B stock 2000 ours 2000 over 2000 cases$' '^RESULT fail$' -- \
  identity - -- selftest_08005444_fmt selftest_08005444_long "${fallback[@]}"
for f in fmt_v fmt_fallback; do
  ! grep -q -E '^FORMAT selftest_08005(654|444_fmt|444_long):' "$out/$f.log" || { echo "$f: a parsed format fell back"; fail=1; }
done
grep -c '^FORMAT .*: stock 2000 of 2000 calls, ours 2000 of 2000 calls ' "$out/fmt_fallback.log" | grep -q -x 4 ||
  { echo "fmt_fallback: not 4 x 2000 in both runs"; fail=1; }
# _end's format runs to the end of RAM without a NUL: open, compared whole, not cut; only _cap's 315 bytes are.
grep -c '^CAP ' "$out/fmt_fallback.log" | grep -q -x 1 || { echo "fmt_fallback: a CAP line besides _cap's"; fail=1; }
# A stub's string runs to its NUL within 256 bytes (fmt_v's second mutant differs at byte 18): an image tail without
# a NUL is apart from ours' copy with one; ours' 257-byte copy differing at byte 256 is equal, its mutant at 255 not.
# These fixtures pass ours' own strings by design, so they run with -C, named at both ends of the log.
pre=(-C -t "$d/cfs0_selftest.tsv")
expect str_open 1 \
  '^MISMATCH selftest_08005444_open case 0 .*callee call 0: stub 0 \(stock 0x8026ac8\) arguments differ' -- \
  z - "$d/cfs0_selftest.c" -- selftest_08005444_open
expect str_cap 1 '^function selftest_08005444_strcap .* mismatches 0 .* CAPPED$' \
  '^CAP selftest_08005444_strcap: strings cut at 256 B stock ([0-9]+) ours \1 over 2000 cases$' \
  '^mutants caught 1/1, crashed 0$' '^RESULT fail$' -- \
  z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest.c" -- selftest_08005444_strcap
for f in str_open str_cap; do
  [ "$(grep -c -x 'CONST off (-C): constants not compared' "$out/$f.log")" = 2 ] ||
    { echo "$f: -C not named twice"; fail=1; }
done
! grep -q '^CAP ' "$out/str_open.log" || { echo "str_open: a string ending at the image's end counted as cut"; fail=1; }
# -C takes only the selftest's own tables, and not with -m.
pre=(-C -t firmware/cfs/functions_segger_rtt.tsv)
expect noconst_board 2 '^-C: firmware/cfs/functions_segger_rtt\.tsv is not one of the selftest' -- identity - -- rtt_init
pre=(-C -t "$d/cfs0_selftest/../../../../firmware/cfs/functions_segger_rtt.tsv")
expect noconst_path 2 '^-C: tests/firmware/fn_diff/cfs0_selftest/\.\./\.\./\.\./\.\./firmware/cfs/functions_segger_rtt\.tsv is not' \
  -- identity - -- rtt_init
pre=(-C -m 0x0802bd59-0x0802bd88 -t "$d/cfs0_selftest_mask.tsv")
expect noconst_mask 2 '^-C with -m is refused$' -- identity - -- selftest_08026156
pre=(-t "$d/cfs0_selftest.tsv")
expect hang 1 '^function selftest_080228f4 .* cases 4 mismatches 0 faults 0 hangs 4 wild 0 calls 0 CUT at the hang cap$' \
  '^BUDGET selftest_080228f4: largest ours/stock -, mismatches where only ours hung 0$' '^RESULT fail$' -- \
  identity - -- selftest_080228f4
expect refused 2 '^RESULT refused$' -- identity - -- selftest_bad
# A run reads no harness memory but the run region: a load of the progress page's in_ours (0 in stock's run, 1 in ours')
# faults alike in both runs, a load of the seal table reads it alike in both, so the region sits where it should.
expect seal_prog 0 \
  '^function selftest_08023bc8 stock 0x8023bc8 ours 0x8120bc8 cases 2000 mismatches 0 faults 2000 hangs 0 wild 0 calls 0$' \
  '^function selftest_08023bc8#ctl stock 0x8023bc8 ours 0x8120bc8 cases 2000 mismatches 0 faults 0 hangs 0 wild 0 calls 0$' \
  '^RESULT pass$' -- identity - -- selftest_08023bc8 'selftest_08023bc8#ctl'
# call_diff is linked away from word_value's edges: a load at 0x10000 faults alike in both runs, at the address the
# compare takes outside identity (ours from C; 4 bytes further faults elsewhere), and a load at 0x9e830000 reads.
expect relink_id 0 \
  '^function selftest_08023bc8#edge stock 0x8023bc8 ours 0x8120bc8 cases 2000 mismatches 0 faults 2000 hangs 0 wild 0 calls 0$' \
  '^function selftest_08023bc8#base stock 0x8023bc8 ours 0x8120bc8 cases 2000 mismatches 0 faults 0 hangs 0 wild 0 calls 0$' \
  '^RESULT pass$' -- identity - -- 'selftest_08023bc8#edge' 'selftest_08023bc8#base'
expect relink_c 0 \
  '^function selftest_08023bc8#edge stock 0x8023bc8 ours 0x8100010 cases 2000 mismatches 0 faults 2000 hangs 0 wild 0 calls 0$' \
  '^mutants caught 1/1, crashed 0$' '^RESULT pass$' -- \
  z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest_getter.c" -- 'selftest_08023bc8#edge'
grep -q -F 'stock faulted (signal 11 at 0x10000), ours faulted (signal 11 at 0x10004)' "$out/relink_c/mutant1/result.txt" ||
  { echo "relink_c: the mutant's mismatch names no fault at 0x10000 against 0x10004"; fail=1; }
# The detector: a load of the seal table's zero tail and rt_memset onto the recorder's stack are counted alike in both
# runs; ours' twin reading 4 bytes further gets the same 0 there, so only the access compare names it.
expect harness_id 0 '^function selftest_08023bc8#seal .* mismatches 0 faults 0 ' \
  '^HARNESS selftest_08023bc8#seal: cases given 2000 judged 2000, outside the guest: stock 2000 loads 0 stores, ours 2000 loads 0 stores$' \
  '^function selftest_080201c0_recstack .* mismatches 0 faults 0 ' \
  '^HARNESS selftest_080201c0_recstack: cases given 2000 judged 2000, outside the guest: stock 0 loads ([1-9][0-9]*) stores, ours 0 loads \1 stores$' \
  '^RESULT pass$' -- identity - -- 'selftest_08023bc8#seal' selftest_080201c0_recstack
expect harness_c 0 '^function selftest_08023bc8#seal .* mismatches 0 faults 0 ' '^mutants caught 1/1, crashed 0$' \
  '^RESULT pass$' -- z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest_getter.c" -- 'selftest_08023bc8#seal'
grep -q -F 'harness accesses differ: stock 1 loads 0 stores, ours 1 loads 0 stores; access 0 stock 0xc6981800 size 4 R, ours 0xc6981804 size 4 R' \
  "$out/harness_c/mutant1/result.txt" || { echo "harness_c: the mutant's mismatch names no access 0xc6981800 / 0xc6981804"; fail=1; }
# insn_cap.c's markers and its cut from inside the guest (insn_cap_test.c), under the plugin; without it, the control.
in_guest() { # NAME EXIT PATTERN QEMU_ARGS...
  local name=$1 want=$2 pat=$3 rc=0
  shift 3
  timeout 60 "$K2_QEMU" "$@" "$out/insn_cap/insn_cap_test" > "$out/$name.log" 2>&1 || rc=$?
  [ "$rc" = "$want" ] && grep -q -E -- "$pat" "$out/$name.log" || { echo "$name: exit $rc, want $want and /$pat/"; fail=1; }
  echo "$name: exit $rc"
}
mkdir -p "$out/insn_cap" && cp "$d/insn_cap_test.c" "$d/insn_cap.h" "$out/insn_cap/" &&
  timeout 300 podman run --rm --arch arm --network none --memory 1g -v "$out/insn_cap:/w" localhost/k2-chelper-buster \
    gcc-8 -static -O1 -std=gnu11 -Wall -Wextra -Werror -o /w/insn_cap_test /w/insn_cap_test.c \
    > "$out/insn_cap_build.log" 2>&1 || { echo "insn_cap: build failed"; fail=1; }
in_guest insn_cap 0 '^insn_cap_test: 175 cases, 0 fail$' -plugin "$K2_INSN_CAP"
in_guest insn_cap_bare 1 '^insn_cap_test: 173 cases, 168 fail$'
# A hang with callee calls ends at the same work each time: both runs print this one function line.
for n in 1 2; do
  expect "twice_$n" 1 '^function selftest_0801d208 stock 0x801d208 ours 0x811a208 cases 15 mismatches 0 faults 0 hangs 4 wild 0 calls 13422567 CUT at the hang cap$' \
    -- identity - -- selftest_0801d208
done
# The budget never armed, the net cut to 5 s in that copy: the hang runs on into the net, exit 2.
copy "$out/armmut" &&
  sed -i -e 's/if (insn_mark(MARK_ARM, budget, 0, 0, 0) != (long)MARK_ACK) {/if (0) {/' \
    -e 's/^#define CASE_WALL_S 600$/#define CASE_WALL_S 5/' "$out/armmut/$d/call_diff.c" ||
  { echo "arm_mutant: setup failed"; fail=1; }
[ "$(diff "$d/call_diff.c" "$out/armmut/$d/call_diff.c" | grep -c '^>')" = 2 ] || { echo "arm_mutant: an edit missed"; fail=1; }
rc=0
bash "$out/armmut/$d/cfs0.sh" -t "$d/cfs0_selftest.tsv" "$out/arm_mutant" identity - -- selftest_080228f4 \
  > "$out/arm_mutant.log" 2>&1 || rc=$?
[ "$rc" = 2 ] && grep -q '^call_diff: a run passed the 5 s real-time net: ' "$out/arm_mutant.log" ||
  { echo "arm_mutant: exit $rc, want 2 and the net named"; fail=1; }
echo "arm_mutant: exit $rc"
# Ours' budget cut to stock's own count: the C retry loop, a few instructions longer than stock's, hangs (a mismatch).
copy "$out/factmut" &&
  sed -i -e 's/^#define OURS_FACTOR 16u$/#define OURS_FACTOR 1u/' -e 's/^#define OURS_FLOOR 4096u$/#define OURS_FLOOR 0u/' \
    "$out/factmut/$d/call_diff.c" || { echo "factor_mutant: setup failed"; fail=1; }
[ "$(diff "$d/call_diff.c" "$out/factmut/$d/call_diff.c" | grep -c '^>')" = 2 ] || { echo "factor_mutant: an edit missed"; fail=1; }
rc=0
bash "$out/factmut/$d/cfs0.sh" -C -t "$d/cfs0_selftest.tsv" "$out/factor_mutant" z - "$d/cfs0_selftest.c" -- \
  'selftest_08014576_c#ack1' > "$out/factor_mutant.log" 2>&1 || rc=$?
[ "$rc" = 1 ] && grep -q -E '^MISMATCH selftest_08014576_c#ack1 case 0 .*: stock returned \(signal 0 at 0\), ours hung \(signal 26 at 0\)$' \
  "$out/factor_mutant.log" || { echo "factor_mutant: exit $rc, want 1 and ours hung at case 0"; fail=1; }
echo "factor_mutant: exit $rc"
# A retry loop made endless where stock returns: killed by non-termination, counted apart from the value kills.
printf '%s\n' 'selftest_08014576_c|tests/firmware/fn_diff/cfs0_selftest.c|retry++) {|retry += 0) {' > "$out/nonterm_mutants.txt"
expect nonterm 0 '^BUDGET selftest_08014576_c#ack1: largest ours/stock 79/74 at case 0, mismatches where only ours hung 0$' \
  '^mutant 1 selftest_08014576_c \(retry\+\+\) \{ -> retry \+= 0\) \{\): killed by non-termination$' \
  '^mutants caught 0/1, crashed 0$' '^mutants killed by non-termination 1/1$' '^RESULT pass$' -- \
  z "$out/nonterm_mutants.txt" "$d/cfs0_selftest.c" -- 'selftest_08014576_c#ack1'
# MRS and MSR to the mask registers run on each case's masks, compared after RAM: stock's PRIMASK pair and a BASEPRI
# lock against themselves; the pair in C with a wrong PRIMASK write and a wrong read caught; a read in an IT block.
expect locks 0 '^function selftest_080160dc .* faults 0 hangs 0 ' '^function selftest_080160e4 .* faults 0 hangs 0 ' \
  '^function selftest_080254fa .* faults 0 hangs 0 ' '^cfs0 TOTAL 6000 MISMATCH 0 FUNCTIONS 3 CUT 0 WILD 0$' -- \
  identity - -- selftest_080160dc selftest_080160e4 selftest_080254fa
expect locks_c 0 '^function selftest_080160e4 .* mismatches 0 faults 0 hangs 0 ' '^mutants caught 2/2, crashed 0$' \
  '^RESULT pass$' -- z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest.c" -- selftest_080160dc selftest_080160e4
expect locks_it 1 '^MISMATCH selftest_080160dc_it case 0 .*ours faulted \(signal 4 at ' -- \
  z - "$d/cfs0_selftest.c" -- selftest_080160dc_it
# unit NAME UNIT EXIT PATTERN EDIT: UNIT_test.c over UNIT.h edited by the sed script EDIT, built by the harness's
# compiler; its exit must be EXIT, PATTERN a line of its log, and a non-empty EDIT must change the header.
unit() {
  local name=$1 u=$2 want=$3 pat=$4 edit=$5 rc=0
  mkdir -p "$out/$name" && cp "$d/${u}_test.c" "$out/$name/" &&
    sed -e "$edit" "$d/$u.h" > "$out/$name/$u.h" || { echo "$name: setup failed"; fail=1; return; }
  if [ -n "$edit" ] && cmp -s "$d/$u.h" "$out/$name/$u.h"; then
    echo "$name: the edit changed nothing"; fail=1; return
  fi
  timeout 300 podman run --rm --arch arm --network none --memory 1g -v "$out/$name:/w" localhost/k2-chelper-buster \
    gcc-8 -static -O1 -std=gnu11 -Wall -Wextra -Werror -o "/w/${u}_test" "/w/${u}_test.c" \
    > "$out/$name.log" 2>&1 || { echo "$name: build failed"; fail=1; return; }
  timeout 60 qemu-arm-static "$out/$name/${u}_test" >> "$out/$name.log" 2>&1 || rc=$?
  [ "$rc" = "$want" ] || { echo "$name: exit $rc, want $want"; fail=1; }
  grep -q -E -- "$pat" "$out/$name.log" || { echo "$name: no line /$pat/"; fail=1; }
  echo "$name: exit $rc"
}
unit rules mask_regs 0 '^mask_regs: 33 cases, 0 fail$' ''
unit rules_max mask_regs 1 '^FAIL msr basepri_max raising:' 's/v < m->basepri/v > m->basepri/'
unit rules_fault mask_regs 1 '^FAIL msr faultmask at priority -1 is ignored:' 's/if (m->faultmask == 0)/if (1)/'
# Image data a row names maps like a function: SEGGER's init stores "Terminal" into RAM, ours' own copy of the flash
# device is stored in C, a pointer past that copy still differs, and rt_completion_init's __func__ at an odd address
# pairs exactly with ours' copy at an even one, while that copy's address one byte on differs.
expect dmap 0 '^cfs0 TOTAL 2000 MISMATCH 0 FUNCTIONS 1 CUT 0 WILD 0$' '^RESULT pass$' -- \
  identity - -- selftest_080254fa_init
expect dmap_z 0 '^function selftest_08011c02 .* mismatches 0 ' '^CONST data selftest_gd32_flash: equal$' \
  '^mutants caught 2/2, crashed 0$' '^RESULT pass$' -- \
  z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest.c" -- selftest_08011c02
expect dmap_odd 0 '^function selftest_08017908 .* mismatches 0 ' '^mutants caught 3/3, crashed 0$' '^RESULT pass$' -- \
  z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest.c" -- selftest_08017908
# Constants (const_check.py): dmap_z's second mutant changes a word no case reads; with a completion never NULL the
# assert's string and __func__ text, loaded in no case, die when changed, and so does __func__ + 1 (an add's
# immediate the check now follows); strings only stock's loads are listed, not failed; stock's offsets follow the base.
expect const_unreached 0 '^function selftest_08017908#nonnull .* mismatches 0 ' \
  '^mutant 1 selftest_08017908 .*: caught$' '^mutant 2 selftest_08017908 .*: caught$' \
  '^mutant 3 selftest_08017908 .*: caught$' '^mutants caught 3/3, crashed 0$' -- \
  z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest.c" -- 'selftest_08017908#nonnull'
expect const_short 1 '^CONST selftest_08005654_short: [0-9]+ constants, all among stock.s$' \
  '^CONST selftest_08005654_short stock-only pointers: -@0x[0-9a-f]+ -@0x[0-9a-f]+$' -- \
  z - "$d/cfs0_selftest.c" -- selftest_08005654_short
rc=0
python3 -I "$d/const_check.py" "$kimg" 0x08004000 "$out/dmap_z/rows.tsv" "$out/dmap_z/ours/cfs0_selftest.o" -- \
  selftest_08011c02 > "$out/const_base.log" 2>&1 || rc=$?
[ "$rc" = 1 ] && grep -q '^CONST data selftest_gd32_flash: DIFF ' "$out/const_base.log" ||
  { echo "const_base: exit $rc, want 1 and the flash device copy apart"; fail=1; }
echo "const_base: exit $rc"
# Acceptance rules on stock's own SPL code: a whole constant stock forms another way is accepted and named (R-a,
# R-neg, R-addimm); per rule a near miss (+4) and a really different value are caught by const_check itself.
pre=(-t "$d/cfs0_selftest_const.tsv")
expect const_rules 0 \
  '^CONST selftest_0802368e accepted \+0x[0-9a-f]+ 0x40010404: R-a, stock forms 0x40010404 in the function$' \
  '^CONST selftest_080228a4 accepted \+0x[0-9a-f]+ 0x40012400: R-neg, stock loads its negation 0xbffedc00 in the function$' \
  '^CONST selftest_080239ee accepted \+0x[0-9a-f]+ 0xe000e180: R-addimm, stock forms 0xe000e180 in the function$' \
  '^mutants caught 6/6, crashed 0$' '^RESULT pass$' -- z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest_const.c" -- \
  selftest_0802368e selftest_080228a4 selftest_080239ee
for m in 1 2 3 4 5 6; do
  grep -q '^MISMATCH [^ ]* const: ' "$out/const_rules/mutant$m/result.txt" ||
    { echo "const_rules: mutant $m not caught by const_check"; fail=1; }
done
# A value or symbol a row's known column names passes, named; a name the function no longer needs fails as stale.
expect const_named 0 '^CONST selftest_0802368e_named named \+0x[0-9a-f]+ 0x12345678: the fixture.s own local, ' \
  '^CONST selftest_0802368e_named named \+0x[0-9a-f]+ selftest_named_helper: its own static helper.s address, ' \
  '^mutants caught 2/2, crashed 0$' '^RESULT pass$' -- \
  z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest_const.c" -- selftest_0802368e_named
for m in 1 2; do
  grep -q '^MISMATCH selftest_0802368e_named const: named .* (a stale name)$' "$out/const_named/mutant$m/result.txt" ||
    { echo "const_named: mutant $m not caught as a stale name"; fail=1; }
done
# Constants are judged at the board's own level only: at -Os a const fixture's behaviour passes and no CONST line comes.
expect const_level 0 "^CONST not judged at -Os: cfs0's constants are judged at -Oz$" '^RESULT pass$' -- \
  s - "$d/cfs0_selftest_const.c" -- selftest_0802368e
! grep -q '^CONST selftest_' "$out/const_level.log" || { echo "const_level: a CONST line at -Os"; fail=1; }
# rfd0's row forms: one source built as a.o and b.o puts a static in two objects, each a row as <object>:<name>; a RAM
# object only a pins table names pairs with the address stock loads; of a strong and a weak definition the strong one.
rdir=$out/const_rfd0
cflags=(--target=thumbv7em-none-eabihf -mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard -Oz -fno-builtin -fno-inline
  -std=c99 -ffunction-sections -fdata-sections -Wall -Wextra -Werror -c "$d/cfs0_selftest_rfd0.c")
rc=0
{ mkdir "$rdir" && tail -n +2 "$d/cfs0_selftest_rfd0.tsv" > "$rdir/rows.tsv" && clang "${cflags[@]}" -o "$rdir/a.o" &&
  clang "${cflags[@]}" -DSECOND -o "$rdir/b.o" &&
  python3 -I "$d/const_check.py" "$kimg" 0x08003000 "$rdir/rows.tsv" --pins "$d/cfs0_selftest_pins.tsv" \
    "$rdir/a.o" "$rdir/b.o" -- a:selftest_static b:selftest_static selftest_pinned_user selftest_weak_strong
} > "$out/const_rfd0.log" 2>&1 || rc=$?
rfd0_want="^CONST (a|b):selftest_static: 0 constants, all among stock's$"
rfd0_want+="|^CONST selftest_pinned_user: 1 constants, all among stock's$"
rfd0_want+="|^CONST selftest_weak_strong: 0 constants, all among stock's$"
[ "$rc" = 0 ] && [ "$(grep -c -E "$rfd0_want" "$out/const_rfd0.log")" = 4 ] ||
  { echo "const_rfd0: exit $rc, want 0, both statics, the pinned object and the strong one among stock's"; fail=1; }
echo "const_rfd0: exit $rc"
# A RAM row whose start bytes hold relocations, on a real compile, and its seam mutant.
bash "$d/cfs0_selftest_ram.sh" "$out/const_ram" > "$out/const_ram.log" 2>&1 || fail=1
tail -n 1 "$out/const_ram.log"
# The rules on hand-assembled Thumb: edge cases, per register writer the trace knows a write that ends the
# track and one that keeps it, and each write to pc ending the trace.
python3 -I "$d/const_check_cases.py" > "$out/const_cases.log" 2>&1 || fail=1
echo "const_cases: $(tail -n 1 "$out/const_cases.log")"
pre=(-t "$d/cfs0_selftest.tsv")
# Identity runs count an image address by its offset (identity.h): rt_strerror's string in r0, SEGGER's "Terminal"
# in RAM with no row naming it, equal faults; auto mutants still die. Rule B (fault pairs at the bases' distance) is
# shown by the table and its pc and kind mutants only: no case here reaches it.
pre=(-t "$d/cfs0_selftest_id.tsv")
expect ident 0 '^cfs0 TOTAL 6000 MISMATCH 0 FUNCTIONS 3 CUT 0 WILD 0$' '^RESULT pass$' -- \
  identity - -- selftest_0802014e selftest_08024cf0 selftest_0801754c
expect ident_auto 0 '^mutants caught ([0-9]+)/\1, crashed 0, survived: none$' '^RESULT pass$' -- \
  identity auto -- selftest_0802014e selftest_08024cf0
unit ident_rules identity 0 '^identity: 17 cases, 0 fail$' ''
unit ident_offset identity 1 '^FAIL offset one apart:' 's/s - im->stock_base == o - im->ours_base;/1;/'
unit ident_pc identity 1 '^FAIL delta, the faulting pc one instruction apart$' 's/same_offset(im, s->pc, o->pc)/1/'
unit ident_sig identity 1 '^FAIL delta, another signal$' 's/s->sig == o->sig/1/'
unit ident_code identity 1 '^FAIL delta, another si_code$' 's/s->code == o->code/1/'
# The seal: stock's rt_memset filling the harness's own stack from 0x40030000, or 4 bytes onto its recorded outcome
# (run_out, its address read from this run's own call_diff), faults like any store; a recorder writing while sealed
# is the harness's own fault, a refused run that names it.
expect seal_stack 0 '^function selftest_080201c0_stack .* mismatches 0 faults 2000 hangs 0 wild 0 ' '^RESULT pass$' \
  -- identity - -- selftest_080201c0_stack
rec=$(arm-none-eabi-nm "$out/ident/call_diff" | awk '$3 == "run_out" {print "0x" $1}')
[ -n "$rec" ] || { echo "seal_record: no run_out in $out/ident/call_diff"; fail=1; }
{
  printf 'function\taddress\tstock_size\tname_source\tknown\targs\tret\tfills\tstubs\n'
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' selftest_080201c0_rec 0x080201c0 0x54 ours \
    "rt_memset onto the harness's recorded outcome" "i($rec)i(0xbc)i(4)" i - -
} > "$out/seal.tsv"
pre=(-t "$out/seal.tsv")
expect seal_record 0 '^function selftest_080201c0_rec .* mismatches 0 faults 2000 hangs 0 wild 0 ' '^RESULT pass$' -- \
  identity - -- selftest_080201c0_rec
copy "$out/sealmut" &&
  sed -i '/^void recorder(/,/^}/ s/if (seal(0, CTL->rec_seals) != 0)/if (0)/' "$out/sealmut/$d/call_diff.c" ||
  { echo "seal_mutant: setup failed"; fail=1; }
! cmp -s "$d/call_diff.c" "$out/sealmut/$d/call_diff.c" || { echo "seal_mutant: the edit changed nothing"; fail=1; }
rc=0
bash "$out/sealmut/$d/cfs0.sh" -t "$d/cfs0_selftest.tsv" "$out/seal_mutant" identity - -- selftest_08005654 \
  > "$out/seal_mutant.log" 2>&1 || rc=$?
[ "$rc" = 2 ] && grep -q '^call_diff: the harness itself faulted in a run (signal 11 at pc ' "$out/seal_mutant.log" ||
  { echo "seal_mutant: exit $rc, want 2 and the harness fault named"; fail=1; }
echo "seal_mutant: exit $rc"
# A run judging no row, or fewer than its spec gives, is no verdict: an empty spec; a copy skipping its last row.
: > "$out/empty_spec.tsv"
rc=0
timeout 60 "$K2_QEMU" -plugin "$K2_INSN_CAP" "$out/ident/call_diff" "$kimg" "$out/ident/ours/ours.bin" "$out/empty_spec.tsv" \
  > "$out/empty_spec.log" 2>&1 || rc=$?
[ "$rc" = 2 ] && grep -q '^ROWS given 0 judged 0$' "$out/empty_spec.log" &&
  grep -q '^call_diff: judged 0 of 0 rows: no verdict$' "$out/empty_spec.log" ||
  { echo "empty_spec: exit $rc, want 2 and the judged line"; fail=1; }
echo "empty_spec: exit $rc"
copy "$out/skipmut" &&
  sed -i 's/for (size_t i = 0; i < nrows; i++) {/for (size_t i = 0; i + 1 < nrows; i++) {/' "$out/skipmut/$d/call_diff.c" ||
  { echo "skip_mutant: setup failed"; fail=1; }
! cmp -s "$d/call_diff.c" "$out/skipmut/$d/call_diff.c" || { echo "skip_mutant: the edit changed nothing"; fail=1; }
rc=0
bash "$out/skipmut/$d/cfs0.sh" -t "$d/cfs0_selftest.tsv" "$out/skip_mutant" identity - -- selftest_080228da \
  selftest_08006dbe > "$out/skip_mutant.log" 2>&1 || rc=$?
[ "$rc" = 2 ] && grep -q '^call_diff: judged 1 of 2 rows: no verdict$' "$out/skip_mutant.log" ||
  { echo "skip_mutant: exit $rc, want 2 and 'judged 1 of 2 rows'"; fail=1; }
echo "skip_mutant: exit $rc"
# A row whose runs' accesses were not all read is not judged: given = judged on the HARNESS line or no verdict.
copy "$out/readmut" &&
  sed -i 's/^    h->read = 1;$/    h->read = 0;/' "$out/readmut/$d/call_diff.c" || { echo "read_mutant: setup failed"; fail=1; }
! cmp -s "$d/call_diff.c" "$out/readmut/$d/call_diff.c" || { echo "read_mutant: the edit changed nothing"; fail=1; }
rc=0
bash "$out/readmut/$d/cfs0.sh" -t "$d/cfs0_selftest.tsv" "$out/read_mutant" identity - -- 'selftest_08023bc8#seal' \
  > "$out/read_mutant.log" 2>&1 || rc=$?
[ "$rc" = 2 ] && grep -q '^call_diff: judged 0 of 1 rows: no verdict$' "$out/read_mutant.log" ||
  { echo "read_mutant: exit $rc, want 2 and 'judged 0 of 1 rows'"; fail=1; }
echo "read_mutant: exit $rc"
# sha256.c in the guest: FIPS 180-4's messages and every split of the 896-bit one; one round constant changed, all fail.
mkdir -p "$out/sha256" && cp "$d/sha256.c" "$d/sha256.h" "$d/sha256_test.c" "$out/sha256/" &&
  sed 's/^    0x428a2f98, /    0x428a2f99, /' "$d/sha256.c" > "$out/sha256/sha256_mut.c" || { echo "sha256: setup failed"; fail=1; }
! cmp -s "$d/sha256.c" "$out/sha256/sha256_mut.c" || { echo "sha256_mutant: the edit changed nothing"; fail=1; }
for t in sha256 sha256_mut; do
  timeout 300 podman run --rm --arch arm --network none --memory 1g -v "$out/sha256:/w" localhost/k2-chelper-buster \
    gcc-8 -static -O1 -std=gnu11 -Wall -Wextra -Werror -o "/w/${t}_test" /w/sha256_test.c "/w/$t.c" \
    > "$out/${t}_build.log" 2>&1 || { echo "$t: build failed"; fail=1; }
done
for t in sha256:0:0 sha256_mut:1:118; do
  IFS=: read -r name want fails <<< "$t"
  rc=0
  timeout 60 "$K2_QEMU" "$out/sha256/${name}_test" > "$out/$name.log" 2>&1 || rc=$?
  [ "$rc" = "$want" ] && grep -q -x "sha256_test: 118 cases, $fails fail" "$out/$name.log" ||
    { echo "$name: exit $rc, want $want and 118 cases, $fails fail"; fail=1; }
  echo "$name: exit $rc"
done
# Calls past 64 (fm15_send makes about 1,100 a case): equal ones give a CALLS line, given = compared, no mismatch; a
# mutant whose only change is the last data byte's pin writes, past call 64, dies on the tail digest. The mutated copy
# compiles from its run dir: -I des_fm15 lets its #include "fm15_tag.c" resolve (the original finds it beside itself).
pre=(-t firmware/cfs/functions_des_fm15.tsv -t firmware/cfs/functions_rtthread.tsv -t firmware/cfs/functions_spl.tsv
  -t firmware/cfs/functions_clib.tsv -t firmware/cfs/functions_aes.tsv -t firmware/cfs/functions.tsv
  -t firmware/cfs/functions_app_l3up.tsv -I firmware/cfs/include -I firmware/cfs/src/des_fm15)
fm15=(firmware/cfs/src/des_fm15/des.c firmware/cfs/src/des_fm15/fm15l013.c)
printf '%s\n' 'fm15_send|firmware/cfs/src/des_fm15/fm15l013.c|fm15_i2c_write(data[i], &ack);|fm15_i2c_write((uint8_t)(data[i] ^ (i == len - 1u)), &ack);' \
  > "$out/tail_mutants.txt"
expect calls_tail 0 '^function fm15_send .* cases 2000 mismatches 0 ' \
  '^CALLS fm15_send: past 64 given ([0-9]+), compared \1 over [0-9]+ cases$' '^mutant 1 fm15_send .*: caught$' \
  '^mutants caught 1/1, crashed 0$' '^RESULT pass$' -- z "$out/tail_mutants.txt" "${fm15[@]}" -- fm15_send
grep -q -E '^MISMATCH fm15_send case [0-9]+ .*: callee calls 65-[0-9]+ differ: tail stock [0-9a-f]{16} ours [0-9a-f]{16}$' \
  "$out/calls_tail/mutant1/result.txt" || { echo "calls_tail: the mutant's mismatch is not the tail digest"; fail=1; }
# hmut NAME EDIT EXIT PATTERN -- CFS0_ARGS...: cfs0.sh from a copy (firmware/ and tests/ linked: const_check imports
# tests) whose call_diff.c the sed EDIT changes in one line; its exit must be EXIT and PATTERN a line of its log, so a
# copy that crashes prints no PATTERN line and fails its case. One per count the digest and the cap naming added.
hmut() {
  local name=$1 edit=$2 want=$3 pat=$4 rc=0
  shift 5
  copy "$out/$name.tree" && ln -s "$PWD/firmware" "$out/$name.tree/firmware" &&
    ln -s "$PWD"/tests/firmware/*.py "$out/$name.tree/tests/firmware/" && sed -i "$edit" "$out/$name.tree/$d/call_diff.c" ||
    { echo "$name: setup failed"; fail=1; return; }
  [ "$(diff "$d/call_diff.c" "$out/$name.tree/$d/call_diff.c" | grep -c '^>')" = 1 ] || { echo "$name: not one line edited"; fail=1; }
  bash "$out/$name.tree/$d/cfs0.sh" "${pre[@]}" "$out/$name" "$@" > "$out/$name.log" 2>&1 || rc=$?
  [ "$rc" = "$want" ] && grep -q -E -- "$pat" "$out/$name.log" || { echo "$name: exit $rc, want $want and /$pat/"; fail=1; }
  echo "$name: exit $rc"
}
hmut tail_count_mutant 's/^    run_out.ntail++;$/    run_out.ntail += 0;/' 2 \
  '^call_diff: CALLS fm15_send: past 64 given [0-9]+/[0-9]+, compared 0/0 \(stock/ours\): a harness fault$' -- \
  z - "${fm15[@]}" -- fm15_send
hmut tail_compare_mutant 's/^            if (memcmp(ds, dt, sizeof ds) != 0)$/            if (0)/' 1 \
  '^mutant 1 fm15_send .*: SURVIVED$' -- z "$out/tail_mutants.txt" "${fm15[@]}" -- fm15_send
pre=(-C -t "$d/cfs0_selftest.tsv")
hmut cut_count_mutant 's/^            run_out.str_cut += avail >= STR_CAP;$/            run_out.str_cut += 0;/' 0 \
  '^RESULT pass$' -- z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest.c" -- selftest_08005444_strcap
pre=(-t "$d/cfs0_selftest.tsv")
hmut cut_open_mutant 's/^            run_out.str_cut += avail >= STR_CAP;$/            run_out.str_cut += 1;/' 1 \
  '^CAP selftest_08005444_end: strings cut ' -- identity - -- "${fallback[@]}"
hmut fmt_ours_mutant 's/^        p->fmt_alone_ours += hs.outs\[1\].fmt_alone;$/        p->fmt_alone_ours += 0;/' 1 \
  '^FORMAT selftest_08005444_conv: stock 2000 of 2000 calls, ours 0 of 2000 calls ' -- identity - -- "${fallback[@]}"
hmut capped_exit_mutant 's/^    return bad || cut || capped_all ? 1 : 0;$/    return bad || cut ? 1 : 0;/' 0 \
  '^RESULT pass$' -- identity - -- "${fallback[@]}"
# A stub's +T: with the delay adding its argument to the tick word, stock's hub_pin_low_50ms passes deadlines that a
# fixture reading the tick once never does; without +T, or with a call_diff whose add is gone, its mutant survives.
# +T is refused without an argument 0, past or below RAM (a copy without the lower bound runs it), off a word, twice.
expect tick_old 1 '^function selftest_0800e97e .* mismatches 0 ' '^mutant 1 selftest_0800e97e .*: SURVIVED$' \
  '^mutants caught 0/1, crashed 0$' -- z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest.c" -- selftest_0800e97e
expect tick_new 0 '^function selftest_0800e97e#tick .* mismatches 0 ' '^mutant 1 selftest_0800e97e .*: caught$' \
  '^mutants caught 1/1, crashed 0$' '^RESULT pass$' -- \
  z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest.c" -- 'selftest_0800e97e#tick'
hmut tick_add_mutant 's/^        w += \*slot_word(&slots\[0\], 0, r, s, stack);$/        w += 0;/' 1 \
  '^mutant 1 selftest_0800e97e .*: SURVIVED$' -- \
  z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest.c" -- 'selftest_0800e97e#tick'
for t in noarg past odd twice below; do
  expect "tick_$t" 2 'spec\.tsv:1: not a spec row ' '^RESULT refused$' -- identity - -- "selftest_0800e97e#$t"
done
lower='s/add_at - cboard.ram.base > cboard.ram.size - 4u)$/add_at > cboard.ram.base + cboard.ram.size - 4u)/'
hmut tick_below_mutant "$lower" 0 '^RESULT pass$' -- identity - -- 'selftest_0800e97e#below'
# Case sets: selftest_08014576's branch mutants need the probe's out-write (set #loop) to reach its retry loop, so they
# survive without the set and die with it; a set of a C function runs on its base's symbol; bad sets are refused.
pre=(-t "$d/cfs0_selftest.tsv")
expect sets_without 1 '^mutants caught .* survived: .*selftest_08014576@' -- identity auto -- selftest_08014576
expect sets_with 0 '^mutants caught ([0-9]+)/\1, crashed 0, survived: none$' '^RESULT pass$' -- \
  identity auto -- selftest_08014576 'selftest_08014576#loop'
expect sets_z 0 '^function selftest_080160e4#zero .* mismatches 0 ' '^RESULT pass$' -- \
  z - "$d/cfs0_selftest.c" -- 'selftest_080160e4#zero'
pre=(-t "$d/cfs0_selftest.tsv" -t "$d/cfs0_selftest_sets.tsv")
expect sets_bad 2 '^selftest_nobase#x: no row selftest_nobase$' \
  '^selftest_080160e4#moved: at 0x080160e6, not at selftest_080160e4.s 0x080160e4$' -- identity - -- selftest_080228da
# Seeds by row name: selftest_080160dc_it mismatches in every case, so its first five lines show their r0-r3; they
# must be the same alone, after another row and after a different one.
pre=(-t "$d/cfs0_selftest.tsv")
expect seed_alone 1 '^MISMATCH selftest_080160dc_it case 0 ' -- z - "$d/cfs0_selftest.c" -- selftest_080160dc_it
expect seed_after 1 '^MISMATCH selftest_080160dc_it case 0 ' -- \
  z - "$d/cfs0_selftest.c" -- selftest_080228da selftest_080160dc_it
expect seed_other 1 '^MISMATCH selftest_080160dc_it case 0 ' -- \
  z - "$d/cfs0_selftest.c" -- selftest_08005654 selftest_080160dc_it
for f in seed_after seed_other; do
  cmp -s <(grep '^MISMATCH selftest_080160dc_it ' "$out/seed_alone.log") \
    <(grep '^MISMATCH selftest_080160dc_it ' "$out/$f.log") || { echo "$f: its cases differ from seed_alone's"; fail=1; }
done
# Float lists: a fixture right only at 0.5 and 1.5 is equal on f(0.5,0x3fc00000) and differs on plain f; a nan
# decimal and a range are refused.
expect flist 0 '^cfs0 TOTAL 2000 MISMATCH 0 FUNCTIONS 1 CUT 0 WILD 0$' '^RESULT pass$' -- \
  z - "$d/cfs0_selftest.c" -- selftest_080120c0
expect flist_plain 1 '^function selftest_080120c0#plain .* mismatches [1-9]' -- \
  z - "$d/cfs0_selftest.c" -- 'selftest_080120c0#plain'
expect flist_nan 2 '^RESULT refused$' -- z - "$d/cfs0_selftest.c" -- 'selftest_080120c0#nan'
expect flist_range 2 '^RESULT refused$' -- z - "$d/cfs0_selftest.c" -- 'selftest_080120c0#range'
# Callee-saved registers enter with the case's drawn value: a mutant that reads r8, which the function never writes,
# is caught; with zeros it read stock's own 0 and survived.
expect callee 0 '^mutants caught 1/1, crashed 0$' '^RESULT pass$' -- \
  z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest.c" -- selftest_080160e4_r8
# A masked load (-m): the key object zeroed in both images, its two readers equal, the range named when the run starts
# and ends, none of its words in any record (mask_check.py prints counts only; a planted word shows it can find one).
pre=(-m 0x0802bd59-0x0802bd88 -t "$d/cfs0_selftest_mask.tsv")
expect mask 0 '^cfs0 TOTAL 4000 MISMATCH 0 FUNCTIONS 2 CUT 0 WILD 0$' '^RESULT pass$' \
  '^MASK 0x0802bd59-0x0802bd88 zeroed in both images \(48 bytes\)$' -- identity - -- selftest_080260a6 selftest_08026156
[ "$(grep -c '^MASK ' "$out/mask.log")" = 2 ] || { echo "mask: not named at both the start and the end"; fail=1; }
mapfile -t records < <(find "$out/mask" -type f -name '*.txt')
python3 -I "$d/mask_check.py" "$kimg" 0x08003000 0x0802bd59 0x0802bd88 "$out/mask.log" "${records[@]}" \
  > "$out/mask_check.log" || { echo "mask: mask_check: $(tail -n 1 "$out/mask_check.log")"; fail=1; }
printf '\x11\x22\x33\x44\x55\x66\x77\x88' > "$out/mask_plant.bin" && echo 'r0 88776655' > "$out/mask_plant.txt"
! python3 -I "$d/mask_check.py" "$out/mask_plant.bin" 0 0 7 "$out/mask_plant.txt" > "$out/mask_plant.log" ||
  { echo "mask: mask_check missed a planted word"; fail=1; }
pre=(-m 0x0802bd88-0x0802bd59 -t "$d/cfs0_selftest_mask.tsv")
expect mask_back 2 '^-m 0x0802bd88-0x0802bd59: not LO-HI in hex inside the image$' -- identity - -- selftest_08026156
pre=(-m 0x0802bd59-0x0802de38 -t "$d/cfs0_selftest_mask.tsv")
expect mask_past 2 '^-m 0x0802bd59-0x0802de38: not LO-HI in hex inside the image$' -- identity - -- selftest_08026156
pre=(-m 0x0802bd88-0x0802bd59:fill -t "$d/cfs0_selftest_mask.tsv")
expect mask_fill_back 2 '^-m 0x0802bd88-0x0802bd59:fill: not LO-HI in hex inside the image$' -- \
  identity - -- selftest_08026156
# C reading word 0 of each key record instead of word 1 reads the same zeros as stock under -m and survives; with :fill
# both images hold the same made-up bytes, the readers stay equal and the mutant is caught. Stock's words reach none.
pre=(-m 0x0802bd59-0x0802bd88 -t "$d/cfs0_selftest_mask.tsv")
expect mask_zero_word 1 '^mutant 1 selftest_08026156 .*: SURVIVED$' '^mutants caught 0/1, crashed 0$' -- \
  z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest_mask.c" -- selftest_08026156
pre=(-m 0x0802bd59-0x0802bd88:fill -t "$d/cfs0_selftest_mask.tsv")
expect mask_fill 0 '^cfs0 TOTAL 4000 MISMATCH 0 FUNCTIONS 2 CUT 0 WILD 0$' '^RESULT pass$' \
  '^MASK 0x0802bd59-0x0802bd88 filled in both images \(48 bytes\)$' -- identity - -- selftest_080260a6 selftest_08026156
expect mask_fill_word 0 '^mutants caught 1/1, crashed 0$' '^RESULT pass$' -- \
  z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest_mask.c" -- selftest_08026156
# With auto mutants, whose loop reuses $mask, the run still closes naming the range as it opened.
expect mask_auto 0 '^mutants caught 2/2, crashed 0, survived: none$' '^RESULT pass$' -- \
  identity auto -- selftest_08026156
[ "$(grep -c -x -F 'MASK 0x0802bd59-0x0802bd88 filled in both images (48 bytes)' "$out/mask_auto.log")" = 2 ] ||
  { echo "mask_auto: the range not named at both ends"; fail=1; }
# A C file firmware/cfs/src/cflags.txt lists builds with its own flags: aes.c's -mno-unaligned-access keeps
# rfid_sector_trailer's four byte stores, which merged would load a word stock's code never loads. A board file on
# purpose: cflags.txt lists paths inside src, the fixtures lie outside it. A path listed twice is refused.
copy "$out/cftree" && mkdir -p "$out/cftree/firmware/cfs/src" &&
  printf 'aes/aes.c -mno-unaligned-access\naes/aes.c -O0\n' > "$out/cftree/firmware/cfs/src/cflags.txt" || fail=1
rc=0
bash "$out/cftree/$d/cfs0.sh" -m 0x0802bd59-0x0802bd88:fill -t firmware/cfs/functions_aes.tsv "$out/cflags_twice" z - \
  firmware/cfs/src/aes/aes.c -- rfid_sector_trailer > "$out/cflags_twice.log" 2>&1 || rc=$?
[ "$rc" = 2 ] && grep -q -x 'firmware/cfs/src/cflags.txt: aes/aes.c listed twice' "$out/cflags_twice.log" ||
  { echo "cflags_twice: exit $rc, want 2 and the path named"; fail=1; }
echo "cflags_twice: exit $rc"
pre=(-m 0x0802bd59-0x0802bd88:fill -t firmware/cfs/functions_aes.tsv -t firmware/cfs/functions_clib.tsv
  -I firmware/cfs/include)
expect cflags 0 '^cflags firmware/cfs/src/aes/aes\.c: -mno-unaligned-access$' \
  '^CONST rfid_sector_trailer: 0 constants, all among stock.s$' '^RESULT pass$' -- \
  z - firmware/cfs/src/aes/aes.c -- rfid_sector_trailer
# A mutant's renamed copy keeps those flags: 0x69 as 0x69u changes no code and survives; built without them it would
# load the merged word and read as caught.
expect cflags_copy 1 '^mutant 1 rfid_sector_trailer .*: SURVIVED$' '^mutants caught 0/1, crashed 0$' -- \
  z "$d/cfs0_selftest_mutants.txt" firmware/cfs/src/aes/aes.c -- rfid_sector_trailer
mapfile -t records < <(find "$out"/mask_{zero_word,fill,fill_word,auto} "$out"/cflags{,_copy} -type f -name '*.txt')
python3 -I "$d/mask_check.py" "$kimg" 0x08003000 0x0802bd59 0x0802bd88 "$out"/mask_{zero_word,fill,fill_word,auto}.log \
  "$out"/cflags{,_copy}.log "${records[@]}" > "$out/mask_fill_check.log" ||
  { echo "mask_fill: mask_check: $(tail -n 1 "$out/mask_fill_check.log")"; fail=1; }
# An unlogged stub argument (x): rfid_fm15l013_check hands its probe a pointer into its own frame, logged as p its
# bytes differ by image (the control); as x it is equal, the probe's out-write still drives the retry loop, and a
# mutant that ignores the written ack is caught.
pre=(-t "$d/cfs0_selftest.tsv")
expect xarg 0 '^function selftest_08014576_c .* mismatches 0 ' '^mutants caught 1/1, crashed 0$' '^RESULT pass$' -- \
  z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest.c" -- selftest_08014576_c
expect xarg_ip 1 '^MISMATCH selftest_08014576_c#ip .*callee call [0-9]+: stub [0-9]+ \(stock 0x80144a4\) arguments' \
  -- z - "$d/cfs0_selftest.c" -- 'selftest_08014576_c#ip'
# A stub's p(N) logs N bytes: the 6-byte key the first stub writes into rfid_trailer_from_uid's frame is equal, where
# 16 bytes reach past it into frames that differ (stock: r3's top half, r4, lr; ours: r4, r5, r7). N is 1-16: p(1)
# equal, p(16) taken and as p; 0 and 17 refused.
pre=(-m 0x0802bd59-0x0802bd88:fill -t "$d/cfs0_selftest.tsv")
expect pn 0 '^function selftest_08026102 .* mismatches 0 ' '^RESULT pass$' -- \
  z - "$d/cfs0_selftest.c" -- selftest_08026102
expect pn_1 0 '^function selftest_08026102#p1 .* mismatches 0 ' '^RESULT pass$' -- \
  z - "$d/cfs0_selftest.c" -- 'selftest_08026102#p1'
for v in p16 pn16; do
  expect "pn_$v" 1 "^MISMATCH selftest_08026102#$v .*callee call [0-9]+: stub [0-9]+ \\(stock 0x802607e\\) arguments" \
    -- z - "$d/cfs0_selftest.c" -- "selftest_08026102#$v"
done
expect pn_0 2 '^RESULT refused$' -- z - "$d/cfs0_selftest.c" -- 'selftest_08026102#p0'
expect pn_17 2 '^RESULT refused$' -- z - "$d/cfs0_selftest.c" -- 'selftest_08026102#p17'
mapfile -t records < <(find "$out"/pn{,_1,_p16,_pn16} -type f -name '*.txt')
python3 -I "$d/mask_check.py" "$kimg" 0x08003000 0x0802bd59 0x0802bd88 "$out"/pn{,_1,_p16,_pn16,_0,_17}.log \
  "${records[@]}" > "$out/pn_check.log" || { echo "pn: mask_check: $(tail -n 1 "$out/pn_check.log")"; fail=1; }
# RET ! never returns: the case ends in that stub, compared as at a return but for the result, and both runs must end
# in the same stub. The assert loop ends instead of hanging, NULL ends instead of faulting, a differing line, memory
# word or PRIMASK shows, past the 64 recorded calls the stub's index alone shows, and a return after ! is refused.
pre=(-t "$d/cfs0_selftest.tsv")
expect noret 0 '^function selftest_0802011e .* cases 2000 mismatches 0 faults 0 hangs 0 ' '^RESULT pass$' -- \
  identity - -- selftest_0802011e
expect noret_z 0 '^function selftest_08017908#end .* cases 2000 mismatches 0 faults 0 hangs 0 ' '^RESULT pass$' -- \
  z - "$d/cfs0_selftest.c" -- 'selftest_08017908#end'
expect noret_args 1 '^MISMATCH selftest_08017908_line .*: callee call 0: stub 0 \(stock 0x80200ee\) arguments differ' \
  '^function selftest_08017908_line .* cases 2000 mismatches 2000 ' -- \
  z - "$d/cfs0_selftest.c" -- selftest_08017908_line
expect noret_far 1 '^MISMATCH selftest_08009168_end .*: stock ended in a stub \(signal 0 at 0x2\), ours ended' \
  '^function selftest_08009168_end .* cases 2000 mismatches 2000 ' -- z - "$d/cfs0_selftest.c" -- selftest_08009168_end
expect noret_mem 1 '^MISMATCH selftest_08011c02_mem .*: memory 0x20004a20 ' -- \
  z - "$d/cfs0_selftest.c" -- selftest_08011c02_mem
expect noret_mask 1 '^MISMATCH selftest_08017a92_mask .*: masks primask basepri faultmask stock 0 .*, ours 1 ' -- \
  z - "$d/cfs0_selftest.c" -- selftest_08017a92_mask
expect noret_bad 2 '^RESULT refused$' -- identity - -- 'selftest_0802011e#bad'
# ~N: a stub's Nth call ends the case, so a thread loop runs that many rounds: the endless print ends without a hang, a
# round the other side lacks shows, one round fewer hides it, and 0 or a second ~N is refused.
expect last 0 '^function selftest_0801d208#last .* cases 2000 mismatches 0 faults 0 hangs 0 ' '^RESULT pass$' -- \
  identity - -- 'selftest_0801d208#last'
expect last_short 1 '^MISMATCH selftest_0801d208_two .*: stock ended in a stub \(signal 0 at 0\), ours returned' \
  '^function selftest_0801d208_two .* cases 2000 mismatches 2000 ' -- z - "$d/cfs0_selftest.c" -- selftest_0801d208_two
expect last_hidden 0 '^function selftest_0801d208_two#last2 .* cases 2000 mismatches 0 faults 0 hangs 0 ' -- \
  z - "$d/cfs0_selftest.c" -- 'selftest_0801d208_two#last2'
expect last_zero 2 '^RESULT refused$' -- identity - -- 'selftest_0801d208#last0'
expect last_twice 2 '^RESULT refused$' -- identity - -- 'selftest_0801d208#last_twice'
# Ours' static helpers have no row: their mutants are judged over the rows of the functions that reach them, all caught
# when the cases get to each branch, and named when they do not.
python3 -I "$d/helper_calls_cases.py" || fail=1
expect helper_all 0 '^mutant [0-9]+ selftest_hub_part .*: exit 1, caught$' \
  '^mutants caught ([0-9]+)/\1, crashed 0, survived: none$' '^RESULT pass$' -- \
  z auto "$d/cfs0_selftest.c" -- selftest_0800856e_split
expect helper_short 1 '^mutants caught .* survived: selftest_hub_part@' '^RESULT fail$' -- \
  z auto "$d/cfs0_selftest.c" -- 'selftest_0800856e_split#feeders'
# An it block is inverted whole: its first instruction alone (a copy with the old mask) can leave the result as it was.
expect it_block 0 '^mutant [0-9]+ selftest_080054c4 0x[0-9a-f]+ \(itt\): exit 1, caught$' \
  '^mutants caught ([0-9]+)/\1, crashed 0, survived: none$' '^RESULT pass$' -- \
  z auto "$d/cfs0_selftest.c" -- selftest_080054c4
# shellcheck disable=SC2016 # cfs0.sh's own text, matched as it stands
mutant it_half '$((32 - (16 >> (${#mn} - 2))))' 16 || { echo "it_half: the mutant copy failed"; fail=1; }
cfs0=$out/it_half/$d/cfs0.sh expect it_half_mutant 1 \
  '^mutant [0-9]+ selftest_080054c4 0x[0-9a-f]+ \(itt\): exit 0, SURVIVED$' -- z auto "$d/cfs0_selftest.c" -- selftest_080054c4
# An address ours reaches from a constant stock has, and stock does not: named in the row like a constant.
expect reach_named 0 '^CONST selftest_080145be named \+0x[0-9a-f]+ 0x2000390d\+0x5 = 0x20003912: the second byte' '^RESULT pass$' -- \
  z - "$d/cfs0_selftest.c" -- selftest_080145be
sed 's/^\(selftest_080145be\t.*\); const 0x20003912: [^\t]*/\1/' "$d/cfs0_selftest.tsv" > "$out/unnamed.tsv"
pre=(-t "$out/unnamed.tsv")
expect reach_unnamed 1 '^MISMATCH selftest_080145be const: .* reaches 0x2000390d\+0x5 = 0x20003912 after following' -- \
  z - "$d/cfs0_selftest.c" -- selftest_080145be
sed 's/^\(selftest_080145be\t.*const 0x2000391\)2:/\13:/' "$d/cfs0_selftest.tsv" > "$out/stale.tsv"
pre=(-t "$out/stale.tsv")
expect reach_stale 1 '^MISMATCH selftest_080145be const: named 0x20003913 is no mismatch ' -- \
  z - "$d/cfs0_selftest.c" -- selftest_080145be
pre=(-t "$d/cfs0_selftest.tsv")
# >N@OFF: a stub writes through a pointer inside the structure its argument names: a reading that ignores the answer is
# equal without it and differs with it, and an offset off a word is refused.
expect via_none 0 '^function selftest_0800ced0_blind .* cases 2000 mismatches 0 faults 0 hangs 0 ' -- \
  z - "$d/cfs0_selftest.c" -- selftest_0800ced0_blind
expect via 1 '^MISMATCH selftest_0800ced0_blind#via .*: memory 0x2000600' -- \
  z - "$d/cfs0_selftest.c" -- 'selftest_0800ced0_blind#via'
expect via_odd 2 '^RESULT refused$' -- identity - -- 'selftest_0800ced0_blind#odd'
# __aeabi_dcmpge (fplib.c given as a C file, so no row; the c library's table pins the stock helpers fplib.c calls) on
# its ordered path: stock's unsigned compare at 0x08027332 against ours as doubles, values apart in the low word only
# (#big) and 0 against 0 (#zero); its compare mutants die.
pre=(-t "$d/cfs0_selftest_fp.tsv" -t firmware/cfs/functions_clib.tsv -I firmware/cfs/include)
expect fp_ge 0 '^function selftest_08027332#big .* mismatches 0 ' '^mutants caught 4/4, crashed 0$' '^RESULT pass$' -- \
  z "$d/cfs0_selftest_mutants.txt" "$d/cfs0_selftest_fp.c" firmware/cfs/src/clib/fplib.c -- \
  selftest_08027332 'selftest_08027332#big' 'selftest_08027332#zero'
tables=(firmware/cfs/*.tsv) images=("$kimg")
if [ -d firmware/cfs_pro ]; then
  tables+=(firmware/cfs_pro/*.tsv) images+=("${kimg%/*}/cfs6_100_G31-cfs6_236_000.bin")
  pre=(-b cfs6 -t "$d/cfs6_selftest.tsv")
  expect cfs6 0 '^cfs6 TOTAL 4000 MISMATCH 0 FUNCTIONS 2 CUT 0 WILD 0$' '^RESULT pass$' -- \
    identity - -- selftest_08006c1c selftest_0800c310
else
  echo "cfs6: left out, its source is not in this repository"
fi
pre=(-b nosuch -t "$d/cfs0_selftest.tsv")
expect noboard 2 '^unknown board nosuch$' -- identity - -- selftest_080228da
# call_diff's layout: the scan's rules on built inputs, then the scan itself over the boards' images, every ours this
# selftest built and the boards' row tables, against the call_diff this selftest built and its run region.
python3 -I "$d/layout_scan_cases.py" "$out/layout_cases" > "$out/layout_cases.log" 2>&1 || fail=1
echo "layout_cases: $(tail -n 1 "$out/layout_cases.log")"
mapfile -t ours < <(find "${out:?}" -path '*/mutant*' -prune -o -name ours.bin -type f -print | LC_ALL=C sort)
python3 -I "$d/layout_scan.py" "$d/call_diff.c" "$out/identity/call_diff" "${tables[@]}" -- \
  "${images[@]}" "${ours[@]}" > "$out/layout.log" 2>&1 || fail=1
echo "layout: $(tail -n 1 "$out/layout.log"), ours images ${#ours[@]}"
[ "$fail" = 0 ] && echo "cfs0 selftest pass" || echo "cfs0 selftest fail"
exit "$fail"
