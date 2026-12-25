#!/bin/bash
# Fetch what the AI programs compile against besides master-server's headers (tests/master_server/headers.sh), at the versions of
# the printer: OpenCV 4.1.2 with its extra modules, minizip-ng 4.0.10, nlohmann's json 3.11.3 (the library) and a state after 3.10.4 (ai_engine);
# and the sources of GCC's file system library, which programs/ai/build.sh links into ai_engine.
# 150 MB are downloaded once. ncnn is built by ncnn.sh beside this script.
# usage: tests/ai/headers.sh [DIR] (default ~/.cache/k2-open/ms_headers)
set -euo pipefail
DIR=$(realpath -m -- "${1:-$HOME/.cache/k2-open/ms_headers}")
. "$(dirname -- "$0")/../harness/header_stamp.sh"
mkdir -p "$DIR/src"
fetch() { # FILE URL SHA256: the file in $DIR/src, checked
  local file=$DIR/src/$1
  [ -f "$file" ] || { curl -fsSL -o "$file.part" "$2" && mv -- "$file.part" "$file"; }
  echo "$3  $file" | sha256sum -c --quiet -
}
fetch opencv-4.1.2.tar.gz https://github.com/opencv/opencv/archive/refs/tags/4.1.2.tar.gz \
  385dd0a9c25e67ef0dd60e022d2a2d7b17e2f36819cf3cb46aa8cdff5c5282c9
fetch opencv_contrib-4.1.2.tar.gz https://github.com/opencv/opencv_contrib/archive/refs/tags/4.1.2.tar.gz \
  0f6c3d30baa39e3e7611afb481ee86dea45dafb182cac87d570c95dccd83eb8b
fetch minizip-ng-4.0.10.tar.gz https://github.com/zlib-ng/minizip-ng/archive/refs/tags/4.0.10.tar.gz \
  c362e35ee973fa7be58cc5e38a4a6c23cc8f7e652555daf4f115a9eb2d3a6be7
fetch json-3.11.3.hpp https://github.com/nlohmann/json/releases/download/v3.11.3/json.hpp \
  9bea4c8066ef4a1c206b2be5a36302f8926f7fdc6087af5d20b417d0cf103ea6
# ai_engine has a state between 3.10.4 and 3.10.5: its checks stand on the lines of this commit.
fetch json-3.10.4-dev.hpp https://raw.githubusercontent.com/nlohmann/json/e9f88c2fad4b910b90262019df72181c14a0370f/single_include/nlohmann/json.hpp \
  fa3faf56eedece63d23fe2ab092447f23e9fd3b17e5ee99205c76f0a634f1a7b
fetch json_fwd-3.10.4-dev.hpp https://raw.githubusercontent.com/nlohmann/json/e9f88c2fad4b910b90262019df72181c14a0370f/include/nlohmann/json_fwd.hpp \
  37ef0340d5feeac42494eced85e7c4b23345f9e6cf73e1c7fae99fa7a0d2b079

new=$(mktemp -d "$DIR/ai.XXXXXX")
trap 'rm -rf -- "${new:?}"' EXIT
mkdir "$new/gcc-filesystem"
while read -r file sum; do
  fetch "gcc-8.3.0-filesystem-$file" "https://raw.githubusercontent.com/gcc-mirror/gcc/releases/gcc-8.3.0/libstdc++-v3/src/filesystem/$file" "$sum"
  cp "$DIR/src/gcc-8.3.0-filesystem-$file" "$new/gcc-filesystem/$file"
done <<'EOF'
dir.cc ff3cc4fef19815e9b3a088c65f997f47cfe604936d3eb2e0d28ce325ef6e85f5
dir-common.h c25dc034312c7952978017ad450a5aa3a2ad352356c5326528e2190358ca0cdf
ops.cc 8bd82247074fb63de5a368807b8cfb395dc803695c1c3f6396b940f8616e9aa6
ops-common.h 340b091882f024391afca018720dee8c68f069ae66b7fafbff86e03d12970177
path.cc a69ef3d5108f8043f691de63deba1e1a6ad839bf9cc8653946ca5c0b59ab06da
std-dir.cc 10b6c00545988a9f57d6b1c60ae369f8e189b32ebe4966b8b7d7fb56a75b5f2c
std-ops.cc d00bf038ceba2ee757abe5343583e29c9ba1b5b1e1b073891f62f2ecd20e28a4
std-path.cc 9a85d043410a0ca8bbadc9534e6ac67f6eac54cbee348afb4740696f10596753
EOF
mkdir -p "$new"/{unpacked,opencv4,minizip,nlohmann-3.11.3/nlohmann,nlohmann-3.10.4-dev/nlohmann}
for name in opencv opencv_contrib; do
  tar -xzf "$DIR/src/$name-4.1.2.tar.gz" -C "$new/unpacked" --wildcards "$name-4.1.2/modules/*/include/*"
done
tar -xzf "$DIR/src/opencv-4.1.2.tar.gz" -C "$new/opencv4" --strip-components=2 opencv-4.1.2/include
cp -r "$new"/unpacked/*/modules/*/include/. "$new/opencv4/"
for module in aruco bioinspired calib3d ccalib core datasets dnn dnn_objdetect dnn_superres features2d flann fuzzy gapi hfs highgui \
              img_hash imgcodecs imgproc line_descriptor ml phase_unwrapping plot quality reg rgbd saliency structured_light \
              surface_matching text videoio xfeatures2d ximgproc; do # those of the printer's image
  echo "#define HAVE_OPENCV_${module^^}"
done > "$new/opencv4/opencv2/opencv_modules.hpp"
tar -xzf "$DIR/src/minizip-ng-4.0.10.tar.gz" -C "$new/minizip" --strip-components=1 --wildcards '*/mz*.h'
for version in 3.11.3 3.10.4-dev; do cp "$DIR/src/json-$version.hpp" "$new/nlohmann-$version/nlohmann/json.hpp"; done
cp "$DIR/src/json_fwd-3.10.4-dev.hpp" "$new/nlohmann-3.10.4-dev/nlohmann/json_fwd.hpp"
headers_start "$DIR" tests/ai/headers.sh
for part in opencv4 minizip nlohmann-3.11.3 nlohmann-3.10.4-dev gcc-filesystem; do
  rm -rf -- "${DIR:?}/$part"
  mv -- "$new/$part" "$DIR/$part"
done
headers_done "$DIR" tests/ai/headers.sh
echo "OpenCV, minizip-ng and json in $DIR"
