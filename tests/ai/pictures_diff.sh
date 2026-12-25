#!/bin/bash
# Runs the AI programs on made-up pictures in stock's root filesystem, stock's files and then ours (programs/ai/build.sh), and compares
# what they print, the pictures they mark and what they put into the folder for the upload. No network, no camera: ai_snapshot is a
# stand-in, the picture lies there already. The eight networks are those of the user's own image.
# usage: tests/ai/pictures_diff.sh OUR_FOLDER OUT [CASE]     CASE: only the cases whose names start so; exit 0 all alike, 1 something differs
# OUR_FOLDER has libncnn_yolov5.so, detection, yolo_attention, EMdetection and ai_engine; what is missing there is stock's.
set -euo pipefail
[ $# = 2 ] || [ $# = 3 ] || { sed -n '5,6s/^# //p' "$0" >&2; exit 2; }
ours=$(realpath -- "$1") OUT=$(realpath -m -- "$2") only=${3:-}
cd "$(dirname -- "$0")/../.."
. tests/harness/rootfs.sh
. klipper/toolchain/chelper/cross/image.sh
files=()
for file in libncnn_yolov5.so detection yolo_attention EMdetection ai_engine; do
  case $file in *.so) place=/usr/lib/$file ;; *) place=/usr/bin/$file ;; esac
  [ ! -f "$ours/$file" ] || files+=(-v "$ours/$file:$place:ro")
done
[ ${#files[@]} != 0 ] || { echo "$ours has none of the programs" >&2; exit 2; }
rm -rf -- "${OUT:?}/pictures" "${OUT:?}/stock" "${OUT:?}/ours"
mkdir -p "$OUT"/{pictures,stock,ours}
python3 -B -I tests/ai/pictures.py make "$OUT/pictures"
podman run --rm -i --arch "$COMPILER_ARCH" --network none -v "$OUT":/out "$COMPILER" \
  gcc-8 -shared -nostdlib -marm -march=armv7ve+neon -mfloat-abi=hard -mfpu=neon -fPIC -x c -o /out/capture.so - <<< 'int ai_snapshot(void) { return 0; }'

start() { # SIDE PODMAN_OPTION...
  podman run --rm --network none --memory 1g -v "$PWD/tests/ai/inside.sh":/inside.sh:ro -v "$OUT/pictures":/pictures:ro \
    -v "$OUT/capture.so":/capture.so:ro -v "$OUT/$1":/out "${@:2}" --rootfs "$ROOTFS:O" /bin/sh /inside.sh "$only"
}
start stock & first=$!
start ours "${files[@]}" & second=$!
wait "$first"
wait "$second"
python3 -B -I tests/ai/pictures.py compare "$OUT/stock" "$OUT/ours"
