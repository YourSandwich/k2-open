#!/bin/bash
# Puts the published sources of one part (sources.tsv) into the new folder DIR, in the version of Creality's file. PART.parts makes it, by line
# numbers alone: "= FILE" opens a file, "< PLACE FILE FIRST LAST" takes these lines of a published one (SAME: the file of that name itself),
# "+" is a line written here.
# The files are downloaded once into K2_VENDOR_SOURCES (~/.cache/k2-open/vendor-tools) and checked each time. Exit 69: one is missing.
# usage: programs/vendor-tools/fetch.sh PART DIR      PART as in build.sh, or gcc: GCC's own division, which every part links
set -euo pipefail
[ $# = 2 ] || { sed -n '6s/^# //p' "$0" >&2; exit 2; }
part=$1 out=$(realpath -m -- "$2") here=$(realpath -- "$(dirname -- "$0")")
cache=$(realpath -m -- "${K2_VENDOR_SOURCES:-$HOME/.cache/k2-open/vendor-tools}")
declare -A place=(
  [CREALITY]=https://raw.githubusercontent.com/CrealityTech/sonic_pad_os/7f37a7fbf4ad59907034715e3d967b9177de1cd4
  [KERNEL]=https://raw.githubusercontent.com/bazzonrobocon/t113-x-tina-linux-5.4/dfb63723b8fa0d22459825577f975749011e916e
  [PLATFORM]=https://raw.githubusercontent.com/bazzonrobocon/t113-x-tina-platform/68a671b783e5bdfff0deb71524339fd2b6e613f9
  [R128]=https://raw.githubusercontent.com/aloncpp/r128_sdk/1c28d7544004d37858df5906cfdeb5489199d6ca
  [V853]=https://raw.githubusercontent.com/lindenis-org/lindenis-v853-package/cfc888e4d61b3026c8b1948fb12e84112dc9b409
  [AAWG]=https://raw.githubusercontent.com/iglooom/aa-wireless-fw/10926ea4d780169c5447f7d681e167e06bfec392
  [GCC]=https://raw.githubusercontent.com/gcc-mirror/gcc/releases/gcc-8.3.0
  [PROCD]=https://raw.githubusercontent.com/openwrt/procd/2cfc26f8456a4d5ba3836c914a742f3d00bad781
)
mkdir -p "$cache"
mkdir "$out"
new=$(mktemp -d "$cache/new.XXXXXX")
trap 'rm -rf -- "${new:?}"' EXIT
fetch() { # FILE URL SHA256: the file in $cache, checked
  ! sha256sum -c --status <<< "$3  $cache/$1" 2> /dev/null || return 0
  curl -fsSL -o "$new/part" "$2" || { echo "$2 cannot be downloaded" >&2; exit 69; }
  sha256sum -c --status <<< "$3  $new/part" || { echo "$2 is not the file it was" >&2; exit 69; }
  mv -- "$new/part" "$cache/$1"
}
found=
while IFS=$'\t' read -r of from path sum; do
  [ "$of" = "$part" ] || continue
  found=1
  fetch "$sum" "${place[$from]}/$path" "$sum"
  case $path in # the versions of the Wi-Fi manager stand side by side
    */wifimanager*/core/* | */usr/include/*) path=${path#*/core/} path=versions/$from/${path#*/usr/} ;;
    *) path=${path#*/src/} ;;
  esac
  mkdir -p "$(dirname -- "$out/$path")"
  cp -- "$cache/$sum" "$out/$path"
done < "$here/sources.tsv"
[ -n "$found" ] || { echo "no part $part in $here/sources.tsv" >&2; exit 2; }
if [ "$part" = tinymp3 ]; then # the headers of ALSA and libmad, and the compiler of the part without source
  debian=http://archive.debian.org/debian/pool/main gcc=gcc-linaro-6.4.1-2017.11-x86_64_arm-linux-gnueabihf
  fetch libasound2-dev_1.1.8-1_armhf.deb $debian/a/alsa-lib/libasound2-dev_1.1.8-1_armhf.deb \
    9afa05ad5a79d98a656342c078499629eb821ed1721babad930a49f9e40ae388
  fetch libmad0-dev_0.15.1b-10_armhf.deb $debian/libm/libmad/libmad0-dev_0.15.1b-10_armhf.deb \
    8085382056133b540d4e3738ed2cd47b84f25c4bd7e51d09ab11b3a4451e45a2
  for deb in libasound2-dev_1.1.8-1 libmad0-dev_0.15.1b-10; do ar p "$cache/${deb}_armhf.deb" data.tar.xz | tar -xJ -C "$out" --strip-components=2 ./usr/include; done
  if [ ! -d "$cache/$gcc" ]; then # Linaro's own page is gone, this is a mirror of it
    fetch $gcc.tar.xz http://tw.archive.ubuntu.com/armbian-dl/_toolchain/$gcc.tar.xz 1758d76daed9689e958668c3f2adef28c8c980b719d15594cbebfb5e5c4496f6
    tar -xJf "$cache/$gcc.tar.xz" -C "$new" --wildcards "$gcc/bin/*-gcc" "$gcc/bin/*-as" "$gcc/*/bin/as" "$gcc/libexec/*/cc1" "$gcc/lib/gcc/*/include*" "$gcc/*/libc/usr/include"
    mv -- "$new/$gcc" "$cache/"
  fi
fi
if [ -f "$here/$part.parts" ]; then
  sed -n 's/^= //p' "$here/$part.parts" | while read -r file; do
    mkdir -p "$(dirname -- "$out/$file")" "$(dirname -- "$out/versions/SAME/$file")"
    [ ! -f "$out/$file" ] || mv -- "$out/$file" "$out/versions/SAME/$file"
  done
  LC_ALL=C awk -v out="$out" '
    /^= / { close(file); file = out "/" $2 }
    /^< / { from = out "/versions/" $2 "/" $3; for (n = 1; n <= $5 && (getline line < from) > 0; n++) if (n >= $4) print line > file; close(from) }
    /^[+]/ { print substr($0, 2) > file }' "$here/$part.parts"
fi
