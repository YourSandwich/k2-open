#!/bin/bash
# Replay of SerialPort.c: builds serialport_diff.so (the shim includes SerialPort.c) with stock's -O0 line, runs stock
# master-server 1.1.8.0 under qemu-arm-static with it preloaded (main never runs) inside bwrap, the host read-only and
# only OUT/scratch writable; exit 0 only when every scenario's traces match. --mutant ENTRY breaks our function of
# that stock entry (the case below); the run must then fail with MISMATCH lines. --mutant harness-* breaks a harness
# step of a forked side (write, cut, line); the run must then end on 2 with an ERROR line.
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -ge 1 ] || { echo "usage: $0 OUT_DIR [--mutant ENTRY]" >&2; exit 2; }
OUT=$(realpath -m "$1")
. tests/harness/rootfs.sh
mkdir -p "$OUT/src" "$OUT/scratch/home" "$OUT/scratch/tmp"
cp programs/master_server/Control/SerialPort.c programs/master_server/include/*.h \
  tests/master_server/serialport_diff.c "$OUT/src/"
if [ "${2:-}" = --mutant ]; then
  file=SerialPort.c
  case "${3:-}" in
    0xad708) edit='s|newtio.c_cc\[VMIN\] = 1;|newtio.c_cc[VMIN] = 2;|' ;;
    0xadc14) edit='s|timeout.tv_sec = 10;|timeout.tv_sec = 11;|' ;;
    0xadda0) edit='s|tcflush(serialFd, TCOFLUSH);|tcflush(serialFd, TCIFLUSH);|' ;;
    0xade70) edit='s|    return serialFd;|    return serialFd + 1;|' ;;
    0xade94) edit='s|O_RDWR \| O_NOCTTY \| O_NDELAY|O_RDWR \| O_NOCTTY|' ;;
    0xae0fc) edit='/^static int SerialPortReopen/,/^}/ s|    SerialPortOpen();|    (void)0;|' ;;
    0xae14c) edit='s|addr.nl_groups = 0x111;|addr.nl_groups = 0x1;|' ;;
    0xae290) edit='s|    strcat(name, NULL);|    (void)name;|' ;;
    0xae444) edit='/^int SerialPortUsbListener/,/^}/ s|usleep(10000);|usleep(10001);|' ;;
    harness-write) file=serialport_diff.c; edit='s|realWrite(traceFd, line, (size_t)n) != n|realWrite(-1, line, (size_t)n) != n|' ;;
    harness-cut) file=serialport_diff.c; edit='s|static char traces\[2\]\[1 << 18\];|static char traces[2][64];|' ;;
    harness-line) file=serialport_diff.c; edit='s|    char line\[1024\];|    char line[24];|' ;;
    *) echo "unknown mutant entry: ${3:-none}" >&2; exit 2 ;;
  esac
  sed -i "$edit" "$OUT/src/$file"
  if cmp -s "$(find programs/master_server tests/master_server -name "$file" | head -1)" "$OUT/src/$file"; then
    echo "mutant $3 not applied" >&2
    exit 3
  fi
fi
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -w /w/src localhost/k2-chelper-buster sh -ec '
gcc-8 -shared -fPIC -O0 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror \
  -I . -o /w/serialport_diff.so serialport_diff.c -ldl'
S=$OUT/scratch
bwrap --ro-bind / / --dev /dev --proc /proc --bind "$S" "$S" --bind "$S/tmp" /tmp --unshare-ipc --unshare-pid \
  --unshare-net --die-with-parent --chdir "$S" -- \
  timeout 120 qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/serialport_diff.so" -E HOME="$S/home" \
  -E XDG_CONFIG_HOME="$S/home/.config" -E XDG_CACHE_HOME="$S/home/.cache" -E TMPDIR="$S/tmp" \
  "$ROOTFS/usr/bin/master-server" > "$OUT/result.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
tail -2 "$OUT/result.txt"
[ "$rc" = 0 ] || exit "$rc"
grep -qx "TOTAL 19 MISMATCH 0" "$OUT/result.txt"
