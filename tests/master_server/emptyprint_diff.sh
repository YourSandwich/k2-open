#!/bin/bash
# Replay of EmptyPrintDetect.c: builds emptyprint_diff.so with stock's compiler line (ours linked to stock's
# Controller slot and GcodeCmd descriptor by address), runs stock master-server under qemu-arm-static with the shim
# preloaded (main never runs), exit 0 only when every step's traces match and the script reached the fault and the
# pause frame. --mutant ENTRY breaks our function of that stock entry (the cases below); the run must then fail.
# Usage: tests/master_server/emptyprint_diff.sh OUT_DIR [--mutant ENTRY]
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -ge 1 ] || { echo "usage: $0 OUT_DIR [--mutant ENTRY]" >&2; exit 2; }
OUT=$(realpath -m "$1")
. tests/harness/rootfs.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
[ -f "$HEADERS/protobuf-c/protobuf-c.h" ] || { echo "no headers in $HEADERS: run tests/master_server/headers.sh" >&2; exit 2; }
mkdir -p "$OUT/src"
cp programs/master_server/Control/EmptyPrintDetect.c programs/master_server/include/*.h \
  tests/master_server/emptyprint_diff.c "$OUT/src/"
if [ "${2:-}" = --mutant ]; then
  case "${3:-}" in
    0xaaf10) edit='s|if (value == enable)|if (value != enable)|' ;;
    0xaaf8c) edit='s|    epd.reported = 0;|    epd.reported = 1;|' ;;
    0xaafd4) edit='s|epd.times, epd.eDistance, epd.xyMove,|epd.eDistance, epd.times, epd.xyMove,|' ;;
    0xab098) edit='s|    pthread_cond_signal(&epd.cond);|    pthread_cond_broadcast(\&epd.cond);|' ;;
    0xab0c8) edit='s|clock_gettime(CLOCK_MONOTONIC, &now);|clock_gettime(CLOCK_REALTIME, \&now);|' ;;
    0xab138) edit='s|if (epd.times > 5 \&\& |if (epd.times > 4 \&\& |' ;;
    0xab544) edit='/^void EmptyPrintDetectStart/,/^}/ s|    memset(&epd, 0, sizeof(epd));|    (void)0;|' ;;
    0xab640) edit='/^void EmptyPrintDetectStop/,/^}/ s|    epd.running = 0;|    (void)0;|' ;;
    0xab6c8) edit='s|if (epd.xyMove > 2)|if (epd.xyMove > 3)|' ;;
    0xab7c4) edit='s|if (mileage != epd.mileage)|if (mileage == epd.mileage)|' ;;
    0xab8a8) edit='/^void EmptyPrintDetectSetBoxId/,/^}/ s|        epd.times = 0;|        (void)0;|' ;;
    0xab93c) edit='s|    if (useUp)|    if (!useUp)|' ;;
    0xab9b8) edit='s|    return boxId;|    return boxId + 1;|' ;;
    *) echo "unknown mutant entry: ${3:-none}" >&2; exit 2 ;;
  esac
  sed -i "$edit" "$OUT/src/EmptyPrintDetect.c"
  if cmp -s programs/master_server/Control/EmptyPrintDetect.c "$OUT/src/EmptyPrintDetect.c"; then echo "mutant $3 not applied" >&2; exit 3; fi
fi
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -v "$HEADERS":/headers:ro -w /w/src \
  localhost/k2-chelper-buster sh -ec '
gcc-8 -shared -fPIC -O0 -fwrapv -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror \
  -I . -I /headers -o /w/emptyprint_diff.so emptyprint_diff.c EmptyPrintDetect.c -lpthread -ldl \
  -Wl,--defsym=mainControllerHandle=0x46472c -Wl,--defsym=gcode_cmd__descriptor=0x1b5f9c'
systemd-run --user --scope --quiet --expand-environment=no -p MemoryMax=2G -p MemorySwapMax=0 -- \
  timeout 600 qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/emptyprint_diff.so" "$ROOTFS/usr/bin/master-server" \
  > "$OUT/result.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
tail -2 "$OUT/result.txt"
[ "$rc" = 0 ] && grep -qE '^TOTAL [0-9]+ MISMATCH 0$' "$OUT/result.txt"
