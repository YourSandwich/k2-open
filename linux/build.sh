#!/bin/bash
# Builds the printer's host system from source as a Debian armhf container image (its id in WORK/image) and what
# linux/run.sh needs to boot it. klippy is the 1.1.8.0 one when your unpacked firmware is there (K2_ROOTFS), README.md.
# usage: linux/build.sh [--base | --web] WORK      WORK is a new directory
# For another Klipper on the same Debian, podman and qemu are enough: --base stops after klippy's packages, --web after
# Moonraker and Fluidd. Where the source of Creality's servers and screen program is in the repository, --services adds them to the whole
# system; that image holds a key, passwords, pictures and default files from your own firmware 1.1.8.0: do not pass it on.
set -euo pipefail
umask 022  # nginx reads the page as another user
# shellcheck source=linux/download.sh
. "$(dirname -- "$0")/download.sh"
stage=system
case ${1:-} in --base|--web|--services) stage=${1#--}; shift ;; esac
repo=$(realpath -- "$(dirname -- "$0")/..")
[ -f "$repo/programs/master_server/build.sh" ] && servers=' | --services' || servers=''
[ $# = 1 ] || fail "usage: linux/build.sh [--base | --web$servers] WORK"
work=$(realpath -m -- "$1")
rootfs=${K2_ROOTFS:-$HOME/k2-firmware/1.1.8.0/rootfs}
firmware=$rootfs/usr/share/klipper
cache=${K2_CACHE:-$HOME/.cache/k2-open}/klipper
url=https://github.com/CrealityOfficial/K2_Series_Klipper.git
commit=2a6fb6d0d4c7985203d96a34beda3361c81df6b8  # the pin of firmware/main_and_nozzle/build.sh, which shares the archive
tree_sha=100414cda91e67c2a06fb4b92e9db0b5b3dc0524c00ba5d5fd3f05ce8d306255

[ "$stage" != services ] || [ -n "$servers" ] || fail "--services needs the source of Creality's servers, which is not in this repository"
[ "$stage" != services ] || [ -x "$rootfs/usr/bin/master-server" ] || fail "--services needs your unpacked firmware 1.1.8.0, none at $rootfs"
mkdir -p -- "$(dirname -- "$work")"
mkdir -- "$work" || fail "$work exists"
context=$work/context
mkdir -- "$context"

# without --platform podman builds every step again each time; K2_PODMAN_MEMORY=<n>[kmg] caps a step, as in tests/harness/run.sh
build() { podman build --platform linux/arm/v7 ${K2_PODMAN_MEMORY:+--memory "$K2_PODMAN_MEMORY"} "$@" -f "$repo/linux/Containerfile" "$context" >> "$work/build.log" 2>&1 || fail "podman build failed, see $work/build.log"; }
if [ "$stage" = base ]; then
  build --iidfile "$work/image" --target base -t localhost/k2-base
  exit
fi

download https://github.com/Arksine/moonraker/archive/16e530eb663218faa6ccd97ffb0583f1880e2983.tar.gz \
  f223f0ccd26d6a69616bc33e95df1ee4c9dfa4fd66fbbf8d3230359bffa865a9 moonraker-0.10.0.tar.gz
download https://github.com/fluidd-core/fluidd/releases/download/v1.36.2/fluidd.zip \
  3f9dbe9ac5db51d1025a5737b207d83558c07cb0d7af34d3c5832c868fa72454 fluidd-1.36.2.zip
pypi=https://files.pythonhosted.org/packages
download $pypi/f9/fa/a9975245eefac04421a219e8007f9a4ae156b701b94baffb4d15af43304d/streaming_form_data-1.19.1.tar.gz \
  8172dd509a42ac0d1033deb1d13acb68f0cbae7e1492257d13af0922bdc4dd9b streaming_form_data-1.19.1.tar.gz
download $pypi/e3/5c/bfe40e15d684bc30b0073aa97c39be410a5fbef3d33cad6f0bf2012571e0/inotify_simple-2.0.1.tar.gz \
  f010bbbd8283bd71a9f4eb2de94765804ede24bd47320b0e6ef4136e541cdc2c inotify_simple-2.0.1.tar.gz
unpack moonraker-0.10.0.tar.gz "$context/moonraker"
echo v0.10.0 > "$context/moonraker/moonraker/.version"  # Moonraker would ask git, which an archive has not
unpack streaming_form_data-1.19.1.tar.gz "$context/packages/streaming_form_data"
unpack inotify_simple-2.0.1.tar.gz "$context/packages/inotify_simple"
python3 -m zipfile -e "$downloads/fluidd-1.36.2.zip" "$context/fluidd"
cp -R -- "$repo"/linux/{web,start,services,first_contact.py} "$context/"
if [ "$stage" = web ]; then
  build --iidfile "$work/image" --target web -t localhost/k2-web
  exit
fi

tree=$cache/K2_Series_Klipper-$commit.tar
if [ ! -f "$tree" ]; then
  mkdir -p -- "$cache"
  git init -q --bare -- "$cache/K2_Series_Klipper.git"
  git --git-dir="$cache/K2_Series_Klipper.git" fetch -q --depth 1 "$url" "$commit" || fail "cannot fetch $commit from $url"
  git --git-dir="$cache/K2_Series_Klipper.git" archive --format=tar -o "$tree.part" "$commit"
  mv -- "$tree.part" "$tree"
fi
[ "$(sha256sum < "$tree")" = "$tree_sha  -" ] || fail "$tree: wrong checksum"

# the emulated boards run the vendor's programs: Creality's public GPL tree has them all, your firmware image newer ones
# for the motors and the CFS
mkdir -p -- "$context/klipper" "$context/lib" "$work/boards/usr/share/klipper"
tar -xf "$tree" -C "$context/klipper" --no-same-owner COPYING Makefile klippy scripts src tool lib/kconfiglib \
  config/F008_CR0CN240319C13 fw/F008/mcu0_140_G32-mcu0_022_000.bin fw/F008/noz0_130_G30-noz0_021_000.bin
find "$context/klipper" -type f \( -name '*.so' -o -name '*.o' \) -delete
if [ -d "$firmware" ]; then
  (cd -- "$firmware" && sha256sum -c --quiet "$repo/linux/firmware_files.sha256") ||
    fail "$firmware is not of firmware 1.1.8.0 or 1.1.8.2"
  mkdir -p -- "$context/klipper/fw/F008/motor" "$context/klipper/fw/cfs"
  while read -r _ file; do cp -- "$firmware/$file" "$context/klipper/$file"; done < "$repo/linux/firmware_files.sha256"
  echo "klippy 1.1.8.0, its open files and the programs of the motor boards and the CFS from your firmware image" > "$work/sources"
else
  tar -xf "$tree" -C "$context/klipper" --no-same-owner fw/F008/motor/mot0_023_C30-mot2_002_027.bin \
    fw/F008/mot0_022_C30-mot2_002_040.bin fw/cfs/cfs0_050_G32-cfs0_000_113.bin
  patch -s -p1 -d "$context/klipper" --no-backup-if-mismatch < "$repo/linux/klippy.patch"
  echo "the older klippy and board programs of Creality's public tree, no firmware image at $firmware" > "$work/sources"
fi
for change in numpy host_mcu; do
  patch -s -p1 -d "$context/klipper" --no-backup-if-mismatch < "$repo/linux/$change.patch"
done
mv -- "$context/klipper/fw" "$work/boards/usr/share/klipper/fw"
cp -R -- "$repo/klipper/modules" "$context/modules"
mkdir -- "$context/tools"
[ ! -f "$repo/programs/mcu_util/mcu_util.c" ] || cp -- "$repo/programs/mcu_util/mcu_util.c" "$repo/programs/mcu_util_485/mcu_util_485.c" "$context/tools/"

if [ "$stage" = services ]; then
  source=$context/services-src
  headers=${K2_MS_HEADERS:-${K2_CACHE:-$HOME/.cache/k2-open}/ms_headers}
  "$repo/tests/master_server/headers.sh" "$headers" > /dev/null
  [ -d "$headers/lvgl/src" ] || "$repo/tests/display_server/headers.sh" "$headers" > /dev/null
  mkdir -p -- "$source"/{libubox,ubus,mini,keys,logger,lvgl,pictures,programs/app_server/ConfigFile} "$context/defData"
  tar -xzf "$headers"/src/libubox-*.tar.gz -C "$source/libubox" --strip-components=1 --no-same-owner
  tar -xzf "$headers"/src/ubus-*.tar.gz -C "$source/ubus" --strip-components=1 --no-same-owner
  cp -R -- "$headers/mini" "$source/mini/"
  "$repo/programs/fmtlog/fetch.sh" "$source/programs/fmtlog"
  cp -- "$repo"/programs/fmtlog/{logc,LogRoller}.{cpp,h} "$source/logger/"
  cp -R -- "$headers"/{lvgl,lv_drivers} "$source/lvgl/"
  # the pictures and small fonts stay in the program they come from, the assembler takes them out of it there
  python3 -I "$repo/tests/display_server/stock_data.py" "$rootfs" "$repo/programs/display_server/stock_data.tsv" "$source/pictures" > /dev/null
  sed -i "s|incbin \"$rootfs/usr/bin/|incbin \"/src/pictures/|" "$source"/pictures/*.S
  cp -- "$rootfs/usr/bin/display-server" "$source/pictures/"
  [ -d "$headers/webrtc/libpeer/src" ] || "$repo/programs/camera/headers.sh" "$headers" > /dev/null
  mkdir -- "$source/webrtc" "$source/libnice" "$source/libsrtp"
  cp -R -- "$headers"/webrtc/{libpeer,media-server,httpserver} "$source/webrtc/"
  download https://ffmpeg.org/releases/ffmpeg-5.1.9.tar.xz d9b593bb2ba93d4b50f74177e0cdcd41747e708596367deed0c30348a71dd176 ffmpeg-5.1.9.tar.xz
  unpack ffmpeg-5.1.9.tar.xz "$source/ffmpeg"
  tar -xzf "$headers/src/libnice-0.1.18.tar.gz" -C "$source/libnice" --strip-components=1 --no-same-owner
  tar -xzf "$headers/src/libsrtp-2.2.0.tar.gz" -C "$source/libsrtp" --strip-components=1 --no-same-owner
  cp -R -- "$repo"/programs/{master_server,services,display_server,camera} "$source/programs/"
  cp -- "$repo/programs/app_server/ConfigFile/compress_file.c" "$source/programs/app_server/ConfigFile/"
  cp -- "$repo/linux/wifimg/wifimg.c" "$source/"
  python3 -I "$repo/programs/master_server/SystemCmd/gen_keys.py" "$rootfs/usr/bin/master-server" "$source/keys/SystemCmdKeys.h"
  python3 -I "$repo/programs/services/wifi-server/gen_address.py" "$rootfs/usr/bin/wifi-server" "$source/keys/WifiServerAddress.h"
  # what the programs open there; the folder also has a certificate with its key, which they do not
  cp -R -- "$rootfs"/etc/sysConfig/defData/{material,*.json,*.gcode,*.png} "$context/defData/"
  cp -R -- "$rootfs/etc/sysConfig/UIResource" "$context/"
  mkdir -- "$context/font"
  cp -- "$rootfs/etc/sysConfig/defData/SourceHanSansCN-Normal.otf" "$context/font/"
  cp -- "$repo/tests/emulator/bin/get_sn_mac.sh" "$context/"
  cp -- "$repo/tests/display_server/panel.c" "$context/tools/"
fi

target=armv7-unknown-linux-gnueabihf
# from each crate's own folder: cargo reads its .cargo/config.toml from there
for crate in klipper/chelper tests/emulator/i2c_shim; do
  (cd "$repo/$crate" && CARGO_TARGET_DIR=$work/cargo cargo build --quiet --release --locked --target $target)
done
cp -- "$work/cargo/$target/release/libchelper.a" "$work/cargo/$target/release/libi2c_shim.a" "$context/lib/"

build --target emulation --output "$work/emulation"
build --iidfile "$work/tools" --target tools
K2_FAKETIME_IMAGE=$(< "$work/tools") "$repo/tests/emulator/faketime_build.sh" "$work/emulation"
build --iidfile "$work/image" --target "$stage" -t "localhost/k2-$stage"
