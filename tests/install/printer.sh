#!/bin/bash
# printer.sh PLACE COMMAND: runs COMMAND, one string as ssh gives it, on a stand-in of the printer: Creality's 1.1.8.0 root filesystem below,
# PLACE/over as its writable layer, PLACE/udisk as its data partition, no network but the pages of world.py. PLACE stays between two calls.
set -euo pipefail
HERE=$(dirname "$(realpath -- "$0")")
W=$(realpath -m -- "$1") CMD=$2
. "$HERE/../harness/rootfs.sh"
export W CMD HERE R=$ROOTFS
if [ ! -d "$W/layer" ]; then
	mkdir -p "$W"/{over/upper,over/work,udisk,stick,tmp,merged,layer/bin,layer/sbin,layer/usr/bin}
	echo first > "$W/boot_id"
	# stand-ins, in a layer of their own between Creality's files and the writable one. Never the real sync: it would write out this whole PC
	script() { printf '#!/bin/sh\n%s\n' "$2" > "$W/layer/$1" && chmod 755 "$W/layer/$1"; }
	script bin/sync 'echo sync >> /tmp/synced'
	script bin/ps 'cat /tmp/ps'
	script bin/df 'if [ -e /tmp/full ]; then echo "overlay 100 90 10 90% /overlay"; else exec busybox df "$@"; fi'
	script sbin/block 'true'
	script usr/bin/beep.sh 'echo beep "$1" >> /tmp/beeps'
fi
exec unshare -Urmn --propagation private bash -euc '
	mount -t overlay -o userxattr,lowerdir="$W/layer:$R",upperdir="$W/over/upper",workdir="$W/over/work" overlay "$W/merged"
	cd "$W/merged"
	mount --bind "$R" rom; mount --bind "$W/over" overlay; mount --bind "$W/tmp" tmp
	mount --bind "$W/udisk" mnt/UDISK; mount --bind "$W/stick" mnt/exUDISK
	mount -t tmpfs -o mode=755 none dev; for d in null zero urandom; do : > dev/$d; mount --bind /dev/$d dev/$d; done
	# what a start laid over the folder of the motors stays there until the next one (motors_test.py)
	[ ! -e "$W/laid" ] || [ ! -d usr/share/k2-motors/motor ] || mount --bind usr/share/k2-motors/motor usr/share/klipper/fw/F008/motor
	mount --rbind /proc proc; mount --bind "$W/boot_id" proc/sys/kernel/random/boot_id
	exec python3 -I "$HERE/world.py" "$W" chroot . /bin/busybox env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin HOME=/root /bin/sh -c "$CMD"'
