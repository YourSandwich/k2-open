#!/bin/bash
# Check a libfaketime build's timed waits as klippy's python meets them (faketime_waits.patch): build
# faketime_wait_probe.c in the buster image, run it in the K2 rootfs container as run.sh runs klippy (the host's binfmt
# qemu-arm, the build preloaded with entry.sh's K2_BOOT_SCALE settings), and require every wait, the CLOCK_MONOTONIC
# condvar's through glibc's own relative-wait path included, to take 1/r real ms per faked ms at r 0.07 and 0.09 (0.98x
# to 1.10x, plus 0.5 ms), and a wait 1 s past its deadline to return within 0.5 ms. One line per wait; exit 1 on a miss.
# usage: tests/emulator/faketime_wait_check.sh <libfaketime.so.1>
set -euo pipefail
here=$(dirname "$(realpath "$0")")
lib=$(realpath "$1")
rootfs=${K2_ROOTFS:-$HOME/k2-firmware/1.1.8.0/rootfs}
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
podman run --rm --arch arm --network none -v "$here/faketime_wait_probe.c":/src/probe.c:ro -v "$tmp":/out \
  localhost/k2-chelper-buster gcc-8 -std=gnu99 -O2 -Wall -Wextra -Werror -o /out/probe /src/probe.c -lpthread
fail=0
for arm in 0.07:1 0.09:1 0.07:-1000; do
  r=${arm%:*} ms=${arm#*:}
  podman run --rm --network none --memory 1g -v "$tmp":/probe:ro -v "$lib":/faketime/libfaketime.so.1:ro \
    -e LD_PRELOAD=/faketime/libfaketime.so.1 -e FAKETIME=+0.0x"$r" -e FAKETIME_DONT_FAKE_MONOTONIC=0 -e NO_FAKE_STAT=1 \
    -e FAKE_UTIME=0 -e FAKETIME_DISABLE_SHM=1 --rootfs "$rootfs:O" /probe/probe "$ms" > "$tmp/out"
  awk -v r="$r" -v ms="$ms" '
    /^#/ { next }
    { want = ms / r; ok = ms > 0 ? $3 >= 0.98 * want && $3 <= 1.10 * want + 0.5 : $3 <= 0.5; n++
      bad += !ok
      printf "%s %s, r %s, %s ms: %s real ms per wait (%d waits), want %s\n", ok ? "ok  " : "FAIL", $1, r, ms, $3, $2,
             (ms > 0 ? sprintf("%.2f", want) : "at most 0.5") }
    END { exit n != 3 || bad > 0 }' "$tmp/out" || fail=1
done
exit $fail
