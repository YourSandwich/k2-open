#!/bin/bash
# Builds web-server from the files in sources.txt, compiled and linked as stock's was: gcc 8.3, the same libraries in the
# same order, taken from the stock image (tools/stock_image.sh), as are the constant secrets of stock_data.tsv: OUT is
# never committed.
# Before the first run: tests/master_server/headers.sh and the image of tests/protobuf.
# usage: programs/web_server/build.sh OUT      the program is OUT/web-server; K2_JOBS files are compiled at once (4)
set -euo pipefail
[ $# = 1 ] || { echo "usage: $0 OUT" >&2; exit 2; }
OUT=$(realpath -m -- "$1")
cd "$(dirname -- "$0")/../.."
. tests/harness/rootfs.sh
. klipper/toolchain/chelper/cross/image.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
export OUT K2_MS_PROGRAM=web-server K2_MS_HEADERS="$HEADERS"
. tests/harness/header_stamp.sh
need_headers "$HEADERS" tests/master_server/headers.sh
drop_old_objects "$OUT/obj" "$HEADERS" tests/master_server/headers.sh
mkdir -p "$OUT/gen"

written=() objects=()
while IFS= read -r file; do
  case $file in
    '#'* | '') continue ;;
    *.pb-c.c) name=${file##*/}; objects+=("gen/${name%.c}.o"); continue ;;
  esac
  source=
  for folder in web_server master_server app_server; do
    [ ! -f "programs/$folder/$file" ] || { source=programs/$folder/$file; break; }
  done
  [ -n "$source" ] || { echo "no such file: $file" >&2; exit 2; }
  name=${file##*/}
  written+=("$source") objects+=("obj/${source//\//_}/${name%.*}.o")
done < programs/web_server/sources.txt
unlisted=$(comm -13 <(printf '%s\n' "${written[@]}" | sort) <(find programs/web_server -name '*.c' -o -name '*.cpp' | sort))
[ -z "$unlisted" ] || { echo "not in programs/web_server/sources.txt:" "$unlisted" >&2; exit 2; }

for proto in programs/web_server/Base/Proto/WebServer programs/master_server/SystemProto/SystemServer; do
  folder=$(basename "${proto%/*}") name=${proto##*/}
  [ "$OUT/gen/$folder/$name.pb-c.c" -nt "$proto.proto" ] && continue
  mkdir -p "$OUT/gen/$folder"
  podman run --rm --network none -v "$PWD/${proto%/*}":/in:ro -v "$OUT/gen/$folder":/gen -w /in \
    localhost/k2-protoc-c protoc-c --c_out=/gen "$name.proto"
  # stock's SystemServer comes from an older protoc-c: the initial values are not const, and free_unpacked does not ask for NULL
  [ "$name" != SystemServer ] || sed -i -e 's/static const \(.* init_value\)/static \1/' -e '/^  if(!message)$/,/^    return;$/d' "$OUT/gen/$folder/$name.pb-c.c"
done

# One folder per file, because the objects are named after the file alone. An object newer than its source, every header of ours
# and the scripts with the flags stays.
newest=$(find programs/web_server programs/master_server programs/app_server tests/master_server/build.sh \
  \( -name '*.h' -o -name '*.hpp' -o -name flags.sh -o -name stock_data.tsv -o -path tests/master_server/build.sh \) \
  -printf '%T@ %p\n' | sort -rn | sed -n '1s/^[^ ]* //p')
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

FLAGS='-fno-pie -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -I /headers'
LIBRARIES=(usr/lib/libfmtlog-wrapper.so usr/lib/libfmtlog.so usr/lib/libfmt.so.11 lib/librt.so.1 usr/lib/libjson-c.so.5
  usr/lib/libprotobuf-c.so lib/libatomic.so.1 lib/libhv.so lib/libpthread.so.0 usr/lib/libinotifytools.so.0
  usr/lib/libssl.so.1.1 usr/lib/libcrypto.so.1.1 usr/lib/libjpeg.so.62 usr/lib/libpng16.so.16 lib/libstdc++.so.6
  lib/libm.so.6 lib/libgcc_s.so.1 lib/libc.so.6)
LINK='g++-8 -nostartfiles -no-pie -Wl,-z,relro,-z,now,--hash-style=sysv,--no-as-needed,--no-demangle,--build-id=none,--disable-new-dtags -Wl,-rpath-link=/rootfs/lib:/rootfs/usr/lib'
# Debian's start files are Thumb code, stock's ARM code
FIRST='gen/crt1.o $(g++-8 -print-file-name=crti.o) gen/crtbegin.o' LAST='$(g++-8 -print-file-name=crtend.o) $(g++-8 -print-file-name=crtn.o)'
# The protobuf files are compiled in their proto's folder, because their assertions hold their path.
podman run --rm --arch "$COMPILER_ARCH" --network none -v "$PWD":/src:ro -v "$HEADERS":/headers:ro -v "$OUT":/out -v "$ROOTFS":/rootfs:ro \
  -w /out "$COMPILER" sh -euc "mkdir -p gen/Base && ln -sfn ../Proto gen/Base/Proto
  (cd gen && gcc-8 -O0 -funwind-tables $FLAGS -c -o WebServer.pb-c.o Base/Proto/WebServer.pb-c.c)
  (cd gen && gcc-8 -Os -fno-caller-saves -D_FORTIFY_SOURCE=2 $FLAGS -c -o SystemServer.pb-c.o SystemProto/SystemServer.pb-c.c)
  for part in crt1 crtbegin; do gcc-8 -c -o gen/\$part.o /src/programs/master_server/start/\$part.S; done
  for part in 1 5 2 3 4; do gcc-8 -c -DPART=\$part -o gen/start\$part.o /src/programs/master_server/start/nonshared.S; done
  \$(gcc-8 -print-prog-name=ar) rcs gen/start.a gen/start1.o gen/start5.o gen/start2.o gen/start3.o gen/start4.o
  $LINK -o web-server $FIRST ${objects[*]} ${LIBRARIES[*]/#//rootfs/} gen/start.a $LAST" > "$OUT/link.log" 2>&1 || { tail -30 "$OUT/link.log" >&2; exit 1; }
echo "$OUT/web-server: ${#written[@]} files"
