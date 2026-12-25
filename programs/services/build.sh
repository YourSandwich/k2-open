#!/bin/bash
# Builds one of the small services, or app-server, from the files in its folder's sources.txt, compiled and linked as stock's was: gcc 8.3,
# the same libraries in the same order, taken from the stock image (tools/stock_image.sh), as are app-server's texts: OUT is never committed.
# Before the first run: tests/master_server/headers.sh, and the image of tests/protobuf.
# usage: programs/services/build.sh PROGRAM OUT      the program is OUT/PROGRAM; K2_JOBS files are compiled at once (4)
set -euo pipefail
[ $# = 2 ] || { echo "usage: $0 PROGRAM OUT" >&2; exit 2; }
program=$1 OUT=$(realpath -m -- "$2")
cd "$(dirname -- "$0")/../.."
[ "$program" != libCrLog ] || exec programs/services/libCrLog/build.sh "$OUT"
tree=programs/services/$program message_flags='-Os -fno-caller-saves -D_FORTIFY_SOURCE=2'
[ "$program" != app-server ] || tree=programs/app_server message_flags='-O0 -funwind-tables' # of its own message files
[[ $program != */* && -f $tree/sources.txt ]] || { echo "no $tree/sources.txt" >&2; exit 2; }
. tests/harness/rootfs.sh
. klipper/toolchain/chelper/cross/image.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
headers=(tests/master_server/headers.sh)
[ "$program" != calc_psd ] || headers+=(tests/master_server/headers.sh:calc_psd)
. tests/harness/header_stamp.sh
need_headers "$HEADERS" "${headers[@]}"
drop_old_objects "$OUT/obj" "$HEADERS" "${headers[@]}"
mkdir -p "$OUT/gen"

sources=() protos=() inputs=() # inputs: objects and libraries for the linker, in the order of the list
while IFS= read -r file; do
  name=${file##*/}
  case $file in
    '#'*) ;;
    *.so*) inputs+=("-l:$name") ;;
    -*) inputs+=("$file") ;;
    *.proto)
      proto=${file#"$tree"/} proto=${proto#programs/master_server/} proto=${proto%.proto} # its assertions name this path
      protos+=("$proto") inputs+=("$proto.pb-c.o")
      made=$OUT/gen/$proto.pb-c.c
      if [ ! "$made" -nt "$file" ]; then
        mkdir -p "${made%/*}"
        podman run --rm --network none -v "$PWD/${file%/*}":/in:ro -v "${made%/*}":/gen -w /in localhost/k2-protoc-c \
          protoc-c --c_out=/gen "$name"
        # Stock's came from an older protoc-c: its initial values are not const, and free_unpacked asks for no empty message.
        sed -i -e 's/static const \(.* init_value\)/static \1/' -e '/^  if(!message)$/,/^    return;$/d' "$made"
      fi ;;
    *.c | *.cpp) sources+=("$file") inputs+=("/out/obj/${name%.c*}/${name%.c*}.o") ;;
    *) echo "$tree/sources.txt: what is $file?" >&2; exit 2 ;;
  esac
done < "$tree/sources.txt"

linker=gcc-8 # it adds no C++ library
[[ " ${inputs[*]} " != *" -l:libstdc++.so.6 "* ]] || linker=g++-8
# An object newer than its source, every header and text of ours and the script with the flags stays.
newest=$(find programs tests/master_server/build.sh \( -name '*.h' -o -name '*.hpp' -o -path 'programs/texts/*.tsv' -o -path tests/master_server/build.sh \) -printf '%T@ %p\n' | sort -rn | sed -n '1s/^[^ ]* //p')
export OUT newest K2_MS_PROGRAM=$program
compile() {
  local name=${1##*/}
  local object=$OUT/obj/${name%.c*}/${name%.c*}.o
  [ ! "$object" -nt "$1" ] || [ ! "$object" -nt "$newest" ] || return 0
  tests/master_server/build.sh "${object%/*}" "$1" > "$OUT/obj/$name.log" 2>&1 || { cat "$OUT/obj/$name.log" >&2; exit 255; }
}
export -f compile
printf '%s\n' "${sources[@]}" | xargs -P "${K2_JOBS:-4}" -I{} bash -c 'compile "$1"' _ {}
podman run --rm --arch "$COMPILER_ARCH" --network none -v "$HEADERS":/headers:ro -v "$OUT":/out -v "$ROOTFS":/rootfs:ro \
  -v "$PWD/programs/master_server":/src:ro -w /out/gen -e LINKER="$linker" -e FLAGS="$message_flags" "$COMPILER" sh -euc '
    program=$1; shift
    while [ "$1" != -- ]; do
      how=$FLAGS
      case $1 in SystemProto/*) how="-Os -fno-caller-saves -D_FORTIFY_SOURCE=2" ;; esac
      gcc-8 $how -fno-pie -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm \
        -march=armv7ve+neon -I /headers -c -o "$1.pb-c.o" "$1.pb-c.c"
      shift
    done; shift
    for part in crt1 crtbegin; do gcc-8 -c -o "../obj/$part.o" "/src/start/$part.S"; done
    for part in 1 2 3 4; do gcc-8 -c -DPART=$part -o "../obj/start$part.o" /src/start/nonshared.S; done
    case " $* " in *" -lgcc "*) # libgcc with its 64-bit division alone, in ARM code; its names stay out of the exports
      flags="-mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -I /headers/gcc"
      gcc-8 $flags -DL_aeabi_ldivmod -c -o ../obj/divide1.o /headers/gcc/lib1funcs.S
      gcc-8 $flags -DL_dvmd_lnx -c -o ../obj/divide2.o /headers/gcc/lib1funcs.S
      gcc-8 $flags -Os -w -DIN_LIBGCC2 -DL_udivmoddi4 -DLIBGCC2_UNITS_PER_WORD=4 -DMIN_UNITS_PER_WORD=4 -c -o ../obj/divide3.o \
        /headers/gcc/libgcc2.c
      "$(gcc-8 -print-prog-name=ar)" rcs ../obj/libgcc.a ../obj/divide?.o
      set -- -L ../obj -Wl,--exclude-libs,libgcc.a "$@" ;;
    esac
    "$(gcc-8 -print-prog-name=ar)" rcs ../obj/start.a ../obj/start?.o # each only where it is used
    own() { gcc-8 -print-file-name="$1"; }
    "$LINKER" -no-pie -nostartfiles -Wl,-z,relro,-z,now,--hash-style=sysv,--no-as-needed,--build-id=none,--disable-new-dtags \
      -Wl,-rpath-link=/rootfs/lib:/rootfs/usr/lib -L /rootfs/lib -L /rootfs/usr/lib -o "/out/$program" \
      ../obj/crt1.o "$(own crti.o)" ../obj/crtbegin.o "$@" ../obj/start.a "$(own crtend.o)" "$(own crtn.o)"' \
  sh "$program" "${protos[@]}" -- "${inputs[@]}"
echo "$OUT/$program: ${#sources[@]} sources, ${#protos[@]} message files"
