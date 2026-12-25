#!/bin/bash
# Fetch Creality's 1.1.8.0 image for the K2 Plus from Creality and unpack its root filesystem to ~/k2-firmware/1.1.8.0/rootfs, where
# every script here looks for it. Nothing happens when that folder is there. usage: tools/stock_image.sh [IMAGE]   IMAGE: one you have
set -euo pipefail
URL=https://file2-cdn.creality.com/file/f6cd77396fd708ed5f68bac33567fa35/CR0CN240110C10_R_202611020923_ota_img_V1.1.8.01.img
SHA=a5e846f71f89efae219be44c91a7f1f086c7cfed152d6cb4b079652af4d781e1

right() { [ -f "$1" ] && [ "$(sha256sum < "$1")" = "$SHA  -" ]; }
no_image() { # WHAT HAPPENED
	cat >&2 <<-END
	$1
	What is needed is Creality's firmware 1.1.8.0 for the K2 Plus, 146 MB:
	  file:   ${URL##*/}
	  sha256: $SHA
	  from:   $URL
	With this file in hand: tools/stock_image.sh FILE. Another version does not fit.
	END
	exit 1
}

dir=$HOME/k2-firmware/1.1.8.0
[ ! -d "$dir/rootfs" ] || { echo "$dir/rootfs is there"; exit 0; }
for tool in curl cpio unsquashfs; do
	command -v "$tool" > /dev/null || { echo "tools/stock_image.sh needs $tool" >&2; exit 2; }
done
mkdir -p "$dir"
image=${1:-$dir/stock.img}
if [ -n "${1:-}" ]; then
	right "$image" || no_image "$image is not the image, or not there."
elif ! right "$image"; then
	curl -fL -o "$image.part" "$URL" || no_image "The download failed. Is this PC online? If it is, Creality may have moved or removed the file."
	right "$image.part" || { rm -f -- "$image.part"; no_image "What came from Creality's address is not the image: the download broke off, or another file is there now."; }
	mv -- "$image.part" "$image"
fi

tmp=$(mktemp -d "$dir/unpack.XXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
image=$(realpath -- "$image")
(cd "$tmp" && cpio -idm --quiet --no-absolute-filenames rootfs < "$image")
# only root can make the device node dev/console, and nothing here opens it
unsquashfs -quiet -no-progress -no-xattrs -d "$tmp/unpacked" -excludes "$tmp/rootfs" dev/console
mv -T -- "$tmp/unpacked" "$dir/rootfs"
echo "unpacked to $dir/rootfs"
