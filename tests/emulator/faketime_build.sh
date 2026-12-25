#!/bin/bash
# Build libfaketime 0.9.13 for K2_BOOT_SCALE (time.md), with faketime_waits.patch (its header says why: upstream's timed
# waits return at once under a rate): fetch the pinned tarball on the host and check its sha256, check the patch's and
# apply it, then compile under --network none with gcc-8 against glibc 2.28 in the pinned buster image
# (klipper/toolchain/chelper/Containerfile). The commands are src/Makefile's for libfaketime.so.1, resolved for that image; the
# Makefile itself cannot run there, since its line 183 needs GNU make 4.3 and the image has 4.2.1. The .so's sha256 goes
# beside it. The default out_dir is where run.sh looks for it. K2_FAKETIME_IMAGE=<image> compiles in that armhf image with
# its own gcc instead (linux/build.sh: Debian 12).
# usage: tests/emulator/faketime_build.sh [out_dir]
set -euo pipefail
url=https://github.com/wolfcw/libfaketime/archive/86b37fde2fed7336ea2d0c17928e3015a55d9b4a.tar.gz  # tag v0.9.13
sha256=d98aa7beeb21344b3612f60cbfe08196541a2ef25525b3774b11871493a4726e
patch=$(dirname "$(realpath "$0")")/faketime_waits.patch
patch_sha256=3bdea222a2b2dbafb540ae67201fa7ec640c4b6df365c400357231b21708e837
out=$(realpath -m "${1:-${K2_CACHE:-$HOME/.cache/k2-open}/boot/faketime_tw}")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
curl -fsSL -o "$tmp/libfaketime.tar.gz" "$url"
echo "$sha256  $tmp/libfaketime.tar.gz" | sha256sum -c --quiet
echo "$patch_sha256  $patch" | sha256sum -c --quiet
mkdir "$tmp/tree"
tar -xzf "$tmp/libfaketime.tar.gz" -C "$tmp/tree" --strip-components=1
patch -d "$tmp/tree" -p1 --quiet --no-backup-if-mismatch < "$patch"
mkdir -p "$out"
podman run --rm --arch arm --network none -v "$tmp/tree/src":/src:ro -v "$out":/out "${K2_FAKETIME_IMAGE:-localhost/k2-chelper-buster}" sh -c '
set -e
cp -r /src /tmp/b
cc=$(command -v gcc-8 || command -v gcc)
cd /tmp/b
flags="-std=gnu99 -Wall -Wextra -Werror -DFAKE_PTHREAD -DFAKE_STAT -DFAKE_UTIME -DFAKE_SLEEP -DFAKE_TIMERS
  -DFAKE_INTERNAL_CALLS -fPIC -DPREFIX=\"/usr/local\" -DLIBDIRNAME=\"/lib/faketime\" -Wno-nonnull-compare"
$cc -o ft_sem.o -c $flags ft_sem.c
$cc -o libfaketime.o -c $flags libfaketime.c
$cc -o libfaketime.so.1 -Wl,-soname,libfaketime.so.1 -Wl,--version-script=libfaketime.map -shared libfaketime.o \
  ft_sem.o -ldl -lm -lrt -lpthread
cp libfaketime.so.1 /out/'
(cd "$out" && sha256sum libfaketime.so.1 > libfaketime.so.1.sha256)
