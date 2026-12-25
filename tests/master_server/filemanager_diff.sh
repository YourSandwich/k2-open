#!/bin/bash
# Replay of FileManager.c: builds filemanager_diff.so (FileManager.c with stock's -Os line), runs stock master-server
# 1.1.8.0 under qemu-arm-static with the shim preloaded (main never runs) inside bwrap, the host read-only, /mnt and
# /tmp scratch; exit 0 only when every case matches. --mutant N (1-4) breaks one kind; the run must fail. Usage:
# tests/master_server/filemanager_diff.sh OUT_DIR [--mutant N]
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -ge 1 ] || { echo "usage: $0 OUT_DIR [--mutant N]" >&2; exit 2; }
OUT=$(realpath -m "$1")
. tests/harness/rootfs.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
[ -f "$HEADERS/json-c/json.h" ] || { echo "no headers in $HEADERS: run tests/master_server/headers.sh" >&2; exit 2; }
mkdir -p "$OUT/src" "$OUT/scratch/home" "$OUT/scratch/tmp" "$OUT/scratch/udisk"
cp programs/master_server/ConfigFile/FileManager.c programs/master_server/include/*.h tests/master_server/filemanager_diff.c "$OUT/src/"
# One GETTER(stock entry, our name, slot bytes or 0 for a literal) per getter row of the parity table.
awk -F'\t' 'NR == FNR { if ($0 ~ /^const char \*FileManagerGet/) { sub(/^const char \*/, ""); sub(/\(.*/, ""); lit[$0] = 1 }
                         next }
            $1 == "func" && $4 ~ /^FileManagerGet/ && $4 != "FileManagerGetFileSize" {
              printf "GETTER(%s, %s, %d)\n", $2, $4, ($4 in lit) ? 0 : 256 }' \
  programs/master_server/include/FileManager.h tests/master_server/parity/FileManager/parity.tsv > "$OUT/src/getters.inc"
[ "$(wc -l < "$OUT/src/getters.inc")" = 188 ] || { echo "getters.inc: $(wc -l < "$OUT/src/getters.inc") rows, want 188" >&2; exit 2; }
if [ "${2:-}" = --mutant ]; then
  case "${3:-}" in
    1) edit='0,/"system_config.json"/s//"system_config.jsn"/' ;;
    2) edit='0,/"\/etc\/sysConfig"/s//"\/etc\/sysconfig"/' ;;
    3) edit='s|        if (total + n >= size) {|        if (total + n > size) {|' ;;
    4) edit='s|    fp = fopen(path, "wb");|    fp = fopen(path, "ab");|' ;;
    *) echo "unknown mutant: ${3:-none}" >&2; exit 2 ;;
  esac
  sed -i "$edit" "$OUT/src/FileManager.c"
  if cmp -s programs/master_server/ConfigFile/FileManager.c "$OUT/src/FileManager.c"; then echo "mutant $3 not applied" >&2; exit 3; fi
fi
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -v "$HEADERS":/headers:ro -w /w/src \
  localhost/k2-chelper-buster sh -ec '
flags="-fPIC -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror -I . -I /headers"
gcc-8 -c -Os -fno-caller-saves -D_FORTIFY_SOURCE=2 $flags -o FileManager.o FileManager.c
gcc-8 -c -O0 $flags -o filemanager_diff.o filemanager_diff.c
gcc-8 -shared -o /w/filemanager_diff.so filemanager_diff.o FileManager.o -Wl,--defsym=SystemCmdGetOutput=0x1a7fac'
S=$OUT/scratch
bwrap --ro-bind / / --dev /dev --proc /proc --tmpfs /mnt --bind "$S/udisk" /mnt/UDISK --bind "$S/tmp" /tmp \
  --bind "$S" "$S" --unshare-ipc --unshare-pid --die-with-parent --chdir "$S" -- \
  timeout 180 qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/filemanager_diff.so" -E HOME="$S/home" \
  -E XDG_CONFIG_HOME="$S/home/.config" -E XDG_CACHE_HOME="$S/home/.cache" -E XDG_DATA_HOME="$S/home/.local/share" \
  -E XDG_RUNTIME_DIR=/tmp -E TMPDIR=/tmp \
  "$ROOTFS/usr/bin/master-server" > "$OUT/result.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
tail -2 "$OUT/result.txt"
[ "$rc" = 0 ] && grep -qE '^TOTAL [0-9]+ MISMATCH 0$' "$OUT/result.txt"
