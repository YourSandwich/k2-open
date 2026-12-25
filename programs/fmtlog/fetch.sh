#!/bin/bash
# Puts the logger's published sources into the new folder DIR: fmtlog with Creality's changes (creality.patch) and, in
# DIR/fmt, fmt, both at stock's versions. Each file is fetched once into K2_FMTLOG_SOURCES (~/.cache/k2-open/fmtlog).
# usage: programs/fmtlog/fetch.sh DIR
set -euo pipefail
[ $# = 1 ] || { echo "usage: $0 DIR" >&2; exit 2; }
here=$(realpath -- "$(dirname -- "$0")")
cache=$(realpath -m "${K2_FMTLOG_SOURCES:-$HOME/.cache/k2-open/fmtlog}")
fmtlog=308b2317d4e9c21d3b203d104007fde127dcdbfa  # 2025-02-13, "upgrade fmtlib to 11.1.3"
mkdir -p "$cache"
fetch() { # NAME ADDRESS SHA256
  [ -f "$cache/$1" ] || { curl -fsSL -o "$cache/$1.part" "$2"; mv "$cache/$1.part" "$cache/$1"; }
  echo "$3  $cache/$1" | sha256sum -c --quiet -
}
fetch fmtlog.tar.gz "https://github.com/MengRao/fmtlog/archive/$fmtlog.tar.gz" \
  5cc1ce161fec3ac4c7ab8bd64594074e9eaaf85d9c236a5b15ea28fe7c63a059
fetch fmt.tar.gz https://github.com/fmtlib/fmt/archive/refs/tags/11.1.3.tar.gz \
  67cd23ea86ccc359693e2ce1ba8d1bab533c02d743c09b15f3131102d0c2fc1c
mkdir "$1"
tar -xzf "$cache/fmtlog.tar.gz" -C "$1" --strip-components=1 --no-same-owner
tar -xzf "$cache/fmt.tar.gz" -C "$1/fmt" --strip-components=1 --no-same-owner
patch -s -p1 -d "$1" < "$here/creality.patch"
