#!/bin/bash
# Replay of SocketKlipper.c: builds socketklipper_diff.so with stock's compiler line, runs stock master-server under
# qemu-arm-static in a user and network namespace of its own (no listener reaches the host's network) with the shim
# preloaded (main never runs), exit 0 only when every case matches. --mutant NAME breaks one function of our copy;
# each run must then fail. --mutant harness-* breaks a harness step (in a bridge side's child or grandchild, or the
# in-process listener: exit 8); the run must then end on its harness code with an ERROR line. OUT_DIR's path stays
# short: the scratch socket paths must fit sockaddr_un.
set -euo pipefail
cd "$(dirname "$0")/../.."
usage="usage: $0 OUT_DIR [--mutant isconn|close|create|read|write|connect|disconnect|forward|thread|start|harness-*]"
[ $# -ge 1 ] || { echo "$usage" >&2; exit 2; }
OUT=$(realpath -m "$1")
[ ${#OUT} -le 62 ] || { echo "$OUT is too long: a socket's path needs a folder of at most 62 characters" >&2; exit 2; }
. tests/harness/rootfs.sh
mkdir -p "$OUT/src" "$OUT/scratch"
cp programs/master_server/Control/SocketKlipper.c programs/master_server/include/*.h \
  tests/master_server/socketklipper_diff.c "$OUT/src/"
mutate() {
  sed -i "$1" "$OUT/src/SocketKlipper.c"
  [ "$(grep -cF "$2" "$OUT/src/SocketKlipper.c")" = 1 ] || { echo "mutant not applied" >&2; exit 3; }
}
mutateShim() {
  sed -i "$1" "$OUT/src/socketklipper_diff.c"
  [ "$(grep -cF "$2" "$OUT/src/socketklipper_diff.c")" = 1 ] || { echo "mutant not applied" >&2; exit 3; }
}
case "${2:-} ${3:-}" in
  " ") ;;
  "--mutant isconn") mutate 's/    return klipperConnected;/    return !klipperConnected;/' 'return !klipperConnected;' ;;
  "--mutant close") mutate 's/    rc = close(fd);/    rc = 0;/' '    rc = 0;' ;;
  "--mutant create") mutate 's/    klipperConnected = true;/    klipperConnected = (bool)0;/' \
    'klipperConnected = (bool)0;' ;;
  "--mutant read") mutate 's/timeout.tv_sec = 10;/timeout.tv_sec = 1;/' 'timeout.tv_sec = 1;' ;;
  "--mutant write") mutate 's/    if (len == 0) {/    if (len == 1) {/' 'if (len == 1) {' ;;
  "--mutant connect") mutate 's/logcImpl(3, "Control\/SocketKlipper.c:223"/logcImpl(2, "Control\/SocketKlipper.c:223"/' \
    'logcImpl(2, "Control/SocketKlipper.c:223"' ;;
  "--mutant disconnect") mutate 's/^    klipperSockFd = -1;$/    klipperSockFd = klipperSockFd;/' \
    'klipperSockFd = klipperSockFd;' ;;
  "--mutant forward") mutate 's/send(remoteDebugClientFds\[i\], buf, len, 0);/send(remoteDebugClientFds[i], buf, len - 1, 0);/' \
    'buf, len - 1, 0);' ;;
  "--mutant thread") mutate 's/remoteDebugClientFds\[j\] = 0;/(void)0;/' '(void)0;' ;;
  "--mutant start") mutate 's/F_OK) != 0) {/F_OK) == 0) {/' 'F_OK) == 0) {' ;;
  "--mutant harness-unshare") mutateShim 's/unshare(CLONE_NEWNET) != 0/unshare(-1) != 0/' 'unshare(-1) != 0' ;;
  "--mutant harness-blocker") mutateShim 's/bind(blocker, /bind(-1, /' 'bind(-1, ' ;;
  "--mutant harness-loup") mutateShim 's/ioctl(fd, SIOCGIFFLAGS, &r) != 0/ioctl(-1, SIOCGIFFLAGS, \&r) != 0/' 'ioctl(-1, SIOCGIFFLAGS' ;;
  "--mutant harness-log") mutateShim 's/if (write(logFd, line, (size_t)n) != n)/if (write(-1, line, (size_t)n) != n)/' 'write(-1, line' ;;
  "--mutant harness-cut") mutateShim 's/static char stockSide\[65536\], oursSide\[65536\];/static char stockSide[256], oursSide[256];/' 'stockSide[256]' ;;
  "--mutant harness-logline") mutateShim 's/^static char logLine\[16384\];/static char logLine[16];/' 'logLine[16]' ;;
  "--mutant harness-listen") mutateShim 's/listen(fd, 5) != 0/listen(-1, 5) != 0/' 'listen(-1, 5)' ;;
  *) echo "$usage" >&2; exit 2 ;;
esac
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -w /w/src localhost/k2-chelper-buster sh -ec '
gcc-8 -shared -fPIC -O0 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror \
  -I . -o /w/socketklipper_diff.so socketklipper_diff.c -ldl -lpthread'
systemd-run --user --scope --quiet --expand-environment=no -p MemoryMax=2G -p MemorySwapMax=0 -- \
  timeout 600 unshare -rn qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/socketklipper_diff.so" \
  -E K2_SK_DIR="$OUT/scratch" "$ROOTFS/usr/bin/master-server" > "$OUT/result.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
tail -1 "$OUT/result.txt"
[ "$rc" = 0 ] || exit "$rc"
grep -qx "TOTAL 31 MISMATCH 0" "$OUT/result.txt"
