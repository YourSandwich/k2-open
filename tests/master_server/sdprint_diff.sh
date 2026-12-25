#!/bin/bash
# Replay of Control/AppModeSdPrint.c: builds sdprint_diff.so with stock's compiler line, runs stock master-server
# under qemu-arm-static with the shim preloaded (main never runs), exit 0 only when every case matches. --mutant NAME
# breaks one function of our copy; each run must then fail. OUT_DIR also holds the flow JSON files.
set -euo pipefail
cd "$(dirname "$0")/../.."
MUTANTS="recv|wait|timeout|flush|script|fast|method|reset|powerloss|tcmd|flow|safemove|setpos|foreign|plate|strain|chute|zchange|belttest|beltcheck|needwait|bedmesh|prepare|enter|run|stopready|stop|exit"
usage() { echo "usage: $0 OUT_DIR [--mutant $MUTANTS]" >&2; exit 2; }
[ $# -ge 1 ] || usage
OUT=$(realpath -m "$1")
. tests/harness/rootfs.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
SRC=$OUT/src/AppModeSdPrint.c
mkdir -p "$OUT/src" "$OUT/Base/PluginGcode"
cp programs/master_server/Base/PluginGcode/gcode_point.h "$OUT/Base/PluginGcode/"
cp programs/master_server/Control/AppModeSdPrint.c programs/master_server/include/*.h tests/master_server/sdprint_diff.c "$OUT/src/"
mutate() {
  sed -i "$1" "$SRC"
  [ "$(grep -cF -- "$2" "$SRC")" = 1 ] || { echo "mutant not applied" >&2; exit 3; }
}
case "${2:-} ${3:-}" in
  " ") ;;
  "--mutant recv") mutate 's/if (msg.mtype != 0)/if (msg.mtype == 0)/' 'if (msg.mtype == 0)' ;;
  "--mutant wait") mutate '/^int CmdSyncWait/,/^}/s/usleep(10000)/usleep(1000)/' 'usleep(1000);' ;;
  "--mutant timeout") mutate 's/>= timeout)/> timeout)/' '> timeout)' ;;
  "--mutant flush") mutate 's/(&recv, SD_PRINT_SYNC_MTYPE, IPC_NOWAIT) <= 0)/(\&recv, SD_PRINT_SYNC_MTYPE, IPC_NOWAIT) != 0)/' 'IPC_NOWAIT) != 0)' ;;
  "--mutant script") mutate '/^void SdPrintGcodeScript/,/^}/s|"gcode/script"|"gcode/scripts"|' '"gcode/scripts"' ;;
  "--mutant fast") mutate 's|"gcode/fast_script"|"gcode/fast_scripts"|' '"gcode/fast_scripts"' ;;
  "--mutant method") mutate 's/PrintControlQueueRequest(method, params, SD_PRINT_SYNC_MTYPE, MASTER_CORE_ORIGIN)/PrintControlQueueRequest(method, params, SD_PRINT_SYNC_MTYPE, 0)/' \
    'PrintControlQueueRequest(method, params, SD_PRINT_SYNC_MTYPE, 0)' ;;
  "--mutant reset") mutate 's|/ 1000.0 + 0.0|/ 100.0 + 0.0|' '/ 100.0 + 0.0' ;;
  "--mutant powerloss") mutate 's/materialDetect == 1)/materialDetect == 2)/' 'materialDetect == 2)' ;;
  "--mutant tcmd") mutate 's/strlen(colorToMaterial) == 7/strlen(colorToMaterial) == 8/' 'strlen(colorToMaterial) == 8' ;;
  "--mutant flow") mutate 's/double value = 0.044;/double value = 0.045;/' 'double value = 0.045;' ;;
  "--mutant safemove") mutate 's/double eps = 1e-6;/double eps = 1e-5;/' 'double eps = 1e-5;' ;;
  "--mutant setpos") mutate 's/"SET_POSITION Z=%f"/"SET_POSITION Z=%.2f"/' '"SET_POSITION Z=%.2f"' ;;
  "--mutant foreign") mutate 's/int foreignBodyLimit = 2;/int foreignBodyLimit = 3;/' 'int foreignBodyLimit = 3;' ;;
  "--mutant plate") mutate 's/AppPrintCopyCameraImages(7);/AppPrintCopyCameraImages(6);/' 'AppPrintCopyCameraImages(6);' ;;
  "--mutant strain") mutate 's/AppPrintSetFault(0x212,/AppPrintSetFault(0x213,/' 'AppPrintSetFault(0x213,' ;;
  "--mutant chute") mutate 's|(int)devMaxSizeX / 2,|(int)devMaxSizeX / 3,|' '(int)devMaxSizeX / 3,' ;;
  "--mutant zchange") mutate 's/return fabs(change);/return change;/' 'return change;' ;;
  "--mutant belttest") mutate 's/int ret = -3;/int ret = -4;/' 'int ret = -4;' ;;
  "--mutant beltcheck") mutate 's/SdPrintBeltMdlTest("mdly")/SdPrintBeltMdlTest("mdlz")/' 'SdPrintBeltMdlTest("mdlz")' ;;
  "--mutant needwait") mutate 's/if (proportion > prtouch/if (proportion >= prtouch/' 'if (proportion >= prtouch' ;;
  "--mutant bedmesh") mutate 's/  if (ai.flowdetect != 0 || ai.flow_em_detect != 0)$/  if (ai.flowdetect != 0)/' 'if (ai.flowdetect != 0)' ;;
  "--mutant prepare") mutate 's/ShareStateAddPrepareStep(40);/ShareStateAddPrepareStep(41);/' 'ShareStateAddPrepareStep(41);' ;;
  "--mutant enter") mutate 's/    ShareStateSetPrepareStage(0);/    ShareStateSetPrepareStage(99);/' 'ShareStateSetPrepareStage(99);' ;;
  "--mutant run") mutate 's/DataTrackingEnvSnapshot(600);/DataTrackingEnvSnapshot(60);/' 'DataTrackingEnvSnapshot(60);' ;;
  "--mutant stopready") mutate 's/ShareStateGetDeviceState().klipperPrint == 1)/ShareStateGetDeviceState().klipperPrint == 3)/' 'klipperPrint == 3)' ;;
  "--mutant stop") mutate 's/    if (stopReadyBusy != 0) {/    if (stopReadyBusy == 2) {/' 'stopReadyBusy == 2' ;;
  "--mutant exit") mutate 's/DataTrackingSendKey714(2, 4, 1);/DataTrackingSendKey714(2, 4, 0);/' 'DataTrackingSendKey714(2, 4, 0);' ;;
  *) usage ;;
esac
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -v "$HEADERS":/headers:ro -w /w/src \
  localhost/k2-chelper-buster sh -ec '
gcc-8 -shared -fPIC -O0 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror \
  -I /headers -I . -o /w/sdprint_diff.so sdprint_diff.c'
rc=0
systemd-run --user --scope --quiet --expand-environment=no -p MemoryMax=2G -p MemorySwapMax=0 -- \
  qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/sdprint_diff.so" -E K2_SDPRINT_DIR="$OUT" \
  "$ROOTFS/usr/bin/master-server" > "$OUT/result.txt" 2> "$OUT/stderr.txt" || rc=$?
queue=$(sed -n 's/^QUEUE \([0-9][0-9]*\)$/\1/p' "$OUT/result.txt")
if [ -n "$queue" ] && ! grep -qx QUEUE_REMOVED "$OUT/result.txt"; then
  ipcrm -q "$queue" || echo "queue $queue not removed" >&2
fi
cases=$(grep -c -E '^(OK|MISMATCH) ' "$OUT/result.txt" || true)
grep -E '^(TOTAL|ERROR) ' "$OUT/result.txt" || echo "no TOTAL line (rc $rc)"
[ "$rc" = 0 ] && [ "$cases" -gt 0 ] && grep -qx "TOTAL $cases MISMATCH 0" "$OUT/result.txt"
