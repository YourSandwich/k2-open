#!/bin/bash
# Replay of the faults of Control/AppPrint.c that write a board's firmware: builds appprint_diff.so with stock's compiler
# line, runs stock master-server under qemu-arm-static with it preloaded (main never runs, no command either), exit 0 only
# when every case matches. --mutant NAME breaks one condition of our copy, --mutants each in turn: every run must then fail.
# Usage: tests/master_server/appprint_diff.sh OUT_DIR [--mutant NAME | --mutants]
set -euo pipefail
cd "$(dirname "$0")/../.."
SOURCE=programs/master_server/Control/AppPrint.c
# name <tab> sed command; each changes one line of the source.
MUTANTS="$(cat <<'LIST'
code2298	s/^    case 2298: {/    case 2299: {/
code2343	s/^    case 2343:$/    case 2342:/
code2344	s/^    case 2344:$/    case 2346:/
code2345	s/^    case 2345: {/    case 2346: {/
code2093	s/^    case 2093: {/    case 2094: {/
code2003	s/^    case 2003:$/    case 2004:/
main	/^        case 2343:/,/break;/s/upgradeBoard = 1;/upgradeBoard = 2;/
nozzle	/^        case 2344:/,/break;/s/upgradeBoard = 2;/upgradeBoard = 3;/
bed	/^        case 2345:/,/break;/s/upgradeBoard = 3;/upgradeBoard = 1;/
minute	s/now.tv_sec >= 60/now.tv_sec >= 61/
past-main	s/strstr(msg, "'mcu'") != NULL/strstr(msg, "'mcu'") == NULL/
past-nozzle	s/strstr(msg, "'mcu nozzle_mcu'") != NULL/strstr(msg, "'mcu nozzle_mcu'") == NULL/
past-bed	s/strstr(msg, "'mcu leveling_mcu'") != NULL/strstr(msg, "'mcu leveling_mcu'") == NULL/
thread	/"mcu connection timeout/,/2473/s/AppPrintUpgradeMcuThread, NULL) != 0/AppPrintUpgradeMcuThread, NULL) == 0/
thread-past	/"Rescheduled timer in the past/,/2498/s/AppPrintUpgradeMcuThread, NULL) != 0/AppPrintUpgradeMcuThread, NULL) == 0/
file	/^static void \*AppPrintUpgradeMcuThread/,/^}/s/    if (root == NULL) {/    if (root != NULL) {/
board-main	/json_object_object_get(root, "mcu0")/,/2341/s/if (board != NULL) {/if (board == NULL) {/
board-nozzle	/json_object_object_get(root, "noz0")/,/2354/s/if (board != NULL) {/if (board == NULL) {/
board-bed	/json_object_object_get(root, "bed0")/,/2367/s/if (board != NULL) {/if (board == NULL) {/
version-main	/json_object_object_get(root, "mcu0")/,/2341/s/_get_string_len(version) > 0/_get_string_len(version) >= 0/
version-nozzle	/json_object_object_get(root, "noz0")/,/2354/s/_get_string_len(version) > 0/_get_string_len(version) >= 0/
version-bed	/json_object_object_get(root, "bed0")/,/2367/s/_get_string_len(version) > 0/_get_string_len(version) >= 0/
broken-main	/2341/,/break;/s/isBroken = true;/isBroken = false;/
broken-nozzle	/2354/,/break;/s/isBroken = true;/isBroken = false;/
broken-bed	/2367/,/break;/s/isBroken = true;/isBroken = false;/
stop	s/^    if (isBroken) {/    if (!isBroken) {/
force-main	s/FORCE=mcu0/FORCE=noz0/
force-nozzle	s/FORCE=noz0/FORCE=bed0/
force-bed	s/FORCE=bed0/FORCE=mcu0/
handled	s/^    if (AppPrintAutoHandleError(code, msg) == 0) {/    if (AppPrintAutoHandleError(code, msg) != 0) {/
LIST
)"
usage() { echo "usage: $0 OUT_DIR [--mutant NAME | --mutants]; names: $(cut -f1 <<< "$MUTANTS" | tr '\n' ' ')" >&2; exit 2; }
[ $# -ge 1 ] || usage
if [ "${2:-}" = --mutants ]; then
  survived=0
  while IFS=$'\t' read -r name _; do
    rc=0
    "tests/master_server/$(basename "$0")" "$1/$name" --mutant "$name" > /dev/null || rc=$?
    # 1: the traces differ, which is what a mutant is for
    if [ "$rc" = 1 ]; then echo "killed $name"; else echo "SURVIVED $name (rc $rc)"; survived=$((survived + 1)); fi
  done <<< "$MUTANTS"
  exit $((survived > 0))
fi
OUT=$(realpath -m "$1")
. tests/harness/rootfs.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
[ -f "$HEADERS/protobuf-c/protobuf-c.h" ] || { echo "no headers in $HEADERS: run tests/master_server/headers.sh" >&2; exit 2; }
mkdir -p "$OUT/src"
cp "$SOURCE" programs/master_server/include/*.h tests/master_server/appprint_diff.c "$OUT/src/"
if [ "${2:-}" = --mutant ]; then
  edit=$(awk -F'\t' -v n="${3:-}" '$1 == n {print $2}' <<< "$MUTANTS")
  [ -n "$edit" ] || usage
  sed -i "$edit" "$OUT/src/AppPrint.c"
  [ "$(diff "$SOURCE" "$OUT/src/AppPrint.c" | grep -c '^>')" = 1 ] || { echo "mutant $3 not applied to one line" >&2; exit 3; }
elif [ $# -gt 1 ]; then
  usage
fi
# The program's data that AppPrint.c names; its functions on this path are recorders in appprint_diff.c.
mapfile -t DATA < <(awk -F'\t' '$1 == "extern" && $3 ~ /^main|__descriptor$/ {print "-Wl,--defsym=" $3 "=" $2}' \
  tests/master_server/parity/AppPrint/parity.tsv)
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -v "$HEADERS":/headers:ro -w /w/src \
  localhost/k2-chelper-buster sh -ec '
gcc-8 -std=gnu11 -shared -fPIC -O0 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror \
  -I /headers -I . -o /w/appprint_diff.so appprint_diff.c -ldl "$@"' _ "${DATA[@]}" || exit 4
rc=0
systemd-run --user --scope --quiet --expand-environment=no -p MemoryMax=2G -p MemorySwapMax=0 -- \
  timeout 120 qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/appprint_diff.so" "$ROOTFS/usr/bin/master-server" \
  > "$OUT/result.txt" 2> "$OUT/stderr.txt" || rc=$?
grep -E '^(TOTAL|COVERAGE|ERROR) ' "$OUT/result.txt" || { echo "no TOTAL line (rc $rc)"; exit 5; }
[ "$rc" = 0 ] && grep -qE '^TOTAL [0-9]+ MISMATCH 0$' "$OUT/result.txt"
