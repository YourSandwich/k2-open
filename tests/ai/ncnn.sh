#!/bin/bash
# Build ncnn as Creality did: Tencent's master of 2025-10-15 with its default options, for a Cortex-A7 with NEON. The library and its
# headers go to DIR/ncnn. The first run takes about ten minutes; a finished one is kept.
# usage: tests/ai/ncnn.sh [DIR] (default ~/.cache/k2-open/ms_headers)
set -euo pipefail
DIR=$(realpath -m -- "${1:-$HOME/.cache/k2-open/ms_headers}")
cd "$(dirname -- "$0")/../.."
COMMIT=adee6a0a532c470826e2f93edd45eae558a7a737 SHA=f2d70c753fac780f98beecf31d54384fef3c2ceee70685f3793e7e72e3954206
. tests/harness/header_stamp.sh
! headers_fit "$DIR" tests/ai/ncnn.sh || { echo "ncnn is in $DIR/ncnn"; exit 0; }
mkdir -p "$DIR/src"
file=$DIR/src/ncnn-${COMMIT:0:8}.tar.gz
[ -f "$file" ] || { curl -fsSL -o "$file.part" "https://github.com/Tencent/ncnn/archive/$COMMIT.tar.gz" && mv -- "$file.part" "$file"; }
echo "$SHA  $file" | sha256sum -c --quiet -
. klipper/toolchain/chelper/cross/image.sh
image=localhost/k2-buster-cross-cmake
podman image exists "$image" || podman build --arch "$COMPILER_ARCH" -t "$image" tests/ai >&2
work=$(mktemp -d "$DIR/ncnn.XXXXXX")
trap 'rm -rf -- "${work:?}"' EXIT
mkdir "$work/src" "$work/build" "$work/ncnn"
tar -xzf "$file" -C "$work/src" --strip-components=1
podman run --rm --arch "$COMPILER_ARCH" --network none -v "$work":/work -e JOBS="${JOBS:-4}" "$image" sh -euc '
  cd /work/build
  flags="-mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon"
  # NCNN_VERSION is the day of the build otherwise.
  cmake ../src -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=armv7l -DCMAKE_C_COMPILER=gcc-8 -DCMAKE_CXX_COMPILER=g++-8 \
    -DCMAKE_AR=/usr/bin/arm-linux-gnueabihf-ar -DCMAKE_RANLIB=/usr/bin/arm-linux-gnueabihf-ranlib \
    -DCMAKE_C_FLAGS="$flags" -DCMAKE_CXX_FLAGS="$flags" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/work/ncnn \
    -DCMAKE_INSTALL_LIBDIR=lib -DNCNN_VERSION=20251015 -DNCNN_BUILD_TOOLS=OFF -DNCNN_BUILD_EXAMPLES=OFF -DNCNN_BUILD_BENCHMARK=OFF
  make -j"$JOBS" install
  # The C library of the printer gives C++11 the C99 reading of "%a" under a name of its own.
  /usr/bin/arm-linux-gnueabihf-objcopy --redefine-sym sscanf=__isoc99_sscanf --redefine-sym fscanf=__isoc99_fscanf \
    /work/ncnn/lib/libncnn.a' > "$work/log" 2>&1 || { tail -n 30 "$work/log" >&2; exit 1; }
headers_start "$DIR" tests/ai/ncnn.sh
rm -rf -- "${DIR:?}/ncnn"
mv -- "$work/ncnn" "$DIR/ncnn"
headers_done "$DIR" tests/ai/ncnn.sh tests/ai/Containerfile
echo "ncnn in $DIR/ncnn"
