#!/bin/bash
# Boots the disk of linux/disk.sh with the kernel of linux/kernel/build.sh in an emulated machine that has the printer's
# processor and none of its parts, and runs disk_check.py in it. klippy starts too and says that its boards are not there.
# The picture's memory and the buzzer's pin come from kernel/emulated.dts, and radios that Linux makes up stand in for Wi-Fi.
# The user partition is the 14th of a second disk, as on the printer, with the guest's folder of ON_THE_PRINTER.md, part A.
# The machine cannot reach the network, and what it writes is forgotten. klippy, which the disk leaves to its owner to start,
# starts with it. A second machine starts beside it without the guest's folder and loses its power as soon as it is up: its log has to
# be on the user partition then.
# usage: linux/test_disk.sh WORK KERNEL_WORK SSH_KEY      SSH_KEY: the private half of the key given to linux/disk.sh
set -euo pipefail
here=$(dirname -- "$(realpath -- "$0")")
fail() { echo "linux/test_disk.sh: $*" >&2; exit 2; }
[ $# = 3 ] && [ -f "$1/rootfs.img" ] && [ -f "$1/image" ] && [ -f "$2/zImage" ] && [ -f "$3" ] || fail "usage: linux/test_disk.sh WORK KERNEL_WORK SSH_KEY"
port=${K2_SSH_PORT:-14422}
log=$(mktemp "$1/disk.XXXXXX.log") disk=$1/rootfs.img kernel=$2 tree=$1/emulated machine=virt,highmem=off dtc=$2/linux/scripts/dtc/dtc
user=$1/user.img broken=$1/user_broken.img guest=$1/user
rm -f -- "$user" "$broken"
truncate -s 512M "$user"
{ echo 'label: gpt'; for _ in {1..13}; do echo 'size=1MiB'; done; echo 'start=14MiB'; } | sfdisk -q "$user"
cp -- "$user" "$broken"
mke2fs -q -t ext4 -E offset=$((14 << 20)) "$broken" 448M
# shellcheck disable=SC2016  # the inner shell reads its own arguments
podman unshare sh -ec 'rm -rf -- "${2:?}"; mkdir -p "$2/k2-system/mnt"
  root=$(podman image mount "$1"); cp -a "$root/mnt/UDISK" "$2/k2-system/mnt/"; podman image unmount "$1" > /dev/null
  mke2fs -q -t ext4 -E offset=$((14 << 20)) -d "$2" "$3" 448M; rm -r "$2"' sh "$(< "$1/image")" "$guest" "$user"
qemu-system-arm -M "$machine,dumpdtb=$tree.qemu" -cpu cortex-a7 -smp 2 -m 512 -nographic 2> /dev/null
{ "$dtc" -q -I dtb -O dts "$tree.qemu" && cat "$here/kernel/emulated.dts"; } | "$dtc" -q -I dts -O dtb -o "$tree.dtb" -
# what the printer's boot loader finds in the kernel's tree, but for the system's place
arguments=$("$dtc" -q -I dtb -O dts "$2/k2plus.dtb" | sed -n 's/.*bootargs = "\(.*\) root=.*/\1/p')
start() { # USER_PARTITION FORGET LOG CONSOLE QEMU_OPTIONS...      FORGET: on or off, is what it writes there forgotten; CONSOLE: systemd's
  local file=$1 forget=$2 log=$3 console=$4
  shift 4
  exec qemu-system-arm -M $machine -cpu cortex-a7 -smp 2 -m 512 -nographic -no-reboot -kernel "$kernel/zImage" -dtb "$tree.dtb" \
    -append "console=ttyAMA0 $arguments console=$console root=/dev/vda rootfstype=ext4 rw systemd.wants=k2-klippy.service" \
    -drive "if=none,id=disk,format=raw,snapshot=on,file=$disk" -device virtio-blk-device,drive=disk \
    -drive "if=none,id=user,format=raw,snapshot=$forget,file=$file" -device sdhci-pci -device sd-card,drive=user "$@" < /dev/null > "$log" 2>&1
}
start "$broken" off "${log%.log}.broken.log" ttyAMA0 -nic none &
failing=$!
start "$user" on "$log" tty0 \
  -audiodev "wav,id=sound,path=$1/sound.wav,out.frequency=48000" -device pci-ohci,id=ohci -device usb-audio,bus=ohci.0,audiodev=sound \
  -netdev "user,id=net,restrict=on,hostfwd=tcp:127.0.0.1:$port-:22" -device virtio-net-device,netdev=net &
running=$!
trap 'kill $running $failing 2> /dev/null || true' EXIT
inside=(ssh -q -i "$3" -o IdentitiesOnly=yes -o IdentityAgent=none -p "$port" -o BatchMode=yes -o ConnectTimeout=10 -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null root@127.0.0.1)
until "${inside[@]}" true; do
  kill -0 $running 2> /dev/null || fail "the machine ended, see $log"
  [ $SECONDS -lt 600 ] || fail "no answer after 10 minutes, see $log"
  sleep 5
done
missing="cp: target '/mnt/UDISK/printer_data/config/': No such file"
until grep -qa "$missing" "$broken"; do
  kill -0 $failing 2> /dev/null && [ $SECONDS -lt 600 ] || fail "the machine without the guest's folder did not write its log, see ${log%.log}.broken.log"
  sleep 2
done
kill -KILL $failing && wait $failing 2> /dev/null || true
for device in touch usb; do "${inside[@]}" "cat > /run/emulated_$device.py" < "$here/emulated_$device.py"; done
good=0
"${inside[@]}" python3 - < "$here/disk_check.py" || good=1
"${inside[@]}" 'cat /run/screen.png 2> /dev/null' > "$1/screen.png" || rm -f -- "$1/screen.png"  # what the screen showed
kill $running && wait $running || true  # with its end QEMU closes the file of the USB stick for sound
python3 -I -c 'import array, random, sys
with open(sys.argv[1], "rb") as file:
    got = array.array("h", file.read()[44:])
sent = array.array("h", random.Random(3).randbytes(4 * 48000))
good = len(got) >= len(sent) and all(abs(there - 240 / 255 * here) < 2 for there, here in zip(got, sent))  # the volume of that stick
print("ok  " if good else "FAIL", "USB stick for sound: it gets what was played")
sys.exit(not good)' "$1/sound.wav" || good=1
# as the vendor's system does at its start; 1 means mended
dd if="$broken" of="$broken.part" bs=1M skip=14 count=448 conv=sparse status=none
e2fsck -p "$broken.part" > /dev/null || [ $? = 1 ] || fail "$broken.part is damaged after the power cut"
said=$(debugfs -R 'cat /k2-system/log/start.1.txt' "$broken.part" 2> /dev/null)
for words in 'Linux version 6' 'Reached target .*Basic System' "$missing"; do
  if grep -q "$words" <<< "$said"; then echo "ok   the log of a start without the guest's folder, after a power cut: $words"
  else echo "FAIL the log of a start without the guest's folder, after a power cut: $words"; good=1; fi
done
exit $good
