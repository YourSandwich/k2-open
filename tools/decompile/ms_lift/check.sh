#!/bin/bash
# check.sh NOTES SOURCE.c LO HI [NAME...]: write the file's parity table, compile it (warnings shown, not
# fatal: a draft has some) and compare each function with stock; with names, show how these differ.
set -euo pipefail
[ $# -ge 4 ] || { sed -n '2,3s/^# //p' "$0" >&2; exit 2; }
TOOL=$(realpath "$(dirname "$0")")
NOTES=$(realpath "$1")
cd "$TOOL/../../.."
PROGRAM=${K2_LIFT_PROGRAM:-master-server}
WORK=ms_lift
[ "$PROGRAM" = master-server ] || WORK=lift_${PROGRAM//-/_}
OUT=$(realpath -m "${K2_MS_LIFT:-$HOME/.cache/k2-open/$WORK}")/out
STEM=$(basename "${2%.*}")
python3 "$TOOL/table.py" "$NOTES" "$2" "$3" "$4"
TABLE=$(cd "$TOOL" && python3 -c "import paths; print(paths.table('$STEM'))")
rm -f -- "$OUT/$STEM.o"
K2_MS_WERROR='' K2_MS_PROGRAM=$PROGRAM tests/master_server/build.sh "$OUT" "$2" 2>&1 > /dev/null |
  command grep -E 'error:|warning:' | cut -c1-200 | head -40 || true
[ -f "$OUT/$STEM.o" ] || { echo "$2 did not compile" >&2; exit 1; }
python3 "$TOOL/compare.py" "$TABLE" "$OUT" "${@:5}"
