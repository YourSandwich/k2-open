#!/bin/bash
# Fetch what display-server compiles against besides master-server's headers (tests/master_server/headers.sh): LVGL
# 8.3.3 with its demo "widgets", source and headers, changed as Creality changed it, and one picture of its demo
# "benchmark", which is compiled although that demo is off; the frame buffer and touch drivers of lv_drivers 8.0.0,
# whose `disp->driver` is a pointer since LVGL 8.1; and the headers of FreeType 2.10.0, whose library the image has.
# 28 MB are downloaded once.
# Usage: tests/display_server/headers.sh [DIR] (default ~/.cache/k2-open/ms_headers)
set -euo pipefail
DIR=$(realpath -m "${1:-$HOME/.cache/k2-open/ms_headers}")
HERE=$(realpath "$(dirname "$0")")
. "$HERE/../harness/header_stamp.sh"
mkdir -p "$DIR/src"
fetch() { # REPOSITORY TAG SHA256 [OWNER]: the release in $DIR/src, checked
  local file=$DIR/src/$1-$2.tar.gz
  if [ ! -f "$file" ]; then
    curl -fsSL -o "$file.part" "https://github.com/${4:-lvgl}/$1/archive/refs/tags/$2.tar.gz"
    mv "$file.part" "$file"
  fi
  echo "$3  $file" | sha256sum -c --quiet -
}
fetch lvgl v8.3.3 b4c1cd5fcc762ab02655b2e7e5a15736dc2d49609b78c2087f2a7db9af162d18
fetch lv_drivers v8.0.0 6078a33e10f4822f97a3312a8a31abaa4070985ee36933b58a8d1720cda818d5
fetch freetype VER-2-10-0 9da0dbd24e7519f4f84ab2e5b203378e5a7d81cc10250ad52d0e065ad611d0cf freetype
new=$(mktemp -d "$DIR/lvgl.XXXXXX")
trap 'rm -rf -- "${new:?}"' EXIT
mkdir "$new/lvgl" "$new/lv_drivers" "$new/freetype"
tar -xzf "$DIR/src/lvgl-v8.3.3.tar.gz" -C "$new/lvgl" --strip-components=1 \
  lvgl-8.3.3/{lvgl.h,LICENCE.txt,src,demos/lv_demos.h,demos/widgets,demos/benchmark/assets/img_benchmark_cogwheel_rgb565a8.c}
patch -s -d "$new/lvgl" -p1 < "$HERE/lvgl_creality.patch"
tar -xzf "$DIR/src/lv_drivers-v8.0.0.tar.gz" -C "$new/lv_drivers" --strip-components=1 \
  lv_drivers-8.0.0/{LICENSE,display/fbdev.{c,h},indev/evdev.{c,h}}
tar -xzf "$DIR/src/freetype-VER-2-10-0.tar.gz" -C "$new/freetype" --strip-components=2 \
  freetype-VER-2-10-0/include/{ft2build.h,freetype}
sed -i 's/disp->driver\./disp->driver->/' "$new/lv_drivers/display/fbdev.c" "$new/lv_drivers/indev/evdev.c"
headers_start "$DIR" tests/display_server/headers.sh
for part in lvgl lv_drivers freetype; do
  rm -rf -- "${DIR:?}/$part"
  mv "$new/$part" "$DIR/$part"
done
cp "$HERE/../../programs/display_server/include/lv_drv_conf.h" "$DIR/lv_drv_conf.h" # the drivers look two folders up for it
headers_done "$DIR" tests/display_server/headers.sh tests/display_server/lvgl_creality.patch programs/display_server/include/lv_drv_conf.h
echo "LVGL, its drivers and FreeType's headers in $DIR"
