#!/bin/bash
# Builds master-server from the files in sources.txt, compiled and linked as stock's was: gcc 8.3, the same libraries in
# the same order, taken from the stock image (tools/stock_image.sh).
# Before the first run: tests/master_server/headers.sh, and the image of tests/protobuf.
# usage: programs/master_server/build.sh OUT      the program is OUT/master-server; K2_JOBS files are compiled at once (4)
# tests/master_server/whole_parity.py OUT/master-server compares it with stock's.
set -euo pipefail
[ $# = 1 ] || { echo "usage: $0 OUT" >&2; exit 2; }
OUT=$(realpath -m -- "$1")
cd "$(dirname -- "$0")/../.."
. tests/harness/rootfs.sh
. klipper/toolchain/chelper/cross/image.sh
export OUT
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
. tests/harness/header_stamp.sh
need_headers "$HEADERS" tests/master_server/headers.sh
drop_old_objects "$OUT/obj" "$HEADERS" tests/master_server/headers.sh
mkdir -p "$OUT/gen"

written=() objects=() ordered=()
while IFS= read -r file; do
  source=programs/master_server/$file object=$(basename "${file%.*}").o
  case $file in
    '#'* | '') continue ;;
    *.pb-c.c) objects+=("/out/gen/$object") ;;
    *) written+=("$source"); objects+=("/out/obj/${source//\//_}/$object") ;;
  esac
  ordered+=("ordered/$object")
done < programs/master_server/sources.txt
unlisted=$(comm -13 <(printf '%s\n' "${written[@]}" | sort) <(find programs/master_server -name '*.c' -o -name '*.cpp' | sort))
[ -z "$unlisted" ] || { echo "not in programs/master_server/sources.txt:" "$unlisted" >&2; exit 2; }

for proto in Base/Proto/MasterServer SystemProto/SystemServer; do
  [ "$OUT/gen/$proto.pb-c.c" -nt "programs/master_server/$proto.proto" ] && continue
  folder=$OUT/gen/${proto%/*}
  mkdir -p "$folder"
  podman run --rm --network none -v "$PWD/programs/master_server/${proto%/*}":/in:ro -v "$folder":/gen -w /in \
    localhost/k2-protoc-c protoc-c --c_out=/gen "${proto##*/}.proto"
  # stock's come from an older protoc-c: the initial values are not const, and free_unpacked does not ask for NULL
  sed -i -e 's/static const \(.* init_value\)/static \1/' -e '/^  if(!message)$/,/^    return;$/d' "$OUT/gen/$proto.pb-c.c"
done

# One folder per file, because the objects are named after the file alone. An object newer than its source, every header of ours
# and the script with the flags stays.
newest=$(find programs/master_server tests/master_server/build.sh \( -name '*.h' -o -name '*.hpp' -o -path tests/master_server/build.sh \) -printf '%T@ %p\n' | sort -rn | sed -n '1s/^[^ ]* //p')
export newest
compile() {
  local folder=$OUT/obj/${1//\//_} name=${1##*/}
  local object=$folder/${name%.*}.o
  [ ! "$object" -nt "$1" ] || [ ! "$object" -nt "$newest" ] || return 0
  mkdir -p "$folder"
  tests/master_server/build.sh "$folder" "$1" > "$folder/log" 2>&1 || { cat "$folder/log" >&2; exit 255; }
}
export -f compile
printf '%s\n' "${written[@]}" | xargs -P "${K2_JOBS:-4}" -I{} bash -c 'compile "$1"' _ {}

inside() {
  podman run --rm --arch "$COMPILER_ARCH" --network none -v "$PWD/programs/master_server":/src:ro -v "$HEADERS":/headers:ro -v "$OUT":/out \
    -v "$ROOTFS":/rootfs:ro -w /out "$COMPILER" sh -euc "$@"
}
# The C library and libm are the stock image's too: stock takes exp, log and pow at version 2.29, which the image with
# the compiler does not have.
LIBRARIES=(lib/librt.so.1 usr/lib/libjson-c.so.5 usr/lib/libprotobuf-c.so usr/lib/libssl.so.1.1 usr/lib/libcrypto.so.1.1
  usr/lib/libjpeg.so.62 usr/lib/libpng16.so.16 usr/lib/libjsoncpp.so.24 lib/libpthread.so.0 lib/libatomic.so.1
  usr/lib/libinotifytools.so.0 usr/lib/libavformat.so.58 usr/lib/libfmtlog-wrapper.so usr/lib/libfmtlog.so
  usr/lib/libfmt.so.11 lib/libubox.so.20210516 lib/libubus.so.20210630 lib/libblobmsg_json.so.20210516
  lib/libstdc++.so.6 lib/libm.so.6 lib/libgcc_s.so.1 lib/libc.so.6)
LINK='g++-8 -nostartfiles -no-pie -Wl,-z,relro,-z,now,--hash-style=sysv,--no-as-needed,--no-demangle,--build-id=none,--disable-new-dtags -Wl,-rpath-link=/rootfs/lib:/rootfs/usr/lib'
FLAGS='-fno-pie -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -I /src/include -I /headers'
# Debian's start files are Thumb code, stock's ARM code
FIRST='gen/crt1.o $(g++-8 -print-file-name=crti.o) gen/crtbegin.o' LAST='$(g++-8 -print-file-name=crtend.o) $(g++-8 -print-file-name=crtn.o)'
# compiled in gen/, because their assertions hold their path
inside "(cd gen && gcc-8 -O0 -funwind-tables $FLAGS -c -o MasterServer.pb-c.o Base/Proto/MasterServer.pb-c.c)
  (cd gen && gcc-8 -Os -fno-caller-saves -D_FORTIFY_SOURCE=2 $FLAGS -c -o SystemServer.pb-c.o SystemProto/SystemServer.pb-c.c)
  for part in crt1 crtbegin nonshared; do gcc-8 -c -o gen/\$part.o /src/start/\$part.S; done
  grep -v '^#' /src/globals.txt > gen/globals.txt
  mkdir -p ordered
  for object in ${objects[*]}; do \$(g++-8 -print-prog-name=objcopy) --redefine-syms=gen/globals.txt \$object ordered/\${object##*/}; done
  $LINK -o master-server $FIRST ${ordered[*]} ${LIBRARIES[*]/#//rootfs/} gen/nonshared.o $LAST"
echo "$OUT/master-server"
