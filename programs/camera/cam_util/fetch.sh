#!/bin/bash
# Puts dfu-util 0.10 with Creality's download function (dfu_util.patch) into the new folder DIR. The archive is fetched once into
# K2_DFU_UTIL_SOURCES (~/.cache/k2-open/dfu-util).
# usage: programs/camera/cam_util/fetch.sh DIR
set -euo pipefail
[ $# = 1 ] || { echo "usage: $0 DIR" >&2; exit 2; }
here=$(realpath -- "$(dirname -- "$0")")
cache=$(realpath -m "${K2_DFU_UTIL_SOURCES:-$HOME/.cache/k2-open/dfu-util}")
archive=$cache/dfu-util-0.10.tar.gz
mkdir -p "$cache"
[ -f "$archive" ] || { curl -fsSL -o "$archive.part" https://dfu-util.sourceforge.net/releases/dfu-util-0.10.tar.gz; mv "$archive.part" "$archive"; }
echo "a03dc58dfc79c056819c0544b2a5970537566460102b3d82cfb038c60e619b42  $archive" | sha256sum -c --quiet -
mkdir "$1"
tar -xzf "$archive" -C "$1" --strip-components=2 --no-same-owner --wildcards 'dfu-util-0.10/src/*.[ch]'
patch -s -p2 -d "$1" < "$here/dfu_util.patch"
: > "$1/io.h" # portable.h asks for this Windows header where config.h is missing, as in stock's build
