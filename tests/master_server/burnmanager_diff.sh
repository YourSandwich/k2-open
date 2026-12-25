#!/bin/bash
# Replay of BurnManager.c: builds burnmanager_diff.so with stock's compiler line, runs stock master-server under
# qemu-arm-static with the shim preloaded (main never runs), exit 0 only when every scenario's traces match. --mutant
# ENTRY breaks our function of that stock entry (the case below); the run must then fail.
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -ge 1 ] || { echo "usage: $0 OUT_DIR [--mutant ENTRY]" >&2; exit 2; }
OUT=$(realpath -m "$1")
. tests/harness/rootfs.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
[ -f "$HEADERS/protobuf-c/protobuf-c.h" ] || { echo "no headers in $HEADERS: run tests/master_server/headers.sh" >&2; exit 2; }
mkdir -p "$OUT/src"
cp programs/master_server/Burn/BurnManager.c programs/master_server/include/*.h tests/master_server/burnmanager_diff.c "$OUT/src/"
if [ "${2:-}" = --mutant ]; then
  case "${3:-}" in
    0x41334) edit='s|BurnManager.c:46", "dialogue|BurnManager.c:46", "dialog|' ;;
    0x413c0) edit='s|logcImpl(2, "Burn/BurnManager.c:60"|logcImpl(1, "Burn/BurnManager.c:60"|' ;;
    0x4144c) edit='s|if (size > 0)|if (size >= 0)|' ;;
    0x41588) edit='s|BURN_MSG_TEXT, 0, IPC_NOWAIT)|BURN_MSG_TEXT, 0, 0)|' ;;
    0x415fc) edit='s|usleep(10000)|usleep(10001)|' ;;
    0x41718) edit='s|post = BurnManagerPost|post = BurnManagerSendToServer|' ;;
    0x417b4) edit='s|msgsnd(burnQueueIn,|msgsnd(burnQueueOut,|' ;;
    0x41868) edit='s|msgsnd(burnQueueOut, msg, size, IPC_NOWAIT)|msgsnd(burnQueueOut, msg, size, 0)|' ;;
    *) echo "unknown mutant entry: ${3:-none}" >&2; exit 2 ;;
  esac
  sed -i "$edit" "$OUT/src/BurnManager.c"
  if cmp -s programs/master_server/Burn/BurnManager.c "$OUT/src/BurnManager.c"; then echo "mutant $3 not applied" >&2; exit 3; fi
fi
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -v "$HEADERS":/headers:ro -w /w/src \
  localhost/k2-chelper-buster sh -ec '
gcc-8 -shared -fPIC -O0 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror \
  -I . -I /headers -o /w/burnmanager_diff.so burnmanager_diff.c BurnManager.c -lpthread -ldl'
systemd-run --user --scope --quiet --expand-environment=no -p MemoryMax=2G -p MemorySwapMax=0 -- \
  qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/burnmanager_diff.so" "$ROOTFS/usr/bin/master-server" \
  > "$OUT/result.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
tail -1 "$OUT/result.txt"
[ "$rc" = 0 ] && grep -qx "TOTAL 4 MISMATCH 0" "$OUT/result.txt"
