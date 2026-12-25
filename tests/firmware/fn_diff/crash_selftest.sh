#!/bin/bash
# fn_diff.sh's crash class: the two mutants of rfd0_crash_mutants.txt crash the harness (SIGBUS on an unaligned ldm,
# SIGSEGV past RAM); each must read "crashed (exit N)", none caught or SURVIVED, and the run RESULT fail.
# usage: tests/firmware/fn_diff/crash_selftest.sh <new out dir>   (exit 0 pass, 1 fail)
set -uo pipefail
cd "$(dirname "$0")/../../.." || exit 1
out=${1:?usage: crash_selftest.sh <new out dir>}
s=firmware/rfid/src
log=$out.log
rc=0
bash tests/firmware/fn_diff/fn_diff.sh "$out" z tests/firmware/fn_diff/rfd0_crash_mutants.txt "$s/microlib_string.c" -- \
  __aeabi_memcpy memset > "$log" 2>&1 || rc=$?
cat "$log"
crashed=$(grep -c -E '^mutant [0-9]+ .*, crashed \(exit (135|139)\)$' "$log")
others=$(grep -c -E '^mutant [0-9]+ .*, (caught|SURVIVED)$' "$log")
if [ "$rc" = 1 ] && [ "$crashed" = 2 ] && [ "$others" = 0 ] && grep -qx 'RESULT fail' "$log"; then
  echo "crash selftest pass"
  exit 0
fi
echo "crash selftest fail: exit $rc, crashed lines $crashed, caught or SURVIVED lines $others"
exit 1
