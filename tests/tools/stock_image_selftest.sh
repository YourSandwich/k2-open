#!/bin/bash
# Selftest of tools/stock_image.sh with a small made-up image behind a file:// address and a home of its own: what it does when the
# address is right, gone or gives another file, and with a file of yours. Then each planted fault has to turn a case red. No network.
set -uo pipefail
script=$(realpath -- "$(dirname -- "$0")/../../tools/stock_image.sh")
w=$(mktemp -d)
trap 'rm -rf -- "${w:?}"' EXIT
mkdir -p "$w/files/etc" "$w/cdn" "$w/bin"
for tool in curl cpio; do ln -s "$(command -v "$tool")" "$w/bin/"; done
echo 1.1.8.0 > "$w/files/etc/version"
mksquashfs "$w/files" "$w/rootfs" -quiet -no-progress > /dev/null || exit 2
(cd "$w" && echo rootfs | cpio -o --quiet -H newc > image)
echo "another file" > "$w/other"
sum=$(sha256sum < "$w/image")

case_() { # NAME EXIT WORDS [ARGUMENT]: one call in the home as it is; its words have to be in what the script says
	local name=$1 want=$2 words=$3 said rc; shift 3
	n=$((n + 1))
	said=$(HOME=$w/home PATH=$path "$BASH" "$w/script" "$@" 2>&1); rc=$?
	[ "$rc" = "$want" ] && [[ $said == *"$words"* ]] && return
	red+="$name (exit $rc): $said"$'\n'
}
unpacked() { [ "$(cat "$w/home/k2-firmware/1.1.8.0/rootfs/etc/version" 2> /dev/null)" = 1.1.8.0 ]; }
fresh() { rm -rf -- "${w:?}/home"; mkdir "$w/home"; }
play() { # FAULT: the cases on the script with this change (a sed line); true when all are as they should be
	red='' n=0 path=$PATH
	sed -e "s|^URL=.*|URL=file://$w/cdn/name.img|; s|^SHA=.*|SHA=${sum%% *}|" -e "$1" "$script" > "$w/script"
	fresh; cp "$w/image" "$w/cdn/name.img"
	case_ "right address" 0 "unpacked to"; unpacked || red+="nothing unpacked"$'\n'
	case_ "second call" 0 "is there"
	fresh; path=$w/bin
	case_ "a PC without unsquashfs" 2 "needs unsquashfs"
	[ ! -e "$w/home/k2-firmware" ] || red+="something was fetched without unsquashfs"$'\n'
	path=$PATH; rm "$w/cdn/name.img"
	case_ "address gone" 1 "The download failed"
	case_ "which file" 1 "file:   name.img"
	case_ "which sum" 1 "${sum%% *}"
	case_ "how to give it" 1 "tools/stock_image.sh FILE"
	cp "$w/other" "$w/cdn/name.img"
	case_ "another file there" 1 "is not the image: the download broke off"
	[ -z "$(ls "$w/home/k2-firmware/1.1.8.0")" ] || red+="something stays after a wrong file"$'\n'
	cp "$w/other" "$w/home/k2-firmware/1.1.8.0/stock.img"; cp "$w/image" "$w/cdn/name.img"
	case_ "a wrong file from before" 0 "unpacked to"
	fresh; rm "$w/cdn/name.img"
	case_ "your file" 0 "unpacked to" "$w/image"; unpacked || red+="your file is not unpacked"$'\n'
	fresh
	case_ "your file is another" 1 "is not the image" "$w/other"
	case_ "your file is not there" 1 "or not there" "$w/none"
	[ ! -e "$w/home/k2-firmware/1.1.8.0/rootfs" ] || red+="a wrong file was unpacked"$'\n'
	[ -z "$red" ]
}

play '' || { printf 'RED:\n%s' "$red"; exit 1; }
missed=0 faults=0
while IFS= read -r fault; do
	faults=$((faults + 1))
	cmp -s <(sed "$fault" "$script") "$script" && { echo "changes nothing: $fault"; missed=$((missed + 1)); continue; }
	play "$fault" && { echo "not noticed: $fault"; missed=$((missed + 1)); }
done <<'FAULTS'
s/&& \[ "$(sha256sum < "$1")" = "$SHA  -" \]//
s/|| no_image "The download failed.*$/|| exit 1/
s/rm -f -- "$image.part"; //
s/^elif ! right "$image"; then/elif [ ! -f "$image" ]; then/
/sha256: /d
/file:   /d
s/^\texit 1$/\treturn/
/With this file in hand/d
s/curl cpio unsquashfs/curl cpio/
FAULTS
echo "$n cases right, $((faults - missed)) of $faults planted faults noticed"
[ "$missed" = 0 ]
