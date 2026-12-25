#!/bin/bash
# Compile master-server reference parts as stock was built: gcc-8/g++-8 8.3.0 as a cross compiler in the pinned buster
# image (klipper/toolchain/chelper/cross/Containerfile), stock's target flags, -O0 (stock reloads a global's address at every use,
# master-server 0xabda8-0xabdbc), no PIE (stock is EXEC with movw/movt addresses), C++ as gnu++14 (stock calls the
# C++14 sized delete _ZdlPvj, 8 times in 0x18e120-0x1994e4; no C++17 name), third-party headers from
# tests/master_server/headers.sh. SystemCmd/SystemCmd.c is built as stock built it: -Os -fno-caller-saves, OpenWrt's
# usual pair (stock never saves a call-clobbered register around a call there), with _FORTIFY_SOURCE=2 (__fdelt_chk, __longjmp_chk,
# and __strcat_chk with a 64-byte struct member's size, which level 1 cannot see); stock ignores system()'s result,
# which fortify marks warn_unused_result, so that one warning stays off for it. Control/EmptyPrintDetect.c adds
# -fwrapv: its edistance add wraps as stock's code does, which GCC's dialect then defines (same instructions,
# static_parity.py). The -O0 files in C get -funwind-tables: stock has their entries in .ARM.exidx, and none of the -Os
# files'. One object per source, then its global symbols (D defined, U undefined).
# K2_MS_SECOND_HALF=" SYMBOL..." (for static_parity.py) starts these functions on the second half of 8 bytes and all
# others on the first. K2_MS_WERROR= (empty) lets a draft with warnings through. K2_MS_UNOPTIMISED=1 builds each source with
# -O0 (for static_parity.py: a template instance that stock has from another object).
# Other programs of stock share master-server's helpers and its compiler: programs/display_server/<stock path> is built by the same
# rules, programs/services/<program>/<stock path> with -Os throughout. What one program needs besides lies in its folder: prepare.sh (here,
# before the container starts: what comes out of the user's image) and flags.sh (in the container, for each source $s: opt, pic, more).
# K2_MS_PROGRAM=<program> (for static_parity.py) defines K2_PROGRAM_<PROGRAM> where a shared file differs for it;
# master-server has no such name.
# Usage: tests/master_server/build.sh OUT_DIR SOURCE.c|.cpp...
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -ge 2 ] || { echo "usage: $0 OUT_DIR SOURCE.c|.cpp..., each below programs/master_server/, programs/display_server/, programs/services/<program>/ or programs/<program>/" >&2; exit 2; }
OUT=$(realpath -m "$1")
shift
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
. tests/harness/header_stamp.sh
need_headers "$HEADERS" tests/master_server/headers.sh
program=${K2_MS_PROGRAM:-master-server}
[[ $program =~ ^[A-Za-z0-9_.-]+$ ]] || { echo "not a program's name: $program" >&2; exit 2; }
define=
[ "$program" = master-server ] || define=-DK2_PROGRAM_$(tr a-z.- A-Z__ <<< "$program")
srcs=() # each as ROOT//PATH: the compiler starts in ROOT, as stock's names in assert() want it
for s in "$@"; do
  [[ $s =~ ^(programs/(services/)?[^/]+)/(.+\.(c|cpp))$ && -f $s ]] ||
    { echo "not a source of programs/master_server/, programs/display_server/, programs/services/<program>/ or programs/<program>/: $s" >&2; exit 2; }
  srcs+=("${BASH_REMATCH[1]}//${BASH_REMATCH[3]}")
done
mkdir -p "$OUT"
. klipper/toolchain/chelper/cross/image.sh
. tests/harness/rootfs.sh
built_in= # a folder of stock's build machine that a message of the program names, set by its prepare.sh
while read -r root; do
  [ ! -f "$root/prepare.sh" ] || . "$root/prepare.sh"
done < <(printf '%s\n' "${srcs[@]%%//*}" | sort -u)
podman run --rm --arch "$COMPILER_ARCH" --network none --memory 2g -v "$PWD":/src:ro -v "$HEADERS":/headers:ro \
  -v "$OUT":/out -e DEFINE="$define" -e BUILT_IN="$built_in" -e HALF="${K2_MS_SECOND_HALF:-}" -e WERROR="${K2_MS_WERROR--Werror}" \
  -e UNOPTIMISED="${K2_MS_UNOPTIMISED:-}" \
  "$COMPILER" sh -ec '
for s in "$@"; do
  cc=gcc-8 std= opt="-O0 -funwind-tables"
  case $s in *.cpp) cc=g++-8 std=-std=gnu++14 ;; esac
  root=${s%%//*} s=${s#*//}
  cd "/src/$root"
  case $s in
    SystemCmd/SystemCmd.c) opt="-Os -fno-caller-saves -D_FORTIFY_SOURCE=2 -Wno-unused-result" ;;
    ConfigFile/*.c | utils/*.c | utils/*.cpp | cpp_tool/*.cpp) opt="-Os -fno-caller-saves -D_FORTIFY_SOURCE=2" ;;
    Control/EmptyPrintDetect.c) opt="-O0 -funwind-tables -fwrapv" ;;
  esac
  case $root in programs/services/*) opt="-Os -fno-caller-saves -D_FORTIFY_SOURCE=2 -Wno-unused-result" ;; esac
  pic=-fno-pie more=
  [ ! -f flags.sh ] || . ./flags.sh
  [ -z "$UNOPTIMISED" ] || opt=-O0
  compile() {
    "$cc" $std $opt $pic -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra \
      $WERROR $DEFINE $more -I include -I /src/programs/master_server/include -I /out -I /headers -I /headers/libjpeg -I /headers/libpng -I /headers/libubus -I "$(dirname "$s")" "$@"
  }
  o=/out/$(basename "${s%.*}").o
  if [ -z "$HALF" ]; then compile -c -o "$o" "$s"; continue; fi
  compile -S -falign-functions=8 -o /tmp/unit.s "$s"
  for f in $HALF; do sed -i "s/^$f:\$/.word 0\n&/" /tmp/unit.s; done
  compile -c -o "$o" /tmp/unit.s
done' sh "${srcs[@]}"
for s in "$@"; do
  o=$OUT/$(basename "${s%.*}").o
  echo "== $o"
  readelf -sW "$o" | awk '$5 == "GLOBAL" || $5 == "WEAK" { print ($7 == "UND" ? "U" : "D"), $8 }' | sort
done
