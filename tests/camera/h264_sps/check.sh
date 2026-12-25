#!/bin/bash
# programs/camera/cam_app/h264_sps.cpp is written anew, so it is compared by what it does: the reader in Creality's cam_app and ours get the
# same 2000 made-up headers, ten in each start of that program, and have to leave the same bytes. Ten, because Creality never empties its list
# of dropped bytes: after a hundred headers it clears nothing any more.
# usage: tests/camera/h264_sps/check.sh OUT [SOURCE]    exit 0: the same, 1: not. SOURCE: another file in the place of ours
set -euo pipefail
[ $# = 1 ] || [ $# = 2 ] || { sed -n '5s/^# //p' "$0" >&2; exit 2; }
OUT=$(realpath -m -- "$1") source=$(realpath -- "${2:-$(dirname -- "$0")/../../../programs/camera/cam_app/h264_sps.cpp}")
cd "$(dirname -- "$0")/../../.."
. tests/harness/rootfs.sh
. klipper/toolchain/chelper/cross/image.sh
mkdir -p "$OUT"
podman run --rm --arch "$COMPILER_ARCH" --network none --memory 1g -v "$PWD":/src:ro -v "$source":/reader.cpp:ro -v "$OUT":/out -w /out "$COMPILER" sh -euc '
  build() { g++-8 -shared -fPIC -Os -std=gnu++17 -Wall -Wextra -Werror -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -I /src/programs/camera/cam_app -o "$@"; }
  build theirs.so /src/tests/camera/h264_sps/headers.cpp & first=$!
  build ours.so -DOURS /src/tests/camera/h264_sps/headers.cpp /reader.cpp
  wait $first'
for side in theirs ours; do
  podman run --rm --network none --memory 256m -v "$OUT/$side.so":/headers.so:ro --rootfs "$ROOTFS:O" \
    /bin/sh -c 'LD_PRELOAD=/headers.so exec /usr/bin/cam_app' > "$OUT/$side.txt"
done
[ "$(wc -l < "$OUT/theirs.txt")" = 2000 ] || { echo "Creality's reader did not get through" >&2; exit 2; }
echo "2000 headers, $(grep -c '^1 1 ' "$OUT/theirs.txt") changed by Creality's reader, $(diff "$OUT/theirs.txt" "$OUT/ours.txt" | grep -c '^>' || true) different in ours"
cmp -s "$OUT/theirs.txt" "$OUT/ours.txt"
