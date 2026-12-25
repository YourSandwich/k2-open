#!/bin/bash
# What the lifter reads besides the notes, into K2_MS_LIFT (default ~/.cache/k2-open/ms_lift, lift_<folder> for another
# program): the listing of stock's program, the types of its headers as the compiler lays them out, the names of its
# protobuf functions. K2_LIFT_PROGRAM names the program. Once at the start, and again after a header changes.
set -euo pipefail
cd "$(dirname "$0")/../../.."
PROGRAM=${K2_LIFT_PROGRAM:-master-server}
WORK=ms_lift
[ "$PROGRAM" = master-server ] || WORK=lift_${PROGRAM//-/_}
WORK=$(realpath -m "${K2_MS_LIFT:-$HOME/.cache/k2-open/$WORK}")
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
STOCK=${K2_ROOTFS:-$HOME/k2-firmware/1.1.8.0/rootfs}/usr/bin/$PROGRAM
[[ $PROGRAM != lib* ]] || STOCK=${STOCK%/bin/*}/lib/$PROGRAM.so
[ -f "$HEADERS/json-c/json.h" ] || { echo "no headers in $HEADERS: run tests/master_server/headers.sh" >&2; exit 2; }
case $PROGRAM in
  master-server) folders=(programs/master_server/include) ;;
  cam_util) folders=(programs/camera/cam_util) ;;
  *cam* | *capture | webrtc* | libdelivery) folders=(programs/camera/include programs/camera/common programs/services/libCrLog) ;;
  *) folders=("programs/${PROGRAM//-/_}/include" programs/master_server/include) ;;
esac
. klipper/toolchain/chelper/cross/image.sh
mkdir -p "$WORK"
arm-none-eabi-objdump -d --no-show-raw-insn -j .text "$STOCK" > "$WORK/text.dis"
{
  cat tools/decompile/ms_lift/system_headers.h
  for f in "${folders[@]}"; do
    # -L leaves 1 when no header of the folder is C++; 2 is a real error
    headers=$(command grep -LE '^(namespace|class|template) ?|std::' "$f"/*.h || [ $? = 1 ])
    # a program's own messages repeat some of master-server's: leave those and the headers that use them out
    [ "$f" = "${folders[0]}" ] || ! compgen -G "${folders[0]}/*.pb-c.h" > /dev/null ||
      headers=$(xargs grep -L 'MasterServer\.pb-c\.h' <<< "$headers" | command grep -v 'MasterServer\.pb-c\.h$')
    sed 's|.*/\(.*\)|#include "\1"|' <<< "$headers"
  done
} > "$WORK/types.c"
podman run --rm --arch "$COMPILER_ARCH" --network none --memory 2g -v "$PWD":/repo:ro -v "$HEADERS":/headers:ro -v "$WORK":/work -w /repo \
  "$COMPILER" gcc-8 -c -g -fno-eliminate-unused-debug-types -marm -march=armv7ve+neon -mfloat-abi=hard \
  "${folders[@]/#/-I}" -I /headers -o /work/types.o /work/types.c
: > "$WORK/pbnames.tsv"
python3 tools/decompile/ms_lift/protobuf.py > "$WORK/pbnames.new"
mv "$WORK/pbnames.new" "$WORK/pbnames.tsv"
echo "$WORK: $(wc -l < "$WORK/text.dis") lines of listing, $(wc -l < "$WORK/pbnames.tsv") protobuf functions"
