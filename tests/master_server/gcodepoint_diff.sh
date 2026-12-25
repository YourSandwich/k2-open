#!/bin/bash
# Replay of gcode_point.c: builds gcodepoint_diff.so with stock's compiler line, writes the corpus, runs stock
# master-server under qemu-arm-static with the shim preloaded (main never runs), exit 0 only when every case matches.
# --mutant NAME breaks one function of our copy (see usage); each must fail. Exit 3: not stock's 1.1.8.0 binary, or no
# mutant. Usage: tests/master_server/gcodepoint_diff.sh OUT_DIR [--mutant NAME]
set -euo pipefail
cd "$(dirname "$0")/../.."
usage="usage: $0 OUT_DIR [--mutant parse|move|interp|layer|end|walk|json|range|valid|check|swap|print|max|min|getrange|"
usage+="offset|count|alloc|free|head|head-zero|alloc62|parsenull|readnull|interp214|unchecked|noinject]"
[ $# -ge 1 ] || { echo "$usage" >&2; exit 2; }
OUT=$(realpath -m "$1")
. tests/harness/rootfs.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
[ -f "$HEADERS/json-c/json.h" ] || { echo "no headers in $HEADERS: run tests/master_server/headers.sh" >&2; exit 2; }
mkdir -p "$OUT/src" "$OUT/corpus"
cp programs/master_server/Base/PluginGcode/gcode_point.[ch] programs/master_server/include/*.h \
  tests/master_server/gcodepoint_diff.c "$OUT/src/"
mutate() {
  sed -i "$1" "$OUT/src/${3:-gcode_point.c}"
  [ "$(grep -cF "$2" "$OUT/src/${3:-gcode_point.c}")" = 1 ] || { echo "mutant not applied" >&2; exit 3; }
}
head='s/(int)(pos->data\.\([xyz]\) \* 1000\.0f)/(\&pos->list == head ? 0 : &)/'
headMark='(&pos->list == head ? 0 : (int)(pos->data.z * 1000.0f))'
unchecked='s/^ *point = GcodePointAlloc();$/&\n                if (point == NULL)\n                    return -1;/'
case "${2:-} ${3:-}" in
  " ") ;;
  "--mutant parse") mutate "s/if (c == ';')/if (c == '#')/" "if (c == '#')" ;;
  "--mutant move") mutate 's/strncmp(line, "G1", 2)/strncmp(line, "G2", 2)/' 'strncmp(line, "G2", 2)' ;;
  "--mutant interp") mutate 's/for (i = 1; i < count; i++)/for (i = 2; i < count; i++)/' 'for (i = 2; i <' ;;
  "--mutant layer") mutate 's/size < 20 ||/size < 21 ||/' 'size < 21 ||' ;;
  "--mutant walk") mutate 's/(pos, n, head->next, list)/(pos, n, head->next->prev, list)/' \
    '(pos, n, head->next->prev, list)' ;;
  "--mutant json") mutate 's/(int)(pos->data.y \* 1000.0f)/(int)(pos->data.y * 100.0f)/' \
    '(int)(pos->data.y * 100.0f)' ;;
  "--mutant range") mutate 's/maxY = GcodePointMax(maxY,/maxY = GcodePointMin(maxY,/' 'maxY = GcodePointMin(maxY,' ;;
  "--mutant valid") mutate 's/modelMinY < 0.0001)/modelMinY < 0.001)/' 'modelMinY < 0.001)' ;;
  "--mutant check") mutate 's/moveYOffset >= Share/moveYOffset > Share/' 'moveYOffset > Share' ;;
  "--mutant print") mutate 's/pos->data.e, pos->data.f);/pos->data.f, pos->data.e);/' 'pos->data.f, pos->data.e);' ;;
  "--mutant end") mutate 's/if (isLow || count > 20) {/if (isLow || count > 21) {/' 'count > 21' ;;
  "--mutant swap") mutate 's/moveXOffset >= \(.*\)stepperXMax/moveXOffset >= \1stepperYMax/
    s/moveYOffset >= \(.*\)stepperYMax/moveYOffset >= \1stepperXMax/' \
    'moveYOffset >= ShareStateGetUpdataPara().stepperX' ;;
  "--mutant max") mutate 's/return a > b ? a : b;/return a >= b ? a : b;/' 'a >= b ?' ;;
  "--mutant min") mutate 's/return a < b ? a : b;/return a <= b ? a : b;/' 'a <= b ?' ;;
  "--mutant getrange") mutate 's/\*minX = modelMinX;/*minX = modelMinY;/' '*minX = modelMinY;' ;;
  "--mutant offset") mutate 's/moveYOffset = y;/moveYOffset = -y;/' 'moveYOffset = -y;' ;;
  "--mutant count") mutate 's/int count = 0;/int count = 1;/' 'int count = 1;' ;;
  "--mutant alloc") mutate 's/    point->list.prev = NULL;/    point->data.extrude = true;/' 'data.extrude = true;' ;;
  "--mutant free") mutate 's/        free(pos);/        free(pos);\n        n = RING_RECORD(head, GcodePoint, list);/' \
    'n = RING_RECORD(head, GcodePoint, list);' ;;
  "--mutant head") mutate "$head" "$headMark" ;;
  # head-zero: head with the fixture's point zeroed must pass, so the fixture is what makes head fail.
  "--mutant head-zero") mutate "$head" "$headMark"
    mutate 's/knownPoint = {.x = 1.5f, .y = 2.5f, .z = 3.5f};/knownPoint = {0};/' 'knownPoint = {0};' \
      gcodepoint_diff.c ;;
  "--mutant alloc62") mutate 's/logcImpl(2, \(".*:62"\)/logcImpl(1, \1/' \
    'logcImpl(1, "Base/PluginGcode/gcode_point.c:62"' ;;
  "--mutant parsenull") mutate '/Parse(char/,/^}/ s/^    if (point == NULL)$/    if (point == (void *)1)/' \
    '(point == (void *)1)' ;;
  "--mutant readnull") mutate 's/^            if (point == NULL) {$/            if (point == (void *)2) {/' \
    '(point == (void *)2)' ;;
  "--mutant interp214") mutate 's/logcImpl(2, \(".*:214"\)/logcImpl(1, \1/' \
    'logcImpl(1, "Base/PluginGcode/gcode_point.c:214"' ;;
  "--mutant unchecked") mutate "$unchecked" '                if (point == NULL)' ;;
  # noinject: the failure mode never armed, so every alloc row must fail its reached check.
  "--mutant noinject") mutate 's/failAt = job.failAt;/failAt = job.failAt * 0;/' 'failAt = job.failAt * 0;' \
    gcodepoint_diff.c ;;
  *) echo "$usage" >&2; exit 2 ;;
esac
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -v "$HEADERS":/headers:ro -w /w/src \
  localhost/k2-chelper-buster sh -ec '
gcc-8 -shared -fPIC -O0 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror \
  -I /headers -o /w/gcodepoint_diff.so gcodepoint_diff.c gcode_point.c -ldl'
c=$OUT/corpus
header() { printf '; generated by the replay\nM104 S200\nG28\nG92 E0\n'; }
moves() {
  local i
  for ((i = 1; i <= $1; i++)); do printf 'G1 X%d Y%d E%d.5\n' $((i * 7 % 40 + 10)) $((i * 13 % 40 + 10)) "$i"; done
}
long=$(printf 'x%.0s' $(seq 1 1100))
{ header; echo 'G1 Z0.2 F3000'; moves 25; echo 'G1 Z0.4'; echo 'G1 X5 Y5 E30'; moves 3; } > "$c/layer_change.gcode"
{ header; echo 'G1 Z0.2 F3000'; moves 5; echo ';End of Gcode'; } > "$c/end_low.gcode"
{ header; echo 'G1 Z0.6 F3000'; moves 25; echo ';End of Gcode'; } > "$c/end_high_many.gcode"
{ header; echo 'G1 Z0.6 F3000'; moves 5; echo ';End of Gcode'; } > "$c/end_high_few.gcode"
{ echo '; no M104'; echo 'G28'; echo 'G1 Z0.2'; moves 25; echo ';End'; } > "$c/no_m104.gcode"
{ header; echo 'G1 Z0.2 F3000'; moves 25; } > "$c/eof_no_end.gcode"
for n in 19 20; do
  { header; echo 'G1 Z0.2'; moves $((n - 1)); echo 'G1 Z0.4'; echo 'G1 X5 Y5 E30'; moves 22; echo ';End'; } \
    > "$c/change_at_$n.gcode"
done
{ header; echo 'G1 Z0.0001'; moves 25; echo 'G1 Z0.4'; echo 'G1 X5 Y5 E30'; moves 22; echo ';End'; } \
  > "$c/first_height_0.0001.gcode"
{ header; echo 'G1 Z0.2'; printf 'G1 X10 Y10 E1 ; comment\nG1 X20 Y10 E2;inline\nG1 E-0.8 F2400\nG1 E0.8\n'
  printf 'G0 X30 Y30\nG10\nG11\ng1 x40 y40 e3\nG1\tX15\tY15 E4\nG1 X40 Y40 E5\n G1 X41 Y41 E6\n'; moves 20
  echo ';End'; } > "$c/comments_retracts.gcode"
{ header; echo 'G1 Z0.2'; printf 'G1 Xnan Y10 E1\nG1 X10 Y10 E2\nG1 X20 Y20 E3 F1e999\n'; moves 20; echo ';End'; } \
  > "$c/nan_values.gcode"
{ header; echo 'G1 Z0.2'; moves 3; printf ';%s' "${long:0:1022}"; echo 'G1 X33 Y33 E7'
  printf 'G1 X34 Y34 E8 ;%s\n' "$long"; moves 20; echo ';End'; } > "$c/long_lines.gcode"
{ header; echo 'G1 Z0.2'; moves 22; echo ';End'; } | sed 's/$/\r/' > "$c/crlf.gcode"
{ header; echo 'G1 Z0.2'; echo 'G1 X10 Y10 E1'; echo ';End'; } > "$c/one_point.gcode"
{ header; echo 'G1 Z0.2'; echo 'G1 X10 Y10 E1'; echo 'G1 X12 Y10 E2'; echo ';End'; } > "$c/two_points.gcode"
{ header; echo 'G1 Z0.2'; echo 'G1 X10 Y10 E1'; echo 'G1 X10 Y10 E2'; echo ';End'; } > "$c/zero_distance.gcode"
{ printf 'G92 E0\nM104 S200\nG92 E0\nM104 S210\nG1 Z0.2\n'; moves 5; echo ';End'; } > "$c/g92_order.gcode"
: > "$c/empty.gcode"
for n in 20 21; do
  { header; echo 'G1 Z0.6 F3000'; moves $n; echo ';End of Gcode'; } > "$c/end_high_$n.gcode"
done
{ header; echo 'G1 Z0.5 F3000'; moves 5; echo ';End of Gcode'; } > "$c/end_at_0.5.gcode"
{ header; echo 'G1 Z0.2'; moves 5; echo 'G1 Znan'; moves 25; echo ';End'; } > "$c/z_nan.gcode"
{ header; echo 'G1 Z0.2'; moves 25; echo 'G1 Zinf'; echo 'G1 X5 Y5 E30'; moves 3; } > "$c/z_inf.gcode"
{
  for f in layer_change end_low end_high_many end_high_few no_m104 eof_no_end change_at_19 change_at_20 \
           first_height_0.0001 comments_retracts nan_values long_lines crlf one_point two_points zero_distance \
           g92_order empty end_high_20 end_high_21 end_at_0.5 z_nan z_inf; do
    echo "1 $c/$f.gcode"
  done
  printf '0.5 %s\n5 %s\n-1 %s\nnan %s\n0 %s\n' "$c/layer_change.gcode" "$c/layer_change.gcode" "$c/layer_change.gcode" \
    "$c/layer_change.gcode" "$c/zero_distance.gcode"
  echo "1 $c/missing.gcode"
  echo "1 NULL"
} > "$OUT/list"
echo "b54803954b106ccf8aa0ced0b6fbee8b995bd7d0da07b64f4a145d9569f3c36e  $ROOTFS/usr/bin/master-server" |
  sha256sum -c --quiet - || { echo "$ROOTFS/usr/bin/master-server is not stock's 1.1.8.0" >&2; exit 3; }
systemd-run --user --scope --quiet --expand-environment=no -p MemoryMax=2G -p MemorySwapMax=0 -- \
  timeout 300 qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/gcodepoint_diff.so" -E K2_GPT_LIST="$OUT/list" \
  -E K2_GPT_STOCK_JSON="$OUT/stock.json" -E K2_GPT_OUR_JSON="$OUT/ours.json" \
  -E K2_GPT_FAIL_FILE="$c/layer_change.gcode" \
  "$ROOTFS/usr/bin/master-server" > "$OUT/result.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
expected=$(( 2 * $(wc -l < "$OUT/list") + 74 ))
tail -1 "$OUT/result.txt"
[ "$rc" = 0 ] && grep -qx "TOTAL $expected MISMATCH 0" "$OUT/result.txt"
