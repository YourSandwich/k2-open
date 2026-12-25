#!/bin/bash
# Rebuilds a stock klipper MCU image (notes/protocol/nozzle_firmware.md, "The recipe") from Creality's public tree,
# offline in a pinned ubuntu:18.04 image, and cmps it with the tree's shipped copy; BOARD.board holds the board's pins.
# usage: firmware/main_and_nozzle/build.sh [--ours] BOARD WORK [PATCH]   --ours builds src/*.c in place of the closed objects.
# Exit 0: the same as the shipped copy, 1: built, and not the same, 2: not built.
set -uo pipefail

fail() { echo "build.sh: $*" >&2; exit 2; }
check_sha() { [ "$(sha256sum -- "$1" | cut -d' ' -f1)" = "$2" ] || fail "$1: sha256 is not $2"; }

ours=0
if [ "${1:-}" = --ours ]; then
  ours=1
  shift
fi
[ -n "${2:-}" ] || fail "usage: build.sh [--ours] BOARD WORK [PATCH]"
here=$(cd "$(dirname "$0")" && pwd)
. "$here/board.sh" || fail "cannot read $here/board.sh"
[ "$ours" = 0 ] || [ -f "$here/ours.patch" ] ||
  fail "--ours: the sources for the two closed objects are not in this tree (docs/origins.md)"
read_board "$1" "$here" || fail "board $1 refused"
work=$(realpath -m -- "$2")
extra=${3:-}
cache=${K2_CACHE:-$HOME/.cache/k2-open}/klipper
REPO=https://github.com/CrealityOfficial/K2_Series_Klipper.git
COMMIT=2a6fb6d0d4c7985203d96a34beda3361c81df6b8
TREE_SHA=100414cda91e67c2a06fb4b92e9db0b5b3dc0524c00ba5d5fd3f05ce8d306255
TC=gcc-arm-none-eabi-9-2019-q4-major
TC_URL="https://developer.arm.com/-/media/Files/downloads/gnu-rm/9-2019q4/$TC-x86_64-linux.tar.bz2?revision=108bd959-44bd-4619-9c19-26187abf5225&la=en&hash=E788CE92E5DFD64B2A8C246BBA91A249CB8E2D2D"
TC_SHA=bcd840f839d5bf49279638e9f67890b2ef3a7c9c7a9b25271e83ec4ff41d177a
IMG=localhost/k2-klipper-build:bionic

case $work$here in *:* | *,*) fail "WORK and the checkout path must not contain ':' or ','" ;; esac
mkdir -p -- "$cache" || fail "cannot create $cache"

tree_tar=$cache/K2_Series_Klipper-$COMMIT.tar
if [ ! -f "$tree_tar" ]; then
  git_dir=$cache/K2_Series_Klipper.git
  [ -d "$git_dir" ] || git init -q --bare -- "$git_dir" || fail "cannot init $git_dir"
  git --git-dir="$git_dir" fetch -q --depth 1 "$REPO" "$COMMIT" || fail "fetching $COMMIT from $REPO"
  git --git-dir="$git_dir" archive --format=tar -o "$tree_tar.part" "$COMMIT" || fail "archiving $COMMIT"
  mv -- "$tree_tar.part" "$tree_tar" || fail "cannot move $tree_tar.part"
fi
check_sha "$tree_tar" "$TREE_SHA"

tc_tar=$cache/$TC-x86_64-linux.tar.bz2
if [ ! -f "$tc_tar" ]; then
  curl -sSfL --proto '=https' --max-redirs 2 --max-filesize 200000000 -o "$tc_tar.part" "$TC_URL" ||
    fail "fetching the toolchain from developer.arm.com"
  mv -- "$tc_tar.part" "$tc_tar" || fail "cannot move $tc_tar.part"
fi
check_sha "$tc_tar" "$TC_SHA"

if ! podman image exists "$IMG"; then
  podman build -q -t "$IMG" -f "$here/Containerfile" "$here" > /dev/null || fail "building $IMG"
fi
podman run --rm --pull=never --network none "$IMG" cat /k2-pkglist.txt | cmp -s - "$here/packages.txt" ||
  fail "$IMG: its package list differs from packages.txt"

mkdir -- "$work" || fail "$work exists or cannot be created"
mkdir -- "$work/tc" "$work/tree" || fail "cannot create $work/tc and $work/tree"
tar -xjf "$tc_tar" -C "$work/tc" --no-same-owner || fail "unpacking $tc_tar"
tar -xf "$tree_tar" -C "$work/tree" --no-same-owner || fail "unpacking $tree_tar"
patches=("$here/stock-src-order.patch")
if [ "$ours" = 1 ]; then
  cp -- "$here"/src/*.c "$work/tree/src/" || fail "copying $here/src"
  patches+=("$here/ours.patch")
fi
for p in "${patches[@]}" ${extra:+"$extra"}; do
  patch -s -p1 -d "$work/tree" --no-backup-if-mismatch < "$p" || fail "applying $p"
done
# scripts/buildcommands.py asks git for the version only when ./.git exists; shim/git answers it.
: > "$work/tree/.git"

podman run --rm --pull=never --network none --name "k2-klipper-build-$$" --hostname ubuntu1804 \
  -e TZ=UTC -e SOURCE_DATE_EPOCH="$CC_EPOCH" -e PYTHONPATH=/shim -e K2_VERSION_TIME="$VERSION_TIME" \
  -e K2_DEFCONFIG="$DEFCONFIG" -e PATH="/shim:/tc/$TC/bin:/usr/sbin:/usr/bin:/sbin:/bin" \
  -v "$work/tc:/tc:ro" -v "$here/shim:/shim:ro" -v "$work/tree:/build" -w /build "$IMG" \
  sh -c 'make "$K2_DEFCONFIG" && make -j1' > "$work/build.log" 2>&1 ||
  { tail -n 20 -- "$work/build.log" >&2; fail "$1 did not build, the last lines are above, the others in $work/build.log"; }

check_sha "$work/tree/$STOCK" "$STOCK_SHA"
sha256sum -- "$work/tree/out/${STOCK##*/}"
cmp -- "$work/tree/out/${STOCK##*/}" "$work/tree/$STOCK"
