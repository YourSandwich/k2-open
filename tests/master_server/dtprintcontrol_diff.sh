#!/bin/bash
# Replay of DataTrackingPrintControl: builds dtprintcontrol_diff.so (the driver includes our
# DataTrackingPrintControl.c) with stock's compiler line, runs stock master-server 1.1.8.0 under qemu-arm-static with
# it preloaded (main never runs); exit 0 only when every step matches. --mutant ENTRY breaks our function of that
# stock 1.1.8.0 entry (the cases below); the run must then fail with MISMATCH lines. Usage:
# tests/master_server/dtprintcontrol_diff.sh OUT_DIR [--mutant ENTRY]
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -ge 1 ] || { echo "usage: $0 OUT_DIR [--mutant ENTRY]" >&2; exit 2; }
OUT=$(realpath -m "$1")
. tests/harness/rootfs.sh
mkdir -p "$OUT/src"
cp programs/master_server/Control/DataTrackingPrintControl.c \
  programs/master_server/include/{DataTrackingPrintControl,DataTrackingKeys,DataTrackingPrintLifecycle,DataTrackingUtils,ShareState,logc}.h \
  tests/master_server/dtprintcontrol_diff.c "$OUT/src/"
if [ "${2:-}" = --mutant ]; then
  case "${3:-}" in
    0x4ee00) edit='/^void DataTrackingPrintControlStart/,/^}/ s|userStop = false;|userStop = true;|' ;;
    0x4ee48) edit='/^void DataTrackingPrintControlSetUserStop/,/^}/ s|userStop = true;|userStop = false;|' ;;
    0x4ee70) edit='s|    return userStop;|    return !userStop;|' ;;
    0x4ee94) edit='s|    return endReported;|    return !endReported;|' ;;
    0x4eeb8) edit='/^void DataTrackingPrintControlMarkEnd/,/^}/ s|pauseReported = false;|pauseReported = true;|' ;;
    0x4eef0) edit='/^void DataTrackingPrintControlResumed/,/^}/ s|pauseReported = false;|pauseReported = true;|' ;;
    0x4ef18) edit='s|    case 30:|    case 31:|' ;;
    0x4f058) edit="s/next == ']'/next == ')'/" ;;
    0x4f208) edit='s|state.materialDetect == 1|state.materialDetect == 2|' ;;
    0x4f270) edit='s|    case 2945:|    case 2946:|' ;;
    0x4f470) edit='s|code > 2780 \&\& |code > 2781 \&\& |' ;;
    0x4f544) edit="s/ || \*p == ';'//" ;;
    0x4f670) edit='s|\*startMs = (int64_t)job->startTime \* 1000;|*startMs = (int64_t)job->startTime * 100;|' ;;
    0x4fb34) edit='s|(int)state.currentLayer : -1;|(int)state.currentLayer : 0;|' ;;
    0x4fca0) edit='/^void DataTrackingPrintControlCancel/,/^}/ s|pauseReported = false;|(void)0;|' ;;
    0x4fe00) edit='/^void DataTrackingPrintControlError/,/^}/ s|endReported = true;|(void)0;|' ;;
    0x4ff64) edit='s|DataTrackingPrintControlError("other");|DataTrackingPrintControlError("lost");|' ;;
    *) echo "unknown mutant entry: ${3:-none}" >&2; exit 2 ;;
  esac
  sed -i "$edit" "$OUT/src/DataTrackingPrintControl.c"
  if cmp -s programs/master_server/Control/DataTrackingPrintControl.c "$OUT/src/DataTrackingPrintControl.c"; then
    echo "mutant $3 not applied" >&2
    exit 3
  fi
fi
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -w /w/src localhost/k2-chelper-buster sh -ec '
gcc-8 -shared -fPIC -O0 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror \
  -I . -o /w/dtprintcontrol_diff.so dtprintcontrol_diff.c'
systemd-run --user --scope --quiet --expand-environment=no -p MemoryMax=2G -p MemorySwapMax=0 -- \
  timeout 300 qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/dtprintcontrol_diff.so" "$ROOTFS/usr/bin/master-server" \
  > "$OUT/result.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
tail -2 "$OUT/result.txt"
[ "$rc" = 0 ] && grep -qE '^TOTAL [0-9]+ MISMATCH 0$' "$OUT/result.txt"
