#!/bin/bash
# Break the kernel's configuration on purpose and require the box check to see it: another tick rate, the timer thread
# left out, another main thread stack. Each builds an image and boots it against stock's record. GPLv3.
# usage: firmware/cfs/image/config_mutants.sh STOCK_BIN OUT STOCK_RECORDS   (a 'boot' run's stock.jsonl)
# exit 0 every break is seen, 1 one is not, else a step failed. OUT must not exist.
set -euo pipefail
[ $# -eq 3 ] || { echo "usage: $0 STOCK_BIN OUT STOCK_RECORDS" >&2; exit 2; }
here=$(cd -- "$(dirname -- "$0")" && pwd)
[ ! -e "$2" ] || { echo "$0: $2 exists" >&2; exit 2; }
mkdir -p -- "$2"
out=$(realpath -- "$2")
survived=0

# mutant NAME SED_SCRIPT WANT: the check must fail with a FAIL line matching WANT, not for another reason.
mutant() {
    local rc=0
    mkdir -- "$out/$1"
    sed -E "$2" "$here/port/rtconfig.h" > "$out/$1/rtconfig.h"
    ! cmp -s -- "$here/port/rtconfig.h" "$out/$1/rtconfig.h" || { echo "$0: $1 changes nothing" >&2; exit 2; }
    CFS0_RTCONFIG=$out/$1 "$here/build.sh" "$stock" "$out/$1/build" > "$out/$1/build.txt"
    python3 "$here/box_check.py" "$stock" "$out/$1/build" "$out/$1/run" boot "$records" > "$out/$1/check.txt" || rc=$?
    if [ "$rc" = 1 ] && grep -q "^FAIL $3" "$out/$1/check.txt"; then
        echo "seen     $1: $(grep -m 1 "^FAIL $3" "$out/$1/check.txt" | cut -c1-100)"
    elif [ "$rc" -le 1 ]; then
        echo "NOT SEEN $1: see $out/$1/check.txt"
        survived=1
    else
        echo "$0: $1: the run failed" >&2
        exit 2
    fi
}
stock=$(realpath -- "$1")
records=$(realpath -- "$3")
mutant tick 's/^#define RT_TICK_PER_SECOND 1000 /#define RT_TICK_PER_SECOND 500 /' systick_reload
mutant no_timer_thread '/^#define RT_USING_TIMER_SOFT/d' threads
mutant main_stack 's/^#define RT_MAIN_THREAD_STACK_SIZE 2048 /#define RT_MAIN_THREAD_STACK_SIZE 3072 /' threads
exit "$survived"
