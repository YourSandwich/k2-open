#!/bin/bash
# Builds display-server from the files in sources.txt, compiled and linked as stock's was: gcc 8.3, the same libraries in
# the same order, taken from the stock image (tools/stock_image.sh), as are its pictures, fonts and three passwords:
# OUT is never committed.
# Before the first run: tests/master_server/headers.sh, tests/display_server/headers.sh, and the image of tests/protobuf.
# usage: programs/display_server/build.sh OUT      the program is OUT/display-server; K2_JOBS files are compiled at once (4)
# tests/master_server/whole_parity.py OUT/display-server usr/bin/display-server compares it with stock's.
set -euo pipefail
[ $# = 1 ] || { echo "usage: $0 OUT" >&2; exit 2; }
OUT=$(realpath -m -- "$1")
cd "$(dirname -- "$0")/../.."
. tests/harness/rootfs.sh
. klipper/toolchain/chelper/cross/image.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
export OUT K2_MS_PROGRAM=display-server K2_MS_HEADERS="$HEADERS"
. tests/harness/header_stamp.sh
need_headers "$HEADERS" tests/master_server/headers.sh tests/display_server/headers.sh
drop_old_objects "$OUT/obj" "$HEADERS" tests/master_server/headers.sh tests/display_server/headers.sh
mkdir -p "$OUT/obj/library" "$OUT/gen"

written=() objects=() library=()
while IFS= read -r file; do
  name=${file##*/}
  case $file in
    '#'* | '') continue ;;
    LVGL) while IFS= read -r part; do library+=("$part"); objects+=("obj/library/${part//\//-}.o"); done \
      < <(cd "$HEADERS" && find lvgl/src lvgl/demos -name '*.c' | LC_ALL=C sort) ;;
    DATA\ *) objects+=("gen/${file#DATA }.o") ;;
    lv_drivers/*) library+=("$file"); objects+=("obj/library/${file//\//-}.o") ;;
    *.pb-c.c) objects+=("gen/${name%.c}.o") ;;
    *) for program in display_server master_server app_server; do
         source=programs/$program/$file
         [ ! -f "$source" ] || break
       done
       written+=("$source"); objects+=("obj/${source//\//_}/${name%.*}.o") ;;
  esac
done < programs/display_server/sources.txt
ordered=("${objects[@]##*/}")
ordered=("${ordered[@]/#/ordered/}")
unlisted=$(comm -13 <(printf '%s\n' "${written[@]}" | sort) <(find programs/display_server -name '*.c' -o -name '*.cpp' | sort))
[ -z "$unlisted" ] || { echo "not in programs/display_server/sources.txt:" "$unlisted" >&2; exit 2; }

for proto in programs/display_server/Base/Proto/DisplayServer programs/master_server/SystemProto/SystemServer; do
  folder=$(basename "${proto%/*}") name=${proto##*/}
  [ "$OUT/gen/$folder/$name.pb-c.c" -nt "$proto.proto" ] && continue
  mkdir -p "$OUT/gen/$folder"
  podman run --rm --network none -v "$PWD/${proto%/*}":/in:ro -v "$OUT/gen/$folder":/gen -w /in \
    localhost/k2-protoc-c protoc-c --c_out=/gen "$name.proto"
  # stock's come from an older protoc-c: the initial values are not const, and free_unpacked does not ask for NULL
  sed -i -e 's/static const \(.* init_value\)/static \1/' -e '/^  if(!message)$/,/^    return;$/d' "$OUT/gen/$folder/$name.pb-c.c"
done
python3 -I tests/display_server/stock_data.py "$ROOTFS" programs/display_server/stock_data.tsv "$OUT/gen" > /dev/null
sed -i "s|incbin \"$ROOTFS/|incbin \"/rootfs/|" "$OUT"/gen/stock_{data,pages}.S

# One folder per file, because the objects are named after the file alone. An object newer than its source, every header of ours
# and the scripts with the flags stays.
newest=$(find programs/{display,master,app}_server tests/master_server/build.sh \
  \( -name '*.h' -o -name '*.hpp' -o -path tests/master_server/build.sh \) -printf '%T@ %p\n' | sort -rn | sed -n '1s/^[^ ]* //p')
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
  podman run --rm --arch "$COMPILER_ARCH" --network none -v "$PWD":/src:ro -v "$HEADERS":/headers:ro -v "$OUT":/out \
    -v "$ROOTFS":/rootfs:ro -w /out "$COMPILER" sh -euc "$@"
}
FLAGS='-fno-pie -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -I /src/programs/display_server/include -I /src/programs/master_server/include -I /headers'
todo=()
for part in "${library[@]}"; do
  object=$OUT/obj/library/${part//\//-}.o
  [ "$object" -nt programs/display_server/include/lv_conf.h ] && [ "$object" -nt programs/display_server/build.sh ] || todo+=("$part")
done
# by their relative path, which LVGL's log lines hold
[ ${#todo[@]} = 0 ] || inside "cd /headers; printf '%s\n' ${todo[*]} | xargs -P ${K2_JOBS:-4} -I{} sh -c 'gcc-8 -O0 -funwind-tables -w $FLAGS -DLV_CONF_INCLUDE_SIMPLE \
  -DLV_DRV_CONF_INCLUDE_SIMPLE -I /headers/freetype -c -o /out/obj/library/\$(echo {} | tr / -).o {} || exit 255'"

LIBRARIES=(lib/librt.so.1 lib/libpthread.so.0 usr/lib/libprotobuf-c.so usr/lib/libjson-c.so.5 usr/lib/libinotifytools.so.0
  usr/lib/libfreetype.so.6 usr/lib/libjpeg.so.62 usr/lib/libpng16.so.16 lib/libm.so.6 usr/lib/libssl.so.1.1
  usr/lib/libcrypto.so.1.1 usr/lib/libfmtlog-wrapper.so usr/lib/libfmtlog.so usr/lib/libfmt.so.11 lib/libgcc_s.so.1 lib/libc.so.6)
LINK='gcc-8 -nostartfiles -no-pie -Wl,-z,relro,-z,now,-z,noexecstack,--hash-style=sysv,--no-as-needed,--no-demangle,--build-id=none,--disable-new-dtags -Wl,-rpath-link=/rootfs/lib:/rootfs/usr/lib'
# Debian's start files are Thumb code, stock's ARM code
FIRST='gen/crt1.o $(gcc-8 -print-file-name=crti.o) gen/crtbegin.o' LAST='$(gcc-8 -print-file-name=crtend.o) $(gcc-8 -print-file-name=crtn.o)'
# so is its libgcc; an archive of its own, because its names stay out of the program's exports
LIBGCC='-Wl,--exclude-libs,libgcc.a gen/libgcc.a'
# compiled in their proto's folder, because their assertions hold their path
inside "mkdir -p gen/Base && ln -sfn ../Proto gen/Base/Proto
  (cd gen && gcc-8 -O0 -funwind-tables $FLAGS -c -o DisplayServer.pb-c.o Base/Proto/DisplayServer.pb-c.c)
  (cd gen && gcc-8 -Os -fno-caller-saves -D_FORTIFY_SOURCE=2 $FLAGS -c -o SystemServer.pb-c.o SystemProto/SystemServer.pb-c.c)
  for part in crt1 crtbegin nonshared; do gcc-8 -c -o gen/\$part.o /src/programs/master_server/start/\$part.S; done
  libgcc='gcc-8 -Os -w $FLAGS -I /headers/gcc -fbuilding-libgcc -DIN_LIBGCC2 -DLIBGCC2_UNITS_PER_WORD=4 -DMIN_UNITS_PER_WORD=4 -c'
  for part in arm_addsubdf3 aeabi_uldivmod dvmd_lnx; do \$libgcc -DL_\$part -o gen/\$part.o /headers/gcc/lib1funcs.S; done
  for part in fixunsdfdi udivmoddi4; do \$libgcc -DL_\$part -o gen/\$part.o /headers/gcc/libgcc2.c; done
  \$(gcc-8 -print-prog-name=ar) rcs gen/libgcc.a gen/arm_addsubdf3.o gen/aeabi_uldivmod.o gen/dvmd_lnx.o gen/fixunsdfdi.o gen/udivmoddi4.o
  for part in data pages; do gcc-8 -c -o gen/stock_\$part.o gen/stock_\$part.S; done
  grep -v '^#' /src/programs/display_server/globals.txt > gen/globals.txt
  mkdir -p ordered
  for object in ${objects[*]}; do \$(gcc-8 -print-prog-name=objcopy) --redefine-syms=gen/globals.txt \$object ordered/\${object##*/}; done
  $LINK -o display-server $FIRST ${ordered[*]} $LIBGCC ${LIBRARIES[*]/#//rootfs/} gen/nonshared.o $LAST"
echo "$OUT/display-server"
