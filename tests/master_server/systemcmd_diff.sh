#!/bin/bash
# Replay of SystemCmd.c: builds systemcmd_diff.so (SystemCmd.c with stock's -Os and _FORTIFY_SOURCE=2), runs stock
# master-server under qemu-arm-static with the shim preloaded (main never runs), exit 0 only when every case's traces
# match. --mutant ENTRY breaks our function of that stock entry (the case below); the run must then fail.
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -ge 1 ] || { echo "usage: $0 OUT_DIR [--mutant ENTRY]" >&2; exit 2; }
OUT=$(realpath -m "$1")
. tests/harness/rootfs.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
[ -f "$HEADERS/libjpeg/jpeglib.h" ] || { echo "no headers in $HEADERS: run tests/master_server/headers.sh" >&2; exit 2; }
mkdir -p "$OUT/src" "$OUT/files"
cp programs/master_server/SystemCmd/SystemCmd.c programs/master_server/include/*.h \
  tests/master_server/systemcmd_diff.c "$OUT/src/"
python3 -I programs/master_server/SystemCmd/gen_keys.py "$ROOTFS/usr/bin/master-server" "$OUT/src/SystemCmdKeys.h"
if [ "${2:-}" = --mutant ]; then
  case "${3:-}" in
    0x1a6d8c) edit='s|AES_DECRYPT);|AES_ENCRYPT);|' ;;
    0x1a6e98) edit='s|longjmp(((SystemCmdJpegError \*)cinfo->err)->jump, 1);|(void)cinfo; exit(7);|' ;;
    0x1a6eac) edit='s|= 0xff;|= 0xfe;|' ;;
    0x1a70b8) edit='s|PNG_INTERLACE_NONE|PNG_INTERLACE_ADAM7|' ;;
    0x1a73c4) edit='/^static size_t CountProtobufMessageFieldsRecursive/,/^}/ s|        count++;|        count += 2;|' ;;
    0x1a7984) edit='s|puts("decrypt error!");|puts("decrypt error");|' ;;
    0x1a7a58) edit='s|logcImpl(1, "SystemCmd/SystemCmd.c:226"|logcImpl(2, "SystemCmd/SystemCmd.c:226"|' ;;
    0x1a7af0) edit='s#REG_EXTENDED | REG_NEWLINE#REG_EXTENDED#' ;;
    0x1a7fac) edit='s|POPEN_TIMEOUT 1800|POPEN_TIMEOUT 1801|' ;;
    0x1a7fac-trim) edit='s|    if (out\[end - 1\]|    if (end > 0 \&\& out[end - 1]|' ;;
    0x1a8058) edit='s|"eth0") != NULL|"eth1") != NULL|' ;;
    0x1a8308) edit='s|json_object_is_type(value, type)|json_object_is_type(value, type + 1)|' ;;
    0x1a8484) edit='s|sem_open(semName, O_CREAT, 0777, 1)|sem_open(semName, O_CREAT, 0666, 1)|' ;;
    0x1a8624) edit='s|shm->fd = -1;|shm->fd = 0;|' ;;
    0x1a86c4) edit='s|MS_SYNC|MS_ASYNC|' ;;
    0x1a8754) edit='s|memcpy(dst, shm->map, n < shm->size ? n : shm->size);|memcpy(dst, shm->map, n < shm->size ? n + 1 : shm->size);|' ;;
    0x1a87c8) edit='s|if (shm->held) {|if (!shm->held) {|' ;;
    0x1a8bd8) edit='s|logcImpl(3, "SystemCmd/SystemCmd.c:1162"|logcImpl(2, "SystemCmd/SystemCmd.c:1162"|' ;;
    0x1a8ca8) edit='s|(56 - 8 \* i)|(48 - 8 * i)|' ;;
    0x1a8de4) edit='s|return nextValue > currentValue;|return nextValue >= currentValue;|' ;;
    0x1a8fb8) edit='s|"killall -9 app-server"|"killall -9 app-servers"|' ;;
    0x1a90cc) edit='s|"killall -9 display-server"|"killall -15 display-server"|' ;;
    0x1a91f4) edit='s|message->descriptor, 1);|message->descriptor, 0);|' ;;
    *) echo "unknown mutant entry: ${3:-none}" >&2; exit 2 ;;
  esac
  sed -i "$edit" "$OUT/src/SystemCmd.c"
  if cmp -s programs/master_server/SystemCmd/SystemCmd.c "$OUT/src/SystemCmd.c"; then echo "mutant $3 not applied" >&2; exit 3; fi
fi
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -v "$HEADERS":/headers:ro -w /w/src \
  localhost/k2-chelper-buster sh -ec '
flags="-fPIC -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror -I ."
flags="$flags -I /headers -I /headers/libjpeg -I /headers/libpng"
gcc-8 -c -Os -fno-caller-saves -D_FORTIFY_SOURCE=2 -Wno-unused-result $flags -o SystemCmd.o SystemCmd.c
gcc-8 -c -O0 $flags -o systemcmd_diff.o systemcmd_diff.c
gcc-8 -shared -o /w/systemcmd_diff.so systemcmd_diff.o SystemCmd.o -ldl'
systemd-run --user --scope --quiet --expand-environment=no -p MemoryMax=2G -p MemorySwapMax=0 -- \
  qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/systemcmd_diff.so" -E SYSTEMCMD_DIFF_DIR="$OUT/files" \
  "$ROOTFS/usr/bin/master-server" > "$OUT/result.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
tail -1 "$OUT/result.txt"
[ "$rc" = 0 ] && grep -qx "TOTAL 10 MISMATCH 0" "$OUT/result.txt"
