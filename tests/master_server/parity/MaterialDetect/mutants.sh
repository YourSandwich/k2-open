#!/bin/bash
# Mutants of MaterialDetect.c against its replay: each must make replay.py exit 1 with a FAIL line (a failed build
# is no catch). Usage: tests/master_server/parity/MaterialDetect/mutants.sh SCRATCH LOG...
set -euo pipefail
cd "$(dirname "$0")/../../../.."
[ $# -ge 2 ] || { echo "usage: $0 SCRATCH LOG..." >&2; exit 2; }
S=$(realpath -m "$1")
shift
src=programs/master_server/Control/MaterialDetect.c
mkdir -p "$S"
declare -A M=(
  [store_before_log]='s|^\(    logcImpl(1, "Control/MaterialDetect.c:82".*\)$|    md.detector[detector] = status;\n\1|'
  [enable_test_inverted]='s|^    if (!md.boxEnable) {$|    if (md.boxEnable) {|'
  [selected_value]='/^static void MaterialDetectUpdateSelected/,/^}/s|MaterialDetectSetSelected(1);|MaterialDetectSetSelected(0);|'
  [printstart_no_guard]='/^void MaterialDetectPrintStart/,/^}/s|if (md.isPrint != 0)$|if (0)|'
  [boxstatus_no_isprint]='s|else if (md.isPrint != 0)$|else if (1)|'
  [printend_noop]='/^void MaterialDetectPrintEnd/,/^}/s|md.isPrint = 0;|{}|'
  [setstatus_share_always]='s|^            if (detected == 0)$|            if (1)|'
  [boxenable_no_store]='s|^        md.boxEnable = enable;$|        {}|'
  [printstart_status_inverted]='/^void MaterialDetectPrintStart/,/^}/s|if (md.boxMaterialStatus == 0)|if (md.boxMaterialStatus != 0)|'
)
failed=0
for name in $(printf '%s\n' "${!M[@]}" | sort); do
  out=$S/mut_$name.c
  sed -e "${M[$name]}" "$src" > "$out"
  if cmp -s "$src" "$out"; then
    echo "$name: mutant not applied"
    failed=1
    continue
  fi
  rc=0
  python3 -I tests/master_server/parity/MaterialDetect/replay.py --source "$out" "$@" > "$S/mut_$name.log" 2>&1 || rc=$?
  if [ $rc -eq 1 ] && grep -q ': FAIL' "$S/mut_$name.log"; then
    echo "$name: caught ($(grep -c ': FAIL' "$S/mut_$name.log") FAIL lines)"
  else
    echo "$name: rc $rc without a FAIL line, not caught"
    failed=1
  fi
done
exit $failed
